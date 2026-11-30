// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/caves/QcDripstoneCanvas.h"
#include "worldgen/caves/QcFeatureRandom.h"

/*! \brief Pointed dripstone on the rock of a cave (decision E-1518, \c {PointedDripstoneFeature}
    of the role model): a spike of one or two blocks under a ceiling or on a floor, with a small
    patch of the block of dripstone in the rock it grows from. */
namespace QcDripstonePatch {

/*! Grows a spike at the open local cell \a origin of \a canvas with draws of \a random, where
    rock lies above or below it. Returns whether it placed one. */
bool place(QcDripstoneCanvas &canvas, QcBlockPos origin, QcFeatureRandom &random);

} // namespace QcDripstonePatch
