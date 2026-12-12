// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/caves/QcAzaleaRoots.h"
#include "worldgen/caves/QcCaveBiomes.h"
#include "worldgen/terrain/QcTerrainColumnGrid.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QHash>
#include <QList>
#include <QPoint>
#include <QTest>

#include <array>
#include <optional>

using namespace Qt::StringLiterals;

// The lush caves of overworld version 4 (package 101.2, decisions E-1495, E-1496): a cave biome
// under the dampest land (the reference's vegetation noise of 0.7 and more, here a humidity of
// 0.84, about the same share of the columns), from 25 to 115 reference blocks below the surface;
// moss on floors and ceilings, cave vines with about a fifth of glow berries, spore blossoms,
// clay pools with dripleaves and azalea trees on rooted dirt above them. Version 3 has none of
// it. Fixed seeds plus one random seed per run (decision E-846).
namespace {

// The blocks of a window of chunks, counted by name.
struct Census
{
    QHash<QString, int> counts;
    int at(const QString &name) const { return counts.value(name); }
};

} // namespace

class TestLushCaves : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    static constexpr std::array<qint64, 7> fixedSeeds{7, 42, 20261017, 1560264463, 180603589, 614065014, 555606563};
    static constexpr std::array<qint64, 2> dampSeeds{1560264463, 234133871};
    static constexpr int window = 4;

    QList<qint64> seeds() const
    {
        QList<qint64> all(fixedSeeds.begin(), fixedSeeds.end());
        all.append(m_randomSeed);
        return all;
    }

    // One data row per seed of seeds().
    void seedRows()
    {
        QTest::addColumn<qint64>("seed");
        const QList<qint64> all = seeds();
        for (const qint64 seed : all) {
            QTest::addRow("%lld", static_cast<long long>(seed)) << seed;
        }
    }

    static QString local(const QString &name) { return name.section(u':', 1); }

    // The nearest chunk (on a ring search) whose centre column is damp enough for the lush caves
    // and whose cave band is theirs: the dripstone caves take the damp columns far inland
    // (continentalness 0.4 and more, decision E-1518). The large climate cells can keep the lush
    // caves more than a kilometre from the origin (seed 614065014: 84 chunks), hence 256 rings.
    // With `onLand`, one whose surface lies above the sea (azalea trees stand only on dry land).
    // With a `margin`, the columns that far from the centre column along both axes must lie over
    // lush caves too, so that a census window around the chunk is not mostly outside a small patch
    // at the edge of the lush caves (seed 555606563: moss 184 on such an edge).
    static std::optional<QcChunkPos> dampChunk(const QcTerrainGenerator &generator, bool onLand = false, int margin = 0)
    {
        for (int ring = 0; ring < 256; ++ring) {
            for (int cz = -ring; cz <= ring; ++cz) {
                for (int cx = -ring; cx <= ring; ++cx) {
                    if (std::max(std::abs(cx), std::abs(cz)) != ring) {
                        continue;
                    }
                    if (isDampAround(generator, {cx * 16 + 8, cz * 16 + 8}, onLand, margin)) {
                        return QcChunkPos{cx, cz};
                    }
                }
            }
        }
        return std::nullopt;
    }

    // Whether the column `centre` (x, z) and, with a `margin`, the four columns that far from it
    // along the axes lie over lush caves (see isDamp).
    static bool isDampAround(const QcTerrainGenerator &generator, QPoint centre, bool onLand, int margin)
    {
        if (!isDamp(generator, centre.x(), centre.y(), onLand)) {
            return false;
        }
        if (margin == 0) {
            return true;
        }
        return isDamp(generator, centre.x() - margin, centre.y(), onLand) && isDamp(generator, centre.x() + margin, centre.y(), onLand)
               && isDamp(generator, centre.x(), centre.y() - margin, onLand) && isDamp(generator, centre.x(), centre.y() + margin, onLand);
    }

    // Whether the column at `x`, `z` lies over lush caves; with `onLand`, also whether its surface
    // lies above the sea.
    static bool isDamp(const QcTerrainGenerator &generator, int x, int z, bool onLand)
    {
        const QcTerrainColumn column = generator.column(x, z);
        if (column.humidity < 0.86 || (onLand && column.height - 1 <= generator.seaLevel())) {
            return false;
        }
        const QcCaveBiomes::Band band = generator.caveBiomes().band(column);
        return band.top > 0 && generator.biomeAtBlock({x, (band.bottom + band.top) / 2, z}) == u"qtcraft:lush_caves"_s;
    }

    static Census census(const QcTerrainGenerator &generator, const QcContentRegistry &content, QcChunkPos centre)
    {
        Census census;
        for (int dz = -window / 2; dz < window / 2; ++dz) {
            for (int dx = -window / 2; dx < window / 2; ++dx) {
                const std::shared_ptr<QcChunk> chunk = generator.generate({centre.x + dx, centre.z + dz});
                for (int y = 0; y < QcWorld::worldHeight; ++y) {
                    for (int z = 0; z < QcWorld::chunkSize; ++z) {
                        for (int x = 0; x < QcWorld::chunkSize; ++x) {
                            ++census.counts[local(content.block(chunk->block(x, y, z)).name)];
                        }
                    }
                }
            }
        }
        return census;
    }

    // How the root column of a tree site looks in its generated chunk.
    enum class Roots { NoTree, Whole, Crossed, Broken };

    // The roots of `site` in the generated chunk `pos`: no tree was built there, rooted dirt all
    // the way down, crossed by a structure placed later (a mine shaft) but rooted under the tree,
    // or broken right under the tree.
    Roots rootsOf(const QcTerrainGenerator &generator, QcChunkPos pos, const QcAzaleaRoots::Site &site) const
    {
        const std::shared_ptr<QcChunk> chunk = generator.generate(pos);
        const auto name = [&](QcBlockPos at) {
            return local(m_content->block(chunk->block(at.x - pos.x * 16, at.y, at.z - pos.z * 16)).name);
        };
        if (name(site.base) != u"oak_log"_s) {
            return Roots::NoTree;
        }
        int rooted = 0;
        for (int y = site.ceiling.y + 1; y < site.base.y; ++y) {
            rooted += name({site.base.x, y, site.base.z}) == u"rooted_dirt"_s ? 1 : 0;
        }
        if (rooted == site.base.y - site.ceiling.y - 1) {
            return Roots::Whole;
        }
        qInfo("site %d %d %d crossed by a structure", site.base.x, site.base.y, site.base.z);
        return name({site.base.x, site.base.y - 1, site.base.z}) == u"rooted_dirt"_s ? Roots::Crossed : Roots::Broken;
    }

    // The roots of every site whose tree stands in the chunk `pos`.
    QList<Roots> rootsIn(const QcTerrainGenerator &generator, QcChunkPos pos) const
    {
        const QcTerrainColumnGrid columns(generator, pos);
        const QList<QcAzaleaRoots::Site> sites = generator.azaleaRoots().sitesNear(pos, columns);
        QList<Roots> roots;
        for (const QcAzaleaRoots::Site &site : sites) {
            if (site.base.chunk() == pos) {
                roots.append(rootsOf(generator, pos, site));
            }
        }
        return roots;
    }

