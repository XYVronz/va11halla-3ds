#include "bar_scene.hpp"
#include "room_scene.hpp"
#include "../engine/recipes.hpp"

#include <algorithm>
#include <citro2d.h>
#include <cmath>
#include <cstdio>

namespace vh {

void BarScene::init(AssetLoader& assets) {
    assets.getSprite("barground", true);
    assets.getSprite("bar_mixer_frame", true);
    assets.getSprite("no_signal_spr", true);
    assets.getSprite("anna_channel", true);
    assets.getSprite("spr_textbox_arrow", true);
}

bool BarScene::startScenario(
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
    bool autoPlayBgm
) {
    assets.clearTransient();
    m_typewriterChars = 0.0f;
    m_showLog = false;
    m_logScroll = 0;
    m_settled = false;
    m_rentFailed = false;
    m_didBreakToday = (startPc > 10);
    m_creditsScroll = 0.0f;
    m_ownedItems = ownedItems;
    m_perfectDays = perfectDays;
    m_shmupHigh = shmupHigh;
    m_distracted = distracted;
    m_mixer.resetMixer();

    m_vm.setMoney(money);
    m_vm.setServedCount(servedCount);
    m_vm.setStoryFlags(storyFlags);
    m_vm.setDrunkServed(drunkServed);
    bool ok = m_vm.loadDay(dayIndex, assets.baseDir(), startPc);

    // 决定入场过场卡（仅在新开当天 startPc==0 时播放章节片头或日期卡，读档直接进场）
    m_subTimer = 0.0f;
    m_fadeAlpha = 1.0f;
    m_chapterCardNum = 0;
    if (startPc == 0) {
        if (dayIndex == DAY_TUTORIAL) {
            m_chapterCardNum = 1;
            m_subPhase = BarSubPhase::CHAPTER_CARD;
        } else if (dayIndex == 8) {
            m_chapterCardNum = 2;
            m_subPhase = BarSubPhase::CHAPTER_CARD;
            assets.getSprite("citybase_ch2_spr", false);
            assets.getSprite("citybase_ch2_title", false);
        } else if (dayIndex == 15) {
            m_chapterCardNum = 3;
            m_subPhase = BarSubPhase::CHAPTER_CARD;
        } else if ((dayIndex >= DAY_MIN_MAIN && dayIndex <= DAY_MAX_MAIN) ||
                   (dayIndex >= DAY_PRO1 && dayIndex <= DAY_ANNA_SIDE)) {
            m_subPhase = BarSubPhase::DATE_CARD;
        } else {
            m_subPhase = BarSubPhase::PLAYING;
        }
    } else {
        m_subPhase = BarSubPhase::PLAYING;
    }

    if (autoPlayBgm) {
        if (dayIndex == DAY_ANNA_INTRO) audio.stopBgm();
        else if (dayIndex == DAY_TUTORIAL) audio.playBgm("commencing_simulation");
        else if (dayIndex == DAY_FREE_MIX) audio.playBgm("welcome_to_valhalla");
        else if (dayIndex == 1) audio.playBgm("every_day_is_night");
        else if (dayIndex == 6 || dayIndex == 13) audio.playBgm("safe_haven");
        else if (dayIndex == DAY_EPILOGUES) audio.playBgm("everything_will_be_okay");
        else if (dayIndex == DAY_ANNA_SIDE) audio.playBgm("your_love_is_a_drug");
        else if (dayIndex >= DAY_PRO1 && dayIndex <= DAY_PRO3) audio.playBgm("a_neon_glow_lights_the_way");
        else if (!audio.playlist().empty()) {
            audio.playTrackIndex((dayIndex * 3) % static_cast<int>(audio.playlist().size()));
        }
    }
    return ok;
}

void BarScene::jumpToEpilogueEvent(int eventId, AudioPlayer& audio) {
    m_vm.jumpToEventId(eventId, &audio);
    m_typewriterChars = 0.0f;
}

void BarScene::doSave(int slot, bool inRoom, int overrideDay, const AudioPlayer& audio, SaveSystem& saves, bool showNotice) {
    SaveData d{};
    d.day = static_cast<uint16_t>(overrideDay >= 0 ? overrideDay : m_vm.dayIndex());
    d.pc = static_cast<uint32_t>(inRoom ? 0 : m_vm.pc());
    d.money = m_vm.money();
    d.servedCount = m_vm.servedCount();
    d.bgmIndex = audio.currentTrackIndex();
    d.ownedItems = m_ownedItems;
    d.inRoom = inRoom ? 1 : 0;
    d.perfectDays = static_cast<uint16_t>(m_perfectDays);
    d.storyFlags = m_vm.storyFlags();
    d.drunkServed = m_vm.drunkServed();
    d.shmupHighScore = m_shmupHigh;

    int mon = static_cast<int>(d.money);
    std::string dtStr = ScriptVM::calendarDate(d.day);
    std::string wkStr = ScriptVM::calendarWeekday(d.day);
    if (inRoom) {
        std::snprintf(d.summary, sizeof(d.summary), "%s %s 公寓 | $%d", dtStr.c_str(), wkStr.c_str(), mon);
    } else {
        std::snprintf(d.summary, sizeof(d.summary), "%s %s 酒吧 | $%d", dtStr.c_str(), wkStr.c_str(), mon);
    }

    bool ok = saves.save(slot, d);
    if (showNotice) {
        m_mixer.showToast(ok ? ("已保存至存档位 " + std::to_string(slot)) : "保存失败！请检查SD卡", 1.8f);
    }
}

void BarScene::doLoad(int slot, AssetLoader& assets, AudioPlayer& audio, SaveSystem& saves, BarResult& res) {
    SaveData d{};
    if (!saves.load(slot, d)) {
        m_mixer.showToast("该档位为空", 1.5f);
        return;
    }
    m_ownedItems = d.ownedItems;
    m_perfectDays = d.perfectDays;
    m_shmupHigh = d.shmupHighScore;
    m_vm.setMoney(d.money);
    m_vm.setServedCount(d.servedCount);
    m_vm.setStoryFlags(d.storyFlags);
    m_vm.setDrunkServed(d.drunkServed);

    if (d.inRoom && d.day >= DAY_MIN_MAIN && d.day <= DAY_MAX_MAIN) {
        res.goRoom = true;
        res.nextRoomDay = d.day;
        return;
    }

    startScenario(d.day, d.pc, d.money, d.servedCount, d.ownedItems, d.perfectDays,
                  d.storyFlags, d.drunkServed, d.shmupHighScore, false, assets, audio, false);
    audio.playTrackIndex(d.bgmIndex);
    m_mixer.showToast("读取成功！", 1.8f);
}

void BarScene::computeDaySettlement() {
    if (m_settled) return;
    m_settled = true;

    int d = m_vm.dayIndex();
    m_settleBasePay = 0;
    m_settleBonus = 0;
    m_settleRent = 0;
    m_rentFailed = false;

    if (d >= DAY_MIN_MAIN && d <= DAY_MAX_MAIN) {
        m_settleBasePay = (d == 6 || d == 13) ? 0 : 100;
        if (m_settleBasePay > 0 && m_vm.dayMistakes() == 0) {
            m_settleBonus = 100;
            m_perfectDays++;
        }
        int newMoney = m_vm.money() + m_settleBasePay + m_settleBonus;

        m_settleRent = RoomScene::rentAmountForDay(d);
        if (m_settleRent > 0) {
            if (newMoney >= m_settleRent) {
                newMoney -= m_settleRent;
            } else {
                m_rentFailed = true;
                newMoney = 0;
            }
        }
        m_vm.setMoney(newMoney);
    }
}

BarResult BarScene::update(
    float dt,
    u32 kDown,
    bool touchDown,
    touchPosition touch,
    AssetLoader& assets,
    AudioPlayer& audio,
    SaveSystem& saves
) {
    BarResult res{};
    m_arrowBlink += dt;

    // 1. 电影章节片头卡 (Chapter 1 / 2 / 3)
    if (m_subPhase == BarSubPhase::CHAPTER_CARD) {
        m_subTimer += dt;
        if (m_subTimer < 0.6f) m_fadeAlpha = 1.0f - (m_subTimer / 0.6f);
        else if (m_subTimer < 2.6f) m_fadeAlpha = 0.0f;
        else if (m_subTimer < 3.2f) m_fadeAlpha = (m_subTimer - 2.6f) / 0.6f;
        else {
            m_subPhase = BarSubPhase::DATE_CARD;
            m_subTimer = 0.0f;
            m_fadeAlpha = 1.0f;
            return res;
        }
        if ((kDown & KEY_A) || touchDown) {
            m_subPhase = BarSubPhase::DATE_CARD;
            m_subTimer = 0.0f;
            m_fadeAlpha = 1.0f;
        }
        return res;
    }

    // 2. 原版日历日期过场卡 (如 星期二 / 12月13日)
    if (m_subPhase == BarSubPhase::DATE_CARD) {
        m_subTimer += dt;
        if (m_subTimer < 0.45f) m_fadeAlpha = 1.0f - (m_subTimer / 0.45f);
        else if (m_subTimer < 1.55f) m_fadeAlpha = 0.0f;
        else if (m_subTimer < 2.0f) m_fadeAlpha = (m_subTimer - 1.55f) / 0.45f;
        else {
            m_subPhase = BarSubPhase::PLAYING;
            m_subTimer = 0.0f;
            m_fadeAlpha = 1.0f;
            return res;
        }
        if ((kDown & KEY_A) || touchDown) {
            m_subPhase = BarSubPhase::PLAYING;
            m_subTimer = 0.0f;
            m_fadeAlpha = 0.8f;
        }
        return res;
    }

    // 3. 原版中场休息画面 (break_bg1 后台小憩)
    if (m_subPhase == BarSubPhase::BREAK_TIME) {
        m_subTimer += dt;
        m_fadeAlpha = std::max(0.0f, 1.0f - m_subTimer * 2.0f);
        if ((kDown & KEY_A) || touchDown) {
            audio.playSfx("door");
            assets.clearTransient();
            m_subPhase = BarSubPhase::PLAYING;
            m_fadeAlpha = 0.8f;
        }
        return res;
    }

    // 4. 原版官中片尾制作人员滚动名单 (credits_cn_0 + credits_cn_1)
    if (m_subPhase == BarSubPhase::CREDITS) {
        m_creditsScroll += dt * 30.0f;
        if ((kDown & KEY_A) || (kDown & KEY_B) || touchDown || m_creditsScroll > 1240.0f) {
            res.goTitle = true;
        }
        return res;
    }

    // 5. 原版工资条结算屏 (results_screen_spr)
    if (m_subPhase == BarSubPhase::RESULTS) {
        m_subTimer += dt;
        m_fadeAlpha = std::max(0.0f, 1.0f - m_subTimer * 2.2f);
        if ((kDown & KEY_A) || touchDown) {
            audio.playSfx("ok_sound");
            int curDay = m_vm.dayIndex();
            if (m_rentFailed) {
                uint32_t fl = m_vm.storyFlags() | FLAG_RENT_FAILED;
                startScenario(DAY_EPILOGUES, 0, 0, m_vm.servedCount(), m_ownedItems, m_perfectDays,
                              fl, m_vm.drunkServed(), m_shmupHigh, false, assets, audio, true);
                m_vm.setEpilogueQueue({6}, &audio);
                return res;
            }
            if (curDay >= DAY_MIN_MAIN && curDay < DAY_MAX_MAIN) {
                res.goRoom = true;
                res.nextRoomDay = curDay + 1;
                doSave(SaveSystem::SLOT_AUTO, true, curDay + 1, audio, saves, false);
                return res;
            }
            if (curDay == DAY_MAX_MAIN) {
                uint32_t fl = m_vm.storyFlags() | FLAG_VACATION_END;
                if ((m_ownedItems & (1u << 2)) || (m_ownedItems & (1u << 14))) fl |= FLAG_CONCERT_END;

                std::vector<int> unlocked;
                if (fl & FLAG_CURRY_END)    unlocked.push_back(1);
                if (fl & FLAG_CONCERT_END)  unlocked.push_back(2);
                if (fl & FLAG_DORO_END)     unlocked.push_back(3);
                if (fl & FLAG_ALMA_END)     unlocked.push_back(4);
                unlocked.push_back(5);

                startScenario(DAY_EPILOGUES, 0, m_vm.money(), m_vm.servedCount(), m_ownedItems, m_perfectDays,
                              fl, m_vm.drunkServed(), m_shmupHigh, false, assets, audio, true);
                m_vm.setEpilogueQueue(unlocked, &audio);
                doSave(SaveSystem::SLOT_AUTO, false, DAY_EPILOGUES, audio, saves, false);
                return res;
            }
            res.goTitle = true;
        }
        return res;
    }

    // 6. 正常吧台营业 (SUB_PLAYING)
    if (m_fadeAlpha > 0.0f) {
        m_fadeAlpha = std::max(0.0f, m_fadeAlpha - dt * 2.5f);
    }

    if (kDown & KEY_L) {
        m_showLog = !m_showLog;
        m_logScroll = 0;
        audio.playSfx(m_showLog ? "logshow" : "loghide");
    }

    if (m_showLog) {
        int maxScroll = static_cast<int>(m_vm.history().size()) - 4;
        if (maxScroll < 0) maxScroll = 0;
        if (kDown & KEY_UP) {
            if (m_logScroll < maxScroll) m_logScroll++;
            audio.playSfx("click_sound");
        } else if (kDown & KEY_DOWN) {
            if (m_logScroll > 0) m_logScroll--;
            audio.playSfx("click_sound");
        } else if (kDown & KEY_B) {
            m_showLog = false;
            audio.playSfx("loghide");
        }
        return res;
    }

    // 检查当前剧本是否播完 -> 执行原版无缝衔接逻辑！
    if (m_vm.chapterFinished()) {
        int curDay = m_vm.dayIndex();

        // 原版新游戏 Anna 梦境序幕 (Event 50 -> Event 51 惊醒) 结束后 -> 直接进入 12月13日 Jill 公寓！
        if (curDay == DAY_ANNA_INTRO) {
            res.goRoom = true;
            res.nextRoomDay = 1;
            doSave(SaveSystem::SLOT_AUTO, true, 1, audio, saves, false);
            return res;
        }

        // 关键原版无缝衔接：12月13日教程热身(tutorial.txt)结束后，不弹结算、不退公寓，
        // 零割裂直接衔接同一晚的 script1.txt（Dana 扛着 Kim 进门）！
        if (curDay == DAY_TUTORIAL) {
            int keepMoney = m_vm.money();
            int keepServed = m_vm.servedCount();
            uint32_t keepFlags = m_vm.storyFlags();
            int keepDrunk = m_vm.drunkServed();
            m_vm.loadDay(1, assets.baseDir(), 0);
            m_vm.setMoney(keepMoney);
            m_vm.setServedCount(keepServed);
            m_vm.setStoryFlags(keepFlags);
            m_vm.setDrunkServed(keepDrunk);
            m_typewriterChars = 0.0f;
            m_didBreakToday = false;
            audio.playBgm("every_day_is_night");
            doSave(SaveSystem::SLOT_AUTO, false, 1, audio, saves, false);
            return res;
        }

        // 后日谈结束 -> 自动播放原版官中片尾制作人员滚动名单！
        if (curDay == DAY_EPILOGUES) {
            assets.clearTransient();
            assets.getSprite("credits_cn_0", false);
            assets.getSprite("credits_cn_1", false);
            m_subPhase = BarSubPhase::CREDITS;
            m_creditsScroll = -220.0f;
            audio.playBgm("until_we_meet_again");
            return res;
        }

        // DLC 序章自动连播 Pro1 -> Pro2 -> Pro3
        if (curDay == DAY_PRO1 || curDay == DAY_PRO2) {
            startScenario(curDay + 1, 0, m_vm.money(), m_vm.servedCount(), m_ownedItems, m_perfectDays,
                          m_vm.storyFlags(), m_vm.drunkServed(), m_shmupHigh, false, assets, audio, true);
            return res;
        }

        // Day 1..19 正常营业结束 -> 切入原版工资条结算屏 (results_screen_spr)
        if (curDay >= DAY_MIN_MAIN && curDay <= DAY_MAX_MAIN) {
            computeDaySettlement();
            assets.clearTransient();
            assets.getSprite("results_screen_spr", false);
            m_subPhase = BarSubPhase::RESULTS;
            m_subTimer = 0.0f;
            m_fadeAlpha = 1.0f;
            audio.playBgm("final_result");
            return res;
        }

        res.goTitle = true;
        return res;
    }

    // 正常对话推进
    const ScriptLine* line = m_vm.currentLine();
    bool isTyping = false;
    if (line) {
        if (m_typewriterChars < static_cast<float>(line->total_codepoints)) {
            m_typewriterChars += dt * 40.0f;
            if (m_typewriterChars > static_cast<float>(line->total_codepoints)) {
                m_typewriterChars = static_cast<float>(line->total_codepoints);
            }
            isTyping = true;
        }
    }

    if ((kDown & KEY_A) || (kDown & KEY_B)) {
        m_vm.advance(m_typewriterChars, audio);
        audio.playSfx("click_sound");

        // 营业中段自动插入原版中场休息（Break Time）：仅工作日 Day 1..18，过半场且非点单/非分支时触发一次
        int curDay = m_vm.dayIndex();
        if (!m_didBreakToday && curDay >= 1 && curDay <= 18 && curDay != 6 && curDay != 13 &&
            !m_vm.waitingForDrink() && !m_vm.isInBranch() && m_vm.totalLines() > 200 &&
            m_vm.pc() > m_vm.totalLines() / 2) {
            m_didBreakToday = true;
            assets.clearTransient();
            assets.getSprite("break_bg1", false);
            m_subPhase = BarSubPhase::BREAK_TIME;
            m_subTimer = 0.0f;
            m_fadeAlpha = 1.0f;
            audio.playSfx("door");
            return res;
        }
    }

    m_vm.update(dt, isTyping);

    bool canServe = !m_vm.chapterFinished() && (m_vm.waitingForDrink() || (m_vm.dayIndex() == DAY_FREE_MIX));
    MixerAction act = m_mixer.update(dt, kDown, touchDown, touch, canServe, audio);

    if (act.toggleLog) {
        m_showLog = !m_showLog;
        m_logScroll = 0;
        return res;
    }
    if (act.goRoom) {
        int rd = m_vm.dayIndex();
        if (rd < DAY_MIN_MAIN || rd > DAY_MAX_MAIN) rd = 1;
        res.goRoom = true;
        res.nextRoomDay = rd;
        return res;
    }
    if (act.goTitle) {
        res.goTitle = true;
        return res;
    }
    if (act.requestSave) {
        doSave(act.saveSlot, false, -1, audio, saves, true);
        return res;
    }
    if (act.requestLoad) {
        doLoad(act.saveSlot, assets, audio, saves, res);
        return res;
    }
    if (act.requestDay) {
        startScenario(act.targetDay, 0, m_vm.money(), m_vm.servedCount(), m_ownedItems, m_perfectDays,
                      m_vm.storyFlags(), m_vm.drunkServed(), m_shmupHigh, false, assets, audio, true);
        doSave(SaveSystem::SLOT_AUTO, false, act.targetDay, audio, saves, false);
        return res;
    }
    if (act.served) {
        m_vm.onDrinkServed(act.drink, m_typewriterChars, audio);
        if (m_vm.lastEarn() > 0) {
            m_mixer.showToast("小费 +$" + std::to_string(m_vm.lastEarn()), 1.5f);
        }
        doSave(SaveSystem::SLOT_AUTO, false, -1, audio, saves, false);
    }

    return res;
}

void BarScene::renderHistoryOverlay(const BitmapFont& font) {
    C2D_DrawRectSolid(8, 12, 0.80f, TOP_W - 16, TOP_H - 24, C2D_Color32(0x0B, 0x06, 0x16, 0xF2));
    C2D_DrawRectSolid(8, 12, 0.82f, TOP_W - 16, 2, C2D_Color32(0x56, 0xF0, 0xFF, 0xFF));
    font.drawText(16, 18, 0.85f, C2D_Color32(0x56, 0xF0, 0xFF, 0xFF), "对话记录（方向键上下翻阅，L / B 关闭）");

    const auto& hist = m_vm.history();
    if (hist.empty()) {
        font.drawText(16, 44, 0.85f, C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), "暂无记录");
        return;
    }

