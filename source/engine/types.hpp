#pragma once

#include <cstdint>
#include <string>

namespace vh {

constexpr int TOP_W = 400;
constexpr int TOP_H = 240;
constexpr int BOT_W = 320;
constexpr int BOT_H = 240;

constexpr int MAX_MIXER_SLOTS = 20;

// 完整剧本与模式编号
constexpr int DAY_TUTORIAL   = 0;
constexpr int DAY_MIN_MAIN   = 1;
constexpr int DAY_MAX_MAIN   = 19;
constexpr int DAY_FREE_MIX   = 20;
constexpr int DAY_PRO1       = 21; // DLC 1.2 序章 1 (柯基包场)
constexpr int DAY_PRO2       = 22; // DLC 1.2 序章 2
constexpr int DAY_PRO3       = 23; // DLC 1.2 序章 3
constexpr int DAY_ANNA_SIDE  = 24; // Anna 番外线
constexpr int DAY_EPILOGUES  = 25; // 6 大结局后日谈
constexpr int DAY_GAMEOVER   = 26; // 摸鱼停工彩蛋
constexpr int DAY_ANNA_INTRO = 27; // 原版新游戏开局 Anna 梦境序幕 (ROOM[13] anna_scene)

enum class AppState : int {
    TITLE    = 0,
    ROOM     = 1,
    BAR      = 2,
    MINIGAME = 3
};

// 跨天隐藏好感 / 灌酒 / 真结局解锁位图
enum StoryFlag : uint32_t {
    FLAG_CURRY_END    = (1u << 0), // Virgilio 咖喱店后日谈
    FLAG_CONCERT_END  = (1u << 1), // Kira Miki 演唱会后日谈
    FLAG_DORO_END     = (1u << 2), // Dorothy & Anna 后日谈
    FLAG_ALMA_END     = (1u << 3), // Alma & Gaby 扎头发后日谈
    FLAG_VACATION_END = (1u << 4), // Dana 巴拿马度假好结局
    FLAG_RENT_FAILED  = (1u << 5), // 欠房租驱逐 Bad Ending
};

// 5 种核心基酒枚举
enum Ingredient : int {
    ING_ADELHYDE   = 0,
    ING_BRONSON    = 1,
    ING_DELTA      = 2,
    ING_FLANERGIDE = 3,
    ING_KARMOTRINE = 4,
    ING_COUNT      = 5
};

// 原版饮料 ID
enum DrinkId : int {
    DRINK_GLITCH = 0,
    DRINK_BAD_TOUCH,
    DRINK_BEER,
    DRINK_BLEEDING_JANE,
    DRINK_BLOOM_LIGHT,
    DRINK_BLUE_FAIRY,
    DRINK_BRANDTINI,
    DRINK_COBALT_VELVET,
    DRINK_CREVICE_SPIKE,
    DRINK_FLAMING_MOAI,
    DRINK_FLUFFY_DREAM,
    DRINK_FRINGE_WEAVER,
    DRINK_FROTHY_WATER,
    DRINK_GRIZZLY_TEMPLE,
    DRINK_GUT_PUNCH,
    DRINK_MARSBLAST,
    DRINK_MERCURYBLAST,
    DRINK_MOONBLAST,
    DRINK_PIANO_MAN,
    DRINK_PIANO_WOMAN,
    DRINK_PILE_DRIVER,
    DRINK_SPARKLE_STAR,
    DRINK_SUGAR_RUSH,
    DRINK_SUNSHINE_CLOUD,
    DRINK_SUPLEX,
    DRINK_ZEN_STAR,
    DRINK_COUNT
};

struct DrinkRecipe {
    DrinkId id;
    const char* name_en;
    const char* name_cn;
    const char* sprite_name;
    const char* flavor_cn;
    const char* type_cn;
    int ing[ING_COUNT];
    bool optional_karmotrine;
    bool aged;
    bool iced;
    bool blended;
    int price;
};

struct MixedDrink {
    DrinkId id = DRINK_GLITCH;
    bool is_big = false;
    bool aged = false;
    bool iced = false;
    bool blended = false;
    int karmotrine = 0;
    int total_units = 0;
};

struct StageCharacter {
    std::string key;
    std::string face;
    float x = 200.0f;
    bool visible = false;
    bool talking = false;
    float blink_timer = 0.0f;
    int blink_frame = 0;
    float lip_timer = 0.0f;
    int lip_frame = 0;
};

struct BgmTrackInfo {
    std::string file;
    std::string title;
};

struct ShopItem {
    int id = 0;
    std::string sprite_name;
    int price = 0;
    std::string name_cn;
    std::string desc_cn;
};

} // namespace vh
