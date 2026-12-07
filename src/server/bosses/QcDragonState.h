// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QList>
#include <QtGlobal>

#include <algorithm>

#include <optional>

/*! \brief The phase of the shade dragon's fight (decision E-1231), the role model's phases of
    its ender dragon. */
enum class QcDragonPhase : quint8 {
    /*! It circles the outer ring of nodes (the role model's holding pattern). */
    Circling,
    /*! It flies at a player and shoots a fireball once it faces him (strafe player). */
    Strafing,
    /*! It flies along the nodes to the exit portal (landing approach). */
    Approaching,
    /*! It comes down onto the exit portal (landing). */
    Landing,
    /*! Perched, it looks for a player near it (sitting scanning). */
    Scanning,
    /*! Perched, it roars at the player it saw (sitting attacking). */
    Roaring,
    /*! Perched, it breathes a cloud onto the ground before it (sitting flaming). */
    Breathing,
    /*! It rises from the exit portal (takeoff). */
    TakingOff,
    /*! It dives at a player (charging player). */
    Charging,
    /*! At no health it rises and dies (the role model's death, decision E-1262); QcServerDragonFight
        moves it and ends it. */
    Dying,
};

/*! \brief What a shade dragon (QcMobDefinition::Ai::Dragon, decision E-1231) keeps between
    ticks: its \c {phase} and the ticks in it, its flight (\c {velocity} in metres a tick as the
    role model counts, \c {yawSpeed}, the point it flies to and the nodes still on its way), the
    way it circles, the player it strafes or charges (\c {foe}, entity id), the ticks it has seen
    him for a fireball, the breaths since it landed, the damage taken while perched, the crystal
    that heals it (entity id, 0 for none) and the ticks towards its next heal, the 24 nodes of its
    flight once known and the top of the exit portal it lands on, the nodes and whether the perch
    are still guessed because their columns were not loaded (\c {unmeasured},
    \c {perchUnmeasured}) and the ticks until it measures them again, whether the server is to play
    its roar now (\c {roarDue}) and how far it has settled on its perch (\c {settled}, 0..1,
    decision E-1237: its wings fold, its neck lowers). Not saved: a dragon loaded again circles
    afresh.
    \qcfields */
struct QcDragonState
{
    QcDragonPhase phase = QcDragonPhase::Circling;
    int phaseTicks = 0;
    QcVec3 velocity;
    double yawSpeed = 0.0;
    std::optional<QcVec3> target;
    QList<int> path;
    bool clockwise = true;
    quint32 foe = 0;
    int fireballCharge = 0;
    int flames = 0;
    double perchedDamage = 0.0;
    quint32 crystal = 0;
    int healTicks = 0;
    QList<QcVec3> nodes;
    QcVec3 perch;
    QList<int> unmeasured;
    bool perchUnmeasured = false;
    int surveyTicks = 0;
    bool roarDue = false;
    double settled = 0.0;

    /*! Ticks it takes to settle on its perch or to spread its wings again. */
    static constexpr int settleTicks = 20;
    /*! Ticks between two attempts to measure the columns of its arena not loaded before. */
    static constexpr int surveyRetryTicks = 20;

    /*! Returns whether it sits on the exit portal. */
    [[nodiscard]] bool perched() const
    {
        return phase == QcDragonPhase::Scanning || phase == QcDragonPhase::Roaring || phase == QcDragonPhase::Breathing;
    }
    /*! Returns whether its jaw is open: while it roars, breathes (decision E-1237) or dies. */
    [[nodiscard]] bool gaping() const
    {
        return phase == QcDragonPhase::Roaring || phase == QcDragonPhase::Breathing || phase == QcDragonPhase::Dying;
    }
    /*! Returns whether it is dying (decision E-1262): nothing hurts it any more. */
    [[nodiscard]] bool dying() const { return phase == QcDragonPhase::Dying; }
    /*! Moves \c {settled} one tick towards 1 while perched, towards 0 otherwise. */
    void settle()
    {
        const double step = 1.0 / settleTicks;
        settled = perched() ? std::min(1.0, settled + step) : std::max(0.0, settled - step);
    }
    /*! Starts \a next: its ticks count from 0, its point and way are chosen anew. */
    void enter(QcDragonPhase next)
    {
        phase = next;
        phaseTicks = 0;
        target.reset();
        path.clear();
        fireballCharge = 0;
    }
    /*! Starts strafing the player \a player (entity id): a crystal of its was destroyed by him,
        or it chose him while circling. */
    void strafe(quint32 player)
    {
        enter(QcDragonPhase::Strafing);
        foe = player;
    }
    /*! Flies to \a point next, over the first node of its way, and leaves that node of its way. */
    void flyToNode(const QcVec3 &point)
    {
        target = point;
        if (!path.isEmpty()) {
            path.removeFirst();
        }
    }
    /*! Returns whether its arena still has to be measured: never yet, or columns that were not
        loaded. */
    [[nodiscard]] bool surveying() const { return nodes.isEmpty() || !unmeasured.isEmpty() || perchUnmeasured; }
};
