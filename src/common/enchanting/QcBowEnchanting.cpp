// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcBowEnchanting.h"

#include "common/content/items/QcItemDefinition.h"
#include "common/enchanting/QcEnchanting.h"

#include <algorithm>

namespace QcBowEnchanting {

double damageFactor(int level)
{
    return level > 0 ? 1.0 + powerShare * static_cast<double>(level + 1) : 1.0;
}

double punchKnockback(int level)
{
    return punchPerLevel * static_cast<double>(std::max(level, 0));
}

Shot shotOf(const QcContentRegistry &content, const QcItemStack &bow, const QcItemDefinition *ammunition)
{
    const bool keeps = ammunition && ammunition->tags.contains(QString::fromLatin1(infiniteTag));
    return {.damageFactor = damageFactor(QcEnchanting::levelOf(content, bow, QcEnchantmentEffect::Power)),
            .punch = QcEnchanting::levelOf(content, bow, QcEnchantmentEffect::Punch),
            .burns = QcEnchanting::levelOf(content, bow, QcEnchantmentEffect::Flame) > 0 ? flameTicks : 0,
            .infinite = keeps && QcEnchanting::levelOf(content, bow, QcEnchantmentEffect::Infinity) > 0};
}

} // namespace QcBowEnchanting
