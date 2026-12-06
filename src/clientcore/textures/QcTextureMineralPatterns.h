// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/textures/QcTextureRelief.h"

#include <span>

/*! Returns the relief patterns of the stones and crystals since 1.1.0 (decision E-1577): crystal
    facets (amethyst), cobbles (cobbled deepslate), ore in slate (the deepslate ores) and a stone
    of crystal grains (calcite, granite, tuff). */
[[nodiscard]] std::span<const QcTextureRelief::Entry> qcMineralSurfaces();
