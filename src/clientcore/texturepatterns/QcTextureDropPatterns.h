// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a pattern
    of creature drops and small things (decision E-1456): a ball, an eye, a heap of powder, a
    chip of stone and a torn strip, item icons with a darker outline. */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcDropPatternPainters();
