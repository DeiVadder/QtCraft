// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcDripstoneRules.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/caves/QcCaveBiomes.h"
#include "worldgen/caves/QcDripstoneCaves.h"
#include "worldgen/terrain/QcTerrainGenerator.h"

#include <QTest>

#include <algorithm>
#include <array>
#include <optional>

using namespace Qt::StringLiterals;

// The dripstone caves of overworld version 4 (package 101.3, decision E-1518), a cave biome of
// decision E-1495: inland caves of the biome hold blocks of dripstone and pointed dripstone, every spike is held by rock or by the
// spike behind it and ends in a tip, the biome covers a share of the land near the role model's,
// version 3 has none of it and a chunk generates alike every time. Fixed seeds plus one random
// seed per run (decision E-846).
class TestDripstoneCaves : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    const qint64 m_randomSeed = QcTestUtil::randomSeed();
    // 1525362777 and 452133834 had spikes whose rock a mine shaft corridor carved away later.
    static constexpr std::array<qint64, 5> fixedSeeds{7, 42, 20261017, 1525362777, 452133834};

    std::array<qint64, 6> seeds() const
    {
        return {fixedSeeds[0], fixedSeeds[1], fixedSeeds[2], fixedSeeds[3], fixedSeeds[4], m_randomSeed};
    }

    QcBlockId block(const QString &name) const { return m_content->blockId(name).value_or(qcAirBlockId); }

    // The index of the biome dripstone_caves among the content's biomes, -1 if missing.
    int biomeIndex() const
    {
        const QList<QcBiomeDefinition> &biomes = m_content->worldgen().biomes();
        const auto found = std::ranges::find(biomes, u"qtcraft:dripstone_caves"_s, &QcBiomeDefinition::name);
        return found == biomes.end() ? -1 : static_cast<int>(found - biomes.begin());
    }

    double continent() const { return m_content->worldgen().biomes().at(biomeIndex()).cave.continentalness; }

    // A chunk whose middle lies well inside the biome's continent, searched on a coarse grid.
    static std::optional<QcChunkPos> inlandChunk(const QcTerrainGenerator &generator, double continent)
    {
        for (int radius = 0; radius <= 64; ++radius) {
            for (int cx = -radius; cx <= radius; ++cx) {
                for (int cz = -radius; cz <= radius; ++cz) {
                    if (std::max(std::abs(cx), std::abs(cz)) != radius) {
                        continue;
                    }
                    const QcChunkPos pos{cx * 8, cz * 8};
                    if (generator.continentAt(pos.x * QcWorld::chunkSize + 8, pos.z * QcWorld::chunkSize + 8) >= continent + 0.1) {
                        return pos;
                    }
                }
            }
        }
        return std::nullopt;
    }

    // Counts of the dripstone of a chunk, and the first spike not held or not ending in a tip.
    struct Count
    {
        int blocks = 0;
        int spikes = 0;
        int loose = 0;
        // The first loose spike: local position, direction, thickness, behind and ahead.
        QString firstLoose;
    };

    // A description of the spike at `x y z` pointing `towards` if it is loose: no hold behind it,
    // or a tip where it goes on (or none where it ends).
    std::optional<QString> looseSpike(const QcChunk &chunk, QcBlockPos at, QcBlockFace towards) const
    {
        const int step = towards == QcBlockFace::Up ? 1 : -1;
        const QcBlockId behind = chunk.block(at.x, at.y - step, at.z);
        const QcBlockId ahead = chunk.block(at.x, at.y + step, at.z);
        const bool held = QcDripstoneRules::direction(*m_content, behind) == towards || m_content->block(behind).solid;
        const bool continues = QcDripstoneRules::direction(*m_content, ahead) == towards;
        const std::optional<QcDripstoneRules::Thickness> thickness = QcDripstoneRules::thickness(*m_content, chunk.block(at.x, at.y, at.z));
        const bool tip = thickness == QcDripstoneRules::Thickness::Tip || thickness == QcDripstoneRules::Thickness::TipMerge;
        if (held && continues != tip) {
            return std::nullopt;
        }
        const int thick = thickness ? static_cast<int>(*thickness) : -1;
        return u"%1 %2 %3 step %4 thickness %5 behind %6 ahead %7"_s.arg(at.x).arg(at.y).arg(at.z).arg(step).arg(thick)
            .arg(m_content->block(behind).name, m_content->block(ahead).name);
    }

    Count counted(const QcChunk &chunk) const
    {
        Count count;
        const QcBlockId dripstone = block(u"qtcraft:dripstone_block"_s);
        for (int y = 1; y < QcWorld::worldHeight - 1; ++y) {
            for (int z = 0; z < QcWorld::chunkSize; ++z) {
                for (int x = 0; x < QcWorld::chunkSize; ++x) {
                    const QcBlockId here = chunk.block(x, y, z);
                    count.blocks += here == dripstone ? 1 : 0;
                    const std::optional<QcBlockFace> towards = QcDripstoneRules::direction(*m_content, here);
                    if (!towards) {
                        continue;
                    }
                    ++count.spikes;
                    const std::optional<QString> loose = looseSpike(chunk, {x, y, z}, *towards);
                    count.loose += loose ? 1 : 0;
                    if (loose && count.firstLoose.isEmpty()) {
                        count.firstLoose = *loose;
                    }
                }
            }
        }
        return count;
    }

