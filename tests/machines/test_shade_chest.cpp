// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/registry/QcContentParser.h"
#include "common/inventory/QcPortableContainers.h"
#include "fixtures/QcPlayerUseFixture.h"
#include "fixtures/QcTestUtil.h"
#include "server/machines/QcContainerLids.h"
#include "server/signal/QcMovingBlocks.h"
#include "server/storage/QcPlayerStorage.h"
#include "server/storage/QcSaveFile.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

using namespace Qt::StringLiterals;

// The shade chest, a personal container (decisions E-1220 to E-1222): every shade chest opens onto
// the same 27 slots of the player who uses it, another player at the same chest sees his own,
// hoppers do not reach it, breaking it drops eight obsidian and leaves the contents with the player,
// its lid stands open while anyone looks in, and the slots are saved in the player file (version 14;
// older files load with empty slots).
class TestShadeChest : public QcPlayerUseFixture
{
    Q_OBJECT

    static constexpr int block = QcMsg::MoveInventoryItem::machineInputSlot;

    QcItemStack stackOf(const char *name, int count) const { return {item(name), count, 0}; }

    // A shade chest `dx` blocks east of the feet, on the stage.
    QcBlockPos chestAt(int dx)
    {
        const QcBlockPos pos = m_feet.offset(dx, 0, 0);
        m_server->world().setBlock(pos, state(u"shade_chest[facing=west]"_s));
        return pos;
    }

    // Opens the block at `pos` for the raw client.
    void open(QcBlockPos pos)
    {
        send(QcMsg::CloseMachine{});
        send(QcMsg::UseItem{pos, QcBlockFace::West});
        ticks(1);
        QVERIFY(m_client->openMachine == pos);
    }

    // A second player, joined at the same spawn; his server record is the last client.
    std::unique_ptr<RawClient> joinOther()
    {
        auto [serverEnd, clientEnd] = QcInProcessTransport::createPair();
        m_server->addClient(std::move(serverEnd), QcServerTestFixture::m_origin);
        auto other = std::make_unique<RawClient>(std::move(clientEnd));
        other->hello(u"Other"_s);
        QcTestUtil::pump();
        ticks(2);
        return other;
    }

