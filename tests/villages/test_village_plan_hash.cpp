// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestUtil.h"
#include "worldgen/terrain/QcTerrainGenerator.h"
#include "worldgen/villages/QcVillageGenerator.h"

#include <QCryptographicHash>
#include <QMap>
#include <QTest>

#include <algorithm>

using namespace Qt::StringLiterals;

// The village plans stay the same (decision E-419): the plans of 33 x 33 regions for three seeds,
// every field of them hashed (blocks by state name, so new blocks elsewhere in the content change
// nothing), match the recorded hashes. A change of the planning rules or of the village content
// changes them on purpose: then record the new hashes the failure prints.
class TestVillagePlanHash : public QObject
{
    Q_OBJECT

private:
    // Regions -rings..rings in both directions.
    static constexpr int rings = 16;

    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();

    static void addBlockPos(QCryptographicHash &hash, QcBlockPos pos)
    {
        const std::array<qint32, 3> values{pos.x, pos.y, pos.z};
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): raw bytes of a trivially copyable value for the hash
        hash.addData(QByteArrayView(reinterpret_cast<const char *>(values.data()), static_cast<qsizetype>(sizeof(values))));
    }

    static void addInts(QCryptographicHash &hash, std::initializer_list<qint64> values)
    {
        for (const qint64 value : values) {
            // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): raw bytes of a trivially copyable value for the hash
            hash.addData(QByteArrayView(reinterpret_cast<const char *>(&value), static_cast<qsizetype>(sizeof(value))));
        }
    }

    static void addString(QCryptographicHash &hash, const QString &text)
    {
        hash.addData(text.toUtf8());
        addInts(hash, {text.size()});
    }

    // A block state by its name with every property, so new blocks (which shift the numeric ids)
    // leave the hashes alone; "-" for a cell that keeps what is there.
    void addBlock(QCryptographicHash &hash, std::optional<QcBlockId> block) const
    {
        addString(hash, block ? m_content->stateName(*block) : u"-"_s);
    }

    void addStructure(QCryptographicHash &hash, const QcStructure &structure) const
    {
        addString(hash, structure.name());
        addInts(hash, {structure.sizeX(), structure.sizeY(), structure.sizeZ()});
        for (int y = 0; y < structure.sizeY(); ++y) {
            for (int z = 0; z < structure.sizeZ(); ++z) {
                for (int x = 0; x < structure.sizeX(); ++x) {
                    addBlock(hash, structure.block(x, y, z));
                }
            }
        }
    }

    void addPieces(QCryptographicHash &hash, const QcVillagePlan &plan) const
    {
        addInts(hash, {plan.pieces.size()});
        for (const QcStructurePlacement &piece : plan.pieces) {
            addStructure(hash, piece.structure());
            addBlockPos(hash, piece.origin());
            addInts(hash, {piece.turns()});
        }
    }

    void addCells(QCryptographicHash &hash, const QcVillagePlan &plan) const
    {
        for (const QList<QcBlockPos> *cells : {&plan.roads, &plan.branchRoads, &plan.thresholds}) {
            addInts(hash, {cells->size()});
            for (const QcBlockPos &pos : *cells) {
                addBlockPos(hash, pos);
            }
        }
        for (const QcVillagePlan::Run &run : plan.runs) {
            addInts(hash, {run.x, run.z, run.dx, run.dz, run.length, run.arm, run.branch ? 1 : 0});
        }
        for (const QcPlacedBlock &step : plan.steps) {
            addBlockPos(hash, step.pos);
            addBlock(hash, step.block);
        }
        for (const QList<QcVillagePlan::Deck> *decks : {&plan.decks, &plan.bridges}) {
            for (const QcVillagePlan::Deck &deck : *decks) {
                addBlockPos(hash, deck.at);
                addBlock(hash, deck.block);
                addBlock(hash, deck.post);
            }
        }
        for (const QList<QcXzRect> *areas : {&plan.wetland.wet, &plan.wetland.dry}) {
            addInts(hash, {areas->size()});
            for (const QcXzRect &area : *areas) {
                addInts(hash, {area.minX, area.minZ, area.maxX, area.maxZ});
            }
        }
        QList<QcBlockPos> fields(plan.fields.cbegin(), plan.fields.cend());
        std::ranges::sort(fields, [](QcBlockPos a, QcBlockPos b) { return std::tie(a.x, a.y, a.z) < std::tie(b.x, b.y, b.z); });
        for (const QcBlockPos &pos : std::as_const(fields)) {
            addBlockPos(hash, pos);
        }
    }

    static void addLife(QCryptographicHash &hash, const QcVillagePlan &plan)
    {
        for (const QList<QcVillagePlan::Spot> *spots : {&plan.beds, &plan.workstations}) {
            addInts(hash, {spots->size()});
            for (const QcVillagePlan::Spot &spot : *spots) {
                addBlockPos(hash, spot.at);
                addString(hash, spot.kind);
            }
        }
        for (const QcVillagePlan::Mob &mob : plan.mobs) {
            addString(hash, mob.mob);
            addInts(hash, {static_cast<qint64>(mob.at.x * 1024.0), static_cast<qint64>(mob.at.y * 1024.0), static_cast<qint64>(mob.at.z * 1024.0)});
        }
    }

    void addPlan(QCryptographicHash &hash, const QcVillagePlan &plan) const
    {
        // The region packed as before the ids had a tag (QcVillagePlan::regionId), so the hashes
        // stay those of the same plans.
        const qint64 region = (static_cast<qint64>(QcVillagePlan::regionX(plan.id)) << 32) | static_cast<quint32>(QcVillagePlan::regionZ(plan.id));
        addInts(hash, {region, plan.minX, plan.minZ, plan.maxX, plan.maxZ, plan.roadLength, plan.winding ? 1 : 0});
        addString(hash, plan.style);
        addString(hash, plan.layout);
        addBlockPos(hash, plan.centre);
        for (const QcBlockId block : {plan.pathBlock, plan.branchPathBlock, plan.foundation, plan.stiltPost}) {
            addBlock(hash, block);
        }
        addInts(hash, {plan.stiltSpacing});
        addPieces(hash, plan);
        addCells(hash, plan);
        addLife(hash, plan);
    }

    // The hash of all plans of the seed's regions, and how many regions have a village; prints the
    // villages per style and layout.
    std::pair<QByteArray, int> hashOf(qint64 seed) const
    {
        QMap<QString, int> kinds;
        const QcTerrainGenerator generator(m_content, static_cast<quint64>(seed));
        QCryptographicHash hash(QCryptographicHash::Sha256);
        int villages = 0;
        for (int rz = -rings; rz <= rings; ++rz) {
            for (int rx = -rings; rx <= rings; ++rx) {
                const std::shared_ptr<const QcVillagePlan> plan = generator.villages().regionPlan(rx, rz);
                addInts(hash, {rx, rz, plan ? 1 : 0});
                if (plan) {
                    addPlan(hash, *plan);
                    ++villages;
                    ++kinds[plan->style + u' ' + plan->layout];
                }
            }
        }
        for (auto it = kinds.cbegin(); it != kinds.cend(); ++it) {
            qInfo().noquote() << u"  %1: %2"_s.arg(it.key()).arg(it.value());
        }
        return {hash.result().toHex(), villages};
    }

