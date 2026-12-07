// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"
#include "common/geometry/QcChunkPos.h"
#include "worldgen/terrain/QcNoise.h"

#include <QList>

#include <array>
#include <functional>

/*! \brief Underground water and lava levels by region (decision E-1484), as the aquifers of the
    reference: caves are filled up to the level of their nearest aquifer, and a wall of rock stays
    between neighbouring aquifers of different levels.

    Aquifers have their centres in a grid of 16 × 8 × 16 blocks. Near the surface an aquifer
    takes the sea level; deeper, its floodedness noise either fills it to the sea level, gives it a
    level of its own from the spread noise or leaves it dry; deep levels are lava in patches.
    Cells at or below the cave liquid level are always lava. */
class QcAquifers
{
public:
    /*! What a carved cell holds: \c {wall} keeps the rock, else \c {block} (air, water or lava).
        \qcfields */
    struct Fill
    {
        bool wall = false;
        QcBlockId block = qcAirBlockId;
    };

    /*! The blocks and heights the aquifers use. \qcfields */
    struct Settings
    {
        int seaLevel = 62;
        QcBlockId water = qcAirBlockId;
        QcBlockId lava = qcAirBlockId;
        int lavaLevel = 10;
    };

    /*! Returns the surface height of the terrain at the column \a x, \a z. */
    using SurfaceAt = std::function<int(int x, int z)>;

    /*! \brief The aquifers around one chunk, computed once for all its cells. */
    class Near
    {
    public:
        /*! Returns what the carved cell \a x, \a y, \a z of the chunk holds. */
        Fill at(int x, int y, int z) const;

    private:
        friend class QcAquifers;
        Near(const QcAquifers &aquifers, QcChunkPos pos, int top);

        const QcAquifers &m_aquifers;
        int m_cellX = 0;
        int m_cellZ = 0;
        int m_columns = 0;
        int m_rows = 0;
        QList<int> m_levels;
        QList<QcBlockId> m_liquids;
    };

    /*! Aquifers of the world with \a seed and \a settings; \a surfaceAt gives the terrain height
        of an aquifer centre's column. */
    QcAquifers(quint64 seed, Settings settings, SurfaceAt surfaceAt);

    /*! Returns what the carved cell \a x, \a y, \a z holds. */
    Fill at(int x, int y, int z) const;
    /*! Returns the aquifers around the chunk at \a pos for cells up to the height \a top. */
    Near near(QcChunkPos pos, int top) const { return Near(*this, pos, top); }
    /*! Returns the blocks and heights the aquifers use. */
    const Settings &settings() const { return m_settings; }
    /*! Returns the terrain height of the column \a x, \a z. */
    int surfaceAt(int x, int z) const { return m_surfaceAt(x, z); }

    /*! Returns the liquid level of the aquifer of the grid cell \a cellX, \a cellY, \a cellZ:
        the highest cell its liquid fills, or -1 for a dry one. */
    int levelOf(int cellX, int cellY, int cellZ) const;
    /*! Returns the liquid of the aquifer of the grid cell \a cellX, \a cellY, \a cellZ with the
        level \a level. */
    QcBlockId liquidOf(int cellX, int cellY, int cellZ, int level) const;

    /*! Size of the grid cells along x and z and along y. \qcshared */
    static constexpr int cellWidth = 16;
    static constexpr int cellHeight = 8;

private:
    // The centre of the aquifer of a grid cell.
    using Centre = QcBlockPos;

    // An aquifer near a cell: its level and liquid.
    struct Aquifer
    {
        int level = -1;
        QcBlockId liquid = qcAirBlockId;
    };

    // The grid cells of the two aquifer centres nearest to a cell and their squared distances.
    struct Nearest
    {
        std::array<int, 3> first{};
        std::array<int, 3> second{};
        int firstDistance = 0;
        int secondDistance = 0;
    };

    Centre centreOf(int cellX, int cellY, int cellZ) const;
    // The two nearest of the twelve centres around the cell, as in the reference.
    Nearest nearestCentres(int x, int y, int z) const;
    // The level of the aquifer with its centre at `centre` under the surface height `surface`.
    int levelAt(Centre centre, int surface) const;
    // What the cell holds, with the aquifer of a grid cell from `aquiferOf` (defined in the
    // source, the only place that calls it).
    template<typename AquiferOf>
    Fill fill(int x, int y, int z, const AquiferOf &aquiferOf) const;

    Settings m_settings;
    SurfaceAt m_surfaceAt;
    quint64 m_seed = 0;
    QcNoise m_floodedness;
    QcNoise m_spread;
    QcNoise m_lava;
};
