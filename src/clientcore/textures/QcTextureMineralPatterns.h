// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureRelief.h"

#include <span>

/*! Returns the relief patterns of the stones, crystals and soils since 1.1.0 (decisions E-1577,
    E-1579): crystal facets (amethyst), cobbles (cobbled deepslate), ore in slate (the deepslate
    ores), grained, porous and crystalline stone (granite, tuff, calcite), slate cut across its
    layers (deepslate top) and soil with roots (rooted dirt). */
[[nodiscard]] std::span<const QcTextureRelief::Entry> qcMineralSurfaces();
