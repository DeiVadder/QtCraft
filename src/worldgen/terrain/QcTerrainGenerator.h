// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/generators/QcWorldGenerator.h"
#include "worldgen/geodes/QcGeodes.h"
#include "worldgen/surface/QcSurfacePlanner.h"
#include "worldgen/terrain/QcCaveCarver.h"
#include "worldgen/terrain/QcColdEdges.h"
#include "worldgen/terrain/QcDeepRock.h"
#include "worldgen/terrain/QcGiantTreePlacer.h"
#include "worldgen/terrain/QcNoise.h"
#include "worldgen/terrain/QcPoolPlacer.h"
#include "worldgen/terrain/QcRiverDelta.h"
#include "worldgen/terrain/QcRiverField.h"
#include "worldgen/terrain/QcRiverPieces.h"
#include "worldgen/terrain/QcRiverValleys.h"
#include "worldgen/terrain/QcSurfaceLakes.h"
#include "worldgen/terrain/QcTerrainClimate.h"
#include "worldgen/terrain/QcTerrainColumn.h"
#include "worldgen/terrain/QcTerrainDefinitions.h"
#include "worldgen/terrain/QcTerrainSurface.h"
#include "worldgen/terrain/QcVegetationPatchPlacer.h"

#include <QList>

#include <array>
#include <memory>
#include <optional>

class QcAzaleaRoots;
class QcCaveBiomes;
class QcCaveDecorator;
class QcDripstoneCaves;
class QcCoastalTowerGenerator;
class QcDungeonGenerator;
class QcMineshaftGenerator;
class QcStrongholdGenerator;
class QcSurfaceStructures;
class QcTerrainColumnGrid;
class QcVillageGenerator;

/*! \brief Data-driven terrain: continents and oceans, biomes chosen by a climate map (temperature,
    humidity, ruggedness and rarity, with bent borders), rolling hills, ridged mountain ranges,
    terraces and rocky cliffs, winding rivers down to the sea level, connected cave tunnels and
    caverns, ore veins, liquid pools sunk into cave floors and features (trees, cacti, plants in
    patches).

    All blocks come from the registry's biome, feature, ore and terrain definitions.
    Deterministic per seed and thread-safe: generate() only reads immutable state. */
class QcTerrainGenerator : public QcWorldGenerator
{
public:
    /*! The shape and biome of one terrain column. */
    using Column = QcTerrainColumn;

    /*! Builds the terrain of the world \a seed from the definitions in \a content.
        Unresolvable references are replaced by sensible fallbacks with a warning (warnings());
        omitted optional blocks (empty names) fall back silently. */
    QcTerrainGenerator(std::shared_ptr<const QcContentRegistry> content, qint64 seed);
    ~QcTerrainGenerator() override;
    Q_DISABLE_COPY_MOVE(QcTerrainGenerator)

    /*! Sets the world generator version to \a version, also for the rivers (version 2 on fades
        small rings smoothly, QcRiverField::smoothRings(), decision E-969, and closes pieces up
        to QcRiverPieces::longestVersion2 blocks long, decision E-976) and the chains (version 4
        on widens them and lets them give way to rivers along them, QcRiverValleys, decision
        E-1440) and the biomes (only those the version knows, decision E-1460). */
    void setVersion(int version) override;

