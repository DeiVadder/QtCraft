// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "server/core/QcServerWorld.h"

namespace QcTestArena {

// Lays an open arena around `feet`: a floor of `floor` one block below, `radius` blocks to every
// side, and air from `feet` up to `top` blocks above it. The chunks must be loaded.
inline void lay(QcServerWorld &world, QcBlockPos feet, int radius, QcBlockId floor, int top)
{
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dz = -radius; dz <= radius; ++dz) {
            world.setBlock(feet.offset(dx, -1, dz), floor);
            for (int dy = 0; dy <= top; ++dy) {
                world.setBlock(feet.offset(dx, dy, dz), qcAirBlockId);
            }
        }
    }
}

} // namespace QcTestArena
