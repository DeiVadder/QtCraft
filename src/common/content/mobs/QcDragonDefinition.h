// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>
#include <QStringList>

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
    \li Its fight (decisions E-1260 to E-1263): when a player first enters a dimension whose
        \c {boss} it is, it comes with a creature of the kind \c {crystals} on every pillar.
        At no health it dies for \c {deathSeconds}, rising at \c {deathRise} m/s, and gives
        \c {experience} points (\c {laterExperience} after the first death of the dimension's
        dragon); then the exit portal fills with \c {exitPortal} and, after the first death,
        the block \c {egg} lies on top of its column, and each victory opens the next of the
        arena's end gateways with the block \c {gateway} (decision E-1381). Four of its crystals
        on the edges of the open exit portal revive it (decision E-1380). Under the game rule
        mobGriefing its parts
        that break blocks (QcMobHitbox::breaks) break every block they reach except those in
        \c {spares}.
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
    QString crystals;
    int experience = 12000;
    int laterExperience = 500;
    double deathSeconds = 10.0;
    double deathRise = 2.0;
    QString exitPortal;
    QString egg;
    QString gateway;
    QStringList spares;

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
