// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcCombatEnchanting.h"

#include "common/content/mobs/QcMobDefinition.h"
#include "common/enchanting/QcEnchanting.h"

#include <algorithm>

namespace QcCombatEnchanting {

double damageBonus(const QcContentRegistry &content, const QcItemStack &weapon, const QcMobDefinition &target)
{
    double bonus = QcEnchanting::damageBonus(QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::Sharpness));
    if (target.undead) {
        bonus += damagePerLevel * QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::Smite);
    }
    if (target.arthropod) {
        bonus += damagePerLevel * QcEnchanting::levelOf(content, weapon, QcEnchantmentEffect::BaneOfArthropods);
    }
    return bonus;
}

int baneSlownessTicks(int level, double roll)
{
    if (level <= 0) {
        return 0;
    }
    // Uniform over the whole ticks of the range, both ends included.
    const int spread = baneTicksPerLevel * (level - 1);
    return baneShortestTicks + std::min(spread, static_cast<int>(std::clamp(roll, 0.0, 1.0) * (spread + 1)));
}

int fireTicks(int level)
{
    return std::max(level, 0) * fireTicksPerLevel;
}

double sweepShare(int level)
{
    return level > 0 ? static_cast<double>(level) / static_cast<double>(level + 1) : 0.0;
}

} // namespace QcCombatEnchanting
