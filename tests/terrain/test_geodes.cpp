// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcBlockRules.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/geodes/QcGeodes.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QHash>
#include <QSet>
#include <QTest>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

// The amethyst geodes of overworld version 4 (package 101.4, decisions E-1525 to E-1527): about
// one chunk in 24 holds the origin of one between heights 3 and 46, its shell runs from smooth
// basalt outside through calcite to amethyst with budding amethyst, buds grow only into the
// hollow next to budding blocks, every chunk writes the same cells of a geode, and version 3 has
// none. Fixed seeds plus one random seed per run (decision E-846).
class TestGeodes : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    // 1753368856: a geode at height 3 reaches into the bedrock the chunks keep.
    static constexpr std::array<qint64, 4> fixedSeeds{7, 42, 20261017, 1753368856};

    std::array<qint64, 5> seeds() const { return {fixedSeeds[0], fixedSeeds[1], fixedSeeds[2], fixedSeeds[3], m_randomSeed}; }

    QcBlockId id(const char *name) const { return *m_content->blockId(QString::fromLatin1(name)); }
    QString local(QcBlockId block) const { return m_content->block(block).name.section(u':', 1); }

    static void addSeedRows(const std::array<qint64, 5> &seeds)
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : seeds) {
            QTest::addRow("%lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The first geode of the world with `seed` that its points do not rule out, searching chunks
    // along a line from a seeded start.
    static std::optional<std::pair<QcChunkPos, QcGeodes::Cells>> firstGeode(const QcTerrainGenerator &generator, qint64 seed)
    {
        const int start = static_cast<int>(seed % 89) - 44;
        for (int i = 0; i < 2000; ++i) {
            const QcChunkPos pos{start + i % 40, start + i / 40};
            if (std::optional<QcGeodes::Cells> cells = generator.geodes().geodeOf(pos)) {
                return std::pair{pos, std::move(*cells)};
            }
        }
        return std::nullopt;
    }

    // The cells of `cells` the geode sets, without the outermost layer of the box.
    static QList<QcBlockPos> touchedInside(const QcGeodes::Cells &cells)
    {
        QList<QcBlockPos> touched;
        for (int x = 1; x < QcGeodes::Cells::size - 1; ++x) {
            for (int y = 1; y < QcGeodes::Cells::size - 1; ++y) {
                for (int z = 1; z < QcGeodes::Cells::size - 1; ++z) {
                    const QcBlockPos cell = cells.corner.offset(x, y, z);
                    if (cells.at(cell) != QcGeodes::Cells::untouched) {
                        touched.append(cell);
                    }
                }
            }
        }
        return touched;
    }

    // Whether `cell` of `cells` lies beside a cell outside the geode.
    static bool besideOutside(const QcGeodes::Cells &cells, QcBlockPos cell)
    {
        return std::ranges::any_of(qcAllBlockFaces, [&](QcBlockFace face) { return cells.at(qcNeighbour(cell, face)) == QcGeodes::Cells::untouched; });
    }

    // Whether the bud at `cell` of `cells` grows out of a budding block.
    bool onBudding(const QcGeodes::Cells &cells, QcBlockPos cell) const
    {
        const QcBlockFace facing = *QcBlockRules::faceFromName(m_content->property(cells.at(cell), u"facing"_s));
        return cells.at(qcNeighbour(cell, QcBlockRules::opposite(facing))) == id("qtcraft:budding_amethyst");
    }

    // How many cells of a geode a chunk holds as the geode, and how many differ.
    struct Agreement
    {
        int same = 0;
        int differ = 0;
    };

    // The cells of `cells` that set a block other than air, compared with `chunk`; the bedrock the
    // chunk keeps does not count.
    Agreement agreementOf(const QcGeodes::Cells &cells, const QcChunk &chunk) const
    {
        Agreement agreement;
        const QcBlockId bedrock = id("qtcraft:bedrock");
        const int baseX = chunk.pos().x * QcWorld::chunkSize;
        const int baseZ = chunk.pos().z * QcWorld::chunkSize;
        for (int x = 0; x < QcWorld::chunkSize; ++x) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int y = 0; y < QcWorld::worldHeight; ++y) {
                    const QcBlockId block = cells.at({baseX + x, y, baseZ + z});
                    if (block == QcGeodes::Cells::untouched || block == qcAirBlockId || chunk.block(x, y, z) == bedrock) {
                        continue;
                    }
                    (chunk.block(x, y, z) == block ? agreement.same : agreement.differ) += 1;
                }
            }
        }
        return agreement;
    }

