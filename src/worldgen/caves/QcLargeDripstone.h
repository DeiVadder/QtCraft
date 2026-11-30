// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/caves/QcDripstoneCanvas.h"
#include "worldgen/caves/QcFeatureRandom.h"

/*! \brief Large dripstone (decision E-1518, \c {LargeDripstoneFeature} of the role model): a
    column of the block of dripstone hanging from the ceiling of a cave and one standing on its
    floor, round, wide at the rock and thin towards the middle, sometimes bent by a wind.

    The values are those of the role model's \c {large_dripstone}, except that the radius is at
    most maxRadius, so a column stays inside its chunk. */
namespace QcLargeDripstone {

/*! Blocks the floor and the ceiling may lie above and below the origin
    (\c {floorToCeilingSearchRange}). */
inline constexpr int searchRange = 30;
/*! Smallest and largest radius of the role model (\c {columnRadius}), and the largest radius
    here: a column fits into its chunk. \qcshared */
inline constexpr int minRadius = 3;
inline constexpr int roleModelMaxRadius = 19;
inline constexpr int maxRadius = 7;
/*! The radius against the height of the cave (\c {maxColumnRadiusToCaveHeightRatio}). */
inline constexpr double radiusToHeight = 0.33;

/*! Grows the columns of large dripstone around the open local cell \a origin of \a canvas with
    draws of \a random. Returns whether it placed one. */
bool place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random);

} // namespace QcLargeDripstone
