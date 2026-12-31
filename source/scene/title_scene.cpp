#include "title_scene.hpp"

#include <algorithm>
#include <citro2d.h>
#include <cmath>
#include <cstdio>

namespace vh {

namespace {
const uint32_t COL_BLACK  = C2D_Color32(0x00, 0x00, 0x00, 0xFF);
const uint32_t COL_PANEL  = C2D_Color32(0x14, 0x0D, 0x22, 0xFF);
const uint32_t COL_BORDER = C2D_Color32(0x46, 0x32, 0x6A, 0xFF);
const uint32_t COL_ACCENT = C2D_Color32(0xE8, 0x45, 0x9C, 0xFF);
const uint32_t COL_CYAN   = C2D_Color32(0x56, 0xF0, 0xFF, 0xFF);
const uint32_t COL_GOLD   = C2D_Color32(0xFF, 0xC8, 0x3D, 0xFF);
const uint32_t COL_WHITE  = C2D_Color32(0xF5, 0xF5, 0xFA, 0xFF);
const uint32_t COL_DIM    = C2D_Color32(0x90, 0x86, 0xA8, 0xFF);

// 原版三幕开场过场动画 9 句官方简体中文旁白 (严格对应 data.win STR[3770..3778])
struct IntroSlide {
    int act; // 0=城市夜景, 1=Jill低头看手机/月夜, 2=VA-11酒吧门口
    const char* text;
};

constexpr IntroSlide kIntroSlides[9] = {
    { 0, "这是不应存在的城市。\n由企业和黑帮主宰一切的避税天堂。" },
    { 0, "在这里，所有人都被植入纳米机械，用于维持监控。\n白骑士监督每位市民，确保腐败政府的法律得到服从。" },
    { 0, "形形色色的暴行不过是这座城市日常生活的剪影。\n弱势群体的生活品质正在急剧下滑。" },
    { 1, "对很多人而言，这是难以承受的重负。\n有些人选择投入自己的工作，家庭，或是研究之中。\n另一些人正在寻求逃离的方式。\n还有一些人……选择了放弃。" },
    { 1, "但也有人认为自己的答案就沉在酒杯的底部。" },
    { 2, "在距离城市主干道只有几步之遥的小路上，\n贫民区附近的某个地方，\n你可以找到这家BTC认证编号VA-11的酒吧的Hall A……" },
    { 2, "……但是全称过于拗口，因此我们称之为Valhalla。" },
    { 2, "这是钢筋混凝土荒漠中的小小绿洲。\n为疲惫不堪的灵魂带来慰藉的精神之泉。" },
    { 2, "我们的故事就将在这里展开。" }
};
} // namespace

bool TitleScene::hitRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

void TitleScene::enter(AssetLoader& assets, AudioPlayer& audio, bool firstBoot) {
    m_sub = TitleSubMenu::NONE;
    m_selectedIdx = 0;
    m_timer = 0.0f;
    m_fadeAlpha = 1.0f;

    if (firstBoot) {
        assets.clearTransient();
        assets.getSprite("sukebanlogo", false);
        m_phase = TitlePhase::SPLASH_SUKEBAN;
        audio.stopBgm();
    } else {
        enterMainMenu(assets, audio);
    }
}

void TitleScene::enterMainMenu(AssetLoader& assets, AudioPlayer& audio) {
    assets.clearTransient();
    m_phase = TitlePhase::MAIN_MENU;
    m_sub = TitleSubMenu::NONE;
    m_timer = 0.0f;
    m_fadeAlpha = 1.0f;
    // 预加载原版主菜单分层动画精灵
    assets.getSprite("city_backdrop", false);
    assets.getSprite("city_front", false);
    for (int i = 0; i < 4; ++i) assets.getSprite("jilltitle_spr_" + std::to_string(i), false);
    assets.getSprite("intrologo2", false);
    assets.getSprite("cursor_spr", true);
    assets.getSprite("plus_button", true);

    audio.playBgm("welcome_to_valhalla");
}

void TitleScene::startIntroCutscene(AssetLoader& assets, AudioPlayer& audio) {
    assets.clearTransient();
    m_phase = TitlePhase::INTRO_CUTSCENE;
    m_introStep = 0;
    m_introTimer = 0.0f;
    m_introChars = 0.0f;
    m_fadeAlpha = 1.0f;

    assets.getSprite("city_backdrop", false);
    assets.getSprite("city_front", false);
    audio.playBgm("introsong");
}

TitleAction TitleScene::update(
    float dt,
    u32 kDown,
    bool touchDown,
    touchPosition touch,
    const SaveSystem& saves,
    AssetLoader& assets,
    AudioPlayer& audio
) {
    TitleAction act{};
    m_timer += dt;

    // 1. 开机闪屏：Sukeban Games -> Ysbryd Games -> 零食暖心提示
    if (m_phase == TitlePhase::SPLASH_SUKEBAN) {
        if (m_timer < 0.5f) m_fadeAlpha = 1.0f - (m_timer / 0.5f);
        else if (m_timer < 1.8f) m_fadeAlpha = 0.0f;
        else if (m_timer < 2.3f) m_fadeAlpha = (m_timer - 1.8f) / 0.5f;
        else {
            m_phase = TitlePhase::SPLASH_YSBRYD;
            m_timer = 0.0f;
            m_fadeAlpha = 1.0f;
            assets.clearTransient();
            assets.getSprite("yslogo", false);
            return act;
        }
        if ((kDown & KEY_A) || touchDown) {
            m_phase = TitlePhase::SPLASH_YSBRYD;
            m_timer = 0.0f;
            m_fadeAlpha = 1.0f;
            assets.clearTransient();
            assets.getSprite("yslogo", false);
        }
        return act;
    }

    if (m_phase == TitlePhase::SPLASH_YSBRYD) {
        if (m_timer < 0.5f) m_fadeAlpha = 1.0f - (m_timer / 0.5f);
        else if (m_timer < 1.6f) m_fadeAlpha = 0.0f;
        else if (m_timer < 2.1f) m_fadeAlpha = (m_timer - 1.6f) / 0.5f;
        else {
            // 1:1 匹配原版：开机闪屏 -> 三幕开场动画 -> 标题画面（不提前弹零食提示！）
            if (m_skipIntro) enterMainMenu(assets, audio);
            else startIntroCutscene(assets, audio);
            return act;
        }
        if ((kDown & KEY_A) || touchDown) {
            if (m_skipIntro) enterMainMenu(assets, audio);
            else startIntroCutscene(assets, audio);
        }
        return act;
    }

    // 点「新游戏」后在标题画面正中央弹出的原版双白线零食提示窗 (点击继续 -> 进入 Anna 开局)
    if (m_phase == TitlePhase::SPLASH_SNACK) {
        m_fadeAlpha = 0.0f;
        if (kDown & KEY_B) {
            m_phase = TitlePhase::MAIN_MENU;
            audio.playSfx("cancel_sound");
            return act;
        }
        if ((kDown & KEY_A) || touchDown) {
            audio.playSfx("ok_sound");
            act.startNewGame = true;
            return act;
        }
        return act;
    }

    // 2. 启动后、进入主菜单前的原版三幕开场过场动画 (9 句官中旁白，按 B 或点下屏跳过直进标题)
    if (m_phase == TitlePhase::INTRO_CUTSCENE) {
        m_introTimer += dt;
        m_fadeAlpha = std::max(0.0f, 1.0f - m_introTimer * 2.2f);

        int totalCp = BitmapFont::countCodepoints(kIntroSlides[m_introStep].text);
        if (m_introChars < static_cast<float>(totalCp)) {
            m_introChars += dt * 26.0f;
            if (m_introChars > static_cast<float>(totalCp)) m_introChars = static_cast<float>(totalCp);
        }

        // B 键或点击下屏跳过提示 -> 直接进入标题画面
        if ((kDown & KEY_B) || (touchDown && touch.py >= 195)) {
            audio.playSfx("ok_sound");
            enterMainMenu(assets, audio);
            return act;
        }

        // A 键 / 触屏上半部 / 停留 6.2 秒自动切下一句
        bool wantNext = (kDown & KEY_A) || (touchDown && touch.py < 195);
        if (wantNext) {
            if (m_introChars < static_cast<float>(totalCp)) {
                m_introChars = static_cast<float>(totalCp);
                return act;
            }
            audio.playSfx("click_sound");
        } else if (m_introChars >= static_cast<float>(totalCp) && m_introTimer > 6.2f) {
            wantNext = true;
        }

        if (wantNext) {
            int prevAct = kIntroSlides[m_introStep].act;
            m_introStep++;
            if (m_introStep >= 9) {
                enterMainMenu(assets, audio);
                return act;
            }
            int nextAct = kIntroSlides[m_introStep].act;
            m_introChars = 0.0f;
            if (nextAct != prevAct) {
                m_introTimer = 0.0f;
                m_fadeAlpha = 1.0f;
                assets.clearTransient();
                if (nextAct == 1) {
                    for (int i = 0; i < 4; ++i) assets.getSprite("jillintro_spr_" + std::to_string(i), false);
                } else if (nextAct == 2) {
                    for (int i = 0; i < 3; ++i) assets.getSprite("barintro_spr_" + std::to_string(i), false);
                }
            } else {
                m_introTimer = 0.5f;
            }
        }
        return act;
    }

    // 3. 原版极简主菜单 (PHASE_MAIN_MENU)
    m_fadeAlpha = std::max(0.0f, 1.0f - m_timer * 2.2f);

    if (m_sub == TitleSubMenu::NONE) {
        // 方向键左右移动手套光标
        if (kDown & KEY_LEFT) {
            m_selectedIdx = (m_selectedIdx + 3) % 4;
            audio.playSfx("mouse_hover");
        } else if (kDown & KEY_RIGHT) {
            m_selectedIdx = (m_selectedIdx + 1) % 4;
            audio.playSfx("mouse_hover");
        }

        auto triggerMainChoice = [&](int choice) {
            if (choice == 0) {
                // 1:1 匹配原版：点击「新游戏」先在标题画面上方弹出双白线零食暖心提示窗，再点击才进 Anna 开局！
                audio.playSfx("click_to_start");
                m_phase = TitlePhase::SPLASH_SNACK;
                m_timer = 0.0f;
            } else if (choice == 1) {
                audio.playSfx("buttonclick");
                m_sub = TitleSubMenu::LOAD;
            } else if (choice == 2) {
                audio.playSfx("buttonclick");
                m_sub = TitleSubMenu::SETTINGS;
            } else if (choice == 3) {
                audio.playSfx("cancel_sound");
                act.requestExit = true;
            }
        };

        if (kDown & KEY_A) {
            triggerMainChoice(m_selectedIdx);
            return act;
        }

        if (touchDown) {
            int tx = touch.px, ty = touch.py;
            // 左上角原版蓝色 + 按钮（大触控热区 0..48, 0..44）
            if (hitRect(tx, ty, 0, 0, 48, 44)) {
                audio.playSfx("buttonclick");
                m_sub = TitleSubMenu::EXTRAS;
                return act;
            }
            // 中央横排 4 个原版按钮热区（y: 82..148，均分 4 栏）
            if (ty >= 76 && ty <= 156) {
                int idx = std::max(0, std::min(3, (tx - 12) / 74));
                m_selectedIdx = idx;
                triggerMainChoice(idx);
                return act;
            }
        }
    } else if (m_sub == TitleSubMenu::LOAD) {
        if (kDown & KEY_B) {
            m_sub = TitleSubMenu::NONE;
            audio.playSfx("cancel_sound");
            return act;
        }
        if (touchDown) {
            int tx = touch.px, ty = touch.py;
            for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
                int y = 34 + s * 40;
                if (hitRect(tx, ty, 16, y, 288, 34)) {
                    if (saves.exists(s)) {
                        audio.playSfx("click_to_start");
                        act.loadSlot = true;
                        act.slotIndex = s;
                    } else {
                        audio.playSfx("buttonnoclick");
                    }
                    return act;
                }
            }
            if (hitRect(tx, ty, 90, 200, 140, 30)) {
                m_sub = TitleSubMenu::NONE;
                audio.playSfx("cancel_sound");
            }
        }
    } else if (m_sub == TitleSubMenu::SETTINGS) {
        if (kDown & KEY_B) {
            m_sub = TitleSubMenu::NONE;
            audio.playSfx("cancel_sound");
            return act;
        }
        if (touchDown) {
            int tx = touch.px, ty = touch.py;
            if (hitRect(tx, ty, 24, 38, 272, 34)) {
                audio.setSfxEnabled(!audio.isSfxEnabled());
                if (audio.isSfxEnabled()) audio.playSfx("ok_sound");
            } else if (hitRect(tx, ty, 24, 80, 272, 34)) {
                m_skipIntro = !m_skipIntro;
                audio.playSfx("buttonclick");
            } else if (hitRect(tx, ty, 24, 122, 272, 34)) {
                audio.playSfx("door");
                act.openRoomDay = true;
            } else if (hitRect(tx, ty, 24, 164, 272, 30)) {
                audio.nextTrack();
                audio.playSfx("jukechange");
            } else if (hitRect(tx, ty, 90, 202, 140, 28)) {
                m_sub = TitleSubMenu::NONE;
                audio.playSfx("cancel_sound");
            }
        }
    } else if (m_sub == TitleSubMenu::EXTRAS) {
        if (kDown & KEY_B) {
            m_sub = TitleSubMenu::NONE;
            audio.playSfx("cancel_sound");
            return act;
        }
        if (touchDown) {
            int tx = touch.px, ty = touch.py;
            const int days[6] = {
                DAY_PRO1, DAY_PRO2, DAY_PRO3,
                DAY_ANNA_SIDE, DAY_EPILOGUES, DAY_GAMEOVER
            };
            for (int i = 0; i < 6; ++i) {
                int col = i % 2;
                int row = i / 2;
                int bx = 12 + col * 152;
                int by = 32 + row * 42;
                if (hitRect(tx, ty, bx, by, 144, 36)) {
                    audio.playSfx("ok_sound");
                    act.openScenario = true;
                    act.scenarioDay = days[i];
                    return act;
                }
            }
            if (hitRect(tx, ty, 12, 162, 144, 32)) {
                audio.playSfx("ok_sound");
                act.openScenario = true;
                act.scenarioDay = DAY_FREE_MIX;
            } else if (hitRect(tx, ty, 164, 162, 144, 32)) {
                audio.playSfx("click_to_start");
                act.openMinigame = true;
            } else if (hitRect(tx, ty, 90, 202, 140, 28)) {
                m_sub = TitleSubMenu::NONE;
                audio.playSfx("cancel_sound");
            }
        }
    }

