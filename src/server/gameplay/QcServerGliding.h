// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QtGlobal>

class QcPlayerHealth;
class QcServerInventory;
class QcServerSounds;
class QcServerState;
struct QcServerClient;

namespace QcPhysics {
struct MoveResult;
} // namespace QcPhysics

/*! \brief What gliding with wings does to a player on the server (decisions E-1340 to E-1343):
    a firework rocket fired from the hand, the wear of the wings, the damage of hitting a wall and
    the fall a glide gathers. The glide itself is the shared physics (QcGlideFlight); this class
    keeps no state of its own and lives for one call, like QcServerMaps. */
class QcServerGliding
{
public:
    /*! \brief One step of a player's movement as the gliding rules look at it: his velocity before
        it and whether he glided then. \qcfields */
    struct Before
    {
        QcVec3 velocity;
        bool gliding = false;
    };

    /*! Works on the players of \a state, their items through \a inventory and their health
        through \a health; \a sounds plays the rocket. */
    QcServerGliding(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcPlayerHealth &health);

    /*! Returns the flight duration of the rocket \a client fires with an input that asks for
        \a flight (QcPlayerInput::rocket): the held rocket's when he glides and holds one, which
        is then taken (not in a mode with infinite items) with a hiss; 0 otherwise. */
    [[nodiscard]] quint8 fireRocket(QcServerClient &client, quint8 flight);
    /*! Applies to \a client what the movement step \a move did to his glide, which started as
        \a before: the damage of a wall that took his horizontal speed, a point of wear of the wings
        every QcGlideFlight::wearTicks of gliding, and no fall while the glide sinks slowly. */
    void afterStep(QcServerClient &client, const Before &before, const QcPhysics::MoveResult &move);

private:
    // Wears the wings of `client` by one point, never below their last one (decision E-1341).
    void wearWings(QcServerClient &client);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerInventory &m_inventory;
    QcPlayerHealth &m_health;
};
