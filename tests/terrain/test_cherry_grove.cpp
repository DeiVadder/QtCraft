// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcPhysics.h"
#include "common/world/QcChunk.h"
#include "fixtures/QcTestUtil.h"
#include "fixtures/QcTestWorld.h"
#include "server/plants/QcPlantManager.h"
#include "worldgen/terrain/QcCherryCrown.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/terrain/QcTreeShape.h"

#include <QHash>
#include <QTest>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

constexpr int groundY = 63;

QcChunkPos chunkOf(QcBlockPos pos)
{
    return {static_cast<int>(std::floor(pos.x / static_cast<double>(QcWorld::chunkSize))),
            static_cast<int>(std::floor(pos.z / static_cast<double>(QcWorld::chunkSize)))};
}

// Whether a log of `logs` lies within `reach` blocks of `pos` on every axis.
bool nearLog(const QList<QcBlockPos> &logs, QcBlockPos pos, int reach)
{
    return std::ranges::any_of(logs, [&](QcBlockPos log) {
        return std::abs(log.x - pos.x) <= reach && std::abs(log.y - pos.y) <= reach && std::abs(log.z - pos.z) <= reach;
    });
}

// The logs and leaves of one tree.
struct Tree
{
    QList<QcBlockPos> logs;
    QList<QcBlockPos> lyingLogs;
    QList<QcBlockPos> leaves;
};

} // namespace

// The cherry grove (decisions E-1490 to E-1494): the cherry wood set, the tree of the role model
// with bent branches and wide crowns, its sapling, and the grove on the slopes of the mountain
// chains of generator version 4 with its trees and petals. Fixed seeds plus a random one per run
// (decision E-846), in the log; QC_TEST_SEED sets it.
class TestCherryGrove : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    QcBlockId block(const QString &name) const { return *m_content->blockId(name); }
    bool is(QcBlockId id, const QString &name) const { return m_content->isValidBlock(id) && m_content->block(id).name == name; }

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : {qint64{42}, qint64{7}, randomSeed()}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    QcTreeShape::Params cherryParams() const
    {
        const auto &features = m_content->worldgen().features();
        const auto feature = std::ranges::find(features, u"qtcraft:cherry_tree"_s, &QcFeatureDefinition::name);
        return QcTreeShape::paramsOf(*m_content, *feature);
    }

    Tree buildTree(const QcTreeShape::Params &params, QcBlockPos base, double random, quint64 seed) const
    {
        Tree tree;
        QcTreeShape::build(params, base, random, seed, [&](QcBlockPos pos, QcBlockId id, bool) {
            if (id == params.leaves) {
                tree.leaves.append(pos);
            } else if (m_content->isSameBlock(id, params.trunk)) {
                tree.logs.append(pos);
                if (id != params.trunk) {
                    tree.lyingLogs.append(pos);
                }
            }
            return true;
        });
        return tree;
    }

    // Whether the column at `x`, `z` and the eight 24 blocks around it lie in the cherry grove, on
    // land above the lakes.
    static bool inGrove(const QcTerrainGenerator &terrain, int x, int z)
    {
        for (int cell = 0; cell < 9; ++cell) {
            const int cx = x + (cell % 3 - 1) * 24;
            const int cz = z + (cell / 3 - 1) * 24;
            if (terrain.biomeAt(cx, cz) != u"qtcraft:cherry_grove"_s || terrain.column(cx, cz).height < groundY + 4) {
                return false;
            }
        }
        return true;
    }

    // The first column of the cherry grove of `terrain` with grove all around it, searched on a grid
    // outward from the origin.
    std::optional<QcBlockPos> groveColumn(const QcTerrainGenerator &terrain) const
    {
        constexpr int step = 64;
        constexpr int rings = 64;
        for (int ring = 0; ring < rings; ++ring) {
            for (int i = -ring; i <= ring; ++i) {
                for (const auto &[x, z] : {std::pair{i, -ring}, std::pair{i, ring}, std::pair{-ring, i}, std::pair{ring, i}}) {
                    if (inGrove(terrain, x * step, z * step)) {
                        return QcBlockPos{x * step, 0, z * step};
                    }
                }
            }
        }
        return std::nullopt;
    }

