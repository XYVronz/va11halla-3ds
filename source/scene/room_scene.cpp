#include "room_scene.hpp"
#include "../engine/script_vm.hpp"

#include <algorithm>
#include <citro2d.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace vh {

namespace {
const uint32_t COL_BLACK   = C2D_Color32(0x00, 0x00, 0x00, 0xFF);
const uint32_t COL_PANEL   = C2D_Color32(0x14, 0x0E, 0x22, 0xFF);
const uint32_t COL_ACTIVE  = C2D_Color32(0x2E, 0x1E, 0x4C, 0xFF);
const uint32_t COL_BORDER  = C2D_Color32(0x4E, 0x3A, 0x74, 0xFF);
const uint32_t COL_ACCENT  = C2D_Color32(0xE8, 0x45, 0x9C, 0xFF);
const uint32_t COL_CYAN    = C2D_Color32(0x56, 0xF0, 0xFF, 0xFF);
const uint32_t COL_GREEN   = C2D_Color32(0x52, 0xE6, 0x8A, 0xFF);
const uint32_t COL_GOLD    = C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF);
const uint32_t COL_WHITE   = C2D_Color32(0xF5, 0xF5, 0xFA, 0xFF);
const uint32_t COL_DIM     = C2D_Color32(0x98, 0x8E, 0xB0, 0xFF);

// 下屏居中平板电脑精确坐标 (内屏 199x204 与原版完全等宽 1:1!)
constexpr int TAB_X = 60;
constexpr int TAB_Y = 4;
constexpr int TAB_W = 199;
constexpr int TAB_H = 204;

const char* englishWeekdayShort(int day) {
    static const char* kEn[7] = { "TUE", "WED", "THU", "FRI", "SAT", "SUN", "MON" };
    if (day <= 1) return kEn[0];
    return kEn[(day - 1) % 7];
}
} // namespace

void RoomScene::initData(const std::string& baseDir) {
    m_shopItems.clear();
    {
        std::ifstream ifs(baseDir + "/data/shop_items.txt");
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;
            size_t p1 = line.find('|');
            size_t p2 = line.find('|', p1 + 1);
            size_t p3 = line.find('|', p2 + 1);
            size_t p4 = line.find('|', p3 + 1);
            if (p4 == std::string::npos) continue;
            ShopItem it{};
            it.id = std::atoi(line.substr(0, p1).c_str());
            it.sprite_name = line.substr(p1 + 1, p2 - p1 - 1);
            it.price = std::atoi(line.substr(p2 + 1, p3 - p2 - 1).c_str());
            it.name_cn = line.substr(p3 + 1, p4 - p3 - 1);
            it.desc_cn = line.substr(p4 + 1);
            m_shopItems.push_back(std::move(it));
        }
    }

    m_newsList.clear();
    {
        std::ifstream ifs(baseDir + "/data/news.txt");
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) m_newsList.push_back(line);
        }
    }

    m_foreLines.clear();
    {
        std::ifstream ifs(baseDir + "/data/fore_lines.txt");
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) m_foreLines.push_back(line);
        }
    }

    m_wishes.clear();
    {
        std::ifstream ifs(baseDir + "/data/wishes.txt");
        std::string line;
        while (std::getline(ifs, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t p1 = line.find('|');
            size_t p2 = line.find('|', p1 + 1);
            if (p2 == std::string::npos) continue;
            int day = std::atoi(line.substr(0, p1).c_str());
            int iid = std::atoi(line.substr(p1 + 1, p2 - p1 - 1).c_str());
            m_wishes[day] = { iid, line.substr(p2 + 1) };
        }
    }

    {
        std::ifstream ifs(baseDir + "/data/phone_counts.txt");
        std::string line;
        if (std::getline(ifs, line)) {
            int a = 61, b = 25, c = 7;
            if (std::sscanf(line.c_str(), "%d|%d|%d", &a, &b, &c) == 3) {
                m_cntEye = a;
                m_cntDange = b;
                m_cntMiki = c;
            }
        }
    }
}

void RoomScene::enter(int day, AssetLoader& assets, AudioPlayer& audio) {
    m_currentDay = day;
    m_page = TabletPage::LOCKSCREEN;
    m_selectedItem = -1;
    m_articleScroll = 0.0f;
    m_dragging = false;
    m_toastTimer = 0.0f;
    assets.clearTransient();
    assets.getSprite("jillroom_default_spr_cn", false);
    assets.getSprite("tablet_bg1_spr", false);
    audio.playBgm("safe_haven");
}

void RoomScene::showToast(const std::string& msg, float sec) {
    m_toastMsg = msg;
    m_toastTimer = sec;
}

bool RoomScene::isJillDistracted(int day, uint32_t ownedItems) const {
    auto it = m_wishes.find(day);
    if (it == m_wishes.end()) return false;
    return (ownedItems & (1u << it->second.itemId)) == 0;
}

int RoomScene::nextRentDay(int currentDay) {
    if (currentDay <= 5) return 5;
    if (currentDay <= 10) return 10;
    if (currentDay <= 15) return 15;
    return 19;
}

