// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/core/QcServer.h"

namespace QcTestUtil {

// A flat stage around `feet` in the world of `server`: `floor` under every cell within `radius`
// (a square), air from the feet `height` cells up.
inline void clearStage(QcServer &server, QcBlockPos feet, int radius, int height, QcBlockId floor)
{
    for (int dx = -radius; dx <= radius; ++dx) {
        for (int dz = -radius; dz <= radius; ++dz) {
            server.world().setBlock(feet.offset(dx, -1, dz), floor);
            for (int dy = 0; dy <= height; ++dy) {
                server.world().setBlock(feet.offset(dx, dy, dz), qcAirBlockId);
            }
        }
    }
}

} // namespace QcTestUtil
