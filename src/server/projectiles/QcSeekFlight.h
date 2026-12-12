// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/items/QcProjectileDefinition.h"
#include "common/physics/QcEntityMotion.h"

/*! \brief The flight of a projectile that seeks a structure (decision E-1200; a shade eye, the
    role model's eye of ender), pure so that its path is testable on its own.

    The numbers are the role model's, per tick of 1/20 s: the horizontal speed moves 0.25 % of
    the way to the horizontal distance to the target each tick, slowed to 80 % within a block of
    it; the vertical speed moves 1.5 % of the way to one block per tick upwards below the target
    and downwards above it. The projectile moves first, then turns. It meets neither blocks nor
    bodies. */
namespace QcSeekFlight {

/*! Share of the horizontal distance the horizontal speed moves towards each tick. */
inline constexpr double horizontalPull = 0.0025;
/*! Share of the way to the climb speed the vertical speed moves each tick. */
inline constexpr double verticalPull = 0.015;
/*! The climb speed, blocks per tick, up below the target and down above it. */
inline constexpr double climb = 1.0;
/*! Within this horizontal distance of the target it slows by \c {slowing} each tick.
    \qcshared */
inline constexpr double near = 1.0;
inline constexpr double slowing = 0.8;

/*! Returns where a projectile thrown from \a start aims for the structure at \a place under
    \a seek: the place itself when it is within \c {reach} blocks horizontally, else the point
    \c {reach} blocks towards it, \c {rise} blocks above \a start. */
[[nodiscard]] QcVec3 aimFor(const QcVec3 &start, const QcVec3 &place, const QcSeekDefinition &seek);
/*! Returns \a motion one tick of \a dt seconds later, on its way to \a target (velocities in
    m/s, the role model's numbers per tick of QcPhysics::tickDuration). */
[[nodiscard]] QcEntityMotion step(const QcEntityMotion &motion, const QcVec3 &target, double dt);

} // namespace QcSeekFlight
