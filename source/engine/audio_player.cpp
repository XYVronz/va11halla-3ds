#include "audio_player.hpp"

#include <3ds.h>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <unordered_map>

#ifdef ENABLE_OGG_AUDIO
#include <tremor/ivorbisfile.h>
#endif

namespace vh {

#ifdef ENABLE_OGG_AUDIO
struct CachedSfx {
    int16_t* pcm = nullptr;
    size_t nsamples = 0;
    int channels = 1;
    int rate = 44100;
};

struct AudioPlayer::Impl {
    static constexpr int BUF_SAMPLES = 4096;
    static constexpr int MAX_CACHED_SFX = 18;
    static constexpr int SFX_CH_START = 1;
    static constexpr int SFX_CH_COUNT = 3; // NDSP Channel 1, 2, 3

    OggVorbis_File vf{};
    bool vf_open = false;
    bool eofReached = false;
    bool playingFromPlaylist = false;
    ndspWaveBuf bgmWaveBuf[2]{};
    int16_t* bgmPcmBuf[2] = {nullptr, nullptr};
    int bgmChannels = 2;
    int bgmRate = 44100;

    ndspWaveBuf sfxWaveBuf[SFX_CH_COUNT]{};
    int nextSfxCh = 0;
    std::unordered_map<std::string, CachedSfx> sfxCache;

    void fillBgmBuffer(int idx, bool autoAdvance) {
        if (!vf_open || eofReached) return;
        int16_t* dst = bgmPcmBuf[idx];
        int bytesNeeded = BUF_SAMPLES * bgmChannels * sizeof(int16_t);
        int filled = 0;
        int bitstream = 0;
        while (filled < bytesNeeded) {
            long ret = ov_read(&vf, reinterpret_cast<char*>(dst) + filled, bytesNeeded - filled, &bitstream);
            if (ret == 0) {
                if (autoAdvance && playingFromPlaylist) {
                    eofReached = true;
                    break;
                }
                ov_pcm_seek(&vf, 0);
            } else if (ret < 0) {
                break;
            } else {
                filled += static_cast<int>(ret);
            }
        }
        if (filled > 0) {
            bgmWaveBuf[idx].nsamples = filled / (bgmChannels * sizeof(int16_t));
            DSP_FlushDataCache(dst, filled);
            ndspChnWaveBufAdd(0, &bgmWaveBuf[idx]);
        }
    }

    void clearSfxCache() {
        for (int c = 0; c < SFX_CH_COUNT; ++c) {
            ndspChnWaveBufClear(SFX_CH_START + c);
        }
        for (auto& kv : sfxCache) {
            if (kv.second.pcm) linearFree(kv.second.pcm);
        }
        sfxCache.clear();
    }

