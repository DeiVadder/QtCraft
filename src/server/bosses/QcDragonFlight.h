// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"

#include <QList>

/*! \brief How the shade dragon flies (decision E-1231), pure so that its course is testable on its
    own: the role model's equations of its ender dragon, per tick in metres a tick, through blocks
    (it has no collision), and the 24 nodes its ways run along around the exit portal at the
    origin.

    Each tick it climbs or sinks towards its target by the slope to it, at most \c {maxRise}
    metres per metre forward, turns towards it with a turn rate that slows down at speed, is
    pushed forward by up to forwardPush (less while it does not face the target and is near it)
    and loses a share of its speed: sideways more the less it flies where it faces, upwards
    always riseKeep. */
namespace QcDragonFlight {

/*! The push forward per tick in metres a tick (the role model's 0.06). */
inline constexpr double forwardPush = 0.06;
/*! The share of its upward speed kept per tick (the role model's 0.91). */
inline constexpr double riseKeep = 0.91;
/*! The most it turns towards its target per tick before the turn rate (degrees). */
inline constexpr double maxTurn = 50.0;
/*! The steepest slope of most phases, of the landing and of a charge (the role model's fly
    speeds 0.6, 1.5 and 3.0). \qcshared */
inline constexpr double cruiseRise = 0.6;
inline constexpr double landingRise = 1.5;
inline constexpr double chargeRise = 3.0;

/*! The nodes: twelve on the outer ring (radius 60, 5 above the ground), eight on the middle one
    (radius 40, 15 above), four on the inner one (radius 20, 5 above), never below lowestNode.
    \qcshared */
inline constexpr int nodeCount = 24;
inline constexpr int outerNodes = 12;
inline constexpr int middleNodes = 8;
inline constexpr double lowestNode = 10.0;
/*! A point it flies to lies up to nodeSpread metres above its node. */
inline constexpr double nodeSpread = 20.0;

/*! \brief Where a dragon is and how it moves: \c {feet}, \c {yaw} in degrees (0: north, as the
    creatures face), \c {velocity} in metres a tick and the speed of its turn \c {yawSpeed}.
    \qcfields */
struct Motion
{
    QcVec3 feet;
    double yaw = 0.0;
    QcVec3 velocity;
    double yawSpeed = 0.0;
};

/*! \brief How it turns: as in most phases (slower the faster it flies) or as it lands (fast). */
enum class Turning : quint8 {
    /*! The role model's 0.7 / min(v + 1, 40) / (v + 1), v its speed sideways. */
    Cruising,
    /*! The role model's min(v + 1, 40) / (v + 1) of the landing. */
    Landing,
};

/*! Returns \a motion one tick later, flying towards \a target, at most \a maxRise metres up or
    down per metre forward, turning as \a turning says. */
[[nodiscard]] Motion step(const Motion &motion, const QcVec3 &target, double maxRise, Turning turning);
/*! Returns the direction a dragon of \a yaw degrees faces (unit vector, level). */
[[nodiscard]] QcVec3 facing(double yaw);

/*! Returns where the node \a node lies sideways from the origin (x and z) and how high above the
    ground below it its point is (y). */
[[nodiscard]] QcVec3 nodeOffset(int node);
/*! Returns the node of \a nodes nearest to \a point, from \a first on (12 leaves out the outer
    ring, as the role model does without crystals). */
[[nodiscard]] int closestNode(const QList<QcVec3> &nodes, const QcVec3 &point, int first = 0);
/*! Returns the nodes of \a nodes from \a from (left out) to \a to: the next on the same ring,
    else inwards over the rings and out again. */
[[nodiscard]] QList<int> pathBetween(const QList<QcVec3> &nodes, int from, int to);

} // namespace QcDragonFlight
