// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/inventory/QcItemStack.h"

class QcContentRegistry;
struct QcMobDefinition;

/*! \brief What the melee enchantments of a weapon do (decision E-1471), as in the role model:
    the extra damage against the creature struck, the slowness of bane of arthropods, the push of
    knockback, the fire of fire aspect and the share of a sweep. Pure but for the rolls passed
    in. */
namespace QcCombatEnchanting {

/*! Melee damage smite and bane of arthropods add per level against their creatures. */
inline constexpr double damagePerLevel = 2.5;
/*! Ticks of fire a level of fire aspect sets the struck creature alight for (4 s). */
inline constexpr int fireTicksPerLevel = 80;
/*! The level of the slowness bane of arthropods gives (IV). */
inline constexpr int baneSlownessLevel = 4;
/*! Ticks of the shortest slowness of bane of arthropods (1.5 s), and the ticks each level above
    I adds to the longest (0.5 s). \qcshared */
inline constexpr int baneShortestTicks = 30;
inline constexpr int baneTicksPerLevel = 10;

/*! Returns the melee damage the enchantments of \a weapon add against a creature of \a target,
    with the enchantments of \a content: sharpness against all (QcEnchanting::damageBonus), smite
    against the undead and bane of arthropods against arthropods (damagePerLevel each). */
[[nodiscard]] double damageBonus(const QcContentRegistry &content, const QcItemStack &weapon, const QcMobDefinition &target);
/*! Returns the ticks of slowness bane of arthropods of \a level gives with \a roll in [0, 1):
    from 1.5 s up to 1.5 s + 0.5 s × (level − 1); 0 for none. */
[[nodiscard]] int baneSlownessTicks(int level, double roll);
/*! Returns the ticks of fire that fire aspect of \a level sets a creature alight for. */
[[nodiscard]] int fireTicks(int level);
/*! Returns the share of the blow a sweep with sweeping edge of \a level deals to the creatures
    around the target: level / (level + 1), none without it. */
[[nodiscard]] double sweepShare(int level);

} // namespace QcCombatEnchanting
