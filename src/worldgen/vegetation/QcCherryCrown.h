// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/vegetation/QcTreeShape.h"

class QcTreeLayout;

/*! \brief The cherry tree (decision E-1490), as the role model's cherry trunk and foliage
    placers: a trunk that splits into one to three branches bending up and out, each under a
    wide, flat crown with leaves hanging from its lower rims. */
namespace QcCherryCrown {

/*! The farthest the tree reaches sideways from its trunk: a branch of up to five blocks and a
    crown of three around its end. */
inline constexpr int reach = 8;

/*! Builds the trunk, the branches and the crowns of the cherry tree with \a params on \a base,
    \a treeHeight the height the role model draws (7 or 8), into \a layout; \a seed decides the
    branches and the holes and hanging leaves of the crowns. */
void build(const QcTreeShape::Params &params, QcBlockPos base, int treeHeight, quint64 seed, QcTreeLayout &layout);

} // namespace QcCherryCrown
