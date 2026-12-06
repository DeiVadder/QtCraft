// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/structures/QcStructurePlacement.h"

#include "common/gameplay/QcHanging.h"
#include "common/physics/QcPhysics.h"
#include "worldgen/structures/QcStateRotation.h"

#include <algorithm>
#include <array>

QcStructurePlacement::QcStructurePlacement(std::shared_ptr<const QcStructure> structure, QcBlockPos origin, int turns,
                                           const QcContentRegistry &content)
    : m_structure(std::move(structure))
    , m_origin(origin)
    , m_turns(((turns % 4) + 4) % 4)
{
    Q_ASSERT(m_structure);
    m_palette.reserve(m_structure->palette().size());
    for (const QcBlockId state : m_structure->palette()) {
        m_palette.append(QcStateRotation::turned(content, state, m_turns));
    }
}

QcStructureDefinition::Hanging QcStructurePlacement::toWorld(QcStructureDefinition::Hanging local) const
{
    // Turned like the stands' yaw: north, east, south, west per quarter turn.
    static constexpr std::array<QcBlockFace, 4> clockwise = {QcBlockFace::North, QcBlockFace::East, QcBlockFace::South, QcBlockFace::West};
    if (QcHanging::isWallFace(local.face)) {
        const auto index = std::ranges::find(clockwise, local.face) - clockwise.begin();
        local.face = clockwise.at(static_cast<std::size_t>((index + turns()) % 4));
    } else if (!local.map) {
        // Clockwise as seen from above is the other way round as seen from below.
        const int eighths = 2 * turns() * (local.face == QcBlockFace::Up ? 1 : -1);
        local.rotation = ((local.rotation + eighths) % QcHanging::rotations + QcHanging::rotations) % QcHanging::rotations;
    }
    local.at = toWorld(local.at);
    return local;
}

bool QcStructurePlacement::overlaps(QcChunkPos chunk) const
{
    const int chunkX = chunk.x * QcWorld::chunkSize;
    const int chunkZ = chunk.z * QcWorld::chunkSize;
    return origin().x < chunkX + QcWorld::chunkSize && origin().x + sizeX() > chunkX && origin().z < chunkZ + QcWorld::chunkSize
           && origin().z + sizeZ() > chunkZ;
}

QcBlockPos QcStructurePlacement::toWorld(QcBlockPos local) const
{
    const int sx = structure().sizeX();
    const int sz = structure().sizeZ();
    int x = local.x;
    int z = local.z;
    switch (turns()) {
    case 1:
        x = sz - 1 - local.z;
        z = local.x;
        break;
    case 2:
        x = sx - 1 - local.x;
        z = sz - 1 - local.z;
        break;
    case 3:
        x = local.z;
        z = sx - 1 - local.x;
        break;
    default:
        break;
    }
    return {origin().x + x, origin().y + local.y, origin().z + z};
}

QcVec3 QcStructurePlacement::toWorld(const QcVec3 &local) const
{
    const double sx = structure().sizeX();
    const double sz = structure().sizeZ();
    double x = local.x;
    double z = local.z;
    switch (turns()) {
    case 1:
        x = sz - local.z;
        z = local.x;
        break;
    case 2:
        x = sx - local.x;
        z = sz - local.z;
        break;
    case 3:
        x = local.z;
        z = sx - local.x;
        break;
    default:
        break;
    }
    return {origin().x + x, origin().y + local.y, origin().z + z};
}

std::optional<QcBlockId> QcStructurePlacement::worldBlock(QcBlockPos local) const
{
    if (!structure().contains(local.x, local.y, local.z)) {
        return std::nullopt;
    }

    const qint16 index = structure().paletteIndex(local.x, local.y, local.z);
    if (index < 0) {
        return std::nullopt;
    }
    return m_palette[index];
}

std::pair<int, int> QcStructurePlacement::localColumn(int offsetX, int offsetZ) const
{
    const int sx = structure().sizeX();
    const int sz = structure().sizeZ();
    switch (turns()) {
    case 1:
        return {offsetZ, sz - 1 - offsetX};
    case 2:
        return {sx - 1 - offsetX, sz - 1 - offsetZ};
    case 3:
        return {sx - 1 - offsetZ, offsetX};
    default:
        return {offsetX, offsetZ};
    }
}

void QcStructurePlacement::writeColumn(QcChunk &chunk, int worldX, int worldZ) const
{
    const auto [lx, lz] = localColumn(worldX - origin().x, worldZ - origin().z);
    const int lowY = std::max(0, -origin().y);
    const int highY = std::min(structure().sizeY(), QcWorld::worldHeight - origin().y);
    for (int y = lowY; y < highY; ++y) {
        const qint16 index = structure().paletteIndex(lx, y, lz);
        if (index >= 0) {
            chunk.setBlock(worldX - chunk.pos().x * QcWorld::chunkSize, origin().y + y, worldZ - chunk.pos().z * QcWorld::chunkSize,
                           m_palette[index]);
        }
    }
}

QList<QcWorldLabel> QcStructurePlacement::labelsIn(QcChunkPos pos) const
{
    QList<QcWorldLabel> labels;
    if (!overlaps(pos)) {
        return labels;
    }
    for (const QcStructure::Label &label : structure().labels) {
        const QcVec3 at = toWorld(label.at);
        if (QcPhysics::blockContaining(at).chunk() == pos) {
            labels.append({at, label.text, label.detail, label.heading});
        }
    }
    return labels;
}

QcChunkFurnishing QcStructurePlacement::furnishingIn(QcChunkPos pos, quint64 lootSeed) const
{
    QcChunkFurnishing furnishing;
    for (const QcStructureDefinition::Loot &loot : structure().loot) {
        if (const QcBlockPos at = toWorld(loot.at); at.chunk() == pos) {
            furnishing.chests.append({at, loot.table, QcChunkFurnishing::chestSeed(lootSeed, at)});
        }
    }
    for (const QcStructureDefinition::Spawner &spawner : structure().spawners) {
        if (const QcBlockPos at = toWorld(spawner.at); at.chunk() == pos) {
            furnishing.spawners.append({at, spawner.mob, spawner.confined});
        }
    }
    for (const QcStructureDefinition::Cart &cart : structure().minecarts) {
        if (const QcBlockPos at = toWorld(cart.at); at.chunk() == pos) {
            furnishing.carts.append({at, cart.item, {}, 0});
        }
    }
    return furnishing;
}

void QcStructurePlacement::writeInto(QcChunk &chunk) const
{
    const int chunkX = chunk.pos().x * QcWorld::chunkSize;
    const int chunkZ = chunk.pos().z * QcWorld::chunkSize;
    for (int wz = std::max(chunkZ, origin().z); wz < std::min(chunkZ + QcWorld::chunkSize, origin().z + sizeZ()); ++wz) {
        for (int wx = std::max(chunkX, origin().x); wx < std::min(chunkX + QcWorld::chunkSize, origin().x + sizeX()); ++wx) {
            writeColumn(chunk, wx, wz);
        }
    }
}
