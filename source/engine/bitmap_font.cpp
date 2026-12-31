#include "bitmap_font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <3ds.h>

namespace vh {

#pragma pack(push, 1)
struct VFontHeader {
    char magic[4];
    uint16_t version;
    uint16_t cell_size;
    uint16_t line_height;
    uint16_t tex_w;
    uint16_t tex_h;
    uint32_t glyph_count;
    uint32_t tex_size;
};
#pragma pack(pop)

BitmapFont::~BitmapFont() {
    unload();
}

bool BitmapFont::load(const std::string& path) {
    unload();

    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;

    VFontHeader hdr{};
    if (std::fread(&hdr, sizeof(hdr), 1, f) != 1) {
        std::fclose(f);
        return false;
    }
    if (std::memcmp(hdr.magic, "VFNT", 4) != 0 || hdr.version != 1) {
        std::fclose(f);
        return false;
    }

    m_cellSize   = hdr.cell_size;
    m_lineHeight = hdr.line_height;
    m_texW       = hdr.tex_w;
    m_texH       = hdr.tex_h;

    m_glyphs.resize(hdr.glyph_count);
    if (std::fread(m_glyphs.data(), sizeof(VFontGlyph), hdr.glyph_count, f) != hdr.glyph_count) {
        std::fclose(f);
        m_glyphs.clear();
        return false;
    }

    if (!C3D_TexInit(&m_tex, m_texW, m_texH, GPU_A4)) {
        std::fclose(f);
        m_glyphs.clear();
        return false;
    }
    C3D_TexSetFilter(&m_tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&m_tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    if (std::fread(m_tex.data, 1, hdr.tex_size, f) != hdr.tex_size) {
        C3D_TexDelete(&m_tex);
        std::fclose(f);
        m_glyphs.clear();
        return false;
    }
    std::fclose(f);

    GSPGPU_FlushDataCache(m_tex.data, hdr.tex_size);
    m_loaded = true;
    return true;
}

void BitmapFont::unload() {
    if (m_loaded) {
        C3D_TexDelete(&m_tex);
        m_glyphs.clear();
        m_loaded = false;
    }
}

uint32_t BitmapFont::nextUtf8(const std::string& s, size_t& i) {
    unsigned char c = static_cast<unsigned char>(s[i]);
    if (c < 0x80) {
        i += 1;
        return c;
    } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
        uint32_t cp = ((c & 0x1F) << 6) | (static_cast<unsigned char>(s[i + 1]) & 0x3F);
        i += 2;
        return cp;
    } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
        uint32_t cp = ((c & 0x0F) << 12)
                    | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 6)
                    | (static_cast<unsigned char>(s[i + 2]) & 0x3F);
        i += 3;
        return cp;
    } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
        uint32_t cp = ((c & 0x07) << 18)
                    | ((static_cast<unsigned char>(s[i + 1]) & 0x3F) << 12)
                    | ((static_cast<unsigned char>(s[i + 2]) & 0x3F) << 6)
                    | (static_cast<unsigned char>(s[i + 3]) & 0x3F);
        i += 4;
        return cp;
    }
    i += 1;
    return '?';
}

int BitmapFont::countCodepoints(const std::string& utf8) {
    int n = 0;
    size_t i = 0;
    while (i < utf8.size()) {
        nextUtf8(utf8, i);
        ++n;
    }
    return n;
}

const VFontGlyph* BitmapFont::findGlyph(uint32_t cp) const {
    auto it = std::lower_bound(
        m_glyphs.begin(), m_glyphs.end(), cp,
        [](const VFontGlyph& g, uint32_t v) { return g.codepoint < v; }
    );
    if (it != m_glyphs.end() && it->codepoint == cp) {
        return &(*it);
    }
    return nullptr;
}

int BitmapFont::measureWidth(const std::string& utf8) const {
    if (!m_loaded) return 0;
    int w = 0;
    size_t i = 0;
    while (i < utf8.size()) {
        uint32_t cp = nextUtf8(utf8, i);
        if (cp == '\n') break;
        const VFontGlyph* g = findGlyph(cp);
        w += g ? g->advance : (m_cellSize / 2);
    }
    return w;
}

