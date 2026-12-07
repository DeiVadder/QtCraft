// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a pattern
    added with the storage blocks, crafted items and small plants (nuggets, bars, books, food,
    webs, raw metal, chains …). */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcCraftPatternPainters();

/*! Returns whether \a pattern keeps partial transparency like glass. */
bool qcCraftPatternIsTranslucent(QcTextureSpec::Pattern pattern);
