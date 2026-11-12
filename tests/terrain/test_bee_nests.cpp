// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcPhysics.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "fixtures/QcTestWorld.h"
#include "server/plants/QcPlantManager.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/terrain/QcTreeNests.h"
#include "worldgen/terrain/QcTreeShape.h"

#include <QScopeGuard>
#include <QTest>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

constexpr int groundY = 63;

} // namespace

// Bee nests on trees (decision E-1282): where a nest hangs, how often the biomes ask for one, the
// generator's nests from version 4 on and saplings growing next to flowers.
class TestBeeNests : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    QcBlockId block(const QString &name) const { return *m_content->blockId(name); }
    QString nameOf(std::optional<QcBlockId> id) const { return id ? m_content->block(*id).name : u"unloaded"_s; }

    QcTreeShape::Params treeParams(const QString &feature) const
    {
        const QList<QcFeatureDefinition> &features = m_content->worldgen().features();
        const auto it = std::ranges::find(features, feature, &QcFeatureDefinition::name);
        Q_ASSERT(it != features.end());
        return QcTreeShape::paramsOf(*m_content, *it);
    }

    // The fixed seeds and the random one of this run (decision E-846).
    static QList<qint64> seeds() { return {7, 42, 1234, QcTestUtil::randomSeed()}; }

    struct NestCount
    {
        int nests = 0;
        int trees = 0;
        // Nests not facing south, without a log behind them or with a blocked front.
        QStringList wrong;
    };

    // The bee nests in the plains and flower valley chunks the generator with `seed` and `version`
    // builds within 40 chunks of the origin, at most `limit` chunks.
    NestCount nestsIn(qint64 seed, int version, int limit) const
    {
        QcTerrainGenerator terrain(m_content, seed);
        terrain.setVersion(version);
        NestCount count;
        int chunks = 0;
        const auto logChunks = qScopeGuard([&] { qInfo("seed %lld: %d plains and flower valley chunks", seed, chunks); });
        for (int cell = 0; cell < 81 * 81 && chunks < limit; ++cell) {
            const QcChunkPos pos{cell % 81 - 40, cell / 81 - 40};
            const QString biome = terrain.biomeAt(pos.x * QcWorld::chunkSize + 8, pos.z * QcWorld::chunkSize + 8);
            if (biome != u"qtcraft:plains"_s && biome != u"qtcraft:flower_valley"_s) {
                continue;
            }
            ++chunks;
            const std::shared_ptr<QcChunk> chunk = terrain.generate(pos);
            for (int index = 0; index < QcWorld::chunkSize * QcWorld::chunkSize * QcWorld::worldHeight; ++index) {
                const int x = index % QcWorld::chunkSize;
                const int z = index / QcWorld::chunkSize % QcWorld::chunkSize;
                const int y = index / (QcWorld::chunkSize * QcWorld::chunkSize);
                const QcBlockId id = chunk->block(x, y, z);
                if (y > 0 && m_content->block(id).name.endsWith(u"_log"_s) && !m_content->block(chunk->block(x, y - 1, z)).name.endsWith(u"_log"_s)) {
                    ++count.trees;
                }
                if (nameOf(id) != u"qtcraft:bee_nest"_s) {
                    continue;
                }
                ++count.nests;
                const bool south = m_content->property(id, u"facing"_s) == u"south"_s;
                const bool front = z == QcWorld::chunkSize - 1 || chunk->block(x, y, z + 1) == qcAirBlockId;
                const auto isLog = [&](int dx, int dz) {
                    const int lx = x + dx;
                    const int lz = z + dz;
                    const bool inside = lx >= 0 && lx < QcWorld::chunkSize && lz >= 0 && lz < QcWorld::chunkSize;
                    return !inside || m_content->block(chunk->block(lx, y, lz)).name.endsWith(u"_log"_s);
                };
                if (!south || !front || !(isLog(0, -1) || isLog(-1, 0) || isLog(1, 0))) {
                    count.wrong.append(u"%1 %2 %3 in %4 %5"_s.arg(x).arg(y).arg(z).arg(pos.x).arg(pos.z));
                }
            }
        }
        return count;
    }

    struct Grown
    {
        int trees = 0;
        QList<QcBlockPos> nests;
    };

    // Plants 64 oak saplings 8 blocks apart, each with a poppy beside it when `flowers`, and lets
    // them grow with a plant manager seeded `seed`.
    Grown growOaks(quint64 seed, bool flowers) const
    {
        QcTestWorld world(*m_content);
        world.fillBox({-36, groundY, -36}, {36, groundY, 36}, block(u"qtcraft:grass_block"_s));
        QcPlantManager plants(m_content, seed);
        QcBlockEntities entities(m_content);
        const QcBlockId sapling = block(u"qtcraft:oak_sapling"_s);
        QList<QcBlockPos> saplings;
        for (int index = 0; index < 64; ++index) {
            const QcBlockPos pos{index % 8 * 8 - 28, groundY + 1, index / 8 * 8 - 28};
            world.set(pos, sapling);
            if (flowers) {
                world.set(pos.offset(2, 0, 2), block(u"qtcraft:poppy"_s));
            }
            plants.saplingPlaced(entities, pos, sapling);
            saplings.append(pos);
        }

        const auto setBlock = [&world](QcBlockPos pos, QcBlockId id) {
            world.set(pos, id);
            return true;
        };
        const auto breakBlock = [&world](QcBlockPos pos) { world.set(pos, qcAirBlockId); };
        const int ticks = static_cast<int>(std::ceil((m_content->block(sapling).sapling.maxSeconds + 1.0) / QcPhysics::tickDuration));
        for (int tick = 0; tick < ticks; ++tick) {
            plants.tick(world, entities, QcPhysics::tickDuration, {[](QcBlockPos) { return true; }, setBlock, breakBlock});
        }

        Grown grown;
        grown.trees = static_cast<int>(std::ranges::count_if(saplings, [&](QcBlockPos pos) { return world.blockAt(pos) != sapling; }));
        grown.nests = plants.takeGrownNests();
        for (const QcBlockPos &nest : std::as_const(grown.nests)) {
            if (nameOf(world.blockAt(nest)) != u"qtcraft:bee_nest"_s) {
                grown.trees = -1;
            }
        }
        return grown;
    }

