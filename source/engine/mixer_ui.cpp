#include "mixer_ui.hpp"
#include "recipes.hpp"

#include <citro2d.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace vh {

namespace {
// 原版暗色赛博终端配色（严格取自原版 frame_sprite / recipe_bg）
const uint32_t COL_FRAME_BG    = C2D_Color32(0x16, 0x12, 0x22, 0xFF);
const uint32_t COL_FRAME_LINE  = C2D_Color32(0x2A, 0x24, 0x3C, 0xFF);
const uint32_t COL_BLACK       = C2D_Color32(0x00, 0x00, 0x00, 0xFF);
const uint32_t COL_WHITE       = C2D_Color32(0xF4, 0xF6, 0xFA, 0xFF);
const uint32_t COL_GREY        = C2D_Color32(0x98, 0x98, 0xA4, 0xFF);
const uint32_t COL_DIM         = C2D_Color32(0x64, 0x64, 0x72, 0xFF);
const uint32_t COL_BLUE_WIN    = C2D_Color32(0x22, 0x52, 0xEE, 0xFF);
const uint32_t COL_BLUE_STRIPE = C2D_Color32(0x1B, 0x44, 0xD4, 0xFF);
const uint32_t COL_TAB_WHITE   = C2D_Color32(0xE8, 0xEC, 0xF6, 0xFF);
const uint32_t COL_TAB_STRIPE  = C2D_Color32(0xD4, 0xDA, 0xE8, 0xFF);
const uint32_t COL_CYAN        = C2D_Color32(0x56, 0xF0, 0xFF, 0xFF);
const uint32_t COL_GOLD        = C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF);
const uint32_t COL_PINK        = C2D_Color32(0xF2, 0x38, 0x68, 0xFF);
const uint32_t COL_GREEN       = C2D_Color32(0x52, 0xE6, 0x8A, 0xFF);

// 5 种基酒在 320x240 原版 bar_mixer_frame 中的 1:1 精确格子坐标 (72x57)
struct IngBoxPos {
    int x;
    int y;
    const char* label;
    uint32_t dimOutline;
};

static const IngBoxPos kIngBoxes[ING_COUNT] = {
    {  72,  76, "Adelhyde",    C2D_Color32(0x52, 0x16, 0x22, 0xFF) },
    { 147,  76, "Bronson Ext", C2D_Color32(0x52, 0x40, 0x14, 0xFF) },
    { 222,  76, "Pwd Delta",   C2D_Color32(0x16, 0x2E, 0x58, 0xFF) },
    {  72, 136, "Flanergide",  C2D_Color32(0x18, 0x4A, 0x22, 0xFF) },
    { 222, 136, "Karmotrine",  C2D_Color32(0x18, 0x4C, 0x54, 0xFF) },
};

static const char* kPulseSprites[ING_COUNT] = {
    "shakerpulse_red",
    "shakerpulse_yellow",
    "shakerpulse_blue",
    "shakerpulse_green",
    "shakerpulse_cyan",
};

// 原版官方中文分类标签（逐字取自 data.win STR[3705..3714]）
static const char* kFlavorLabels[5] = {
    "甜味饮品", "苦味饮品", "酸味饮品", "辛辣饮品", "发泡饮品"
};
static const char* kFlavorKeys[5] = {
    "甜味", "苦味", "酸味", "辣味", "清爽"
};

static const char* kTypeLabels[5] = {
    "女性化饮品", "男性化饮品", "经典饮品", "时尚饮品", "宣传饮品"
};
static const char* kTypeKeys[5] = {
    "女性化", "男性化", "经典", "优雅", "炫酷"
};

// 全部 24 款标准酒谱（按原版字母序，对应 recipes_cn_1..24）
static const DrinkId kStandardDrinks[24] = {
    DRINK_BAD_TOUCH, DRINK_BEER, DRINK_BLEEDING_JANE, DRINK_BLOOM_LIGHT,
    DRINK_BLUE_FAIRY, DRINK_BRANDTINI, DRINK_COBALT_VELVET, DRINK_CREVICE_SPIKE,
    DRINK_FLUFFY_DREAM, DRINK_FRINGE_WEAVER, DRINK_FROTHY_WATER, DRINK_GRIZZLY_TEMPLE,
    DRINK_GUT_PUNCH, DRINK_MARSBLAST, DRINK_MERCURYBLAST, DRINK_MOONBLAST,
    DRINK_PIANO_MAN, DRINK_PIANO_WOMAN, DRINK_PILE_DRIVER, DRINK_SPARKLE_STAR,
    DRINK_SUGAR_RUSH, DRINK_SUNSHINE_CLOUD, DRINK_SUPLEX, DRINK_ZEN_STAR
};

// 原版瓶装饮品（取自 data.win STR[3715..3720]）
struct BottledDrinkInfo {
    const char* name;
    const char* desc;
    const char* sprite;
};
static const BottledDrinkInfo kBottledDrinks[4] = {
    { "Absinthe",  "像呕吐物一样绿的精灵", "abs_spr" },
    { "Rum",       "祖父级的酒",           "rum_spr" },
    { "Mulan Tea", "调味茶",               "tea_spr" },
    { "A Fedora",  "内含香水和李子",       "fed_spr" },
};

void drawHollowRect(float x, float y, float w, float h, float z, uint32_t col) {
    C2D_DrawRectSolid(x, y, z, w, 1.0f, col);
    C2D_DrawRectSolid(x, y + h - 1.0f, z, w, 1.0f, col);
    C2D_DrawRectSolid(x, y, z, 1.0f, h, col);
    C2D_DrawRectSolid(x + w - 1.0f, y, z, 1.0f, h, col);
}

void drawCenteredText(const BitmapFont& font, float bx, float by, float bw, float bh, float z, uint32_t col, const std::string& text) {
    int tw = font.measureWidth(text);
    float tx = bx + (bw - tw) * 0.5f;
    float ty = by + (bh - font.lineHeight()) * 0.5f + 1.0f;
    font.drawText(tx, ty, z, col, text);
}
} // namespace

void MixerUI::resetMixer() {
    m_slots[0].reset();
    m_slots[1].reset();
    m_activeSlot = 0;
    m_pinnedRecipe = DRINK_GLITCH;
}

void MixerUI::showToast(const std::string& msg, float seconds) {
    m_toastMsg = msg;
    m_toastTimer = seconds;
}

bool MixerUI::hitRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

int MixerUI::recipeCardFrameForDrink(DrinkId id) {
    for (int i = 0; i < 24; ++i) {
        if (kStandardDrinks[i] == id) return i + 1;
    }
    return 0;
}

std::vector<DrinkId> MixerUI::drinksForFlavor(int flavorIdx) {
    std::vector<DrinkId> out;
    if (flavorIdx < 0 || flavorIdx >= 5) return out;
    for (int i = 0; i < 24; ++i) {
        const DrinkRecipe& r = RecipeEngine::getRecipe(kStandardDrinks[i]);
        if (std::strcmp(r.flavor_cn, kFlavorKeys[flavorIdx]) == 0) {
            out.push_back(kStandardDrinks[i]);
        }
    }
    return out;
}

std::vector<DrinkId> MixerUI::drinksForType(int typeIdx) {
    std::vector<DrinkId> out;
    if (typeIdx < 0 || typeIdx >= 5) return out;
    for (int i = 0; i < 24; ++i) {
        const DrinkRecipe& r = RecipeEngine::getRecipe(kStandardDrinks[i]);
        if (std::strcmp(r.type_cn, kTypeKeys[typeIdx]) == 0) {
            out.push_back(kStandardDrinks[i]);
        }
    }
    return out;
}

