// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a pattern
    of bows and arrows (decision E-425): the bow, the arrow and the feather icons. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcRangedPatternPainters();
