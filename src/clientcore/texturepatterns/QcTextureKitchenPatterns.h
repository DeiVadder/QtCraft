// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a kitchen
    pattern (decisions E-772 to E-774, E-1366): the cake's top, side and icon, the campfire's
    icon, the lily pad and the chorus fruits. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcKitchenPatternPainters();
