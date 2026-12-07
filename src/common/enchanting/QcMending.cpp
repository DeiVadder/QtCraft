// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcMending.h"

#include "common/enchanting/QcEnchanting.h"

#include <QRandomGenerator>

#include <algorithm>

namespace QcMending {

Repair repair(const QcContentRegistry &content, QList<QcItemStack> stacks, int points, QRandomGenerator &random)
{
    while (points > 0) {
        // ExperienceOrb.repairPlayerItems in the reference: a random equipped stack with mending
        // that is damaged.
        QList<qsizetype> candidates;
        for (qsizetype index = 0; index < stacks.size(); ++index) {
            const QcItemStack &stack = stacks.at(index);
            if (!stack.isEmpty() && stack.damage > 0 && QcEnchanting::has(content, stack, QcEnchantmentEffect::Mending)) {
                candidates.append(index);
            }
        }
        if (candidates.isEmpty()) {
            break;
        }

        QcItemStack &chosen = stacks[candidates.at(static_cast<qsizetype>(random.bounded(static_cast<quint32>(candidates.size()))))];
        const int mended = std::min(points * durabilityPerPoint, chosen.damage);
        chosen.damage -= mended;
        // The reference takes amount - mended × amount / (amount × 2) points: half the durability
        // mended, rounded down, so a single point of durability costs nothing.
        points -= mended / durabilityPerPoint;
    }
    return {.stacks = std::move(stacks), .points = std::max(0, points)};
}

} // namespace QcMending