    std::shared_ptr<QcChunk> generate(QcChunkPos pos) const override;
    QcBlockPos spawnPoint() const override;
    QString biomeAt(int x, int z) const override { return biomeName(column(x, z).biome); }
    QString biomeAtBlock(QcBlockPos pos) const override;
    bool isNaturalGround(QcBlockId block) const override { return m_definitions.naturalGround.contains(block); }
    /*! Returns the block the sea and lakes are filled with. */
    [[nodiscard]] QcBlockId waterBlock() const override { return m_definitions.water; }
    [[nodiscard]] bool isWaterBlock(QcBlockId block) const override { return m_definitions.waterKinds.contains(block); }
    [[nodiscard]] int seaTop() const override { return m_definitions.seaLevel - 1; }
    [[nodiscard]] std::shared_ptr<const QcVillagePlan> villageFor(QcChunkPos pos) const override;
    [[nodiscard]] std::shared_ptr<const QcVillagePlan> nearestVillage(QcBlockPos from, int reach) const override;
    /*! Returns the villages of the terrain. */
    const QcVillageGenerator &villages() const { return *m_villages; }
    /*! Returns what the dungeons (decision E-522) and mine shafts (decision E-570) put into the
        chunk at \a pos: their loot, spawner kinds and carts, and the plans for tools and tests. */
    QcChunkFurnishing furnishingIn(QcChunkPos pos) const override;
    /*! Returns the dungeons (decision E-522). */
    const QcDungeonGenerator &dungeons() const { return *m_dungeons; }
    /*! Returns the mine shafts (decision E-570). */
    const QcMineshaftGenerator &mineshafts() const { return *m_mineshafts; }
    /*! Returns the strongholds (decision E-1170); the terrain builds them from version 4 on
        (hasStrongholds()). */
    const QcStrongholdGenerator &strongholds() const { return *m_strongholds; }
    /*! Returns whether its version builds strongholds. */
    [[nodiscard]] bool hasStrongholds() const;
    /*! Returns the structures it places by itself (decision E-590): the desert temple. */
    const QcSurfaceStructures &surfaceStructures() const { return *m_surface; }
    /*! Returns the coastal towers (decision E-605): their chests' loot, and the plans for tools
        and tests. */
    const QcCoastalTowerGenerator &coastalTowers() const { return *m_coastalTowers; }
    /*! Returns the patches of one kind of grass or flower (decision E-814), for tests. */
    const QcVegetationPatchPlacer &vegetationPatches() const { return *m_vegetationPatches; }
    /*! Returns the giant trees on a 2×2 trunk (decision E-822). */
    const QcGiantTreePlacer &giantTrees() const { return *m_giantTrees; }
    /*! Returns the wide trees placed per cell, the cherry trees (decision E-1490). */
    const QcGiantTreePlacer &wideTrees() const { return *m_wideTrees; }
    /*! Returns where the cave biomes lie (decision E-1495). */
    const QcCaveBiomes &caveBiomes() const { return *m_caveBiomes; }
    /*! Returns the trees that grow from the ceilings of the cave biomes (decision E-1496). */
    const QcAzaleaRoots &azaleaRoots() const { return *m_azaleaRoots; }
    /*! Returns the footprints of surface structures, coastal towers and surface lakes within
        \a margin columns of the chunk at \a pos: no trees grow there. With \a plantsOnBlend the
        blended ground of kinds with \c {blendVegetation} is left out but for the ring beside
        their walls (the generator's trees and plants stand on the ground as built; giant trees
        are planned on the terrain and keep off). */
    [[nodiscard]] QList<QcXzRect> structureFootprintsNear(QcChunkPos pos, int margin, bool plantsOnBlend) const;
    /*! Returns the surface lakes (decision E-856). */
    const QcSurfaceLakes &lakes() const { return *m_lakes; }
    /*! Returns the lake of the chunk at \a pos; none in or near a village, near a surface
        structure or coastal tower, or near a mine shaft's entrance. */
    [[nodiscard]] std::optional<QcSurfaceLakes::Site> lakeIn(QcChunkPos pos) const;
    /*! Returns whether the entrance of a mine shaft touching the chunk at \a pos lies within
        \c {featureMargin} of \a footprint (world). */
    [[nodiscard]] bool mineshaftEntranceNear(QcChunkPos pos, QcXzRect footprint) const;
    QcStructureSites structureSitesNear(QcBlockPos from, int reach) const override;
    [[nodiscard]] std::optional<QcStructureSites> plannedStructureSitesNear(QcBlockPos from, int reach) const override;
    [[nodiscard]] std::optional<QcStructurePlacement> nearestStructure(const QString &name, QcBlockPos from, int reach) const override;
    /*! Returns the villages, mine shafts, dungeons, coastal towers, strongholds and the surface
        structures (decision E-911). */
    QStringList locatableNames() const override;
    /*! Returns "stronghold" where the plan of a built stronghold holds \a at (decision E-1173),
        never planning; empty elsewhere, none while one near is not planned yet. */
    [[nodiscard]] std::optional<QString> structureAt(QcBlockPos at) const override;
    /*! Returns the mine shaft, dungeon, coastal tower or stronghold of \a kind nearest to \a from
        within about \a reach blocks (as QcWorldGenerator::locate(); no place for other kinds):
        mine shafts by their central room and entrance, dungeons by their room's middle, coastal
        towers by their doorstep, strongholds by the foot of their staircase, however far
        (QcTerrainLocate.cpp). */
    [[nodiscard]] QcLocateResult locate(QStringView kind, QcBlockPos from, int reach) const override;
    /*! Returns the reach of every built dungeon, mine shaft, coastal tower, surface structure and
        village in the chunk \a pos (decision E-1013, QcTerrainLocate.cpp). */
    [[nodiscard]] QList<QcXzRect> structuresTouching(QcChunkPos pos) const override;