    QList<QcItemStack> slotsWith(int slot, const QcItemStack &stack) const
    {
        auto stacks = QList<QcItemStack>(QcBlockDefinition::personalContainerSlots);
        stacks[slot] = stack;
        return stacks;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void obsidianAroundAShadeEyeMakesOne()
    {
        join();
        QList<std::pair<int, QString>> cells;
        for (int cell = 0; cell < 9; ++cell) {
            cells.append({cell, cell == 4 ? u"shade_eye"_s : u"obsidian"_s});
        }
        QCOMPARE(crafted(cells, 3), std::make_pair(u"qtcraft:shade_chest"_s, 1));
        const QcBlockDefinition &chest = m_content->block(id("qtcraft:shade_chest"));
        QVERIFY(chest.personalContainer);
        QCOMPARE(chest.containerSlots, QcBlockDefinition::personalContainerSlots);
        QCOMPARE(chest.lightLevel, 7);
        QCOMPARE(chest.toolLevel, 1);
        QCOMPARE(chest.signal.mobility, QcPistonMobility::Immovable);
    }

    void everyShadeChestOpensOntoTheSameSlots()
    {
        join();
        const QcBlockPos first = chestAt(2);
        const QcBlockPos second = chestAt(-2);
        player().inventory.setSlot(0, stackOf("qtcraft:cobblestone", 10));
        open(first);
        QCOMPARE(m_client->machineStacks, QList<QcItemStack>(QcBlockDefinition::personalContainerSlots));
        move(0, block + 3);
        QcTestUtil::pump();
        QCOMPARE(m_client->machineStacks, slotsWith(3, stackOf("qtcraft:cobblestone", 10)));

        // The other chest shows the same slots; the blocks themselves hold nothing.
        open(second);
        QCOMPARE(m_client->machineStacks, slotsWith(3, stackOf("qtcraft:cobblestone", 10)));
        QCOMPARE(player().personalStorage, slotsWith(3, stackOf("qtcraft:cobblestone", 10)));
        QVERIFY(!m_server->blockEntities().container(first));
        QVERIFY(!m_server->blockEntities().container(second));
        QCOMPARE(m_server->blockEntities().containerSlots(id("qtcraft:shade_chest")), 0);
    }

    void twoPlayersSeeTheirOwnSlots()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        std::unique_ptr<RawClient> other = joinOther();
        QcServerClient &otherPlayer = *m_server->entities().clients().back();
        QCOMPARE(otherPlayer.name, u"Other"_s);
        otherPlayer.personalStorage[0] = stackOf("qtcraft:stick", 2);

        other->connection.send(QcMsg::UseItem{chest, QcBlockFace::West});
        open(chest);
        QcTestUtil::pump();
        QVERIFY(other->openMachine == chest);
        QCOMPARE(other->machineStacks, slotsWith(0, stackOf("qtcraft:stick", 2)));
        QCOMPARE(m_client->machineStacks, QList<QcItemStack>(QcBlockDefinition::personalContainerSlots));

        // What one puts in, only he sees.
        player().inventory.setSlot(0, stackOf("qtcraft:dirt", 4));
        move(0, block + 1);
        ticks(1);
        QcTestUtil::pump();
        QCOMPARE(m_client->machineStacks, slotsWith(1, stackOf("qtcraft:dirt", 4)));
        QCOMPARE(other->machineStacks, slotsWith(0, stackOf("qtcraft:stick", 2)));
        QCOMPARE(otherPlayer.personalStorage, slotsWith(0, stackOf("qtcraft:stick", 2)));
    }

