#pragma once

#include "asset_loader.hpp"
#include "audio_player.hpp"
#include "bitmap_font.hpp"
#include "save_system.hpp"
#include "types.hpp"
#include <3ds.h>
#include <string>
#include <vector>

namespace vh {

enum class BottomTab {
    MIXER = 0,   // 原版调酒终端 (bar_mixer_frame 1:1)
    RECIPES = 1, // 原版蓝框 CALICOMP 1.1 酒谱窗口 (按名称/按口味/按种类/瓶装饮品)
    JUKEBOX = 2, // 80 首原声点唱机
    MENU = 3     // 存档/读取 / 章节回顾 / 设置 / 对话记录
};

enum class MixerPhase {
    ADDING = 0,
    SHAKING = 1,
    READY = 2
};

// 单个调酒栏位（原版支持栏位 1 / 栏位 2 双杯切换）
struct MixerSlotState {
    int ing[ING_COUNT] = {0, 0, 0, 0, 0};
    bool aged = false;
    bool iced = false;
    float shakeTime = 0.0f;
    MixerPhase phase = MixerPhase::ADDING;
    MixedDrink readyDrink{};
    int pulseIng = -1;
    float pulseTimer = 0.0f;

    void reset() {
        for (int i = 0; i < ING_COUNT; ++i) ing[i] = 0;
        aged = false;
        iced = false;
        shakeTime = 0.0f;
        phase = MixerPhase::ADDING;
        readyDrink = MixedDrink{};
        pulseIng = -1;
        pulseTimer = 0.0f;
    }

    int totalUnits() const {
        int s = 0;
        for (int i = 0; i < ING_COUNT; ++i) s += ing[i];
        return s;
    }
};

struct MixerAction {
    bool served = false;
    MixedDrink drink{};

    bool requestDay = false;
    int targetDay = 0;

    bool requestSave = false;
    bool requestLoad = false;
    int saveSlot = 1;

    bool toggleLog = false;
    bool goRoom = false;
    bool goTitle = false;
};

/**
 * 3DS 下屏 (320x240) 1:1 原版移植调酒终端与 CALICOMP 1.1 酒谱窗口
 */
class MixerUI {
public:
    void resetMixer();
    void showToast(const std::string& msg, float seconds = 2.0f);

    MixerAction update(
        float dt,
        u32 kDown,
        bool touchDown,
        touchPosition touch,
        bool canServe,
        AudioPlayer& audio
    );

    void render(
        AssetLoader& assets,
        const BitmapFont& font,
        const AudioPlayer& audio,
        const SaveSystem& saves,
        bool canServe,
        const std::string& orderHint,
        int currentDay,
        int money
    );

    BottomTab currentTab() const { return m_tab; }
    DrinkId pinnedRecipe() const { return m_pinnedRecipe; }
    void clearPinnedRecipe() { m_pinnedRecipe = DRINK_GLITCH; }

private:
    static bool hitRect(int px, int py, int x, int y, int w, int h);
    static int recipeCardFrameForDrink(DrinkId id);
    static std::vector<DrinkId> drinksForFlavor(int flavorIdx);
    static std::vector<DrinkId> drinksForType(int typeIdx);

    void renderMixerTab(AssetLoader& assets, const BitmapFont& font, bool canServe, int money);
    void renderRecipesTab(AssetLoader& assets, const BitmapFont& font);
    void renderJukeboxTab(const BitmapFont& font, const AudioPlayer& audio);
    void renderMenuTab(const BitmapFont& font, const SaveSystem& saves, const AudioPlayer& audio, int currentDay);

    BottomTab m_tab = BottomTab::MIXER;
    int m_activeSlot = 0; // 0 = 栏位 1, 1 = 栏位 2
    MixerSlotState m_slots[2];

    // 原版 CALICOMP 1.1 酒谱窗口状态
    int m_recipeSubTab = 0;      // 0=按名称, 1=按口味, 2=按种类, 3=瓶装饮品
    int m_recipePage = 0;        // 按名称模式第 0..5 页（每页 4 款，共 24 款）
    int m_recipeFilterIdx = -1;  // 选中的口味/种类下标（-1 表示显示分类列表）
    DrinkId m_selectedRecipe = DRINK_GLITCH; // 非 DRINK_GLITCH 时全屏显示官方 recipes_cn_N.vtex 原图
    DrinkId m_pinnedRecipe   = DRINK_GLITCH; // 查酒谱后自动固定到上屏底部的免记忆配方提示

    // 点唱机与系统菜单状态
    int m_jukePage = 0;
    int m_menuSubMode = 0; // 0=读取/保存, 1=设置/功能, 2=章节回顾

    std::string m_toastMsg;
    float m_toastTimer = 0.0f;
};

} // namespace vh
