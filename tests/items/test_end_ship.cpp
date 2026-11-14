// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcPlayerUseFixture.h"
#include "server/gameplay/QcServerCombat.h"
#include "worldgen/end/QcEndGenerator.h"

#include <QScopeGuard>

using namespace Qt::StringLiterals;

// What the server makes of an end city's ship (package 92.3b, decisions E-1376, E-1377): its frame
// hangs once, with its chunk, and holds one pair of shade wings that the first player to hit it
// takes, also with two players in one tick; the frame is saved with its chunk, emptied or taken
// down it stays so, regenerating does not bring the wings back; the brewing stand holds two strong
// potions of healing and the chests the treasure. The dragon head turns in sixteen steps on the
// floor, hangs on walls, not under ceilings, and drops itself. Ticks are stepped by hand.
class TestEndShip : public QcPlayerUseFixture
{
    Q_OBJECT

private:
    using PlanPointer = std::shared_ptr<const QcEndCityPlan>;

    static constexpr int cooldownTicks = static_cast<int>(QcServerCombat::playerAttackCooldown * QcPhysics::tickRate) + 1;

    QcHangingManager &hangings() { return m_server->entities().hangings(); }

    // Opens a world of the end with seed 1 (the end's generator as the world's) and puts the player
    // in front of the frame of the first ship that lies wholly in its city's reach.
    void joinShip()
    {
        auto generator = std::make_unique<QcEndGenerator>(m_content, 1);
        for (int i = 0; i < 256 && !m_city; ++i) {
            PlanPointer plan = generator->cities().planOf(i % 16 - 8, i / 16 - 8);
            if (plan && plan->frames.size() == 1) {
                m_city = std::move(plan);
            }
        }
        QVERIFY(m_city);
        m_frame = m_city->frames.constFirst();
        join({}, std::move(generator));
        m_server->mobs().setNaturalSpawning(false);
        goTo(u"Raw"_s);
    }

    // The cell in front of the frame, where a player stands to reach it.
    [[nodiscard]] QcBlockPos frontOfFrame() const
    {
        const QcFaceOffset out = qcFaceOffset(m_frame.face);
        return m_frame.at.offset(out.dx, out.dy - 1, out.dz);
    }

    // Teleports the player `name` in front of the frame and loads the ship around it.
    void goTo(const QString &name)
    {
        const QcBlockPos front = frontOfFrame();
        chat(u"/tp %1 %2 %3 %4"_s.arg(name).arg(front.x + 0.5).arg(front.y).arg(front.z + 0.5));
        loadAround(m_frame.at, 1);
        QcTestUtil::pump();
        ticks(2);
    }

    // The frames hanging in the frame's cell.
    [[nodiscard]] QList<QcHangingEntity> framesAtTheShip()
    {
        QList<QcHangingEntity> found;
        for (const QcHangingEntity &hanging : hangings().all()) {
            if (hanging.hanging.cell == m_frame.at) {
                found.append(hanging);
            }
        }
        return found;
    }

    // A second player joined to the server.
    std::unique_ptr<RawClient> joinOther()
    {
        auto [serverEnd, clientEnd] = QcInProcessTransport::createPair();
        m_server->addClient(std::move(serverEnd));
        auto other = std::make_unique<RawClient>(std::move(clientEnd));
        other->hello(u"Other"_s);
        QcTestUtil::pump();
        ticks(2);
        return other;
    }

    // Leaves the frame's chunk and comes back to it, so that it is stored and read again.
    void leaveAndComeBack()
    {
        chat(u"/tp Raw 0 70 0"_s);
        ticks(200);
        QVERIFY(!m_server->world().chunk(m_frame.at.chunk()));
        QVERIFY(framesAtTheShip().isEmpty());
        goTo(u"Raw"_s);
    }

