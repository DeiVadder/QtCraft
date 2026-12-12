// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/world/QcVegetationTable.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcWeightedChoice.h"

#include <algorithm>

QcVegetationTable::Resolved QcVegetationTable::resolve(const QcContentRegistry &content, const QcVegetationLayer &layer)
{
    Resolved resolved;
    for (const QcWeightedBlockName &plant : layer.plants) {
        const std::optional<QcBlockId> block = content.blockId(plant.block);
        if (!block) {
            resolved.unknown.append(plant.block);
            continue;
        }
        const QcBlockDefinition &definition = content.block(*block);
        if (definition.solid || definition.liquid) {
            resolved.notPlants.append(plant.block);
            continue;
        }

        Plant entry{*block, plant.weight, {}, {}};
        if (plant.randomState) {
            const QcBlockStateTable &table = content.stateTable();
            const quint32 type = content.state(*block).type;
            for (int state = 0; state < table.stateCount(type); ++state) {
                entry.states.append(table.firstState(type) + static_cast<quint32>(state));
            }
        }
        for (const QString &ground : definition.groundBlocks) {
            if (const std::optional<QcBlockId> id = content.blockId(ground)) {
                entry.ground.insert(*id);
            }
        }
        resolved.table.m_plants.append(entry);
        resolved.table.m_totalWeight += plant.weight;
    }
    return resolved;
}

const QcVegetationTable::Plant &QcVegetationTable::pick(double random) const
{
    const int left = std::clamp(static_cast<int>(random * m_totalWeight), 0, m_totalWeight - 1);
    const auto chosen = qcWeightedFind(m_plants, left, &Plant::weight);
    return chosen != m_plants.end() ? *chosen : m_plants.constLast();
}

QcBlockId QcVegetationTable::Plant::stateFor(double random) const
{
    if (states.isEmpty()) {
        return block;
    }
    const auto index = std::clamp(static_cast<qsizetype>(random * static_cast<double>(states.size())), qsizetype{0}, states.size() - 1);
    return states[index];
}
