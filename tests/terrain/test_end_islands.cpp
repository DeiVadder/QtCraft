// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestUtil.h"
#include "worldgen/end/QcEndGenerator.h"
#include "worldgen/end/QcEndMap.h"
#include "worldgen/terrain/QcSimplexNoise.h"

#include <QHash>
#include <QPoint>
#include <QSet>
#include <QTest>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>

using namespace Qt::StringLiterals;

namespace {

// The value a share `t` of the way from `a` to `b`; one operation per statement, so the compiler
// contracts nothing.
double blendOf(double t, double a, double b)
{
    const double step = b - a;
    const double part = t * step;
    return a + part;
}

// The density of the outer islands in one chunk, worked out anew from the corners of the role
// model's cells of 8 × 4 × 8 blocks with no shortcut for the void: blended along x, then z, then y.
class ChunkDensity
{
public:
    ChunkDensity(const QcEndOuterIslands &outer, const QcEndIslandField &field, QcChunkPos pos)
    {
        for (int dz = 0; dz <= 2; ++dz) {
            for (int dx = 0; dx <= 2; ++dx) {
                const int x8 = pos.x * 2 + dx;
                const int z8 = pos.z * 2 + dz;
                for (int level = 0; level < levels; ++level) {
                    m_corners.append(outer.density().at(field.heightAt(x8, z8), x8 * 8, 4 + level * 4, z8 * 8));
                }
            }
        }
    }

    // The density of the block `x`, `y`, `z` of the chunk; -1 outside the corners from 4 to 72.
    [[nodiscard]] double at(int x, int y, int z) const
    {
        if (y < 4 || y >= 72) {
            return -1.0;
        }
        const double tx = (x % 8) / 8.0;
        const double tz = (z % 8) / 8.0;
        const double ty = ((y - 4) % 4) / 4.0;
        const int level = (y - 4) / 4;
        const auto blendXz = [&](int dy) {
            const double north = blendOf(tx, corner(x / 8, z / 8, level + dy), corner(x / 8 + 1, z / 8, level + dy));
            const double south = blendOf(tx, corner(x / 8, z / 8 + 1, level + dy), corner(x / 8 + 1, z / 8 + 1, level + dy));
            return blendOf(tz, north, south);
        };
        return blendOf(ty, blendXz(0), blendXz(1));
    }

private:
    static constexpr int levels = 18;

    [[nodiscard]] double corner(int cx, int cz, int level) const { return m_corners.at((cz * 3 + cx) * levels + level); }

    QList<double> m_corners;
};

// The rock one chunk of the end holds, column by column: rock where the density is above zero
// and the small islands that reach into it, and elsewhere air or the chorus of the highlands
// (decision E-1364).
class ChunkCheck
{
public:
    ChunkCheck(const QcEndGenerator &end, const QcContentRegistry &content, QcChunkPos pos)
        : m_end(end)
        , m_content(content)
        , m_pos(pos)
        , m_field(end.islands().fieldFor(QcXzRect::ofChunk(pos)))
        , m_density(end.islands().outer(), m_field, pos)
        , m_near(end.islands().smallIslandsNear(m_field, pos))
        , m_chunk(end.generate(pos))
    {
    }

    // Checks that the column `x`, `z` of the chunk holds rock exactly where the density is above
    // zero or a small island lies and only air or chorus elsewhere, and that columnAt() names its
    // highest rock.
    void column(int x, int z) const
    {
        const int bx = m_pos.x * 16 + x;
        const int bz = m_pos.z * 16 + z;
        const QcBlockId rock = m_end.blocks().rock();
        int wrong = 0;
        int highest = -1;
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            const bool solid = m_density.at(x, y, z) > 0.0 || floating(bx, bz, y);
            const QcBlockId block = m_chunk->block(x, y, z);
            wrong += (solid ? block == rock : open(block)) ? 0 : 1;
            highest = solid ? y : highest;
        }
        QVERIFY2(wrong == 0, qPrintable(u"%1 wrong blocks at %2 %3"_s.arg(wrong).arg(bx).arg(bz)));
        const std::optional<QcEndColumn> column = m_end.islands().columnAt(m_field, bx, bz);
        QCOMPARE(column.has_value(), highest >= 0);
        if (!column) {
            return;
        }
        QCOMPARE(column->top, highest + 1);
        QCOMPARE(m_chunk->block(x, column->bottom, z), rock);
    }

private:
    // Whether `block` is open space: air, or a stem or flower of chorus, which grows on the rock.
    [[nodiscard]] bool open(QcBlockId block) const { return block == qcAirBlockId || m_content.block(block).chorus.isChorus(); }