MixerAction MixerUI::update(
    float dt,
    u32 kDown,
    bool touchDown,
    touchPosition touch,
    bool canServe,
    AudioPlayer& audio
) {
    MixerAction act{};

    if (m_toastTimer > 0.0f) {
        m_toastTimer -= dt;
        if (m_toastTimer < 0.0f) m_toastTimer = 0.0f;
    }

    // 两个栏位各自推进摇晃与脉冲特效
    for (int s = 0; s < 2; ++s) {
        if (m_slots[s].phase == MixerPhase::SHAKING) {
            m_slots[s].shakeTime += dt;
        }
        if (m_slots[s].pulseTimer > 0.0f) {
            m_slots[s].pulseTimer -= dt;
            if (m_slots[s].pulseTimer < 0.0f) m_slots[s].pulseTimer = 0.0f;
        }
    }

    MixerSlotState& cur = m_slots[m_activeSlot];

    // 实体键快捷操作：X 开关原版蓝色 CALICOMP 酒谱；Y 重做当前栏位；R 切歌
    if (kDown & KEY_X) {
        m_tab = (m_tab == BottomTab::RECIPES) ? BottomTab::MIXER : BottomTab::RECIPES;
        audio.playSfx("pageturn");
    }
    if ((kDown & KEY_Y) && m_tab == BottomTab::MIXER) {
        cur.reset();
        audio.playSfx("cancel_sound");
    }
    if (kDown & KEY_R) {
        audio.nextTrack();
        audio.playSfx("jukechange");
        showToast("切歌：" + audio.currentTrackTitle(), 1.6f);
    }

    // 酒谱与点唱机支持方向键翻页/返回
    const int totalTracks = static_cast<int>(audio.playlist().size());
    const int maxJukePage = (totalTracks > 0) ? ((totalTracks - 1) / 6) : 0;

    if (m_tab == BottomTab::RECIPES) {
        if (m_selectedRecipe != DRINK_GLITCH) {
            int curFrame = recipeCardFrameForDrink(m_selectedRecipe);
            if (kDown & KEY_LEFT) {
                int nf = (curFrame > 1) ? curFrame - 1 : 24;
                m_selectedRecipe = kStandardDrinks[nf - 1];
                audio.playSfx("pageturn");
            } else if (kDown & KEY_RIGHT) {
                int nf = (curFrame < 24) ? curFrame + 1 : 1;
                m_selectedRecipe = kStandardDrinks[nf - 1];
                audio.playSfx("pageturn");
            }
        } else if (m_recipeSubTab == 0) {
            if (kDown & KEY_LEFT) {
                m_recipePage = (m_recipePage > 0) ? m_recipePage - 1 : 5;
                audio.playSfx("pageturn");
            } else if (kDown & KEY_RIGHT) {
                m_recipePage = (m_recipePage < 5) ? m_recipePage + 1 : 0;
                audio.playSfx("pageturn");
            }
        }
    } else if (m_tab == BottomTab::JUKEBOX) {
        if (kDown & KEY_LEFT) {
            m_jukePage = (m_jukePage > 0) ? m_jukePage - 1 : maxJukePage;
            audio.playSfx("pageturn");
        } else if (kDown & KEY_RIGHT) {
            m_jukePage = (m_jukePage < maxJukePage) ? m_jukePage + 1 : 0;
            audio.playSfx("pageturn");
        }
    }

    if (!touchDown) return act;

    int tx = touch.px;
    int ty = touch.py;

    // ================== View 1: 原版 1:1 调酒终端 ==================
    if (m_tab == BottomTab::MIXER) {
        // 1. 点击左上角蓝底 CALICOMP 1.1 猫咪徽标或左下 ▲ -> 打开原版蓝色酒谱窗口
        if (hitRect(tx, ty, 24, 2, 71, 43) || hitRect(tx, ty, 30, 196, 36, 25)) {
            m_tab = BottomTab::RECIPES;
            audio.playSfx("pageturn");
            return act;
        }

        // 2. 栏位 1 / 栏位 2 原版双槽切换 (149,47) 与 (223,47)（非调酒阶段置灰不可切）
        if (canServe) {
            if (hitRect(tx, ty, 149, 47, 71, 25)) {
                if (m_activeSlot != 0) {
                    m_activeSlot = 0;
                    audio.playSfx("buttonclick");
                }
                return act;
            }
            if (hitRect(tx, ty, 223, 47, 71, 25)) {
                if (m_activeSlot != 1) {
                    m_activeSlot = 1;
                    audio.playSfx("buttonclick");
                }
                return act;
            }
        }

        // 3. 原料添加阶段：5 种基酒 + 加冰 + 陈化（仅顾客点单/自由调酒时激活）
        if (canServe && cur.phase == MixerPhase::ADDING) {
            for (int i = 0; i < ING_COUNT; ++i) {
                if (hitRect(tx, ty, kIngBoxes[i].x, kIngBoxes[i].y, 72, 57)) {
                    if (cur.totalUnits() < MAX_MIXER_SLOTS) {
                        cur.ing[i]++;
                        cur.pulseIng = i;
                        cur.pulseTimer = 0.25f;
                        audio.playSfx("addingredient");
                    } else {
                        audio.playSfx("buttonnoclick");
                    }
                    return act;
                }
            }
            // 加冰 (32, 76, 33x57)
            if (hitRect(tx, ty, 30, 76, 37, 57)) {
                cur.iced = !cur.iced;
                audio.playSfx("iceadd");
                return act;
            }
            // 陈化 (32, 136, 33x57)
            if (hitRect(tx, ty, 30, 136, 37, 57)) {
                cur.aged = !cur.aged;
                audio.playSfx("ageadd");
                return act;
            }
        }

        // 4. 重做按钮 (72, 196, 71x25)
        if (canServe && hitRect(tx, ty, 72, 196, 71, 25)) {
            cur.reset();
            audio.playSfx("cancel_sound");
            return act;
        }

        // 5. 调制 / 停止 / 上酒按钮 (223, 196, 71x25) 或点击中央成品酒杯 (147, 136, 72x85)
        bool hitMixBtn = canServe && hitRect(tx, ty, 223, 196, 71, 25);
        bool hitShaker = canServe && hitRect(tx, ty, 147, 136, 72, 85);
        if (hitMixBtn || (cur.phase == MixerPhase::READY && hitShaker)) {
            if (cur.phase == MixerPhase::ADDING) {
                if (cur.totalUnits() > 0) {
                    cur.phase = MixerPhase::SHAKING;
                    cur.shakeTime = 0.0f;
                    audio.playSfx("buttonclick");
                } else {
                    audio.playSfx("buttonnoclick");
                }
            } else if (cur.phase == MixerPhase::SHAKING) {
                bool blended = (cur.shakeTime >= 5.0f);
                cur.readyDrink = RecipeEngine::evaluate(cur.ing, cur.aged, cur.iced, blended);
                cur.phase = MixerPhase::READY;
                audio.playSfx("mixdone");
            } else if (cur.phase == MixerPhase::READY) {
                if (canServe) {
                    act.served = true;
                    act.drink = cur.readyDrink;
                    cur.reset();
                    m_pinnedRecipe = DRINK_GLITCH;
                    audio.playSfx("glassserve");
                } else {
                    audio.playSfx("buttonnoclick");
                    showToast("请先按 A 推进到顾客点单后再上酒", 1.5f);
                }
            }
            return act;
        }

        // 6. 底部原版文字菜单条 (y: 222..240): 酒谱 | 设置 | 读取 | 点唱机 | 退出
        if (ty >= 222) {
            if (tx >= 24 && tx < 78) {
                m_tab = BottomTab::RECIPES;
                audio.playSfx("pageturn");
            } else if (tx >= 78 && tx < 132) {
                m_tab = BottomTab::MENU;
                m_menuSubMode = 1; // 设置/功能
                audio.playSfx("buttonclick");
            } else if (tx >= 132 && tx < 186) {
                m_tab = BottomTab::MENU;
                m_menuSubMode = 0; // 读取/保存
                audio.playSfx("buttonclick");
            } else if (tx >= 186 && tx < 246) {
                m_tab = BottomTab::JUKEBOX;
                audio.playSfx("buttonclick");
            } else if (tx >= 246 && tx < 298) {
                act.goTitle = true;
                audio.playSfx("cancel_sound");
            }
            return act;
        }
        return act;
    }

    // ================== View 2: 原版蓝色 CALICOMP 1.1 酒谱窗口 ==================
    if (m_tab == BottomTab::RECIPES) {
        // 顶部 4 个原版 OS 标签栏 (y: 4..23) + 右上关闭 [×]
        if (ty >= 3 && ty <= 24) {
            if (tx >= 5 && tx < 73) {
                m_recipeSubTab = 0;
                m_selectedRecipe = DRINK_GLITCH;
                audio.playSfx("pageturn");
                return act;
            } else if (tx >= 73 && tx < 141) {
                m_recipeSubTab = 1;
                m_recipeFilterIdx = -1;
                m_selectedRecipe = DRINK_GLITCH;
                audio.playSfx("pageturn");
                return act;
            } else if (tx >= 141 && tx < 209) {
                m_recipeSubTab = 2;
                m_recipeFilterIdx = -1;
                m_selectedRecipe = DRINK_GLITCH;
                audio.playSfx("pageturn");
                return act;
            } else if (tx >= 209 && tx < 285) {
                m_recipeSubTab = 3;
                m_selectedRecipe = DRINK_GLITCH;
                audio.playSfx("pageturn");
                return act;
            } else if (tx >= 285) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
                return act;
            }
        }

        // 若正在查看官方原版酒谱详情图 (recipes_cn_N.vtex)
        if (m_selectedRecipe != DRINK_GLITCH) {
            if (hitRect(tx, ty, 12, 206, 84, 24)) {
                m_selectedRecipe = DRINK_GLITCH;
                audio.playSfx("cancel_sound");
            } else if (hitRect(tx, ty, 102, 206, 116, 24)) {
                if (m_pinnedRecipe == m_selectedRecipe) {
                    m_pinnedRecipe = DRINK_GLITCH;
                    audio.playSfx("cancel_sound");
                    showToast("已取消固定配方", 1.2f);
                } else {
                    m_pinnedRecipe = m_selectedRecipe;
                    audio.playSfx("ok_sound");
                    showToast("已固定到上屏，可去调酒！", 1.4f);
                }
            } else if (hitRect(tx, ty, 224, 206, 84, 24)) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
            }
            return act;
        }

        // SubTab 0: 按名称（每页 4 款，共 6 页，对应 data.win 第 1~6 页）
        if (m_recipeSubTab == 0) {
            for (int row = 0; row < 4; ++row) {
                int idx = m_recipePage * 4 + row;
                if (idx >= 24) break;
                if (hitRect(tx, ty, 22, 56 + row * 34, 276, 30)) {
                    m_selectedRecipe = kStandardDrinks[idx];
                    audio.playSfx("buttonclick");
                    return act;
                }
            }
            if (hitRect(tx, ty, 16, 204, 80, 24)) {
                m_recipePage = (m_recipePage > 0) ? m_recipePage - 1 : 5;
                audio.playSfx("pageturn");
            } else if (hitRect(tx, ty, 224, 204, 80, 24)) {
                m_recipePage = (m_recipePage < 5) ? m_recipePage + 1 : 0;
                audio.playSfx("pageturn");
            } else if (hitRect(tx, ty, 110, 204, 100, 24)) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
            }
            return act;
        }

        // SubTab 1 (按口味) & SubTab 2 (按种类)
        if (m_recipeSubTab == 1 || m_recipeSubTab == 2) {
            if (m_recipeFilterIdx < 0) {
                // 5 项垂直分类列表（1:1 复刻原版截图排版！）
                for (int i = 0; i < 5; ++i) {
                    if (hitRect(tx, ty, 28, 62 + i * 28, 240, 24)) {
                        m_recipeFilterIdx = i;
                        audio.playSfx("buttonclick");
                        return act;
                    }
                }
                if (hitRect(tx, ty, 214, 206, 94, 22)) {
                    m_tab = BottomTab::MIXER;
                    audio.playSfx("buttonclick");
                }
            } else {
                auto list = (m_recipeSubTab == 1) ? drinksForFlavor(m_recipeFilterIdx) : drinksForType(m_recipeFilterIdx);
                for (size_t i = 0; i < list.size() && i < 6; ++i) {
                    if (hitRect(tx, ty, 24, 54 + static_cast<int>(i) * 24, 272, 22)) {
                        m_selectedRecipe = list[i];
                        audio.playSfx("buttonclick");
                        return act;
                    }
                }
                if (hitRect(tx, ty, 16, 206, 110, 22)) {
                    m_recipeFilterIdx = -1;
                    audio.playSfx("cancel_sound");
                } else if (hitRect(tx, ty, 214, 206, 94, 22)) {
                    m_tab = BottomTab::MIXER;
                    audio.playSfx("buttonclick");
                }
            }
            return act;
        }

        // SubTab 3: 瓶装饮品 (2x2 卡片)
        if (m_recipeSubTab == 3) {
            for (int i = 0; i < 4; ++i) {
                int col = i % 2;
                int row = i / 2;
                int bx = 14 + col * 148;
                int by = 62 + row * 68;
                if (hitRect(tx, ty, bx, by, 142, 62)) {
                    // 将该瓶装饮品快速装入当前栏位（使用 Beer/Frothy Water 等兼容或提示）
                    cur.reset();
                    cur.phase = MixerPhase::READY;
                    cur.readyDrink.id = (i == 2) ? DRINK_FROTHY_WATER : DRINK_BEER;
                    cur.readyDrink.is_big = false;
                    cur.readyDrink.karmotrine = (i == 2) ? 0 : 4;
                    m_tab = BottomTab::MIXER;
                    audio.playSfx("mixdone");
                    showToast(std::string("已倒好瓶装：") + kBottledDrinks[i].name, 1.8f);
                    return act;
                }
            }
            if (hitRect(tx, ty, 214, 206, 94, 22)) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
            }
        }
        return act;
    }

    // ================== View 3: 原版风格点唱机 ==================
    if (m_tab == BottomTab::JUKEBOX) {
        if (hitRect(tx, ty, 240, 4, 74, 20)) {
            m_tab = BottomTab::MIXER;
            audio.playSfx("buttonclick");
            return act;
        }
        for (int row = 0; row < 6; ++row) {
            int idx = m_jukePage * 6 + row;
            if (idx >= totalTracks) break;
            if (hitRect(tx, ty, 8, 50 + row * 25, BOT_W - 16, 23)) {
                audio.playTrackIndex(idx);
                audio.playSfx("jukeselect");
                return act;
            }
        }
        if (hitRect(tx, ty, 8, 206, 68, 26)) {
            m_jukePage = (m_jukePage > 0) ? m_jukePage - 1 : maxJukePage;
            audio.playSfx("pageturn");
        } else if (hitRect(tx, ty, 82, 206, 74, 26)) {
            audio.togglePause();
            audio.playSfx("buttonclick");
        } else if (hitRect(tx, ty, 162, 206, 76, 26)) {
            audio.setSfxEnabled(!audio.isSfxEnabled());
            if (audio.isSfxEnabled()) audio.playSfx("ok_sound");
        } else if (hitRect(tx, ty, 244, 206, 68, 26)) {
            m_jukePage = (m_jukePage < maxJukePage) ? m_jukePage + 1 : 0;
            audio.playSfx("pageturn");
        }
        return act;
    }

    // ================== View 4: 系统菜单（读取/保存、设置、章节回顾） ==================
    if (m_tab == BottomTab::MENU) {
        // 顶部子栏：读取/保存 | 设置 | 章节回顾 | 返回调酒
        if (ty >= 4 && ty <= 26) {
            if (tx < 82) {
                m_menuSubMode = 0;
                audio.playSfx("buttonclick");
                return act;
            } else if (tx < 156) {
                m_menuSubMode = 1;
                audio.playSfx("buttonclick");
                return act;
            } else if (tx < 236) {
                m_menuSubMode = 2;
                audio.playSfx("buttonclick");
                return act;
            } else {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
                return act;
            }
        }

        if (m_menuSubMode == 0) {
            for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
                int y = 34 + s * 42;
                if (s > 0 && hitRect(tx, ty, 200, y + 6, 50, 26)) {
                    act.requestSave = true;
                    act.saveSlot = s;
                    audio.playSfx("ok_sound");
                    return act;
                }
                if (hitRect(tx, ty, 256, y + 6, 50, 26)) {
                    act.requestLoad = true;
                    act.saveSlot = s;
                    audio.playSfx("ok_sound");
                    return act;
                }
            }
            if (hitRect(tx, ty, 8, 206, 304, 26)) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
            }
        } else if (m_menuSubMode == 1) {
            if (hitRect(tx, ty, 16, 40, 288, 30)) {
                audio.togglePause();
                audio.playSfx("buttonclick");
            } else if (hitRect(tx, ty, 16, 78, 288, 30)) {
                audio.setSfxEnabled(!audio.isSfxEnabled());
                if (audio.isSfxEnabled()) audio.playSfx("ok_sound");
            } else if (hitRect(tx, ty, 16, 116, 288, 30)) {
                act.toggleLog = true;
                m_tab = BottomTab::MIXER;
                audio.playSfx("logshow");
            } else if (hitRect(tx, ty, 16, 154, 140, 32)) {
                act.goRoom = true;
                audio.playSfx("door");
            } else if (hitRect(tx, ty, 164, 154, 140, 32)) {
                act.goTitle = true;
                audio.playSfx("cancel_sound");
            } else if (hitRect(tx, ty, 16, 198, 288, 28)) {
                m_tab = BottomTab::MIXER;
                audio.playSfx("buttonclick");
            }
        } else {
            // 章节回顾 5 列网格（0=序幕, 1..19=12/13..12/31, 20=自由）
            for (int i = 0; i <= DAY_FREE_MIX; ++i) {
                int col = i % 5;
                int row = i / 5;
                int bx = 8 + col * 62;
                int by = 34 + row * 38;
                if (hitRect(tx, ty, bx, by, 58, 32)) {
                    act.requestDay = true;
                    act.targetDay = i;
                    m_tab = BottomTab::MIXER;
                    resetMixer();
                    audio.playSfx("ok_sound");
                    return act;
                }
            }
        }
    }

    return act;
}

