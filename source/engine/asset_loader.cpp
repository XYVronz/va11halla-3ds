#include "asset_loader.hpp"

#include <cstdio>
#include <cstring>
#include <3ds.h>

namespace vh {

#pragma pack(push, 1)
struct VTexHeader {
    char magic[4];
    uint16_t version;
    uint16_t format; // 0=RGBA8, 1=RGBA5551, 2=A4
    uint16_t orig_w;
    uint16_t orig_h;
    uint16_t tex_w;
    uint16_t tex_h;
    int16_t origin_x;
    int16_t origin_y;
    uint32_t data_size;
};
#pragma pack(pop)

AssetLoader::~AssetLoader() {
    shutdown();
}

bool AssetLoader::init() {
    // 优先读取 CIA 内置 RomFS（单文件独立版零外置资源即可运行），
    // 若未内置 RomFS 则自动回退到 SD 卡 sdmc:/3ds/va11halla
    const char* candidates[] = {
        "romfs:",
        "sdmc:/3ds/va11halla",
        "."
    };
    for (const char* dir : candidates) {
        std::string test = std::string(dir) + "/font/cn12.vfont";
        FILE* f = std::fopen(test.c_str(), "rb");
        if (f) {
            std::fclose(f);
            m_baseDir = dir;
            return true;
        }
    }
    m_baseDir = "romfs:";
    return false;
}

std::string AssetLoader::resolvePath(const std::string& relPath) const {
    return m_baseDir + "/" + relPath;
}

bool AssetLoader::loadVTexFile(const std::string& fullPath, VTexSprite& out) {
    FILE* f = std::fopen(fullPath.c_str(), "rb");
    if (!f) return false;

    VTexHeader hdr{};
    if (std::fread(&hdr, sizeof(hdr), 1, f) != 1) {
        std::fclose(f);
        return false;
    }
    if (std::memcmp(hdr.magic, "VTEX", 4) != 0 || hdr.version != 1) {
        std::fclose(f);
        return false;
    }

    GPU_TEXCOLOR gpuFmt = GPU_RGBA5551;
    if (hdr.format == 0) gpuFmt = GPU_RGBA8;
    else if (hdr.format == 1) gpuFmt = GPU_RGBA5551;
    else if (hdr.format == 2) gpuFmt = GPU_A4;

    if (!C3D_TexInit(&out.tex, hdr.tex_w, hdr.tex_h, gpuFmt)) {
        std::fclose(f);
        return false;
    }
    // 像素美术使用最近邻过滤，保持 240p 锐利边缘
    C3D_TexSetFilter(&out.tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&out.tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    if (std::fread(out.tex.data, 1, hdr.data_size, f) != hdr.data_size) {
        C3D_TexDelete(&out.tex);
        std::fclose(f);
        return false;
    }
    std::fclose(f);

    // 刷入 GPU 可见内存
    GSPGPU_FlushDataCache(out.tex.data, hdr.data_size);

    out.orig_w = hdr.orig_w;
    out.orig_h = hdr.orig_h;
    out.origin_x = hdr.origin_x;
    out.origin_y = hdr.origin_y;

    out.subtex.width  = hdr.orig_w;
    out.subtex.height = hdr.orig_h;
    out.subtex.left   = 0.0f;
    out.subtex.right  = static_cast<float>(hdr.orig_w) / static_cast<float>(hdr.tex_w);
    out.subtex.top    = 1.0f;
    out.subtex.bottom = 1.0f - static_cast<float>(hdr.orig_h) / static_cast<float>(hdr.tex_h);

    out.image.tex = &out.tex;
    out.image.subtex = &out.subtex;
    out.loaded = true;
    return true;
}

const VTexSprite* AssetLoader::getSprite(const std::string& name, bool persistent) {
    auto itP = m_persistent.find(name);
    if (itP != m_persistent.end()) return itP->second.loaded ? &itP->second : nullptr;

    auto itT = m_transient.find(name);
    if (itT != m_transient.end()) return itT->second.loaded ? &itT->second : nullptr;

    // 防止非常驻纹理在 Old 3DS 上累积过多（超过 48 张自动清理旧缓存）
    if (!persistent && m_transient.size() >= 48) {
        clearTransient();
    }

    auto& mapRef = persistent ? m_persistent : m_transient;
    VTexSprite& slot = mapRef[name];
    std::string fullPath = resolvePath("sprites/" + name + ".vtex");
    if (!loadVTexFile(fullPath, slot)) {
        slot.loaded = false;
        return nullptr;
    }
    return &slot;
}

void AssetLoader::clearTransient() {
    for (auto& kv : m_transient) {
        if (kv.second.loaded) {
            C3D_TexDelete(&kv.second.tex);
            kv.second.loaded = false;
        }
    }
    m_transient.clear();
}

void AssetLoader::shutdown() {
    clearTransient();
    for (auto& kv : m_persistent) {
        if (kv.second.loaded) {
            C3D_TexDelete(&kv.second.tex);
            kv.second.loaded = false;
        }
    }
    m_persistent.clear();
}

} // namespace vh
