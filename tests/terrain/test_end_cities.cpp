// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/core/QcIntMath.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/end/QcEndGenerator.h"
#include "worldgen/endcity/QcEndCityPlanner.h"

#include <QHash>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <thread>
#include <vector>

using namespace Qt::StringLiterals;

// The end cities of the outer islands (package 92.3a, decisions E-1370 to E-1374): only beyond
// the empty ring, on the highlands and midlands high enough, grown from their first house within
// the role model's depth and reach, with chests and shellwards that stand where the built chunks
// have room for them, the same in any order of the chunks, and the loot of the role model's
// treasure table. Fixed seeds plus a random one per run (decision E-846), in the log;
// QC_TEST_SEED sets it.
class TestEndCities : public QObject
{
    Q_OBJECT

private:
    using PlanPointer = std::shared_ptr<const QcEndCityPlan>;
    using Kind = QcEndCityPiece::Kind;

    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    // The regions searched: a square of 12 × 12 regions (3840 blocks) around the middle.
    static constexpr int regionSpan = 6;

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : {qint64{1}, qint64{42}, qint64{20261113}, randomSeed()}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The cities of the regions searched.
    static QList<PlanPointer> citiesOf(const QcEndGenerator &end)
    {
        QList<PlanPointer> cities;
        for (int rx = -regionSpan; rx < regionSpan; ++rx) {
            for (int rz = -regionSpan; rz < regionSpan; ++rz) {
                if (PlanPointer plan = end.cities().planOf(rx, rz)) {
                    cities.append(std::move(plan));
                }
            }
        }
        return cities;
    }

    // The first city of the regions searched that has a fat tower (and so chests).
    static PlanPointer cityWithChests(const QcEndGenerator &end)
    {
        const QList<PlanPointer> cities = citiesOf(end);
        const auto found = std::ranges::find_if(cities, [](const PlanPointer &city) {
            return std::ranges::any_of(city->pieces, [](const QcEndCityPiece &piece) { return piece.kind == Kind::FatTowerTop; });
        });
        return found == cities.end() ? nullptr : *found;
    }

    // The chunks a city's blocks reach.
    static QList<QcChunkPos> chunksOf(const QcEndCityPlan &city)
    {
        QList<QcChunkPos> chunks;
        for (int cz = city.bounds.minZ >> 4; cz <= city.bounds.maxZ >> 4; ++cz) {
            for (int cx = city.bounds.minX >> 4; cx <= city.bounds.maxX >> 4; ++cx) {
                chunks.append({cx, cz});
            }
        }
        return chunks;
    }