    const CachedSfx* loadOrGetSfx(const std::string& baseDir, const std::string& name) {
        auto it = sfxCache.find(name);
        if (it != sfxCache.end()) {
            return it->second.pcm ? &it->second : nullptr;
        }
        if (sfxCache.size() >= MAX_CACHED_SFX) {
            clearSfxCache();
        }

        std::string path = baseDir + "/sfx/" + name + ".ogg";
        FILE* f = std::fopen(path.c_str(), "rb");
        if (!f) {
            sfxCache[name] = CachedSfx{};
            return nullptr;
        }

        OggVorbis_File svf{};
        if (ov_open(f, &svf, nullptr, 0) < 0) {
            std::fclose(f);
            sfxCache[name] = CachedSfx{};
            return nullptr;
        }

        vorbis_info* vi = ov_info(&svf, -1);
        int ch = vi ? vi->channels : 1;
        int rate = vi ? static_cast<int>(vi->rate) : 44100;
        ogg_int64_t totalSamples = ov_pcm_total(&svf, -1);
        // 限制单条音效上限 2.5 秒防止异常大文件占内存
        if (totalSamples <= 0 || totalSamples > rate * 3) {
            totalSamples = rate * 2;
        }

        size_t totalBytes = static_cast<size_t>(totalSamples) * ch * sizeof(int16_t);
        int16_t* buf = static_cast<int16_t*>(linearAlloc(totalBytes));
        if (!buf) {
            ov_clear(&svf);
            return nullptr;
        }

        size_t pos = 0;
        int bs = 0;
        while (pos < totalBytes) {
            long r = ov_read(&svf, reinterpret_cast<char*>(buf) + pos,
                             static_cast<int>(totalBytes - pos), &bs);
            if (r <= 0) break;
            pos += static_cast<size_t>(r);
        }
        ov_clear(&svf);

        DSP_FlushDataCache(buf, pos);
        CachedSfx item{};
        item.pcm = buf;
        item.nsamples = pos / (ch * sizeof(int16_t));
        item.channels = ch;
        item.rate = rate;
        sfxCache[name] = item;
        return &sfxCache[name];
    }
};
#endif

AudioPlayer::~AudioPlayer() {
    shutdown();
}

void AudioPlayer::loadPlaylist() {
    m_playlist.clear();
    // 过滤非点唱机曲目的短过场/启动音效/拆段重复文件（仍可通过 playBgm 直接按文件名播放）
    static const char* kSkipFromJukebox[] = {
        "calicomp_startup",
        "calicomp_shutdown",
        "safe_haven_intro",
        "safe_haven_loop",
        "friendly_conversation_loop",
        "another_satisfied_customer_loop",
        "transition_1",
        "transition_2",
        "better_luck_next_time",
        "ambient_sound",
        "intro_edit",
        "introsong",
    };
    auto isSkipped = [&](const std::string& f) {
        for (const char* s : kSkipFromJukebox) {
            if (f == s) return true;
        }
        return false;
    };

    std::ifstream ifs(m_baseDir + "/bgm/playlist.txt");
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        size_t sep = line.find('|');
        if (sep != std::string::npos) {
            std::string file = line.substr(0, sep);
            if (!isSkipped(file)) {
                m_playlist.push_back({ file, line.substr(sep + 1) });
            }
        }
    }
    if (m_playlist.empty()) {
        m_playlist.push_back({ "every_day_is_night", "Every Day is Night" });
        m_playlist.push_back({ "welcome_to_valhalla", "Welcome to VA-11 HALL-A" });
        m_playlist.push_back({ "commencing_simulation", "Commencing Simulation" });
    }
}

bool AudioPlayer::init(const std::string& baseDir) {
    m_baseDir = baseDir;
    loadPlaylist();

#ifdef ENABLE_OGG_AUDIO
    if (R_FAILED(ndspInit())) {
        // 兼容未放置 sdmc:/3ds/dspfirm.cdc 的 Azahar / Citra HLE 模拟器：
        // 构造满足 DSP1 头结构与段 SHA-256 校验（1 个空段）的 0x300 字节占位固件重试；
        // Azahar/Citra HLE 不依赖 DSP 机器码，校验通过后即可直接正常发声；
        // 实机若未导出 DSP 固件会因 RSA 签名校验安全返回失败，不影响稳定性。
        alignas(4) static u8 kHleDummyDsp[0x300] = {0};
        static constexpr u8 kSha256Empty[32] = {
            0xE3, 0xB0, 0xC4, 0x42, 0x98, 0xFC, 0x1C, 0x14,
            0x9A, 0xFB, 0xF4, 0xC8, 0x99, 0x6F, 0xB9, 0x24,
            0x27, 0xAE, 0x41, 0xE4, 0x64, 0x9B, 0x93, 0x4C,
            0xA4, 0x95, 0x99, 0x1B, 0x78, 0x52, 0xB8, 0x55
        };
        kHleDummyDsp[0x100] = 'D';
        kHleDummyDsp[0x101] = 'S';
        kHleDummyDsp[0x102] = 'P';
        kHleDummyDsp[0x103] = '1';
        kHleDummyDsp[0x104] = 0x00;
        kHleDummyDsp[0x105] = 0x03; // binary_size = 0x300
        kHleDummyDsp[0x10E] = 1;    // num_segments = 1 (offset=0, size=0)
        std::memcpy(&kHleDummyDsp[0x130], kSha256Empty, sizeof(kSha256Empty));

        ndspUseComponent(kHleDummyDsp, sizeof(kHleDummyDsp), 0xFF, 0xFF);
        if (R_FAILED(ndspInit())) {
            ndspUseComponent(nullptr, 0, 0, 0);
            m_initialized = false;
            return false;
        }
    }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    m_impl = new Impl();
    size_t bufBytes = Impl::BUF_SAMPLES * 2 * sizeof(int16_t);
    for (int i = 0; i < 2; ++i) {
        m_impl->bgmPcmBuf[i] = static_cast<int16_t*>(linearAlloc(bufBytes));
        std::memset(&m_impl->bgmWaveBuf[i], 0, sizeof(ndspWaveBuf));
        m_impl->bgmWaveBuf[i].data_vaddr = m_impl->bgmPcmBuf[i];
        m_impl->bgmWaveBuf[i].status = NDSP_WBUF_FREE;
    }
    m_initialized = true;
    return true;
#else
    m_initialized = false;
    return false;
#endif
}

