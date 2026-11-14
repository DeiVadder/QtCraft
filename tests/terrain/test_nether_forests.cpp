// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcBlockRules.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/nether/QcNetherColumns.h"
#include "worldgen/nether/QcNetherGenerator.h"

#include <QHash>
#include <QMap>
#include <QRandomGenerator>
#include <QTest>

#include <algorithm>
#include <array>
#include <bitset>
#include <functional>
#include <memory>
#include <ranges>
#include <vector>

using namespace Qt::StringLiterals;

// The forests and deltas of the nether (decisions E-1045 to E-1047): the five biomes share the map,
// huge fungi cross chunk borders whole, plants and strands stand on what carries them, the
// pools of the deltas hold their lava without a block update, and the columns of the deltas
// (version 2, decision E-1420) leave room under the roofs, build no thin walls, spread their
// heights and cover a share of the floor like the role model's. Seeds as in decision E-846.
namespace {

constexpr int lavaLevel = 31;
constexpr int roof = 127;
constexpr std::array<std::array<int, 2>, 4> sides{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}}};
// The chunks round the first spot of the deltas whose columns the tests look at.
constexpr int deltaReach = 2;
// The floor cells of the deltas the measured square holds at least.
constexpr int minFloors = 1000;
// The longest run of a wall of columns one block thick, and the height from which a run counts
// as a wall: the crest of a cluster is one block thick for a cell or two, and where its edge runs
// along a step of the floor, a row of columns a few cells high can stand alone (1 in 25 seeds
// showed one five cells high, decision E-1420); the walls of the posts of version 1 reached
// ten cells and more, up to the roof.
constexpr int longestThinWall = 4;
constexpr int lowestThinWall = 6;
// The share of the floor cells of the deltas under a column: 0.36-0.55 measured over 40 seeds
// round the first spot of the biome (decision E-1420), with margin.
constexpr double minCovered = 0.25;
constexpr double maxCovered = 0.75;

// Generated chunks of a world, kept, read by world coordinates.
class Area
{
public:
    explicit Area(const QcNetherGenerator &generator)
        : m_generator(generator)
    {
    }

    [[nodiscard]] QcBlockId block(int x, int y, int z)
    {
        const int chunkX = x >> 4;
        const int chunkZ = z >> 4;
        return chunk(chunkX, chunkZ).block(x & 15, y, z & 15);
    }

    [[nodiscard]] const QcChunk &chunk(int x, int z)
    {
        const std::pair key{x, z};
        auto found = m_chunks.find(key);
        if (found == m_chunks.end()) {
            found = m_chunks.insert(key, m_generator.generate({x, z}));
        }
        return **found;
    }

private:
    const QcNetherGenerator &m_generator;
    QHash<std::pair<int, int>, std::shared_ptr<QcChunk>> m_chunks;
};

// What the columns of the deltas make of the chunks round a spot of the biome: the floor cells of
// the biome and how many of them a column covers, the columns by height, and the first column that
// comes too close to a roof and the first thin wall.
struct DeltaColumns
{
    int floors = 0;
    int covered = 0;
    QMap<int, int> heights;
    QString nearRoof;
    QString thinWall;

    void add(const DeltaColumns &other)
    {
        floors += other.floors;
        covered += other.covered;
        for (auto it = other.heights.begin(); it != other.heights.end(); ++it) {
            heights[it.key()] += it.value();
        }
        nearRoof = nearRoof.isEmpty() ? other.nearRoof : nearRoof;
        thinWall = thinWall.isEmpty() ? other.thinWall : thinWall;
    }
};

