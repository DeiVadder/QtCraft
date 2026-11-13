// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

/*! Returns the painter of \a pattern, a kitchen pattern (decisions E-772 to E-774, E-1366): the
    cake's top, side and icon, the campfire's icon, the lily pad and the chorus fruits; nullptr
    for the patterns other painters draw. */
[[nodiscard]] QcTexturePaint::Painter qcKitchenPatternPainter(QcTextureSpec::Pattern pattern);