void AudioPlayer::shutdown() {
#ifdef ENABLE_OGG_AUDIO
    stopBgm();
    if (m_impl) {
        m_impl->clearSfxCache();
        for (int i = 0; i < 2; ++i) {
            if (m_impl->bgmPcmBuf[i]) linearFree(m_impl->bgmPcmBuf[i]);
        }
        delete m_impl;
        m_impl = nullptr;
    }
    if (m_initialized) {
        ndspExit();
        m_initialized = false;
    }
#endif
}

void AudioPlayer::playBgm(const std::string& trackName) {
    for (size_t i = 0; i < m_playlist.size(); ++i) {
        if (m_playlist[i].file == trackName) {
            playTrackIndex(static_cast<int>(i));
            return;
        }
    }
    // 歌单未命中也尝试直接播放同名文件
    m_currentTrackTitle = trackName;
#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized || !m_impl) return;
    stopBgm();
    std::string path = m_baseDir + "/bgm/" + trackName + ".ogg";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    if (ov_open(f, &m_impl->vf, nullptr, 0) < 0) {
        std::fclose(f);
        return;
    }
    vorbis_info* vi = ov_info(&m_impl->vf, -1);
    m_impl->bgmChannels = vi ? vi->channels : 2;
    m_impl->bgmRate = vi ? static_cast<int>(vi->rate) : 44100;
    m_impl->vf_open = true;
    m_impl->eofReached = false;
    m_impl->playingFromPlaylist = false;
    m_paused = false;

    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, static_cast<float>(m_impl->bgmRate));
    ndspChnSetFormat(0, m_impl->bgmChannels == 1 ? NDSP_FORMAT_MONO_PCM16 : NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = {0};
    mix[0] = 0.78f;
    mix[1] = 0.78f;
    ndspChnSetMix(0, mix);

    m_impl->fillBgmBuffer(0, false);
    m_impl->fillBgmBuffer(1, false);
#endif
}

