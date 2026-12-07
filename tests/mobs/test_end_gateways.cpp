// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/inventory/QcCrafting.h"
#include "mobs/QcEndFightFixture.h"
#include "server/blocks/QcBlockHopping.h"
#include "server/dimensions/QcGatewayLinks.h"
#include "server/dimensions/QcServerGateways.h"
#include "worldgen/end/QcEndGateways.h"

#include <QSet>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

// The end gateways and the egg after the fight (stage 91.2, decisions E-1381 to E-1383; the role
// model's end gateways and dragon egg): each won fight opens the next of twenty gateways on a
// ring in an order of the seed; one leads to an exit on the outer islands, an island with a
// gateway back built where there is no ground, and back again after a rest. The egg hops away
// when hit or used. Ticks are stepped by hand.
class TestEndGateways : public QcEndFightFixture
{
    Q_OBJECT

private:
    inline static const QString gatewayName = u"qtcraft:end_gateway"_s;

    // The block at `pos` in the End is of `name`.
    bool isIn(QcBlockPos pos, const char *name) { return end().world().blockAt(pos) == id(name); }

    // Whether the player's feet stand on a full block with two free cells over it.
    bool standsSafely()
    {
        const QcVec3 &at = player().motion.position;
        const QcBlockPos feet{static_cast<int>(std::floor(at.x)), static_cast<int>(std::floor(at.y)), static_cast<int>(std::floor(at.z))};
        const std::optional<QcBlockId> ground = end().world().blockAt(feet.offset(0, -1, 0));
        return ground && *ground != qcAirBlockId && end().world().blockAt(feet) == qcAirBlockId && end().world().blockAt(feet.offset(0, 1, 0)) == qcAirBlockId;
    }

    // The horizontal distance of the player from the origin.
    double playerReach() { return std::hypot(player().motion.position.x, player().motion.position.z); }

    // Into the gateway at `gateway`.
    void stepInto(QcBlockPos gateway)
    {
        chat(u"/tp %1 %2 %3 in %4"_s.arg(gateway.x + 0.5).arg(gateway.y).arg(gateway.z + 0.5).arg(endName));
        idle(1);
    }