// The cells of columns in a square of a world: basalt where the terrain has no rock, read once.
class ColumnMap
{
public:
    ColumnMap(Area &area, const QcNetherGenerator &nether, QcBlockId basalt, QcBlockPos corner, int size)
        : m_corner(corner)
        , m_size(size)
    {
        for (int z = 0; z < size; ++z) {
            for (int x = 0; x < size; ++x) {
                const std::bitset<QcWorld::worldHeight> rock = nether.terrain().solidColumn(corner.x + x, corner.z + z);
                std::bitset<QcWorld::worldHeight> cells;
                for (int y = lavaLevel + 1; y < roof; ++y) {
                    cells[static_cast<std::size_t>(y)] = !rock[static_cast<std::size_t>(y)] && area.block(corner.x + x, y, corner.z + z) == basalt;
                }
                m_rock.push_back(rock);
                m_cells.push_back(cells);
            }
        }
    }

    // Whether `at` holds a column; false outside the square.
    [[nodiscard]] bool isColumn(QcBlockPos at) const
    {
        const int x = at.x - m_corner.x;
        const int z = at.z - m_corner.z;
        if (x < 0 || x >= m_size || z < 0 || z >= m_size || at.y < 0 || at.y >= QcWorld::worldHeight) {
            return false;
        }
        return m_cells[indexOf(x, z)][static_cast<std::size_t>(at.y)];
    }

    // The floors, the covered floors and the heights of the columns of `x`, `z`, and the first
    // column whose top has a roof of `nether` within QcNetherColumns::roofClearance cells.
    [[nodiscard]] DeltaColumns columnsAt(Area &area, const QcNetherGenerator &nether, int x, int z) const
    {
        const std::bitset<QcWorld::worldHeight> &rock = m_rock[indexOf(x - m_corner.x, z - m_corner.z)];
        DeltaColumns seen;
        int run = 0;
        for (int y = lavaLevel + 2; y < roof; ++y) {
            const bool column = isColumn({x, y, z});
            if (rock[static_cast<std::size_t>(y - 1)] && !rock[static_cast<std::size_t>(y)]) {
                ++seen.floors;
                seen.covered += column ? 1 : 0;
            }
            run = column ? run + 1 : 0;
            if (run == 0 || isColumn({x, y + 1, z})) {
                continue;
            }
            ++seen.heights[run];
            // A fortress or bastion built later may pass right over a column.
            const auto free = [&](int up) { return area.block(x, y + up, z) == qcAirBlockId || nether.structureAt({x, y + up, z}).has_value(); };
            if (seen.nearRoof.isEmpty() && !std::ranges::all_of(std::views::iota(1, QcNetherColumns::roofClearance + 1), free)) {
                seen.nearRoof = u"column top at %1 %2 %3"_s.arg(x).arg(y).arg(z);
            }
        }
        return seen;
    }

    // The first wall of columns one block thick, longer than longestThinWall and lowestThinWall
    // high, whose top row runs from `start` across the square along x (along z with `alongZ`).
    [[nodiscard]] QString thinWallFrom(Area &area, QcBlockPos start, bool alongZ) const
    {
        const QcBlockPos step = alongZ ? QcBlockPos{0, 0, 1} : QcBlockPos{1, 0, 0};
        const QcBlockPos side = alongZ ? QcBlockPos{1, 0, 0} : QcBlockPos{0, 0, 1};
        int run = 0;
        for (int i = 0; i < m_size; ++i) {
            const QcBlockPos cell = start.offset(step.x * i, 0, step.z * i);
            const auto thin = [&](int down) {
                const QcBlockPos at = cell.offset(0, -down, 0);
                const auto open = [&](int sign) { return area.block(at.x + sign * side.x, at.y, at.z + sign * side.z) == qcAirBlockId; };
                return isColumn(at) && open(1) && open(-1);
            };
            run = std::ranges::all_of(std::views::iota(0, lowestThinWall), thin) ? run + 1 : 0;
            if (run > longestThinWall) {
                return u"thin wall to %1 %2 %3"_s.arg(cell.x).arg(cell.y).arg(cell.z);
            }
        }
        return {};
    }

private:
    // The index of the column `x`, `z` of the square (from its corner).
    [[nodiscard]] std::size_t indexOf(int x, int z) const
    {
        return static_cast<std::size_t>(z) * static_cast<std::size_t>(m_size) + static_cast<std::size_t>(x);
    }

