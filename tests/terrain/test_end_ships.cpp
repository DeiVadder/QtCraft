// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestUtil.h"
#include "worldgen/end/QcEndGenerator.h"

#include <QHash>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

// The ships of the end cities (package 92.3b, decisions E-1375 to E-1379): the template of the
// role model's size, at most one per city, with one pair of shade wings in a frame of the bow
// cabin, two treasure chests in the stern, two strong potions of healing in the brewing stand of
// the hold and a dragon head at the bow; the same in any order of the chunks; the demonstration
// city gets one beside it. Fixed seeds plus a random one per run (decision E-846), in the log;
// QC_TEST_SEED sets it.
class TestEndShips : public QObject
{
    Q_OBJECT

private:
    using PlanPointer = std::shared_ptr<const QcEndCityPlan>;
    using Kind = QcEndCityPiece::Kind;
    using Chunks = QHash<QcChunkPos, std::shared_ptr<QcChunk>>;

    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    // The regions searched: a square of 16 × 16 regions around the middle.
    static constexpr int regionSpan = 8;

    static qint64 randomSeed()
    {
        static const qint64 seed = QcTestUtil::randomSeed();
        return seed;
    }

    static void addSeeds()
    {
        QTest::addColumn<qint64>("seed");
        for (const qint64 seed : {qint64{1}, qint64{42}, qint64{20261114}, randomSeed()}) {
            QTest::addRow("seed %lld", static_cast<long long>(seed)) << seed;
        }
    }

    // The ship of `city`, if it has one.
    static std::optional<QcEndCityPiece> shipOf(const QcEndCityPlan &city)
    {
        const auto ship = std::ranges::find(city.pieces, Kind::Ship, &QcEndCityPiece::kind);
        return ship == city.pieces.end() ? std::nullopt : std::optional(*ship);
    }

    // Whether the whole box of `piece` lies in the reach of `city`.
    static bool withinReach(const QcEndCityPlan &city, const QcEndCityPiece &piece)
    {
        const QcBlockBox box = piece.box();
        return city.reach.contains(box.low.x, box.low.z) && city.reach.contains(box.high.x, box.high.z);
    }

    // The cities of the regions searched whose ship lies wholly in their reach.
    static QList<PlanPointer> shipCitiesOf(const QcEndGenerator &end)
    {
        QList<PlanPointer> cities;
        for (int rx = -regionSpan; rx < regionSpan; ++rx) {
            for (int rz = -regionSpan; rz < regionSpan; ++rz) {
                PlanPointer plan = end.cities().planOf(rx, rz);
                const std::optional<QcEndCityPiece> ship = plan ? shipOf(*plan) : std::nullopt;
                if (ship && withinReach(*plan, *ship)) {
                    cities.append(std::move(plan));
                }
            }
        }
        return cities;
    }

    // The chunks the box of `piece` covers.
    static QList<QcChunkPos> chunksOf(const QcEndCityPiece &piece)
    {
        const QcBlockBox box = piece.box();
        QList<QcChunkPos> chunks;
        for (int cz = box.low.z >> 4; cz <= box.high.z >> 4; ++cz) {
            for (int cx = box.low.x >> 4; cx <= box.high.x >> 4; ++cx) {
                chunks.append({cx, cz});
            }
        }
        return chunks;
    }

    static Chunks generated(const QcEndGenerator &end, const QList<QcChunkPos> &positions)
    {
        Chunks chunks;
        for (const QcChunkPos pos : positions) {
            chunks.insert(pos, end.generate(pos));
        }
        return chunks;
    }

    QString nameAt(const Chunks &chunks, QcBlockPos at) const
    {
        const std::shared_ptr<QcChunk> chunk = chunks.value(at.chunk());
        return chunk ? m_content->block(chunk->block(at.localX(), at.y, at.localZ())).name : QString();
    }

    // Checks what the ship of `city` holds, in its plan and in the generated `chunks`.
    void checkShip(const QcEndCityPlan &city, const QcEndCityPiece &ship, const Chunks &chunks) const
    {
        const QcBlockBox box = ship.box();
        // One pair of wings in one frame, hanging on a wall of purpur inside the ship.
        QCOMPARE(city.frames.size(), 1);
        const QcStructureDefinition::Hanging &frame = city.frames.constFirst();
        QVERIFY(box.contains(frame.at));
        QCOMPARE(frame.item, u"qtcraft:item_frame"_s);
        QCOMPARE(frame.held, u"qtcraft:shade_wings"_s);
        QCOMPARE(nameAt(chunks, frame.at), u"qtcraft:air"_s);
        const QcFaceOffset out = qcFaceOffset(frame.face);
        QCOMPARE(nameAt(chunks, frame.at.offset(-out.dx, -out.dy, -out.dz)), u"qtcraft:purpur_block"_s);

        // Two treasure chests in the ship.
        const qsizetype chests = std::ranges::count_if(city.chests, [&box](const QcStructureDefinition::Loot &chest) { return box.contains(chest.at); });
        QCOMPARE(chests, 2);
        for (const QcStructureDefinition::Loot &chest : city.chests) {
            if (box.contains(chest.at)) {
                QCOMPARE(nameAt(chunks, chest.at), u"qtcraft:chest"_s);
            }
        }

        // The brewing stand with two strong potions of healing in the bottle slots.
        QCOMPARE(city.contents.size(), 1);
        const QcStructureDefinition::Contents &brewing = city.contents.constFirst();
        QCOMPARE(nameAt(chunks, brewing.at), u"qtcraft:brewing_stand"_s);
        QCOMPARE(brewing.items.size(), 4);
        QCOMPARE(brewing.items.at(2).item, u"qtcraft:strong_healing_potion"_s);
        QCOMPARE(brewing.items.at(3).item, u"qtcraft:strong_healing_potion"_s);
        QVERIFY(m_content->itemId(brewing.items.at(2).item));

        // A dragon head stands on the ship.
        int heads = 0;
        for (int x = box.low.x; x <= box.high.x; ++x) {
            for (int y = box.low.y; y <= box.high.y; ++y) {
                for (int z = box.low.z; z <= box.high.z; ++z) {
                    heads += nameAt(chunks, {x, y, z}) == u"qtcraft:dragon_head"_s ? 1 : 0;
                }
            }
        }
        QCOMPARE(heads, 1);
    }

private slots:
    // The ship's template has the size of the role model's, so the cities keep their shape.
    void theTemplateFits()
    {
        const QcEndGenerator end(m_content, 1);
        QVERIFY2(end.cities().warnings().isEmpty(), qPrintable(end.cities().warnings().join(u'\n')));
        QVERIFY(end.cities().enabled());
        const QList<PlanPointer> cities = shipCitiesOf(end);
        QVERIFY(!cities.isEmpty());
        // Every piece has its template now, the ship too.
        QCOMPARE(cities.constFirst()->placements.size(), cities.constFirst()->pieces.size());
    }