private slots:
    // Generator version 4 with river valleys and wider chains (decision E-1440): 165/166/169 villages
    // before, fewer now, since more land is mountains; the large plains house with a lectern
    // (decision E-1467); the cherry grove on the slopes, lower than the snow slope, makes room for
    // a few more (decision E-1493).
    void plansStayTheSame_data()
    {
        QTest::addColumn<qint64>("seed");
        QTest::addColumn<QByteArray>("expected");
        QTest::addColumn<int>("expectedVillages");
        QTest::newRow("seed 42") << qint64{42} << QByteArray("72e271ee2231d1ae6e82adda5dfa7405caef4aa06f9cca8d81bc0ca6406e7e64") << 152;
        QTest::newRow("seed 7") << qint64{7} << QByteArray("7029f5141fa3c32c341c437b5cac32b8579ebfb1fcd8e7397c9808263ec347ad") << 152;
        QTest::newRow("seed 20261017") << qint64{20261017} << QByteArray("0d82ade3c583f03cc2971ac624ceec0d56793c60a663a8de819d2dd340f129f6") << 161;
    }

    void plansStayTheSame()
    {
        QFETCH(qint64, seed);
        QFETCH(QByteArray, expected);
        QFETCH(int, expectedVillages);
        const auto [hash, villages] = hashOf(seed);
        qInfo().noquote() << u"seed %1: %2 villages, plans %3"_s.arg(seed).arg(villages).arg(QString::fromLatin1(hash));
        QCOMPARE(villages, expectedVillages);
        QCOMPARE(hash, expected);
    }

    // The rare centre (decision E-592) is drawn from the region's own position: every village
    // without it is planned exactly as with the chance at 0, field by field (the same content, so the
    // same state ids), and some desert villages have it.
    void theRareCentreLeavesOtherVillagesAlone()
    {
        auto plain = std::make_shared<QcContentRegistry>(*m_content);
        QcVillageStyleDefinition desert = *std::ranges::find(plain->villageCatalog().styles(), u"qtcraft:desert"_s, &QcVillageStyleDefinition::name);
        QVERIFY(desert.rareCentreChance > 0.0);
        desert.rareCentreChance = 0.0;
        plain->villageCatalog().registerStyle(desert);
        const QcTerrainGenerator withCentre(m_content, 42);
        const QcTerrainGenerator without(plain, 42);
        QCryptographicHash withHash(QCryptographicHash::Sha256);
        QCryptographicHash withoutHash(QCryptographicHash::Sha256);
        int rare = 0;
        for (int rz = -rings; rz <= rings; ++rz) {
            for (int rx = -rings; rx <= rings; ++rx) {
                const std::shared_ptr<const QcVillagePlan> plan = withCentre.villages().regionPlan(rx, rz);
                const std::shared_ptr<const QcVillagePlan> other = without.villages().regionPlan(rx, rz);
                QCOMPARE(bool(plan), bool(other));
                if (plan && plan->pieces.front().structure().name() == desert.rareCentre) {
                    ++rare;
                    continue;
                }
                if (plan) {
                    addPlan(withHash, *plan);
                    addPlan(withoutHash, *other);
                }
            }
        }
        qInfo().noquote() << u"%1 villages around the rare centre"_s.arg(rare);
        QVERIFY(rare > 0);
        QCOMPARE(withHash.result().toHex(), withoutHash.result().toHex());
    }
};

QTEST_GUILESS_MAIN(TestVillagePlanHash)
#include "test_village_plan_hash.moc"
