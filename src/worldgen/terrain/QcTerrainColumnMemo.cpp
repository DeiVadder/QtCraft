// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcTerrainColumnMemo.h"

#include "common/core/QcIntMath.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

QcTerrainColumnMemo::QcTerrainColumnMemo(const QcTerrainGenerator &terrain)
    : m_terrain(terrain)
{
}

const QcTerrainColumn &QcTerrainColumnMemo::column(int x, int z)
{
    const qint64 key = qcXzKey(x, z);
    auto it = m_columns.find(key);
    if (it == m_columns.end()) {
        it = m_columns.insert(key, m_terrain.column(x, z));
    }
    return *it;
}

bool QcTerrainColumnMemo::isCave(QcBlockPos pos)
{
    return m_terrain.isCave(pos.x, pos.y, pos.z, column(pos.x, pos.z));
}