    // Cities have a ship at most once; every ship holds the wings, the chests, the potions and
    // the dragon head, and its chunk is furnished with the frame.
    void shipsHoldWhatTheRoleModelsHold_data() { addSeeds(); }
    void shipsHoldWhatTheRoleModelsHold()
    {
        QFETCH(qint64, seed);
        const QcEndGenerator end(m_content, seed);
        const QList<PlanPointer> cities = shipCitiesOf(end);
        qInfo("seed %lld: %lld cities with a ship in reach", static_cast<long long>(seed), static_cast<long long>(cities.size()));
        QVERIFY(!cities.isEmpty());
        const QcEndCityPlan &city = *cities.constFirst();
        QCOMPARE(std::ranges::count(city.pieces, Kind::Ship, &QcEndCityPiece::kind), 1);
        const QcEndCityPiece ship = *shipOf(city);
        const QList<QcChunkPos> positions = chunksOf(ship);
        const Chunks chunks = generated(end, positions);
        checkShip(city, ship, chunks);

        // The frame comes with the furnishing of its chunk alone, which the server must ask for.
        qsizetype frames = 0;
        for (const QcChunkPos pos : positions) {
            const QcChunkFurnishing furnishing = end.furnishingIn(pos);
            frames += furnishing.hangings.size();
            QCOMPARE(furnishing.hangings.isEmpty(), pos != city.frames.constFirst().at.chunk());
            QVERIFY(furnishing.hangings.isEmpty() || end.hasResidentsIn(pos));
        }
        QCOMPARE(frames, 1);
        // The ship's box holds the city, also where its template leaves air.
        QCOMPARE(end.structureAt(ship.box().high), std::optional<QString>(u"end_city"_s));
    }

    // A ship's chunks are the same whatever order they are generated in.
    void sameShipInAnyOrder()
    {
        const qint64 seed = randomSeed();
        const QcEndGenerator forward(m_content, seed);
        const QcEndGenerator backward(m_content, seed);
        const QList<PlanPointer> cities = shipCitiesOf(forward);
        QVERIFY(!cities.isEmpty());
        QList<QcChunkPos> positions = chunksOf(*shipOf(*cities.constFirst()));
        const Chunks first = generated(forward, positions);
        std::ranges::reverse(positions);
        for (const QcChunkPos pos : std::as_const(positions)) {
            QVERIFY(QcTestUtil::sameBlocks(*first.value(pos), *backward.generate(pos)));
            QCOMPARE(backward.furnishingIn(pos).hangings.size(), forward.furnishingIn(pos).hangings.size());
        }
    }

    // The demonstration city has no ship of its own; one floats east of it, with its sign.
    void theDemonstrationCityHasAShip()
    {
        const QcEndGenerator end(m_content, 5, true);
        const QcBlockPos arrival = QcEndGenerator::arrival;
        const QList<PlanPointer> cities = end.cities().plansIn({arrival.x - 200, arrival.z - 200, arrival.x + 200, arrival.z + 200});
        const auto demonstration = std::ranges::find_if(cities, [](const PlanPointer &city) { return city->deck.has_value(); });
        QVERIFY(demonstration != cities.end());
        const QcEndCityPlan &city = **demonstration;
        const std::optional<QcEndCityPiece> ship = shipOf(city);
        QVERIFY(ship);
        const QcBlockBox box = ship->box();
        qInfo("demonstration ship: %d %d %d to %d %d %d, frame at %d %d %d", box.low.x, box.low.y, box.low.z, box.high.x, box.high.y, box.high.z,
              city.frames.value(0).at.x, city.frames.value(0).at.y, city.frames.value(0).at.z);
        QVERIFY(withinReach(city, *ship));
        QVERIFY(!ship->box().intersects(city.pieces.constFirst().box()));
        const QList<QcChunkPos> positions = chunksOf(*ship);
        checkShip(city, *ship, generated(end, positions));
        bool sign = false;
        for (const QcChunkPos pos : positions) {
            const QList<QcWorldLabel> labels = end.labelsIn(pos) + end.labelsIn(QcChunkPos{pos.x - 1, pos.z});
            sign = sign || std::ranges::any_of(labels, [](const QcWorldLabel &label) { return label.text == u"structure.qtcraft.end_arrival.ship"_s; });
        }
        QVERIFY(sign);
    }
};

QTEST_GUILESS_MAIN(TestEndShips)
#include "test_end_ships.moc"
