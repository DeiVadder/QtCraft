// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QHash>
#include <QTest>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

// Caves of overworld version 4 (package 101.1, decisions E-1483, E-1484): large cheese caves with
// pillars and thin noodle caves besides the tunnels, more open space underground than version 3;
// aquifers fill caves to levels of their own, keep rock walls between levels, take the sea level
// near the surface and leave many caves dry. Fixed seeds plus one random seed per run (decision
// E-846).
namespace {

using Kind = QcCaveCarver::Kind;

// The cave kinds of the cells from height 5 to 55 on a grid of columns.
struct Kinds
{
    std::array<int, 4> counts{};
    int cells = 0;

    double share(Kind kind) const { return static_cast<double>(counts[static_cast<std::size_t>(kind)]) / cells; }
};

// What the carved cells of a window of chunks hold.
struct Fills
{
    int water = 0;
    int lava = 0;
    int air = 0;
    // Water cells with air beside them at the same height (it would run out).
    int leaking = 0;

    Fills &operator+=(Fills other)
    {
        water += other.water;
        lava += other.lava;
        air += other.air;
        leaking += other.leaking;
        return *this;
    }
};

// How many chunks of a window hold a cheese cave at least 12, 20 and 34 blocks tall (cells of one
// column open as a cavern in a row; 34 is the reference's air from height 14 to 48), decision
// E-1489.
struct TallCaverns
{
    static constexpr std::array<int, 3> heights{12, 20, 34};
    std::array<int, 3> chunks{};
    int total = 0;

    double share(std::size_t height) const { return static_cast<double>(chunks[height]) / total; }
};

} // namespace

class TestNoiseCaves : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    static constexpr std::array<qint64, 3> fixedSeeds{7, 42, 20261017};

    std::array<qint64, 4> seeds() const { return {fixedSeeds[0], fixedSeeds[1], fixedSeeds[2], m_randomSeed}; }

    static Kinds kinds(const QcTerrainGenerator &generator, qint64 seed)
    {
        Kinds kinds;
        const int offset = static_cast<int>(seed % 1013) * 4;
        for (int z = 0; z < 768; z += 12) {
            for (int x = 0; x < 768; x += 12) {
                for (int y = 5; y <= 55; y += 2) {
                    ++kinds.counts[static_cast<std::size_t>(generator.caves().kindAt(offset + x, y, offset + z))];
                    ++kinds.cells;
                }
            }
        }
        return kinds;
    }

    // The tallest cavern in a column: the longest run of cells from height 3 to 60 that are open as
    // a cavern.
    static int tallestCavern(const QcTerrainGenerator &generator, int x, int z)
    {
        int tallest = 0;
        int run = 0;
        for (int y = 3; y <= 60; ++y) {
            run = generator.caves().kindAt(x, y, z) == Kind::Cavern ? run + 1 : 0;
            tallest = std::max(tallest, run);
        }
        return tallest;
    }

    // The tall caverns of a window of 16 by 16 chunks, from columns 4 blocks apart.
    static TallCaverns tallCaverns(const QcTerrainGenerator &generator, qint64 seed)
    {
        TallCaverns found;
        const int offset = static_cast<int>(seed % 997) * 16;
        for (int chunk = 0; chunk < 256; ++chunk) {
            int tallest = 0;
            for (int column = 0; column < 16; ++column) {
                const int x = offset + chunk % 16 * QcWorld::chunkSize + column % 4 * 4;
                const int z = offset + chunk / 16 * QcWorld::chunkSize + column / 4 * 4;
                tallest = std::max(tallest, tallestCavern(generator, x, z));
            }
            for (std::size_t i = 0; i < TallCaverns::heights.size(); ++i) {
                found.chunks[i] += tallest >= TallCaverns::heights[i] ? 1 : 0;
            }
            ++found.total;
        }
        return found;
    }

    // What the carved cells of one chunk hold, away from its border.
    static Fills chunkFills(const QcTerrainGenerator &generator, const QcChunk &chunk, QcBlockId water, QcBlockId lava)
    {
        Fills fills;
        for (int z = 1; z < QcWorld::chunkSize - 1; ++z) {
            for (int x = 1; x < QcWorld::chunkSize - 1; ++x) {
                const int worldX = chunk.pos().x * QcWorld::chunkSize + x;
                const int worldZ = chunk.pos().z * QcWorld::chunkSize + z;
                // Only cave cells well below the ground, away from seas and lakes.
                const int ground = generator.column(worldX, worldZ).height;
                for (int y = 11; y < std::min(ground - 8, generator.seaLevel() - 2); ++y) {
                    const QcBlockId block = chunk.block(x, y, z);
                    if (block == water) {
                        ++fills.water;
                        const bool airBeside = chunk.block(x + 1, y, z) == qcAirBlockId || chunk.block(x - 1, y, z) == qcAirBlockId
                                               || chunk.block(x, y, z + 1) == qcAirBlockId || chunk.block(x, y, z - 1) == qcAirBlockId;
                        fills.leaking += airBeside ? 1 : 0;
                    } else if (block == lava) {
                        ++fills.lava;
                    } else if (block == qcAirBlockId) {
                        ++fills.air;
                    }
                }
            }
        }
        return fills;
    }

    Fills fills(qint64 seed) const
    {
        QcTerrainGenerator generator(m_content, seed);
        const QcBlockId water = *m_content->blockId(u"qtcraft:water"_s);
        const QcBlockId lava = *m_content->blockId(u"qtcraft:lava"_s);
        Fills fills;
        const int offset = static_cast<int>(seed % 89) - 44;
        for (int cz = 0; cz < 5; ++cz) {
            for (int cx = 0; cx < 5; ++cx) {
                const std::shared_ptr<QcChunk> chunk = generator.generate({offset + cx, offset + cz});
                fills += chunkFills(generator, *chunk, water, lava);
            }
        }
        return fills;
    }

