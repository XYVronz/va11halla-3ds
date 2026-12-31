#include "script_vm.hpp"
#include "recipes.hpp"

#include <algorithm>
#include <cctype>
#include <citro2d.h>
#include <cstdio>
#include <cstdlib>
#include <fstream>

namespace vh {

namespace {
std::string toLowerStr(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::vector<std::string> splitStr(const std::string& s, char delim) {
    std::vector<std::string> out;
    size_t start = 0;
    while (true) {
        size_t pos = s.find(delim, start);
        if (pos == std::string::npos) {
            out.push_back(s.substr(start));
            break;
        }
        out.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return out;
}
} // namespace

std::string ScriptVM::calendarDate(int dayIndex) {
    if (dayIndex == DAY_TUTORIAL || dayIndex == 1) return "12月13日";
    if (dayIndex >= 2 && dayIndex <= 19) return "12月" + std::to_string(12 + dayIndex) + "日";
    if (dayIndex == DAY_PRO1) return "12月9日";
    if (dayIndex == DAY_PRO2) return "12月10日";
    if (dayIndex == DAY_PRO3) return "12月11日";
    if (dayIndex == DAY_ANNA_SIDE || dayIndex == DAY_ANNA_INTRO) return "12月13日";
    if (dayIndex == DAY_EPILOGUES) return "后日谈";
    if (dayIndex == DAY_FREE_MIX) return "自由营业";
    return "VA-11 HALL-A";
}

std::string ScriptVM::calendarWeekday(int dayIndex) {
    static const char* kWk[7] = { "星期二", "星期三", "星期四", "星期五", "星期六", "星期日", "星期一" };
    if (dayIndex == DAY_TUTORIAL) return kWk[0];
    if (dayIndex >= 1 && dayIndex <= 19) return kWk[(dayIndex - 1) % 7];
    if (dayIndex == DAY_PRO1) return "星期五";
    if (dayIndex == DAY_PRO2) return "星期六";
    if (dayIndex == DAY_PRO3) return "星期日";
    if (dayIndex == DAY_ANNA_SIDE) return "星期一";
    return "";
}

int ScriptVM::chapterNumberForDay(int dayIndex) {
    if (dayIndex == DAY_TUTORIAL || (dayIndex >= 1 && dayIndex <= 7)) return 1;
    if (dayIndex >= 8 && dayIndex <= 14) return 2;
    if (dayIndex >= 15 && dayIndex <= 19) return 3;
    return 0;
}

std::string ScriptVM::scenarioTitle(int dayIndex) {
    if (dayIndex == DAY_TUTORIAL || (dayIndex >= DAY_MIN_MAIN && dayIndex <= DAY_MAX_MAIN)) {
        return calendarDate(dayIndex) + " " + calendarWeekday(dayIndex);
    }
    if (dayIndex == DAY_FREE_MIX) return "自由营业练习";
    if (dayIndex == DAY_PRO1) return "12月9日 · 序章1";
    if (dayIndex == DAY_PRO2) return "12月10日 · 序章2";
    if (dayIndex == DAY_PRO3) return "12月11日 · 序章3";
    if (dayIndex == DAY_ANNA_SIDE) return "12月12日 · Anna";
    if (dayIndex == DAY_EPILOGUES) return "尾声 · 后日谈";
    if (dayIndex == DAY_GAMEOVER) return "休息日";
    return "VA-11 HALL-A";
}

bool ScriptVM::loadDay(int dayIndex, const std::string& baseDir, size_t startPc) {
    if (dayIndex == DAY_FREE_MIX) {
        enterFreeMix();
        return true;
    }

    m_dayIndex = dayIndex;
    m_lines.clear();
    m_eventLineIdx.clear();
    m_flowsByMixLine.clear();
    m_chars.clear();
    m_vars.clear();
    m_history.clear();
    m_pc = 0;
    m_inBranch = false;
    m_phase = 1;
    m_lastEarn = 0;
    m_dayDrinkEarn = 0;
    m_dayMistakes = 0;
    m_waitingDrink = false;
    m_finished = false;
    m_blackout = false;
    m_useCustomLine = false;
    m_orderHint.clear();
    m_shakeTimer = 0.0f;
    m_glitchTimer = 0.0f;
    m_activeMiniCg.clear();
    m_activeEndingCg.clear();
    m_epilogueQueue.clear();
    m_epiloguePos = 0;

    std::string stem;
    if (dayIndex == DAY_TUTORIAL) stem = "tutorial";
    else if (dayIndex >= DAY_MIN_MAIN && dayIndex <= DAY_MAX_MAIN) stem = "script" + std::to_string(dayIndex);
    else if (dayIndex == DAY_PRO1) stem = "pro1";
    else if (dayIndex == DAY_PRO2) stem = "pro2";
    else if (dayIndex == DAY_PRO3) stem = "pro3";
    else if (dayIndex == DAY_ANNA_SIDE || dayIndex == DAY_ANNA_INTRO) stem = "anna_script";
    else if (dayIndex == DAY_EPILOGUES) stem = "epilogues";
    else if (dayIndex == DAY_GAMEOVER) stem = "gameover";
    else stem = "tutorial";

    std::string scriptPath = baseDir + "/scripts/" + stem + ".txt";
    std::string flowPath   = baseDir + "/scripts/" + stem + ".flow";

    std::ifstream ifs(scriptPath);
    if (!ifs.is_open()) return false;

    std::string raw;
    while (std::getline(ifs, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        if (raw.empty()) continue;

        ScriptLine line = parseLine(raw);
        if (line.event_end >= 0) {
            m_eventLineIdx[line.event_end] = m_lines.size();
        }
        m_lines.push_back(std::move(line));
    }

    if (m_lines.empty()) return false;

    loadFlowFile(flowPath);

    // 原版新游戏 Anna 梦境序幕：直接从 [E:49] 之后一行 ("Anna：嘘。") 干净空场开演！
    if (dayIndex == DAY_ANNA_INTRO) {
        auto it49 = m_eventLineIdx.find(49);
        if (it49 != m_eventLineIdx.end() && it49->second + 1 < m_lines.size()) {
            m_pc = it49->second + 1;
            m_waitingDrink = false;
            executeCurrentLine(nullptr, true);
            return true;
        }
    }

    size_t targetPc = startPc;
    if (targetPc == 0 && m_lines[0].total_codepoints == 0 && m_lines.size() > 1) {
        targetPc = 1;
    }
    if (targetPc >= m_lines.size()) targetPc = m_lines.size() - 1;

    // 读档或从中间行启动时，快速重放前面的舞台变化
    for (size_t i = 0; i < targetPc; ++i) {
        m_pc = i;
        for (const auto& cmd : m_lines[i].commands) {
            if (cmd.tag == "SHOW" || cmd.tag == "SHOWF") applyShow(cmd.arg1, cmd.arg2);
            else if (cmd.tag == "XS") applyXS(cmd.arg1, cmd.arg2);
            else if (cmd.tag == "HIDEALL") {
                for (auto& kv : m_chars) kv.second.visible = false;
                m_activeMiniCg.clear();
            }
        }
    }
    m_waitingDrink = false;
    m_pc = targetPc;
    executeCurrentLine(nullptr, true);
    return true;
}

bool ScriptVM::jumpToEventId(int eventId, AudioPlayer* audio) {
    auto it = m_eventLineIdx.find(eventId);
    if (it != m_eventLineIdx.end() && it->second + 1 < m_lines.size()) {
        m_pc = it->second + 1;
        executeCurrentLine(audio, true);
        return true;
    }
    return false;
}

void ScriptVM::setEpilogueQueue(const std::vector<int>& startEventIds, AudioPlayer* audio) {
    m_epilogueQueue = startEventIds;
    m_epiloguePos = 0;
    if (!m_epilogueQueue.empty()) {
        jumpToEventId(m_epilogueQueue[0], audio);
    }
}

void ScriptVM::loadFlowFile(const std::string& flowPath) {
    std::ifstream ifs(flowPath);
    if (!ifs.is_open()) return;
    std::string line;
    while (std::getline(ifs, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;

        auto cols = splitStr(line, '|');
        if (cols.size() < 11) continue;

        OrderFlow fl{};
        fl.mix_line        = static_cast<size_t>(std::strtoul(cols[0].c_str(), nullptr, 10));
        fl.converge_line   = static_cast<size_t>(std::strtoul(cols[1].c_str(), nullptr, 10));
        fl.target_drink_id = std::atoi(cols[2].c_str());
        fl.req_big         = std::atoi(cols[3].c_str());
        fl.req_iced        = std::atoi(cols[4].c_str());
        fl.req_aged        = std::atoi(cols[5].c_str());
        fl.req_alc         = std::atoi(cols[6].c_str());
        fl.flavor          = cols[7];
        fl.dtype           = cols[8];
        fl.hint            = cols[10];

        for (const auto& pairStr : splitStr(cols[9], ',')) {
            size_t c = pairStr.find(':');
            if (c != std::string::npos) {
                OrderBranch br{};
                br.start_line = static_cast<size_t>(std::strtoul(pairStr.substr(0, c).c_str(), nullptr, 10));
                br.end_line   = static_cast<size_t>(std::strtoul(pairStr.substr(c + 1).c_str(), nullptr, 10));
                fl.branches.push_back(br);
            }
        }
        m_flowsByMixLine[fl.mix_line] = std::move(fl);
    }
}

void ScriptVM::enterFreeMix() {
    m_dayIndex = DAY_FREE_MIX;
    m_lines.clear();
    m_chars.clear();
    m_history.clear();
    m_waitingDrink = true;
    m_finished = false;
    m_inBranch = false;
    m_useCustomLine = true;
    m_activeMiniCg.clear();
    m_activeEndingCg.clear();
    m_epilogueQueue.clear();
    m_epiloguePos = 0;
    m_orderHint = "自由调酒：可调制全 25 种饮料并测试反应";

    applyShow("185", "sprite_gil");
    m_customLine = parseLine("[C:19]Gillian：[C:C]自由练习模式！随时在下方触屏点选基酒、加冰或陈化，超过5秒即变为调和（Blended），按X查酒谱、按R切歌、按L看对话记录。");
    pushHistory(m_customLine);
}

ScriptLine ScriptVM::parseLine(const std::string& raw) {
    ScriptLine out{};
    uint32_t curColor = BitmapFont::resolveColorCode("C");
    std::string buf;

    auto flushBuf = [&]() {
        if (!buf.empty()) {
            out.spans.push_back({buf, curColor});
            out.total_codepoints += BitmapFont::countCodepoints(buf);
            buf.clear();
        }
    };

    size_t i = 0;
    while (i < raw.size()) {
        if (raw[i] == '[') {
            size_t close = raw.find(']', i + 1);
            if (close != std::string::npos) {
                std::string inside = raw.substr(i + 1, close - i - 1);
                size_t colon = inside.find(':');
                if (colon != std::string::npos) {
                    std::string tag = inside.substr(0, colon);
                    std::string args = inside.substr(colon + 1);
                    if (tag == "C") {
                        flushBuf();
                        curColor = BitmapFont::resolveColorCode(args);
                    } else {
                        ScriptCommand cmd{};
                        cmd.tag = tag;
                        size_t comma = args.find(',');
                        if (comma != std::string::npos) {
                            cmd.arg1 = args.substr(0, comma);
                            cmd.arg2 = args.substr(comma + 1);
                        } else {
                            cmd.arg1 = args;
                        }
                        if (tag == "E" && !cmd.arg1.empty()) {
                            out.event_end = std::atoi(cmd.arg1.c_str());
                        } else if (tag == "XS" && cmd.arg1 == "mix" && cmd.arg2 == "1") {
                            out.starts_mix = true;
                        } else if (tag == "RES") {
                            out.has_res = true;
                        }
                        out.commands.push_back(std::move(cmd));
                    }
                }
                i = close + 1;
                continue;
            }
        }
        if (raw[i] == '#') {
            ++i;
            continue;
        }
        buf.push_back(raw[i]);
        ++i;
    }
    flushBuf();
    return out;
}

const ScriptLine* ScriptVM::currentLine() const {
    if (m_useCustomLine) return &m_customLine;
    if (m_pc < m_lines.size()) return &m_lines[m_pc];
    return nullptr;
}

void ScriptVM::pushHistory(const ScriptLine& line) {
    if (line.total_codepoints <= 0) return;
    m_history.push_back({line.spans});
    if (m_history.size() > 40) m_history.pop_front();
}

void ScriptVM::applyShow(const std::string& xStr, const std::string& sprName) {
    std::string raw = toLowerStr(sprName);

    // 1. 特写 Mini-CG
    if (raw == "minicg_alma") { m_activeMiniCg = "almashout_minicg_spr"; return; }
    if (raw == "minicg_doro") { m_activeMiniCg = "dorojust_minicg_spr"; return; }
    if (raw == "minicg_anna") { m_activeMiniCg = "annapants_minicg_spr"; return; }

    // 2. 全屏 400x240 结局 CG 切换
    if (raw == "curry_end_obj")    { m_activeEndingCg = "curry_spr"; return; }
    if (raw == "concert_end_obj")  { m_activeEndingCg = "concert_spr"; return; }
    if (raw == "hair_end_obj")     { m_activeEndingCg = "hair_spr"; return; }
    if (raw == "vacation_end_obj") { m_activeEndingCg = "vacation_spr"; return; }
    if (raw == "doro_end_obj")     { m_activeEndingCg = "anna_cg"; return; }
    if (raw == "bad_end_obj")      { m_activeEndingCg = "gamover"; return; }
    if (raw == "dana_shake" || raw == "doro_shake") { m_shakeTimer = 0.45f; return; }
    if (raw == "glitch_control")   { m_glitchTimer = 0.65f; return; }

    // 3. 角色立绘
    if (raw.rfind("sprite_", 0) != 0) return;
    std::string key = raw.substr(7);

    // 序章柯基犬与原版剧本拼写别名归一化
    if (key == "doge_a" || key == "doge_b") key = "doge";
    if (key == "brien") key = "brian";

    float rawX = static_cast<float>(std::atoi(xStr.c_str()));
    float screenX = rawX * (400.0f / 424.0f) + 8.0f;

    StageCharacter& ch = m_chars[key];
    ch.key = key;
    ch.x = screenX;
    ch.visible = true;
}

void ScriptVM::applyXS(const std::string& key, const std::string& val) {
    m_vars[key] = val;

    if (key == "ph") {
        m_phase = std::atoi(val.c_str());
        return;
    }
    if (key == "mix") {
        m_waitingDrink = (val == "1");
        return;
    }
    if (key == "minicg" && val == "0") {
        m_activeMiniCg.clear();
        return;
    }

    auto resolveCharKey = [](const std::string& p) -> std::string {
        std::string lp = toLowerStr(p);
        if (lp == "dan" || lp == "dana") return "dana";
        if (lp == "d" || lp == "don" || lp == "donovan") return "donovan";
        if (lp == "an" || lp == "anna") return "anna";
        if (lp == "in" || lp == "ing" || lp == "ingram") return "ingram";
        if (lp == "tom" || lp == "tomcat") return "tomcat";
        if (lp == "brien") return "brian";
        if (lp == "stel" || lp == "stella") return "stella";
        if (lp == "strea" || lp == "stream") return "stream";
        if (lp == "doro" || lp == "dorothy") return "doro";
        if (lp == "virg" || lp == "virgilio") return "virgilio";
        if (lp == "na") return "nacho";
        return lp;
    };

    if (key.size() > 4 && key.substr(key.size() - 4) == "face") {
        std::string ck = resolveCharKey(key.substr(0, key.size() - 4));
        if (m_chars.count(ck)) m_chars[ck].face = toLowerStr(val);
    } else if (key.size() > 4 && key.substr(key.size() - 4) == "talk") {
        std::string ck = resolveCharKey(key.substr(0, key.size() - 4));
        if (m_chars.count(ck)) m_chars[ck].talking = (val == "1");
        if (ck == "rad" && m_chars.count("doge")) m_chars["doge"].talking = (val == "1");
    } else if (key.size() > 4 && key.substr(key.size() - 4) == "hide") {
        std::string ck = resolveCharKey(key.substr(0, key.size() - 4));
        if (m_chars.count(ck) && val == "1") m_chars[ck].visible = false;
        if ((ck == "rad" || ck == "nacho") && m_chars.count("doge") && val == "1") m_chars["doge"].visible = false;
    }
}

void ScriptVM::executeCurrentLine(AudioPlayer* audio, bool recordLog) {
    const ScriptLine* line = currentLine();
    if (!line) return;

    for (auto& kv : m_chars) kv.second.talking = false;

    for (const auto& cmd : line->commands) {
        if (cmd.tag == "SHOW" || cmd.tag == "SHOWF") {
            applyShow(cmd.arg1, cmd.arg2);
        } else if (cmd.tag == "XS") {
            applyXS(cmd.arg1, cmd.arg2);
        } else if (cmd.tag == "HIDEALL") {
            for (auto& kv : m_chars) kv.second.visible = false;
            m_activeMiniCg.clear();
        } else if (cmd.tag == "SHAKE") {
            m_shakeTimer = 0.45f;
        } else if (cmd.tag == "ANNA") {
            m_glitchTimer = 0.65f;
            if (audio) audio->playSfx("bleep_low");
        } else if (audio) {
            if (cmd.tag == "DOOR") audio->playSfx("door");
            else if (cmd.tag == "BANG") { m_shakeTimer = 0.35f; audio->playSfx("hurt"); }
            else if (cmd.tag == "BOOM") { m_shakeTimer = 0.55f; audio->playSfx("explosion"); }
            else if (cmd.tag == "CRASH") { m_shakeTimer = 0.60f; audio->playSfx("carcrash"); }
            else if (cmd.tag == "STOPMUSIC" || cmd.tag == "SILENCE") audio->stopBgm();
            else if (cmd.tag == "SOUND" && !cmd.arg1.empty()) audio->playSfx(toLowerStr(cmd.arg1));
        }
    }

    if (recordLog) {
        pushHistory(*line);
    }

    if (m_waitingDrink) {
        auto it = m_flowsByMixLine.find(m_pc);
        if (m_dayIndex == DAY_TUTORIAL) {
            if (m_phase == 2) m_orderHint = "需求: Sugar Rush 或 Piano Man";
            else m_orderHint = "需求: Moonblast";
        } else if (m_dayIndex == 1 && (m_phase == 4 || m_phase == 5 || m_phase == 6)) {
            m_orderHint = (m_phase == 4) ? "需求: Beer" : "需求: Big Beer";
        } else if (it != m_flowsByMixLine.end() && !it->second.hint.empty()) {
            m_orderHint = it->second.hint;
        } else {
            m_orderHint = "请按 X 查酒谱并为顾客调酒";
        }
    } else {
        m_orderHint.clear();
    }
}

DrinkId ScriptVM::currentTargetDrink() const {
    if (!m_waitingDrink) return DRINK_GLITCH;
    if (m_dayIndex == DAY_TUTORIAL) {
        return (m_phase == 2) ? DRINK_SUGAR_RUSH : DRINK_MOONBLAST;
    }
    if (m_dayIndex == 1 && (m_phase == 4 || m_phase == 5 || m_phase == 6)) {
        return DRINK_BEER;
    }
    auto it = m_flowsByMixLine.find(m_pc);
    if (it != m_flowsByMixLine.end() &&
        it->second.target_drink_id > 0 &&
        it->second.target_drink_id < DRINK_COUNT) {
        return static_cast<DrinkId>(it->second.target_drink_id);
    }
    return DRINK_GLITCH;
}

void ScriptVM::jumpToEventAfter(int eventId, AudioPlayer* audio) {
    auto it = m_eventLineIdx.find(eventId);
    if (it != m_eventLineIdx.end() && it->second + 1 < m_lines.size()) {
        m_pc = it->second + 1;
        executeCurrentLine(audio, true);
    }
}

void ScriptVM::advance(float& typewriterChars, AudioPlayer& audio) {
    const ScriptLine* line = currentLine();
    if (!line) return;

    if (typewriterChars < static_cast<float>(line->total_codepoints)) {
        typewriterChars = static_cast<float>(line->total_codepoints);
        return;
    }

    if (m_dayIndex == DAY_FREE_MIX || m_waitingDrink || m_finished) {
        return;
    }

    // 0. 原版新游戏开局 Anna 梦境序幕 (ROOM[13] anna_scene: Event 50 -> 黑屏醒来 Event 51)
    if (m_dayIndex == DAY_ANNA_INTRO && line->event_end >= 0) {
        if (line->event_end == 50) {
            m_blackout = true;
            m_chars.clear();
            if (m_pc + 1 < m_lines.size()) {
                ++m_pc;
                executeCurrentLine(&audio, true);
                typewriterChars = 0.0f;
            } else {
                m_finished = true;
            }
            return;
        }
        if (line->event_end == 51) {
            m_finished = true;
            return;
        }
    }

    // 1. 教程关特化汇聚
    if (m_dayIndex == DAY_TUTORIAL && line->event_end >= 0) {
        int ev = line->event_end;
        if (ev == 3 || ev == 4 || ev == 6) { jumpToEventAfter(6, &audio); typewriterChars = 0.0f; return; }
        if (ev == 5 || ev == 8 || ev == 9 || ev == 10) { jumpToEventAfter(10, &audio); typewriterChars = 0.0f; return; }
        if (ev == 11) { m_finished = true; return; }
    }

    // 2. Day 1 Donovan 开场特殊嵌套点单汇聚
    if (m_dayIndex == 1 && line->event_end >= 0) {
        int ev = line->event_end;
        if ((ev >= 6 && ev <= 11) || (ev >= 13 && ev <= 16)) {
            m_inBranch = false;
            jumpToEventAfter(16, &audio);
            typewriterChars = 0.0f;
            return;
        }
        if (ev == 18 || ev == 19) {
            m_inBranch = false;
            jumpToEventAfter(19, &audio);
            typewriterChars = 0.0f;
            return;
        }
    }

    // 2.5 真·条件多结局队列控制：每段后日谈以 [E:2..7] 结束，自动跳到玩家解锁的下一个后日谈
    if (m_dayIndex == DAY_EPILOGUES && !m_epilogueQueue.empty() && line->event_end >= 2) {
        m_epiloguePos++;
        if (m_epiloguePos < m_epilogueQueue.size()) {
            m_activeEndingCg.clear();
            jumpToEventId(m_epilogueQueue[m_epiloguePos], &audio);
            typewriterChars = 0.0f;
            return;
        } else {
            m_finished = true;
            return;
        }
    }

    // 3. 通用点单反应分支结束汇聚回主线
    if (m_inBranch && m_pc >= m_activeBranchEnd) {
        m_inBranch = false;
        if (m_activeConvergeLine < m_lines.size()) {
            m_pc = m_activeConvergeLine;
            executeCurrentLine(&audio, true);
            typewriterChars = 0.0f;
            return;
        } else {
            m_finished = true;
            return;
        }
    }

    // 4. 顺序下一行
    if (m_pc + 1 < m_lines.size()) {
        ++m_pc;
        executeCurrentLine(&audio, true);
        typewriterChars = 0.0f;
    } else {
        m_finished = true;
    }
}

void ScriptVM::onDrinkServed(const MixedDrink& drink, float& typewriterChars, AudioPlayer& audio) {
    const DrinkRecipe& rec = RecipeEngine::getRecipe(drink.id);
    m_servedCount++;
    m_lastEarn = 0;
    if (drink.karmotrine >= 6) {
        m_drunkServed++;
    }

    // 跨天角色好感 / 灌酒 Flag 实时记录（用于 Day 19 真·多结局解锁判定）
    if (drink.id != DRINK_GLITCH) {
        auto isPresent = [&](const char* k) {
            auto it = m_chars.find(k);
            return it != m_chars.end() && it->second.visible;
        };
        if (isPresent("virgilio") || isPresent("sei") || isPresent("stella")) {
            m_storyFlags |= FLAG_CURRY_END;
        }
        if (isPresent("miki") || (isPresent("stella") && drink.karmotrine >= 4)) {
            m_storyFlags |= FLAG_CONCERT_END;
        }
        if (isPresent("doro") || isPresent("anna")) {
            m_storyFlags |= FLAG_DORO_END;
        }
        if (isPresent("alma") || isPresent("gaby")) {
            m_storyFlags |= FLAG_ALMA_END;
        }
    }

    if (m_dayIndex == DAY_FREE_MIX) {
        std::string desc = "[C:19]Gillian：[C:C]成品：";
        if (drink.is_big) desc += "Big ";
        desc += rec.name_en;
        if (drink.iced) desc += " +加冰";
        if (drink.aged) desc += " +陈化";
        if (drink.blended) desc += " +调和";
        desc += " | Kar=" + std::to_string(drink.karmotrine) + " | $" + std::to_string(rec.price);

        if (m_chars.count("gil")) {
            m_chars["gil"].face = (drink.id == DRINK_GLITCH) ? "fucked" : "surprise";
            m_chars["gil"].talking = true;
        }
        m_customLine = parseLine(desc);
        pushHistory(m_customLine);
        typewriterChars = 0.0f;
        return;
    }

    if (!m_waitingDrink) return;
    m_waitingDrink = false;

    if (m_dayIndex == DAY_TUTORIAL) {
        if (m_phase == 2) {
            if (drink.id == DRINK_SUGAR_RUSH) { m_lastEarn = rec.price; jumpToEventAfter(2, &audio); }
            else if (drink.id == DRINK_SPARKLE_STAR) { m_dayMistakes++; jumpToEventAfter(3, &audio); }
            else if (drink.id == DRINK_PIANO_MAN) { m_lastEarn = rec.price; jumpToEventAfter(4, &audio); }
            else { m_dayMistakes++; jumpToEventAfter(5, &audio); }
        } else if (m_phase == 4) {
            if (drink.id == DRINK_MOONBLAST) { m_lastEarn = rec.price; jumpToEventAfter(7, &audio); }
            else if (drink.id == DRINK_PIANO_MAN) { m_lastEarn = rec.price; jumpToEventAfter(8, &audio); }
            else { m_dayMistakes++; jumpToEventAfter(9, &audio); }
        } else if (m_pc + 1 < m_lines.size()) {
            ++m_pc;
            executeCurrentLine(&audio, true);
        }
        m_dayDrinkEarn += m_lastEarn;
        m_money += m_lastEarn;
        typewriterChars = 0.0f;
        return;
    }

    if (m_dayIndex == 1 && (m_phase == 4 || m_phase == 5 || m_phase == 6)) {
        if (m_phase == 4) {
            if (drink.id == DRINK_BEER && !drink.is_big) { m_lastEarn = rec.price; jumpToEventAfter(4, &audio); }
            else if (drink.id == DRINK_BEER && drink.is_big) { m_lastEarn = rec.price * 2; jumpToEventAfter(9, &audio); }
            else if (drink.karmotrine > 0) { m_dayMistakes++; jumpToEventAfter(10, &audio); }
            else { m_dayMistakes++; jumpToEventAfter(11, &audio); }
        } else if (m_phase == 5) {
            if (drink.id == DRINK_BEER && drink.is_big) { m_lastEarn = rec.price * 2; jumpToEventAfter(6, &audio); }
            else if (drink.id == DRINK_BEER) { m_lastEarn = rec.price; jumpToEventAfter(5, &audio); }
            else if (drink.karmotrine == 0) { m_dayMistakes++; jumpToEventAfter(7, &audio); }
            else { m_dayMistakes++; jumpToEventAfter(8, &audio); }
        } else {
            if (drink.id == DRINK_BEER && drink.is_big) { m_lastEarn = rec.price * 2; jumpToEventAfter(14, &audio); }
            else if (drink.id == DRINK_BEER) { m_lastEarn = rec.price; jumpToEventAfter(13, &audio); }
            else if (drink.karmotrine > 0) { m_lastEarn = rec.price / 2; jumpToEventAfter(12, &audio); }
            else { m_dayMistakes++; jumpToEventAfter(15, &audio); }
        }
        m_dayDrinkEarn += m_lastEarn;
        m_money += m_lastEarn;
        typewriterChars = 0.0f;
        return;
    }

    auto it = m_flowsByMixLine.find(m_pc);
    if (it != m_flowsByMixLine.end() && !it->second.branches.empty()) {
        const OrderFlow& fl = it->second;
        int matchLevel = 0;

        if (drink.id == DRINK_GLITCH) {
            matchLevel = 0;
        } else if (fl.target_drink_id > 0) {
            if (static_cast<int>(drink.id) == fl.target_drink_id) {
                matchLevel = (!fl.req_big || drink.is_big) ? 2 : 1;
            } else {
                matchLevel = (fl.req_alc == 1 && drink.karmotrine > 0) ? 1 : 0;
            }
        } else {
            bool ok = true;
            if (!fl.flavor.empty() && fl.flavor != rec.flavor_cn) ok = false;
            if (!fl.dtype.empty() && fl.dtype != rec.type_cn) ok = false;
            if (fl.req_iced && !drink.iced) ok = false;
            if (fl.req_aged && !drink.aged) ok = false;
            if (fl.req_alc == 1 && drink.karmotrine <= 0) ok = false;
            if (fl.req_alc == -1 && drink.karmotrine > 0) ok = false;
            matchLevel = ok ? 2 : ((drink.karmotrine > 0 && fl.req_alc >= 0) ? 1 : 0);
        }

        size_t brCount = fl.branches.size();
        size_t pick = 0;
        if (brCount == 1) {
            pick = 0;
            m_lastEarn = (drink.id == DRINK_GLITCH) ? 0 : rec.price;
        } else if (matchLevel == 2) {
            pick = 0;
            m_lastEarn = rec.price + (drink.is_big ? rec.price / 2 : 0);
        } else if (matchLevel == 1 && brCount >= 3) {
            pick = 1;
            m_lastEarn = rec.price / 2;
        } else {
            pick = brCount - 1;
            m_lastEarn = 0;
            m_dayMistakes++;
        }

        m_dayDrinkEarn += m_lastEarn;
        m_money += m_lastEarn;
        m_inBranch = true;
        m_activeBranchEnd = fl.branches[pick].end_line;
        m_activeConvergeLine = fl.converge_line;
        m_pc = fl.branches[pick].start_line;
        executeCurrentLine(&audio, true);
        typewriterChars = 0.0f;
        return;
    }

    if (m_pc + 1 < m_lines.size()) {
        ++m_pc;
        executeCurrentLine(&audio, true);
    }
    typewriterChars = 0.0f;
}

void ScriptVM::update(float dt, bool isTyping) {
    if (m_shakeTimer > 0.0f) {
        m_shakeTimer -= dt;
        if (m_shakeTimer < 0.0f) m_shakeTimer = 0.0f;
    }
    if (m_glitchTimer > 0.0f) {
        m_glitchTimer -= dt;
        if (m_glitchTimer < 0.0f) m_glitchTimer = 0.0f;
    }

    for (auto& kv : m_chars) {
        StageCharacter& ch = kv.second;
        if (!ch.visible) continue;

        ch.blink_timer += dt;
        if (ch.blink_timer > 3.6f) ch.blink_timer = 0.0f;
        if (ch.blink_timer > 3.45f) ch.blink_frame = 2;
        else if (ch.blink_timer > 3.35f) ch.blink_frame = 1;
        else ch.blink_frame = 0;

        if (ch.talking && isTyping) {
            ch.lip_timer += dt;
            if (ch.lip_timer >= 0.09f) {
                ch.lip_timer = 0.0f;
                ch.lip_frame = (ch.lip_frame + 1) % 4;
            }
        } else {
            ch.lip_frame = 0;
        }
    }
}

void ScriptVM::resolveCharacterSprites(
    const StageCharacter& ch,
    AssetLoader& assets,
    std::string& outBody,
    std::string& outEyes,
    std::string& outLips
) {
    outBody.clear();
    outEyes.clear();
    outLips.clear();

    std::string base = ch.key;
    if (base == "doro") base = "dorothy";
    else if (base == "seiwound") base = "painsei";
    else if (base == "seimask") { outBody = "sei_mask_spr"; return; }
    else if (base == "danamask") { outBody = "danamask_spr"; return; }

    int bf = ch.blink_frame % 3;
    int lf = ch.lip_frame % 4;
    const std::string& f = ch.face;

    if (base == "gil" && f == "fucked") {
        outBody = "gil_spr";
        outEyes = "gil_fucked_up_" + std::to_string(ch.talking ? lf : 0);
        return;
    }

    // 原版 Steam 1.2 深色水手服 Anna (annew_spr + 完整表情合成图)
    if (base == "anna") {
        if (f == "happy" && assets.getSprite("annew_happy", false)) outBody = "annew_happy";
        else if ((f == "smug" || f == "smugsmile") && assets.getSprite("annew_smug", false)) outBody = "annew_smug";
        else if ((f == "sad" || f == "sadhalf") && assets.getSprite("annew_sad", false)) outBody = "annew_sad";
        else if ((f == "awayhalf" || f == "away") && assets.getSprite("annew_awayhalf", false)) outBody = "annew_awayhalf";
        else if (assets.getSprite("annew_spr", false)) outBody = "annew_spr";
        else outBody = "anna_spr";
        return;
    }

    auto trySprite = [&](const std::string& name) -> bool {
        return assets.getSprite(name, false) != nullptr;
    };

    if (!f.empty()) {
        std::string ef = f;
        if (base == "gil" && f == "surprise") ef = "surprised";
        if (base == "jamie" && f == "surprise") ef = "surprised";
        if (base == "dana" && (f == "eee" || f == "worry")) ef = "oops";
        if (base == "dana" && f == "intensify") ef = "serious";
        if (base == "alma" && f == "seiours") ef = "serious";
        if (base == "art" && f == "sight") ef = "sigh";
        if (base == "donovan" && (f == "smile" || f == "shitgrin")) ef = "smileopen";

        std::string cands[] = {
            base + "_spr_" + ef,
            base + "_" + ef + "_spr",
            base + "_" + ef,
            base + ef + "_spr"
        };
        for (const auto& c : cands) {
            if (trySprite(c)) { outBody = c; break; }
        }

        std::string eyeCands[] = {
            base + "_eyes_" + ef + "_" + std::to_string(bf),
            base + "_" + ef + "_eyes_" + std::to_string(bf),
            base + ef + "_eyes_" + std::to_string(bf)
        };
        for (const auto& ec : eyeCands) {
            if (trySprite(ec)) { outEyes = ec; break; }
        }

        std::string lipCands[] = {
            base + "_lips_" + ef + "_" + std::to_string(lf),
            base + "_" + ef + "_lips_" + std::to_string(lf),
            base + ef + "_lips_" + std::to_string(lf)
        };
        for (const auto& lc : lipCands) {
            if (trySprite(lc)) { outLips = lc; break; }
        }
    }

    if (outBody.empty()) {
        outBody = base + "_spr";
        std::string defEye = base + "_eyes_" + std::to_string(bf);
        if (trySprite(defEye)) outEyes = defEye;
        std::string defLip = base + "_lips_" + std::to_string(lf);
        if (trySprite(defLip)) outLips = defLip;
    }
}

} // namespace vh
