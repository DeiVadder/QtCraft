// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/dimensions/QcDimensionDefinition.h"
#include "common/content/mobs/QcSpawnWeights.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/end/QcEndGenerator.h"
#include "worldgen/end/QcEndMap.h"
#include "worldgen/generators/QcDimensionMaps.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <QSet>
#include <QTest>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

// The generator of the end, version 1 (stage 90.3, decisions E-1180 to E-1185): the main island,
// the ten pillars with their cages and seats, the empty exit portal, the void around them, the
// dimension's data and the map of the islands. Fixed seeds plus a random one per run (decision
// E-846), in the log; QC_TEST_SEED sets it.
class TestEndGenerator : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : {qint64{1}, qint64{42}, qint64{20261110}, randomSeed()}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    [[nodiscard]] QcEndGenerator generator(qint64 seed) const { return QcEndGenerator(m_content, seed); }

    QString nameAt(const QcEndGenerator &generator, QcBlockPos pos) const
    {
        const std::shared_ptr<QcChunk> chunk = generator.generate(pos.chunk());
        return m_content->stateName(chunk->block(pos.localX(), pos.y, pos.localZ()));
    }

private slots:
    void theBlocksResolve()
    {
        const QcEndGenerator end = generator(1);
        QVERIFY2(end.warnings().isEmpty(), qPrintable(end.warnings().join(u"; "_s)));
        QCOMPARE(m_content->stateName(end.blocks().rock()), u"qtcraft:end_stone"_s);
        QCOMPARE(m_content->stateName(end.blocks().bars(true, false, true, false)), u"qtcraft:iron_bars[east=false,north=true,south=true,west=false]"_s);
    }

    void pillarsStandAsInTheRoleModel_data() { addSeeds(); }
    void pillarsStandAsInTheRoleModel()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        const QList<QcEndPillar> &pillars = end.pillars().pillars();
        QCOMPARE(pillars.size(), QcEndPillars::count);
        QCOMPARE(pillars.first().x, 42);
        QCOMPARE(pillars.first().z, 0);
        QCOMPARE(pillars.at(5).x, -42);
        QCOMPARE(pillars.at(5).z, -1);

        // Every height and radius of the role model once, the cages on the second and third lowest.
        QList<int> heights;
        QList<int> caged;
        for (const QcEndPillar &pillar : pillars) {
            const double distance = std::hypot(pillar.x, pillar.z);
            QVERIFY(distance > 40.0 && distance < 43.0);
            QCOMPARE(pillar.radius, 2 + (pillar.height - 76) / 9);
            heights.append(pillar.height);
            if (pillar.caged) {
                caged.append(pillar.height);
            }
        }
        std::ranges::sort(heights);
        for (int i = 0; i < QcEndPillars::count; ++i) {
            QCOMPARE(heights.at(i), 76 + 3 * i);
        }
        std::ranges::sort(caged);
        QCOMPARE(caged, (QList<int>{79, 82}));
        QCOMPARE(end.pillars().crystals().size(), QcEndPillars::count);
    }

    void theSeedShufflesThePillars()
    {
        QSet<QList<int>> orders;
        for (const qint64 seed : {qint64{1}, qint64{2}, qint64{3}, qint64{4}, randomSeed()}) {
            QList<int> heights;
            for (const QcEndPillar &pillar : generator(seed).pillars().pillars()) {
                heights.append(pillar.height);
            }
            orders.insert(heights);
        }
        QVERIFY(orders.size() >= 4);
    }

    void pillarsAreBuilt_data() { addSeeds(); }
    void pillarsAreBuilt()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        for (const QcEndPillar &pillar : end.pillars().pillars()) {
            QCOMPARE(nameAt(end, {pillar.x, 1, pillar.z}), u"qtcraft:obsidian"_s);
            QCOMPARE(nameAt(end, {pillar.x + pillar.radius, pillar.height - 1, pillar.z}), u"qtcraft:obsidian"_s);
            QCOMPARE(nameAt(end, {pillar.x, pillar.height, pillar.z}), u"qtcraft:bedrock"_s);
            QCOMPARE(nameAt(end, pillar.crystal()), u"qtcraft:air"_s);
            QCOMPARE(nameAt(end, {pillar.x, pillar.height + 6, pillar.z}), u"qtcraft:air"_s);
            const QString side = nameAt(end, {pillar.x + 2, pillar.height + 1, pillar.z});
            const QString roof = nameAt(end, {pillar.x, pillar.height + 3, pillar.z});
            if (pillar.caged) {
                QCOMPARE(side, u"qtcraft:iron_bars[east=false,north=true,south=true,west=false]"_s);
                QCOMPARE(roof, u"qtcraft:iron_bars[east=true,north=true,south=true,west=true]"_s);
            } else {
                QCOMPARE(side, u"qtcraft:air"_s);
                QCOMPARE(roof, u"qtcraft:air"_s);
            }
        }
    }

    void theMainIslandFloatsInTheVoid_data() { addSeeds(); }
    void theMainIslandFloatsInTheVoid()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        int columns = 0;
        for (int x = -120; x <= 120; x += 4) {
            for (int z = -120; z <= 120; z += 4) {
                const std::optional<QcEndColumn> column = end.islands().columnAt(x, z);
                const double distance = std::hypot(x, z);
                if (distance < 80.0) {
                    QVERIFY2(column, qPrintable(u"no rock at %1 %2"_s.arg(x).arg(z)));
                }
                if (distance >= QcEndIslands::outerRadius) {
                    QVERIFY(!column);
                }
                if (column) {
                    ++columns;
                    QVERIFY(column->bottom >= 1 && column->bottom < column->top);
                    QVERIFY(column->top >= 50 && column->top <= 70);
                }
            }
        }
        // About a disc of radius 100 on a grid of 4 blocks.
        QVERIFY2(columns > 1300 && columns < 2700, qPrintable(QString::number(columns)));

        // The middle is thick; the arrival's chunk and chunks in the empty ring stay empty.
        const QcEndColumn middle = *end.islands().columnAt(0, 0);
        QVERIFY(middle.top - middle.bottom > 35);
        const QcEndColumn beside = *end.islands().columnAt(10, 10);
        QCOMPARE(nameAt(end, {10, beside.top - 1, 10}), u"qtcraft:end_stone"_s);
        QCOMPARE(nameAt(end, {10, beside.bottom, 10}), u"qtcraft:end_stone"_s);
        QCOMPARE(nameAt(end, {10, beside.top, 10}), u"qtcraft:air"_s);
        QCOMPARE(nameAt(end, {10, beside.bottom - 1, 10}), u"qtcraft:air"_s);
        // The coast stops short of the arrival platform (x 98 to 102) for every seed.
        static_assert(QcEndIslands::outerRadius < QcEndGenerator::arrival.x - 2);
        for (int dx = -2; dx <= 2; ++dx) {
            for (int dz = -2; dz <= 2; ++dz) {
                QVERIFY(!end.islands().columnAt(QcEndGenerator::arrival.x + dx, QcEndGenerator::arrival.z + dz));
            }
        }
        QCOMPARE(nameAt(end, QcEndGenerator::arrival.offset(0, -1, 0)), u"qtcraft:air"_s);
        const std::shared_ptr<QcChunk> far = end.generate({40, -3});
        QVERIFY(QcTestUtil::sameBlocks(*far, QcChunk({40, -3})));
    }

    void chunksDoNotDependOnTheOrder()
    {
        const QcEndGenerator first = generator(randomSeed());
        const QcEndGenerator second = generator(randomSeed());
        const QList<QcChunkPos> chunks{{2, 1}, {-1, -1}, {0, 0}, {-3, 2}};
        QList<std::shared_ptr<QcChunk>> forwards;
        for (const QcChunkPos pos : chunks) {
            forwards.append(first.generate(pos));
        }
        for (qsizetype i = chunks.size() - 1; i >= 0; --i) {
            QVERIFY(QcTestUtil::sameBlocks(*forwards.at(i), *second.generate(chunks.at(i))));
        }
    }

    void theExitPortalIsEmpty_data() { addSeeds(); }
    void theExitPortalIsEmpty()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end = generator(seed);
        const int floor = end.podium().floor();
        QCOMPARE(floor, end.islands().columnAt(0, 0)->top);
        const QList<QcBlockPos> cells = end.podium().portalCells();
        QCOMPARE(cells.size(), 20);
        for (const QcBlockPos cell : cells) {
            QCOMPARE(nameAt(end, cell), u"qtcraft:air"_s);
            QCOMPARE(nameAt(end, cell.offset(0, -1, 0)), u"qtcraft:bedrock"_s);
        }
        // The podium's list names every cell once (the torches only as torches).
        const QList<QcPlacedBlock> placed = end.podium().blocks(end.blocks());
        QSet<QcBlockPos> seen;
        for (const QcPlacedBlock &block : placed) {
            QVERIFY2(!seen.contains(block.pos), qPrintable(u"twice: %1 %2 %3"_s.arg(block.pos.x).arg(block.pos.y).arg(block.pos.z)));
            seen.insert(block.pos);
        }
        QCOMPARE(nameAt(end, {3, floor, 0}), u"qtcraft:bedrock"_s);
        QCOMPARE(nameAt(end, {0, floor, -3}), u"qtcraft:bedrock"_s);
        QCOMPARE(nameAt(end, {3, floor - 1, 0}), u"qtcraft:end_stone"_s);
        for (int up = 0; up < 4; ++up) {
            QCOMPARE(nameAt(end, {0, floor + up, 0}), u"qtcraft:bedrock"_s);
        }
        QCOMPARE(nameAt(end, {1, floor + 2, 0}), u"qtcraft:torch[attach=west]"_s);
        QCOMPARE(nameAt(end, {0, floor + 2, -1}), u"qtcraft:torch[attach=south]"_s);
        QCOMPARE(nameAt(end, {0, floor + 4, 0}), u"qtcraft:air"_s);

        // Opened with a portal block, its middle fills.
        const QcBlockId portal = *m_content->blockId(u"qtcraft:obsidian"_s);
        const QList<QcPlacedBlock> active = end.podium().blocks(end.blocks(), portal);
        QCOMPARE(std::ranges::count(active, portal, &QcPlacedBlock::block), 20);
    }

    void theDimensionComesFromTheContent()
    {
        const QcDimensionDefinition *end = m_content->worldgen().dimension(u"qtcraft:end"_s);
        QVERIFY(end);
        QCOMPARE(end->generatorType, QString::fromLatin1(QcWorldGenerators::end));
        QCOMPARE(end->sky, QcDimensionDefinition::Sky::End);
        QCOMPARE(end->floor, QcDimensionDefinition::Floor::Void);
        QVERIFY(!end->skyLight && !end->dayCycle && !end->weather);
        QVERIFY(end->bedsExplode && end->compassesSpin);
        QVERIFY(!end->canStartIn());
        QVERIFY(end->arrival);
        QCOMPARE(end->arrival->position, QcEndGenerator::arrival);
        QCOMPARE(end->arrival->platform, u"qtcraft:obsidian"_s);
        QCOMPARE(end->arrival->platformRadius, 2);

        const std::unique_ptr<QcWorldGenerator> made = QcWorldGenerators::createDimension(*end, m_content, 5, QcWorldGenerators::versionForNewWorld(*end));
        QVERIFY(dynamic_cast<const QcEndGenerator *>(made.get()));
        QCOMPARE(made->version(), 1);
        QCOMPARE(QString::fromLatin1(QcWorldGenerators::versionSeries(end->generatorType).name), u"end"_s);
        QCOMPARE(QcGeneratorVersion::end.lastFrozen, 1);
        QVERIFY(!QcWorldGenerators::create(end->generatorType, m_content, 5, {}, 2));
        QVERIFY(QcWorldGenerators::checkOptions(end->generatorType, {}, *m_content));
        QCOMPARE(made->biomeAt(500, 500), u"qtcraft:the_end"_s);
    }

    void shadewalkersAloneSpawnInTheEnd()
    {
        const QcSpawnWeights weights(*m_content);
        const QString end = u"qtcraft:the_end"_s;
        QVERIFY(weights.weight(*m_content->mobKind(u"qtcraft:shadewalker"_s), end) > 0.0);
        QCOMPARE(weights.weight(*m_content->mobKind(u"qtcraft:zombie"_s), end), 0.0);
        QCOMPARE(weights.total(end), weights.weight(*m_content->mobKind(u"qtcraft:shadewalker"_s), end));
    }

    void theMapShowsTheIslandsFromAbove()
    {
        const QcDimensionDefinition &dimension = *m_content->worldgen().dimension(u"qtcraft:end"_s);
        QVERIFY(QcDimensionMaps::hasMap(dimension, *m_content));
        const QcEndGenerator end = generator(randomSeed());
        const QcBiomeMap::Area area{0, 0, 256, 8};
        const std::optional<QcBiomeMap> map = QcEndMap::sample(end, *m_content, area);
        QVERIFY(map);
        const auto &biomes = m_content->worldgen().biomes();
        const int endBiome = static_cast<int>(std::ranges::find(biomes, u"qtcraft:the_end"_s, &QcBiomeDefinition::name) - biomes.begin());
        const QcBiomeMap::Cell middle = map->cell(map->size() / 2, map->size() / 2);
        QCOMPARE(middle.water, QcBiomeMap::Water::Land);
        QCOMPARE(middle.biome, endBiome);
        QCOMPARE(map->cell(0, 0).water, QcBiomeMap::Water::Void);
        QCOMPARE(map->cell(0, 0).biome, -1);
        QVERIFY(map->biomeCells(static_cast<int>(biomes.size())).at(endBiome) > 0);
    }
};

QTEST_GUILESS_MAIN(TestEndGenerator)
#include "test_end_generator.moc"
