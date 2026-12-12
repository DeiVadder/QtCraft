// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/benchmark/QcBenchmarkPlan.h"

qsizetype QcBenchmarkPlan::blockCount() const
{
    qsizetype count = 0;
    for (const QList<QcPlacedBlock> &blocks : blocksByChunk) {
        count += blocks.size();
    }
    return count;
}
