#pragma once

#include "types.hpp"
#include <string>
#include <vector>

namespace vh {

/**
 * 3DS 多通道 OGG 音频与点唱机引擎（基于 NDSP + libvorbisidec）
 * - Channel 0：流式双缓冲循环播放 BGM（支持 80 首原声歌单切歌、暂停、静音）
 * - Channel 1~3：LRU 短音效 PCM 缓存并发播放（加基酒/加冰/陈化/摇酒完成/上酒/翻页/按键全音效）
 */
class AudioPlayer {
public:
    AudioPlayer() = default;
    ~AudioPlayer();

    bool init(const std::string& baseDir);
    void shutdown();

    // 播放指定文件名或歌单索引的 BGM
    void playBgm(const std::string& trackName);
    void playTrackIndex(int index);
    void nextTrack();
    void prevTrack();
    void togglePause();
    void stopBgm();
    void setAutoAdvance(bool enabled) { m_autoAdvance = enabled; }
    bool isAutoAdvance() const { return m_autoAdvance; }

    // SFX 多通道并发播放与开关
    void playSfx(const std::string& sfxName);
    void setSfxEnabled(bool enabled) { m_sfxEnabled = enabled; }
    bool isSfxEnabled() const { return m_sfxEnabled; }

    // 每帧填充 BGM 双缓冲
    void update();

    bool isAudioEnabled() const { return m_initialized; }
    bool isPaused() const { return m_paused; }
    int currentTrackIndex() const { return m_currentTrackIdx; }
    const std::string& currentTrackTitle() const { return m_currentTrackTitle; }
    const std::vector<BgmTrackInfo>& playlist() const { return m_playlist; }

private:
    void loadPlaylist();

    std::string m_baseDir;
    std::vector<BgmTrackInfo> m_playlist;
    int m_currentTrackIdx = 0;
    std::string m_currentTrackTitle = "无音乐";
    bool m_initialized = false;
    bool m_paused = false;
    bool m_sfxEnabled = false;
    bool m_autoAdvance = true;

#ifdef ENABLE_OGG_AUDIO
    struct Impl;
    Impl* m_impl = nullptr;
#endif
};

} // namespace vh
