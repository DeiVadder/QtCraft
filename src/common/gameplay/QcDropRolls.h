// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcItemDrop.h"

class QRandomGenerator;

/*! \brief Draws a drop (QcItemDrop) with the bonus of an enchantment's level (QcDropBonus,
    decisions E-1251, E-1252), as the reference's loot functions: first whether it drops, then
    its count. Server side; pure apart from \a random so tests draw with a fixed seed.

    Without a bonus or at level 0 the draws are the ones the server made before bonuses existed:
    one number for a chance below 1, one for a count range. */
namespace QcDropRolls {

/*! Returns whether \a drop drops at the bonus \a level with \a random: its chance (by level from
    QcDropBonus::chances when the bonus has them) plus QcDropBonus::chancePerLevel × level. */
[[nodiscard]] bool drops(const QcItemDrop &drop, int level, QRandomGenerator &random);
/*! Returns the number of items \a drop gives at the bonus \a level with \a random: chosen evenly
    from its count range, then raised by the bonus formula and capped at QcDropBonus::limit. */
[[nodiscard]] int count(const QcItemDrop &drop, int level, QRandomGenerator &random);
/*! Returns the number of items of the reference's ore formula: \a count times a factor chosen
    with \a random from 1 to \a level + 1 (1 twice as likely as each other factor). */
[[nodiscard]] int oreCount(int count, int level, QRandomGenerator &random);

} // namespace QcDropRolls
