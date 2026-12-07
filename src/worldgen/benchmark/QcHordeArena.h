// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcXzRect.h"
#include "worldgen/benchmark/QcBenchmarkPlan.h"

class QcContentRegistry;

/*! \brief The prepared world "horde" (decision E-1332): 1000 zombies in a walled arena on flat
    ground, for the cost of many creatures on the server and in the renderer.

    The arena is 64 by 64 blocks around the origin with walls three blocks high (zombies climb one)
    and glowstone set into the floor and the wall tops, so the crowd can be seen. The world stays
    at midnight without a daylight cycle, so the zombies never burn; the setup's creatures are
    persistent, so none despawns, and no creature spawns of its own accord. */
namespace QcHordeArena {

/*! The zombies of the arena. */
inline constexpr int zombies = 1000;
/*! The columns inside the arena's walls. */
inline constexpr QcXzRect inside{-32, -32, 31, 31};

/*! Returns the arena with its zombies, built from \a content. */
[[nodiscard]] QcBenchmarkPlan plan(const QcContentRegistry &content);

} // namespace QcHordeArena
