// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/core/QcContactDamage.h"

#include "common/geometry/QcBlockBox.h"
#include "common/geometry/QcXzRect.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerWorld.h"

#include <algorithm>
#include <cmath>

namespace {

using Touch = QcContactDamage::Touch;

Touch touchOf(const std::vector<Touch> &table, QcBlockId id)
{
    return static_cast<std::size_t>(id) < table.size() ? table[static_cast<std::size_t>(id)] : Touch{};
}

// The stronger of both values of two touches.
Touch strongest(const Touch &a, const Touch &b)
{
    return {std::max(a.damage, b.damage), std::max(a.alightTicks, b.alightTicks), a.burnsItems || b.burnsItems, std::max(a.coldDamage, b.coldDamage)};
}

// Highest contact damage and burning in `section` within `local` (coordinates local to the section).
Touch touchInSection(const QcChunkSection &section, const QcBlockBox &local, const std::vector<Touch> &table)
{
    Touch touch;
    for (int x = local.low.x; x <= local.high.x; ++x) {
        for (int y = local.low.y; y <= local.high.y; ++y) {
            for (int z = local.low.z; z <= local.high.z; ++z) {
                touch = strongest(touch, touchOf(table, section.block(x, y, z)));
            }
        }
    }
    return touch;
}

// Highest contact damage and burning in the sections of `chunk` marked in `mask`, within `local`
// (x and z local to the chunk, y in the world).
Touch touchInChunk(const QcChunk &chunk, quint32 mask, const QcBlockBox &local, const std::vector<Touch> &table)
{
    constexpr int height = QcWorld::sectionHeight;
    Touch touch;
    for (int index = local.low.y / height; index <= local.high.y / height; ++index) {
        if ((mask & (1u << index)) == 0) {
            continue;
        }

        QcBlockBox inSection = local;
        inSection.low.y = std::max(local.low.y, index * height) - index * height;
        inSection.high.y = std::min(local.high.y, index * height + height - 1) - index * height;
        touch = strongest(touch, touchInSection(chunk.section(index), inSection, table));
    }
    return touch;
}

} // namespace

QcContactDamage::QcContactDamage(const QcContentRegistry &content)
    : m_touch(static_cast<std::size_t>(content.stateCount()))
{
    for (std::size_t id = 0; id < m_touch.size(); ++id) {
        const QcBlockDefinition &block = content.block(static_cast<QcBlockId>(id));
        m_touch[id] = {block.contactDamage, static_cast<int>(std::lround(block.fire.setsAlightSeconds * QcPhysics::tickRate)),
                       block.contactDamage > 0.0 && block.burnsItems, block.contactFire ? 0.0 : block.contactDamage};
    }
}

bool QcContactDamage::isPossibleIn(const QcServerWorld &world) const
{
    return !world.marks().isEmpty(QcBlockTrait::ContactDamage);
}

double QcContactDamage::in(const QcServerWorld &world, const QcAabb &box) const
{
    return touching(world, box).damage;
}

QcContactDamage::Touch QcContactDamage::touching(const QcServerWorld &world, const QcAabb &box) const
{
    constexpr double inset = 1e-3;
    constexpr int size = QcWorld::chunkSize;

    QcBlockBox bounds;
    bounds.low.x = static_cast<int>(std::floor(box.min.x + inset));
    bounds.high.x = static_cast<int>(std::floor(box.max.x - inset));
    bounds.low.z = static_cast<int>(std::floor(box.min.z + inset));
    bounds.high.z = static_cast<int>(std::floor(box.max.z - inset));

    // Outside the world height there is only air, which does no damage.
    bounds.low.y = std::max(static_cast<int>(std::floor(box.min.y + inset)), 0);
    bounds.high.y = std::min(static_cast<int>(std::floor(box.max.y - inset)), QcWorld::worldHeight - 1);
    if (!isPossibleIn(world) || bounds.low.x > bounds.high.x || bounds.low.y > bounds.high.y || bounds.low.z > bounds.high.z) {
        return {};
    }

    Touch touch;
    const QcXzRect chunks = bounds.columns().regions(size);
    for (int chunkX = chunks.minX; chunkX <= chunks.maxX; ++chunkX) {
        for (int chunkZ = chunks.minZ; chunkZ <= chunks.maxZ; ++chunkZ) {
            const QcChunkPos pos{chunkX, chunkZ};
            const quint32 sections = world.marks().sectionsOf(pos, QcBlockTrait::ContactDamage);
            if (sections == 0) {
                continue;
            }

            QcBlockBox local = bounds;
            local.low.x = std::max(bounds.low.x, chunkX * size) - chunkX * size;
            local.high.x = std::min(bounds.high.x, chunkX * size + size - 1) - chunkX * size;
            local.low.z = std::max(bounds.low.z, chunkZ * size) - chunkZ * size;
            local.high.z = std::min(bounds.high.z, chunkZ * size + size - 1) - chunkZ * size;
            touch = strongest(touch, touchInChunk(*world.chunk(pos), sections, local, m_touch));
        }
    }
    return touch;
}