private slots:
    void cherryWoodHasEveryJungleBlock()
    {
        int jungleBlocks = 0;
        for (const QcBlockDefinition &definition : m_content->blocks()) {
            if (!definition.name.contains(u"jungle"_s)) {
                continue;
            }
            ++jungleBlocks;
            QString cherry = definition.name;
            cherry.replace(u"jungle"_s, u"cherry"_s);
            QVERIFY2(m_content->blockId(cherry).has_value(), qPrintable(cherry));
        }
        QVERIFY(jungleBlocks >= 17);
        QVERIFY(m_content->itemId(u"qtcraft:cherry_boat"_s).has_value());
        QCOMPARE(m_content->block(block(u"qtcraft:cherry_log"_s)).strippedInto, u"qtcraft:stripped_cherry_log"_s);
        QCOMPARE(m_content->block(block(u"qtcraft:cherry_wood"_s)).strippedInto, u"qtcraft:stripped_cherry_wood"_s);
        QCOMPARE(m_content->block(block(u"qtcraft:cherry_sapling"_s)).sapling.feature, u"qtcraft:cherry_tree"_s);

        // Four planks from each of the four logs, as every log of the role model's #cherry_logs.
        QStringList planksFrom;
        for (const QcRecipeDefinition &recipe : m_content->recipes()) {
            if (recipe.resultItem == u"qtcraft:cherry_planks"_s && recipe.resultCount == 4) {
                planksFrom.append(recipe.name);
            }
        }
        QCOMPARE(planksFrom.size(), 4);
    }

    void cherryTreeHasTheRoleModelsShape()
    {
        const QcTreeShape::Params params = cherryParams();
        QVERIFY(params.wide());
        QCOMPARE(QcTreeShape::reach(params), QcCherryCrown::reach);

        int widest = 0;
        int fullTrunks = 0;
        int lowestCrowns = 0;
        constexpr int trees = 300;
        for (int i = 0; i < trees; ++i) {
            const QcBlockPos base{i * 37, groundY + 1, i * 53};
            const Tree tree = buildTree(params, base, (i + 0.5) / trees, 42);
            QVERIFY(!tree.leaves.isEmpty());
            // The trunk bends: every tree has at least one branch lying sideways.
            QVERIFY2(!tree.lyingLogs.isEmpty(), qPrintable(QString::number(i)));

            int trunkTop = base.y;
            int highestLog = base.y;
            for (const QcBlockPos &log : tree.logs) {
                highestLog = std::max(highestLog, log.y);
                trunkTop = log.x == base.x && log.z == base.z ? std::max(trunkTop, log.y) : trunkTop;
            }
            // Three branches: the trunk itself goes on to the top of the tree (7 or 8 logs).
            fullTrunks += trunkTop - base.y + 1 >= params.minHeight ? 1 : 0;

            int lowestLeaf = QcWorld::worldHeight;
            for (const QcBlockPos &leaf : tree.leaves) {
                // No leaf decays: each stays within the reach of a log of its tree.
                QVERIFY2(nearLog(tree.logs, leaf, QcPlantManager::leafReach), qPrintable(u"tree %1 leaf %2 %3 %4"_s.arg(i).arg(leaf.x).arg(leaf.y).arg(leaf.z)));
                widest = std::max({widest, std::abs(leaf.x - base.x), std::abs(leaf.z - base.z)});
                lowestLeaf = std::min(lowestLeaf, leaf.y);
                QVERIFY(leaf.y <= base.y + params.maxHeight + 2);
            }
            // The crowns hang down around the ends of their branches.
            lowestCrowns += lowestLeaf <= highestLog - 3 ? 1 : 0;
        }
        qInfo("widest %d, full trunks %d, low crowns %d of %d trees", widest, fullTrunks, lowestCrowns, trees);
        QCOMPARE(widest, QcCherryCrown::reach);
        // One tree in three has three branches (the role model's weights 1:1:1).
        QVERIFY2(fullTrunks > trees / 5 && fullTrunks < trees / 2, qPrintable(QString::number(fullTrunks)));
        QVERIFY(lowestCrowns > trees / 2);
    }

    void saplingGrowsIntoACherryTree()
    {
        QcTestWorld world(*m_content);
        world.fillBox({-12, groundY, -12}, {12, groundY, 12}, block(u"qtcraft:grass_block"_s));
        const QcBlockId sapling = block(u"qtcraft:cherry_sapling"_s);
        const QcBlockPos at{0, groundY + 1, 0};
        world.set(at, sapling);

        QcPlantManager plants(m_content, 1);
        QcBlockEntities entities(m_content);
        plants.saplingPlaced(entities, at, sapling);
        const auto setBlock = [&world](QcBlockPos pos, QcBlockId id) {
            world.set(pos, id);
            return true;
        };
        const auto breakBlock = [&world](QcBlockPos pos) { world.set(pos, qcAirBlockId); };
        const int ticks = static_cast<int>(std::ceil((m_content->block(sapling).sapling.maxSeconds + 1.0) / QcPhysics::tickDuration));
        for (int tick = 0; tick < ticks; ++tick) {
            plants.tick(world, entities, QcPhysics::tickDuration, {[](QcBlockPos) { return true; }, setBlock, breakBlock});
        }

        QVERIFY(is(*world.blockAt(at), u"qtcraft:cherry_log"_s));
        int leaves = 0;
        for (int cell = 0; cell < 17 * 17 * 12; ++cell) {
            const QcBlockPos pos{cell % 17 - 8, groundY + 1 + cell / (17 * 17), cell / 17 % 17 - 8};
            leaves += is(*world.blockAt(pos), u"qtcraft:cherry_leaves"_s) ? 1 : 0;
        }
        QVERIFY2(leaves > 40, qPrintable(QString::number(leaves)));
    }

    void version3HasNoWideTrees()
    {
        QcTerrainGenerator terrain(m_content, 42);
        terrain.setVersion(3);
        for (int z = -4; z <= 4; ++z) {
            for (int x = -4; x <= 4; ++x) {
                QVERIFY(terrain.wideTrees().giantsNear({x * 7, z * 7}).isEmpty());
            }
        }
    }

    void groveGrowsTreesAndPetals_data() { addSeeds(); }
    void groveGrowsTreesAndPetals()
    {
        QFETCH(qint64, seed);
        const QcTerrainGenerator terrain(m_content, seed);
        const std::optional<QcBlockPos> grove = groveColumn(terrain);
        QVERIFY2(grove.has_value(), "no cherry grove near the origin");

        // The 5 × 5 chunks around the grove's column, the inner 3 × 3 counted.
        const QcChunkPos centre = chunkOf(*grove);
        QHash<QcChunkPos, std::shared_ptr<QcChunk>> chunks;
        for (int dz = -2; dz <= 2; ++dz) {
            for (int dx = -2; dx <= 2; ++dx) {
                chunks.insert({centre.x + dx, centre.z + dz}, terrain.generate({centre.x + dx, centre.z + dz}));
            }
        }
        QList<QcBlockPos> logs;
        QList<QcBlockPos> leaves;
        QSet<QString> petalStates;
        for (auto it = chunks.cbegin(); it != chunks.cend(); ++it) {
            for (int cell = 0; cell < QcWorld::chunkSize * QcWorld::chunkSize * QcWorld::worldHeight; ++cell) {
                const int lx = cell % QcWorld::chunkSize;
                const int lz = cell / QcWorld::chunkSize % QcWorld::chunkSize;
                const int y = cell / (QcWorld::chunkSize * QcWorld::chunkSize);
                const QcBlockId id = it.value()->block(lx, y, lz);
                const QcBlockPos pos{it.key().x * QcWorld::chunkSize + lx, y, it.key().z * QcWorld::chunkSize + lz};
                if (is(id, u"qtcraft:cherry_log"_s)) {
                    logs.append(pos);
                } else if (is(id, u"qtcraft:cherry_leaves"_s) && std::abs(it.key().x - centre.x) <= 1 && std::abs(it.key().z - centre.z) <= 1) {
                    leaves.append(pos);
                } else if (is(id, u"qtcraft:pink_petals"_s)) {
                    petalStates.insert(m_content->property(id, u"amount"_s) + m_content->property(id, u"facing"_s));
                }
            }
        }
        qInfo("seed %lld: grove at %d %d, %lld logs, %lld leaves, %lld petal states", static_cast<long long>(seed), grove->x, grove->z,
              static_cast<long long>(logs.size()), static_cast<long long>(leaves.size()), static_cast<long long>(petalStates.size()));
        QVERIFY(!logs.isEmpty());
        QVERIFY(!leaves.isEmpty());
        // Crowns are whole across chunk borders: every leaf has a log of its tree within reach.
        for (const QcBlockPos &leaf : std::as_const(leaves)) {
            QVERIFY2(nearLog(logs, leaf, QcPlantManager::leafReach), qPrintable(u"leaf %1 %2 %3"_s.arg(leaf.x).arg(leaf.y).arg(leaf.z)));
        }
        // Petals lie in one to four bunches, turned every way.
        QVERIFY2(petalStates.size() >= 8, qPrintable(QString::number(petalStates.size())));
    }
};

QTEST_GUILESS_MAIN(TestCherryGrove)
#include "test_cherry_grove.moc"