    // The block at the world cell `at` of the generated `chunks`.
    static QcBlockId blockAt(const QHash<QcChunkPos, std::shared_ptr<QcChunk>> &chunks, QcBlockPos at)
    {
        const std::shared_ptr<QcChunk> chunk = chunks.value(at.chunk());
        return chunk ? chunk->block(at.localX(), at.y, at.localZ()) : qcAirBlockId;
    }

private slots:
    // Cities start only beyond the ring, in the highlands or midlands, on rock at least 60 high.
    void citiesLieBeyondTheRing_data() { addSeeds(); }
    void citiesLieBeyondTheRing()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end(m_content, seed);
        QVERIFY2(end.warnings().isEmpty(), qPrintable(end.warnings().join(u"; "_s)));
        const QList<PlanPointer> cities = citiesOf(end);
        qInfo("seed %lld: %lld cities in %d regions", static_cast<long long>(seed), static_cast<long long>(cities.size()),
              4 * regionSpan * regionSpan);
        QVERIFY(cities.size() >= 3);
        for (const PlanPointer &city : cities) {
            const QcChunkPos chunk = city->start.chunk();
            QVERIFY(!QcEndOuterIslands::withinTheRing(chunk));
            const QcEndBiome biome = end.islands().biomeAt(city->start.x, city->start.z);
            QVERIFY(biome == QcEndBiome::Highlands || biome == QcEndBiome::Midlands);
            QVERIFY(city->start.y >= QcEndCities::minimumHeight);
            const std::optional<QcEndColumn> ground = end.islands().columnAt(city->start.x, city->start.z);
            QVERIFY(ground && ground->top - 1 >= city->start.y);
            QCOMPARE(end.cities().nearest(city->start, 16).place->at, city->start);
        }
    }

    // Each city grows from its house of three floors within the depth and the reach of the role
    // model, with at most one ship, and the planner gives the same city for the same seed.
    void piecesKeepTheRoleModelsLimits_data() { addSeeds(); }
    void piecesKeepTheRoleModelsLimits()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end(m_content, seed);
        const QcEndGenerator again(m_content, seed);
        const QList<PlanPointer> cities = citiesOf(end);
        qsizetype most = 0;
        QcBlockPos largest;
        for (const PlanPointer &city : cities) {
            const QList<QcEndCityPiece> &pieces = city->pieces;
            QVERIFY(pieces.size() >= 5);
            QCOMPARE(pieces.at(0).kind, Kind::BaseFloor);
            QCOMPARE(pieces.at(0).origin, city->start);
            QCOMPARE(pieces.at(1).kind, Kind::SecondFloor1);
            QCOMPARE(pieces.at(2).kind, Kind::ThirdFloor1);
            QCOMPARE(pieces.at(3).kind, Kind::ThirdRoof);
            QCOMPARE(pieces.at(4).kind, Kind::TowerBase);
            QVERIFY(std::ranges::all_of(pieces, [](const QcEndCityPiece &piece) { return piece.depth <= QcEndCityPlanner::maxDepth; }));
            QVERIFY(std::ranges::count(pieces, Kind::Ship, &QcEndCityPiece::kind) <= 1);
            QVERIFY(city->reach.contains(city->bounds.minX, city->bounds.minZ) && city->reach.contains(city->bounds.maxX, city->bounds.maxZ));
            QCOMPARE(city->reach.maxX - city->reach.minX + 1, (2 * QcEndCityPlan::reachChunks + 1) * QcWorld::chunkSize);
            if (pieces.size() > most) {
                most = pieces.size();
                largest = city->start;
            }

            // Another generator of the same seed plans the same pieces.
            const PlanPointer replanned = again.cities().planOf(qcFloorDiv(city->start.x, QcEndCities::regionSize),
                                                                qcFloorDiv(city->start.z, QcEndCities::regionSize));
            QVERIFY(replanned);
            QCOMPARE(replanned->pieces.size(), pieces.size());
            for (qsizetype i = 0; i < pieces.size(); ++i) {
                QCOMPARE(replanned->pieces.at(i).kind, pieces.at(i).kind);
                QCOMPARE(replanned->pieces.at(i).box(), pieces.at(i).box());
                QCOMPARE(replanned->pieces.at(i).turns, pieces.at(i).turns);
            }
        }
        qInfo("seed %lld: the largest city has %lld pieces, at %d %d %d", static_cast<long long>(seed), static_cast<long long>(most), largest.x,
              largest.y, largest.z);
    }

    // Towers grow on the houses' roofs and fat towers on towers, each piece where the role model
    // puts it against the piece it grows from.
    void piecesStandWhereTheRoleModelPutsThem()
    {
        QcEndCityPlanner planner(7);
        const QList<QcEndCityPiece> pieces = planner.plan({0, 64, 0}, 1);
        // Turned once clockwise: the second floor one block east and north of the base, the
        // third floor 4 higher, the roof 12 above the second floor.
        QCOMPARE(pieces.at(1).origin, (QcBlockPos{1, 64, -1}));
        QCOMPARE(pieces.at(2).origin, (QcBlockPos{2, 68, -2}));
        QCOMPARE(pieces.at(3).origin, (QcBlockPos{3, 76, -3}));
        QCOMPARE(pieces.at(4).origin.y, 73);
        QCOMPARE(pieces.at(5).kind, Kind::TowerPiece);
        QCOMPARE(pieces.at(5).origin.y, 80);
        // The base reaches west of its origin when turned once (the role model's pivot).
        QCOMPARE(pieces.at(0).box().low, (QcBlockPos{-9, 64, 0}));
        QCOMPARE(pieces.at(0).box().high, (QcBlockPos{0, 67, 9}));
    }

    // The chests of a built city hold chest blocks, the shellwards stand in free cells, and the
    // furnishing of the chunks names them with the city's treasure table.
    void chestsAndShellwardsStandInTheCity_data() { addSeeds(); }
    void chestsAndShellwardsStandInTheCity()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end(m_content, seed);
        const PlanPointer city = cityWithChests(end);
        QVERIFY(city);
        QVERIFY(!city->chests.isEmpty());
        QVERIFY(!city->sentries.isEmpty());
        QHash<QcChunkPos, std::shared_ptr<QcChunk>> chunks;
        int chestsFurnished = 0;
        int sentriesFurnished = 0;
        const QList<QcChunkPos> cityChunks = chunksOf(*city);
        for (const QcChunkPos pos : cityChunks) {
            chunks.insert(pos, end.generate(pos));
            const QcChunkFurnishing furnishing = end.furnishingIn(pos);
            chestsFurnished += static_cast<int>(furnishing.chests.size());
            sentriesFurnished += static_cast<int>(furnishing.residents.size());
            QCOMPARE(end.hasResidentsIn(pos), !furnishing.residents.isEmpty() || !furnishing.hangings.isEmpty());
            for (const QcChunkFurnishing::Chest &chest : furnishing.chests) {
                QCOMPARE(chest.lootTable, u"qtcraft:end_city_treasure"_s);
            }
        }
        QVERIFY(chestsFurnished >= city->chests.size());
        QVERIFY(sentriesFurnished >= city->sentries.size());
        for (const QcStructureDefinition::Loot &chest : city->chests) {
            QCOMPARE(m_content->block(blockAt(chunks, chest.at)).name, u"qtcraft:chest"_s);
        }
        int free = 0;
        for (const QcChunkFurnishing::Resident &sentry : city->sentries) {
            QCOMPARE(sentry.mob, u"qtcraft:shellward"_s);
            const bool open = !m_content->block(blockAt(chunks, sentry.at)).solid;
            const bool floor = m_content->block(blockAt(chunks, {sentry.at.x, sentry.at.y - 1, sentry.at.z})).solid;
            free += open && floor ? 1 : 0;
        }
        QCOMPARE(free, city->sentries.size());
    }

    // A city's chunks are the same whatever order they are generated in.
    void sameCityInAnyOrder()
    {
        const qint64 seed = randomSeed();
        const QcEndGenerator forward(m_content, seed);
        const QcEndGenerator backward(m_content, seed);
        const PlanPointer city = cityWithChests(forward);
        QVERIFY(city);
        QList<QcChunkPos> chunks = chunksOf(*city);
        QHash<QcChunkPos, std::shared_ptr<QcChunk>> first;
        for (const QcChunkPos pos : std::as_const(chunks)) {
            first.insert(pos, forward.generate(pos));
        }
        std::ranges::reverse(chunks);
        for (const QcChunkPos pos : std::as_const(chunks)) {
            QVERIFY(QcTestUtil::sameBlocks(*first.value(pos), *backward.generate(pos)));
        }
        const int regionX = qcFloorDiv(city->start.x, QcEndCities::regionSize);
        const int regionZ = qcFloorDiv(city->start.z, QcEndCities::regionSize);
        QCOMPARE(backward.cities().planOf(regionX, regionZ)->pieces.size(), city->pieces.size());
    }

    // Chunks of cities generated on several threads at once, each planning the regions it needs,
    // equal those generated one after the other.
    void sameCityFromSeveralThreads()
    {
        const qint64 seed = randomSeed();
        const QcEndGenerator sequential(m_content, seed);
        const QcEndGenerator shared(m_content, seed);
        // Two cities, so that threads also plan regions beside each other.
        const QList<PlanPointer> found = citiesOf(sequential);
        QVERIFY(found.size() >= 2);
        const QList<PlanPointer> cities = found.first(2);
        QList<QcChunkPos> chunks;
        for (const PlanPointer &city : cities) {
            chunks.append(chunksOf(*city));
        }
        constexpr int threadCount = 4;
        QList<std::shared_ptr<QcChunk>> made(chunks.size());
        std::vector<std::thread> threads;
        threads.reserve(threadCount);
        for (int t = 0; t < threadCount; ++t) {
            threads.emplace_back([&shared, &chunks, &made, t] {
                // Each thread makes every fourth chunk, half of them from the far end, so that
                // threads meet in the same regions in different orders.
                const qsizetype share = (chunks.size() - t + threadCount - 1) / threadCount;
                for (qsizetype step = 0; step < share; ++step) {
                    const qsizetype index = t + threadCount * (t % 2 == 0 ? step : share - 1 - step);
                    made[index] = shared.generate(chunks.at(index));
                }
            });
        }
        for (std::thread &thread : threads) {
            thread.join();
        }
        for (qsizetype i = 0; i < chunks.size(); ++i) {
            QVERIFY(made.at(i));
            QVERIFY(QcTestUtil::sameBlocks(*made.at(i), *sequential.generate(chunks.at(i))));
        }
    }

    // The treasure table is the role model's end_city_treasure.
    void lootTableFollowsTheRoleModel()
    {
        const QcLootTableDefinition *table = m_content->lootTables().find(u"qtcraft:end_city_treasure"_s);
        QVERIFY(table);
        QCOMPARE(table->pools.size(), 2);
        const QcLootTableDefinition::Pool &pool = table->pools.at(0);
        QCOMPARE(pool.minRolls, 2);
        QCOMPARE(pool.maxRolls, 6);
        QHash<QString, int> weights;
        for (const QcLootTableDefinition::Entry &entry : pool.entries) {
            weights.insert(entry.item, entry.weight);
        }
        QCOMPARE(weights.value(u"qtcraft:diamond"_s), 5);
        QCOMPARE(weights.value(u"qtcraft:iron_ingot"_s), 10);
        QCOMPARE(weights.value(u"qtcraft:gold_ingot"_s), 15);
        QCOMPARE(weights.value(u"qtcraft:emerald"_s), 2);
        QCOMPARE(weights.value(u"qtcraft:saddle"_s), 3);
        int enchanted = 0;
        for (const QcLootTableDefinition::Entry &entry : pool.entries) {
            if (entry.enchant) {
                ++enchanted;
                QCOMPARE(entry.weight, 3);
                QCOMPARE(entry.enchant->minLevels, 20);
                QCOMPARE(entry.enchant->maxLevels, 39);
                QVERIFY(entry.enchant->treasure);
            }
        }
        QCOMPARE(enchanted, 14);
        int total = 0;
        for (const QcLootTableDefinition::Entry &entry : pool.entries) {
            total += entry.weight;
        }
        QCOMPARE(total, 5 + 10 + 15 + 2 + 5 + 3 + 3 + 14 * 3);
    }

    // /locate finds a city from the main island, and the city's cells count as in it.
    void locateFindsACity()
    {
        const QcEndGenerator end(m_content, randomSeed());
        QVERIFY(end.locatableNames().contains(u"end_city"_s));
        const QcLocateResult found = end.locate(u"end_city", {0, 64, 0}, 2048);
        QVERIFY(found.place);
        const QcBlockPos at = found.place->at;
        QVERIFY(std::hypot(static_cast<double>(at.x), static_cast<double>(at.z)) > 1000.0);
        static_cast<void>(end.structureSitesNear(at, 32));
        QCOMPARE(end.structureAt(at), std::optional<QString>(u"end_city"_s));
        QVERIFY(!end.structuresTouching(at.chunk()).isEmpty());
        QCOMPARE(end.structureAt({0, 70, 0}), std::optional<QString>(QString()));
    }

    // A demonstration world's end stands a small city south of the arrival, on a deck, with a
    // sign, clear of the arrival.
    void demonstrationCityStandsBesideTheArrival()
    {
        const QcEndGenerator end(m_content, 5, true);
        const QcBlockPos arrival = QcEndGenerator::arrival;
        const QList<PlanPointer> cities = end.cities().plansIn({arrival.x - 160, arrival.z - 160, arrival.x + 160, arrival.z + 160});
        const auto demonstration = std::ranges::find_if(cities, [](const PlanPointer &city) { return city->deck.has_value(); });
        QVERIFY(demonstration != cities.end());
        const QcEndCityPlan &city = **demonstration;
        qInfo("demonstration city: %lld pieces from %d %d %d, columns %d %d to %d %d", static_cast<long long>(city.pieces.size()), city.start.x,
              city.start.y, city.start.z, city.bounds.minX, city.bounds.minZ, city.bounds.maxX, city.bounds.maxZ);
        QVERIFY(!city.bounds.intersects({arrival.x - 16, arrival.z - 16, arrival.x + 16, arrival.z + 16}));
        QVERIFY(!city.chests.isEmpty());
        const std::shared_ptr<QcChunk> chunk = end.generate(city.start.chunk());
        const QcBlockId under = chunk->block(city.start.localX(), city.start.y - 1, city.start.localZ());
        QCOMPARE(under, end.blocks().rock());
        int signs = 0;
        const QList<QcChunkPos> cityChunks = chunksOf(city);
        for (const QcChunkPos pos : cityChunks) {
            signs += static_cast<int>(end.labelsIn(pos).size());
        }
        QVERIFY(signs >= 1);
    }
};

QTEST_GUILESS_MAIN(TestEndCities)
#include "test_end_cities.moc"
