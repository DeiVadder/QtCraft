// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/world/QcChunk.h"
#include "fixtures/QcTestCrafting.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QHash>
#include <QTest>

#include <array>

using namespace Qt::StringLiterals;

// The deep rock of overworld version 4 (package 101.1, decisions E-1480 to E-1482, E-1485): the
// deepslate layer below height 35 (all of it from 31 down), the ores in it as their deepslate
// variants, tuff in lumps, large copper veins in granite and iron veins in tuff with raw blocks,
// the ores spread as in the reference; version 3 has none of it. The deepslate building set
// crafts, cuts and smelts as in the reference and deepslate drops cobbled deepslate. Fixed seeds
// plus one random seed per run (decision E-846).
namespace {

// Blocks counted per height in a window of chunks.
struct Census
{
    // counts[name][y]
    QHash<QString, std::array<int, QcWorld::worldHeight>> counts;
    int columns = 0;

    int at(const QString &name, int y) const { return counts.contains(name) ? counts[name][static_cast<std::size_t>(y)] : 0; }

    int between(const QString &name, int low, int high) const
    {
        int sum = 0;
        for (int y = low; y <= high; ++y) {
            sum += at(name, y);
        }
        return sum;
    }

    // The mean height of the block, -1 without any.
    double meanHeight(const QString &name) const
    {
        double sum = 0.0;
        int count = 0;
        for (int y = 0; y < QcWorld::worldHeight; ++y) {
            sum += static_cast<double>(y) * at(name, y);
            count += at(name, y);
        }
        return count > 0 ? sum / count : -1.0;
    }
};

} // namespace

class TestDeepRock : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    static constexpr std::array<qint64, 3> fixedSeeds{7, 42, 20261017};
    QHash<qint64, Census> m_census;

    std::array<qint64, 4> seeds() const { return {fixedSeeds[0], fixedSeeds[1], fixedSeeds[2], m_randomSeed}; }

    static QString local(const QString &name) { return name.section(u':', 1); }

    // The blocks of 6 × 6 chunks of version `version` with a seeded offset, counted per height.
    static Census census(const std::shared_ptr<const QcContentRegistry> &content, qint64 seed, int version)
    {
        QcTerrainGenerator generator(content, seed);
        generator.setVersion(version);
        Census census;
        const int offset = static_cast<int>(seed % 97) - 48;
        for (int cz = 0; cz < 6; ++cz) {
            for (int cx = 0; cx < 6; ++cx) {
                const std::shared_ptr<QcChunk> chunk = generator.generate({offset + cx, offset + cz});
                for (int y = 0; y < QcWorld::worldHeight; ++y) {
                    for (int z = 0; z < QcWorld::chunkSize; ++z) {
                        for (int x = 0; x < QcWorld::chunkSize; ++x) {
                            ++census.counts[local(content->block(chunk->block(x, y, z)).name)][static_cast<std::size_t>(y)];
                        }
                    }
                }
                census.columns += QcWorld::chunkSize * QcWorld::chunkSize;
            }
        }
        return census;
    }

    const Census &censusOf(qint64 seed)
    {
        if (!m_census.contains(seed)) {
            m_census.insert(seed, census(m_content, seed, 4));
        }
        return m_census[seed];
    }