void MixerUI::renderMixerTab(AssetLoader& assets, const BitmapFont& font, bool canServe, int money) {
    // 1. 铺满 1:1 原版调酒终端底框（直接裁自 frame_sprite + recipe_bg）
    if (const VTexSprite* bg = assets.getSprite("bar_mixer_frame", true)) {
        C2D_DrawImageAt(bg->image, 0.0f, 0.0f, 0.05f, nullptr, 1.0f, 1.0f);
    } else {
        C2D_DrawRectSolid(0, 0, 0.05f, BOT_W, BOT_H, COL_FRAME_BG);
    }

    // 2. 金钱栏 ($ 0) — 位于 (26, 47, 73x20)
    char monBuf[24];
    std::snprintf(monBuf, sizeof(monBuf), "$ %d", money);
    font.drawText(31.0f, 51.0f, 0.25f, COL_WHITE, monBuf);

    // 3. 栏位 1 / 栏位 2 原版双槽按钮（非点单对话阶段严格按原版全部显示灰色 slotout！）
    const char* slotLabels[2] = { "栏位 1", "栏位 2" };
    const int slotXs[2] = { 149, 223 };
    for (int s = 0; s < 2; ++s) {
        const char* sprName = "slotout";
        if (canServe) {
            if (m_slots[s].phase == MixerPhase::READY) sprName = "slotdone";
            else if (s == m_activeSlot) sprName = "slotsprite";
        }

        if (const VTexSprite* sp = assets.getSprite(sprName, true)) {
            C2D_DrawImageAt(sp->image, static_cast<float>(slotXs[s]), 47.0f, 0.20f, nullptr, 1.0f, 1.0f);
        }
        drawCenteredText(font, static_cast<float>(slotXs[s]), 47.0f, 71.0f, 25.0f, 0.30f, COL_BLACK, slotLabels[s]);
    }

    const MixerSlotState& cur = m_slots[m_activeSlot];
    bool canAdd = canServe && (cur.phase == MixerPhase::ADDING) && (cur.totalUnits() < MAX_MIXER_SLOTS);

    // 4. 左侧窄列：加冰 (32, 76, 33x57) + 陈化 (32, 136, 33x57)
    if (cur.iced) {
        C2D_DrawRectSolid(32, 76, 0.12f, 33, 57, C2D_Color32(0x10, 0x2E, 0x48, 0xFF));
        drawHollowRect(32, 76, 33, 57, 0.28f, COL_CYAN);
    }
    if (const VTexSprite* sp = assets.getSprite("icesprite", true)) {
        C2D_ImageTint tint;
        if (!cur.iced) {
            C2D_PlainImageTint(&tint, C2D_Color32(0x00, 0x00, 0x00, 0xFF), 0.45f);
            C2D_DrawImageAt(sp->image, 32.0f, 78.0f, 0.20f, &tint, 1.0f, 1.0f);
        } else {
            C2D_DrawImageAt(sp->image, 32.0f, 78.0f, 0.20f, nullptr, 1.0f, 1.0f);
        }
    }
    drawCenteredText(font, 32.0f, 76.0f, 33.0f, 16.0f, 0.30f, cur.iced ? COL_CYAN : COL_WHITE, "加冰");

    if (cur.aged) {
        C2D_DrawRectSolid(32, 136, 0.12f, 33, 57, C2D_Color32(0x3E, 0x2A, 0x10, 0xFF));
        drawHollowRect(32, 136, 33, 57, 0.28f, COL_GOLD);
    }
    if (const VTexSprite* sp = assets.getSprite("agesprite", true)) {
        C2D_ImageTint tint;
        if (!cur.aged) {
            C2D_PlainImageTint(&tint, C2D_Color32(0x00, 0x00, 0x00, 0xFF), 0.45f);
            C2D_DrawImageAt(sp->image, 32.0f, 138.0f, 0.20f, &tint, 1.0f, 1.0f);
        } else {
            C2D_DrawImageAt(sp->image, 32.0f, 138.0f, 0.20f, nullptr, 1.0f, 1.0f);
        }
    }
    drawCenteredText(font, 32.0f, 136.0f, 33.0f, 16.0f, 0.30f, cur.aged ? COL_GOLD : COL_WHITE, "陈化");

    // 5. 2x3 原版五基酒格（每格 72x57，内含原版英文名 + 20x38 易拉罐 + 2x5=10 枚原版小刻度框！）
    for (int i = 0; i < ING_COUNT; ++i) {
        Ingredient ing = static_cast<Ingredient>(i);
        int bx = kIngBoxes[i].x;
        int by = kIngBoxes[i].y;
        uint32_t brightCol = RecipeEngine::ingredientColor(ing);
        uint32_t dimCol = kIngBoxes[i].dimOutline;

        font.drawText(static_cast<float>(bx + 3), static_cast<float>(by + 2), 0.25f,
                      canAdd ? COL_WHITE : COL_GREY, kIngBoxes[i].label);

        std::string sprName = RecipeEngine::ingredientSprite(ing);
        if (!canAdd) sprName += "_off";
        if (const VTexSprite* sp = assets.getSprite(sprName, true)) {
            C2D_DrawImageAt(sp->image, static_cast<float>(bx + 3), static_cast<float>(by + 17), 0.22f, nullptr, 1.0f, 1.0f);
        }

        // 2 行 x 5 列 = 10 个竖条方框 (8x17, 步距 9x18)，像素级还原原版截图！
        int cnt = cur.ing[i];
        for (int row = 0; row < 2; ++row) {
            for (int col = 0; col < 5; ++col) {
                int slotIdx = row * 5 + col;
                float sx = static_cast<float>(bx + 26 + col * 9);
                float sy = static_cast<float>(by + 17 + row * 18);
                if (slotIdx < cnt) {
                    C2D_DrawRectSolid(sx, sy, 0.22f, 8.0f, 17.0f, brightCol);
                    if (slotIdx < cnt - 10) {
                        // 大杯超过 10 份时内嵌白芯提示双倍
                        C2D_DrawRectSolid(sx + 2.0f, sy + 3.0f, 0.25f, 4.0f, 11.0f, COL_WHITE);
                    }
                } else {
                    drawHollowRect(sx, sy, 8.0f, 17.0f, 0.22f, dimCol);
                }
            }
        }
    }

    // 6. 中央摇酒器 / 成品展示格 (147, 136, 72x85)
    if (cur.phase == MixerPhase::READY) {
        const DrinkRecipe& rec = RecipeEngine::getRecipe(cur.readyDrink.id);
        if (const VTexSprite* sp = assets.getSprite(rec.sprite_name, true)) {
            C2D_DrawImageAt(sp->image, 147.0f + (72.0f - sp->orig_w) * 0.5f, 144.0f, 0.25f, nullptr, 1.0f, 1.0f);
        }
        // 下方白框状态槽 (149, 204, 68x15) 显示原版英文酒名（绝不汉化！）
        C2D_DrawRectSolid(149, 204, 0.20f, 68, 15, COL_BLACK);
        drawHollowRect(149, 204, 68, 15, 0.28f, (cur.readyDrink.id == DRINK_GLITCH) ? COL_PINK : COL_CYAN);
        std::string lbl = (cur.readyDrink.is_big ? "Big " : "") + std::string(rec.name_en);
        int rawW = font.measureWidth(lbl);
        float sc = (rawW > 64) ? (64.0f / static_cast<float>(rawW)) : 1.0f;
        float tx = 149.0f + (68.0f - rawW * sc) * 0.5f;
        float ty = 204.0f + (15.0f - font.lineHeight() * sc) * 0.5f + 0.5f;
        font.drawText(tx, ty, 0.30f, (cur.readyDrink.id == DRINK_GLITCH) ? COL_PINK : COL_WHITE, lbl, sc);
    } else {
        float offX = 0.0f;
        float offY = 0.0f;
        bool blendedNow = (cur.phase == MixerPhase::SHAKING && cur.shakeTime >= 5.0f);
        if (cur.phase == MixerPhase::SHAKING) {
            float freq = blendedNow ? 48.0f : 24.0f;
            float amp  = blendedNow ? 4.5f  : 2.5f;
            offX = std::sin(cur.shakeTime * freq) * amp;
            offY = std::cos(cur.shakeTime * freq * 1.3f) * (amp * 0.5f);
        }

        // 添加或摇晃时的脉冲光效
        const char* pulseName = nullptr;
        if (cur.phase == MixerPhase::SHAKING) {
            pulseName = blendedNow ? "shakerpulse_cyan" : "shakerpulse_white";
        } else if (cur.pulseTimer > 0.0f && cur.pulseIng >= 0 && cur.pulseIng < ING_COUNT) {
            pulseName = kPulseSprites[cur.pulseIng];
        }
        if (pulseName) {
            if (const VTexSprite* pulse = assets.getSprite(pulseName, true)) {
                C2D_DrawImageAt(pulse->image, 147.0f + offX, 135.0f + offY, 0.18f, nullptr, 1.0f, 1.0f);
            }
        }
        if (const VTexSprite* shaker = assets.getSprite("shaker_spr", true)) {
            C2D_DrawImageAt(shaker->image, 147.0f + offX, 135.0f + offY, 0.25f, nullptr, 1.0f, 1.0f);
        }

        // 下方原版白框状态条 (149, 204, 68x15)
        C2D_DrawRectSolid(149, 204, 0.20f, 68, 15, COL_BLACK);
        drawHollowRect(149, 204, 68, 15, 0.28f, COL_WHITE);
        if (cur.phase == MixerPhase::SHAKING) {
            float ratio = cur.shakeTime / 5.0f;
            if (ratio > 1.0f) ratio = 1.0f;
            uint32_t barCol = blendedNow ? COL_CYAN : COL_PINK;
            C2D_DrawRectSolid(151.0f, 206.0f, 0.24f, 64.0f * ratio, 11.0f, barCol);
            char tbuf[16];
            std::snprintf(tbuf, sizeof(tbuf), blendedNow ? "已调和" : "%.1fs", cur.shakeTime);
            drawCenteredText(font, 149.0f, 204.0f, 68.0f, 15.0f, 0.30f, COL_WHITE, tbuf);
        } else {
            // 20 格彩色容量进度条（空时保留原版纯黑框）
            int total = cur.totalUnits();
            if (total > 0) {
                int drawn = 0;
                for (int ing = 0; ing < ING_COUNT; ++ing) {
                    uint32_t c = RecipeEngine::ingredientColor(static_cast<Ingredient>(ing));
                    for (int k = 0; k < cur.ing[ing] && drawn < MAX_MIXER_SLOTS; ++k) {
                        C2D_DrawRectSolid(152.0f + drawn * 3.1f, 207.0f, 0.24f, 2.4f, 9.0f, c);
                        drawn++;
                    }
                }
            }
        }
    }

    // 7. 重做按钮 (72, 196, 71x25) — 点单时橙色 resetsprite，非点单对话时严格按原版灰色 slotout！
    if (const VTexSprite* rst = assets.getSprite(canServe ? "resetsprite" : "slotout", true)) {
        C2D_DrawImageAt(rst->image, 72.0f, 196.0f, 0.22f, nullptr, 1.0f, 1.0f);
    }
    drawCenteredText(font, 72.0f, 196.0f, 71.0f, 25.0f, 0.30f, COL_BLACK, "重做");

    // 8. 调制 / 停止 / 上酒按钮 (223, 196, 71x25) — 非点单对话时严格按原版灰色 slotout！
    const char* mixSpr = canServe ? "mixspriteno" : "slotout";
    const char* mixLbl = "调制";
    bool dimMix = false;
    if (canServe) {
        if (cur.phase == MixerPhase::ADDING) {
            mixSpr = "mixspriteno";
            mixLbl = "调制";
            dimMix = (cur.totalUnits() == 0);
        } else if (cur.phase == MixerPhase::SHAKING) {
            mixSpr = "mixspriteno";
            mixLbl = "停止";
        } else if (cur.phase == MixerPhase::READY) {
            mixSpr = "mixspriteyes";
            mixLbl = "上酒";
        }
    }
    if (const VTexSprite* mx = assets.getSprite(mixSpr, true)) {
        if (dimMix) {
            C2D_ImageTint tint;
            C2D_PlainImageTint(&tint, C2D_Color32(0x00, 0x00, 0x00, 0xFF), 0.35f);
            C2D_DrawImageAt(mx->image, 223.0f, 196.0f, 0.22f, &tint, 1.0f, 1.0f);
        } else {
            C2D_DrawImageAt(mx->image, 223.0f, 196.0f, 0.22f, nullptr, 1.0f, 1.0f);
        }
    }
    drawCenteredText(font, 223.0f, 196.0f, 71.0f, 25.0f, 0.30f, COL_BLACK, mixLbl);

    // 9. 底部原版极简菜单栏 (24..295, y=224..238): 酒谱 | 设置 | 读取 | 点唱机 | 退出
    drawCenteredText(font,  24, 224, 54, 15, 0.30f, COL_CYAN, "酒谱");
    drawCenteredText(font,  78, 224, 54, 15, 0.30f, COL_GREY, "设置");
    drawCenteredText(font, 132, 224, 54, 15, 0.30f, COL_GREY, "读取");
    drawCenteredText(font, 186, 224, 60, 15, 0.30f, COL_GREY, "点唱机");
    drawCenteredText(font, 246, 224, 50, 15, 0.30f, COL_GREY, "退出");
}

