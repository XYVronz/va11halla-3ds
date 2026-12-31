#pragma once

#include "../engine/asset_loader.hpp"
#include "../engine/audio_player.hpp"
#include "../engine/bitmap_font.hpp"
#include "../engine/save_system.hpp"
#include "../engine/types.hpp"
#include <3ds.h>

namespace vh {

enum class TitlePhase {
    SPLASH_SUKEBAN = 0, // Sukeban Games 开机 Logo
    SPLASH_YSBRYD  = 1, // Ysbryd Games Logo
    SPLASH_SNACK   = 2, // 原版暖心零食提示屏
    MAIN_MENU      = 3, // 原版纯黑极简主菜单（新游戏 / 读取 / 设置 / 退出 + 左上角 +）
    INTRO_CUTSCENE = 4  // 点“新游戏”后的原版三幕开场动画 (intro1 / intro2 / intro3)
};

enum class TitleSubMenu {
    NONE     = 0,
    LOAD     = 1, // 读取 4 个存档位
    SETTINGS = 2, // 设置（音效 / 进公寓 / 跳过动画）
    EXTRAS   = 3  // 左上角 + 按钮：DLC 序章 / Anna 线 / 6 大后日谈 / 自由调酒 / 小游戏
};

struct TitleAction {
    bool startNewGame   = false; // 开场动画播完后进入教程关
    bool loadSlot       = false;
    int  slotIndex      = 0;
    bool openRoomDay    = false;
    bool openScenario   = false;
    int  scenarioDay    = 0;
    bool openMinigame   = false;
    bool requestExit    = false;
};

/**
 * 1:1 复刻 PC 原版《VA-11 Hall-A》开机流程：
 * 闪屏 (Sukeban -> Ysbryd -> 零食提示) -> 原版动态主菜单 (夜景高楼 + Jill 4帧风吹动画 + 蓝红镂空 Logo + 赛博手套光标)
 * -> 点“新游戏”播放完整原版三幕开场过场动画 (Glitch City / Jill 低头看手机与月夜 / VA-11 霓虹酒吧门口 + 9 句官中旁白)
 */
class TitleScene {
public:
    // firstBoot = true 播放开机闪屏；返回主菜单时传 false 直接进主菜单
    void enter(AssetLoader& assets, AudioPlayer& audio, bool firstBoot);

    TitleAction update(
        float dt,
        u32 kDown,
        bool touchDown,
        touchPosition touch,
        const SaveSystem& saves,
        AssetLoader& assets,
        AudioPlayer& audio
    );

    void renderTop(AssetLoader& assets, const BitmapFont& font);
    void renderBottom(AssetLoader& assets, const BitmapFont& font, const SaveSystem& saves, const AudioPlayer& audio);

private:
    static bool hitRect(int px, int py, int x, int y, int w, int h);
    void enterMainMenu(AssetLoader& assets, AudioPlayer& audio);
    void startIntroCutscene(AssetLoader& assets, AudioPlayer& audio);

    TitlePhase   m_phase = TitlePhase::SPLASH_SUKEBAN;
    TitleSubMenu m_sub   = TitleSubMenu::NONE;

    int   m_selectedIdx = 0; // 0=新游戏, 1=读取, 2=设置, 3=退出
    float m_timer       = 0.0f;
    float m_fadeAlpha   = 1.0f; // 1.0 = 全黑, 0.0 = 完全显露

    // 开场过场动画状态 (9 句官中旁白分 3 幕)
    int   m_introStep   = 0;
    float m_introTimer  = 0.0f;
    float m_introChars  = 0.0f;
    bool  m_skipIntro   = false;
};

} // namespace vh
