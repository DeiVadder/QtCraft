// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is an armour
    pattern (decision E-235): the item icons of helmet, chestplate, leggings and boots, and the
    textures armour layers and parts are drawn with on a body (plates, leather, a helmet front
    with an opening, a visor, trim). */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcArmourPatternPainters();