void MixerUI::renderRecipesTab(AssetLoader& assets, const BitmapFont& font) {
    // 1. 原版蓝色条纹 CALICOMP OS 窗口外框 (320x240)
    C2D_DrawRectSolid(0, 0, 0.02f, BOT_W, BOT_H, COL_BLUE_WIN);
    for (int y = 0; y < BOT_H; y += 2) {
        C2D_DrawRectSolid(0, static_cast<float>(y), 0.03f, BOT_W, 1.0f, COL_BLUE_STRIPE);
    }

    // 2. 白色内框 + 纯黑主窗口区 (x=4..315, y=4..235)
    C2D_DrawRectSolid(4, 4, 0.05f, 312, 232, COL_WHITE);
    C2D_DrawRectSolid(5, 22, 0.08f, 310, 213, COL_BLACK);

    // 3. 顶部 4 个原版 OS 选项卡：按名称 | 按口味 | 按种类 | 瓶装饮品 + 右上 × 关闭按钮
    const char* tabs[4] = { "按名称", "按口味", "按种类", "瓶装饮品" };
    const int tabXs[4] = { 5, 73, 141, 209 };
    const int tabWs[4] = { 68, 68, 68, 76 };
    for (int i = 0; i < 4; ++i) {
        bool active = (m_recipeSubTab == i);
        if (active) {
            // 选中标签：纯黑底无缝融通下方内容区，白字！
            C2D_DrawRectSolid(static_cast<float>(tabXs[i]), 5.0f, 0.12f, static_cast<float>(tabWs[i]), 18.0f, COL_BLACK);
            drawCenteredText(font, static_cast<float>(tabXs[i]), 5.0f, static_cast<float>(tabWs[i]), 17.0f, 0.25f, COL_WHITE, tabs[i]);
        } else {
            // 未选中标签：白底细条纹 + 黑字！
            C2D_DrawRectSolid(static_cast<float>(tabXs[i]), 5.0f, 0.10f, static_cast<float>(tabWs[i]), 16.0f, COL_TAB_WHITE);
            for (int y = 6; y < 21; y += 2) {
                C2D_DrawRectSolid(static_cast<float>(tabXs[i]), static_cast<float>(y), 0.11f, static_cast<float>(tabWs[i]), 1.0f, COL_TAB_STRIPE);
            }
            drawCenteredText(font, static_cast<float>(tabXs[i]), 5.0f, static_cast<float>(tabWs[i]), 16.0f, 0.25f, COL_BLACK, tabs[i]);
        }
    }
    // 右上返回调酒 [×] 按钮 (286..314, y=5..20)
    C2D_DrawRectSolid(286, 5, 0.12f, 29, 16, COL_BLUE_WIN);
    drawCenteredText(font, 286, 5, 29, 16, 0.25f, COL_WHITE, "×");

    // 4. 若选中了某款饮品：1:1 原图展示官方中文酒谱卡 recipes_cn_N.vtex (315x214)！
    if (m_selectedRecipe != DRINK_GLITCH) {
        int frame = recipeCardFrameForDrink(m_selectedRecipe);
        if (frame >= 1 && frame <= 24) {
            char sprName[32];
            std::snprintf(sprName, sizeof(sprName), "recipes_cn_%d", frame);
            if (const VTexSprite* card = assets.getSprite(sprName, false)) {
                C2D_DrawImageAt(card->image, 3.0f, 22.0f, 0.18f, nullptr, 1.0f, 1.0f);
            }
        }
        const DrinkRecipe& r = RecipeEngine::getRecipe(m_selectedRecipe);
        if (const VTexSprite* bot = assets.getSprite(r.sprite_name, true)) {
            C2D_DrawImageAt(bot->image, 268.0f, 148.0f, 0.24f, nullptr, 1.0f, 1.0f);
        }
        // 底部导航条：返回 | 手动固定/取消固定配方 | 去调酒 [X]
        drawHollowRect(12, 206, 84, 22, 0.26f, COL_GREY);
        drawCenteredText(font, 12, 206, 84, 22, 0.30f, COL_WHITE, "< 返回");

        bool isPinned = (m_pinnedRecipe == m_selectedRecipe);
        drawHollowRect(102, 206, 116, 22, 0.26f, isPinned ? COL_GOLD : COL_CYAN);
        drawCenteredText(font, 102, 206, 116, 22, 0.30f, isPinned ? COL_GOLD : COL_CYAN,
                         isPinned ? "已固定 (取消)" : "固定配方");

        drawHollowRect(224, 206, 84, 22, 0.26f, COL_WHITE);
        drawCenteredText(font, 224, 206, 84, 22, 0.30f, COL_WHITE, "去调酒 [X]");
        return;
    }

    // 5. SubTab 0: 按名称搜索（每页 4 款，第 1~6 页）
    if (m_recipeSubTab == 0) {
        font.drawText(20.0f, 34.0f, 0.25f, COL_WHITE, "按名称搜索");
        char pbuf[24];
        std::snprintf(pbuf, sizeof(pbuf), "第 %d 页 / 6", m_recipePage + 1);
        font.drawText(224.0f, 34.0f, 0.25f, COL_GREY, pbuf);

        for (int row = 0; row < 4; ++row) {
            int idx = m_recipePage * 4 + row;
            if (idx >= 24) break;
            const DrinkRecipe& r = RecipeEngine::getRecipe(kStandardDrinks[idx]);
            float y = static_cast<float>(58 + row * 34);
            C2D_DrawRectSolid(20, y, 0.12f, 280, 30, C2D_Color32(0x0A, 0x0A, 0x10, 0xFF));
            drawHollowRect(20, y, 280, 30, 0.16f, C2D_Color32(0x28, 0x28, 0x38, 0xFF));
            font.drawText(30.0f, y + 9.0f, 0.25f, COL_WHITE, r.name_en);
            char price[16];
            std::snprintf(price, sizeof(price), "$%d", r.price);
            font.drawText(260.0f, y + 9.0f, 0.25f, COL_GREY, price);
        }

        drawHollowRect(16, 204, 80, 22, 0.22f, COL_GREY);
        drawCenteredText(font, 16, 204, 80, 22, 0.26f, COL_WHITE, "< 上一页");

        drawHollowRect(110, 204, 100, 22, 0.22f, COL_CYAN);
        drawCenteredText(font, 110, 204, 100, 22, 0.26f, COL_CYAN, "返回调酒 [X]");

        drawHollowRect(224, 204, 80, 22, 0.22f, COL_GREY);
        drawCenteredText(font, 224, 204, 80, 22, 0.26f, COL_WHITE, "下一页 >");
        return;
    }

    // 6. SubTab 1 (按口味) & SubTab 2 (按种类) — 像素级还原用户截图左侧页面！
    if (m_recipeSubTab == 1 || m_recipeSubTab == 2) {
        if (m_recipeFilterIdx < 0) {
            const char* hdr = (m_recipeSubTab == 1) ? "按口味搜索" : "按种类搜索";
            font.drawText(22.0f, 36.0f, 0.25f, COL_WHITE, hdr);

            const char* const* labels = (m_recipeSubTab == 1) ? kFlavorLabels : kTypeLabels;
            for (int i = 0; i < 5; ++i) {
                float y = static_cast<float>(66 + i * 28);
                font.drawText(40.0f, y, 0.25f, COL_GREY, labels[i]);
            }
            drawHollowRect(214, 206, 94, 22, 0.22f, COL_CYAN);
            drawCenteredText(font, 214, 206, 94, 22, 0.26f, COL_CYAN, "返回调酒 [X]");
        } else {
            const char* catName = (m_recipeSubTab == 1) ? kFlavorLabels[m_recipeFilterIdx] : kTypeLabels[m_recipeFilterIdx];
            font.drawText(22.0f, 32.0f, 0.25f, COL_WHITE, catName);

            auto list = (m_recipeSubTab == 1) ? drinksForFlavor(m_recipeFilterIdx) : drinksForType(m_recipeFilterIdx);
            for (size_t i = 0; i < list.size() && i < 6; ++i) {
                const DrinkRecipe& r = RecipeEngine::getRecipe(list[i]);
                float y = static_cast<float>(54 + static_cast<int>(i) * 24);
                char line[80];
                std::snprintf(line, sizeof(line), "%s  -  $%d", r.name_en, r.price);
                font.drawText(34.0f, y + 4.0f, 0.25f, COL_WHITE, line);
            }

            drawHollowRect(16, 206, 110, 22, 0.22f, COL_GREY);
            drawCenteredText(font, 16, 206, 110, 22, 0.26f, COL_WHITE, "< 返回分类");

            drawHollowRect(214, 206, 94, 22, 0.22f, COL_CYAN);
            drawCenteredText(font, 214, 206, 94, 22, 0.26f, COL_CYAN, "返回调酒 [X]");
        }
        return;
    }

    // 7. SubTab 3: 瓶装饮品（展示原版 4 瓶贴图与官方中文介绍）
    font.drawText(18.0f, 30.0f, 0.25f, COL_WHITE, "瓶装饮料");
    font.drawText(18.0f, 45.0f, 0.25f, COL_GREY, "这里每种饮料的定价都是$500（点击倒入）");
    for (int i = 0; i < 4; ++i) {
        int col = i % 2;
        int row = i / 2;
        float bx = static_cast<float>(14 + col * 148);
        float by = static_cast<float>(62 + row * 68);
        drawHollowRect(bx, by, 142.0f, 62.0f, 0.18f, COL_GREY);
        if (const VTexSprite* sp = assets.getSprite(kBottledDrinks[i].sprite, true)) {
            float sx = bx + 6.0f;
            float sy = by + (62.0f - sp->orig_h) * 0.5f;
            C2D_DrawImageAt(sp->image, sx, sy, 0.22f, nullptr, 1.0f, 1.0f);
        }
        font.drawText(bx + 44.0f, by + 10.0f, 0.25f, COL_WHITE, kBottledDrinks[i].name);
        std::vector<BitmapFont::ColorSpan> descSpans = { { kBottledDrinks[i].desc, COL_GREY } };
        font.drawRichWrapped(bx + 44.0f, by + 26.0f, 0.25f, 92.0f, descSpans, -1, 2);
    }
    drawHollowRect(214, 206, 94, 22, 0.22f, COL_CYAN);
    drawCenteredText(font, 214, 206, 94, 22, 0.26f, COL_CYAN, "返回调酒 [X]");
}

