// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a coat
    pattern of creatures (decision E-880): large smooth-edged patches like a Holstein cow's. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcCoatPatternPainters();
