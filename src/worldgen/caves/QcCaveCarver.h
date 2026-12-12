// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcChunk.h"
#include "worldgen/terrain/QcAquifers.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcTerrainColumn.h"

#include <array>

struct QcTerrainDefinitions;
struct QcTerrainSettings;
class QcTerrainColumnGrid;

/*! \brief Connected cave systems: spaghetti tunnels of varying width and caverns with pillars,
    evaluated on a coarse lattice and interpolated.

    Caves stay below a rock roof except in entrance patches and hold lava lakes deep down. From
    generator version 4 on (decision E-1483) the caverns are large cheese caves with pillars, thin
    winding noodle caves join the tunnels, and aquifers fill the caves with water and lava to
    levels of their own (decision E-1484). */
class QcCaveCarver
{
public:
    /*! The first generator version with cheese and noodle caves and aquifers. */
    static constexpr int firstNoiseVersion = 4;

    /*! Caves of the world with \a seed from the \a terrain settings and \a definitions;
        \a surfaceAt gives the terrain height of a column for the aquifers. */
    QcCaveCarver(quint64 seed, const QcTerrainSettings &terrain, const QcTerrainDefinitions &definitions,
                 QcAquifers::SurfaceAt surfaceAt);

    /*! Sets the world generator version to \a version: from firstNoiseVersion on, cheese and
        noodle caves and aquifers. */
    void setVersion(int version) { m_noiseCaves = version >= firstNoiseVersion; }
    /*! Returns whether caves are carved at all (the terrain setting \c caves). */
    bool enabled() const { return m_enabled; }
    /*! Returns the highest block caves may remove in \a column at \a x, \a z: below a rock roof
        except at entrances, and six blocks below the surface in columns at or below sea level + 1,
        so water does not pour into caves. */
    int top(const QcTerrainColumn &column, int x, int z) const { return topAt(column.height, x, z); }
    /*! Returns the same for a column at \a x, \a z whose terrain height is \a height. */
    int topAt(int height, int x, int z) const;
    /*! Returns \c true where a cave carves the block at \a x, \a y, \a z; \a column is the
        terrain column at \a x, \a z. Always \c false when caves are disabled. */
    bool isCave(int x, int y, int z, const QcTerrainColumn &column) const;
    /*! Carves the caves into \a chunk, whose terrain \a columns give each column's cave top:
        carved blocks become air, or the cave liquid at and below the liquid level (from version
        4 on the liquid of the aquifer, or the rock stays as a wall between aquifers); bedrock
        stays. */
    void carve(QcChunk &chunk, const QcTerrainColumnGrid &columns) const;
    /*! Returns the aquifers of the caves (decision E-1484). */
    const QcAquifers &aquifers() const { return m_aquifers; }

    /*! The kind of cave that carves a block, for measurements (decision E-1483): tunnels first,
        then caverns (the cheese caves from version 4 on), then noodles. */
    enum class Kind : quint8 {
        /*! No cave. */
        Rock,
        /*! A tunnel of the two tunnel fields. */
        Tunnel,
        /*! A cavern, from version 4 on a cheese cave. */
        Cavern,
        /*! A noodle cave (version 4). */
        Noodle,
    };
    /*! Returns the kind of cave the cave fields carve at \a x, \a y, \a z, before the roof, the
        aquifers' walls and bedrock. */
    Kind kindAt(int x, int y, int z) const;

    /*! The most cave fields the lattice holds (version 4). */
    static constexpr int maxFields = 8;
    /*! The cave fields interpolated at one block. */
    using Fields = std::array<double, maxFields>;

private:
    // Cave field values at the lattice points of one chunk.
    struct Lattice;

    int fieldCount() const;
    Lattice lattice(QcChunkPos pos, int rows) const;
    // Carves the column of the chunk up to its top cell `columnTop` (chunk coordinates): up to version
    // 3, and from version 4 on with the aquifers.
    void carveColumn(QcChunk &chunk, const Lattice &lattice, QcBlockPos columnTop) const;
    void carveNoiseColumn(QcChunk &chunk, const Lattice &lattice, const QcAquifers::Near &aquifers, QcBlockPos columnTop) const;
    Fields fieldsAt(int x, int y, int z) const;
    double density(int field, int x, int y, int z) const;
    // Whether the cave fields (interpolated at a block) remove that block: up to version 3, and
    // from version 4 on.
    bool carves(const Fields &values, int y) const;
    bool carvesNoise(const Fields &values, int y) const;
    Kind noiseKind(const Fields &values, int y) const;
    bool tunnel(const Fields &values) const;
    // Turns liquid cells of the aquifers that would run into an open cave beside or below them
    // back into rock, so generated liquids stay still.
    void sealLiquids(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers) const;
    void sealColumn(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers, int localX,
                    int localZ) const;
    // Whether the cell `at` is an open cave (carved, dry and no wall), also outside the chunk;
    // spilled() whether a liquid cell at `at` has one beside or below it, and stays rock.
    bool spilled(QcBlockPos at) const;
    bool openAt(const QcChunk &chunk, const QcTerrainColumnGrid &columns, const QcAquifers::Near &aquifers, QcBlockPos at) const;

    bool m_enabled = true;
    // The current version by default, as the generator's own (QcWorldGenerator::version).
    bool m_noiseCaves = true;
    int m_seaLevel = 62;
    QcBlockId m_bedrock = qcAirBlockId;
    QcBlockId m_stone = qcAirBlockId;
    double m_tunnelWidth = 0.075;
    double m_cavernThreshold = 0.58;
    QcBlockId m_liquid = qcAirBlockId;
    int m_liquidLevel = 10;
    int m_roof = 4;
    // Entrance noise above this value lets caves open to the surface.
    double m_entranceThreshold = 1.0;

    QcNoise m_tunnelNoiseA;
    QcNoise m_tunnelNoiseB;
    QcNoise m_cavernNoise;
    QcNoise m_tunnelWidthNoise;
    QcNoise m_entranceNoise;
    QcNoise m_cheeseNoise;
    QcNoise m_pillarNoise;
    QcNoise m_noodleNoiseA;
    QcNoise m_noodleNoiseB;
    QcNoise m_noodleToggleNoise;
    QcAquifers m_aquifers;
};
