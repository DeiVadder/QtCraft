// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/vegetation/QcTreeShape.h"

class QcTreeLayout;

/*! \brief The azalea tree (decision E-1496), as the role model's: a trunk that bends one or two
    blocks to one side at its top (the bending trunk) under a loose blob of leaves, one in four of
    them flowering (the random spread foliage). */
namespace QcAzaleaCrown {

/*! The farthest the tree reaches sideways from its base: the bend and the blob around it. */
inline constexpr int reach = 5;
/*! Attempts to place a leaf around each trunk block that carries leaves (the role model's 50). */
inline constexpr int leafAttempts = 50;
/*! The lowest trunk block that carries leaves, counted from the base (the role model's 3). */
inline constexpr int firstLeafHeight = 3;

/*! Builds the trunk of \a params, \a trunkHeight tall from \a base, and its leaves into
    \a layout; \a seed decides the side it bends to, how far, and where the leaves go. */
void build(const QcTreeShape::Params &params, QcBlockPos base, int trunkHeight, quint64 seed, QcTreeLayout &layout);

} // namespace QcAzaleaCrown