    // Whether a small island holds the block `bx`, `y`, `bz`.
    [[nodiscard]] bool floating(int bx, int bz, int y) const
    {
        return std::ranges::any_of(m_near, [&](const QcEndSmallIsland &island) {
            const std::optional<QcEndColumn> part = island.columnAt(bx, bz);
            return part && y >= part->bottom && y < part->top;
        });
    }

    const QcEndGenerator &m_end;
    const QcContentRegistry &m_content;
    QcChunkPos m_pos;
    QcEndIslandField m_field;
    ChunkDensity m_density;
    QList<QcEndSmallIsland> m_near;
    std::shared_ptr<QcChunk> m_chunk;
};

// The rock of the outer islands in a square of columns round the point of an island, block by
// block, and the measures of its shape.
class IslandShape
{
public:
    static constexpr int radius = 56;
    static constexpr int side = 2 * radius + 1;
    // The height at which sideWalls() looks for the sides: between the slides, where the density
    // of the role model has no slide of its own.
    static constexpr int middleHeight = 44;

    IslandShape(const QcEndOuterIslands &outer, const QcEndIslandField &field, QPoint middle)
    {
        const QcXzRect area{middle.x() - radius, middle.y() - radius, middle.x() + radius, middle.y() + radius};
        const QcEndRockGrid grid = outer.rockFor(field, area);
        for (int z = area.minZ; z <= area.maxZ; ++z) {
            for (int x = area.minX; x <= area.maxX; ++x) {
                m_columns.append(grid.columnAt(x, z));
            }
        }
        for (int y = 0; y < QcEndDensity::highestY; ++y) {
            m_widths.append(static_cast<int>(std::ranges::count_if(m_columns, [y](const QcEndRockColumn &column) { return column.solidAt(y); })));
        }
    }

    // How many blocks of the layer `y` are rock.
    [[nodiscard]] int width(int y) const { return m_widths.value(y); }
    // The layer with the most rock, the highest of equals.
    [[nodiscard]] int widestLayer() const
    {
        int widest = 0;
        for (int y = 0; y < QcEndDensity::highestY; ++y) {
            widest = width(y) >= width(widest) ? y : widest;
        }
        return widest;
    }
    // The lowest layer with rock; highestY for none.
    [[nodiscard]] int lowestLayer() const
    {
        const auto first = std::ranges::find_if(std::as_const(m_widths), [](int width) { return width > 0; });
        return first == m_widths.cend() ? QcEndDensity::highestY : static_cast<int>(first - m_widths.cbegin());
    }

    // Whether every layer below the widest one holds no more rock than the one above it, but for
    // a fiftieth of the widest (the noise may bulge a layer a little).
    [[nodiscard]] bool tapers() const
    {
        const int widest = widestLayer();
        const int slack = width(widest) / 50;
        for (int y = widest - 1; y >= 0; --y) {
            if (width(y) > width(y + 1) + slack) {
                return false;
            }
        }
        return true;
    }

    // For each column on a side of the rock at middleHeight (rock beside air there): the most
    // blocks one above the other that are rock beside air on the same side, its tallest vertical
    // wall.
    [[nodiscard]] QList<int> sideWalls() const
    {
        QList<int> walls;
        for (int z = 1; z < side - 1; ++z) {
            for (int x = 1; x < side - 1; ++x) {
                int tallest = 0;
                for (const QPoint step : {QPoint{1, 0}, QPoint{-1, 0}, QPoint{0, 1}, QPoint{0, -1}}) {
                    tallest = std::max(tallest, wallAt(x, z, step));
                }
                if (tallest > 0) {
                    walls.append(tallest);
                }
            }
        }
        return walls;
    }

    // The height of the first air above the highest rock of the column `x`, `z` of the square
    // (from its north-west corner); 0 for none.
    [[nodiscard]] int topAt(int x, int z) const
    {
        const std::optional<QcEndColumn> run = column(x, z).topRun();
        return run ? run->top : 0;
    }

private:
    [[nodiscard]] const QcEndRockColumn &column(int x, int z) const { return m_columns.at(z * side + x); }

    // The tallest wall of the column `x`, `z` towards `step`, if it has a side there at
    // middleHeight; 0 otherwise.
    [[nodiscard]] int wallAt(int x, int z, QPoint step) const
    {
        const QcEndRockColumn &here = column(x, z);
        const QcEndRockColumn &beside = column(x + step.x(), z + step.y());
        const auto wall = [&](int y) { return here.solidAt(y) && !beside.solidAt(y); };
        if (!wall(middleHeight)) {
            return 0;
        }
        int bottom = middleHeight;
        while (wall(bottom - 1)) {
            --bottom;
        }
        int top = middleHeight;
        while (wall(top + 1)) {
            ++top;
        }
        return top - bottom + 1;
    }

    QList<QcEndRockColumn> m_columns;
    QList<int> m_widths;
};

} // namespace