void BitmapFont::drawText(float x, float y, float z, uint32_t color, const std::string& utf8, float scale) const {
    if (!m_loaded) return;

    C2D_ImageTint tint{};
    C2D_PlainImageTint(&tint, color, 1.0f);

    // 强制对齐整数 LCD 物理像素，彻底消除 3DS LL 下屏亚像素 .5f 导致的点阵发糊与笔画丢线！
    float baseX = std::floor(x + 0.5f);
    float cx = baseX;
    float cy = std::floor(y + 0.5f);
    const float invW = 1.0f / static_cast<float>(m_texW);
    const float invH = 1.0f / static_cast<float>(m_texH);

    size_t i = 0;
    while (i < utf8.size()) {
        uint32_t cp = nextUtf8(utf8, i);
        if (cp == '\n') {
            cx = baseX;
            cy = std::floor(cy + m_lineHeight * scale + 0.5f);
            continue;
        }
        const VFontGlyph* g = findGlyph(cp);
        if (!g) {
            cx += std::floor((m_cellSize / 2) * scale + 0.5f);
            continue;
        }
        if (cp != ' ') {
            Tex3DS_SubTexture sub{};
            sub.width  = m_cellSize;
            sub.height = m_cellSize;
            sub.left   = static_cast<float>(g->x) * invW;
            sub.right  = static_cast<float>(g->x + m_cellSize) * invW;
            sub.top    = 1.0f - static_cast<float>(g->y) * invH;
            sub.bottom = 1.0f - static_cast<float>(g->y + m_cellSize) * invH;

            C2D_Image img{const_cast<C3D_Tex*>(&m_tex), &sub};
            C2D_DrawImageAt(img, std::floor(cx + 0.5f), std::floor(cy + 0.5f), z, &tint, scale, scale);
        }
        cx += static_cast<float>(g->advance) * scale;
    }
}

void BitmapFont::drawRichWrapped(
    float x, float y, float z, float maxWidth,
    const std::vector<ColorSpan>& spans,
    int maxCodepoints,
    int maxLines
) const {
    if (!m_loaded) return;

    float baseX = std::floor(x + 0.5f);
    float cx = baseX;
    float cy = std::floor(y + 0.5f);
    int line = 0;
    int drawn = 0;

    const float invW = 1.0f / static_cast<float>(m_texW);
    const float invH = 1.0f / static_cast<float>(m_texH);

    for (const auto& span : spans) {
        C2D_ImageTint tint{};
        C2D_PlainImageTint(&tint, span.color, 1.0f);

        size_t i = 0;
        while (i < span.text.size()) {
            if (maxCodepoints >= 0 && drawn >= maxCodepoints) return;

            uint32_t cp = nextUtf8(span.text, i);
            ++drawn;

            if (cp == '\n') {
                cx = baseX;
                cy += m_lineHeight;
                if (++line >= maxLines) return;
                continue;
            }

            const VFontGlyph* g = findGlyph(cp);
            float adv = g ? static_cast<float>(g->advance) : static_cast<float>(m_cellSize / 2);

            if (cx + adv > baseX + maxWidth && cx > baseX) {
                cx = baseX;
                cy += m_lineHeight;
                if (++line >= maxLines) return;
            }

            if (g && cp != ' ') {
                Tex3DS_SubTexture sub{};
                sub.width  = m_cellSize;
                sub.height = m_cellSize;
                sub.left   = static_cast<float>(g->x) * invW;
                sub.right  = static_cast<float>(g->x + m_cellSize) * invW;
                sub.top    = 1.0f - static_cast<float>(g->y) * invH;
                sub.bottom = 1.0f - static_cast<float>(g->y + m_cellSize) * invH;

                C2D_Image img{const_cast<C3D_Tex*>(&m_tex), &sub};
                C2D_DrawImageAt(img, std::floor(cx + 0.5f), std::floor(cy + 0.5f), z, &tint, 1.0f, 1.0f);
            }
            cx += adv;
        }
    }
}

