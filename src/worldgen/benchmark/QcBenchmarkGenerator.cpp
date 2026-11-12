// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcBenchmarkGenerator.h"

#include "worldgen/benchmark/QcBenchmarkWorlds.h"

using namespace Qt::StringLiterals;

namespace {

// The plan of the prepared world `name`; the bare ground with a warning for an unknown one.
QcBenchmarkPlan planOf(const QcContentRegistry &content, const QString &name)
{
    if (std::optional<QcBenchmarkPlan> prepared = QcBenchmarkWorlds::plan(name, content)) {
        return *std::move(prepared);
    }
    QcBenchmarkPlan bare;
    bare.groundColumn = QcBenchmarkWorlds::groundColumn(content);
    bare.spawn = {0, bare.groundTop() + 1, 0};
    bare.warnings.append(u"benchmark world: no prepared world '%1' (%2), bare ground"_s.arg(name, QcBenchmarkWorlds::names().join(u", "_s)));
    return bare;
}

} // namespace

QcBenchmarkGenerator::QcBenchmarkGenerator(const QcContentRegistry &content, const QString &name)
    : m_plan(planOf(content, name))
{
    m_warnings = plan().warnings;
}

std::shared_ptr<QcChunk> QcBenchmarkGenerator::generate(QcChunkPos pos) const
{
    const QcBenchmarkPlan &layout = plan();
    auto chunk = std::make_shared<QcChunk>(pos);
    for (int y = 0; y < layout.groundColumn.size(); ++y) {
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int x = 0; x < QcWorld::chunkSize; ++x) {
                chunk->setBlock(x, y, z, layout.groundColumn[y]);
            }
        }
    }
    const auto built = layout.blocksByChunk.constFind(pos);
    if (built != layout.blocksByChunk.cend()) {
        for (const QcPlacedBlock &placed : *built) {
            chunk->setBlock(placed.pos.localX(), placed.pos.y, placed.pos.localZ(), placed.block);
        }
    }
    return chunk;
}
