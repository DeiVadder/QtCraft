// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "worldgen/benchmark/QcBenchmarkPlan.h"

#include <QList>

class QcContentRegistry;

/*! \brief The prepared world "machines" (decision E-1333): slime and honey flying machines
    (QcFlyingMachine) in lanes high above flat ground, for the cost of signals, moving blocks and
    the meshing of the sections they cross.

    Each machine waits behind its starter until the world turns from night to day: the world starts
    at midnight without a daylight cycle, and a camera flight that sets the day (its time of day)
    sets every machine off at once; they then fly east, one block each 6 ticks, as long as the
    chunks ahead are loaded. */
namespace QcMachineField {

/*! The machines of the field. */
inline constexpr int machineCount = 8;
/*! The lowest machines fly this far above the ground's top; every other lane flies 5 higher. */
inline constexpr int flightHeight = 16;

/*! Returns the rear piston of every machine, the origin of its parts (QcFlyingMachine), on the
    ground whose top is at \a groundTop. */
[[nodiscard]] QList<QcBlockPos> machineOrigins(int groundTop);
/*! Returns the field with its machines and their starters, built from \a content. */
[[nodiscard]] QcBenchmarkPlan plan(const QcContentRegistry &content);

} // namespace QcMachineField
