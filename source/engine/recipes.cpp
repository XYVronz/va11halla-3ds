#include "recipes.hpp"
#include <citro2d.h>

namespace vh {

const std::vector<DrinkRecipe>& RecipeEngine::allRecipes() {
    static const std::vector<DrinkRecipe> kRecipes = {
        // 0: 未知失败产物
        { DRINK_GLITCH, "Unknown", "失败产物", "glitchbottle", "未知", "未知",
          {0, 0, 0, 0, 0}, false, false, false, false, 0 },

        // 1~25: 原版全配方（严格按官方配方书与 data.win 核对）
        { DRINK_BAD_TOUCH, "Bad Touch", "坏接触", "badtouch_spr", "酸味", "优雅",
          {0, 2, 2, 2, 4}, false, false, true, false, 250 },

        { DRINK_BEER, "Beer", "啤酒", "beer_spr", "清爽", "经典",
          {1, 2, 1, 2, 4}, false, false, false, false, 200 },

        { DRINK_BLEEDING_JANE, "Bleeding Jane", "血腥简", "bleeding_jane_spr", "辣味", "经典",
          {0, 1, 3, 3, 0}, false, false, false, true, 200 },

        { DRINK_BLOOM_LIGHT, "Bloom Light", "盛放之光", "bloom_light_spr", "辣味", "炫酷",
          {4, 0, 1, 2, 3}, false, true, true, false, 230 },

        { DRINK_BLUE_FAIRY, "Blue Fairy", "蓝精灵", "blue_fairy_spr", "甜味", "女性化",
          {4, 0, 0, 1, 0}, true, true, false, false, 170 },

        { DRINK_BRANDTINI, "Brandtini", "白兰地尼", "brandtini_spr", "甜味", "优雅",
          {6, 0, 3, 0, 1}, false, true, false, false, 250 },

        { DRINK_COBALT_VELVET, "Cobalt Velvet", "钴蓝天鹅绒", "cobalt_velvet_spr", "清爽", "优雅",
          {2, 0, 0, 3, 5}, false, false, true, false, 280 },

        { DRINK_CREVICE_SPIKE, "Crevice Spike", "裂缝尖刺", "crevice_spike_spr", "酸味", "男性化",
          {0, 0, 2, 4, 0}, true, false, false, true, 140 },

        { DRINK_FLAMING_MOAI, "Flaming Moai", "火焰摩艾", "flaming_moai_spr", "酸味", "优雅",
          {1, 1, 2, 3, 5}, false, false, false, false, 150 },

        { DRINK_FLUFFY_DREAM, "Fluffy Dream", "蓬松之梦", "fluffy_dream_spr", "酸味", "女性化",
          {3, 0, 3, 0, 0}, true, true, false, false, 170 },

        { DRINK_FRINGE_WEAVER, "Fringe Weaver", "边缘编织者", "fringe_weaver_spr", "清爽", "优雅",
          {1, 0, 0, 0, 9}, false, true, false, false, 260 },

        { DRINK_FROTHY_WATER, "Frothy Water", "泡沫水", "tea_spr", "清爽", "经典",
          {1, 1, 1, 1, 0}, false, true, false, false, 150 },

        { DRINK_GRIZZLY_TEMPLE, "Grizzly Temple", "灰熊神殿", "grizzly_temple_spr", "苦味", "炫酷",
          {3, 3, 3, 0, 1}, false, false, false, true, 220 },

        { DRINK_GUT_PUNCH, "Gut Punch", "重拳出击", "gut_punch_spr", "苦味", "男性化",
          {0, 5, 0, 1, 0}, true, true, false, false, 80 },

        { DRINK_MARSBLAST, "Marsblast", "火星爆破", "marsblast_spr", "辣味", "男性化",
          {0, 6, 1, 4, 2}, false, false, false, true, 170 },

        { DRINK_MERCURYBLAST, "Mercuryblast", "水银爆破", "mercuryblast_spr", "酸味", "优雅",
          {1, 1, 3, 3, 2}, false, false, true, true, 250 },

        { DRINK_MOONBLAST, "Moonblast", "月光爆破", "moonblast_spr", "甜味", "女性化",
          {6, 0, 1, 1, 2}, false, false, true, true, 180 },

        { DRINK_PIANO_MAN, "Piano Man", "钢琴师", "piano_man_spr", "酸味", "炫酷",
          {2, 3, 5, 5, 3}, false, false, true, false, 320 },

        { DRINK_PIANO_WOMAN, "Piano Woman", "钢琴女郎", "piano_woman_spr", "甜味", "炫酷",
          {5, 5, 2, 3, 3}, false, true, false, false, 320 },

        { DRINK_PILE_DRIVER, "Pile Driver", "打桩机", "piledriver_spr", "苦味", "男性化",
          {0, 3, 0, 3, 4}, false, false, false, false, 160 },

        { DRINK_SPARKLE_STAR, "Sparkle Star", "星光闪烁", "sparkle_star_spr", "甜味", "女性化",
          {2, 0, 1, 0, 0}, true, false, false, true, 150 },

        { DRINK_SUGAR_RUSH, "Sugar Rush", "糖霜冲刺", "sugar_sush_spr", "甜味", "女性化",
          {2, 0, 1, 0, 0}, true, false, false, false, 150 },

        { DRINK_SUNSHINE_CLOUD, "Sunshine Cloud", "阳光云朵", "sunshine_cloud_spr", "苦味", "女性化",
          {2, 2, 0, 0, 0}, true, false, true, true, 150 },

        { DRINK_SUPLEX, "Suplex", "背摔", "suplex_spr", "苦味", "男性化",
          {0, 4, 0, 3, 3}, false, false, true, false, 160 },

        { DRINK_ZEN_STAR, "Zen Star", "禅星", "zen_star_spr", "酸味", "炫酷",
          {4, 4, 4, 4, 4}, false, false, true, false, 210 },
    };
    return kRecipes;
}

const DrinkRecipe& RecipeEngine::getRecipe(DrinkId id) {
    const auto& list = allRecipes();
    int idx = static_cast<int>(id);
    if (idx < 0 || idx >= static_cast<int>(list.size())) return list[0];
    return list[idx];
}

MixedDrink RecipeEngine::evaluate(
    const int ingredients[ING_COUNT],
    bool aged,
    bool iced,
    bool blended
) {
    MixedDrink result{};
    result.aged = aged;
    result.iced = iced;
    result.blended = blended;
    result.karmotrine = ingredients[ING_KARMOTRINE];
    result.total_units = 0;
    for (int i = 0; i < ING_COUNT; ++i) result.total_units += ingredients[i];

    const auto& list = allRecipes();
    for (size_t idx = 1; idx < list.size(); ++idx) {
        const DrinkRecipe& r = list[idx];
        if (r.aged != aged || r.iced != iced || r.blended != blended) continue;

        int baseSum = 0;
        for (int i = 0; i < ING_COUNT; ++i) baseSum += r.ing[i];

        // 分别测试 1x（常规）和 2x（大杯，仅当原配方总和 <= 10 时允许翻倍）
        for (int mult = 1; mult <= 2; ++mult) {
            if (mult == 2 && baseSum > 10) continue;

            bool match = true;
            for (int i = 0; i < ING_COUNT; ++i) {
                if (i == ING_KARMOTRINE && r.optional_karmotrine) {
                    // 可任选 Karmotrine：0 到任意剩余容量均合法
                    continue;
                }
                if (ingredients[i] != r.ing[i] * mult) {
                    match = false;
                    break;
                }
            }
            if (match) {
                result.id = r.id;
                result.is_big = (mult == 2) || (baseSum > 10);
                return result;
            }
        }
    }

    result.id = DRINK_GLITCH;
    result.is_big = (result.total_units > 10);
    return result;
}

const char* RecipeEngine::ingredientNameEn(Ingredient ing) {
    static const char* kNames[ING_COUNT] = {
        "Adelhyde", "Bronson Ext.", "Pwd. Delta", "Flanergide", "Karmotrine"
    };
    return kNames[ing];
}

const char* RecipeEngine::ingredientNameCn(Ingredient ing) {
    static const char* kNames[ING_COUNT] = {
        "甜酒", "布朗森", "德尔塔", "氟兰吉德", "卡莫特林"
    };
    return kNames[ing];
}

const char* RecipeEngine::ingredientSprite(Ingredient ing) {
    static const char* kSpr[ING_COUNT] = {
        "adelhyde", "bronson", "delta", "flanergide", "karmotrine"
    };
    return kSpr[ing];
}

uint32_t RecipeEngine::ingredientColor(Ingredient ing) {
    switch (ing) {
        case ING_ADELHYDE:   return C2D_Color32(0xFF, 0x3B, 0x5C, 0xFF); // 霓虹红
        case ING_BRONSON:    return C2D_Color32(0xFF, 0xC8, 0x3D, 0xFF); // 琥珀黄
        case ING_DELTA:      return C2D_Color32(0x42, 0x99, 0xFF, 0xFF); // 钴蓝
        case ING_FLANERGIDE: return C2D_Color32(0x52, 0xE6, 0x6B, 0xFF); // 霓虹绿
        case ING_KARMOTRINE: return C2D_Color32(0x56, 0xF0, 0xFF, 0xFF); // 冰青
        default:             return C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF);
    }
}

} // namespace vh
