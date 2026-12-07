// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTexturePaint.h"

#include <span>

/*! Returns the painters of its patterns by pattern (the first entry counts); each is a Signal
    Dust pattern (decision E-333): the wire's grains, the lever icon, the repeater's slab and
    the piston's side and the rest of the circuit parts, rails and the minecart (decision
    E-382). */
[[nodiscard]] std::span<const QcTexturePaint::PatternPainter> qcSignalPatternPainters();