void MixerUI::renderJukeboxTab(const BitmapFont& font, const AudioPlayer& audio) {
    C2D_DrawRectSolid(0, 0, 0.02f, BOT_W, BOT_H, COL_FRAME_BG);
    C2D_DrawRectSolid(6, 4, 0.08f, 228, 20, COL_BLACK);
    drawHollowRect(6, 4, 228, 20, 0.12f, COL_FRAME_LINE);
    font.drawText(12, 8, 0.25f, COL_WHITE, "点唱机 - VA-11 HALL-A OST");

    C2D_DrawRectSolid(240, 4, 0.10f, 74, 20, COL_BLACK);
    drawHollowRect(240, 4, 74, 20, 0.14f, COL_CYAN);
    drawCenteredText(font, 240, 4, 74, 20, 0.25f, COL_CYAN, "返回调酒");

    C2D_DrawRectSolid(8, 28, 0.08f, BOT_W - 16, 18, COL_BLACK);
    drawHollowRect(8, 28, BOT_W - 16, 18, 0.12f, COL_FRAME_LINE);
    std::string nowText = std::string(audio.isPaused() ? "[暂停] " : "[播放] ") + audio.currentTrackTitle();
    font.drawText(12, 31, 0.25f, COL_CYAN, nowText);

    const auto& list = audio.playlist();
    int total = static_cast<int>(list.size());
    int maxPage = (total > 0) ? ((total - 1) / 6) : 0;
    if (m_jukePage > maxPage) m_jukePage = maxPage;

    for (int row = 0; row < 6; ++row) {
        int idx = m_jukePage * 6 + row;
        if (idx >= total) break;
        float y = static_cast<float>(50 + row * 25);
        bool playing = (idx == audio.currentTrackIndex());

        C2D_DrawRectSolid(8, y, 0.08f, BOT_W - 16, 23, COL_BLACK);
        drawHollowRect(8, y, BOT_W - 16, 23, 0.12f, playing ? COL_PINK : COL_FRAME_LINE);
        if (playing) C2D_DrawRectSolid(8, y, 0.14f, 3, 23, COL_PINK);

        char numBuf[128];
        std::snprintf(numBuf, sizeof(numBuf), "%02d. %s", idx + 1, list[idx].title.c_str());
        font.drawText(16, y + 5, 0.25f, playing ? COL_CYAN : COL_WHITE, numBuf);
    }

    C2D_DrawRectSolid(8, 206, 0.10f, 68, 26, COL_BLACK);
    drawHollowRect(8, 206, 68, 26, 0.14f, COL_FRAME_LINE);
    drawCenteredText(font, 8, 206, 68, 26, 0.25f, COL_WHITE, "< 上页");

    C2D_DrawRectSolid(82, 206, 0.10f, 74, 26, COL_BLACK);
    drawHollowRect(82, 206, 74, 26, 0.14f, audio.isPaused() ? COL_GREEN : COL_PINK);
    drawCenteredText(font, 82, 206, 74, 26, 0.25f, COL_WHITE, audio.isPaused() ? "继续播" : "暂停播");

    C2D_DrawRectSolid(162, 206, 0.10f, 76, 26, COL_BLACK);
    drawHollowRect(162, 206, 76, 26, 0.14f, audio.isSfxEnabled() ? COL_CYAN : COL_FRAME_LINE);
    drawCenteredText(font, 162, 206, 76, 26, 0.25f, COL_WHITE, audio.isSfxEnabled() ? "音效:开" : "音效:关");

    C2D_DrawRectSolid(244, 206, 0.10f, 68, 26, COL_BLACK);
    drawHollowRect(244, 206, 68, 26, 0.14f, COL_FRAME_LINE);
    drawCenteredText(font, 244, 206, 68, 26, 0.25f, COL_WHITE, "下页 >");
}

