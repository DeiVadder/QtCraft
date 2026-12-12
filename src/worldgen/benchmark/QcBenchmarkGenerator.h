// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/benchmark/QcBenchmarkPlan.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <QString>

#include <memory>

/*! \brief World generator of the prepared benchmark worlds (generator type "benchmark", decision
    E-1331): the flat ground and the blocks of the QcBenchmarkPlan its options name
    (QcBenchmarkWorlds), and the plan's setup once when the world is created.

    Deterministic, seed ignored. Like the showcase it always builds with the current code: a
    prepared world is a measuring stand, not a world to keep, and a camera flight's frozen
    generator version (decision E-1290) holds for the generated worlds of the other tracks. An
    unknown name gives the bare ground with a warning. */
class QcBenchmarkGenerator : public QcWorldGenerator
{
public:
    /*! Plans the prepared world \a name from \a content (only read while planning). */
    QcBenchmarkGenerator(const QcContentRegistry &content, const QString &name);

    std::shared_ptr<QcChunk> generate(QcChunkPos pos) const override;
    QcBlockPos spawnPoint() const override { return plan().spawn; }
    bool isNaturalGround(QcBlockId block) const override { return block == plan().groundColumn.constLast(); }
    QcWorldSetup setup() const override { return plan().setup; }

    /*! Returns the layout the world is generated from. */
    [[nodiscard]] const QcBenchmarkPlan &plan() const { return m_plan; }

private:
    QcBenchmarkPlan m_plan;
};
