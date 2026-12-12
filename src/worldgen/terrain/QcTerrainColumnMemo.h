// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "worldgen/terrain/QcTerrainColumn.h"

#include <QHash>

class QcTerrainGenerator;

/*! \brief The terrain columns a planner asks for, each looked up once from the terrain noise
    (never from generated chunks), and the caves in them.

    One memo serves one plan on one thread; it is not thread-safe. */
class QcTerrainColumnMemo
{
public:
    /*! Looks up the columns of \a terrain. */
    explicit QcTerrainColumnMemo(const QcTerrainGenerator &terrain);

    /*! Returns the terrain column at \a x, \a z, looked up once and then kept. */
    [[nodiscard]] const QcTerrainColumn &column(int x, int z);
    /*! Returns whether the terrain noise carves a cave at \a pos. */
    [[nodiscard]] bool isCave(QcBlockPos pos);

private:
    const QcTerrainGenerator &m_terrain;
    // NOLINT(qc-member-access): the cache of column(), which is its only user (lookup and fill).
    QHash<qint64, QcTerrainColumn> m_columns;
};