    // The eggs within `reach` of `centre` in the overworld.
    QList<QcBlockPos> eggsAround(QcBlockPos centre, int reach, int depth)
    {
        QList<QcBlockPos> found;
        for (int dx = -reach; dx <= reach; ++dx) {
            for (int dz = -reach; dz <= reach; ++dz) {
                for (int dy = -depth; dy <= QcBlockHopping::verticalReach; ++dy) {
                    if (m_server->world().blockAt(centre.offset(dx, dy, dz)) == id("qtcraft:shade_egg")) {
                        found.append(centre.offset(dx, dy, dz));
                    }
                }
            }
        }
        return found;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // The crystal, the gateway, the egg and the advancements as data.
    void theyAreData()
    {
        const QcRecipeDefinition &recipe = m_content->recipes()[*m_content->recipeIndex(u"qtcraft:shade_crystal"_s)];
        QCOMPARE(recipe.resultItem, u"qtcraft:shade_crystal"_s);
        QCOMPARE(QcCrafting::requirements(recipe), (QList<std::pair<QString, int>>{{u"qtcraft:glass"_s, 7}, {u"qtcraft:shade_eye"_s, 1}, {u"qtcraft:wailer_tear"_s, 1}}));
        const QcItemDefinition &crystal = m_content->item(item("qtcraft:shade_crystal"));
        QCOMPARE(crystal.placesCreature, u"qtcraft:shade_crystal"_s);
        QCOMPARE(crystal.placesOn, (QStringList{u"qtcraft:obsidian"_s, u"qtcraft:bedrock"_s}));

        const QcBlockDefinition &gateway = m_content->block(id("qtcraft:end_gateway"));
        QVERIFY(gateway.gateway);
        QCOMPARE(gateway.gateway->frame, u"qtcraft:bedrock"_s);
        QCOMPARE(gateway.gateway->island, u"qtcraft:end_stone"_s);
        QCOMPARE(gateway.lightLevel, 15);
        QVERIFY(!gateway.solid);
        QCOMPARE(dragon().gateway, gatewayName);
        QVERIFY(m_content->block(id("qtcraft:shade_egg")).hops);

        const auto parentOf = [this](const QString &name) { return m_content->advancements().find(name)->parent; };
        QCOMPARE(parentOf(u"qtcraft:kill_dragon"_s), u"qtcraft:enter_end"_s);
        QCOMPARE(parentOf(u"qtcraft:respawn_dragon"_s), u"qtcraft:kill_dragon"_s);
        QCOMPARE(parentOf(u"qtcraft:enter_end_gateway"_s), u"qtcraft:kill_dragon"_s);
        QCOMPARE(parentOf(u"qtcraft:end_city"_s), u"qtcraft:enter_end_gateway"_s);
    }

    // The twenty spots lie on the ring at the height of the role model; their order is the
    // seed's, the same each time and another for another seed.
    void theOrderFollowsTheSeed()
    {
        const QList<QcBlockPos> first = QcEndGateways::order(1);
        QCOMPARE(first.size(), QcEndGateways::count);
        QCOMPARE(QcEndGateways::order(1), first);
        QVERIFY(QcEndGateways::order(2) != first);
        QSet<QcBlockPos> spots;
        for (int i = 0; i < QcEndGateways::count; ++i) {
            spots.insert(QcEndGateways::spot(i));
        }
        QCOMPARE(QSet<QcBlockPos>(first.begin(), first.end()), spots);
        QCOMPARE(QcEndGateways::spot(0), (QcBlockPos{96, 75, 0}));
        QCOMPARE(QcEndGateways::spot(5), (QcBlockPos{0, 75, 96}));
        for (const QcBlockPos &spot : first) {
            QVERIFY(std::abs(std::hypot(spot.x, spot.z) - QcEndGateways::radius) < 1.5);
            QCOMPARE(spot.y, QcEndGateways::height);
        }
    }

    // The links between gateways and exits read back; a damaged file is refused.
    void theLinksAreSaved()
    {
        QcGatewayLinks links;
        links.link({96, 75, 0}, {1030, 70, 3});
        links.link({1030, 70, 3}, {96, 75, 0});
        QCOMPARE(links.changes(), 2u);
        const QcResult<QHash<QcBlockPos, QcBlockPos>> read = QcGatewayLinks::fromBytes(links.bytes());
        QVERIFY(read);
        QCOMPARE(*read, links.links());
        QVERIFY(!QcGatewayLinks::fromBytes("{ broken"));
        QcGatewayLinks restored;
        restored.restore(*read);
        QCOMPARE(restored.changes(), 0u);
        QCOMPARE(restored.exitOf({96, 75, 0}), (QcBlockPos{1030, 70, 3}));
    }

    // The won fight opens the first gateway; stepping in leads far out onto safe ground beside
    // an exit gateway, with the advancement. Back through at once does nothing; after the rest it
    // leads home. An item goes through as well. The links stay after a reload.
    void aGatewayLeadsOutAndBack()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        QVERIFY(killAndWait(stillDragon()) > 0);
        const QcBlockPos gateway = arena().gateways.constFirst();
        QVERIFY(isIn(gateway, "qtcraft:end_gateway"));
        QVERIFY(isIn(gateway.offset(0, 1, 0), "qtcraft:bedrock"));
        QVERIFY(isIn(gateway.offset(0, -1, 0), "qtcraft:bedrock"));
        QVERIFY(isIn(gateway.offset(0, 2, 0), "qtcraft:bedrock"));

        stepInto(gateway);
        ticks(2);
        QVERIFY2(playerReach() > QcServerGateways::searchDistance - 300.0, qPrintable(u"%1"_s.arg(playerReach())));
        QVERIFY(standsSafely());
        const std::optional<QcBlockPos> exit = end().gateways().exitOf(gateway);
        QVERIFY(exit);
        QVERIFY(isIn(*exit, "qtcraft:end_gateway"));
        QCOMPARE(end().gateways().exitOf(*exit), gateway);
        const QcAdvancementDefinition *entered = m_content->advancements().find(u"qtcraft:enter_end_gateway"_s);
        QVERIFY(entered && player().advancements.progress.isDone(*entered));

        // Back at once: still resting.
        stepInto(*exit);
        ticks(2);
        QVERIFY(playerReach() > QcServerGateways::searchDistance - 300.0);
        ticks(QcServerGateways::entityRestTicks);
        QVERIFY2(playerReach() < 2.0 * QcEndGateways::radius, qPrintable(u"%1"_s.arg(playerReach())));

        // An item thrown in comes out at the far end.
        QcItemEntityManager::Drop thrown;
        thrown.stack = {.item = item("qtcraft:end_stone"), .count = 1};
        thrown.position = {gateway.x + 0.5, gateway.y + 0.3, gateway.z + 0.5};
        const quint32 itemId = end().entities().items().spawn(thrown, m_server->entities().newId());
        ticks(QcServerGateways::gatewayRestTicks + 1);
        const QList<QcItemEntity> &items = end().entities().items().items();
        const auto carried = std::ranges::find(items, itemId, &QcItemEntity::id);
        QVERIFY(carried != items.end() && std::hypot(carried->motion.position.x, carried->motion.position.z) > QcServerGateways::searchDistance - 300.0);

        QVERIFY(m_server->save());
        m_client.reset();
        m_server.reset();
        join(config);
        QCOMPARE(end().gateways().exitOf(gateway), exit);
    }

