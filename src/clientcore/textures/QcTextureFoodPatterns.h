// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

/*! Returns the painter of \a pattern, a food pattern (decision E-1455): a cut of meat, a chop, a
    drumstick, a fish, a tuber and an egg, item icons with a darker outline; nullptr for the
    patterns other painters draw. */
[[nodiscard]] QcTexturePaint::Painter qcFoodPatternPainter(QcTextureSpec::Pattern pattern);