void AudioPlayer::playTrackIndex(int index) {
    if (m_playlist.empty()) return;
    int n = static_cast<int>(m_playlist.size());
    index = ((index % n) + n) % n;
    m_currentTrackIdx = index;
    m_currentTrackTitle = m_playlist[index].title;

#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized || !m_impl) return;
    stopBgm();
    std::string path = m_baseDir + "/bgm/" + m_playlist[index].file + ".ogg";
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return;
    if (ov_open(f, &m_impl->vf, nullptr, 0) < 0) {
        std::fclose(f);
        return;
    }
    vorbis_info* vi = ov_info(&m_impl->vf, -1);
    m_impl->bgmChannels = vi ? vi->channels : 2;
    m_impl->bgmRate = vi ? static_cast<int>(vi->rate) : 44100;
    m_impl->vf_open = true;
    m_impl->eofReached = false;
    m_impl->playingFromPlaylist = true;
    m_paused = false;

    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, static_cast<float>(m_impl->bgmRate));
    ndspChnSetFormat(0, m_impl->bgmChannels == 1 ? NDSP_FORMAT_MONO_PCM16 : NDSP_FORMAT_STEREO_PCM16);
    float mix[12] = {0};
    mix[0] = 0.78f;
    mix[1] = 0.78f;
    ndspChnSetMix(0, mix);

    m_impl->fillBgmBuffer(0, m_autoAdvance);
    m_impl->fillBgmBuffer(1, m_autoAdvance);
#endif
}

void AudioPlayer::nextTrack() {
    playTrackIndex(m_currentTrackIdx + 1);
}

void AudioPlayer::prevTrack() {
    playTrackIndex(m_currentTrackIdx - 1);
}

void AudioPlayer::togglePause() {
#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized) return;
    m_paused = !m_paused;
    ndspChnSetPaused(0, m_paused);
#endif
}

void AudioPlayer::stopBgm() {
#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized || !m_impl) return;
    ndspChnWaveBufClear(0);
    m_impl->bgmWaveBuf[0].status = NDSP_WBUF_FREE;
    m_impl->bgmWaveBuf[1].status = NDSP_WBUF_FREE;
    m_impl->eofReached = false;
    if (m_impl->vf_open) {
        ov_clear(&m_impl->vf);
        m_impl->vf_open = false;
    }
#endif
}

void AudioPlayer::playSfx(const std::string& sfxName) {
#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized || !m_impl || !m_sfxEnabled) return;
    const CachedSfx* sfx = m_impl->loadOrGetSfx(m_baseDir, sfxName);
    if (!sfx || !sfx->pcm || sfx->nsamples == 0) return;

    int slot = m_impl->nextSfxCh;
    m_impl->nextSfxCh = (m_impl->nextSfxCh + 1) % Impl::SFX_CH_COUNT;
    int ch = Impl::SFX_CH_START + slot;

    ndspChnWaveBufClear(ch);
    ndspChnReset(ch);
    ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
    ndspChnSetRate(ch, static_cast<float>(sfx->rate));
    ndspChnSetFormat(ch, sfx->channels == 1 ? NDSP_FORMAT_MONO_PCM16 : NDSP_FORMAT_STEREO_PCM16);

    float mix[12] = {0};
    mix[0] = 0.45f;
    mix[1] = 0.45f;
    ndspChnSetMix(ch, mix);

    ndspWaveBuf& wb = m_impl->sfxWaveBuf[slot];
    std::memset(&wb, 0, sizeof(ndspWaveBuf));
    wb.data_vaddr = sfx->pcm;
    wb.nsamples = static_cast<u32>(sfx->nsamples);
    wb.looping = false;
    ndspChnWaveBufAdd(ch, &wb);
#else
    (void)sfxName;
#endif
}

void AudioPlayer::update() {
#ifdef ENABLE_OGG_AUDIO
    if (!m_initialized || !m_impl || !m_impl->vf_open || m_paused) return;
    if (m_impl->eofReached) {
        auto isIdle = [](u8 st) { return st == NDSP_WBUF_DONE || st == NDSP_WBUF_FREE; };
        if (isIdle(m_impl->bgmWaveBuf[0].status) && isIdle(m_impl->bgmWaveBuf[1].status)) {
            playTrackIndex(m_currentTrackIdx + 1);
        }
        return;
    }
    for (int i = 0; i < 2; ++i) {
        if (m_impl->bgmWaveBuf[i].status == NDSP_WBUF_DONE) {
            m_impl->fillBgmBuffer(i, m_autoAdvance);
        }
    }
#endif
}

} // namespace vh