uint32_t BitmapFont::resolveColorCode(const std::string& code) {
    // 对应 VA-11 Hall-A 原版全角色对话框姓名色板 (C:12..C:59)
    if (code == "C" || code == "c") return C2D_Color32(0xF4, 0xF6, 0xFA, 0xFF); // 正文纯白
    if (code == "12" || code == "18") return C2D_Color32(0xFF, 0x8E, 0xC8, 0xFF); // Dorothy 粉红
    if (code == "13") return C2D_Color32(0xE8, 0x6F, 0xC8, 0xFF); // Jill 霓虹粉紫
    if (code == "14") return C2D_Color32(0x66, 0xCC, 0xFF, 0xFF); // Alma 天蓝
    if (code == "15") return C2D_Color32(0xFF, 0x4E, 0x6A, 0xFF); // Dana 绯红
    if (code == "16") return C2D_Color32(0xFF, 0xE2, 0x66, 0xFF); // Stella 金黄
    if (code == "17") return C2D_Color32(0xA6, 0xE3, 0xFF, 0xFF); // Sei 冰蓝
    if (code == "19") return C2D_Color32(0x6C, 0xE5, 0xB1, 0xFF); // Gillian 薄荷青
    if (code == "20") return C2D_Color32(0xFF, 0xA8, 0x4C, 0xFF); // Donovan 琥珀橙
    if (code == "21") return C2D_Color32(0xE0, 0x68, 0x88, 0xFF); // Ingram 暗红
    if (code == "22") return C2D_Color32(0x64, 0xE4, 0xDC, 0xFF); // Kim 浅青
    if (code == "23") return C2D_Color32(0xB8, 0xD8, 0x70, 0xFF); // Jamie 浅绿
    if (code == "24") return C2D_Color32(0xFF, 0x7E, 0x7E, 0xFF); // Betty 珊瑚红
    if (code == "25") return C2D_Color32(0xD4, 0xC4, 0x90, 0xFF); // Deal 淡金
    if (code == "26") return C2D_Color32(0x98, 0xB4, 0xF0, 0xFF); // Art 蓝灰
    if (code == "27") return C2D_Color32(0xFF, 0x74, 0xD4, 0xFF); // Streaming-chan 亮粉
    if (code == "28") return C2D_Color32(0x8E, 0xDC, 0xFF, 0xFF); // Taylor 浅蓝
    if (code == "29") return C2D_Color32(0xC8, 0x98, 0xFF, 0xFF); // Virgilio / Cass 淡紫
    if (code == "30") return C2D_Color32(0xA4, 0xB8, 0xCC, 0xFF); // Brian 银蓝
    if (code == "32") return C2D_Color32(0xFF, 0xC8, 0x64, 0xFF); // Rad Shiba 柴犬金
    if (code == "33") return C2D_Color32(0xD8, 0x80, 0xB0, 0xFF); // Norma 梅红
    if (code == "34") return C2D_Color32(0xFF, 0x98, 0x58, 0xFF); // Mario 橙
    if (code == "35") return C2D_Color32(0xF0, 0xB4, 0x50, 0xFF); // Nacho 金橙
    if (code == "36") return C2D_Color32(0x6E, 0xD8, 0x98, 0xFF); // Lexi 翠绿
    if (code == "37") return C2D_Color32(0xC4, 0xA4, 0xF8, 0xFF); // Jess 浅紫
    if (code == "38") return C2D_Color32(0x68, 0xF0, 0xE8, 0xFF); // TOMCAT 赛博青
    if (code == "39") return C2D_Color32(0xE8, 0xA8, 0xE8, 0xFF); // Vella 粉紫
    if (code == "40") return C2D_Color32(0xFF, 0xD4, 0x80, 0xFF); // Essentia 浅金
    if (code == "41") return C2D_Color32(0xC8, 0x82, 0xFF, 0xFF); // Anna 薰衣草紫
    if (code == "42") return C2D_Color32(0xFF, 0x70, 0xB8, 0xFF); // *Kira* Miki 偶像粉
    if (code == "43") return C2D_Color32(0x90, 0xF0, 0x98, 0xFF); // Gaby 浅绿
    if (code.size() == 2 && code[0] >= '4' && code[0] <= '5') {
        return C2D_Color32(0xFF, 0xD2, 0x78, 0xFF); // 序章柯基犬群
    }
    return C2D_Color32(0xF4, 0xF6, 0xFA, 0xFF);
}

} // namespace vh
