#pragma once

#include "types.hpp"
#include <vector>

namespace vh {

/**
 * VA-11 Hall-A 原版调酒配方库与判定引擎
 * 完整支持：
 * - 全部 25 种饮料（24 种标准配方 + 隐藏 Flaming Moai）+ 失败产物 Glitch
 * - 双倍原料大杯判定（原始固定原料总和 <= 10 时，全部翻倍得大杯；>10 本身即为大杯）
 * - Optional Karmotrine（可任选加 0 ~ 满格，不因酒精触发大杯）
 * - 加冰 (On the rocks) / 陈化 (Aged) / 5 秒以上调和 (Blended) 判定
 */
class RecipeEngine {
public:
    static const std::vector<DrinkRecipe>& allRecipes();
    static const DrinkRecipe& getRecipe(DrinkId id);

    // 根据当前摇酒器内的原料和工艺，判定调出的成品酒
    static MixedDrink evaluate(
        const int ingredients[ING_COUNT],
        bool aged,
        bool iced,
        bool blended
    );

    // 返回基酒中文/英文名与颜色
    static const char* ingredientNameEn(Ingredient ing);
    static const char* ingredientNameCn(Ingredient ing);
    static const char* ingredientSprite(Ingredient ing);
    static uint32_t ingredientColor(Ingredient ing);
};

} // namespace vh