int RoomScene::rentAmountForDay(int rentDay) {
    if (rentDay == 5)  return 600;
    if (rentDay == 10) return 1000;
    if (rentDay == 15) return 1500;
    if (rentDay == 19) return 2000;
    return 0;
}

bool RoomScene::hitRect(int px, int py, int x, int y, int w, int h) {
    return px >= x && px < x + w && py >= y && py < y + h;
}

int RoomScene::channelCount(PhoneChannel ch) const {
    if (ch == PhoneChannel::EYE) return m_cntEye;
    if (ch == PhoneChannel::DANGE) return m_cntDange;
    return m_cntMiki;
}

std::string RoomScene::currentArticleSprite() const {
    if (m_phoneCh == PhoneChannel::EYE) return "phone_eye_" + std::to_string(m_articleIdx);
    if (m_phoneCh == PhoneChannel::DANGE) return "phone_dange_" + std::to_string(m_articleIdx);
    return "phone_miki_" + std::to_string(m_articleIdx);
}

RoomAction RoomScene::update(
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
) {
    RoomAction act{};
    if (m_toastTimer > 0.0f) {
        m_toastTimer -= dt;
        if (m_toastTimer < 0.0f) m_toastTimer = 0.0f;
    }

    // 快捷键：按 A 直接去酒吧上班（锁屏/桌面时）
    if ((kDown & KEY_A) && (m_page == TabletPage::LOCKSCREEN || m_page == TabletPage::HOME)) {
        audio.playSfx("door");
        act.goToWork = true;
        return act;
    }

    // 按 B 键逐级返回平板上一页
    if (kDown & KEY_B) {
        if (m_page == TabletPage::APP_READER) {
            m_page = TabletPage::APP_LIST;
            assets.clearTransient();
            audio.playSfx("cancel_sound");
            return act;
        } else if (m_page != TabletPage::LOCKSCREEN && m_page != TabletPage::HOME) {
            m_page = TabletPage::HOME;
            m_selectedItem = -1;
            audio.playSfx("cancel_sound");
            return act;
        } else if (m_page == TabletPage::HOME) {
            m_page = TabletPage::LOCKSCREEN;
            audio.playSfx("cancel_sound");
            return act;
        }
    }

    // 下屏平板内长图文滑动：支持手指直接拖拽 + 方向键/摇杆平滑滚动！
    if (m_page == TabletPage::APP_READER) {
        float maxScroll = (m_phoneCh == PhoneChannel::EYE) ? 800.0f
                        : (m_phoneCh == PhoneChannel::DANGE ? 600.0f : 380.0f);
        if (kHeld & KEY_DOWN) m_articleScroll += 210.0f * dt;
        if (kHeld & KEY_UP)   m_articleScroll -= 210.0f * dt;
        circlePosition cpad{};
        hidCircleRead(&cpad);
        if (std::abs(cpad.dy) > 25) m_articleScroll -= (static_cast<float>(cpad.dy) / 156.0f) * 230.0f * dt;

        if (touchDown && hitRect(touch.px, touch.py, TAB_X, TAB_Y, TAB_W, TAB_H)) {
            m_dragging = true;
            m_lastTouchY = touch.py;
        } else if (touchHeld && m_dragging) {
            int dy = m_lastTouchY - touch.py;
            m_articleScroll += static_cast<float>(dy);
            m_lastTouchY = touch.py;
        } else if (!touchHeld) {
            m_dragging = false;
        }
        m_articleScroll = std::max(0.0f, std::min(maxScroll, m_articleScroll));
    } else {
        m_dragging = false;
    }

    const int maxShopPage = m_shopItems.empty() ? 0 : (static_cast<int>(m_shopItems.size()) - 1) / 4;
    const int curChCnt    = channelCount(m_phoneCh);
    const int maxListPage = (curChCnt > 0) ? (curChCnt - 1) / 5 : 0;

    if (m_page == TabletPage::SHOP) {
        if (kDown & KEY_LEFT)  { m_shopPage = (m_shopPage > 0) ? m_shopPage - 1 : maxShopPage; audio.playSfx("pageturn"); }
        if (kDown & KEY_RIGHT) { m_shopPage = (m_shopPage < maxShopPage) ? m_shopPage + 1 : 0; audio.playSfx("pageturn"); }
    } else if (m_page == TabletPage::APP_LIST) {
        if (kDown & KEY_LEFT)  { m_listPage = (m_listPage > 0) ? m_listPage - 1 : maxListPage; audio.playSfx("pageturn"); }
        if (kDown & KEY_RIGHT) { m_listPage = (m_listPage < maxListPage) ? m_listPage + 1 : 0; audio.playSfx("pageturn"); }
    }

    if (!touchDown) return act;
    int tx = touch.px, ty = touch.py;

    // 右下极简点击热区：【去上班 →】(x: 262..320, y: 204..240)
    if (hitRect(tx, ty, 262, 204, 58, 36)) {
        audio.playSfx("door");
        act.goToWork = true;
        return act;
    }
    // 购买游戏卡带 (item 4) 后，右侧才出现小游戏入口 (x: 262..320, y: 90..150)
    if ((ownedItems & (1u << 4)) && hitRect(tx, ty, 262, 90, 58, 60)) {
        audio.playSfx("click_to_start");
        act.launchShmup = true;
        return act;
    }
    // 左下极简点击热区：【退出】(x: 0..56, y: 204..240)
    if (hitRect(tx, ty, 0, 204, 56, 36)) {
        audio.playSfx("cancel_sound");
        act.backToTitle = true;
        return act;
    }

    // 平板底部原版导航栏：↩ 返回 (x: 68..148, y: 209..236) 与 ⌂ 主页 (x: 168..248, y: 209..236)
    if (ty >= 209 && tx >= TAB_X && tx < TAB_X + TAB_W) {
        if (tx < TAB_X + TAB_W / 2) {
            // 返回键
            if (m_page == TabletPage::APP_READER) {
                m_page = TabletPage::APP_LIST;
                assets.clearTransient();
                audio.playSfx("cancel_sound");
            } else if (m_page == TabletPage::LOCKSCREEN) {
                m_page = TabletPage::HOME;
                audio.playSfx("ok_sound");
            } else if (m_page != TabletPage::HOME) {
                m_page = TabletPage::HOME;
                m_selectedItem = -1;
                audio.playSfx("cancel_sound");
            } else {
                m_page = TabletPage::LOCKSCREEN;
                audio.playSfx("cancel_sound");
            }
        } else {
            // 主页键
            if (m_page == TabletPage::APP_READER) assets.clearTransient();
            m_page = (m_page == TabletPage::LOCKSCREEN) ? TabletPage::HOME : TabletPage::HOME;
            m_selectedItem = -1;
            audio.playSfx("buttonclick");
        }
        return act;
    }

    // 仅处理平板内屏区域点击
    if (!hitRect(tx, ty, TAB_X, TAB_Y, TAB_W, TAB_H)) return act;
    int lx = tx - TAB_X;
    int ly = ty - TAB_Y;

    if (m_page == TabletPage::LOCKSCREEN) {
        // 戳锁屏解锁平板！
        m_page = TabletPage::HOME;
        audio.playSfx("ok_sound");
        return act;
    }

    if (m_page == TabletPage::HOME) {
        // 严格 1:1 匹配原版 PC 平板主屏 4 行磁贴与剧情天数解锁顺序！
        // Row 1 (ly: 4..52): 左 47px (Day1: ADD APP, Day2+: Danger/u/) | 右 141px (蓝底 TUE 13/12 欢迎Jill -> 心愿与账单)
        if (ly >= 4 && ly < 53) {
            if (lx < 53) {
                if (m_currentDay >= 2) {
                    m_phoneCh = PhoneChannel::DANGE;
                    m_listPage = 0;
                    m_page = TabletPage::APP_LIST;
                    audio.playSfx("buttonclick");
                } else {
                    audio.playSfx("buttonnoclick");
                    showToast("该应用将于次日解锁", 1.5f);
                }
            } else {
                m_page = TabletPage::WISH_INFO;
                audio.playSfx("buttonclick");
            }
        }
        // Row 2 (ly: 54..102): 左 94px (AE 新闻) | 右 94px (青底音乐 ♪ 切歌)
        else if (ly >= 54 && ly < 103) {
            if (lx < 100) {
                m_phoneCh = PhoneChannel::EYE;
                m_listPage = 0;
                m_page = TabletPage::APP_LIST;
                audio.playSfx("buttonclick");
            } else {
                audio.nextTrack();
                audio.playSfx("jukechange");
                showToast("曲目：" + audio.currentTrackTitle(), 1.6f);
            }
        }
        // Row 3 (ly: 104..152): 全宽 Life Backup 1.1 (存档/读档)
        else if (ly >= 104 && ly < 153) {
            m_page = TabletPage::SAVE;
            audio.playSfx("buttonclick");
        }
        // Row 4 (ly: 154..202): 左 (Day1-2: ADD APP, Day3+: Miki博客) | 右 (Day1-2: ADD APP, Day3+: NanoCamo/商店)
        else if (ly >= 154 && ly < 203) {
            if (lx < 100) {
                if (m_currentDay >= 3) {
                    m_phoneCh = PhoneChannel::MIKI;
                    m_listPage = 0;
                    m_page = TabletPage::APP_LIST;
                    audio.playSfx("buttonclick");
                } else {
                    audio.playSfx("buttonnoclick");
                    showToast("尚未安装该应用", 1.4f);
                }
            } else {
                if (m_currentDay >= 2) {
                    m_page = TabletPage::SHOP;
                    audio.playSfx("buttonclick");
                } else {
                    audio.playSfx("buttonnoclick");
                    showToast("商店将于次日开启", 1.4f);
                }
            }
        }
        return act;
    }

    if (m_page == TabletPage::APP_LIST) {
        // 5 行文章列表 (ly: 22..172)
        for (int row = 0; row < 5; ++row) {
            int idx = m_listPage * 5 + row;
            if (idx >= curChCnt) break;
            int ry = 22 + row * 30;
            if (ly >= ry && ly < ry + 27) {
                assets.clearTransient();
                m_articleIdx = idx;
                m_articleScroll = 0.0f;
                m_page = TabletPage::APP_READER;
                audio.playSfx("ok_sound");
                return act;
            }
        }
        // 底部翻页 (ly: 176..202)
        if (ly >= 176) {
            if (lx < 96) {
                m_listPage = (m_listPage > 0) ? m_listPage - 1 : maxListPage;
                audio.playSfx("pageturn");
            } else {
                m_listPage = (m_listPage < maxListPage) ? m_listPage + 1 : 0;
                audio.playSfx("pageturn");
            }
        }
        return act;
    }

    if (m_page == TabletPage::SHOP) {
        for (int row = 0; row < 4; ++row) {
            int idx = m_shopPage * 4 + row;
            if (idx >= static_cast<int>(m_shopItems.size())) break;
            int ry = 22 + row * 38;
            if (ly >= ry && ly < ry + 35) {
                m_selectedItem = idx;
                const ShopItem& it = m_shopItems[idx];
                bool owned = (ownedItems & (1u << it.id)) != 0;
                if (lx >= 142 && !owned) {
                    if (money >= it.price) {
                        money -= it.price;
                        ownedItems |= (1u << it.id);
                        audio.playSfx("ok_sound");
                        showToast("已购入：" + it.name_cn, 1.8f);
                        act.boughtItem = true;
                    } else {
                        audio.playSfx("buttonnoclick");
                        showToast("存款不足！", 1.4f);
                    }
                } else {
                    audio.playSfx("click_sound");
                }
                return act;
            }
        }
        if (ly >= 176) {
            if (lx < 96) {
                m_shopPage = (m_shopPage > 0) ? m_shopPage - 1 : maxShopPage;
                audio.playSfx("pageturn");
            } else {
                m_shopPage = (m_shopPage < maxShopPage) ? m_shopPage + 1 : 0;
                audio.playSfx("pageturn");
            }
        }
        return act;
    }

    if (m_page == TabletPage::SAVE) {
        for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
            int ry = 24 + s * 44;
            if (ly >= ry && ly < ry + 40) {
                if (s > 0 && lx >= 108 && lx < 152) {
                    act.requestSave = true;
                    act.saveSlot = s;
                    audio.playSfx("ok_sound");
                } else if (lx >= 154) {
                    if (saves.exists(s)) {
                        act.requestLoad = true;
                        act.saveSlot = s;
                        audio.playSfx("ok_sound");
                    } else {
                        audio.playSfx("buttonnoclick");
                    }
                }
                return act;
            }
        }
    }

    return act;
}

