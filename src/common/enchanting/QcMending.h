// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

#include <QList>

class QcContentRegistry;
class QRandomGenerator;

/*! \brief Mending (decision E-1254), as in the reference: a collected experience orb repairs the
    items the player holds and wears that carry mending and are worn, before the rest of its
    points count as experience. Pure apart from the random choice. */
namespace QcMending {

/*! Durability each experience point repairs (the reference's \c {repair_with_xp}). */
inline constexpr int durabilityPerPoint = 2;

/*! \brief What an orb left: the stacks after the repair, in the order given, and the points
    that remain as experience. \qcfields */
struct Repair
{
    QList<QcItemStack> stacks;
    int points = 0;
};

/*! Returns \a stacks (the held stack and the armour, as the reference's equipment slots) after
    \a points of an orb repaired them with the enchantments of \a content: a stack with mending and
    damage is chosen evenly with \a random, mended by up to durabilityPerPoint × points, which
    costs half the durability mended (rounded down); the points left repair the next chosen stack,
    until no stack needs it or no points remain. */
[[nodiscard]] Repair repair(const QcContentRegistry &content, QList<QcItemStack> stacks, int points, QRandomGenerator &random);

} // namespace QcMending
