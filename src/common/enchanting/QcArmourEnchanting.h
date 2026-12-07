// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcEnchantmentDefinition.h"
#include "common/physics/QcPlayerInput.h"

#include <QtGlobal>

class QcContentRegistry;
struct QcEquipment;

/*! \brief What the enchantments of worn armour do (decisions E-1472 to E-1474), as in the role
    model, pure so that server and client (mining speed and steps it predicts) share the rules:
    protection points by the cause of a hit, shorter burning, less push of explosions, thorns,
    breath, mining under water and the steps (QcWornEnchantments). */
namespace QcArmourEnchanting {

/*! \brief What hurts a player, for the protection enchantments that count against it
    (decision E-1472). */
enum class Cause : quint8 {
    /*! Anything else that protection softens (a blow, a cactus). */
    General,
    /*! A fall: feather falling counts too. */
    Fall,
    /*! Fire, lava, burning and hot blocks: fire protection counts too. */
    Fire,
    /*! An explosion: blast protection counts too. */
    Blast,
    /*! A shot: projectile protection counts too. */
    Projectile,
};

/*! The share of burning time and of an explosion's push that a level of fire protection or blast
    protection takes away, as the role model's attributes (summed over the pieces).
    \qcshared */
inline constexpr double burnShorterPerLevel = 0.15;
inline constexpr double blastPushPerLevel = 0.15;
/*! The chance per level that thorns answers a blow, and the durability it costs the piece then.
    \qcshared */
inline constexpr double thornsChancePerLevel = 0.15;
inline constexpr int thornsWear = 2;
/*! The share of the mining speed left with the eyes under water without aqua affinity. */
inline constexpr double underwaterMiningShare = 0.2;
/*! The chance per tick that walking on soul sand or soul soil with soul speed wears the boots by
    one. */
inline constexpr double soulSpeedWearChance = 0.04;

/*! Returns the protection points of the armour worn in \a equipment against a hit of \a cause,
    with the enchantments of \a content: protection its level per piece, feather falling 3 per
    level against falls, fire, blast and projectile protection 2 per level against theirs. At most
    QcEnchanting::maxProtectionPoints. */
[[nodiscard]] int protectionPoints(const QcContentRegistry &content, const QcEquipment &equipment, Cause cause);
/*! Returns the sum of the levels of the enchantment with \a effect over the pieces of
    \a equipment, with the enchantments of \a content. */
[[nodiscard]] int levelsWorn(const QcContentRegistry &content, const QcEquipment &equipment, QcEnchantmentEffect effect);
/*! Returns \a ticks of burning a body that wears \a equipment catches: 15 % shorter per level of
    fire protection (enchantments of \a content), rounded down, at least none. */
[[nodiscard]] int burnTicks(const QcContentRegistry &content, const QcEquipment &equipment, int ticks);
/*! Returns the share of an explosion's push that reaches a body that wears \a equipment: 15 % less
    per level of blast protection (enchantments of \a content), at least none. */
[[nodiscard]] double blastPushShare(const QcContentRegistry &content, const QcEquipment &equipment);
/*! Returns whether a thorns piece of \a level answers a blow with \a roll in [0, 1): chance 15 %
    per level. */
[[nodiscard]] bool thornsAnswer(int level, double roll);
/*! Returns the damage thorns answers with for \a roll in [0, 1): 1 to 4, each as likely. */
[[nodiscard]] double thornsDamage(double roll);
/*! Returns whether a tick under water keeps the air with respiration of \a level and \a roll in
    [0, 1): chance level / (level + 1). */
[[nodiscard]] bool keepsAir(int level, double roll);
/*! Returns the factor of the mining speed of a body that wears \a equipment, with its eyes
    \a submerged or not: underwaterMiningShare under water without aqua affinity on the helmet,
    else 1 (enchantments of \a content). */
[[nodiscard]] double miningFactor(const QcContentRegistry &content, const QcEquipment &equipment, bool submerged);
/*! Returns what the enchantments of \a equipment do to the steps of the player who wears it,
    with the enchantments of \a content, and whether its boots tread on powder snow (decision
    E-1505). */
[[nodiscard]] QcWornEnchantments movement(const QcContentRegistry &content, const QcEquipment &equipment);

} // namespace QcArmourEnchanting