    return act;
}

void TitleScene::renderTop(AssetLoader& assets, const BitmapFont& font) {
    C2D_DrawRectSolid(0, 0, 0.0f, TOP_W, TOP_H, COL_BLACK);

    if (m_phase == TitlePhase::SPLASH_SUKEBAN) {
        if (const VTexSprite* sp = assets.getSprite("sukebanlogo", false)) {
            C2D_DrawImageAt(sp->image, 0.0f, 0.0f, 0.2f, nullptr, 1.0f, 1.0f);
        }
    } else if (m_phase == TitlePhase::SPLASH_YSBRYD) {
        if (const VTexSprite* sp = assets.getSprite("yslogo", false)) {
            C2D_DrawImageAt(sp->image, 0.0f, 0.0f, 0.2f, nullptr, 1.0f, 1.0f);
        }
    } else if (m_phase == TitlePhase::MAIN_MENU || m_phase == TitlePhase::SPLASH_SNACK) {
        // 1:1 复刻 PC 原版动态主菜单（夜景高楼 + Jill 4 帧马尾衣摆飘动 + 蓝红镂空主 Logo）
        if (const VTexSprite* bg = assets.getSprite("city_backdrop", false)) {
            C2D_DrawImageAt(bg->image, 0.0f, 0.0f, 0.10f, nullptr, 1.0f, 1.0f);
        }
        if (const VTexSprite* cf = assets.getSprite("city_front", false)) {
            C2D_DrawImageAt(cf->image, 0.0f, 0.0f, 0.15f, nullptr, 1.0f, 1.0f);
        }
        int jf = static_cast<int>(m_timer * 5.0f) % 4;
        if (const VTexSprite* jill = assets.getSprite("jilltitle_spr_" + std::to_string(jf), false)) {
            C2D_DrawImageAt(jill->image, 0.0f, 0.0f, 0.20f, nullptr, 1.0f, 1.0f);
        }
        if (const VTexSprite* logo = assets.getSprite("intrologo2", false)) {
            float lx = (TOP_W - logo->orig_w) * 0.5f;
            C2D_DrawImageAt(logo->image, lx, 118.0f, 0.30f, nullptr, 1.0f, 1.0f);
        }

        // 点击「新游戏」后叠加显示 1:1 原版双白线黑底零食提示弹窗！
        if (m_phase == TitlePhase::SPLASH_SNACK) {
            constexpr float bx = 26.0f, by = 26.0f, bw = 348.0f, bh = 188.0f;
            C2D_DrawRectSolid(bx, by, 0.55f, bw, bh, COL_BLACK);
            // 外层 1px 白框
            C2D_DrawRectSolid(bx, by, 0.60f, bw, 1.0f, COL_WHITE);
            C2D_DrawRectSolid(bx, by + bh - 1.0f, 0.60f, bw, 1.0f, COL_WHITE);
            C2D_DrawRectSolid(bx, by, 0.60f, 1.0f, bh, COL_WHITE);
            C2D_DrawRectSolid(bx + bw - 1.0f, by, 0.60f, 1.0f, bh, COL_WHITE);
            // 内层 1px 白框（间距 1px 黑缝，严格还原原版双白线）
            C2D_DrawRectSolid(bx + 2.0f, by + 2.0f, 0.60f, bw - 4.0f, 1.0f, COL_WHITE);
            C2D_DrawRectSolid(bx + 2.0f, by + bh - 3.0f, 0.60f, bw - 4.0f, 1.0f, COL_WHITE);
            C2D_DrawRectSolid(bx + 2.0f, by + 2.0f, 0.60f, 1.0f, bh - 4.0f, COL_WHITE);
            C2D_DrawRectSolid(bx + bw - 3.0f, by + 2.0f, 0.60f, 1.0f, bh - 4.0f, COL_WHITE);

            const char* l1 = "感谢游玩VA-11 Hall-A!";
            const char* l2 = "本作在舒适惬意的环境中可获得最佳游戏体验。不妨先";
            const char* l3 = "准备一些零食和饮料，再畅享这款游戏！";
            const char* l4 = "请放松身心。衷心祝愿您玩得开心！";
            const char* l5 = "点击以继续游戏";

            font.drawText((TOP_W - font.measureWidth(l1)) * 0.5f, by + 26.0f,  0.65f, C2D_Color32(0xF2, 0x38, 0x78, 0xFF), l1);
            font.drawText((TOP_W - font.measureWidth(l2)) * 0.5f, by + 68.0f,  0.65f, COL_WHITE, l2);
            font.drawText((TOP_W - font.measureWidth(l3)) * 0.5f, by + 86.0f,  0.65f, COL_WHITE, l3);
            font.drawText((TOP_W - font.measureWidth(l4)) * 0.5f, by + 124.0f, 0.65f, C2D_Color32(0x4A, 0xA8, 0xFF, 0xFF), l4);
            font.drawText((TOP_W - font.measureWidth(l5)) * 0.5f, by + 166.0f, 0.65f, COL_DIM, l5);
        }
    } else if (m_phase == TitlePhase::INTRO_CUTSCENE) {
        int curAct = kIntroSlides[m_introStep].act;
        if (curAct == 0) {
            // 第一幕：Glitch City 霓虹天际线（带微弱缓慢推进感）
            if (const VTexSprite* bg = assets.getSprite("city_backdrop", false)) {
                C2D_DrawImageAt(bg->image, 0.0f, 0.0f, 0.10f, nullptr, 1.0f, 1.0f);
            }
            if (const VTexSprite* cf = assets.getSprite("city_front", false)) {
                C2D_DrawImageAt(cf->image, 0.0f, 0.0f, 0.15f, nullptr, 1.0f, 1.0f);
            }
        } else if (curAct == 1) {
            // 第二幕：Jill 低头看手机 4 帧动态特写
            int f = static_cast<int>(m_introTimer * 4.5f) % 4;
            if (const VTexSprite* ji = assets.getSprite("jillintro_spr_" + std::to_string(f), false)) {
                C2D_DrawImageAt(ji->image, 0.0f, 0.0f, 0.15f, nullptr, 1.0f, 1.0f);
            }
        } else {
            // 第三幕：VA-11 Hall-A 酒吧霓虹门牌与贩卖机 3 帧闪烁
            int f = static_cast<int>(m_introTimer * 4.0f) % 3;
            if (const VTexSprite* bi = assets.getSprite("barintro_spr_" + std::to_string(f), false)) {
                C2D_DrawImageAt(bi->image, 0.0f, 0.0f, 0.15f, nullptr, 1.0f, 1.0f);
            }
        }

        // 画面下方原生黑边区显示居中白色官中旁白（与原版完全一致！）
        C2D_DrawRectSolid(0, 158, 0.40f, TOP_W, 82, C2D_Color32(0x00, 0x00, 0x00, 0xDC));
        std::vector<BitmapFont::ColorSpan> spans = { { kIntroSlides[m_introStep].text, COL_WHITE } };
        font.drawRichWrapped(24.0f, 166.0f, 0.50f, TOP_W - 48.0f, spans, static_cast<int>(m_introChars), 4);
    }

    // 黑屏淡入淡出遮罩
    if (m_fadeAlpha > 0.01f) {
        uint8_t a = static_cast<uint8_t>(std::min(1.0f, m_fadeAlpha) * 255.0f);
        C2D_DrawRectSolid(0, 0, 0.90f, TOP_W, TOP_H, C2D_Color32(0x00, 0x00, 0x00, a));
    }
}

