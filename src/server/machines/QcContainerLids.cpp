// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcContainerLids.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcChunk.h"
#include "server/core/QcServerWorld.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace QcContainerLids {

bool hasLid(const QcContentRegistry &content, QcBlockId block)
{
    return content.isValidBlock(block) && content.block(block).containerSlots > 0 && content.block(block).property(u"lid"_s) != nullptr;
}

QcBlockId withLid(const QcContentRegistry &content, QcBlockId block, bool open)
{
    return hasLid(content, block) ? content.withProperty(block, u"lid"_s, open ? u"open"_s : u"closed"_s) : block;
}

void closeAll(QcServerWorld &world, const QcContentRegistry &content, QcChunkPos chunk)
{
    const std::shared_ptr<const QcChunk> loaded = world.chunk(chunk);
    if (!loaded) {
        return;
    }

    const auto isOpen = [&content](QcBlockId block) { return hasLid(content, block) && content.property(block, u"lid"_s) == u"open"_s; };
    QList<QcBlockPos> open;
    for (int index = 0; index < QcWorld::sectionCount; ++index) {
        const QcChunkSection &section = loaded->section(index);
        // Most sections hold no open lid at all: their palette says so without a look at the cells.
        if (std::ranges::none_of(section.palette(), isOpen)) {
            continue;
        }
        const QcBlockPos corner{chunk.x * QcWorld::chunkSize, index * QcWorld::sectionHeight, chunk.z * QcWorld::chunkSize};
        section.forEachCell(corner, isOpen, [&open](QcBlockPos pos) { open.append(pos); });
    }

    // Set after the scan: setting a block may replace the chunk's sections.
    for (const QcBlockPos &pos : open) {
        const QcBlockId block = world.blockAt(pos).value_or(qcAirBlockId);
        // A lid is no part of a circuit: no neighbour hears of it.
        world.setBlock(pos, withLid(content, block, false));
    }
}

} // namespace QcContainerLids
