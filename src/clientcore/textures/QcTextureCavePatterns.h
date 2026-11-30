// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

/*! Returns the painter of \a pattern, a pattern of the dripstone caves (decision E-1516): the
    blocks of a spike of pointed dripstone on a transparent background, its column of the canvas
    the thickness (tip, frustum, middle, base) and its row the direction (down, up); nullptr for
    the patterns other painters draw. */
[[nodiscard]] QcTexturePaint::Painter qcCavePatternPainter(QcTextureSpec::Pattern pattern);