    QcBlockPos m_corner;
    int m_size = 0;
    std::vector<std::bitset<QcWorld::worldHeight>> m_rock;
    std::vector<std::bitset<QcWorld::worldHeight>> m_cells;
};

} // namespace

class TestNetherForests : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    static qint64 randomSeed()
    {
        static const qint64 seed = [] {
            bool ok = false;
            const qint64 fixed = qEnvironmentVariable("QC_TEST_SEED").toLongLong(&ok);
            const qint64 drawn = ok ? fixed : static_cast<qint64>(QRandomGenerator::global()->generate());
            qInfo("random seed %lld (set QC_TEST_SEED to repeat)", static_cast<long long>(drawn));
            return drawn;
        }();
        return seed;
    }

    [[nodiscard]] QcBlockId block(const QString &name) const { return *m_content->blockId(name); }
    [[nodiscard]] std::unique_ptr<QcNetherGenerator> generator(qint64 seed) const { return std::make_unique<QcNetherGenerator>(m_content, seed); }

    // The first spot whose column lies in `biome`, on a coarse search around the origin.
    [[nodiscard]] static std::optional<std::pair<int, int>> findBiome(const QcNetherGenerator &nether, const QString &biome)
    {
        for (int ring = 0; ring < 4000; ring += 32) {
            for (int step = 0; step < 16; ++step) {
                const int x = ring * (step % 4 - 2) / 2;
                const int z = ring * (step / 4 - 2) / 2;
                if (nether.biomeAt(x, z) == biome) {
                    return std::pair{x, z};
                }
            }
        }
        return std::nullopt;
    }