private slots:
    // Origins in about 1 of 24 chunks, at even heights from 3 to 46; most are not ruled out.
    void originsAreRareAndDeep_data() { addSeedRows(seeds()); }

    void originsAreRareAndDeep()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        constexpr int side = 70;
        int origins = 0;
        int built = 0;
        int low = 0;
        for (int cz = 0; cz < side; ++cz) {
            for (int cx = 0; cx < side; ++cx) {
                const std::optional<QcBlockPos> origin = generator.geodes().originIn({cx - side / 2, cz - side / 2});
                if (!origin) {
                    continue;
                }
                ++origins;
                QVERIFY2(origin->y >= 3 && origin->y <= 46, qPrintable(u"origin at %1"_s.arg(origin->y)));
                QCOMPARE(origin->chunk(), (QcChunkPos{cx - side / 2, cz - side / 2}));
                low += origin->y <= 24 ? 1 : 0;
                // The points are tested on the terrain for a part of the chunks only (speed).
                if (cx % 3 == 0 && generator.geodes().geodeOf(origin->chunk())) {
                    ++built;
                }
            }
        }
        const double share = static_cast<double>(origins) / (side * side);
        qInfo("seed %lld: %d origins in %d chunks (1 in %.1f), %d built of the tested", static_cast<long long>(seed), origins, side * side,
              1.0 / share, built);
        QVERIFY2(share > 1.0 / 32.0 && share < 1.0 / 18.0, qPrintable(u"share 1 in %1"_s.arg(1.0 / share)));
        // Uniform over the heights: about half below 25.
        QVERIFY(low > origins / 3 && low < origins * 2 / 3);
        QVERIFY(built > 0);
    }

    // The layers nest: the hollow touches only amethyst, budding amethyst, buds and the crack's
    // outside; amethyst never touches anything outside the calcite; buds face out of a budding
    // block into the hollow.
    void theShellIsLayered_data() { addSeedRows(seeds()); }

    void theShellIsLayered()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        const auto found = firstGeode(generator, seed);
        QVERIFY(found);
        const QcGeodes::Cells &cells = found->second;
        QHash<QString, int> counts;
        const QSet<QString> inner{u"amethyst_block"_s, u"budding_amethyst"_s};
        const QSet<QString> buds{u"small_amethyst_bud"_s, u"medium_amethyst_bud"_s, u"large_amethyst_bud"_s, u"amethyst_cluster"_s};
        int amethystAtEdge = 0;
        int budsWithoutBudding = 0;
        const QList<QcBlockPos> touched = touchedInside(cells);
        for (const QcBlockPos &cell : touched) {
            const QString name = local(cells.at(cell));
            ++counts[name];
            // Amethyst lies inside the calcite: no cell outside the geode beside it.
            amethystAtEdge += inner.contains(name) && besideOutside(cells, cell) ? 1 : 0;
            budsWithoutBudding += buds.contains(name) && !onBudding(cells, cell) ? 1 : 0;
        }
        qInfo("seed %lld: basalt %d, calcite %d, amethyst %d, budding %d, air %d", static_cast<long long>(seed), counts.value(u"smooth_basalt"_s),
              counts.value(u"calcite"_s), counts.value(u"amethyst_block"_s), counts.value(u"budding_amethyst"_s), counts.value(u"air"_s));
        QCOMPARE(amethystAtEdge, 0);
        QCOMPARE(budsWithoutBudding, 0);
        QVERIFY(counts.value(u"smooth_basalt"_s) > counts.value(u"amethyst_block"_s) / 2);
        QVERIFY(counts.value(u"calcite"_s) > 0);
        QVERIFY(counts.value(u"amethyst_block"_s) > 20);
        QVERIFY(counts.value(u"air"_s) > 8);
    }

    // Over many geodes: about 8.3 % of the amethyst buds, and a bud on 35 % of those that have a
    // free cell beside them (about a fifth of all, many lie inside the amethyst).
    void buddingSharesLikeTheReference()
    {
        QcTerrainGenerator generator(m_content, m_randomSeed);
        generator.setVersion(4);
        int amethyst = 0;
        int budding = 0;
        int buds = 0;
        int geodes = 0;
        for (int i = 0; i < 4000 && geodes < 12; ++i) {
            const std::optional<QcGeodes::Cells> cells = generator.geodes().geodeOf({i % 64, i / 64});
            if (!cells) {
                continue;
            }
            ++geodes;
            for (const QcBlockId block : cells->blocks) {
                if (block == QcGeodes::Cells::untouched || block == qcAirBlockId) {
                    continue;
                }
                const QString name = local(block);
                amethyst += name == u"amethyst_block"_s ? 1 : 0;
                budding += name == u"budding_amethyst"_s ? 1 : 0;
                buds += name.contains(u"_bud"_s) || name == u"amethyst_cluster"_s ? 1 : 0;
            }
        }
        QVERIFY(geodes >= 6);
        const double buddingShare = static_cast<double>(budding) / (amethyst + budding);
        const double budShare = static_cast<double>(buds) / budding;
        qInfo("%d geodes: budding %.3f of the amethyst, buds on %.3f of the budding", geodes, buddingShare, budShare);
        QVERIFY(buddingShare > 0.06 && buddingShare < 0.11);
        QVERIFY(budShare > 0.1 && budShare < 0.35);
    }

    // A geode reaching over chunk borders is the same in every chunk: the generated chunks hold
    // its cells (bedrock aside, and what later steps carve or place), whatever the order.
    void chunksAgreeOnAGeode_data() { addSeedRows(seeds()); }

    void chunksAgreeOnAGeode()
    {
        QFETCH(qint64, seed);
        QcTerrainGenerator generator(m_content, seed);
        generator.setVersion(4);
        const auto found = firstGeode(generator, seed);
        QVERIFY(found);
        const QcGeodes::Cells &cells = found->second;
        int same = 0;
        int differ = 0;
        const QcChunkPos centre = found->first;
        for (int dz = -1; dz <= 1; ++dz) {
            for (int dx = -1; dx <= 1; ++dx) {
                const std::shared_ptr<QcChunk> chunk = generator.generate({centre.x + dx, centre.z + dz});
                const Agreement agreement = agreementOf(cells, *chunk);
                same += agreement.same;
                differ += agreement.differ;
            }
        }
        const std::optional<QcBlockPos> origin = generator.geodes().originIn(centre);
        qInfo("seed %lld: geode at %d %d %d, %d cells as the geode, %d changed after it", static_cast<long long>(seed), origin->x, origin->y, origin->z,
              same, differ);
        QVERIFY(same > 100);
        QVERIFY2(differ * 20 < same, qPrintable(u"%1 of %2 cells changed"_s.arg(differ).arg(same)));
    }

    // Version 3 keeps its terrain: no amethyst at all.
    void versionThreeHasNone()
    {
        QcTerrainGenerator generator(m_content, fixedSeeds[1]);
        generator.setVersion(3);
        QVERIFY(!generator.geodes().enabled());
        const auto found = firstGeode(generator, fixedSeeds[1]);
        QVERIFY(found);
        const std::shared_ptr<QcChunk> chunk = generator.generate(found->first);
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    QVERIFY(local(chunk->block(x, y, z)) != u"amethyst_block"_s);
                }
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestGeodes)
#include "test_geodes.moc"
