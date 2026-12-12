// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/caves/QcDripstoneCanvas.h"
#include "worldgen/caves/QcFeatureRandom.h"

/*! \brief A dripstone cluster (decision E-1518, \c {DripstoneClusterFeature} of the role model):
    in a patch of a cave, layers of the block of dripstone on the floor and the ceiling with
    stalactites and stalagmites on them, longest in the middle, that meet and merge, and small
    pools of water on the floor.

    The values are those of the role model's \c {dripstone_cluster}, except that the radius is at
    most maxRadius, so a cluster stays inside its chunk. */
namespace QcDripstoneCluster {

/*! Blocks the floor and the ceiling may lie above and below a column
    (\c {floorToCeilingSearchRange}). */
inline constexpr int searchRange = 12;
/*! Smallest and largest radius along each axis of the role model (\c {radius}), and the largest
    here. \qcshared */
inline constexpr int minRadius = 2;
inline constexpr int roleModelMaxRadius = 8;
inline constexpr int maxRadius = 7;

/*! Grows a cluster around the open local cell \a origin of \a canvas with draws of \a random.
    Returns whether \a origin was open. */
bool place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random);

} // namespace QcDripstoneCluster
