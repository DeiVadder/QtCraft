// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

class QcContentRegistry;
struct QcItemDefinition;

/*! \brief What the enchantments of a bow do to its shots (decision E-1475), as in the role model:
    the damage of power, the push of punch, the fire of flame and the arrows infinity keeps.
    Pure. */
namespace QcBowEnchanting {

/*! The share of the arrow's damage each level of power, plus one, adds (25 %). */
inline constexpr double powerShare = 0.25;
/*! The push punch adds per level, in strengths of a blow (QcHitEffects::Impact::knockback): the
    role model's 0.6 blocks a tick against the 0.4 of a hit. */
inline constexpr double punchPerLevel = 1.5;
/*! Ticks a shot of a bow with flame burns while it flies and rests (the role model's 100 s);
    what it hits burns QcServerProjectiles::burningShotTicks. */
inline constexpr int flameTicks = 2000;
/*! The item tag of the ammunition infinity does not use up (the plain arrow; tipped arrows are
    used up as in the role model). */
inline constexpr const char *infiniteTag = "qtcraft:infinite_arrows";

/*! \brief What the enchantments of a bow give one shot.

    \qcfields The \c {damageFactor} of its hit (QcProjectile::damageFactor), the level of
    \c {punch}, the ticks it \c {burns} (flame) and whether it is \c {infinite}: it uses no
    ammunition and cannot be picked up. */
struct Shot
{
    double damageFactor = 1.0;
    int punch = 0;
    int burns = 0;
    bool infinite = false;
};

/*! Returns the factor power of \a level gives the damage of an arrow: 1 + 25 % × (level + 1),
    1 without it. */
[[nodiscard]] double damageFactor(int level);
/*! Returns the push punch of \a level adds to a hit (punchPerLevel each level). */
[[nodiscard]] double punchKnockback(int level);
/*! Returns what the enchantments of \a bow, with the enchantments of \a content, give a shot of
    \a ammunition (the item shot from the inventory; nullptr when nothing is used, in creative
    mode): infinite only with infinity and ammunition of infiniteTag. */
[[nodiscard]] Shot shotOf(const QcContentRegistry &content, const QcItemStack &bow, const QcItemDefinition *ammunition);

} // namespace QcBowEnchanting
