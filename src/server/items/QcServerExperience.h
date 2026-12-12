// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcExperienceDrop.h"
#include "common/geometry/QcVec3.h"

#include <QtGlobal>

class QcServerInventory;
class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief Experience in the server tick (decision E-398): orbs move, merge and despawn
    (QcExperienceOrbManager), players collect them with a sound, a level gained plays the level-up
    sound, and every player whose experience changed gets it (QcMsg::PlayerExperience) at the end of
    the step. A collected orb first repairs held and worn items with mending (QcMending, decision
    E-1254).

    The sources drop orbs through drop(): mined ores and killed creatures (QcExperienceDrop of
    their definition), furnaces when a player takes their output, bred animals, a dying player.
    Later spenders and givers (trading, enchanting, the anvil) change QcServerClient::experience
    directly (QcExperience::spendLevels, addLevels) or call givePoints(); the change reaches the
    client by itself. */
class QcServerExperience
{
public:
    QcServerExperience(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory);

    /*! One step: orbs and collecting, then the changed experience to the players. */
    void tick();
    /*! Adds \a points to \a client (a collected orb, a trade); a gained level plays the level-up
        sound. */
    void givePoints(QcServerClient &client, qint64 points);
    /*! Sends the experience of every playing player whose experience changed since he last got
        it. */
    void sendChanges();

    /*! Drops \a points as orbs at \a position in the world of \a state (no orbs for 0 or less). */
    static void drop(QcServerState &state, int points, const QcVec3 &position);
    /*! Returns the points of the experience drop \a range, chosen evenly between its bounds with
        the random of \a state. */
    static int roll(QcServerState &state, QcExperienceDrop range);
    /*! Returns whole points of gathered \a experience (a furnace's): the fraction becomes one
        more point with its own chance (the random of \a state), as in the reference. */
    static int takeWhole(QcServerState &state, double experience);

private:
    // A player collected an orb of `points`: its sound, the repair of items with mending and the
    // points left.
    void collected(quint32 entityId, int points);
    // Repairs the held and worn items of `client` with mending by `points`; returns the points
    // left (decision E-1254).
    int mend(QcServerClient &client, int points);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerInventory &m_inventory;
};