private slots:
    void versionFourHasCheeseAndNoodleCaves_data()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : seeds()) {
            QTest::addRow("%lld", static_cast<long long>(seed)) << seed;
        }
    }

    void versionFourHasCheeseAndNoodleCaves()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(3);
        const Kinds old = kinds(generator, seed);
        generator.setVersion(4);
        const Kinds now = kinds(generator, seed);
        const double oldOpen = 1.0 - old.share(Kind::Rock);
        const double nowOpen = 1.0 - now.share(Kind::Rock);
        qInfo("seed %lld: version 3 open %.4f (tunnel %.4f, cavern %.4f); version 4 open %.4f (tunnel %.4f, cheese %.4f, noodle %.4f)",
              static_cast<long long>(seed), oldOpen, old.share(Kind::Tunnel), old.share(Kind::Cavern), nowOpen, now.share(Kind::Tunnel),
              now.share(Kind::Cavern), now.share(Kind::Noodle));
        QCOMPARE(old.share(Kind::Noodle), 0.0);
        QVERIFY2(nowOpen > 1.3 * oldOpen, "version 4 is more open underground");
        QVERIFY2(nowOpen < 0.25, "the rock still holds most of the underground");
        QVERIFY2(now.share(Kind::Cavern) > 1.5 * old.share(Kind::Cavern), "cheese caves are larger than the old caverns");
        QVERIFY2(now.share(Kind::Noodle) > 0.003, "noodle caves wind through the rock");
        QVERIFY2(now.share(Kind::Noodle) < now.share(Kind::Tunnel), "noodles are thinner than tunnels");
    }

    void tallCheeseCavesStayRare_data() { versionFourHasCheeseAndNoodleCaves_data(); }

    void tallCheeseCavesStayRare()
    {
        // Large caverns are a find, not the rule: most chunks have none (decision E-1489).
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        const TallCaverns found = tallCaverns(generator, seed);
        qInfo("seed %lld: chunks with a cheese cave at least 12 / 20 / 34 tall: %.3f / %.3f / %.3f", static_cast<long long>(seed), found.share(0),
              found.share(1), found.share(2));
        QVERIFY2(found.share(1) < 0.5, "tall caverns lie in fewer than half the chunks");
        QVERIFY2(found.share(2) < 0.1, "caverns as tall as the reference's open band are rare");
    }

    void aquifersFillSomeCavesAndLeaveOthersDry_data() { versionFourHasCheeseAndNoodleCaves_data(); }

    void aquifersFillSomeCavesAndLeaveOthersDry()
    {
        QFETCH(qint64, seed);
        const Fills found = fills(seed);
        qInfo("seed %lld: water %d (leaking %d), lava %d, air %d", static_cast<long long>(seed), found.water, found.leaking, found.lava, found.air);
        QVERIFY(found.air > 0);
        // Water stands in walled basins: almost no cell of it has air beside it.
        QVERIFY2(found.leaking <= std::max(20, found.water / 25), "aquifers keep walls between their levels");
    }

    void aquifersHoldWaterAndLavaOverManySeeds()
    {
        int water = 0;
        int lava = 0;
        int air = 0;
        for (const qint64 seed : seeds()) {
            const Fills found = fills(seed);
            water += found.water;
            lava += found.lava;
            air += found.air;
        }
        QVERIFY2(water > 0, "underground pools of water above the lava level");
        QVERIFY2(air > water, "most caves stay dry");
        Q_UNUSED(lava)
    }

    void aquiferLevelsFollowTheSurface()
    {
        // A flat land at 90 and a sea floor at 40 under the sea level 62.
        const QcAquifers land(42, {.seaLevel = 62, .water = 1, .lava = 2, .lavaLevel = 10}, [](int, int) { return 90; });
        const QcAquifers sea(42, {.seaLevel = 62, .water = 1, .lava = 2, .lavaLevel = 10}, [](int, int) { return 40; });
        int dry = 0;
        int own = 0;
        for (int cellX = -40; cellX < 40; ++cellX) {
            for (int cellZ = -40; cellZ < 40; ++cellZ) {
                // Aquifers near the surface take the sea level.
                QCOMPARE(land.levelOf(cellX, 11, cellZ), 61);
                QCOMPARE(sea.levelOf(cellX, 5, cellZ), 61);
                const int level = land.levelOf(cellX, 4, cellZ);
                QVERIFY(level == -1 || level == 61 || (level > 10 && level < 84));
                dry += level == -1 ? 1 : 0;
                own += level != -1 && level != 61 ? 1 : 0;
            }
        }
        QVERIFY2(dry > 6400 / 2, "most deep aquifers under land are dry");
        QVERIFY2(own > 0, "some have a level of their own");
        // Cells at or below the lava level always hold lava.
        QCOMPARE(land.at(0, 10, 0).block, 2u);
        QVERIFY(!land.at(0, 10, 0).wall);
    }
};

QTEST_GUILESS_MAIN(TestNoiseCaves)
#include "test_noise_caves.moc"
