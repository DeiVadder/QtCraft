// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcVec3.h"
#include "common/physics/QcPhysics.h"

#include <optional>

class QcBlockAccess;
class QRandomGenerator;
struct QcLeapDefinition;

/*! \brief The far leap of a goat (QcLeapDefinition, decision E-1506), as the role model's
    LongJumpToRandomPos: a place to stand within reach and the velocity of a free ballistic arc
    there. */
namespace QcGoatLeap {

/*! Places it tries for one leap before it gives up until its next pause. */
inline constexpr int tries = 20;
/*! The highest point of the arc lies this many metres above the higher of start and landing. */
inline constexpr double apexAbove = 1.0;
/*! Points along the arc checked to be clear of blocks. */
inline constexpr int arcSamples = 8;

/*! Returns whether a body of \a size can stand with its feet at \a feet in \a world: clear of
    blocks and on top of a block that carries it (cells not loaded count as blocked). */
[[nodiscard]] bool standsAt(const QcBlockAccess &world, const QcVec3 &feet, QcPhysics::BodySize size);
/*! Returns the start velocity of an arc under gravity from \a from to \a to whose apex lies
    apexAbove over the higher of both. */
[[nodiscard]] QcVec3 arcVelocity(const QcVec3 &from, const QcVec3 &to);
/*! Returns whether a body of \a size flying from \a from with \a velocity under gravity stays
    clear of the blocks of \a world until it is above \a to. */
[[nodiscard]] bool arcClear(const QcBlockAccess &world, const QcVec3 &from, const QcVec3 &velocity, const QcVec3 &to,
                            QcPhysics::BodySize size);
/*! Returns the start velocity of a leap of \a leap for a body of \a size standing at \a feet in
    \a world, with places drawn from \a random; nothing when none of tries places can be reached
    along a free arc. */
[[nodiscard]] std::optional<QcVec3> find(const QcBlockAccess &world, const QcVec3 &feet, QcPhysics::BodySize size,
                                         const QcLeapDefinition &leap, QRandomGenerator &random);

} // namespace QcGoatLeap
