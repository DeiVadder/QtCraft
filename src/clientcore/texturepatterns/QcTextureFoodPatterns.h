// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a food
    pattern (decision E-1455): a cut of meat, a chop, a drumstick, a fish, a tuber and an egg,
    item icons with a darker outline. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcFoodPatternPainters();