// The outer islands of the end (stage 92.1, decisions E-1350 to E-1352): the empty ring round the
// main island, the island function of the role model beyond it, the biomes of the chunks, the
// small floating islands and the map. Fixed seeds plus a random one per run (decision E-846), in
// the log; QC_TEST_SEED sets it.
class TestEndIslands : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    // The shapes of islandShapes() by seed.
    QHash<qint64, QList<IslandShape>> m_shapes;

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    // 1985989006 has a top of 17 in the east band, 1221228542 one of 18 in the north-west
    // (decision E-1410); 317227942 a city in a north-western chunk of chunksFollowTheDensity()
    // (decision E-1411).
    static std::array<qint64, 7> seeds()
    {
        return {qint64{1}, qint64{42}, qint64{20261113}, qint64{1985989006}, qint64{1221228542}, qint64{317227942}, randomSeed()};
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : seeds()) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The seeds for both bands: east of the middle and in the north-west.
    static void addSeedsAndBands()
    {
        QTest::addColumn<qint64>("seed");
        QTest::addColumn<bool>("negative");
        for (const qint64 seed : seeds()) {
            QTest::addRow("seed %lld east", static_cast<long long>(seed)) << seed << false;
            QTest::addRow("seed %lld north-west", static_cast<long long>(seed)) << seed << true;
        }
    }

    [[nodiscard]] QcEndGenerator generator(qint64 seed) const { return QcEndGenerator(m_content, seed); }

    // The chunks of a band beyond the ring: east of the middle from chunk 66 to 129 along x and
    // -32 to 31 along z; `negative` in the north-west from -130 to -67 along both, where the role
    // model's division and remainder round towards zero.
    static QcXzRect bandChunks(bool negative) { return negative ? QcXzRect{-130, -130, -67, -67} : QcXzRect{66, -32, 129, 31}; }

    // The columns of the band.
    static QcXzRect band(bool negative = false)
    {
        const QcXzRect chunks = bandChunks(negative);
        return {chunks.minX * 16, chunks.minZ * 16, (chunks.maxX + 1) * 16 - 1, (chunks.maxZ + 1) * 16 - 1};
    }

    // The role model's island value at the point `x8`, `z8` from the cells of `field` that bear an
    // island, worked out anew; one operation per statement, so the compiler contracts nothing.
    static double expectedHeight(const QcEndIslandField &field, int x8, int z8)
    {
        double height = -100.0;
        for (int m = -12; m <= 12; ++m) {
            for (int n = -12; n <= 12; ++n) {
                const int o = x8 / 2 + m;
                const int p = z8 / 2 + n;
                if (!field.bearsIsland(o, p)) {
                    continue;
                }
                const auto steepness = static_cast<double>((std::abs(qint64{o}) * 3439 + std::abs(qint64{p}) * 147) % 13 + 9);
                const auto dx = static_cast<double>(x8 % 2 - m * 2);
                const auto dz = static_cast<double>(z8 % 2 - n * 2);
                const double fall = std::sqrt(dx * dx + dz * dz) * steepness;
                height = std::max(height, std::clamp(100.0 - fall, -100.0, 80.0));
            }
        }
        return height;
    }

    // Whether no end city reaches into the chunk `pos`: the checks of the density take only
    // chunks without one, as a city stands on the rock (decision E-1411).
    static bool withoutCity(const QcEndGenerator &end, QcChunkPos pos) { return end.structuresTouching(pos).isEmpty(); }

    // Checks that the chunk `pos` holds rock exactly where the density is above zero or a small
    // island lies.
    void verifyChunk(const QcEndGenerator &end, QcChunkPos pos) const
    {
        const ChunkCheck check(end, *m_content, pos);
        for (int x = 0; x < 16; ++x) {
            for (int z = 0; z < 16; ++z) {
                check.column(x, z);
                if (QTest::currentTestFailed()) {
                    return;
                }
            }
        }
    }

    // Whether `chunk` holds a stem or flower of chorus.
    [[nodiscard]] bool holdsChorus(const QcChunk &chunk) const
    {
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            for (int z = 0; z < 16; ++z) {
                for (int x = 0; x < 16; ++x) {
                    if (m_content->block(chunk.block(x, y, z)).chorus.isChorus()) {
                        return true;
                    }
                }
            }
        }
        return false;
    }

    // The first column of the chunk `pos` that a small island of a chunk beside it covers.
    static std::optional<QcBlockPos> crossingIsland(const QcEndGenerator &end, const QcEndIslandField &field, QcChunkPos pos)
    {
        constexpr int reach = QcEndSmallIslands::reach;
        const QList<QcEndSmallIsland> nearby = end.islands().smallIslandsNear(field, pos);
        for (const QcEndSmallIsland &island : nearby) {
            if (island.top.chunk() == pos) {
                continue;
            }
            for (int dx = -reach; dx <= reach; ++dx) {
                for (int dz = -reach; dz <= reach; ++dz) {
                    const QcBlockPos at{island.top.x + dx, island.top.y, island.top.z + dz};
                    if (at.chunk() == pos && island.columnAt(at.x, at.z)) {
                        return at;
                    }
                }
            }
        }
        return std::nullopt;
    }

    // The points of the islands of the east band, in blocks, whose squares of IslandShape lie
    // in it.
    static QList<QPoint> islandPoints(const QcEndIslandField &field)
    {
        const QcXzRect chunks = bandChunks(false);
        QList<QPoint> points;
        for (int o = chunks.minX + 4; o <= chunks.maxX - 4; ++o) {
            for (int p = chunks.minZ + 4; p <= chunks.maxZ - 4; ++p) {
                if (field.bearsIsland(o, p)) {
                    points.append({16 * o, 16 * p});
                }
            }
        }
        return points;
    }

    // The shapes of the islands of the east band of `seed`, worked out once for the tests of
    // their shape.
    const QList<IslandShape> &islandShapes(qint64 seed)
    {
        if (const auto kept = m_shapes.constFind(seed); kept != m_shapes.cend()) {
            return *kept;
        }
        const QcEndGenerator end = generator(seed);
        const QcEndIslandField field = end.islands().fieldFor(band());
        QList<IslandShape> shapes;
        const QList<QPoint> points = islandPoints(field);
        for (const QPoint point : points) {
            shapes.append(IslandShape(end.islands().outer(), field, point));
        }
        return *m_shapes.insert(seed, shapes);
    }

    // The spread of the tops on circles round the middle of `shape`, from 8 to 40 blocks out:
    // the highest less the lowest top of each circle that lies mostly on the top of the island.
    static QList<int> topSpreads(const IslandShape &shape)
    {
        constexpr int steps = 64;
        QList<int> spreads;
        for (int radius = 8; radius <= 40; radius += 4) {
            QList<int> tops;
            for (int step = 0; step < steps; ++step) {
                const double angle = step * 2.0 * std::numbers::pi / steps;
                const int x = IslandShape::radius + static_cast<int>(std::lround(radius * std::cos(angle)));
                const int z = IslandShape::radius + static_cast<int>(std::lround(radius * std::sin(angle)));
                const int top = shape.topAt(x, z);
                if (top >= 56) {
                    tops.append(top);
                }
            }
            if (tops.size() >= steps * 3 / 4) {
                spreads.append(std::ranges::max(tops) - std::ranges::min(tops));
            }
        }
        return spreads;
    }