    void theLidStandsOpenWhileAnyoneLooksIn()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"closed"_s);
        open(chest);
        ticks(1);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"open"_s);
        send(QcMsg::CloseMachine{});
        ticks(2);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"closed"_s);

        // A chunk that arrives with an open lid (saved while someone looked in) closes it.
        m_server->world().setBlock(chest, QcContainerLids::withLid(*m_content, *m_server->world().blockAt(chest), true));
        QcContainerLids::closeAll(m_server->world(), *m_content, chest.chunk());
        QCOMPARE(propertyAt(chest, u"lid"_s), u"closed"_s);
    }

    void theLidStaysOpenUntilTheLastViewerLeaves()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        std::unique_ptr<RawClient> other = joinOther();
        other->connection.send(QcMsg::UseItem{chest, QcBlockFace::West});
        open(chest);
        ticks(1);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"open"_s);
        send(QcMsg::CloseMachine{});
        ticks(2);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"open"_s);

        // The other player leaves without closing the screen.
        other.reset();
        QcTestUtil::pump();
        ticks(3);
        QCOMPARE(propertyAt(chest, u"lid"_s), u"closed"_s);
    }

    void anObserverDoesNotSeeTheLid()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        const QcBlockPos observer = chest.offset(1, 0, 0);
        putAt(observer, state(u"signal_observer[facing=west]"_s));
        ticks(4);
        open(chest);
        for (int tick = 0; tick < 4; ++tick) {
            ticks(1);
            QCOMPARE(propertyAt(observer, u"powered"_s), u"false"_s);
        }
        QCOMPARE(propertyAt(chest, u"lid"_s), u"open"_s);
        send(QcMsg::CloseMachine{});
        for (int tick = 0; tick < 4; ++tick) {
            ticks(1);
            QCOMPARE(propertyAt(observer, u"powered"_s), u"false"_s);
        }
        QCOMPARE(propertyAt(chest, u"lid"_s), u"closed"_s);

        // It does see the chest itself change.
        putAt(chest, state(u"shade_chest[facing=north]"_s));
        bool fired = false;
        for (int tick = 0; tick < 4 && !fired; ++tick) {
            ticks(1);
            fired = propertyAt(observer, u"powered"_s) == u"true"_s;
        }
        QVERIFY(fired);
    }

    void pistonsDoNotMoveIt()
    {
        buildArea();
        put(3, 0, 8, u"lever[attach=floor]"_s);
        put(4, 0, 8, u"signal_piston[facing=east]"_s);
        put(5, 0, 8, u"shade_chest[facing=south]"_s);
        ticks(1);
        flip(3, 0, 8);
        ticks(QcMovingBlocks::moveTicks + 4);
        QVERIFY(isBlock(5, 0, 8, "shade_chest"));
        QCOMPARE(*m_server->world().blockAt(at(6, 0, 8)), qcAirBlockId);
    }

    void hoppersDoNotReachIt()
    {
        buildArea();
        put(2, 2, 2, u"signal_hopper[facing=down]"_s);
        put(2, 1, 2, u"shade_chest[facing=south]"_s);
        put(2, 0, 2, u"signal_hopper[facing=down]"_s);
        m_server->blockEntities().container(at(2, 2, 2))->stacks[0] = stackOf("qtcraft:dirt", 1);
        ticks(40);
        QCOMPARE(m_server->blockEntities().container(at(2, 2, 2))->stacks.at(0), stackOf("qtcraft:dirt", 1));
        QVERIFY(m_server->blockEntities().container(at(2, 0, 2))->stacks.at(0).isEmpty());
        QVERIFY(!m_server->blockEntities().container(at(2, 1, 2)));
    }

    void breakingDropsObsidianAndKeepsTheContents()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        player().personalStorage[5] = stackOf("qtcraft:diamond", 3);
        hold(u"iron_pickaxe"_s);
        mine(chest);
        ticks(2);
        QCOMPARE(droppedCount(item("qtcraft:obsidian")), 8);
        QCOMPARE(droppedCount(item("qtcraft:shade_chest")), 0);
        QCOMPARE(droppedCount(item("qtcraft:diamond")), 0);
        QCOMPARE(player().personalStorage, slotsWith(5, stackOf("qtcraft:diamond", 3)));
    }

    void shellBoxesAndBackpacksGoIn()
    {
        join();
        const QcBlockPos chest = chestAt(2);
        const QcItemStack box = stackOf("qtcraft:shell_box", 1).withContents({stackOf("qtcraft:dirt", 5)});
        player().inventory.setSlot(0, box);
        player().inventory.setSlot(1, stackOf("qtcraft:backpack", 1));
        open(chest);
        move(0, block);
        move(1, block + 1);
        ticks(1);
        QCOMPARE(player().personalStorage.at(0), box);
        QCOMPARE(player().personalStorage.at(1), stackOf("qtcraft:backpack", 1));
        QVERIFY(!QcPortableContainers::mayHold(*m_content, box));
    }

    void theSlotsRoundTripThroughThePlayerFile()
    {
        QTemporaryDir dir;
        const QcPlayerStorage storage(dir.path(), m_content);
        QcPlayerData player;
        player.motion.position = {0.5, 70.0, 0.5};
        player.personalStorage[0] = stackOf("qtcraft:shell_box", 1).withContents({stackOf("qtcraft:dirt", 5)});
        player.personalStorage[26] = stackOf("qtcraft:diamond", 64);
        QVERIFY(storage.write(u"Keeper"_s, player).has_value());
        const QcPlayerStorage::Result read = storage.read(u"Keeper"_s);
        QVERIFY2(read && read->player, qPrintable(read ? QString() : read.error().error));
        QCOMPARE(read->player->personalStorage, player.personalStorage);
        QVERIFY(read->warnings.isEmpty());
    }

    void slotsBeyondTheStackLimitSpillIntoEmptySlots()
    {
        QTemporaryDir dir;
        const QcPlayerStorage storage(dir.path(), m_content);
        QcPlayerData player;
        player.motion.position = {0.5, 70.0, 0.5};
        player.personalStorage[2] = stackOf("qtcraft:stick", 100);
        QVERIFY(storage.write(u"Spill"_s, player).has_value());
        const QcPlayerStorage::Result spilled = storage.read(u"Spill"_s);
        QVERIFY2(spilled && spilled->player, qPrintable(spilled ? QString() : spilled.error().error));
        QCOMPARE(spilled->player->personalStorage.at(0), stackOf("qtcraft:stick", 36));
        QCOMPARE(spilled->player->personalStorage.at(2), stackOf("qtcraft:stick", 64));
        QVERIFY(spilled->warnings.isEmpty());

        // With every slot full, the rest is dropped with a warning.
        player.personalStorage.fill(stackOf("qtcraft:dirt", 64));
        player.personalStorage[2] = stackOf("qtcraft:stick", 100);
        QVERIFY(storage.write(u"Full"_s, player).has_value());
        const QcPlayerStorage::Result full = storage.read(u"Full"_s);
        QVERIFY(full && full->player);
        QCOMPARE(full->player->personalStorage.at(2), stackOf("qtcraft:stick", 64));
        QCOMPARE(full->warnings.size(), 1);
        QVERIFY2(full->warnings.first().contains(u"36"_s), qPrintable(full->warnings.first()));
    }

    void theParserKeepsPersonalContainersPlain()
    {
        const auto parse = [](const char *text) { return QcContentParser::parseBlock(QJsonDocument::fromJson(text).object(), u"a"_s); };
        QVERIFY(parse(R"({"name":"x","textures":{"all":"x"},"container":{"slots":27,"perPlayer":true}})"));
        const auto fewer = parse(R"({"name":"x","textures":{"all":"x"},"container":{"slots":9,"perPlayer":true}})");
        QVERIFY(!fewer && fewer.error().contains(u"perPlayer"_s));
        const auto portable = parse(R"({"name":"x","textures":{"all":"x"},"container":{"slots":27,"perPlayer":true,"portable":true}})");
        QVERIFY(!portable && portable.error().contains(u"perPlayer"_s));
        const auto hopper = parse(R"({"name":"x","textures":{"all":"x"},"facing":"into","container":{"slots":27,"perPlayer":true},
            "states":{"facing":["down","north","east","south","west"],"enabled":[true,false]},"signal":{"type":"hopper"}})");
        QVERIFY2(!hopper && hopper.error().contains(u"perPlayer"_s), qPrintable(hopper ? QString() : hopper.error()));
    }

    void olderPlayerFilesLoadWithEmptySlots()
    {
        QTemporaryDir dir;
        const QcPlayerStorage storage(dir.path(), m_content);
        QcPlayerData player;
        player.motion.position = {0.5, 70.0, 0.5};
        const QcResult<QcSaveFile::Payload> payload = QcSaveFile::parse(storage.bytes(player), u"p"_s, "QCPL", 15);
        QVERIFY(payload && payload->version == 15);
        // Version 13 is the same without the slots and the flag of the credits (version 15) at its
        // end.
        const QByteArray older = payload->bytes.chopped(QcTestUtil::playerFileTailBytes);
        const QcPlayerStorage::Result read = storage.parse(u"Old"_s, QcSaveFile::bytes("QCPL", older, 13));
        QVERIFY2(read && read->player, qPrintable(read ? QString() : read.error().error));
        QCOMPARE(read->player->personalStorage, QList<QcItemStack>(QcBlockDefinition::personalContainerSlots));

        // A count beyond the slots is a damaged file.
        QByteArray damaged = older;
        QDataStream out(&damaged, QIODevice::Append);
        out.setVersion(QcSaveFile::streamVersion);
        out << quint32{QcBlockDefinition::personalContainerSlots + 1};
        QVERIFY(!storage.parse(u"Damaged"_s, QcSaveFile::bytes("QCPL", damaged, 14)));
    }
};

QTEST_GUILESS_MAIN(TestShadeChest)
#include "test_shade_chest.moc"
