// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcMachineField.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcDayCycle.h"
#include "worldgen/benchmark/QcBenchmarkWorlds.h"
#include "worldgen/benchmark/QcFlyingMachine.h"
#include "worldgen/generators/QcStateResolver.h"

using namespace Qt::StringLiterals;

namespace {

// The lanes lie this far apart from north to south, the first one at `firstLane`.
constexpr int laneSpacing = 6;
constexpr int firstLane = -24;
// Every third lane starts this much further west, so the machines do not fly in one row.
constexpr int stagger = 5;

// The blocks of `parts` placed from `origin`, their states looked up in `states`.
QList<QcPlacedBlock> placed(const QList<QcFlyingMachine::Part> &parts, QcBlockPos origin, QcStateResolver &states)
{
    QList<QcPlacedBlock> blocks;
    for (const QcFlyingMachine::Part &part : parts) {
        const QcBlockPos at = origin.offset(part.offset.x, part.offset.y, part.offset.z);
        blocks.append({at, states.state(u"qtcraft:"_s + QLatin1StringView(part.state))});
    }
    return blocks;
}

} // namespace

namespace QcMachineField {

QList<QcBlockPos> machineOrigins(int groundTop)
{
    QList<QcBlockPos> origins;
    for (int lane = 0; lane < machineCount; ++lane) {
        const int height = groundTop + flightHeight + (lane % 2) * 5;
        origins.append({-(lane % 3) * stagger, height, firstLane + lane * laneSpacing});
    }
    return origins;
}

QcBenchmarkPlan plan(const QcContentRegistry &content)
{
    QcStateResolver states(content, u"benchmark world machines"_s, u"left out"_s);
    QcBenchmarkPlan field;
    field.groundColumn = QcBenchmarkWorlds::groundColumn(content);
    field.spawn = {0, field.groundTop() + 1, 0};
    const QList<QcBlockPos> origins = machineOrigins(field.groundTop());
    for (const QcBlockPos &origin : origins) {
        field.putAll(placed(QcFlyingMachine::starter(), origin, states));
        field.putAll(placed(QcFlyingMachine::parts(), origin, states));
    }

    // Night until a camera flight sets the day, which starts the machines.
    field.setup.timeOfDay = QcDayCycle::midnightTime;
    field.setup.daylightCycle = false;
    field.setup.weatherCycle = false;
    field.setup.mobSpawning = false;
    field.warnings.append(states.warnings());
    return field;
}

} // namespace QcMachineField
