// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is an item
    frame or painting pattern (decision E-791): the frame's icon and the painting motifs, each
    drawn over its whole canvas of QcTextureSpec::tilesWide x tilesHigh blocks. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcPaintingPatternPainters();
