// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/end/QcEndStation.h"

using namespace Qt::StringLiterals;

QcEndStation::QcEndStation(const QcContentRegistry &content, QcBlockPos arrival)
{
    const QcStructureDefinition *definition = content.worldgen().structure(QString::fromLatin1(structure));
    if (definition == nullptr) {
        m_warnings.append(u"The end station names the unknown structure %1"_s.arg(QString::fromLatin1(structure)));
        return;
    }
    QcStructure::Loaded loaded = QcStructure::fromDefinition(*definition, content);
    m_warnings.append(QcStructure::warningsOf(loaded));
    if (!loaded) {
        return;
    }
    auto station = std::make_shared<const QcStructure>(std::move(*loaded));
    // Its ground layer lies at the height of the platform, one below the travellers' feet.
    const QcBlockPos origin{arrival.x - station->sizeX() / 2, arrival.y - 1 - station->groundLayer, arrival.z - station->sizeZ() / 2};
    m_placement.emplace(std::move(station), origin, 0, content);
}

void QcEndStation::build(QcChunk &chunk) const
{
    if (placement() && placement()->overlaps(chunk.pos())) {
        placement()->writeInto(chunk);
    }
}

QList<QcWorldLabel> QcEndStation::labelsIn(QcChunkPos pos) const
{
    return placement() ? placement()->labelsIn(pos) : QList<QcWorldLabel>();
}
