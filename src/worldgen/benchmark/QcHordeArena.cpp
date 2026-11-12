// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcHordeArena.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcDayCycle.h"
#include "worldgen/benchmark/QcBenchmarkWorlds.h"
#include "worldgen/generators/QcStateResolver.h"

using namespace Qt::StringLiterals;

namespace {

// The walls' height above the ground.
constexpr int wallHeight = 3;
// Glowstone every this many blocks in the floor and along the wall tops.
constexpr int lightSpacing = 8;
// The zombies stand on a grid with this spacing inside the arena.
constexpr int zombieSpacing = 2;

// The walls around the inside on the ground `ground`, with glowstone along their top.
QList<QcPlacedBlock> walls(int ground, QcBlockId wall, QcBlockId light)
{
    using QcHordeArena::inside;
    QList<QcPlacedBlock> blocks;
    for (int x = inside.minX - 1; x <= inside.maxX + 1; ++x) {
        for (int z = inside.minZ - 1; z <= inside.maxZ + 1; ++z) {
            if (inside.contains(x, z)) {
                continue;
            }
            for (int y = ground + 1; y <= ground + wallHeight; ++y) {
                const bool lit = y == ground + wallHeight && (x + z) % lightSpacing == 0;
                blocks.append({{x, y, z}, lit ? light : wall});
            }
        }
    }
    return blocks;
}

// Glowstone set into the floor `ground` on a grid, so the middle of the crowd is lit at night.
QList<QcPlacedBlock> floorLights(int ground, QcBlockId light)
{
    using QcHordeArena::inside;
    QList<QcPlacedBlock> blocks;
    for (int x = inside.minX + lightSpacing / 2; x <= inside.maxX; x += lightSpacing) {
        for (int z = inside.minZ + lightSpacing / 2; z <= inside.maxZ; z += lightSpacing) {
            blocks.append({{x, ground, z}, light});
        }
    }
    return blocks;
}

// The zombies on a grid inside the arena, each a little off its grid point (the same in every
// world), so the crowd does not stand in rows.
QList<QcWorldSetup::Mob> zombieCrowd(int ground)
{
    using QcHordeArena::inside;
    QList<QcWorldSetup::Mob> mobs;
    for (int z = inside.minZ + 1; z <= inside.maxZ && mobs.size() < QcHordeArena::zombies; z += zombieSpacing) {
        for (int x = inside.minX + 1; x <= inside.maxX && mobs.size() < QcHordeArena::zombies; x += zombieSpacing) {
            const auto index = static_cast<int>(mobs.size());
            const double dx = ((index * 37) % 9 - 4) * 0.1;
            const double dz = ((index * 53) % 9 - 4) * 0.1;
            QcWorldSetup::Mob mob;
            mob.mob = u"qtcraft:zombie"_s;
            mob.at = {x + 0.5 + dx, ground + 1.0, z + 0.5 + dz};
            mobs.append(mob);
        }
    }
    return mobs;
}

} // namespace

namespace QcHordeArena {

QcBenchmarkPlan plan(const QcContentRegistry &content)
{
    QcStateResolver states(content, u"benchmark world horde"_s, u"left out"_s);
    QcBenchmarkPlan arena;
    arena.groundColumn = QcBenchmarkWorlds::groundColumn(content);
    arena.spawn = {0, arena.groundTop() + 1, 0};
    const QcBlockId light = states.state(u"qtcraft:glowstone"_s);
    arena.putAll(walls(arena.groundTop(), states.state(u"qtcraft:stone_bricks"_s), light));
    arena.putAll(floorLights(arena.groundTop(), light));

    // Midnight for good: zombies burn in daylight.
    arena.setup.timeOfDay = QcDayCycle::midnightTime;
    arena.setup.daylightCycle = false;
    arena.setup.weatherCycle = false;
    arena.setup.mobSpawning = false;
    arena.setup.mobs = zombieCrowd(arena.groundTop());
    if (!content.mobKind(u"qtcraft:zombie"_s)) {
        arena.warnings.append(u"benchmark world horde: unknown creature 'qtcraft:zombie', no horde"_s);
        arena.setup.mobs.clear();
    }
    arena.warnings.append(states.warnings());
    return arena;
}

} // namespace QcHordeArena