    PlanPointer m_city;
    QcStructureDefinition::Hanging m_frame;

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
        m_city.reset();
    }

    // The frame hangs with its chunk and holds the wings; the first hit of either player takes
    // them, the next takes the frame down, and nothing brings the wings back.
    void theWingsGoToWhoeverComesFirst()
    {
        joinShip();
        QList<QcHangingEntity> frames = framesAtTheShip();
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.constFirst().held.item, item("qtcraft:shade_wings"));
        QCOMPARE(frames.constFirst().hanging.face, m_frame.face);
        const quint32 id = frames.constFirst().id;

        std::unique_ptr<RawClient> other = joinOther();
        goTo(u"Other"_s);
        other->connection.send(QcMsg::AttackEntity{id});
        QcTestUtil::pump();
        ticks(1);
        QCOMPARE(droppedCount(item("qtcraft:shade_wings")), 1);
        QVERIFY(hangings().find(id)->held.isEmpty());

        // The first player comes second: the frame comes down, without wings.
        ticks(cooldownTicks);
        send(QcMsg::AttackEntity{id});
        QVERIFY(!hangings().find(id));
        QCOMPARE(droppedCount(item("qtcraft:item_frame")), 1);
        QCOMPARE(droppedCount(item("qtcraft:shade_wings")), 1);

        // Regenerating the chunk gives back its blocks, not the frame.
        chat(u"/regenerate %1 %2"_s.arg(m_frame.at.x).arg(m_frame.at.z));
        chat(u"/confirm"_s);
        ticks(2);
        QVERIFY(framesAtTheShip().isEmpty());
        QCOMPARE(droppedCount(item("qtcraft:shade_wings")), 1);
    }

    // Two players hitting the full frame in the same tick: one pair of wings comes out, the
    // other hit takes the empty frame down.
    void twoHitsInOneTickGiveOnePair()
    {
        joinShip();
        const QList<QcHangingEntity> frames = framesAtTheShip();
        QCOMPARE(frames.size(), 1);
        const quint32 id = frames.constFirst().id;
        std::unique_ptr<RawClient> other = joinOther();
        goTo(u"Other"_s);

        m_client->connection.send(QcMsg::AttackEntity{id});
        other->connection.send(QcMsg::AttackEntity{id});
        QcTestUtil::pump();
        ticks(1);
        QCOMPARE(droppedCount(item("qtcraft:shade_wings")), 1);
        QVERIFY(!hangings().find(id));
        QCOMPARE(droppedCount(item("qtcraft:item_frame")), 1);
    }

    // The frame and its wings leave with the chunk and come back once with it; a frame emptied
    // or taken down stays so, the chunk is not furnished again when it comes back.
    void theFrameIsSavedWithItsChunk()
    {
        m_unloadChunks = true;
        const QScopeGuard keepChunksAgain([this] { m_unloadChunks = false; });
        joinShip();
        QCOMPARE(framesAtTheShip().size(), 1);
        leaveAndComeBack();
        QList<QcHangingEntity> frames = framesAtTheShip();
        QCOMPARE(frames.size(), 1);
        QCOMPARE(frames.constFirst().held.item, item("qtcraft:shade_wings"));

        send(QcMsg::AttackEntity{frames.constFirst().id});
        QVERIFY(framesAtTheShip().constFirst().held.isEmpty());
        leaveAndComeBack();
        frames = framesAtTheShip();
        QCOMPARE(frames.size(), 1);
        QVERIFY(frames.constFirst().held.isEmpty());

        ticks(cooldownTicks);
        send(QcMsg::AttackEntity{frames.constFirst().id});
        QVERIFY(framesAtTheShip().isEmpty());
        leaveAndComeBack();
        QVERIFY(framesAtTheShip().isEmpty());
    }

    // The brewing stand of the hold holds two strong potions of healing in its bottle slots, the
    // chests of the stern the treasure of the cities.
    void theHoldAndTheSternAreStocked()
    {
        joinShip();
        const QcStructureDefinition::Contents &brewing = m_city->contents.constFirst();
        loadAround(brewing.at, 1);
        ticks(1);
        const QcBlockEntities::Machine *stand = m_server->blockEntities().machine(brewing.at);
        QVERIFY(stand);
        QVERIFY(stand->stacks.at(0).isEmpty());
        QVERIFY(stand->stacks.at(1).isEmpty());
        QCOMPARE(stand->stacks.at(2).item, item("qtcraft:strong_healing_potion"));
        QCOMPARE(stand->stacks.at(3).item, item("qtcraft:strong_healing_potion"));
        QVERIFY(stand->stacks.at(4).isEmpty());

        const QcBlockBox ship = std::ranges::find(m_city->pieces, QcEndCityPiece::Kind::Ship, &QcEndCityPiece::kind)->box();
        int stocked = 0;
        for (const QcStructureDefinition::Loot &chest : m_city->chests) {
            if (!ship.contains(chest.at)) {
                continue;
            }
            loadAround(chest.at, 0);
            ticks(1);
            const QcBlockEntities::Container *container = m_server->blockEntities().container(chest.at);
            QVERIFY(container);
            stocked += std::ranges::any_of(container->stacks, [](const QcItemStack &stack) { return !stack.isEmpty(); }) ? 1 : 0;
        }
        QCOMPARE(stocked, 2);
    }

    // On the floor the dragon head turns towards the player in sixteenths, on a wall it hangs on
    // the clicked side, under a ceiling not at all; broken, it drops itself.
    void theDragonHeadTurnsHangsAndDropsItself()
    {
        join();
        hold(u"dragon_head"_s, 3);
        const QcBlockPos north = m_feet.offset(0, 0, -2);
        face(0.0f);
        send(QcMsg::UseItem{north.offset(0, -1, 0), QcBlockFace::Up});
        QCOMPARE(blockNameAt(north), u"qtcraft:dragon_head"_s);
        QCOMPARE(propertyAt(north, u"attach"_s), u"floor"_s);
        QCOMPARE(propertyAt(north, u"rotation"_s), u"0"_s);

        // Looking south-west: 225° / 22.5° = 10 sixteenths.
        const QcBlockPos other = m_feet.offset(-2, 0, 2);
        face(225.0f);
        send(QcMsg::UseItem{other.offset(0, -1, 0), QcBlockFace::Up});
        QCOMPARE(propertyAt(other, u"rotation"_s), u"10"_s);

        const QcBlockPos wall = m_feet.offset(2, 0, 0);
        m_server->world().setBlock(wall, id("qtcraft:stone"));
        face(90.0f);
        send(QcMsg::UseItem{wall, QcBlockFace::West, {0.0, 0.5, 0.5}});
        const QcBlockPos hanging = wall.offset(-1, 0, 0);
        QCOMPARE(blockNameAt(hanging), u"qtcraft:dragon_head"_s);
        QCOMPARE(propertyAt(hanging, u"attach"_s), u"east"_s);
        QCOMPARE(propertyAt(hanging, u"rotation"_s), u"0"_s);
        QCOMPARE(countOf(baseItem(u"dragon_head"_s)), 0);

        // Not under a ceiling: the last head stays in the hand.
        hold(u"dragon_head"_s, 1);
        const QcBlockPos ceiling = m_feet.offset(-2, 3, -2);
        m_server->world().setBlock(ceiling, id("qtcraft:stone"));
        send(QcMsg::UseItem{ceiling, QcBlockFace::Down});
        QCOMPARE(blockNameAt(ceiling.offset(0, -1, 0)), u"qtcraft:air"_s);
        QCOMPARE(countOf(baseItem(u"dragon_head"_s)), 1);

        mine(north);
        ticks(2);
        QCOMPARE(droppedCount(baseItem(u"dragon_head"_s)), 1);
    }
};

QTEST_GUILESS_MAIN(TestEndShip)
#include "test_end_ship.moc"
