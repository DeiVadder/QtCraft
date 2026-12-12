// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/gameplay/QcServerCombat.h"

class QcContentRegistry;
struct QcProjectileDefinition;
struct QcCreature;
struct QcMobDefinition;

/*! \brief What hurts the shade dragon and how much (decision E-1234; the role model's ender
    dragon), for QcMobManager::damage.

    Only a blow or shot of a player and an explosion hurt it. A hit on a part that is not its weak
    spot deals QcDragonDefinition::partShare of the damage plus at most one point; a blow without
    a part lands on its body. Perched, projectiles that stick in blocks and hurt (arrows) bounce
    off and catch fire. Damage taken while perched counts towards its takeoff
    (QcCreature::loseHealth). */
namespace QcDragonRules {

/*! How long an arrow that bounced off a perched dragon burns (the role model's 1 s). */
inline constexpr int arrowBurnTicks = 20;

/*! Returns whether the projectile \a shot bounces off \a mob: a perched dragon, an arrow (a
    projectile that sticks in blocks and hurts). */
[[nodiscard]] bool bouncesOff(const QcCreature &mob, const QcProjectileDefinition &shot);

/*! Returns the damage \a blow deals to \a mob of the kind \a definition with the projectiles of
    \a content; \a blow's damage for a creature that is no dragon. */
[[nodiscard]] double taken(const QcContentRegistry &content, const QcCreature &mob, const QcMobDefinition &definition,
                           const QcServerCombat::Blow &blow);

} // namespace QcDragonRules