private:
    // The first spot of the deltas with the biome also deltaReach chunks away on all four sides,
    // so the measured square lies mostly in it.
    [[nodiscard]] static std::optional<std::pair<int, int>> findInnerDeltas(const QcNetherGenerator &nether)
    {
        const int away = deltaReach * QcWorld::chunkSize;
        const auto inside = [&](int x, int z) { return nether.biomeAt(x, z) == u"qtcraft:basalt_deltas"_s; };
        for (int ring = 0; ring < 4000; ring += 32) {
            for (int step = 0; step < 16; ++step) {
                const int x = ring * (step % 4 - 2) / 2;
                const int z = ring * (step / 4 - 2) / 2;
                if (inside(x, z) && inside(x - away, z) && inside(x + away, z) && inside(x, z - away) && inside(x, z + away)) {
                    return std::pair{x, z};
                }
            }
        }
        return std::nullopt;
    }

    // What the columns make of the chunks round the first inner spot of the deltas of `seed`.
    [[nodiscard]] DeltaColumns deltaColumns(qint64 seed) const
    {
        const std::unique_ptr<QcNetherGenerator> nether = generator(seed);
        const auto spot = findInnerDeltas(*nether);
        if (!spot) {
            return {};
        }
        Area area(*nether);
        const int size = (2 * deltaReach + 1) * QcWorld::chunkSize;
        const QcBlockPos corner{((spot->first >> 4) - deltaReach) * QcWorld::chunkSize, 0, ((spot->second >> 4) - deltaReach) * QcWorld::chunkSize};
        const ColumnMap map(area, *nether, block(u"qtcraft:basalt"_s), corner, size);
        DeltaColumns seen;
        for (int z = corner.z; z < corner.z + size; ++z) {
            for (int x = corner.x; x < corner.x + size; ++x) {
                if (nether->biomeAt(x, z) == u"qtcraft:basalt_deltas"_s) {
                    seen.add(map.columnsAt(area, *nether, x, z));
                }
            }
        }
        for (int y = lavaLevel + 2; y < roof && seen.thinWall.isEmpty(); ++y) {
            for (int across = 0; across < size && seen.thinWall.isEmpty(); ++across) {
                seen.thinWall = map.thinWallFrom(area, {corner.x, y, corner.z + across}, false);
                seen.thinWall += map.thinWallFrom(area, {corner.x + across, y, corner.z}, true);
            }
        }
        return seen;
    }

    // The columns of `seed`, measured once per run.
    [[nodiscard]] const DeltaColumns &columnsOf(qint64 seed)
    {
        if (!m_deltaColumns.contains(seed)) {
            m_deltaColumns.insert(seed, deltaColumns(seed));
            const DeltaColumns &seen = m_deltaColumns[seed];
            qInfo("seed %lld: %d floor cells, %d covered (%.2f), heights %s", static_cast<long long>(seed), seen.floors, seen.covered,
                  seen.floors > 0 ? static_cast<double>(seen.covered) / seen.floors : 0.0, qPrintable(heightsText(seen.heights)));
        }
        return m_deltaColumns[seed];
    }

    static QString heightsText(const QMap<int, int> &heights)
    {
        QStringList parts;
        for (auto it = heights.begin(); it != heights.end(); ++it) {
            parts.append(u"%1:%2"_s.arg(it.key()).arg(it.value()));
        }
        return parts.join(u' ');
    }

    QHash<qint64, DeltaColumns> m_deltaColumns;

    // Cells of wart on both sides of the border between a chunk and its east neighbour.
    int capCellsOverEastBorder(Area &area, int chunkX, int chunkZ) const
    {
        const QcBlockId wart = block(u"qtcraft:nether_wart_block"_s);
        int cells = 0;
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int y = lavaLevel; y < roof; ++y) {
                const bool here = area.chunk(chunkX, chunkZ).block(15, y, z) == wart;
                const bool there = area.chunk(chunkX + 1, chunkZ).block(0, y, z) == wart;
                cells += here && there ? 1 : 0;
            }
        }
        return cells;
    }

    // Whether every stem in the column, not counting the low buttresses at a foot, ends under its
    // cap of wart or glow; a dome is hollow, so the cap may start some blocks higher.
    bool everyStemHasItsCap(Area &area, int x, int z) const
    {
        const QcBlockId stem = block(u"qtcraft:crimson_stem"_s);
        const QList<QcBlockId> cap{block(u"qtcraft:nether_wart_block"_s), block(u"qtcraft:shroomlight"_s)};
        int run = 0;
        for (int y = lavaLevel; y < roof - 8; ++y) {
            if (m_content->isSameBlock(area.block(x, y, z), stem)) {
                ++run;
                continue;
            }
            const bool capped = std::ranges::any_of(std::views::iota(0, 7), [&](int up) { return cap.contains(area.block(x, y + up, z)); });
            if (run >= 4 && !capped) {
                return false;
            }
            run = 0;
        }
        return true;
    }

    // Cells of crimson stem on the middle row of `chunk`.
    int stemCellsIn(const QcChunk &chunk) const
    {
        const QcBlockId stem = block(u"qtcraft:crimson_stem"_s);
        int cells = 0;
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            for (int y = lavaLevel; y < roof; ++y) {
                cells += m_content->isSameBlock(chunk.block(x, y, 8), stem) ? 1 : 0;
            }
        }
        return cells;
    }

    // How many plants a chunk holds, and the first one without what carries it.
    struct HeldPlants
    {
        int count = 0;
        QString loose;
    };

    [[nodiscard]] QString looseReason(const QcChunk &chunk, const QcBlockDefinition &plant, int x, int y, int z) const
    {
        const QcBlockId carrier = chunk.block(x, plant.support == QcBlockSupport::Above ? y + 1 : y - 1, z);
        if (carrier == qcAirBlockId) {
            return u"%1 at %2 %3 %4 hangs in the air"_s.arg(plant.name).arg(x).arg(y).arg(z);
        }
        if (!plant.groundBlocks.isEmpty() && !plant.groundBlocks.contains(m_content->block(carrier).name)) {
            return u"%1 at %2 %3 %4 stands on the wrong block"_s.arg(plant.name).arg(x).arg(y).arg(z);
        }
        return {};
    }

    [[nodiscard]] bool isPlant(QcBlockId id) const
    {
        if (id == qcAirBlockId || !m_content->isValidBlock(id)) {
            return false;
        }
        const QcBlockDefinition &definition = m_content->block(id);
        return definition.support != QcBlockSupport::None && !definition.liquid && definition.name != u"qtcraft:fire"_s
               && definition.name != u"qtcraft:soul_fire"_s;
    }

    [[nodiscard]] HeldPlants heldPlantsIn(const QcChunk &chunk) const
    {
        HeldPlants held;
        for (int y = lavaLevel + 1; y < roof; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize && held.loose.isEmpty(); ++x) {
                    if (isPlant(chunk.block(x, y, z))) {
                        ++held.count;
                        held.loose = looseReason(chunk, m_content->block(chunk.block(x, y, z)), x, y, z);
                    }
                }
            }
        }
        return held;
    }