private slots:
    void theBiomeIsACaveBiome()
    {
        QVERIFY(biomeIndex() >= 0);
        const QcCaveBiomeDefinition &cave = m_content->worldgen().biomes().at(biomeIndex()).cave;
        QVERIFY(cave.cave);
        QCOMPARE(cave.dripstone.block, u"qtcraft:dripstone_block"_s);
        QCOMPARE(cave.dripstone.pointed, u"qtcraft:pointed_dripstone"_s);
        QVERIFY(cave.continentalness > 0.0);
        QVERIFY(cave.minDepth < cave.maxDepth);

        // Deep under a column far inland the cave biome answers, near the surface and in version
        // 3 none does.
        QcTerrainGenerator generator(m_content, 7);
        QVERIFY(generator.dripstoneCaves().any());
        generator.setVersion(4);
        const std::optional<QcChunkPos> centre = inlandChunk(generator, continent());
        QVERIFY(centre);
        const QcTerrainColumn column = generator.column(centre->x * QcWorld::chunkSize + 8, centre->z * QcWorld::chunkSize + 8);
        const int deep = QcCaveBiomes::ownHeight(QcCaveBiomes::vanillaHeight(column.height - 1) - (cave.minDepth + cave.maxDepth) / 2.0);
        QCOMPARE(generator.caveBiomes().at(column, deep), biomeIndex());
        QCOMPARE(generator.caveBiomes().at(column, column.height - 2), -1);
        generator.setVersion(3);
        QCOMPARE(generator.caveBiomes().at(column, deep), -1);
    }

    void inlandCavesHoldDripstone()
    {
        for (const qint64 seed : seeds()) {
            QcTerrainGenerator generator(m_content, seed);
            generator.setVersion(4);
            const std::optional<QcChunkPos> centre = inlandChunk(generator, continent());
            QVERIFY2(centre, qPrintable(u"seed %1"_s.arg(seed)));

            Count total;
            for (int dx = -2; dx <= 2; ++dx) {
                for (int dz = -2; dz <= 2; ++dz) {
                    const Count count = counted(*generator.generate({centre->x + dx, centre->z + dz}));
                    total.blocks += count.blocks;
                    total.spikes += count.spikes;
                    total.loose += count.loose;
                    if (!count.firstLoose.isEmpty()) {
                        qWarning("seed %lld chunk %d %d: loose spike at %s", seed, centre->x + dx, centre->z + dz, qPrintable(count.firstLoose));
                    }
                }
            }
            qInfo("seed %lld: %d dripstone blocks, %d pointed dripstone in 5 x 5 chunks", seed, total.blocks, total.spikes);
            QVERIFY2(total.blocks > 50, qPrintable(u"seed %1"_s.arg(seed)));
            QVERIFY2(total.spikes > 20, qPrintable(u"seed %1"_s.arg(seed)));
            QCOMPARE(total.loose, 0);

            // Version 3 has none, and the chunk generates alike every time.
            QcTerrainGenerator older(m_content, seed);
            older.setVersion(3);
            const Count none = counted(*older.generate(*centre));
            QCOMPARE(none.blocks + none.spikes, 0);
            const std::shared_ptr<QcChunk> first = generator.generate(*centre);
            const std::shared_ptr<QcChunk> second = generator.generate(*centre);
            for (int y = 0; y < QcWorld::worldHeight; ++y) {
                for (int i = 0; i < QcWorld::chunkSize * QcWorld::chunkSize; ++i) {
                    QCOMPARE(first->block(i % QcWorld::chunkSize, y, i / QcWorld::chunkSize), second->block(i % QcWorld::chunkSize, y, i / QcWorld::chunkSize));
                }
            }
        }
    }

    void theBiomeCoversPartOfTheLand()
    {
        const double least = continent();
        for (const qint64 seed : seeds()) {
            QcTerrainGenerator generator(m_content, seed);
            generator.setVersion(4);
            int land = 0;
            int inside = 0;
            for (int x = -6000; x < 6000; x += 75) {
                for (int z = -6000; z < 6000; z += 75) {
                    const double value = generator.continentAt(x, z);
                    land += value > -0.15 ? 1 : 0;
                    inside += value >= least ? 1 : 0;
                }
            }
            const double share = static_cast<double>(inside) / std::max(land, 1);
            qInfo("seed %lld: dripstone caves under %.1f %% of the land", seed, 100.0 * share);
            QVERIFY2(share > 0.03 && share < 0.25, qPrintable(u"seed %1: %2"_s.arg(seed).arg(share)));
        }
    }
};

QTEST_GUILESS_MAIN(TestDripstoneCaves)
#include "test_dripstone_caves.moc"