    int endIdx = static_cast<int>(hist.size()) - m_logScroll;
    int startIdx = endIdx - 4;
    if (startIdx < 0) startIdx = 0;

    float y = 38.0f;
    for (int i = startIdx; i < endIdx && i < static_cast<int>(hist.size()); ++i) {
        C2D_DrawRectSolid(14, y - 2, 0.82f, TOP_W - 28, 44, C2D_Color32(0x18, 0x10, 0x28, 0xD0));
        font.drawRichWrapped(18.0f, y, 0.85f, TOP_W - 36.0f, hist[i].spans, -1, 3);
        y += 47.0f;
    }
}

void BarScene::renderResultsScreen(AssetLoader& assets, const BitmapFont& font) {
    if (const VTexSprite* bg = assets.getSprite("results_screen_spr", false)) {
        C2D_DrawImageAt(bg->image, 0.0f, 0.0f, 0.1f, nullptr, 1.0f, 1.0f);
    }
    // 居中半透明暗色工资条面板
    C2D_DrawRectSolid(38, 28, 0.30f, TOP_W - 76, 184, C2D_Color32(0x0B, 0x06, 0x16, 0xDC));
    C2D_DrawRectSolid(38, 28, 0.32f, TOP_W - 76, 2, C2D_Color32(0xE8, 0x45, 0x9C, 0xFF));
    C2D_DrawRectSolid(38, 210, 0.32f, TOP_W - 76, 2, C2D_Color32(0x56, 0xF0, 0xFF, 0xFF));

    int d = m_vm.dayIndex();
    std::string header = ScriptVM::calendarDate(d) + " " + ScriptVM::calendarWeekday(d) + " · 下班结算";
    if (m_rentFailed) header = "房租逾期 · 驱逐通知";
    font.drawText((TOP_W - font.measureWidth(header)) * 0.5f, 40, 0.4f,
                  m_rentFailed ? C2D_Color32(0xFF, 0x55, 0x66, 0xFF) : C2D_Color32(0x56, 0xF0, 0xFF, 0xFF),
                  header);

    char l1[64], l2[64], l3[64], l4[64], l5[64];
    std::snprintf(l1, sizeof(l1), "基础薪资：           +$%d", m_settleBasePay);
    std::snprintf(l2, sizeof(l2), "今日小费：           +$%d", m_vm.dayDrinkEarn());
    std::snprintf(l3, sizeof(l3), "无失误奖励：         +$%d", m_settleBonus);
    std::snprintf(l4, sizeof(l4), "本月房租扣除：       -$%d", m_settleRent);
    std::snprintf(l5, sizeof(l5), "当前存款结余：        $%d", m_vm.money());

    font.drawText(68, 70,  0.4f, C2D_Color32(0xF2, 0xF4, 0xFA, 0xFF), l1);
    font.drawText(68, 90,  0.4f, C2D_Color32(0xF2, 0xF4, 0xFA, 0xFF), l2);
    font.drawText(68, 110, 0.4f, m_settleBonus > 0 ? C2D_Color32(0x52, 0xE6, 0x8A, 0xFF) : C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), l3);
    if (m_settleRent > 0) {
        font.drawText(68, 130, 0.4f, m_rentFailed ? C2D_Color32(0xFF, 0x55, 0x66, 0xFF) : C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF), l4);
    }
    C2D_DrawRectSolid(64, 150, 0.35f, TOP_W - 128, 1, C2D_Color32(0x52, 0x3A, 0x7A, 0xFF));
    font.drawText(68, 158, 0.4f, C2D_Color32(0x52, 0xE6, 0x8A, 0xFF), l5);

    const char* tip = m_rentFailed ? "按 A 继续"
                    : (d == DAY_MAX_MAIN ? "按 A 进入结局后日谈" : "按 A 回到公寓休息");
    font.drawText((TOP_W - font.measureWidth(tip)) * 0.5f, 186, 0.4f, C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF), tip);
}

