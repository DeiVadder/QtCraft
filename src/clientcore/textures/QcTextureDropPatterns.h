// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

/*! Returns the painter of \a pattern, a pattern of creature drops and small things (decision
    E-1456): a ball, an eye, a heap of powder, a chip of stone and a torn strip, item icons with a
    darker outline; nullptr for the patterns other painters draw. */
[[nodiscard]] QcTexturePaint::Painter qcDropPatternPainter(QcTextureSpec::Pattern pattern);