private slots:
    // The simplex noise is deterministic, lies within [-1, 1] and is not zero at whole numbers.
    void theSimplexNoiseCountsAtWholeNumbers()
    {
        const QcSimplexNoise noise(7);
        const QcSimplexNoise again(7);
        const QcSimplexNoise other(8);
        int below = 0;
        int differs = 0;
        constexpr int side = 200;
        for (int x = 0; x < side; ++x) {
            for (int z = 0; z < side; ++z) {
                const double value = noise.noise2(x, z);
                QVERIFY(value >= -1.0 && value <= 1.0);
                QCOMPARE(value, again.noise2(x, z));
                differs += value != other.noise2(x, z) ? 1 : 0;
                below += value < -0.9 ? 1 : 0;
            }
        }
        QVERIFY(differs > side * side * 9 / 10);
        // The role model's islands: a few in a hundred cells.
        qInfo("cells below -0.9: %d of %d", below, side * side);
        QVERIFY2(below > side * side / 400 && below < side * side / 20, qPrintable(QString::number(below)));
    }

    // Nothing lies between the main island and 840 blocks from the middle: the points of the
    // islands lie more than 1024 blocks out, and their density reaches less than 22 points of 8
    // blocks inwards ((100 + 8 + 0.825 · 128) / 9 for the gentlest fall and the strongest noise).
    void theRingStaysEmpty_data() { addSeeds(); }
    void theRingStaysEmpty()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        for (int distance = QcEndIslands::outerRadius; distance < 840; distance += 7) {
            for (int step = 0; step < 24; ++step) {
                const double angle = step * 2.0 * std::numbers::pi / 24.0 + distance;
                const int x = static_cast<int>(std::lround(distance * std::cos(angle)));
                const int z = static_cast<int>(std::lround(distance * std::sin(angle)));
                QVERIFY2(!end.islands().columnAt(x, z), qPrintable(u"rock at %1 %2"_s.arg(x).arg(z)));
            }
        }
        const QcEndIslandField field = end.islands().fieldFor({-1024, -1024, 1023, 1023});
        for (int o = -64; o <= 64; ++o) {
            for (int p = -64; p <= 64; ++p) {
                QVERIFY(o * o + p * p > 4096 || !field.bearsIsland(o, p));
            }
        }
        QVERIFY(field.islandCount() > 0);
    }

    // Beyond the ring the islands come with tops between the slides and deep middles; a column
    // alone, with the field of its region, says what the field of the band says.
    void outerIslandsLieBeyondTheRing_data() { addSeedsAndBands(); }
    void outerIslandsLieBeyondTheRing()
    {
        QFETCH(qint64, seed);
        QFETCH(bool, negative);
        const QcEndGenerator end = generator(seed);
        const QcXzRect area = band(negative);
        const QcEndIslandField field = end.islands().fieldFor(area);
        int columns = 0;
        int lowestTop = 1000;
        int highestTop = 0;
        int deepest = 1000;
        // Every twelfth column: they fall on every place within the cells of 8 blocks.
        int sampled = 0;
        for (int x = area.minX; x <= area.maxX; x += 12) {
            for (int z = area.minZ; z <= area.maxZ; z += 12) {
                ++sampled;
                const std::optional<QcEndColumn> column = end.islands().columnAt(field, x, z);
                if (!column) {
                    continue;
                }
                ++columns;
                QVERIFY(column->bottom >= QcEndDensity::lowestY && column->bottom < column->top);
                lowestTop = std::min(lowestTop, column->top);
                highestTop = std::max(highestTop, column->top);
                deepest = std::min(deepest, column->bottom);
                // The column alone, with the field of its region, says the same.
                const std::optional<QcEndColumn> alone = end.islands().columnAt(x, z);
                QVERIFY(alone);
                QCOMPARE(alone->top, column->top);
                QCOMPARE(alone->bottom, column->bottom);
            }
        }
        qInfo("%d columns of %d, tops %d to %d, deepest %d", columns, sampled, lowestTop, highestTop, deepest);
        QVERIFY2(columns > sampled / 50, qPrintable(QString::number(columns)));
        // The role model's bottom slide sets the lowest top, not a height the islands keep to:
        // rock needs a density above zero at a corner, which the slide allows from
        // QcEndDensity::lowestRockY up (role model, with its larger noise: from 8 up; E-1410).
        QVERIFY(lowestTop > QcEndDensity::lowestRockY && highestTop <= QcEndDensity::highestY);
        QVERIFY(deepest < 16);
    }

    // The density never rises above zero in a corner column that QcEndDensity::mayHoldRock()
    // rules out, so a chunk or column of such corners may skip the noise; the base noise stays
    // within 0.75 · 1.04.
    void theVoidHoldsNoRock_data() { addSeeds(); }
    void theVoidHoldsNoRock()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        const QcEndDensity &density = end.islands().outer().density();
        QVERIFY(!QcEndDensity::mayHoldRock(QcEndIslandField::lowest));
        QVERIFY(!QcEndDensity::mayHoldRock(-97.7));
        QVERIFY(QcEndDensity::mayHoldRock(-97.5));
        double highestVoid = -1.0;
        double strongest = 0.0;
        for (int x = 1040; x < 1040 + 64 * 40; x += 40) {
            for (int z = -1280; z < 1280; z += 40) {
                const QcEndDensity::Levels levels = density.cornerAt(-97.7, x, z);
                highestVoid = std::max(highestVoid, std::ranges::max(levels));
                // At 44 neither slide works, and an island value of 8 adds nothing: the noise alone.
                strongest = std::max(strongest, std::abs(density.at(8.0, x, 44, z)));
            }
        }
        qInfo("highest density beside the void %.4f, strongest base noise %.4f", highestVoid, strongest);
        QVERIFY(highestVoid <= 0.0);
        QVERIFY(strongest > 0.2 && strongest < 0.75 * 1.04);
    }

    // A chunk holds rock exactly where the density interpolated between the corners of its cells
    // is above zero, and the void elsewhere; a small island of a chunk beside it reaches across the
    // border.
    void chunksFollowTheDensity_data() { addSeedsAndBands(); }
    void chunksFollowTheDensity()
    {
        QFETCH(qint64, seed);
        QFETCH(bool, negative);
        const QcEndGenerator end = generator(seed);
        const QcXzRect chunks = bandChunks(negative);
        int checked = 0;
        for (int cx = chunks.minX; cx <= chunks.maxX && checked < 6; cx += 3) {
            const QcChunkPos pos{cx, (chunks.minZ + chunks.maxZ) / 2 + cx % 7};
            const QcEndIslandField field = end.islands().fieldFor(QcXzRect::ofChunk(pos));
            if (!end.islands().columnAt(field, pos.x * 16 + 8, pos.z * 16 + 8) || !withoutCity(end, pos)) {
                continue;
            }
            ++checked;
            verifyChunk(end, pos);
            if (QTest::currentTestFailed()) {
                return;
            }
        }
        QVERIFY(checked > 0);

        const QcEndIslandField field = end.islands().fieldFor(band(negative));
        std::optional<QcBlockPos> crossing;
        QcChunkPos pos;
        for (int cx = chunks.minX + 1; cx < chunks.maxX && !crossing; ++cx) {
            for (int cz = chunks.minZ + 1; cz < chunks.maxZ && !crossing; ++cz) {
                pos = {cx, cz};
                crossing = withoutCity(end, pos) ? crossingIsland(end, field, pos) : std::nullopt;
            }
        }
        QVERIFY(crossing);
        qInfo("a small island reaches into chunk %d %d at %d %d %d", pos.x, pos.z, crossing->x, crossing->y, crossing->z);
        QCOMPARE(end.generate(pos)->block(crossing->localX(), crossing->y, crossing->localZ()), end.blocks().rock());
        verifyChunk(end, pos);
    }

    // The chorus of the highlands (decision E-1364) grows on the rock and leaves it whole: the
    // first highland chunk of the band with chorus holds rock exactly where the density says and
    // only air or chorus elsewhere.
    void chorusLeavesTheRock_data() { addSeeds(); }
    void chorusLeavesTheRock()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        const QcXzRect chunks = bandChunks(false);
        for (int cx = chunks.minX; cx <= chunks.maxX; ++cx) {
            for (int cz = chunks.minZ; cz <= chunks.maxZ; ++cz) {
                if (end.islands().biomeAt(cx * 16, cz * 16) != QcEndChorus::biome || !withoutCity(end, {cx, cz})
                    || !holdsChorus(*end.generate({cx, cz}))) {
                    continue;
                }
                qInfo("chorus in chunk %d %d", cx, cz);
                verifyChunk(end, {cx, cz});
                return;
            }
        }
        QFAIL("no chorus in the band");
    }

    // The same seed makes the same chunks in any order; another seed other islands.
    void theSeedDecides()
    {
        const QcEndGenerator first = generator(randomSeed());
        const QcEndGenerator second = generator(randomSeed());
        const QcEndGenerator other = generator(randomSeed() + 1);
        const QList<QcChunkPos> chunks{{70, 0}, {-90, 12}, {5, 100}, {120, -120}, {71, 0}};
        QList<std::shared_ptr<QcChunk>> forwards;
        for (const QcChunkPos pos : chunks) {
            forwards.append(first.generate(pos));
        }
        for (qsizetype i = chunks.size() - 1; i >= 0; --i) {
            QVERIFY(QcTestUtil::sameBlocks(*forwards.at(i), *second.generate(chunks.at(i))));
        }
        int same = 0;
        const QcXzRect area = band();
        const QcEndIslandField a = first.islands().fieldFor(area);
        const QcEndIslandField b = other.islands().fieldFor(area);
        int columns = 0;
        for (int x = area.minX; x <= area.maxX; x += 8) {
            for (int z = area.minZ; z <= area.maxZ; z += 8) {
                const bool here = first.islands().columnAt(a, x, z).has_value();
                columns += here ? 1 : 0;
                same += here && other.islands().columnAt(b, x, z).has_value() ? 1 : 0;
            }
        }
        QVERIFY(same < columns);
    }

    // An island's own point gets 80; every point the highest of 100 - distance · g of the islands
    // within 12 cells, as in the role model, on both sides of zero.
    void theIslandFunctionIsTheRoleModels_data()
    {
        QTest::addColumn<bool>("negative");
        QTest::addRow("east") << false;
        QTest::addRow("north-west") << true;
    }
    void theIslandFunctionIsTheRoleModels()
    {
        QFETCH(bool, negative);
        const QcEndGenerator end = generator(42);
        const QcXzRect chunks = bandChunks(negative);
        const QcEndIslandField field = end.islands().fieldFor(band(negative));
        int found = 0;
        // The cells of the band, away from its edges so that all islands within reach are in the field.
        for (int o = chunks.minX + 13; o < chunks.maxX - 13 && found < 5; ++o) {
            for (int p = chunks.minZ + 13; p < chunks.maxZ - 13 && found < 5; ++p) {
                if (!field.bearsIsland(o, p)) {
                    continue;
                }
                ++found;
                QCOMPARE(field.heightAt(2 * o, 2 * p), 80.0);
                for (const QPoint step : {QPoint{1, 0}, QPoint{0, -1}, QPoint{3, -5}, QPoint{-7, 2}, QPoint{12, 0}, QPoint{-13, 9}, QPoint{24, 1}}) {
                    const int x8 = 2 * o + step.x();
                    const int z8 = 2 * p + step.y();
                    const double expected = expectedHeight(field, x8, z8);
                    QVERIFY2(field.heightAt(x8, z8) == expected, qPrintable(u"%1 %2: %3, not %4"_s.arg(x8).arg(z8).arg(field.heightAt(x8, z8)).arg(expected)));
                }
            }
        }
        QVERIFY(found > 0);
        QCOMPARE(field.heightAt(0, 0), -100.0);
    }

    // Below its widest layer an island narrows layer by layer, as the bottom slide of the role
    // model draws it, down to an underside below 16 of at most a fifth of the widest layer.
    void undersidesTaper_data() { addSeeds(); }
    void undersidesTaper()
    {
        QFETCH(qint64, seed);
        const QList<IslandShape> &shapes = islandShapes(seed);
        int tapering = 0;
        int hanging = 0;
        for (const IslandShape &shape : shapes) {
            tapering += shape.tapers() ? 1 : 0;
            const int lowest = shape.lowestLayer();
            hanging += lowest <= 16 && shape.width(lowest) * 5 <= shape.width(shape.widestLayer()) ? 1 : 0;
        }
        qInfo("%d islands, %d tapering, %d hanging below 16", static_cast<int>(shapes.size()), tapering, hanging);
        QVERIFY(shapes.size() >= 8);
        QVERIFY(static_cast<qsizetype>(tapering) * 10 >= shapes.size() * 9);
        QVERIFY(static_cast<qsizetype>(hanging) * 10 >= shapes.size() * 9);
    }

    // The sides are no sheer walls: of the columns on a side at the middle height, at most a
    // quarter has a vertical wall taller than 16 blocks and at most one in twenty one taller than
    // 24 (in columns of rock every side ran from the top to the bottom).
    void sidesAreNoSheerWalls_data() { addSeeds(); }
    void sidesAreNoSheerWalls()
    {
        QFETCH(qint64, seed);
        const QList<IslandShape> &shapes = islandShapes(seed);
        QList<int> walls;
        for (const IslandShape &shape : shapes) {
            walls.append(shape.sideWalls());
        }
        const auto taller = [&walls](int height) { return std::ranges::count_if(std::as_const(walls), [height](int wall) { return wall > height; }); };
        qInfo("%d columns on a side, %d with a wall over 16, %d over 24", static_cast<int>(walls.size()), static_cast<int>(taller(16)), static_cast<int>(taller(24)));
        QVERIFY(walls.size() > 1000);
        QVERIFY(taller(16) * 4 <= walls.size());
        QVERIFY(taller(24) * 20 <= walls.size());
    }

    // The tops rise and fall with the 3D noise instead of stepping down in rings round an
    // island's middle: on circles round it the tops differ by 2 blocks or more on half of them and
    // by 3 or more on a fifth.
    void topsHaveNoRings_data() { addSeeds(); }
    void topsHaveNoRings()
    {
        QFETCH(qint64, seed);
        const QList<IslandShape> &shapes = islandShapes(seed);
        QList<int> spreads;
        for (const IslandShape &shape : shapes) {
            spreads.append(topSpreads(shape));
        }
        const auto atLeast = [&spreads](int blocks) { return std::ranges::count_if(std::as_const(spreads), [blocks](int spread) { return spread >= blocks; }); };
        qInfo("%d circles, %d with tops 2 apart, %d 3 apart", static_cast<int>(spreads.size()), static_cast<int>(atLeast(2)), static_cast<int>(atLeast(3)));
        QVERIFY(spreads.size() > 50);
        QVERIFY(atLeast(2) * 2 >= spreads.size());
        QVERIFY(atLeast(3) * 5 >= spreads.size());
    }

    // Chunks within 64 of the middle are the_end; beyond, the island value at the middle of the
    // chunk chooses highlands (above 40), midlands (0 to 40), barrens (-20 to 0) or small islands.
    void biomesFollowTheIslandValue_data() { addSeedsAndBands(); }
    void biomesFollowTheIslandValue()
    {
        QFETCH(qint64, seed);
        QFETCH(bool, negative);
        const QcEndGenerator end = generator(seed);
        QCOMPARE(end.biomeAt(0, 0), u"qtcraft:the_end"_s);
        QCOMPARE(end.biomeAt(1023, 0), u"qtcraft:the_end"_s);
        QCOMPARE(end.biomeAt(724, 724), u"qtcraft:the_end"_s);
        QCOMPARE(end.biomeAt(-1024, 0), u"qtcraft:the_end"_s);
        const QcXzRect chunks = bandChunks(negative);
        const QcEndIslandField field = end.islands().fieldFor(band(negative));
        QSet<QString> seen;
        for (int cx = chunks.minX; cx <= chunks.maxX; ++cx) {
            for (int cz = chunks.minZ; cz <= chunks.maxZ; ++cz) {
                const double value = field.heightAt(2 * cx + 1, 2 * cz + 1);
                const QcEndBiome expected = value > 40.0 ? QcEndBiome::Highlands
                    : value >= 0.0                       ? QcEndBiome::Midlands
                    : value >= -20.0                     ? QcEndBiome::Barrens
                                                         : QcEndBiome::SmallIslands;
                const QcEndBiome biome = QcEndIslands::biomeAt(field, cx * 16 + 5, cz * 16 + 11);
                QCOMPARE(biome, expected);
                QCOMPARE(QcEndIslands::biomeAt(field, cx * 16, cz * 16), biome);
                // The column alone, with the field of its region, says the same.
                QCOMPARE(end.biomeAt(cx * 16 + 15, cz * 16 + 2), QcEndGenerator::biomeName(biome));
                seen.insert(QcEndGenerator::biomeName(biome));
            }
        }
        QCOMPARE(seen.size(), 4);
        for (const QString &name : std::as_const(seen)) {
            const auto *definition = m_content->worldgen().biome(name);
            QVERIFY2(definition, qPrintable(name));
            QCOMPARE(definition->dimension, u"qtcraft:end"_s);
        }
    }

    // Small islands lie only in chunks of their biome, from 55 to 70 high, with narrowing layers.
    void smallIslandsFloatInTheirBiome_data() { addSeeds(); }
    void smallIslandsFloatInTheirBiome()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        const QcXzRect area = band();
        const QcEndIslandField field = end.islands().fieldFor(area);
        int biomeChunks = 0;
        int islands = 0;
        for (int cx = 67; cx < 129; ++cx) {
            for (int cz = -31; cz < 31; ++cz) {
                const QcChunkPos pos{cx, cz};
                const bool ofTheBiome = QcEndIslands::biomeAt(field, cx * 16, cz * 16) == QcEndBiome::SmallIslands;
                biomeChunks += ofTheBiome ? 1 : 0;
                const QList<QcEndSmallIsland> nearby = end.islands().smallIslandsNear(field, pos);
                for (const QcEndSmallIsland &island : nearby) {
                    QVERIFY(island.top.y >= 55 && island.top.y <= 70);
                    QVERIFY(!island.radii.isEmpty() && island.radii.first() >= 4.0 && island.radii.first() <= 6.0);
                    QVERIFY(std::ranges::is_sorted(island.radii, std::greater<>()));
                    QCOMPARE(QcEndIslands::biomeAt(field, island.top.x, island.top.z), QcEndBiome::SmallIslands);
                    const std::optional<QcEndColumn> middle = island.columnAt(island.top.x, island.top.z);
                    QVERIFY(middle && middle->top == island.top.y + 1);
                    QCOMPARE(middle->top - middle->bottom, static_cast<int>(island.radii.size()));
                    QVERIFY(!island.columnAt(island.top.x + 8, island.top.z));
                    if (island.top.chunk() == pos) {
                        ++islands;
                    }
                }
            }
        }
        // One chunk in 14 with 1.25 islands on average.
        qInfo("%d small islands in %d chunks of their biome", islands, biomeChunks);
        QVERIFY(biomeChunks > 100);
        QVERIFY2(islands > biomeChunks / 30 && islands < biomeChunks / 5, qPrintable(QString::number(islands)));
    }

    // The map of an area beyond the ring shows the columns and biomes the generator makes.
    void theMapShowsTheOuterIslands()
    {
        const QcEndGenerator end = generator(randomSeed());
        const QcBiomeMap::Area area{1600, 0, 512, 8};
        const std::optional<QcBiomeMap> map = QcEndMap::sample(end, *m_content, area);
        QVERIFY(map);
        const auto &biomes = m_content->worldgen().biomes();
        QSet<QString> shown;
        int land = 0;
        for (int z = 0; z < map->size(); z += 3) {
            for (int x = 0; x < map->size(); x += 3) {
                const QcBiomeMap::Cell cell = map->cell(x, z);
                const std::optional<QcEndColumn> column = end.islands().columnAt(area.blockX(x), area.blockZ(z));
                QCOMPARE(cell.water == QcBiomeMap::Water::Land, column.has_value());
                if (!column) {
                    continue;
                }
                ++land;
                QCOMPARE(cell.height, column->top);
                QCOMPARE(biomes.at(cell.biome).name, end.biomeAt(area.blockX(x), area.blockZ(z)));
                shown.insert(biomes.at(cell.biome).name);
            }
        }
        QVERIFY(land > 0);
        QVERIFY2(shown.contains(u"qtcraft:end_highlands"_s), qPrintable(QStringList(shown.cbegin(), shown.cend()).join(u", "_s)));
    }
};

QTEST_GUILESS_MAIN(TestEndIslands)
#include "test_end_islands.moc"