void BarScene::renderTop(AssetLoader& assets, const BitmapFont& font, const AudioPlayer& audio) {
    (void)audio;
    C2D_DrawRectSolid(0, 0, 0.0f, TOP_W, TOP_H, C2D_Color32(0x00, 0x00, 0x00, 0xFF));

    // 1. Chapter 1 / 2 / 3 电影片头卡
    if (m_subPhase == BarSubPhase::CHAPTER_CARD) {
        if (m_chapterCardNum == 2) {
            if (const VTexSprite* bg = assets.getSprite("citybase_ch2_spr", false)) {
                C2D_DrawImageAt(bg->image, 0.0f, 0.0f, 0.1f, nullptr, 1.0f, 1.0f);
            }
            if (const VTexSprite* tt = assets.getSprite("citybase_ch2_title", false)) {
                C2D_DrawImageAt(tt->image, 0.0f, 0.0f, 0.2f, nullptr, 1.0f, 1.0f);
            }
        }
        const char* en = (m_chapterCardNum == 1) ? "Chapter 1: Primera"
                       : (m_chapterCardNum == 2 ? "Chapter 2: Segunda" : "Chapter 3: Tercera");
        const char* cn = (m_chapterCardNum == 1) ? "第一章 · 霓虹之光照亮前路"
                       : (m_chapterCardNum == 2 ? "第二章 · 我依然在这里" : "第三章 · 再见，感谢所有的美酒");
        font.drawText((TOP_W - font.measureWidth(en)) * 0.5f, 92, 0.4f, C2D_Color32(0x56, 0xF0, 0xFF, 0xFF), en);
        font.drawText((TOP_W - font.measureWidth(cn)) * 0.5f, 118, 0.4f, C2D_Color32(0xF5, 0xF5, 0xFA, 0xFF), cn);
    } else if (m_subPhase == BarSubPhase::DATE_CARD) {
        // 2. 原版极简黑底日期过场卡
        int d = m_vm.dayIndex();
        std::string wk = ScriptVM::calendarWeekday(d);
        std::string dt = ScriptVM::calendarDate(d);
        font.drawText((TOP_W - font.measureWidth(wk)) * 0.5f, 96, 0.4f, C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), wk);
        font.drawText((TOP_W - font.measureWidth(dt)) * 0.5f, 118, 0.4f, C2D_Color32(0xF5, 0xF5, 0xFA, 0xFF), dt);
    } else if (m_subPhase == BarSubPhase::BREAK_TIME) {
        // 3. 原版中场休息后台画面 (break_bg1)
        if (const VTexSprite* bk = assets.getSprite("break_bg1", false)) {
            C2D_DrawImageAt(bk->image, 0.0f, 0.0f, 0.1f, nullptr, 1.0f, 1.0f);
        }
        C2D_DrawRectSolid(0, 206, 0.4f, TOP_W, 34, C2D_Color32(0x08, 0x05, 0x12, 0xD8));
        const char* t = "中场休息 · 在后台稍作喘息（按 A 回到吧台继续营业）";
        font.drawText((TOP_W - font.measureWidth(t)) * 0.5f, 217, 0.5f, C2D_Color32(0xF5, 0xF5, 0xFA, 0xFF), t);
    } else if (m_subPhase == BarSubPhase::RESULTS) {
        // 4. 原版下班工资条结算屏
        renderResultsScreen(assets, font);
    } else if (m_subPhase == BarSubPhase::CREDITS) {
        // 5. 原版官中片尾制作人员滚动名单
        if (const VTexSprite* c0 = assets.getSprite("credits_cn_0", false)) {
            C2D_DrawImageAt(c0->image, 0.0f, -m_creditsScroll, 0.2f, nullptr, 1.0f, 1.0f);
            if (const VTexSprite* c1 = assets.getSprite("credits_cn_1", false)) {
                C2D_DrawImageAt(c1->image, 0.0f, -m_creditsScroll + c0->orig_h, 0.2f, nullptr, 1.0f, 1.0f);
            }
        }
    } else {
        // 6. 纯净无遮挡的 400x240 原版吧台与剧情对话（彻底移除顶部工具黑条！）
        float shakeX = 0.0f;
        float shakeY = 0.0f;
        if (m_vm.shakeTimer() > 0.0f) {
            float amp = m_vm.shakeTimer() * 14.0f;
            shakeX = std::sin(m_vm.shakeTimer() * 75.0f) * amp;
            shakeY = std::cos(m_vm.shakeTimer() * 92.0f) * (amp * 0.6f);
        }

        int curDay = m_vm.dayIndex();
        if (m_vm.blackoutMode()) {
            // 原版惊醒黑屏段落（如 Anna 梦境后 Jill 醒来），保持纯黑仅显示下方对话框
        } else if (!m_vm.activeEndingCg().empty()) {
            if (const VTexSprite* cg = assets.getSprite(m_vm.activeEndingCg(), false)) {
                C2D_DrawImageAt(cg->image, shakeX, shakeY, 0.1f, nullptr, 1.0f, 1.0f);
            }
        } else if (curDay == 6 || curDay == 13) {
            // 周日休息日背景 (codec_bg)
            if (const VTexSprite* cb = assets.getSprite("codec_bg", false)) {
                C2D_DrawImageAt(cb->image, shakeX, shakeY, 0.1f, nullptr, 1.0f, 1.0f);
            }
        } else {
            if (const VTexSprite* bg = assets.getSprite("barground", true)) {
                // 顶部完整露出原版 KIRIRIN Light 霓虹灯牌和电视机！
                C2D_DrawImageAt(bg->image, shakeX, -6.0f + shakeY, 0.1f, nullptr, 1.0f, 1.0f);
            }
            // 原版吧台电视屏幕画面（NO SIGNAL，触发 [ANNA:] 时闪烁 anna_channel）
            const char* tvSpr = (m_vm.glitchTimer() > 0.0f) ? "anna_channel" : "no_signal_spr";
            if (const VTexSprite* tv = assets.getSprite(tvSpr, true)) {
                C2D_DrawImageAt(tv->image, 228.0f + shakeX, 20.0f + shakeY, 0.15f, nullptr, 1.0f, 1.0f);
            }
        }

        if (m_vm.activeEndingCg().empty() && !m_vm.blackoutMode()) {
            for (const auto& kv : m_vm.characters()) {
                const StageCharacter& ch = kv.second;
                if (!ch.visible) continue;

                std::string bodyName, eyesName, lipsName;
                ScriptVM::resolveCharacterSprites(ch, assets, bodyName, eyesName, lipsName);

                const VTexSprite* body = assets.getSprite(bodyName, false);
                if (!body) continue;

                float drawX = ch.x - static_cast<float>(body->orig_w) * 0.5f + shakeX;
                float drawY = 200.0f - static_cast<float>(body->orig_h) + shakeY;
                if (drawY < -20.0f) drawY = -20.0f;

                C2D_DrawImageAt(body->image, drawX, drawY, 0.30f, nullptr, 1.0f, 1.0f);

                if (!eyesName.empty()) {
                    if (const VTexSprite* eyes = assets.getSprite(eyesName, false)) {
                        // 仅叠加与主体等尺寸的全画幅眼睛图层，避免 ingram_eyes/kira_eyes 等局部裁切块错位飘在左上角
                        if (eyes->orig_w == body->orig_w && eyes->orig_h == body->orig_h) {
                            C2D_DrawImageAt(eyes->image, drawX, drawY, 0.35f, nullptr, 1.0f, 1.0f);
                        }
                    }
                }
                if (!lipsName.empty()) {
                    if (const VTexSprite* lips = assets.getSprite(lipsName, false)) {
                        if (lips->orig_w == body->orig_w && lips->orig_h == body->orig_h) {
                            C2D_DrawImageAt(lips->image, drawX, drawY, 0.40f, nullptr, 1.0f, 1.0f);
                        }
                    }
                }
            }
        }

        if (!m_vm.activeMiniCg().empty()) {
            if (const VTexSprite* mcg = assets.getSprite(m_vm.activeMiniCg(), false)) {
                float mx = (TOP_W - mcg->orig_w) * 0.5f + shakeX;
                float my = 12.0f + shakeY;
                C2D_DrawRectSolid(mx - 2, my - 2, 0.44f, mcg->orig_w + 4, mcg->orig_h + 4, C2D_Color32(0xE8, 0x45, 0x9C, 0xFF));
                C2D_DrawImageAt(mcg->image, mx, my, 0.46f, nullptr, 1.0f, 1.0f);
            }
        }

        if (m_vm.glitchTimer() > 0.0f) {
            int bandY = static_cast<int>(std::fmod(m_vm.glitchTimer() * 480.0f, 200.0f));
            C2D_DrawRectSolid(0, bandY, 0.48f, TOP_W, 8, C2D_Color32(0x56, 0xF0, 0xFF, 0x80));
            C2D_DrawRectSolid(0, (bandY + 70) % 210, 0.48f, TOP_W, 5, C2D_Color32(0xFF, 0x2A, 0x88, 0x90));
        }

        // 底部原版暗色赛博凹槽对话框（1:1 匹配原版 bar_frame / frame_sprite 质感，去除紫粉粗边框）
        constexpr float frameY = 164.0f;
        C2D_DrawRectSolid(0.0f, frameY, 0.56f, TOP_W, TOP_H - frameY, C2D_Color32(0x16, 0x12, 0x22, 0xFF));
        C2D_DrawRectSolid(0.0f, frameY, 0.58f, TOP_W, 1.0f, C2D_Color32(0x2C, 0x25, 0x40, 0xFF));

        constexpr float boxX = 6.0f;
        constexpr float boxY = 168.0f;
        constexpr float boxW = TOP_W - 12.0f;
        constexpr float boxH = 66.0f;

        C2D_DrawRectSolid(boxX, boxY, 0.60f, boxW, boxH, C2D_Color32(0x00, 0x00, 0x00, 0xFF));
        uint32_t borderCol = C2D_Color32(0x2C, 0x26, 0x3E, 0xFF);
        C2D_DrawRectSolid(boxX, boxY, 0.65f, boxW, 1.0f, borderCol);
        C2D_DrawRectSolid(boxX, boxY + boxH - 1.0f, 0.65f, boxW, 1.0f, borderCol);
        C2D_DrawRectSolid(boxX, boxY, 0.65f, 1.0f, boxH, borderCol);
        C2D_DrawRectSolid(boxX + boxW - 1.0f, boxY, 0.65f, 1.0f, boxH, borderCol);

        if (const ScriptLine* line = m_vm.currentLine()) {
            int showCount = static_cast<int>(m_typewriterChars);
            font.drawRichWrapped(boxX + 8.0f, boxY + 6.0f, 0.70f, boxW - 22.0f, line->spans, showCount, 4);

            if (showCount >= line->total_codepoints && !m_vm.chapterFinished()) {
                bool canMixNow = m_vm.waitingForDrink() || (m_vm.dayIndex() == DAY_FREE_MIX);
                if (canMixNow) {
                    // 保留自己翻找酒谱的乐趣：绝不自动剧透配方！
                    // 仅当玩家在蓝框酒谱里手动点击「固定配方」后，才在黑底对话框最底行显示该酒的彩色配方；
                    // 未固定时，仅保留原版风格的顾客需求提醒（分心时隐藏）。
                    DrinkId tipDrink = m_mixer.pinnedRecipe();
                    if (tipDrink != DRINK_GLITCH) {
                        const DrinkRecipe& r = RecipeEngine::getRecipe(tipDrink);
                        static const char* kShort[ING_COUNT] = { "Ade", "Bro", "Del", "Fla", "Kar" };
                        std::vector<BitmapFont::ColorSpan> fspans;
                        fspans.push_back({ std::string(r.name_en) + ": ", C2D_Color32(0xF4, 0xF6, 0xFA, 0xFF) });
                        for (int i = 0; i < ING_COUNT; ++i) {
                            if (i == ING_KARMOTRINE && r.optional_karmotrine) {
                                fspans.push_back({ "?Kar ", RecipeEngine::ingredientColor(ING_KARMOTRINE) });
                            } else if (r.ing[i] > 0) {
                                fspans.push_back({ std::to_string(r.ing[i]) + kShort[i] + " ",
                                                   RecipeEngine::ingredientColor(static_cast<Ingredient>(i)) });
                            }
                        }
                        std::string proc = "|";
                        if (r.iced) proc += " 加冰";
                        if (r.aged) proc += " 陈化";
                        proc += r.blended ? " 调和>5s" : " 调制";
                        fspans.push_back({ proc, C2D_Color32(0xFF, 0xD8, 0x5A, 0xFF) });
                        font.drawRichWrapped(boxX + 8.0f, boxY + boxH - 16.0f, 0.76f, boxW - 16.0f, fspans, -1, 1);
                    } else if (!m_distracted && !m_vm.orderHint().empty()) {
                        std::string h = m_vm.orderHint();
                        int hw = font.measureWidth(h);
                        font.drawText(boxX + boxW - hw - 8.0f, boxY + boxH - 16.0f, 0.75f,
                                      C2D_Color32(0x88, 0x92, 0xAA, 0xFF), h);
                    }
                } else if (std::fmod(m_arrowBlink, 0.8f) < 0.45f) {
                    if (const VTexSprite* arr = assets.getSprite("spr_textbox_arrow", true)) {
                        C2D_DrawImageAt(arr->image, boxX + boxW - 14.0f, boxY + boxH - 14.0f, 0.75f, nullptr, 1.0f, 1.0f);
                    }
                }
            }
        }

        if (m_showLog) {
            renderHistoryOverlay(font);
        }
    }

    if (m_fadeAlpha > 0.01f) {
        uint8_t a = static_cast<uint8_t>(std::min(1.0f, m_fadeAlpha) * 255.0f);
        C2D_DrawRectSolid(0, 0, 0.95f, TOP_W, TOP_H, C2D_Color32(0x00, 0x00, 0x00, a));
    }
}