void RoomScene::renderTop(AssetLoader& assets, const BitmapFont& font, int day, int money, uint32_t ownedItems) {
    // 100% 复刻原版右侧画面：纯黑底 + 居中原版 Jill 房间 + 细白框 Fore 对话框 + 底部存款！
    C2D_DrawRectSolid(0, 0, 0.0f, TOP_W, TOP_H, COL_BLACK);

    constexpr float rx = (TOP_W - 276.0f) * 0.5f; // 62.0f 完美居中
    constexpr float ry = 0.0f;

    if (const VTexSprite* roomBg = assets.getSprite("jillroom_default_spr_cn", false)) {
        C2D_DrawImageAt(roomBg->image, rx, ry, 0.10f, nullptr, 1.0f, 1.0f);
    }

    // 实时叠加全部已购家具（注意 jillroom_default_spr_cn 顶部有 21px 页签，家具 276x166 对齐 y=ry+21！）
    float zLayer = 0.15f;
    for (const auto& it : m_shopItems) {
        if (ownedItems & (1u << it.id)) {
            if (const VTexSprite* furn = assets.getSprite(it.sprite_name, false)) {
                C2D_DrawImageAt(furn->image, rx, ry + 21.0f, zLayer, nullptr, 1.0f, 1.0f);
                zLayer += 0.01f;
            }
        }
    }

    // 下方原版纯黑细白线对话框 (与房间 276px 等宽对齐！)
    constexpr float bx = rx;
    constexpr float by = 186.0f;
    constexpr float bw = 276.0f;
    constexpr float bh = 37.0f;
    C2D_DrawRectSolid(bx, by, 0.40f, bw, bh, COL_BLACK);
    C2D_DrawRectSolid(bx, by, 0.45f, bw, 1.0f, COL_WHITE);
    C2D_DrawRectSolid(bx, by + bh - 1.0f, 0.45f, bw, 1.0f, COL_WHITE);
    C2D_DrawRectSolid(bx, by, 0.45f, 1.0f, bh, COL_WHITE);
    C2D_DrawRectSolid(bx + bw - 1.0f, by, 0.45f, 1.0f, bh, COL_WHITE);

    std::string dialogTxt;
    if (m_page == TabletPage::SHOP && m_selectedItem >= 0 && m_selectedItem < static_cast<int>(m_shopItems.size())) {
        dialogTxt = m_shopItems[m_selectedItem].desc_cn;
    } else if (!m_foreLines.empty()) {
        // Day 1 (12月13日) 固定优先显示原版第一句经典 Fore 对话：“那么，那封信是谁发来的？”
        size_t idx = (day <= 1) ? 0 : (static_cast<size_t>(day - 1) % m_foreLines.size());
        dialogTxt = m_foreLines[idx];
        // 将 "Fore": ... Jill: ... 或 Jill: ... "Fore": ... 按原版拆分为两行显示！
        size_t spJill = dialogTxt.find(" Jill:");
        if (spJill != std::string::npos) dialogTxt[spJill] = '\n';
        size_t spFore = dialogTxt.find(" \"Fore\":");
        if (spFore != std::string::npos) dialogTxt[spFore] = '\n';
    }
    std::vector<BitmapFont::ColorSpan> spans = { { dialogTxt, COL_WHITE } };
    font.drawRichWrapped(bx + 6.0f, by + 4.0f, 0.50f, bw - 12.0f, spans, -1, 2);

    // 最底部原版极简信息行（左侧原版退出/上班提示，右侧纯白存款 $XXX）
    font.drawText(bx, 226.0f, 0.50f, COL_WHITE, "按 A 去酒吧上班");

    char monBuf[32];
    std::snprintf(monBuf, sizeof(monBuf), "存款：$%d", money);
    font.drawText(bx + bw - font.measureWidth(monBuf), 226.0f, 0.50f, COL_WHITE, monBuf);
}

