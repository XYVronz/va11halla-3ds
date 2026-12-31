#pragma once

#include <citro2d.h>
#include <cstdint>
#include <string>
#include <unordered_map>

namespace vh {

struct VTexSprite {
    C3D_Tex tex{};
    Tex3DS_SubTexture subtex{};
    C2D_Image image{};
    uint16_t orig_w = 0;
    uint16_t orig_h = 0;
    int16_t origin_x = 0;
    int16_t origin_y = 0;
    bool loaded = false;
};

/**
 * 轻量 .vtex 硬件纹理加载器与缓存管理器
 * 针对 Old 3DS 64MB 内存优化：按需从 SD 卡 / RomFS 读取已预做 Morton Swizzle 的纹理，
 * 零 PNG 解码开销，并支持场景切换时一键释放非驻留立绘内存。
 */
class AssetLoader {
public:
    AssetLoader() = default;
    ~AssetLoader();

    // 初始化资源根目录（自动探测 sdmc:/3ds/va11halla 或 romfs:/）
    bool init();

    // 获取资源文件路径（如 "scripts/tutorial.txt"）
    std::string resolvePath(const std::string& relPath) const;

    // 加载或命中缓存的 .vtex 精灵（name 不含 .vtex 后缀，如 "barground"、"gil_spr"）
    // persistent = true 表示常驻内存（UI、基酒、酒杯），false 表示可随场景清理（立绘）
    const VTexSprite* getSprite(const std::string& name, bool persistent = false);

    // 释放所有非常驻缓存（切换章节/顾客时调用，确保 Old 3DS 内存安全）
    void clearTransient();

    // 释放全部纹理
    void shutdown();

    const std::string& baseDir() const { return m_baseDir; }

private:
    bool loadVTexFile(const std::string& fullPath, VTexSprite& out);

    std::string m_baseDir;
    std::unordered_map<std::string, VTexSprite> m_persistent;
    std::unordered_map<std::string, VTexSprite> m_transient;
};

} // namespace vh
