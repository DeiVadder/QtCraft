// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcPlayerMessages.h"

class QcPlayerHealth;
class QcServerSounds;
class QcServerState;
struct QcServerClient;

/*! \brief Frost in powder snow in the server tick (decision E-1505), as the role model's
    ticksFrozen: players and creatures in a block that freezes (QcSinkingDefinition::freezes)
    gather frost (QcFrost) and, fully frozen, take a hit of frost every
    QcFrost::damageIntervalTicks; out of it they thaw.

    A player hit takes QcFrost::playerDamage, unblockable; a creature's takes its kind's
    frostDamage (fiery kinds more, creatures of the cold none). Spectators, creative players, the
    dead, a player who wears any piece that wards off frost (QcFrost::wardTag: leather) and
    dormant creatures gather none. A player hears of his frost with a PlayerFrost when what his
    HUD shows changes (sendStep). */
class QcFreezing
{
public:
    /*! The damage of a hit of frost on a player. */
    static constexpr double playerDamage = 1.0;
    /*! A player hears of his frost again after it changed by this many ticks, or reached 0 or
        full. */
    static constexpr int sendStep = 4;

    QcFreezing(QcServerState &state, QcServerSounds &sounds, QcPlayerHealth &health);

    /*! The frost of every playing player and every creature in a simulated tick. */
    void tick();

    /*! Returns whether the HUD of a player shows something else for \a now than for \a sent. */
    [[nodiscard]] static bool differs(QcMsg::PlayerFrost sent, QcMsg::PlayerFrost now);

private:
    void tickPlayer(QcServerClient &client);
    void tickCreatures();
    // Returns whether `client` wears a piece that wards off frost.
    bool warded(const QcServerClient &client) const;
    // Tells `client` his frost when the HUD would show something else than last told.
    static void sendFrost(QcServerClient &client);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcPlayerHealth &m_health;
};