private slots:

    void heightsFollowTheReference()
    {
        // Decision E-1480: the sea level stays, the reference's bottom -64 is 0 here.
        QCOMPARE(QcCaveBiomes::ownHeight(63.0), 62);
        QCOMPARE(QcCaveBiomes::ownHeight(-64.0), 0);
        QCOMPARE(QcCaveBiomes::ownHeight(100.0), 99);
        QCOMPARE(QcCaveBiomes::ownHeight(QcCaveBiomes::vanillaHeight(30)), 30);
        QCOMPARE(QcCaveBiomes::ownHeight(QcCaveBiomes::vanillaHeight(120)), 120);
    }

    // The seeds above plus the ones with the most damp columns seen so far.
    void dampColumnsAreAboutTheShareOfTheReference_data()
    {
        seedRows();
        for (const qint64 seed : dampSeeds) {
            QTest::addRow("%lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The reference's lush caves need a vegetation noise of 0.7 or more: some 4 to 10 % of the
    // columns; the large climate cells make it vary by seed (here up to about 0.26, seed
    // 234133871). Sampled every 32 blocks over 4 × 4 km.
    void dampColumnsAreAboutTheShareOfTheReference()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        int damp = 0;
        int all = 0;
        for (int z = -2048; z < 2048; z += 32) {
            for (int x = -2048; x < 2048; x += 32) {
                damp += generator.caveBiomes().band(generator.column(x, z)).top > 0 ? 1 : 0;
                ++all;
            }
        }
        const double share = static_cast<double>(damp) / all;
        qInfo("seed %lld: %.3f of the columns lie over cave biomes (lush or dripstone)", static_cast<long long>(seed), share);
        QVERIFY2(share > 0.02 && share < 0.3, qPrintable(QString::number(share)));
    }

    void lushCavesHoldTheirPlants_data() { seedRows(); }

    void lushCavesHoldTheirPlants()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        const std::optional<QcChunkPos> centre = dampChunk(generator, false, window * 16 / 4);
        QVERIFY(centre);
        const Census census = TestLushCaves::census(generator, *m_content, *centre);
        qInfo("seed %lld at %d, %d: moss %d, carpets %d, vines %d (%d lit), blossoms %d, clay %d, dripleaves %d/%d, azaleas %d",
              static_cast<long long>(seed), centre->x, centre->z, census.at(u"moss_block"_s), census.at(u"moss_carpet"_s),
              census.at(u"cave_vines"_s), census.at(u"cave_vines_lit"_s), census.at(u"spore_blossom"_s), census.at(u"clay"_s),
              census.at(u"small_dripleaf"_s), census.at(u"big_dripleaf"_s), census.at(u"azalea"_s) + census.at(u"flowering_azalea"_s));

        QVERIFY(census.at(u"moss_block"_s) > 200);
        QVERIFY(census.at(u"moss_carpet"_s) > 0);
        const int vines = census.at(u"cave_vines"_s) + census.at(u"cave_vines_lit"_s);
        QVERIFY(vines > 5);
        // A fifth of the pieces bears berries, as the reference's 1 in 5 (where there are enough).
        const double lit = static_cast<double>(census.at(u"cave_vines_lit"_s)) / vines;
        QVERIFY2(vines < 60 || (lit > 0.1 && lit < 0.35), qPrintable(QString::number(lit)));
        QVERIFY(census.at(u"clay"_s) > 0);
        QVERIFY(census.at(u"moss_block"_s) < 1000 || census.at(u"small_dripleaf"_s) + census.at(u"big_dripleaf"_s) > 0);
        QVERIFY(census.at(u"azalea"_s) + census.at(u"flowering_azalea"_s) > 0);
    }

    void versionThreeHasNoLushCaves()
    {
        QcTerrainGenerator generator(m_content, fixedSeeds[0]);
        generator.setVersion(4);
        const std::optional<QcChunkPos> centre = dampChunk(generator);
        QVERIFY(centre);
        generator.setVersion(3);
        QVERIFY(!generator.caveBiomes().any());
        const Census census = TestLushCaves::census(generator, *m_content, *centre);
        for (const QString &name : {u"moss_block"_s, u"cave_vines"_s, u"cave_vines_lit"_s, u"rooted_dirt"_s, u"azalea_leaves"_s, u"spore_blossom"_s}) {
            QCOMPARE(census.at(name), 0);
        }
    }

    void theBiomeOfACaveCellIsTheLushCaves()
    {
        QcTerrainGenerator generator(m_content, fixedSeeds[1]);
        generator.setVersion(4);
        const std::optional<QcChunkPos> centre = dampChunk(generator);
        QVERIFY(centre);
        const int x = centre->x * 16 + 8;
        const int z = centre->z * 16 + 8;
        const QcTerrainColumn column = generator.column(x, z);
        const QcCaveBiomes::Band band = generator.caveBiomes().band(column);
        QCOMPARE(generator.biomeAtBlock({x, (band.bottom + band.top) / 2, z}), u"qtcraft:lush_caves"_s);
        QCOMPARE(generator.biomeAtBlock({x, column.height + 1, z}), generator.biomeAt(x, z));
        QVERIFY(generator.biomeAt(x, z) != u"qtcraft:lush_caves"_s);
    }

    void azaleaTreesStandOnRootsDownToTheCave_data() { seedRows(); }

    void azaleaTreesStandOnRootsDownToTheCave()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        // The first site near damp chunks on land whose tree is built (none near a structure).
        const std::optional<QcChunkPos> centre = dampChunk(generator, true);
        QVERIFY(centre);
        int checked = 0;
        for (int dz = -10; dz <= 10 && checked < 3; ++dz) {
            for (int dx = -10; dx <= 10 && checked < 3; ++dx) {
                const QList<Roots> roots = rootsIn(generator, {centre->x + dx, centre->z + dz});
                for (const Roots root : roots) {
                    QVERIFY(root != Roots::Broken);
                    checked += root == Roots::Whole ? 1 : 0;
                }
            }
        }
        qInfo("seed %lld: %d azalea trees checked", static_cast<long long>(seed), checked);
        QVERIFY(checked > 0);
    }
};

QTEST_GUILESS_MAIN(TestLushCaves)
#include "test_lush_caves.moc"