void BarScene::renderBottom(
    AssetLoader& assets,
    const BitmapFont& font,
    const AudioPlayer& audio,
    const SaveSystem& saves
) {
    // 过场卡 / 休息 / 结算 / 片尾期间下屏保持极简纯黑沉浸（不露杂乱调酒器！）
    if (m_subPhase != BarSubPhase::PLAYING) {
        C2D_DrawRectSolid(0, 0, 0.0f, BOT_W, BOT_H, C2D_Color32(0x00, 0x00, 0x00, 0xFF));
        if (m_subPhase == BarSubPhase::BREAK_TIME) {
            const char* t = "中场休息中 · 点击或按 A 回到吧台";
            font.drawText((BOT_W - font.measureWidth(t)) * 0.5f, 112, 0.3f, C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), t);
        } else if (m_subPhase == BarSubPhase::RESULTS) {
            const char* t = "点击屏幕或按 A 继续";
            font.drawText((BOT_W - font.measureWidth(t)) * 0.5f, 112, 0.3f, C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), t);
        } else if (m_subPhase == BarSubPhase::CREDITS) {
            const char* t = "感谢游玩 VA-11 Hall-A（按 B 返回主菜单）";
            font.drawText((BOT_W - font.measureWidth(t)) * 0.5f, 112, 0.3f, C2D_Color32(0x9A, 0x8E, 0xB5, 0xFF), t);
        }
        return;
    }

    bool canServe = !m_vm.chapterFinished() && (m_vm.waitingForDrink() || (m_vm.dayIndex() == DAY_FREE_MIX));
    std::string hint = m_vm.orderHint();
    if (hint.empty()) {
        // 非点单时，在下屏柔和显示真实日期与当前曲目，不再污染上屏画面
        hint = ScriptVM::calendarDate(m_vm.dayIndex()) + " " + ScriptVM::calendarWeekday(m_vm.dayIndex());
    } else if (m_distracted && m_vm.waitingForDrink() && m_vm.dayIndex() >= DAY_MIN_MAIN && m_vm.dayIndex() <= DAY_MAX_MAIN) {
        hint = "Jill分心中…请看上屏或按L翻记录";
    }
    m_mixer.render(assets, font, audio, saves, canServe, hint, m_vm.dayIndex(), m_vm.money());
}

} // namespace vh
