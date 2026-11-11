// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief The flying boss of the End (the shade dragon, decisions E-1230 to E-1236; the role
    model's ender dragon), from its data (\c {dragon}; the dragon AI).

    \list
    \li It flies through blocks around the main island on the role model's nodes and phases
        (QcDragonBrain): it circles, strafes a player with a \c {fireball} at \c {fireballSpeed}
        m/s within \c {fireballRange} metres, charges at him, lands on the exit portal and
        breathes a \c {breath} cloud there \c {flames} times before it takes off again.
    \li A creature with a QcCrystalDefinition within \c {crystalReach} metres heals it by
        \c {crystalHeal} points a second; when a player destroys the crystal that heals it, it
        takes \c {crystalHurt}.
    \li Only players and explosions hurt it. A hit on a part that is not its weak spot
        (QcMobHitbox::weak) deals \c {partShare} of the damage plus at most one point; perched,
        projectiles that stick (arrows) bounce off, and after \c {perchedShare} of its health in
        damage it takes off.
    \li Its head and neck deal \c {headDamage} to living bodies they touch, its wings push them
        away at \c {wingPush} m/s and, while it flies, deal \c {wingDamage}. \c {roarSound} plays
        before it breathes.
    \endlist

    Server side only. \qcfields */
struct QcDragonDefinition
{
    QString fireball;
    double fireballSpeed = 20.0;
    double fireballRange = 64.0;
    QString breath;
    int flames = 4;
    double crystalReach = 32.0;
    double crystalHeal = 2.0;
    double crystalHurt = 10.0;
    double partShare = 0.25;
    double perchedShare = 0.25;
    double headDamage = 10.0;
    double wingDamage = 5.0;
    double wingPush = 20.0;
    QString roarSound;

    bool operator==(const QcDragonDefinition &) const = default;
};

/*! \brief A crystal that heals the shade dragon (decision E-1232; the role model's end crystal),
    from its data (\c {crystal}; the crystal AI): it floats where it is, any hurt but the dragon's
    destroys it, and unless an explosion destroyed it, it bursts with an explosion of
    \c {blastPower} that breaks no blocks unless explosions break blocks.

    Server side only. \qcfields */
struct QcCrystalDefinition
{
    double blastPower = 6.0;

    bool operator==(const QcCrystalDefinition &) const = default;
};
