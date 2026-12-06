// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureRelief.h"

#include <span>

/*! Returns the relief patterns of soft, worked and glowing surfaces since 1.1.0 (decisions
    E-1577, E-1579): wax (candles), a leaf with veins (the big dripleaf), brushed metal (the
    lightning rod), a soft flame (candle flame), a glowing rod (end rod), amber with bubbles
    (honey block) and a speckled shell (the shade dragon's egg). */
[[nodiscard]] std::span<const QcTextureRelief::Entry> qcFinishSurfaces();