    // Going through a gateway loads its far end, whose stored items join the list of items while
    // the gateway carries them (decision E-1555): the item that went in arrives all the same, and
    // the stored ones are there.
    void aFarEndWithStoredItemsTakesTheComer()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        QVERIFY(killAndWait(stillDragon()) > 0);
        const QcBlockPos gateway = arena().gateways.constFirst();
        stepInto(gateway);
        ticks(2);
        const std::optional<QcBlockPos> exit = end().gateways().exitOf(gateway);
        QVERIFY(exit);

        // Stacks of different items (none merge) round the arrival, saved with the far end.
        constexpr int stored = 200;
        QVERIFY(m_content->itemCount() >= stored);
        const QcVec3 arrival = player().motion.position;
        for (int i = 0; i < stored; ++i) {
            QcItemEntityManager::Drop drop;
            drop.stack = {.item = static_cast<QcItemId>(i + 1), .count = 1};
            drop.position = arrival + QcVec3{i % 5 - 2.0, 0.5, i / 5 % 5 - 2.0};
            end().entities().items().spawn(drop, m_server->entities().newId());
        }
        ticks(QcServerGateways::entityRestTicks);
        stepInto(*exit);
        ticks(2);
        QVERIFY(playerReach() < 2.0 * QcEndGateways::radius);
        QVERIFY(m_server->save());
        m_client.reset();
        m_server.reset();
        join(config);

        const auto farOut = [this] {
            return std::ranges::count_if(end().entities().items().items(), [](const QcItemEntity &item) {
                return std::hypot(item.motion.position.x, item.motion.position.z) > QcServerGateways::searchDistance - 300.0;
            });
        };
        QCOMPARE(farOut(), 0);
        QcItemEntityManager::Drop thrown;
        thrown.stack = {.item = item("qtcraft:end_stone"), .count = 1};
        thrown.position = {gateway.x + 0.5, gateway.y + 0.3, gateway.z + 0.5};
        const quint32 itemId = end().entities().items().spawn(thrown, m_server->entities().newId());
        ticks(2);
        const QList<QcItemEntity> &items = end().entities().items().items();
        const auto carried = std::ranges::find(items, itemId, &QcItemEntity::id);
        QVERIFY(carried != items.end());
        QVERIFY2(std::hypot(carried->motion.position.x, carried->motion.position.z) > QcServerGateways::searchDistance - 300.0, qPrintable(u"%1 %2"_s.arg(carried->motion.position.x).arg(carried->motion.position.z)));
        QVERIFY2(farOut() > stored / 2, qPrintable(u"%1"_s.arg(farOut())));
    }

    // Hit or used, the egg hops to a free cell within 15 sideways and 7 up or down (then falls);
    // in creative mode a hit breaks it as any other block.
    void theEggHops()
    {
        join();
        chat(u"/gamemode survival"_s);
        QcBlockPos egg = m_feet.offset(2, 0, 0);
        QVERIFY(m_server->world().setBlock(egg, id("qtcraft:shade_egg")));
        for (int round = 0; round < 6; ++round) {
            const QcBlockPos from = egg;
            if (round % 2 == 0) {
                send(QcMsg::StartMining{from});
            } else {
                send(QcMsg::UseItem{from, QcBlockFace::Up});
            }
            ticks(1);
            QVERIFY(m_server->world().blockAt(from) != id("qtcraft:shade_egg"));
            ticks(40);
            const QList<QcBlockPos> eggs = eggsAround(from, QcBlockHopping::horizontalReach, 40);
            QCOMPARE(eggs.size(), 1);
            egg = eggs.constFirst();
            QVERIFY(std::abs(egg.x - from.x) <= QcBlockHopping::horizontalReach);
            QVERIFY(std::abs(egg.z - from.z) <= QcBlockHopping::horizontalReach);
            QVERIFY(egg.y <= from.y + QcBlockHopping::verticalReach);
            // Back within reach for the next round.
            QVERIFY(m_server->world().setBlock(egg, qcAirBlockId));
            egg = m_feet.offset(2, 0, 0);
            QVERIFY(m_server->world().setBlock(egg, id("qtcraft:shade_egg")));
        }

        // Where the player may not break it (adventure mode), a hit leaves it in place.
        chat(u"/gamemode adventure"_s);
        send(QcMsg::StartMining{egg});
        ticks(2);
        QCOMPARE(m_server->world().blockAt(egg), id("qtcraft:shade_egg"));
    }
};

QTEST_GUILESS_MAIN(TestEndGateways)
#include "test_end_gateways.moc"
