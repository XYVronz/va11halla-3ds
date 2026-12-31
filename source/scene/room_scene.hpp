#pragma once

#include "../engine/asset_loader.hpp"
#include "../engine/audio_player.hpp"
#include "../engine/bitmap_font.hpp"
#include "../engine/save_system.hpp"
#include "../engine/types.hpp"
#include <3ds.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace vh {

enum class TabletPage {
    LOCKSCREEN = 0, // Boss & Me 锁屏界面
    HOME       = 1, // 原版像素 App 图标主桌面
    APP_LIST   = 2, // 新闻 / Danger/u/ / Miki 博客 列表
    APP_READER = 3, // 下屏真·手滑长图文阅读器 (199x1000 原图)
    SHOP       = 4, // 手机商店 (16件家具)
    SAVE       = 5, // 手机存档/读档
    WISH_INFO  = 6  // 今日心愿 / 房租账单
};

enum class PhoneChannel {
    EYE   = 0,
    DANGE = 1,
    MIKI  = 2
};

struct DailyWish {
    int itemId = -1;
    std::string text;
};

struct RoomAction {
    bool goToWork    = false;
    bool backToTitle = false;
    bool boughtItem  = false;
    bool launchShmup = false;
    bool requestSave = false;
    bool requestLoad = false;
    int  saveSlot    = 1;
};

/**
 * 1:1 双屏拆分版 Jill 公寓：
 * - 上屏 (400x240)：纯黑极简底 + 原版右侧 Jill 房间 (jillroom_default_spr_cn + 实时家具叠层) + 纯黑细白线 Fore 对话框 + 存款
 * - 下屏 (320x240)：居中那台原版触屏平板电脑（Boss&Me 锁屏 -> 原版 App 图标桌面 -> 下屏直接手滑阅读新闻/Danger/u//Miki 长图 + 商店 + 存档 + 小游戏，底部配原版 ↩ / ⌂ 导航键）
 */
class RoomScene {
public:
    void initData(const std::string& baseDir);
    void enter(int day, AssetLoader& assets, AudioPlayer& audio);

    RoomAction update(
        float dt,
        u32 kDown,
        u32 kHeld,
        bool touchDown,
        bool touchHeld,
        touchPosition touch,
        int& money,
        uint32_t& ownedItems,
        const SaveSystem& saves,
        AssetLoader& assets,
        AudioPlayer& audio
    );

    void renderTop(AssetLoader& assets, const BitmapFont& font, int day, int money, uint32_t ownedItems);
    void renderBottom(AssetLoader& assets, const BitmapFont& font, const SaveSystem& saves, int day, int money, uint32_t ownedItems, int shmupHigh);

    bool isJillDistracted(int day, uint32_t ownedItems) const;
    void showToast(const std::string& msg, float sec = 1.8f);

    static int nextRentDay(int currentDay);
    static int rentAmountForDay(int rentDay);

private:
    static bool hitRect(int px, int py, int x, int y, int w, int h);
    int channelCount(PhoneChannel ch) const;
    std::string currentArticleSprite() const;

    TabletPage   m_page = TabletPage::LOCKSCREEN;
    PhoneChannel m_phoneCh = PhoneChannel::EYE;

    int   m_currentDay = 1;
    int   m_shopPage = 0;
    int   m_listPage = 0;
    int   m_selectedItem = -1;

    // 下屏平板内长图阅读状态（支持手指上下直接拖拽滚动！）
    int   m_articleIdx = 0;
    float m_articleScroll = 0.0f;
    bool  m_dragging = false;
    int   m_lastTouchY = 0;

    int m_cntEye = 61;
    int m_cntDange = 25;
    int m_cntMiki = 7;

    std::vector<ShopItem> m_shopItems;
    std::vector<std::string> m_newsList;
    std::vector<std::string> m_foreLines;
    std::unordered_map<int, DailyWish> m_wishes;

    std::string m_toastMsg;
    float m_toastTimer = 0.0f;
};

} // namespace vh
