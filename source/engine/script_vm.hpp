#pragma once

#include "asset_loader.hpp"
#include "audio_player.hpp"
#include "bitmap_font.hpp"
#include "types.hpp"
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

namespace vh {

struct ScriptCommand {
    std::string tag;
    std::string arg1;
    std::string arg2;
};

struct ScriptLine {
    std::vector<ScriptCommand> commands;
    std::vector<BitmapFont::ColorSpan> spans;
    int total_codepoints = 0;
    int event_end = -1;
    bool starts_mix = false;
    bool has_res = false;
};

struct OrderBranch {
    size_t start_line = 0;
    size_t end_line = 0;
};

struct OrderFlow {
    size_t mix_line = 0;
    size_t converge_line = 0;
    int target_drink_id = 0;
    int req_big = 0;
    int req_iced = 0;
    int req_aged = 0;
    int req_alc = 0;
    std::string flavor;
    std::string dtype;
    std::string hint;
    std::vector<OrderBranch> branches;
};

struct LogEntry {
    std::vector<BitmapFont::ColorSpan> spans;
};

/**
 * VA-11 Hall-A 完整移植版剧本引擎
 * - 支持全 28 个官中剧本（教程、Day 1~19、DLC 1.2 序章 1~3、Anna 线、6 大结局后日谈、摸鱼彩蛋、自由调酒）
 * - 支持原版特效标签：[SHAKE:] 震屏、[ANNA:] 故障闪烁、[SHOW:...,minicg_*] 特写插画、[SHOW:0,*_end_obj] 全屏结局 CG、[STOPMUSIC:]/[SILENCE:]
 * - 支持当日酒水收益、失误次数统计、40 句对话历史 Log 及读档精准舞台还原
 */
class ScriptVM {
public:
    bool loadDay(int dayIndex, const std::string& baseDir, size_t startPc = 0);
    void enterFreeMix();
    bool jumpToEventId(int eventId, AudioPlayer* audio);

    void advance(float& typewriterChars, AudioPlayer& audio);
    void onDrinkServed(const MixedDrink& drink, float& typewriterChars, AudioPlayer& audio);
    void update(float dt, bool isTyping);

    int dayIndex() const { return m_dayIndex; }
    size_t pc() const { return m_pc; }
    size_t totalLines() const { return m_lines.size(); }
    bool isInBranch() const { return m_inBranch; }
    int money() const { return m_money; }
    void setMoney(int m) { m_money = m; }
    int servedCount() const { return m_servedCount; }
    void setServedCount(int c) { m_servedCount = c; }
    int lastEarn() const { return m_lastEarn; }
    int dayDrinkEarn() const { return m_dayDrinkEarn; }
    int dayMistakes() const { return m_dayMistakes; }
    uint32_t storyFlags() const { return m_storyFlags; }
    void setStoryFlags(uint32_t f) { m_storyFlags = f; }
    int drunkServed() const { return m_drunkServed; }
    void setDrunkServed(int d) { m_drunkServed = d; }
    void setEpilogueQueue(const std::vector<int>& startEventIds, AudioPlayer* audio);

    bool waitingForDrink() const { return m_waitingDrink; }
    bool chapterFinished() const { return m_finished; }
    bool blackoutMode() const { return m_blackout; }
    const std::string& orderHint() const { return m_orderHint; }
    DrinkId currentTargetDrink() const;

    float shakeTimer() const { return m_shakeTimer; }
    float glitchTimer() const { return m_glitchTimer; }
    const std::string& activeMiniCg() const { return m_activeMiniCg; }
    const std::string& activeEndingCg() const { return m_activeEndingCg; }

    const ScriptLine* currentLine() const;
    const std::unordered_map<std::string, StageCharacter>& characters() const { return m_chars; }
    const std::deque<LogEntry>& history() const { return m_history; }

    static std::string scenarioTitle(int dayIndex);
    static std::string calendarDate(int dayIndex);
    static std::string calendarWeekday(int dayIndex);
    static int chapterNumberForDay(int dayIndex);

    static void resolveCharacterSprites(
        const StageCharacter& ch,
        AssetLoader& assets,
        std::string& outBody,
        std::string& outEyes,
        std::string& outLips
    );

private:
    static ScriptLine parseLine(const std::string& raw);
    void loadFlowFile(const std::string& flowPath);
    void executeCurrentLine(AudioPlayer* audio, bool recordLog);
    void jumpToEventAfter(int eventId, AudioPlayer* audio);
    void applyXS(const std::string& key, const std::string& val);
    void applyShow(const std::string& xStr, const std::string& sprName);
    void pushHistory(const ScriptLine& line);

    int m_dayIndex = DAY_TUTORIAL;
    std::vector<ScriptLine> m_lines;
    std::unordered_map<int, size_t> m_eventLineIdx;
    std::unordered_map<size_t, OrderFlow> m_flowsByMixLine;
    size_t m_pc = 0;

    bool m_inBranch = false;
    size_t m_activeBranchEnd = 0;
    size_t m_activeConvergeLine = 0;

    int m_phase = 1;
    int m_money = 200;
    int m_servedCount = 0;
    int m_lastEarn = 0;
    int m_dayDrinkEarn = 0;
    int m_dayMistakes = 0;
    uint32_t m_storyFlags = 0;
    int m_drunkServed = 0;
    std::vector<int> m_epilogueQueue; // 条件触发的专属后日谈事件 ID 序列 (1..6)
    size_t m_epiloguePos = 0;
    bool m_waitingDrink = false;
    bool m_finished = false;
    bool m_blackout = false;
    std::string m_orderHint;

    float m_shakeTimer = 0.0f;
    float m_glitchTimer = 0.0f;
    std::string m_activeMiniCg;
    std::string m_activeEndingCg;

    ScriptLine m_customLine;
    bool m_useCustomLine = false;

    std::unordered_map<std::string, StageCharacter> m_chars;
    std::unordered_map<std::string, std::string> m_vars;
    std::deque<LogEntry> m_history;
};

} // namespace vh