void MixerUI::renderMenuTab(const BitmapFont& font, const SaveSystem& saves, const AudioPlayer& audio, int currentDay) {
    C2D_DrawRectSolid(0, 0, 0.02f, BOT_W, BOT_H, COL_FRAME_BG);

    const char* subLabels[4] = { "读取/保存", "设置", "章节回顾", "返回调酒" };
    const int xs[4] = { 6, 86, 160, 240 };
    const int ws[4] = { 76, 70, 76, 74 };
    for (int i = 0; i < 4; ++i) {
        bool act = (i < 3 && m_menuSubMode == i);
        C2D_DrawRectSolid(static_cast<float>(xs[i]), 4.0f, 0.10f, static_cast<float>(ws[i]), 22.0f, COL_BLACK);
        drawHollowRect(static_cast<float>(xs[i]), 4.0f, static_cast<float>(ws[i]), 22.0f, 0.14f,
                       (i == 3) ? COL_CYAN : (act ? COL_PINK : COL_FRAME_LINE));
        drawCenteredText(font, static_cast<float>(xs[i]), 4.0f, static_cast<float>(ws[i]), 22.0f, 0.25f,
                         (i == 3) ? COL_CYAN : (act ? COL_WHITE : COL_GREY), subLabels[i]);
    }

    if (m_menuSubMode == 0) {
        const char* names[4] = { "自动存档", "存档位 1", "存档位 2", "存档位 3" };
        for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
            float y = static_cast<float>(34 + s * 42);
            C2D_DrawRectSolid(8, y, 0.08f, BOT_W - 16, 38, COL_BLACK);
            drawHollowRect(8, y, BOT_W - 16, 38, 0.12f, COL_FRAME_LINE);

            font.drawText(16, y + 4, 0.25f, (s == 0) ? COL_CYAN : COL_WHITE, names[s]);
            font.drawText(16, y + 20, 0.25f, COL_GREY, saves.getSlotSummary(s));

            if (s > 0) {
                drawHollowRect(200, y + 6, 50, 26, 0.16f, COL_GREEN);
                drawCenteredText(font, 200, y + 6, 50, 26, 0.25f, COL_GREEN, "保存");
            }
            bool has = saves.exists(s);
            drawHollowRect(256, y + 6, 50, 26, 0.16f, has ? COL_CYAN : COL_DIM);
            drawCenteredText(font, 256, y + 6, 50, 26, 0.25f, has ? COL_WHITE : COL_DIM, "读取");
        }
        C2D_DrawRectSolid(8, 206, 0.10f, 304, 26, COL_BLACK);
        drawHollowRect(8, 206, 304, 26, 0.14f, COL_FRAME_LINE);
        drawCenteredText(font, 8, 206, 304, 26, 0.25f, COL_WHITE, "返回调酒终端");
    } else if (m_menuSubMode == 1) {
        C2D_DrawRectSolid(16, 40, 0.10f, 288, 30, COL_BLACK);
        drawHollowRect(16, 40, 288, 30, 0.14f, COL_FRAME_LINE);
        drawCenteredText(font, 16, 40, 288, 30, 0.25f, COL_WHITE, audio.isPaused() ? "背景音乐：已暂停（点击恢复）" : "背景音乐：播放中（点击暂停）");

        C2D_DrawRectSolid(16, 78, 0.10f, 288, 30, COL_BLACK);
        drawHollowRect(16, 78, 288, 30, 0.14f, COL_FRAME_LINE);
        drawCenteredText(font, 16, 78, 288, 30, 0.25f, COL_WHITE, audio.isSfxEnabled() ? "交互音效：开启（点击静音）" : "交互音效：关闭（点击开启）");

        C2D_DrawRectSolid(16, 116, 0.10f, 288, 30, COL_BLACK);
        drawHollowRect(16, 116, 288, 30, 0.14f, COL_CYAN);
        drawCenteredText(font, 16, 116, 288, 30, 0.25f, COL_CYAN, "查看历史对话记录 [L]");

        C2D_DrawRectSolid(16, 154, 0.10f, 140, 32, COL_BLACK);
        drawHollowRect(16, 154, 140, 32, 0.14f, COL_GREY);
        drawCenteredText(font, 16, 154, 140, 32, 0.25f, COL_WHITE, "返回 Jill 公寓");

        C2D_DrawRectSolid(164, 154, 0.10f, 140, 32, COL_BLACK);
        drawHollowRect(164, 154, 140, 32, 0.14f, COL_PINK);
        drawCenteredText(font, 164, 154, 140, 32, 0.25f, COL_PINK, "返回标题画面");

        C2D_DrawRectSolid(16, 198, 0.10f, 288, 28, COL_BLACK);
        drawHollowRect(16, 198, 288, 28, 0.14f, COL_FRAME_LINE);
        drawCenteredText(font, 16, 198, 288, 28, 0.25f, COL_WHITE, "返回调酒终端");
    } else {
        for (int i = 0; i <= DAY_FREE_MIX; ++i) {
            int col = i % 5;
            int row = i / 5;
            float bx = static_cast<float>(8 + col * 62);
            float by = static_cast<float>(34 + row * 38);
            bool cur = (i == currentDay);
            C2D_DrawRectSolid(bx, by, 0.10f, 58.0f, 32.0f, COL_BLACK);
            drawHollowRect(bx, by, 58.0f, 32.0f, 0.14f, cur ? COL_PINK : COL_FRAME_LINE);

            char lbl[16];
            if (i == DAY_TUTORIAL) std::snprintf(lbl, sizeof(lbl), "序幕");
            else if (i == DAY_FREE_MIX) std::snprintf(lbl, sizeof(lbl), "自由");
            else std::snprintf(lbl, sizeof(lbl), "12/%d", 12 + i);
            drawCenteredText(font, bx, by, 58.0f, 32.0f, 0.25f, cur ? COL_PINK : COL_WHITE, lbl);
        }
    }
}

void MixerUI::render(
    AssetLoader& assets,
    const BitmapFont& font,
    const AudioPlayer& audio,
    const SaveSystem& saves,
    bool canServe,
    const std::string& orderHint,
    int currentDay,
    int money
) {
    (void)orderHint;

    if (m_tab == BottomTab::MIXER) {
        renderMixerTab(assets, font, canServe, money);
    } else if (m_tab == BottomTab::RECIPES) {
        renderRecipesTab(assets, font);
    } else if (m_tab == BottomTab::JUKEBOX) {
        renderJukeboxTab(font, audio);
    } else {
        renderMenuTab(font, saves, audio, currentDay);
    }

    // 临时轻提示 Toast
    if (m_toastTimer > 0.0f && !m_toastMsg.empty()) {
        C2D_DrawRectSolid(16, 172, 0.80f, BOT_W - 32, 22, C2D_Color32(0x00, 0x00, 0x00, 0xEE));
        drawHollowRect(16, 172, BOT_W - 32, 22, 0.82f, COL_WHITE);
        drawCenteredText(font, 16, 172, BOT_W - 32, 22, 0.85f, COL_WHITE, m_toastMsg);
    }
}

} // namespace vh