void TitleScene::renderBottom(
    AssetLoader& assets,
    const BitmapFont& font,
    const SaveSystem& saves,
    const AudioPlayer& audio
) {
    C2D_DrawRectSolid(0, 0, 0.0f, BOT_W, BOT_H, COL_BLACK);

    if (m_phase == TitlePhase::SPLASH_SUKEBAN || m_phase == TitlePhase::SPLASH_YSBRYD) {
        return;
    }

    if (m_phase == TitlePhase::SPLASH_SNACK) {
        if (std::fmod(m_timer, 1.0f) < 0.65f) {
            const char* tip = "点击屏幕或按 A 继续游戏";
            font.drawText((BOT_W - font.measureWidth(tip)) * 0.5f, 114, 0.3f, COL_WHITE, tip);
        }
        return;
    }

    if (m_phase == TitlePhase::INTRO_CUTSCENE) {
        char prog[32];
        std::snprintf(prog, sizeof(prog), "序幕动画  %d / 9", m_introStep + 1);
        font.drawText((BOT_W - font.measureWidth(prog)) * 0.5f, 84, 0.3f, COL_DIM, prog);

        const char* t1 = "点击此处或按 A 推进旁白";
        font.drawText((BOT_W - font.measureWidth(t1)) * 0.5f, 112, 0.3f, COL_WHITE, t1);

        C2D_DrawRectSolid(76, 198, 0.2f, 168, 28, COL_PANEL);
        C2D_DrawRectSolid(76, 198, 0.25f, 168, 1, COL_BORDER);
        const char* sk = "跳过开场动画 [B]";
        font.drawText((BOT_W - font.measureWidth(sk)) * 0.5f, 206, 0.3f, COL_DIM, sk);
        return;
    }

    // 主菜单下屏 (PHASE_MAIN_MENU)
    if (m_sub == TitleSubMenu::NONE) {
        // 左上角原版蓝色 + 图标（点开 DLC 序章 / 番外 / 结局 / 小游戏）
        if (const VTexSprite* plus = assets.getSprite("plus_button", true)) {
            C2D_DrawImageAt(plus->image, 14.0f, 14.0f, 0.3f, nullptr, 1.0f, 1.0f);
        }
        font.drawText(34, 15, 0.3f, C2D_Color32(0x46, 0x76, 0xB8, 0xFF), "番外/DLC");

        // 中央横排 4 项：完全复刻原版“新游戏 | 读取 | 设置 | 退出”+ 选中亮金 + 像素手套光标
        const char* items[4] = { "新游戏", "读取", "设置", "退出" };
        for (int i = 0; i < 4; ++i) {
            float centerX = 12.0f + i * 74.0f + 37.0f;
            bool sel = (i == m_selectedIdx);
            int tw = font.measureWidth(items[i]);
            font.drawText(centerX - tw * 0.5f, 108.0f, 0.3f, sel ? COL_GOLD : COL_WHITE, items[i]);

            if (sel) {
                if (const VTexSprite* cur = assets.getSprite("cursor_spr", true)) {
                    float bob = std::sin(m_timer * 6.0f) * 2.0f;
                    C2D_DrawImageAt(cur->image, centerX - cur->orig_w * 0.5f, 124.0f + bob, 0.4f, nullptr, 1.0f, 1.0f);
                }
            }
        }

        // 底部纯白原版版权声明（完整复刻用户截图！）
        const char* copy = "©2016 Sukeban Games - Published by Ysbryd Games";
        font.drawText((BOT_W - font.measureWidth(copy)) * 0.5f, 206, 0.3f, COL_WHITE, copy);
    } else if (m_sub == TitleSubMenu::LOAD) {
        const char* hdr = "读取存档（按 B 返回）";
        font.drawText((BOT_W - font.measureWidth(hdr)) * 0.5f, 10, 0.3f, COL_GOLD, hdr);

        const char* names[4] = { "自动存档", "存档位 1", "存档位 2", "存档位 3" };
        for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
            int y = 34 + s * 40;
            bool has = saves.exists(s);
            C2D_DrawRectSolid(16, y, 0.1f, 288, 34, COL_PANEL);
            C2D_DrawRectSolid(16, y, 0.15f, 3, 34, has ? COL_CYAN : COL_BORDER);
            font.drawText(26, y + 3, 0.3f, has ? COL_WHITE : COL_DIM, names[s]);
            font.drawText(26, y + 18, 0.3f, has ? COL_GOLD : COL_DIM, saves.getSlotSummary(s));
        }

        C2D_DrawRectSolid(90, 200, 0.2f, 140, 30, COL_PANEL);
        C2D_DrawRectSolid(90, 200, 0.25f, 140, 1, COL_BORDER);
        font.drawText(134, 209, 0.3f, COL_WHITE, "返回 [B]");
    } else if (m_sub == TitleSubMenu::SETTINGS) {
        const char* hdr = "游戏设置（按 B 返回）";
        font.drawText((BOT_W - font.measureWidth(hdr)) * 0.5f, 10, 0.3f, COL_GOLD, hdr);

        auto drawRow = [&](int y, int h, const std::string& txt, uint32_t col) {
            C2D_DrawRectSolid(24, y, 0.1f, 272, h, COL_PANEL);
            C2D_DrawRectSolid(24, y, 0.15f, 3, h, col);
            font.drawText(36, y + (h - 12) * 0.5f, 0.3f, COL_WHITE, txt);
        };

        drawRow(38, 34, std::string("调酒与按钮 SFX 音效：") + (audio.isSfxEnabled() ? "开启" : "关闭"), COL_CYAN);
        drawRow(80, 34, std::string("新游戏开场过场动画：") + (m_skipIntro ? "直接跳过" : "完整播放"), COL_GOLD);
        drawRow(122, 34, "直达 Jill 公寓（商店 / 手机 / 选天）", COL_ACCENT);
        drawRow(164, 30, "当前音乐：" + audio.currentTrackTitle() + " (点切歌)", COL_DIM);

        C2D_DrawRectSolid(90, 202, 0.2f, 140, 28, COL_PANEL);
        C2D_DrawRectSolid(90, 202, 0.25f, 140, 1, COL_BORDER);
        font.drawText(134, 210, 0.3f, COL_WHITE, "返回 [B]");
    } else if (m_sub == TitleSubMenu::EXTRAS) {
        const char* hdr = "+ 扩展内容：DLC 序章 / 番外 / 结局 / 小游戏";
        font.drawText((BOT_W - font.measureWidth(hdr)) * 0.5f, 10, 0.3f, COL_CYAN, hdr);

        const char* names[6] = {
            "序章 1：柯基包场", "序章 2：周末夜话",
            "序章 3：雨夜序曲", "Anna 专属番外",
            "6 大结局后日谈",  "摸鱼停工彩蛋"
        };
        for (int i = 0; i < 6; ++i) {
            int col = i % 2;
            int row = i / 2;
            int bx = 12 + col * 152;
            int by = 32 + row * 42;
            C2D_DrawRectSolid(bx, by, 0.1f, 144, 36, COL_PANEL);
            C2D_DrawRectSolid(bx, by, 0.15f, 3, 36, (i < 3) ? COL_CYAN : COL_ACCENT);
            font.drawText(bx + 12, by + 12, 0.3f, COL_WHITE, names[i]);
        }

        C2D_DrawRectSolid(12, 162, 0.15f, 144, 32, COL_PANEL);
        C2D_DrawRectSolid(12, 162, 0.2f, 3, 32, COL_GOLD);
        font.drawText(34, 172, 0.3f, COL_WHITE, "自由调酒模式");

        C2D_DrawRectSolid(164, 162, 0.15f, 144, 32, COL_PANEL);
        C2D_DrawRectSolid(164, 162, 0.2f, 3, 32, C2D_Color32(0x52, 0xE6, 0x8A, 0xFF));
        font.drawText(176, 172, 0.3f, COL_WHITE, "Julianne 射击游戏");

        C2D_DrawRectSolid(90, 202, 0.2f, 140, 28, COL_PANEL);
        C2D_DrawRectSolid(90, 202, 0.25f, 140, 1, COL_BORDER);
        font.drawText(134, 210, 0.3f, COL_WHITE, "返回 [B]");
    }

    if (m_fadeAlpha > 0.01f) {
        uint8_t a = static_cast<uint8_t>(std::min(1.0f, m_fadeAlpha) * 255.0f);
        C2D_DrawRectSolid(0, 0, 0.90f, BOT_W, BOT_H, C2D_Color32(0x00, 0x00, 0x00, a));
    }
}

} // namespace vh