void RoomScene::renderBottom(
    AssetLoader& assets,
    const BitmapFont& font,
    const SaveSystem& saves,
    int day,
    int money,
    uint32_t ownedItems,
    int shmupHigh
) {
    C2D_DrawRectSolid(0, 0, 0.0f, BOT_W, BOT_H, COL_BLACK);

    // ---- 1. 先渲染平板内屏内容 (z: 0.1..0.35) ----
    C2D_DrawRectSolid(TAB_X, TAB_Y, 0.05f, TAB_W, TAB_H, C2D_Color32(0x0A, 0x06, 0x12, 0xFF));

    if (m_page == TabletPage::LOCKSCREEN) {
        if (const VTexSprite* lockBg = assets.getSprite("tablet_bg1_spr", false)) {
            C2D_DrawImageAt(lockBg->image, TAB_X, TAB_Y, 0.12f, nullptr, 1.0f, 1.0f);
        }
        // 原版锁屏左上角日期与欢迎语 (如 "TUE 13/12" / "欢迎，Jill！")
        char dline[32];
        std::snprintf(dline, sizeof(dline), "%s %d/12", englishWeekdayShort(day), 12 + day);
        font.drawText(TAB_X + 8, TAB_Y + 8, 0.25f, COL_WHITE, dline);
        font.drawText(TAB_X + 8, TAB_Y + 24, 0.25f, COL_WHITE, "欢迎，Jill！");

        if (const VTexSprite* lockIc = assets.getSprite("candado_spr", true)) {
            C2D_DrawImageAt(lockIc->image, TAB_X + 84, TAB_Y + 132, 0.25f, nullptr, 1.0f, 1.0f);
        }
        const char* tip = "点击屏幕解锁手机";
        font.drawText(TAB_X + (TAB_W - font.measureWidth(tip)) * 0.5f, TAB_Y + 174, 0.25f, COL_CYAN, tip);
    } else if (m_page == TabletPage::HOME) {
        // 1:1 复刻原版 PC 平板主屏：品红条纹壁纸 + 4 行原版磁贴（严格按天数解锁，Day 1 无小游戏！）
        C2D_DrawRectSolid(TAB_X, TAB_Y, 0.08f, TAB_W, TAB_H, C2D_Color32(0x8E, 0x14, 0x48, 0xFF));
        for (int y = TAB_Y; y < TAB_Y + TAB_H; y += 2) {
            C2D_DrawRectSolid(TAB_X, static_cast<float>(y), 0.09f, TAB_W, 1.0f, C2D_Color32(0x76, 0x0E, 0x3A, 0xFF));
        }

        constexpr float sy = 48.0f / 51.0f; // 精确将 4x51px 放进 204px 内屏且保留 2px 间距

        // Row 1 (y = TAB_Y + 4): 左 ADD APP / Danger/u/ (47x48) | 右 蓝底时钟欢迎磁贴 (141x48)
        const char* r1Left = (day >= 2) ? "dangeruicon_spr" : "addappsmall_spr";
        if (const VTexSprite* sp = assets.getSprite(r1Left, true)) {
            C2D_DrawImageAt(sp->image, TAB_X + 5.0f, TAB_Y + 4.0f, 0.20f, nullptr, 1.0f, sy);
        }
        if (day >= 2) {
            if (const VTexSprite* al = assets.getSprite("dange_alert_spr", true)) {
                C2D_DrawImageAt(al->image, TAB_X + 5.0f, TAB_Y + 4.0f, 0.22f, nullptr, 1.0f, sy);
            }
        }
        if (const VTexSprite* clk = assets.getSprite("clockicon_spr", true)) {
            C2D_DrawImageAt(clk->image, TAB_X + 54.0f, TAB_Y + 4.0f, 0.20f, nullptr, 1.0f, sy);
        }
        char dline[32];
        std::snprintf(dline, sizeof(dline), "%s %d/12", englishWeekdayShort(day), 12 + day);
        font.drawText(TAB_X + 60.0f, TAB_Y + 12.0f, 0.25f, COL_WHITE, dline);
        font.drawText(TAB_X + 60.0f, TAB_Y + 29.0f, 0.25f, COL_WHITE, "欢迎，Jill！");

        // Row 2 (y = TAB_Y + 54): 左 AE 新闻 + 黄色感叹号 (94x48) | 右 青底音乐 ♪ (94x48)
        if (const VTexSprite* ae = assets.getSprite("augmentedeyeicon_spr", true)) {
            C2D_DrawImageAt(ae->image, TAB_X + 5.0f, TAB_Y + 54.0f, 0.20f, nullptr, 1.0f, sy);
        }
        if (const VTexSprite* al = assets.getSprite("ae_alert_spr", true)) {
            C2D_DrawImageAt(al->image, TAB_X + 5.0f, TAB_Y + 54.0f, 0.22f, nullptr, 1.0f, sy);
        }
        if (const VTexSprite* ms = assets.getSprite("musicicon_spr", true)) {
            C2D_DrawImageAt(ms->image, TAB_X + 101.0f, TAB_Y + 54.0f, 0.20f, nullptr, 1.0f, sy);
        }

        // Row 3 (y = TAB_Y + 104): 全宽 Life Backup 1.1 save & load (189x48)
        if (const VTexSprite* sv = assets.getSprite("save_icon", true)) {
            C2D_DrawImageAt(sv->image, TAB_X + 5.0f, TAB_Y + 104.0f, 0.20f, nullptr, 1.0f, sy);
        }

        // Row 4 (y = TAB_Y + 154): 左 ADD APP / Miki 博客 | 右 ADD APP / NanoCamo(商店)
        const char* r4Left = (day >= 3) ? "mikiicon_spr" : "addappicon_spr";
        if (const VTexSprite* sp = assets.getSprite(r4Left, true)) {
            C2D_DrawImageAt(sp->image, TAB_X + 5.0f, TAB_Y + 154.0f, 0.20f, nullptr, 1.0f, sy);
        }
        if (day >= 3) {
            if (const VTexSprite* al = assets.getSprite("miki_alert_spr", true)) {
                C2D_DrawImageAt(al->image, TAB_X + 5.0f, TAB_Y + 154.0f, 0.22f, nullptr, 1.0f, sy);
            }
        }
        const char* r4Right = (day >= 2) ? "nanocamo_spr" : "addappicon_spr";
        if (const VTexSprite* sp = assets.getSprite(r4Right, true)) {
            C2D_DrawImageAt(sp->image, TAB_X + 101.0f, TAB_Y + 154.0f, 0.20f, nullptr, 1.0f, sy);
        }
    } else if (m_page == TabletPage::APP_LIST) {
        const char* hdr = (m_phoneCh == PhoneChannel::EYE) ? "The Augmented Eye"
                        : (m_phoneCh == PhoneChannel::DANGE ? "Danger/u/ 匿名版" : "*Kira* Miki 博客");
        C2D_DrawRectSolid(TAB_X, TAB_Y, 0.15f, TAB_W, 18, C2D_Color32(0x28, 0x16, 0x42, 0xFF));
        font.drawText(TAB_X + 6, TAB_Y + 3, 0.25f, COL_CYAN, hdr);

        int cnt = channelCount(m_phoneCh);
        int maxPage = (cnt > 0) ? (cnt - 1) / 5 : 0;
        for (int row = 0; row < 5; ++row) {
            int idx = m_listPage * 5 + row;
            if (idx >= cnt) break;
            int y = TAB_Y + 22 + row * 30;
            C2D_DrawRectSolid(TAB_X + 3, y, 0.15f, TAB_W - 6, 27, COL_PANEL);
            C2D_DrawRectSolid(TAB_X + 3, y, 0.18f, 2, 27, COL_GOLD);

            std::string title;
            if (m_phoneCh == PhoneChannel::EYE && idx < static_cast<int>(m_newsList.size())) {
                title = m_newsList[idx];
            } else if (m_phoneCh == PhoneChannel::EYE) {
                title = "特别报道 #" + std::to_string(idx + 1);
            } else if (m_phoneCh == PhoneChannel::DANGE) {
                title = "匿名讨论串 #" + std::to_string(idx + 1);
            } else {
                title = "Miki 博客日志 #" + std::to_string(idx + 1);
            }
            if (title.size() > 36) title = title.substr(0, 35);
            font.drawText(TAB_X + 8, y + 7, 0.25f, COL_WHITE, title);
        }

        C2D_DrawRectSolid(TAB_X + 4, TAB_Y + 178, 0.18f, 70, 22, COL_ACTIVE);
        font.drawText(TAB_X + 18, TAB_Y + 183, 0.25f, COL_WHITE, "< 上页");
        char pb[32];
        std::snprintf(pb, sizeof(pb), "%d/%d", m_listPage + 1, maxPage + 1);
        font.drawText(TAB_X + 88, TAB_Y + 183, 0.25f, COL_DIM, pb);
        C2D_DrawRectSolid(TAB_X + 125, TAB_Y + 178, 0.18f, 70, 22, COL_ACTIVE);
        font.drawText(TAB_X + 139, TAB_Y + 183, 0.25f, COL_WHITE, "下页 >");
    } else if (m_page == TabletPage::APP_READER) {
        // 下屏 1:1 渲染原版 199x1000/800/575 高清中文长图，支持手指直接拖拽滑动！
        if (const VTexSprite* art = assets.getSprite(currentArticleSprite(), false)) {
            C2D_DrawImageAt(art->image, TAB_X, TAB_Y - m_articleScroll, 0.15f, nullptr, 1.0f, 1.0f);
        }
        // 上下黑色裁切遮罩，保证长图绝不溢出手机屏幕外框！
        C2D_DrawRectSolid(0, 0, 0.50f, BOT_W, TAB_Y, COL_BLACK);
        C2D_DrawRectSolid(0, TAB_Y + TAB_H, 0.50f, BOT_W, BOT_H - (TAB_Y + TAB_H), COL_BLACK);
    } else if (m_page == TabletPage::SHOP) {
        C2D_DrawRectSolid(TAB_X, TAB_Y, 0.15f, TAB_W, 18, C2D_Color32(0x38, 0x16, 0x36, 0xFF));
        font.drawText(TAB_X + 6, TAB_Y + 3, 0.25f, COL_ACCENT, "Glitch City 网购商店");

        int maxPage = m_shopItems.empty() ? 0 : (static_cast<int>(m_shopItems.size()) - 1) / 4;
        for (int row = 0; row < 4; ++row) {
            int idx = m_shopPage * 4 + row;
            if (idx >= static_cast<int>(m_shopItems.size())) break;
            const ShopItem& it = m_shopItems[idx];
            bool owned = (ownedItems & (1u << it.id)) != 0;
            bool sel = (idx == m_selectedItem);
            int y = TAB_Y + 22 + row * 38;

            C2D_DrawRectSolid(TAB_X + 3, y, 0.15f, TAB_W - 6, 35, sel ? COL_ACTIVE : COL_PANEL);
            font.drawText(TAB_X + 6, y + 3, 0.25f, COL_WHITE, it.name_cn);
            char pb[24];
            std::snprintf(pb, sizeof(pb), "$%d", it.price);
            font.drawText(TAB_X + 6, y + 18, 0.25f, owned ? COL_GREEN : COL_GOLD, owned ? "已摆进房间" : pb);

            if (!owned) {
                bool ok = (money >= it.price);
                C2D_DrawRectSolid(TAB_X + 144, y + 6, 0.20f, 48, 22, ok ? C2D_Color32(0x20, 0x74, 0x52, 0xFF) : C2D_Color32(0x30, 0x24, 0x3C, 0xFF));
                font.drawText(TAB_X + 156, y + 11, 0.25f, ok ? COL_WHITE : COL_DIM, "购买");
            }
        }
        C2D_DrawRectSolid(TAB_X + 4, TAB_Y + 178, 0.18f, 70, 22, COL_ACTIVE);
        font.drawText(TAB_X + 18, TAB_Y + 183, 0.25f, COL_WHITE, "< 上页");
        char pb[32];
        std::snprintf(pb, sizeof(pb), "%d/%d", m_shopPage + 1, maxPage + 1);
        font.drawText(TAB_X + 88, TAB_Y + 183, 0.25f, COL_DIM, pb);
        C2D_DrawRectSolid(TAB_X + 125, TAB_Y + 178, 0.18f, 70, 22, COL_ACTIVE);
        font.drawText(TAB_X + 139, TAB_Y + 183, 0.25f, COL_WHITE, "下页 >");
    } else if (m_page == TabletPage::SAVE) {
        C2D_DrawRectSolid(TAB_X, TAB_Y, 0.15f, TAB_W, 18, C2D_Color32(0x18, 0x30, 0x48, 0xFF));
        font.drawText(TAB_X + 6, TAB_Y + 3, 0.25f, COL_CYAN, "手机存档 / 读档");
        const char* snames[4] = { "自动档", "档位 1", "档位 2", "档位 3" };
        for (int s = 0; s < SaveSystem::SLOT_COUNT; ++s) {
            int y = TAB_Y + 24 + s * 44;
            C2D_DrawRectSolid(TAB_X + 3, y, 0.15f, TAB_W - 6, 40, COL_PANEL);
            font.drawText(TAB_X + 6, y + 3, 0.25f, (s == 0) ? COL_CYAN : COL_WHITE, snames[s]);
            std::string sum = saves.getSlotSummary(s);
            if (sum.size() > 26) sum = sum.substr(0, 25);
            font.drawText(TAB_X + 6, y + 20, 0.25f, COL_DIM, sum);

            if (s > 0) {
                C2D_DrawRectSolid(TAB_X + 110, y + 6, 0.20f, 40, 24, C2D_Color32(0x20, 0x6E, 0x4A, 0xFF));
                font.drawText(TAB_X + 118, y + 12, 0.25f, COL_WHITE, "存");
            }
            bool has = saves.exists(s);
            C2D_DrawRectSolid(TAB_X + 154, y + 6, 0.20f, 40, 24, has ? C2D_Color32(0x26, 0x56, 0x82, 0xFF) : C2D_Color32(0x2C, 0x24, 0x3A, 0xFF));
            font.drawText(TAB_X + 162, y + 12, 0.25f, has ? COL_WHITE : COL_DIM, "读");
        }
    } else if (m_page == TabletPage::WISH_INFO) {
        C2D_DrawRectSolid(TAB_X, TAB_Y, 0.15f, TAB_W, 18, C2D_Color32(0x20, 0x2C, 0x46, 0xFF));
        font.drawText(TAB_X + 6, TAB_Y + 3, 0.25f, COL_GOLD, "今日心愿与账单");

        int rDay = nextRentDay(day);
        int rAmt = rentAmountForDay(rDay);
        char b1[48], b2[48], b3[48];
        std::snprintf(b1, sizeof(b1), "下次房租：12月%d日", 12 + rDay);
        std::snprintf(b2, sizeof(b2), "房租金额：$%d", rAmt);
        std::snprintf(b3, sizeof(b3), "射击最高分：%d", shmupHigh);
        font.drawText(TAB_X + 8, TAB_Y + 26, 0.25f, COL_WHITE, b1);
        font.drawText(TAB_X + 8, TAB_Y + 44, 0.25f, (money >= rAmt) ? COL_GREEN : COL_ACCENT, b2);
        font.drawText(TAB_X + 8, TAB_Y + 62, 0.25f, COL_CYAN, b3);

        C2D_DrawRectSolid(TAB_X + 6, TAB_Y + 82, 0.20f, TAB_W - 12, 1, COL_BORDER);
        auto wit = m_wishes.find(day);
        std::string wt = "Jill 今天心情稳定，上班能够专注！";
        uint32_t wc = COL_GREEN;
        if (wit != m_wishes.end()) {
            bool bought = (ownedItems & (1u << wit->second.itemId)) != 0;
            wt = bought ? "已买到心仪商品！今天可以专注工作。" : ("心愿：" + wit->second.text);
            wc = bought ? COL_GREEN : COL_GOLD;
        }
        std::vector<BitmapFont::ColorSpan> sp = { { wt, wc } };
        font.drawRichWrapped(TAB_X + 8, TAB_Y + 90, 0.25f, TAB_W - 16, sp, -1, 6);
    }

    // ---- 2. 原版平板纯白机身外框与底部 ↩ / ⌂ 导航栏 (z: 0.60..0.75，盖在长图裁切区之上！) ----
    C2D_DrawRectSolid(TAB_X - 2, TAB_Y - 2, 0.60f, TAB_W + 4, 2, COL_WHITE);
    C2D_DrawRectSolid(TAB_X - 2, TAB_Y + TAB_H, 0.60f, TAB_W + 4, 2, COL_WHITE);
    C2D_DrawRectSolid(TAB_X - 2, 236, 0.60f, TAB_W + 4, 2, COL_WHITE);
    C2D_DrawRectSolid(TAB_X - 2, TAB_Y - 2, 0.60f, 2, 238, COL_WHITE);
    C2D_DrawRectSolid(TAB_X + TAB_W, TAB_Y - 2, 0.60f, 2, 238, COL_WHITE);

    if (const VTexSprite* ret = assets.getSprite("return_spr", true)) {
        C2D_DrawImageAt(ret->image, TAB_X + 20, 210, 0.70f, nullptr, 1.0f, 1.0f);
    }
    if (const VTexSprite* hm = assets.getSprite("home_spr", true)) {
        C2D_DrawImageAt(hm->image, TAB_X + 114, 210, 0.70f, nullptr, 1.0f, 1.0f);
    }

    // ---- 3. 机身外侧极简纯黑文字区（与 PC 原版底部极简文字风完全一致，去掉自绘紫框！）----
    font.drawText(14, 218, 0.65f, COL_DIM, "退出");
    font.drawText(270, 218, 0.65f, COL_WHITE, "上班->");

    // 仅当购入“杂乱的游戏卡带”(item 4) 后，才在房间解锁 Model Warrior Julianne 小游戏入口
    if (ownedItems & (1u << 4)) {
        font.drawText(268, 112, 0.65f, COL_GOLD, "小游戏");
    }

    // 左侧中段：若是阅读器提示“可手滑”
    if (m_page == TabletPage::APP_READER) {
        font.drawText(7, 88,  0.65f, COL_CYAN, "可手滑");
        font.drawText(7, 104, 0.65f, COL_DIM,  "或↑↓");
        font.drawText(7, 120, 0.65f, COL_DIM,  "滚动");
    }

    if (m_toastTimer > 0.0f && !m_toastMsg.empty()) {
        C2D_DrawRectSolid(TAB_X + 6, 178, 0.85f, TAB_W - 12, 22, C2D_Color32(0x0A, 0x06, 0x16, 0xF0));
        C2D_DrawRectSolid(TAB_X + 6, 178, 0.87f, TAB_W - 12, 2, COL_CYAN);
        font.drawText(TAB_X + (TAB_W - font.measureWidth(m_toastMsg)) * 0.5f, 183, 0.90f, COL_CYAN, m_toastMsg);
    }
}

} // namespace vh