    /*! Returns the shape and biome of the column \a x, \a z. Near a biome border its ground
        biome is left \c {unresolvedGround} (a second climate evaluation): withGround() or
        QcTerrainColumnGrid look it up. */
    Column column(int x, int z) const;
    /*! Returns \a column at \a x, \a z with its ground biome looked up (decision E-858). */
    [[nodiscard]] Column withGround(int x, int z, Column column) const;
    /*! Returns the column whose land biome decides the ground of the unresolved \a column at
        \a x, \a z: the jittered one of QcColdEdges::groundOffset(); none for a looked-up
        column. */
    [[nodiscard]] std::optional<std::pair<int, int>> groundSource(int x, int z, const Column &column) const;
    /*! Returns the ground biome of \a column when the land biome at its ground source is \a land
        (for a river channel the river biome of that land); -1 for its own. */
    [[nodiscard]] int groundBiomeFor(const Column &column, int land) const;
    /*! Returns the land biome of the climate at the column \a x, \a z. */
    [[nodiscard]] int landBiomeAt(int x, int z) const;
    /*! Returns the world's rarity at the column \a x, \a z in [0, 1] (decision E-821): 0 outside
        the spots where rare biomes may appear, and everywhere when no biome is rare. */
    [[nodiscard]] double rarityAt(int x, int z) const { return climateAt(x, z).rarity; }
    /*! Returns the climate point of the column \a x, \a z (decisions E-014, E-821, E-824), for
        tests and tools. */
    [[nodiscard]] QcTerrainClimate::Point climateAt(int x, int z) const;
    /*! Returns the climate point of the column \a x, \a z before the river valleys lower its
        ruggedness (decision E-1440): what the river pieces and deltas read, and for tests. The
        same as climateAt() up to generator version 3. */
    [[nodiscard]] QcTerrainClimate::Point baseClimateAt(int x, int z) const;
    /*! Returns the height of the land at the column \a x, \a z before rivers and deltas cut it
        (unrounded; the river valleys included), for tests and tools. */
    [[nodiscard]] double landHeightAt(int x, int z) const;
    /*! Returns the continent value of the column \a x, \a z (below about -0.15 the sea; river
        deltas read it, decision E-850). */
    [[nodiscard]] double continentAt(int x, int z) const;
    /*! Returns the climate at the column \a x, \a z if its ground lies above the sea level
        before rivers cut it, or at most a block under it (the river pieces, decisions E-851 and
        E-907); std::nullopt in the sea and lakes at least two blocks deep. Climate and ground are
        those before the river valleys (baseClimateAt(), decision E-1440). */
    [[nodiscard]] std::optional<QcTerrainClimate::Point> dryClimateAt(int x, int z) const;
    /*! Returns the biome the point \a climate belongs to (the heaviest after the rarity gate),
        as the terrain picks it; tests check the layout of the biomes in climate space with it
        (decision E-824). */
    [[nodiscard]] int biomeForClimate(const QcTerrainClimate::Point &climate) const;
    /*! Returns the river near the column \a x, \a z (decision E-840): distance to its middle
        line, width and depth there, for tools, tests and the river deltas; \c {far} away without
        rivers and where the ground before the river lies more than 8 blocks under the sea level
        (the sea, deep lakes), as in column(). Costs a column(); column() itself gives the
        distance and the half width. */
    [[nodiscard]] QcRiverField::Sample riverAt(int x, int z) const;
    /*! Returns whether \a biome is a river biome (the water of river channels, decision E-840). */
    [[nodiscard]] bool isRiverBiome(int biome) const;
    /*! Returns whether \a biome is a delta biome (the arms and islands of a river delta, decision
        E-850). */
    [[nodiscard]] bool isDeltaBiome(int biome) const;
    /*! Returns whether any column of \a footprint (world, corners inclusive) lies in a river
        delta (decision E-850): every column is read, since an arm narrower than the samples of a
        placement may cross it between them. Only near a delta: away from the band along the
        coasts it reads the continent on a grid of a few blocks, near it the remembered delta of
        each cell of sites. */
    [[nodiscard]] bool touchesDelta(QcXzRect footprint) const;
    /*! Returns the block of the top water layer of \a column at \a x, \a z under the sea level
        (decision E-858): the biome's frozenWater, with freezing by temperature only where the
        column is cold enough (else water); with a \c {frozenDepth} only where the water is that
        shallow (decision E-850). */
    [[nodiscard]] QcBlockId frozenWaterAt(int x, int z, const Column &column) const;
    /*! Returns how far the freezing of the water of \a column follows a river's lower threshold
        (0 to 1, QcColdEdges::freezes): 1 in a river channel, falling off in still water along a
        river. */
    [[nodiscard]] double riverFreezeShare(const Column &column) const;
    /*! Returns the top block of the unmodified terrain at the column \a x, \a z (before caves
        and features). */
    QcBlockId surfaceBlockAt(int x, int z) const;
    /*! Returns the top block of the column \a x, \a z with its ground moved to \a height (its
        top block one below; the blend around a surface structure, decision E-889): the block the
        features of the column check. */
    QcBlockId surfaceBlockAt(int x, int z, int height) const;
    /*! Returns the name of the biome at \a index; empty for an index out of range. */
    QString biomeName(int index) const;
    /*! Returns the highest solid block of the unmodified terrain in \a column at \a x, \a z
        (overhangs included, caves not). */
    int groundTop(int x, int z, const Column &column) const;
    /*! Returns \c true where a cave carves the block \a x, \a y, \a z (the column computed
        anew). */
    bool isCave(int x, int y, int z) const;
    /*! Returns the same for \a x, \a y, \a z with the terrain \a column at \a x, \a z known
        already. */
    bool isCave(int x, int y, int z, const Column &column) const;
    /*! Returns the sea level: the sea is filled with water up to the block below it (the water
        surface, \c {seaLevel() - 1}), the first air above the sea. */
    int seaLevel() const { return m_definitions.seaLevel; }
    /*! Returns the caves (decisions E-1483, E-1484), for measurements. */
    const QcCaveCarver &caves() const { return m_caves; }
    /*! Returns the deep rock (decisions E-1481, E-1485), for measurements. */
    const QcDeepRock &deepRock() const { return m_deepRock; }
    /*! Returns the dripstone caves (decision E-1518). */
    const QcDripstoneCaves &dripstoneCaves() const { return *m_dripstoneCaves; }
    /*! Returns the amethyst geodes (decision E-1525), for tests. */
    const QcGeodes &geodes() const { return m_geodes; }

private:
    // The top block of a column with the terrain data `base` (its height possibly moved).
    [[nodiscard]] QcBlockId surfaceOf(int x, int z, const Column &base) const;
    using Biome = QcTerrainDefinitions::Biome;
    using Feature = QcTerrainDefinitions::Feature;
    using Ore = QcTerrainDefinitions::Ore;