private slots:
    void fiveBiomesShareTheMap_data()
    {
        QTest::addColumn<qint64>("seed");
        QTest::newRow("seed 42") << qint64{42};
        QTest::newRow("seed 7") << qint64{7};
        QTest::newRow("random") << randomSeed();
    }

    void fiveBiomesShareTheMap()
    {
        QFETCH(qint64, seed);
        const std::unique_ptr<QcNetherGenerator> nether = generator(seed);
        QHash<QString, int> columns;
        int total = 0;
        for (int z = -6000; z <= 6000; z += 60) {
            for (int x = -6000; x <= 6000; x += 60) {
                ++columns[nether->biomeAt(x, z)];
                ++total;
            }
        }
        QCOMPARE(columns.size(), 5);
        for (auto it = columns.cbegin(); it != columns.cend(); ++it) {
            const double share = static_cast<double>(it.value()) / total;
            qInfo("%s: %.1f %%", qPrintable(it.key()), 100.0 * share);
            QVERIFY2(share > 0.08 && share < 0.4, qPrintable(it.key()));
        }
    }

    // The spawn search of a nether start looks for these forests (84.7b): they must lie within
    // walking distance of the origin in any world.
    void forestsLieNearTheOrigin()
    {
        for (const qint64 seed : {qint64{1}, qint64{42}, randomSeed()}) {
            const std::unique_ptr<QcNetherGenerator> nether = generator(seed);
            QVERIFY(findBiome(*nether, u"qtcraft:crimson_forest"_s).has_value());
            QVERIFY(findBiome(*nether, u"qtcraft:warped_forest"_s).has_value());
        }
    }

    // A chunk's part of a fungus does not depend on the order of the chunks, and stems stand
    // whole: each block of a stem's top has its cap, wherever the chunk border runs.
    void hugeFungiCrossChunkBorders()
    {
        const std::unique_ptr<QcNetherGenerator> nether = generator(42);
        const auto spot = findBiome(*nether, u"qtcraft:crimson_forest"_s);
        QVERIFY(spot.has_value());
        const int centreX = spot->first >> 4;
        const int centreZ = spot->second >> 4;

        Area area(*nether);
        int borderCells = 0;
        int stems = 0;
        for (int chunkZ = centreZ - 3; chunkZ <= centreZ + 3; ++chunkZ) {
            for (int chunkX = centreX - 3; chunkX <= centreX + 3; ++chunkX) {
                borderCells += capCellsOverEastBorder(area, chunkX, chunkZ);
                stems += stemCellsIn(area.chunk(chunkX, chunkZ));
            }
        }
        QVERIFY2(stems > 0, "no crimson stem in the forest");
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            for (int x = 0; x < QcWorld::chunkSize; ++x) {
                QVERIFY2(everyStemHasItsCap(area, centreX * QcWorld::chunkSize + x, centreZ * QcWorld::chunkSize + z), "a stem ends without a cap");
            }
        }
        QVERIFY2(borderCells > 0, "no cap crosses a chunk border");

        const std::shared_ptr<QcChunk> alone = generator(42)->generate({centreX, centreZ});
        for (int y = 0; y <= roof; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    QCOMPARE(alone->block(x, y, z), area.chunk(centreX, centreZ).block(x, y, z));
                }
            }
        }
    }

    // What the forests put on floors and roofs stays when a block update comes.
    void plantsStandOnWhatCarriesThem_data()
    {
        QTest::addColumn<QString>("biome");
        QTest::newRow("crimson") << u"qtcraft:crimson_forest"_s;
        QTest::newRow("warped") << u"qtcraft:warped_forest"_s;
    }

    void plantsStandOnWhatCarriesThem()
    {
        QFETCH(QString, biome);
        const std::unique_ptr<QcNetherGenerator> nether = generator(42);
        const auto spot = findBiome(*nether, biome);
        QVERIFY(spot.has_value());
        const int centreX = spot->first >> 4;
        const int centreZ = spot->second >> 4;

        int plants = 0;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const std::shared_ptr<QcChunk> chunk = nether->generate({centreX + dx, centreZ + dz});
                const HeldPlants held = heldPlantsIn(*chunk);
                QVERIFY2(held.loose.isEmpty(), qPrintable(held.loose));
                plants += held.count;
            }
        }
        QVERIFY(plants > 50);
    }

    // A pool's cell has rock or more lava on all four sides and below, also across chunk borders,
    // so no lava runs from it, and the deltas open no springs.
    void poolsHoldTheirLava_data()
    {
        QTest::addColumn<qint64>("seed");
        QTest::newRow("seed 42") << qint64{42};
        QTest::newRow("seed 152") << qint64{152};
        QTest::newRow("seed 170") << qint64{170};
        QTest::newRow("random") << randomSeed();
    }

    void poolsHoldTheirLava()
    {
        QFETCH(qint64, seed);
        const std::unique_ptr<QcNetherGenerator> nether = generator(seed);
        const auto spot = findBiome(*nether, u"qtcraft:basalt_deltas"_s);
        QVERIFY(spot.has_value());

        Area area(*nether);
        const QcBlockId lava = block(u"qtcraft:lava"_s);
        const int originX = (spot->first >> 4) * QcWorld::chunkSize;
        const int originZ = (spot->second >> 4) * QcWorld::chunkSize;
        int pools = 0;
        for (int z = originZ - 48; z < originZ + 64; ++z) {
            for (int x = originX - 48; x < originX + 64; ++x) {
                if (nether->biomeAt(x, z) != u"qtcraft:basalt_deltas"_s) {
                    continue;
                }
                for (int y = lavaLevel + 2; y < roof; ++y) {
                    if (area.block(x, y, z) != lava) {
                        continue;
                    }
                    ++pools;
                    QVERIFY(area.block(x, y - 1, z) != qcAirBlockId);
                    for (const auto &[dx, dz] : sides) {
                        QVERIFY2(area.block(x + dx, y, z + dz) != qcAirBlockId, qPrintable(u"open pool at %1 %2 %3"_s.arg(x).arg(y).arg(z)));
                    }
                }
            }
        }
        QVERIFY2(pools > 0, "no pool in the deltas");
    }

    // The seeds of the columns: those of the pools; 238816978 has a fortress right over a column,
    // 1636569419 its first spot of the deltas at the edge of the biome, 1896053293 a row of
    // columns five cells high along a step (decision E-1420).
    void columnSeeds_data()
    {
        poolsHoldTheirLava_data();
        for (const qint64 seed : {qint64{238816978}, qint64{1636569419}, qint64{1896053293}}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The columns of the deltas (decision E-1420) stop with free cells under every roof.
    void columnsLeaveRoomUnderTheRoof_data() { columnSeeds_data(); }
    void columnsLeaveRoomUnderTheRoof()
    {
        QFETCH(qint64, seed);
        const DeltaColumns &seen = columnsOf(seed);
        QVERIFY2(seen.floors > minFloors, qPrintable(u"%1 floor cells in the deltas"_s.arg(seen.floors)));
        QVERIFY2(seen.nearRoof.isEmpty(), qPrintable(seen.nearRoof));
    }

    // Columns build no wall one block thick longer than longestThinWall blocks and at least
    // lowestThinWall high.
    void columnsBuildNoThinWalls_data() { columnSeeds_data(); }
    void columnsBuildNoThinWalls()
    {
        QFETCH(qint64, seed);
        const DeltaColumns &seen = columnsOf(seed);
        QVERIFY2(seen.thinWall.isEmpty(), qPrintable(seen.thinWall));
    }

    // The heights of the columns spread from 1 to the 11 cells of the middle of the highest
    // cluster (10 plus its own cell), short ones more than tall ones.
    void columnHeightsSpread_data() { columnSeeds_data(); }
    void columnHeightsSpread()
    {
        QFETCH(qint64, seed);
        const QMap<int, int> &heights = columnsOf(seed).heights;
        QVERIFY2(!heights.isEmpty(), "no column in the deltas");
        QCOMPARE(heights.firstKey(), 1);
        QVERIFY2(heights.lastKey() >= 8 && heights.lastKey() <= 11, qPrintable(heightsText(heights)));
        QVERIFY2(heights.size() >= 7, qPrintable(heightsText(heights)));
        const auto count = [&heights](int from, int to) { return std::ranges::fold_left(std::views::iota(from, to + 1) | std::views::transform([&](int h) { return heights.value(h); }), 0, std::plus{}); };
        QVERIFY2(count(1, 4) > count(8, 11), qPrintable(heightsText(heights)));
    }

    // Columns cover a share of the floor of the deltas like the role model's: no large flat
    // floor without them, nor a floor full of them.
    void columnsCoverPartOfTheFloor_data() { columnSeeds_data(); }
    void columnsCoverPartOfTheFloor()
    {
        QFETCH(qint64, seed);
        const DeltaColumns &seen = columnsOf(seed);
        QVERIFY(seen.floors > 0);
        const double share = static_cast<double>(seen.covered) / seen.floors;
        QVERIFY2(share >= minCovered && share <= maxCovered, qPrintable(u"%1 of the floor covered"_s.arg(share)));
    }

    // A pool's lava at the edge of a chunk has no opening there to look at.
    void springsStayInsideTheChunk()
    {
        const std::unique_ptr<QcNetherGenerator> nether = generator(2);
        const std::shared_ptr<QcChunk> chunk = nether->generate({-127, 111});
        const QList<QcBlockPos> springs = nether->liquidStartsIn(*chunk);
        for (const QcBlockPos &spring : springs) {
            QCOMPARE(spring.chunk(), chunk->pos());
        }
    }

    void deltasAreDarkRock()
    {
        const std::unique_ptr<QcNetherGenerator> nether = generator(42);
        const auto spot = findBiome(*nether, u"qtcraft:basalt_deltas"_s);
        QVERIFY(spot.has_value());
        const QcChunkPos pos{spot->first >> 4, spot->second >> 4};
        const std::shared_ptr<QcChunk> chunk = nether->generate(pos);

        QHash<QString, int> blocks;
        for (int y = lavaLevel + 8; y < 100; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    const QcBlockId id = chunk->block(x, y, z);
                    if (nether->biomeAt(pos.x * 16 + x, pos.z * 16 + z) == u"qtcraft:basalt_deltas"_s && m_content->isValidBlock(id)) {
                        ++blocks[m_content->block(id).name];
                    }
                }
            }
        }
        QVERIFY(blocks.value(u"qtcraft:basalt"_s) > 0);
        QVERIFY(blocks.value(u"qtcraft:blackstone"_s) > 0);
        QCOMPARE(blocks.value(u"qtcraft:netherrack"_s), 0);
    }
};

QTEST_GUILESS_MAIN(TestNetherForests)
#include "test_nether_forests.moc"
