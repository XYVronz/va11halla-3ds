#pragma once

#include "../engine/asset_loader.hpp"
#include "../engine/audio_player.hpp"
#include "../engine/bitmap_font.hpp"
#include "../engine/mixer_ui.hpp"
#include "../engine/save_system.hpp"
#include "../engine/script_vm.hpp"
#include <3ds.h>

namespace vh {

enum class BarSubPhase {
    CHAPTER_CARD = 0, // Chapter 1 / 2 / 3 电影章节片头卡
    DATE_CARD    = 1, // 每日开店前的真实日期转场卡 (如 星期二 / 12月13日)
    PLAYING      = 2, // 纯净无遮挡的吧台营业与对话
    BREAK_TIME   = 3, // 原版中场休息画面 (break_bg1 后台小憩)
    RESULTS      = 4, // 原版下班工资条结算 (results_screen_spr)
    CREDITS      = 5  // 原版官中片尾制作人员滚动名单 (credits_cn_0/1)
};

struct BarResult {
    bool goRoom = false;
    bool goTitle = false;
    int nextRoomDay = 1;
};

class BarScene {
public:
    void init(AssetLoader& assets);

    bool startScenario(
        int dayIndex,
        size_t startPc,
        int money,
        int servedCount,
        uint32_t ownedItems,
        int perfectDays,
        uint32_t storyFlags,
        int drunkServed,
        int shmupHigh,
        bool distracted,
        AssetLoader& assets,
        AudioPlayer& audio,
        bool autoPlayBgm = true
    );

    void jumpToEpilogueEvent(int eventId, AudioPlayer& audio);

    BarResult update(
        float dt,
        u32 kDown,
        bool touchDown,
        touchPosition touch,
        AssetLoader& assets,
        AudioPlayer& audio,
        SaveSystem& saves
    );

    void renderTop(AssetLoader& assets, const BitmapFont& font, const AudioPlayer& audio);
    void renderBottom(AssetLoader& assets, const BitmapFont& font, const AudioPlayer& audio, const SaveSystem& saves);

    int dayIndex() const { return m_vm.dayIndex(); }
    int money() const { return m_vm.money(); }
    int servedCount() const { return m_vm.servedCount(); }
    uint32_t ownedItems() const { return m_ownedItems; }
    int perfectDays() const { return m_perfectDays; }
    uint32_t storyFlags() const { return m_vm.storyFlags(); }
    int drunkServed() const { return m_vm.drunkServed(); }
    int shmupHigh() const { return m_shmupHigh; }

    void setOwnedItems(uint32_t mask) { m_ownedItems = mask; }
    void setPerfectDays(int d) { m_perfectDays = d; }
    void setMoney(int m) { m_vm.setMoney(m); }
    void setStoryFlags(uint32_t f) { m_vm.setStoryFlags(f); }
    void setDrunkServed(int d) { m_vm.setDrunkServed(d); }
    void setShmupHigh(int s) { m_shmupHigh = s; }

    void doSave(int slot, bool inRoom, int overrideDay, const AudioPlayer& audio, SaveSystem& saves, bool showNotice);

private:
    void doLoad(int slot, AssetLoader& assets, AudioPlayer& audio, SaveSystem& saves, BarResult& res);
    void computeDaySettlement();
    void renderHistoryOverlay(const BitmapFont& font);
    void renderResultsScreen(AssetLoader& assets, const BitmapFont& font);

    ScriptVM m_vm;
    MixerUI m_mixer;

    BarSubPhase m_subPhase = BarSubPhase::PLAYING;
    float m_subTimer = 0.0f;
    float m_fadeAlpha = 0.0f;
    int   m_chapterCardNum = 0; // 1, 2, 3
    bool  m_didBreakToday = false;
    float m_creditsScroll = 0.0f;

    uint32_t m_ownedItems = 0;
    int m_perfectDays = 0;
    int m_shmupHigh = 0;
    bool m_distracted = false;

    bool m_settled = false;
    int m_settleBasePay = 0;
    int m_settleBonus = 0;
    int m_settleRent = 0;
    bool m_rentFailed = false;

    float m_typewriterChars = 0.0f;
    float m_arrowBlink = 0.0f;
    bool m_showLog = false;
    int m_logScroll = 0;
};

} // namespace vh