    // Biome height of land before blending: base height plus hills, ridges and terraces.
    double biomeHeight(const Biome &biome, double rolling, double ridge, double terraces) const;
    // The climate blend of a column: its biome (the heaviest) and the weighted land height and
    // overhang of all biomes.
    struct Blend
    {
        int biome = 0;
        double landHeight = 0.0;
        double overhang = 0.0;
        // The heaviest biome's weight and the next one's: near 0 deep inside a biome.
        double bestWeight = 0.0;
        double runnerUpWeight = 0.0;
    };
    [[nodiscard]] Blend blend(const QcTerrainClimate::Point &climate, double rolling, double ridge, double terraces) const;
    // A column before rivers and deltas cut it: its climate, the blend of the biomes, the
    // continent value, how much of the land's height it has (0 at sea, 1 inland) and its height.
    struct Ground
    {
        QcTerrainClimate::Point climate;
        Blend blended;
        double continent = 0.0;
        double landFactor = 0.0;
        double height = 0.0;
    };
    [[nodiscard]] Ground groundAt(int x, int z) const;
    // The same before the river valleys lower the ruggedness (decision E-1440).
    [[nodiscard]] Ground baseGroundAt(int x, int z) const;
    // The ground of the column with the climate point `climate`, `warped` the column bent by the
    // large-scale warp.
    [[nodiscard]] Ground groundOf(int x, int z, QcRiverField::Point warped, const QcTerrainClimate::Point &climate) const;
    // The climate maps, the river valleys and the river field of the terrain.
    [[nodiscard]] const QcTerrainClimate &climateMaps() const { return m_climate; }
    [[nodiscard]] const QcRiverValleys &valleys() const { return m_valleys; }
    [[nodiscard]] const QcRiverField &riverField() const { return m_rivers; }
    // The column bent by the large-scale warp (biome borders and coasts meander).
    [[nodiscard]] QcRiverField::Point warpedAt(int x, int z) const;
    // `climate` (without valleys) with the ruggedness the river valley at the column leaves.
    [[nodiscard]] QcTerrainClimate::Point withValley(int x, int z, QcRiverField::Point warped, QcTerrainClimate::Point climate) const;
    // A column of land height `height` and biome `biome` carved by the river near it (decision
    // E-840): the new height, the river biome where the river put water, and whether it is a bank.
    struct RiverCut
    {
        double height = 0.0;
        int biome = 0;
        // The land biome the river runs through.
        int land = 0;
        bool bank = false;
        // The river the column asked (none where its ground lies too deep).
        QcRiverField::Sample river;
    };
    [[nodiscard]] RiverCut riverCut(int x, int z, const QcTerrainClimate::Point &climate, double height, int biome) const;
    // The continent value at warped coordinates (below about -0.15 the sea).
    [[nodiscard]] double continentOf(double warpedX, double warpedZ) const;
    // A column cut by `river` and in the band along the coasts (continent value `continent`)
    // reshaped by a river delta (decision E-850): its new height and biome (the delta biome where
    // the delta outweighs the land); std::nullopt outside every delta.
    struct DeltaCut
    {
        double height = 0.0;
        int biome = 0;
    };
    [[nodiscard]] std::optional<DeltaCut> deltaCut(int x, int z, double continent, const RiverCut &river) const;
    // The two gates of touchesDelta(), each one conservative: whether a footprint reaches into the
    // band along the coasts, and whether a cell of sites under it has a delta.
    [[nodiscard]] bool nearDeltaBand(QcXzRect footprint) const;
    [[nodiscard]] bool deltaSiteUnder(QcXzRect footprint) const;
    // Overhangs: solidity of the band around the plain height that the 3D noise reshapes (below
    // it everything is solid, above it nothing). `solid` starts at the band's lowest y `bottom`.
    static constexpr int maxOverhangBand = 40;
    struct OverhangBand
    {
        int bottom = 0;
        int size = 0;
        std::array<bool, maxOverhangBand> solid{};
    };
    [[nodiscard]] OverhangBand overhangBand(int x, int z, const Column &column) const;
    void fillColumn(QcChunk &chunk, int localX, int localZ, const Column &column) const;
    // Per column of the chunk (z * chunkSize + x), whether caves removed its top block.
    QList<bool> carvedColumns(const QcChunk &chunk, const QcTerrainColumnGrid &columns) const;
    // `carved`: per column of the chunk (z * chunkSize + x), whether caves removed its top block.
    // Columns under and around `village` (may be null) and the footprints of surface structures
    // (`structures`) get none.
    void placeFeatures(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QList<bool> &carved, const QcVillagePlan *village,
                       const QList<QcXzRect> &structures) const;
    void placeFeatureInColumn(QcChunk &chunk, const QcTerrainColumnGrid &columns, const QList<bool> &carved, int x, int z) const;
    // Plants on the water of a column under the sea level (lily pads, decision E-774).
    void placeFeatureOnWater(QcChunk &chunk, const Column &column, const QList<bool> &carved, int x, int z) const;
    // Where a column offers room for a feature: dry land, ground at sea level beside water (only
    // `nearWater` features) or the surface of water (only `onWater` features).
    enum class Spot : quint8 { Land, Shore, Water };
    // The first feature of the column's biome that grows there by density, patches and spot.
    [[nodiscard]] std::optional<int> chosenFeature(const Column &column, int x, int z, Spot spot) const;
    // Builds the feature on `base`; a tree gets its bee nest with the chance `nests` (from version 4
    // on, decision E-1282).
    void placeFeature(QcChunk &chunk, const Feature &feature, QcBlockPos base, double random, double nests) const;
    // The search for the spawn point (defined in the source), which keeps the last chunk it generated.
    class SpawnSearch;

