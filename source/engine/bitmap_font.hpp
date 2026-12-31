#pragma once

#include <citro2d.h>
#include <cstdint>
#include <string>
#include <vector>

namespace vh {

struct VFontGlyph {
    uint32_t codepoint;
    uint16_t x;
    uint16_t y;
    uint8_t advance;
    uint8_t pad[3];
};

/**
 * 3DS 240p 专用 12px 点阵中文字库渲染器 (.vfont)
 * - 整部《VA-11 Hall-A》官中剧本 + UI 共 ~3000 字仅占 256KB GPU_A4 显存
 * - 支持 UTF-8 解码、原版颜色标签、自动按像素宽度换行、逐字打字机截取
 */
class BitmapFont {
public:
    BitmapFont() = default;
    ~BitmapFont();

    bool load(const std::string& path);
    void unload();
    bool isLoaded() const { return m_loaded; }

    uint16_t lineHeight() const { return m_lineHeight; }
    uint16_t cellSize() const { return m_cellSize; }

    // 测量单行 UTF-8 文本像素宽度
    int measureWidth(const std::string& utf8) const;

    // 简单绘制单行 UTF-8 文本
    void drawText(float x, float y, float z, uint32_t color, const std::string& utf8, float scale = 1.0f) const;

    // 绘制支持自动换行与打字机字符数限制的富文本（支持颜色段）
    struct ColorSpan {
        std::string text;
        uint32_t color;
    };
    void drawRichWrapped(
        float x, float y, float z, float maxWidth,
        const std::vector<ColorSpan>& spans,
        int maxCodepoints = -1,
        int maxLines = 4
    ) const;

    // 将原版 [C:xx] 颜色编号转换为 3DS C2D_Color32 颜色值
    static uint32_t resolveColorCode(const std::string& code);

    // 统计 UTF-8 字符串中的 Unicode 字符数量
    static int countCodepoints(const std::string& utf8);

private:
    const VFontGlyph* findGlyph(uint32_t cp) const;
    static uint32_t nextUtf8(const std::string& s, size_t& i);

    C3D_Tex m_tex{};
    uint16_t m_cellSize = 12;
    uint16_t m_lineHeight = 14;
    uint16_t m_texW = 1024;
    uint16_t m_texH = 512;
    std::vector<VFontGlyph> m_glyphs;
    bool m_loaded = false;
};

} // namespace vh
