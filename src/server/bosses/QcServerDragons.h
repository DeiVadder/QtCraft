// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/bosses/QcServerDragonFight.h"
#include "server/bosses/QcServerDragonRevival.h"

#include <QtGlobal>

class QcServerBlocks;
class QcServerExplosions;
class QcServerSounds;
class QcServerState;
struct QcVec3;

/*! \brief The server's side of the shade dragon (decisions E-1231, E-1232; the role model's ender
    dragon): its roar (QcDragonState::roarDue) and its crystals' bursts; part of
    QcServerCreatures.

    A crystal that dies (QcMobManager::takeBursts) bursts with a blast of
    QcCrystalDefinition::blastPower at its place, unless a blast destroyed it; the blast breaks
    blocks when explosions do (the game rule explosionBlockDamage, not mobGriefing: the role
    model's crystal is no creature's griefing). A dragon healed by that crystal takes
    QcDragonDefinition::crystalHurt on its weak part, dealt by the player who destroyed it, and,
    circling, strafes him. The fight itself (its start, the death and the victory, the blocks a
    dragon breaks) is QcServerDragonFight's. */
class QcServerDragons
{
public:
    QcServerDragons(QcServerState &state, QcServerSounds &sounds, QcServerExplosions &explosions, QcServerBlocks &blocks);

    /*! Sets off the bursts of the crystals that died since the last tick. Runs before the
        creatures think: a dragon forgets a crystal that is gone, so it must still remember the
        one that hurts it. */
    void burst();
    /*! The dragons break what their bodies reach (QcServerDragonFight::breakWalls). Runs before
        the creatures move, so a dragon is slowed only by blocks it could not break, as in the role
        model. */
    void breakWalls() { m_fight.breakWalls(); }

    /*! Plays the roars the dragons raised this tick, then the fight's tick
        (QcServerDragonFight::tick) and the revival's (QcServerDragonRevival::tick). */
    void tick();

private:
    // The dragons healed by the crystal `crystal` take its hurt; then the blast at `position`.
    void burst(quint32 crystal, const QcVec3 &position, double power, quint32 attacker, bool byBlast);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerExplosions &m_explosions;
    QcServerDragonFight m_fight;
    QcServerDragonRevival m_revival;
};