private slots:
    void aNestHangsBelowTheLeavesFacingSouth()
    {
        const QcTreeShape::Params oak = treeParams(u"qtcraft:oak_tree"_s);
        QCOMPARE(nameOf(oak.nest), u"qtcraft:bee_nest"_s);
        QCOMPARE(m_content->property(oak.nest, u"facing"_s), u"south"_s);
        QCOMPARE(treeParams(u"qtcraft:spruce_tree"_s).nest, qcAirBlockId);

        // Like the role model's decorator, a tree whose lowest leaves fill the cells beside the
        // trunk just above the ground (the shortest oaks) has no room for a nest.
        int spots = 0;
        for (int index = 0; index < 200; ++index) {
            const QcBlockPos base{index * 7, groundY + 1, -index * 3};
            const double random = (index % 20) / 20.0;
            const std::optional<QcBlockPos> nest = QcTreeNests::spot(oak, base, random, 99);
            if (!nest) {
                QCOMPARE(QcTreeShape::height(oak, random), oak.minHeight);
                continue;
            }
            ++spots;
            // On the south, east or west side of the trunk, above the ground block of the trunk.
            const QcBlockPos offset{nest->x - base.x, nest->y - base.y, nest->z - base.z};
            QVERIFY(offset.y >= 1 && offset.y <= QcTreeShape::height(oak, random));
            QVERIFY((offset.x == 0 && offset.z == 1) || (std::abs(offset.x) == 1 && offset.z == 0));
        }
        QVERIFY2(spots > 100, qPrintable(QString::number(spots)));
    }

    void theRollFollowsTheChance()
    {
        int chosen = 0;
        for (int index = 0; index < 20000; ++index) {
            const QcBlockPos base{index % 200, 70, index / 200};
            QVERIFY(!QcTreeNests::chosen(0.0, 5, base));
            chosen += QcTreeNests::chosen(0.05, 5, base) ? 1 : 0;
        }
        QVERIFY2(chosen > 800 && chosen < 1200, qPrintable(QString::number(chosen)));
    }

    void plainsAndFlowerValleysHaveNestsFromVersionFour()
    {
        int nests = 0;
        const QList<qint64> testSeeds = seeds();
        for (const qint64 seed : testSeeds) {
            const NestCount current = nestsIn(seed, QcTreeNests::firstVersion, 120);
            qInfo("seed %lld: %d nests on %d trees in the plains and flower valley chunks", seed, current.nests, current.trees);
            QVERIFY2(current.wrong.isEmpty(), qPrintable(current.wrong.join(u", "_s)));
            nests += current.nests;
            if (seed == 42) {
                QCOMPARE(nestsIn(seed, QcTreeNests::firstVersion - 1, 120).nests, 0);
            }
        }
        QVERIFY(nests > 0);
    }

    void saplingsNextToFlowersSometimesGrowANest()
    {
        int trees = 0;
        int nests = 0;
        for (const quint64 seed : {1ULL, 2ULL, 3ULL, 4ULL, static_cast<quint64>(QcTestUtil::randomSeed())}) {
            const Grown grown = growOaks(seed, true);
            QVERIFY2(grown.trees >= 0, "a reported nest is not in the world");
            trees += grown.trees;
            nests += static_cast<int>(grown.nests.size());
        }
        qInfo("%d nests on %d trees grown next to flowers", nests, trees);
        QVERIFY(trees > 250);
        QVERIFY(nests > 0 && nests < trees / 6);

        const Grown bare = growOaks(1, false);
        QVERIFY(bare.trees > 50);
        QVERIFY(bare.nests.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestBeeNests)
#include "test_bee_nests.moc"