private slots:
    void theLayerTurnsStoneIntoDeepslateBelowThirtyFive_data()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : seeds()) {
            QTest::addRow("%lld", static_cast<long long>(seed)) << seed;
        }
    }

    void theLayerTurnsStoneIntoDeepslateBelowThirtyFive()
    {
        QFETCH(qint64, seed);
        const Census &census = censusOf(seed);
        for (int y = 1; y <= 31; ++y) {
            QCOMPARE(census.at(u"stone"_s, y), 0);
        }
        for (int y = 35; y < 80; ++y) {
            QCOMPARE(census.at(u"deepslate"_s, y), 0);
        }
        // Between them the share falls by a quarter per block, as the reference's over eight.
        for (int y = 32; y <= 34; ++y) {
            const double deep = census.at(u"deepslate"_s, y);
            const double share = deep / (deep + census.at(u"stone"_s, y));
            QVERIFY2(std::abs(share - (35 - y) / 4.0) < 0.08, qPrintable(u"y %1: share %2"_s.arg(y).arg(share)));
        }
        QVERIFY(census.between(u"deepslate"_s, 1, 31) > census.columns * 15);
    }

    void oresTakeTheirDeepslateVariantsInTheLayer_data() { theLayerTurnsStoneIntoDeepslateBelowThirtyFive_data(); }

    void oresTakeTheirDeepslateVariantsInTheLayer()
    {
        QFETCH(qint64, seed);
        const Census &census = censusOf(seed);
        for (const QString &ore : {u"coal"_s, u"iron"_s, u"copper"_s, u"gold"_s, u"lapis"_s, u"diamond"_s, u"signal"_s}) {
            QCOMPARE(census.between(ore + u"_ore"_s, 1, 31), 0);
            QCOMPARE(census.between(u"deepslate_"_s + ore + u"_ore"_s, 35, QcWorld::worldHeight - 1), 0);
        }
        for (const QString &ore : {u"iron"_s, u"copper"_s, u"gold"_s, u"diamond"_s, u"signal"_s}) {
            QVERIFY2(census.between(u"deepslate_"_s + ore + u"_ore"_s, 1, 34) > 0, qPrintable(ore));
        }
        // Tuff lumps lie only in the deepslate (and the iron veins' filler below 28).
        QCOMPARE(census.between(u"tuff"_s, 32, QcWorld::worldHeight - 1), 0);
        QVERIFY(census.between(u"tuff"_s, 1, 31) > 0);
    }

    void largeVeinsHoldOreRawBlocksAndFiller_data() { theLayerTurnsStoneIntoDeepslateBelowThirtyFive_data(); }

    void largeVeinsHoldOreRawBlocksAndFiller()
    {
        QFETCH(qint64, seed);
        const Census &census = censusOf(seed);
        // Granite only fills the copper veins (31–56), raw iron blocks only lie in iron veins
        // (2–27), raw copper blocks only in copper veins.
        QCOMPARE(census.between(u"granite"_s, 0, 30) + census.between(u"granite"_s, 57, QcWorld::worldHeight - 1), 0);
        QCOMPARE(census.between(u"raw_iron_block"_s, 28, QcWorld::worldHeight - 1), 0);
        QCOMPARE(census.between(u"raw_copper_block"_s, 0, 30) + census.between(u"raw_copper_block"_s, 57, QcWorld::worldHeight - 1), 0);
        qInfo("seed %lld: granite %d, raw copper %d, raw iron %d, copper ore in band %d", static_cast<long long>(seed),
              census.between(u"granite"_s, 31, 56), census.between(u"raw_copper_block"_s, 31, 56), census.between(u"raw_iron_block"_s, 2, 27),
              census.between(u"copper_ore"_s, 31, 56) + census.between(u"deepslate_copper_ore"_s, 31, 56));
    }

    void largeVeinsAreCommonOverManySeeds()
    {
        // A window of 36 chunks may lie where the toggle is weak; over all seeds both kinds of
        // vein, their raw blocks and their filler show up.
        int granite = 0;
        int rawCopper = 0;
        int rawIron = 0;
        int veinTuff = 0;
        for (const qint64 seed : seeds()) {
            const Census &census = censusOf(seed);
            granite += census.between(u"granite"_s, 31, 56);
            rawCopper += census.between(u"raw_copper_block"_s, 31, 56);
            rawIron += census.between(u"raw_iron_block"_s, 2, 27);
            veinTuff += census.between(u"tuff"_s, 2, 27);
        }
        QVERIFY(granite > 500);
        QVERIFY(rawCopper > 0);
        QVERIFY(rawIron > 0);
        QVERIFY(veinTuff > 500);
    }

    void oresSpreadAsInTheReference()
    {
        // Diamonds thin out upwards from the bottom, gold peaks around 23, emeralds and the
        // upper iron and coal lie high up (decision E-1482).
        Census all;
        for (const qint64 seed : seeds()) {
            const Census &census = censusOf(seed);
            for (auto it = census.counts.begin(); it != census.counts.end(); ++it) {
                for (int y = 0; y < QcWorld::worldHeight; ++y) {
                    all.counts[it.key()][static_cast<std::size_t>(y)] += it.value()[static_cast<std::size_t>(y)];
                }
            }
        }
        const int lowDiamonds = all.between(u"deepslate_diamond_ore"_s, 1, 14);
        const int highDiamonds = all.between(u"deepslate_diamond_ore"_s, 27, 45) + all.between(u"diamond_ore"_s, 27, 45);
        QVERIFY2(lowDiamonds > 2 * highDiamonds, qPrintable(u"%1 low, %2 high"_s.arg(lowDiamonds).arg(highDiamonds)));
        const double gold = all.meanHeight(u"deepslate_gold_ore"_s) * all.between(u"deepslate_gold_ore"_s, 0, 255)
                            + all.meanHeight(u"gold_ore"_s) * all.between(u"gold_ore"_s, 0, 255);
        const double goldMean = gold / (all.between(u"deepslate_gold_ore"_s, 0, 255) + all.between(u"gold_ore"_s, 0, 255));
        QVERIFY2(goldMean > 14.0 && goldMean < 32.0, qPrintable(QString::number(goldMean)));
        QCOMPARE(all.between(u"diamond_ore"_s, 50, 255), 0);
        qInfo("diamond low %d high %d, gold mean %.1f, coal mean %.1f, iron mean %.1f", lowDiamonds, highDiamonds, goldMean,
              all.meanHeight(u"coal_ore"_s), all.meanHeight(u"iron_ore"_s));
    }

    void versionThreeHasNoDeepRock()
    {
        const Census old = census(m_content, 42, 3);
        for (const QString &block : {u"deepslate"_s, u"tuff"_s, u"granite"_s, u"deepslate_iron_ore"_s, u"raw_iron_block"_s}) {
            QCOMPARE(old.between(block, 0, QcWorld::worldHeight - 1), 0);
        }
        QVERIFY(old.between(u"stone"_s, 1, 31) > 0);
    }

    void theBuildingSetCraftsCutsAndSmelts()
    {
        const auto crafted = [this](const QList<std::pair<int, const char *>> &cells, int size) {
            return QcTestUtil::crafted(*m_content, cells, size);
        };
        const auto square = [](const char *name) { return QList<std::pair<int, const char *>>{{0, name}, {1, name}, {3, name}, {4, name}}; };
        QCOMPARE(crafted(square("cobbled_deepslate"), 3), std::make_pair(u"qtcraft:polished_deepslate"_s, 4));
        QCOMPARE(crafted(square("polished_deepslate"), 3), std::make_pair(u"qtcraft:deepslate_bricks"_s, 4));
        QCOMPARE(crafted(square("deepslate_bricks"), 3), std::make_pair(u"qtcraft:deepslate_tiles"_s, 4));
        QCOMPARE(crafted({{0, "cobbled_deepslate_slab"}, {3, "cobbled_deepslate_slab"}}, 3),
                 std::make_pair(u"qtcraft:chiseled_deepslate"_s, 1));
        // Cobbled deepslate serves as cobblestone for stone tools.
        QCOMPARE(crafted({{0, "cobbled_deepslate"}, {1, "cobbled_deepslate"}, {2, "cobbled_deepslate"}, {4, "stick"}, {7, "stick"}}, 3),
                 std::make_pair(u"qtcraft:stone_pickaxe"_s, 1));

        for (const QString &part : {u"cobbled_deepslate"_s, u"polished_deepslate"_s, u"deepslate_brick"_s, u"deepslate_tile"_s}) {
            for (const QString &suffix : {u"_stairs"_s, u"_slab"_s, u"_wall"_s}) {
                QVERIFY2(m_content->blockId(u"qtcraft:"_s + part + suffix).has_value(), qPrintable(part + suffix));
            }
        }

        const auto cuts = [this](const QString &from, const QString &into) {
            return std::ranges::any_of(m_content->stonecuttingRecipes(), [&](const QcSmeltingRecipe &recipe) {
                return recipe.inputItem == u"qtcraft:"_s + from && recipe.resultItem == u"qtcraft:"_s + into;
            });
        };
        QVERIFY(cuts(u"cobbled_deepslate"_s, u"deepslate_tiles"_s));
        QVERIFY(cuts(u"cobbled_deepslate"_s, u"deepslate_tile_stairs"_s));
        QVERIFY(cuts(u"polished_deepslate"_s, u"deepslate_brick_wall"_s));
        QVERIFY(cuts(u"deepslate_bricks"_s, u"deepslate_tiles"_s));

        const auto smelts = [this](const QString &from, const QString &into) {
            return std::ranges::any_of(m_content->smeltingRecipes(), [&](const QcSmeltingRecipe &recipe) {
                return recipe.inputItem == u"qtcraft:"_s + from && recipe.resultItem == u"qtcraft:"_s + into;
            });
        };
        QVERIFY(smelts(u"cobbled_deepslate"_s, u"deepslate"_s));
        QVERIFY(smelts(u"deepslate_bricks"_s, u"cracked_deepslate_bricks"_s));
        QVERIFY(smelts(u"deepslate_tiles"_s, u"cracked_deepslate_tiles"_s));
    }

    void deepslateDropsCobbledAndItsOresAsInStone()
    {
        const auto block = [this](const QString &name) { return m_content->block(*m_content->blockId(u"qtcraft:"_s + name)); };
        QCOMPARE(block(u"deepslate"_s).drops.size(), 1);
        QCOMPARE(block(u"deepslate"_s).drops.first().item, u"qtcraft:cobbled_deepslate"_s);
        QCOMPARE(block(u"deepslate"_s).hardness, 3.0);
        QCOMPARE(block(u"tuff"_s).hardness, 1.5);
        for (const QString &ore : {u"coal"_s, u"iron"_s, u"copper"_s, u"gold"_s, u"lapis"_s, u"diamond"_s, u"emerald"_s, u"signal"_s}) {
            const QcBlockDefinition &stone = block(ore + u"_ore"_s);
            const QcBlockDefinition &deep = block(u"deepslate_"_s + ore + u"_ore"_s);
            QCOMPARE(deep.hardness, 4.5);
            QCOMPARE(deep.toolLevel, stone.toolLevel);
            QCOMPARE(deep.drops.size(), stone.drops.size());
            QCOMPARE(deep.drops.first().item, stone.drops.first().item);
        }
    }
};

QTEST_GUILESS_MAIN(TestDeepRock)
#include "test_deep_rock.moc"
