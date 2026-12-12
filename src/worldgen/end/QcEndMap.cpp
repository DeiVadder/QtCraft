// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndMap.h"

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/end/QcEndGenerator.h"

#include <QHash>

#include <algorithm>

namespace QcEndMap {

std::optional<QcBiomeMap> sample(const QcEndGenerator &generator, const QcContentRegistry &content, QcBiomeMap::Area area,
                                 const QcBiomeMap::Cancelled &cancelled)
{
    QHash<QString, int> indices;
    const QList<QcBiomeDefinition> &biomes = content.worldgen().biomes();
    for (qsizetype i = 0; i < biomes.size(); ++i) {
        indices.insert(biomes.at(i).name, static_cast<int>(i));
    }
    // One field of the outer islands for every cell of the map: each cell shows its north-west column.
    const int last = std::max(0, area.cells() - 1);
    const QcEndIslandField field = generator.islands().fieldFor({area.blockX(0), area.blockZ(0), area.blockX(last), area.blockZ(last)});
    const auto cellOf = [&](int x, int z) {
        const std::optional<QcEndColumn> column = generator.islands().columnAt(field, x, z);
        if (!column) {
            return QcBiomeMap::Cell{-1, 0, QcBiomeMap::Water::Void, false};
        }
        // The same name QcEndGenerator::biomeAt() gives.
        const QString biome = QcEndGenerator::biomeName(QcEndIslands::biomeAt(field, x, z));
        return QcBiomeMap::Cell{indices.value(biome, -1), column->top, QcBiomeMap::Water::Land, false};
    };
    return QcBiomeMap::sampleWith(area, cellOf, cancelled);
}

} // namespace QcEndMap
