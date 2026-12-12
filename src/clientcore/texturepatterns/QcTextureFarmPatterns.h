// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a farming
    pattern (decision E-289): crop plants, reeds (decision E-850), stems, farmland, pumpkin and
    melon faces and the food icons. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcFarmPatternPainters();
