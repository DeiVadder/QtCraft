// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a pattern
    of the dripstone caves (decision E-1516): the blocks of a spike of pointed dripstone on a
    transparent background, its column of the canvas the thickness (tip, frustum, middle, base)
    and its row the direction (down, up). */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcCavePatternPainters();
