// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcVec3.h"

#include <optional>

class QcBlockAccess;

/*! \brief Sliding down the side of a block (the honey block, decision E-1301), as the role
    model's HoneyBlock: a body in the air that falls faster than slidingBelow and is pressed into
    the side of such a block (inside its cell, below its top, off its middle) falls at slideSpeed
    instead and gathers no fall. Shared by server and client (QcEntityMotion::step). */
namespace QcWallSlide {

/*! A body slides once it falls faster than this, in m/s (the role model's 0.08 blocks per tick). */
inline constexpr double slidingBelow = -1.6;
/*! The speed it slides down at, in m/s (0.05 blocks per tick). */
inline constexpr double slideSpeed = -1.0;
/*! Falling faster than this (0.13 blocks per tick), its horizontal velocity shrinks with its
    fall. */
inline constexpr double fastBelow = -2.6;

/*! Returns the cell of a block of \a world that the body of \a width with its feet at \a feet
    slides down, if any: one with QcBlockDefinition::slidesDown whose cell the body's box (\a height
    high) reaches into, with the feet below the top of its collision box and the body's middle
    beside it, not above it. */
[[nodiscard]] std::optional<QcBlockPos> wallBeside(const QcBlockAccess &world, const QcVec3 &feet, double width, double height);
/*! Returns \a velocity of a sliding body: falling at slideSpeed; from a fall faster than fastBelow
    the horizontal part shrinks in the same ratio. */
[[nodiscard]] QcVec3 slid(const QcVec3 &velocity);

} // namespace QcWallSlide
