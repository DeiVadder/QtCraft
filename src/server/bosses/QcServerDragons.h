// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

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
    circling, strafes him. */
class QcServerDragons
{
public:
    QcServerDragons(QcServerState &state, QcServerSounds &sounds, QcServerExplosions &explosions);

    /*! Sets off the bursts of the crystals that died since the last tick. Runs before the
        creatures think: a dragon forgets a crystal that is gone, so it must still remember the
        one that hurts it. */
    void burst();

    /*! Plays the roars the dragons raised this tick. */
    void tick();

private:
    // The dragons healed by the crystal `crystal` take its hurt; then the blast at `position`.
    void burst(quint32 crystal, const QcVec3 &position, double power, quint32 attacker, bool byBlast);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerExplosions &m_explosions;
};
