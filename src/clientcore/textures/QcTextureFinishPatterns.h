// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureRelief.h"

#include <span>

/*! Returns the relief patterns of soft and worked surfaces since 1.1.0 (decision E-1577): wax
    (candles), a leaf with veins (the big dripleaf) and brushed metal (the lightning rod). */
[[nodiscard]] std::span<const QcTextureRelief::Entry> qcFinishSurfaces();