    std::shared_ptr<const QcContentRegistry> m_content;
    quint64 m_seed = 0;
    QcTerrainDefinitions m_definitions;
    QcCaveCarver m_caves;
    QcDeepRock m_deepRock;
    QcGeodes m_geodes;
    QcPoolPlacer m_pools;
    QcTerrainClimate m_climate;
    QcRiverField m_rivers;
    QcRiverPieces m_riverPieces;
    QcRiverValleys m_valleys;
    QcRiverDelta m_deltas;
    QcColdEdges m_coldEdges;
    // The ground blocks of the columns; after the definitions and rivers it reads.
    QcTerrainSurface m_ground;
    // Created in the constructor's body: it reads the terrain columns.
    std::unique_ptr<QcVillageGenerator> m_villages;
    std::unique_ptr<QcDungeonGenerator> m_dungeons;
    // Created after the dungeons: its plans keep clear of them.
    std::unique_ptr<QcMineshaftGenerator> m_mineshafts;
    // Strongholds from version 4 on (decision E-1170); read the terrain columns.
    std::unique_ptr<QcStrongholdGenerator> m_strongholds;
    // Created after the villages: its plans keep clear of them.
    std::unique_ptr<QcSurfaceStructures> m_surface;
    // Created after the mine shafts and the surface structures: its plans keep clear of their
    // entrances and footprints and of villages (decision E-605).
    std::unique_ptr<QcCoastalTowerGenerator> m_coastalTowers;
    // Patches of grass and flowers (decision E-814); reads the terrain columns.
    std::unique_ptr<QcVegetationPatchPlacer> m_vegetationPatches;
    // Giant trees on a 2×2 trunk (decision E-822); reads the terrain columns.
    std::unique_ptr<QcGiantTreePlacer> m_giantTrees;
    // Wide trees placed per cell (decision E-1490); reads the terrain columns.
    std::unique_ptr<QcGiantTreePlacer> m_wideTrees;
    // Lakes on the surface (decision E-856); reads the terrain columns.
    std::unique_ptr<QcSurfaceLakes> m_lakes;
    // The cave biomes, their decoration and the trees above them (decisions E-1495, E-1496).
    std::unique_ptr<QcCaveBiomes> m_caveBiomes;
    std::unique_ptr<QcCaveDecorator> m_caveDecorator;
    std::unique_ptr<QcDripstoneCaves> m_dripstoneCaves;
    std::unique_ptr<QcAzaleaRoots> m_azaleaRoots;

    QcNoise m_continentNoise;
    QcNoise m_detailNoise;
    QcNoise m_warpNoiseX;
    QcNoise m_warpNoiseZ;
    QcNoise m_hillNoise;
    QcNoise m_ridgeNoise;
    QcNoise m_terraceNoise;
    QcNoise m_overhangNoise;
};
