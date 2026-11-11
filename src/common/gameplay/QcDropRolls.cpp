// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/gameplay/QcDropRolls.h"

#include <QRandomGenerator>

#include <algorithm>
#include <cmath>

namespace QcDropRolls {

bool drops(const QcItemDrop &drop, int level, QRandomGenerator &random)
{
    const QcDropBonus &bonus = drop.bonus;
    const int safeLevel = std::max(0, level);
    double chance = drop.chance;
    if (!bonus.chances.isEmpty()) {
        chance = bonus.chances.at(std::min<qsizetype>(safeLevel, bonus.chances.size() - 1));
    }
    chance += bonus.chancePerLevel * safeLevel;
    return chance >= 1.0 || random.generateDouble() < chance;
}

int oreCount(int count, int level, QRandomGenerator &random)
{
    if (level <= 0) {
        return count;
    }
    // ApplyBonusCount.OreDrops in the reference: nextInt(level + 2) - 1, at least 0, plus 1.
    const int factor = std::max(0, static_cast<int>(random.bounded(static_cast<quint32>(level + 2))) - 1) + 1;
    return count * factor;
}

int count(const QcItemDrop &drop, int level, QRandomGenerator &random)
{
    const int extra = drop.mostCount() > drop.count ? static_cast<int>(random.bounded(static_cast<quint32>(drop.mostCount() - drop.count + 1))) : 0;
    int items = drop.count + extra;

    const QcDropBonus &bonus = drop.bonus;
    const int safeLevel = std::max(0, level);
    switch (bonus.formula) {
    case QcDropBonus::Formula::None:
        break;
    case QcDropBonus::Formula::Ore:
        items = oreCount(items, safeLevel, random);
        break;
    case QcDropBonus::Formula::Uniform:
        if (safeLevel > 0) {
            items += static_cast<int>(random.bounded(static_cast<quint32>(bonus.extra * safeLevel + 1)));
        }
        break;
    case QcDropBonus::Formula::Rounded:
        // EnchantedCountIncreaseFunction in the reference: round(level × U(0, 1) × count).
        if (safeLevel > 0) {
            items += static_cast<int>(std::lround(safeLevel * random.generateDouble() * bonus.extra));
        }
        break;
    case QcDropBonus::Formula::Binomial:
        for (int trial = 0; trial < safeLevel + bonus.extra; ++trial) {
            if (random.generateDouble() < bonus.probability) {
                ++items;
            }
        }
        break;
    }

    return bonus.limit > 0 ? std::min(items, bonus.limit) : items;
}

} // namespace QcDropRolls
