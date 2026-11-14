// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcTestWorldFiles.h"
#include "mobs/QcEndFightFixture.h"
#include "server/bosses/QcDragonFight.h"
#include "server/storage/QcPlayerReturn.h"
#include "server/storage/QcSaveFile.h"
#include "server/storage/QcWorldStorage.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

using namespace Qt::StringLiterals;

// The way home from the End and what the fight keeps on disk (stage 91.1b, decisions E-1261,
// E-1264, E-1265; the role model's win screen): through the exit portal the player waits in no
// place of the world, unhurt and unnoticed, until his client answers the credits; then he goes to
// his charged soul anchor or, without one, to the world spawn, also when he leaves meanwhile.
// The player file keeps whether he saw the credits, and a damaged fight.json is kept aside and
// the fight worked out from the world.
class TestEndWayHome : public QcEndFightFixture
{
    Q_OBJECT

private:
    // Puts the exit portal beside the player in the End and steps into it.
    void intoTheExitPortal()
    {
        goToEnd();
        QVERIFY(end().world().setBlock(endFeet.offset(2, -1, 0), id("qtcraft:end_portal")));
        chat(u"/tp %1 %2 %3"_s.arg(endFeet.x + 2.5).arg(endFeet.y - 1).arg(endFeet.z + 0.5));
        idle(3);
        QVERIFY(player().inCredits);
    }

    // Where the player came into the world: the world spawn.
    QcVec3 m_spawn;

    void joinAtSpawn(const QcServerConfig &config = {})
    {
        join(config);
        m_spawn = player().motion.position;
    }

    // The world spawn's feet in the overworld.
    QcVec3 spawn() const { return m_spawn; }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // While the credits run he has no body: nothing hurts or notices him, he does not hunger.
    void inTheCreditsNothingReachesHim()
    {
        joinAtSpawn();
        intoTheExitPortal();
        QCOMPARE(m_client->credits, 1);
        chat(u"/gamemode survival"_s);
        QVERIFY(!player().hasBody());
        const QcVec3 at{endFeet.x + 2.5, static_cast<double>(endFeet.y), endFeet.z + 1.5};
        const quint32 zombie = end().entities().creatures().spawn(*m_content->mobKind(u"qtcraft:zombie"_s), at, m_server->entities().newId());
        player().hunger.exhaust(1000.0);
        const int food = player().hunger.food();
        chat(u"/kill"_s);
        ticks(60);
        QVERIFY(!player().dead);
        QCOMPARE(player().health, QcServerClient::maxHealth);
        QCOMPARE(player().hunger.food(), food);
        const QcCreature *walker = end().entities().creatures().find(zombie);
        QVERIFY(walker && walker->chasing != player().id);

        send(QcMsg::Respawn{});
        idle(2);
        QVERIFY(!player().inCredits);
        QVERIFY(player().hasBody());
    }

    // What he does in the credits counts for nothing: his inputs are acknowledged without moving
    // him, mining and using change nothing; chat still reaches the server.
    void inTheCreditsHisActionsCountForNothing()
    {
        joinAtSpawn();
        intoTheExitPortal();
        const QcVec3 waiting = player().motion.position;
        for (quint32 sequence = 500; sequence < 510; ++sequence) {
            QcPlayerInput input;
            input.sequence = sequence;
            input.forward = 1.0f;
            input.jump = true;
            input.movementEpoch = m_client->healths.isEmpty() ? quint16{0} : m_client->healths.constLast().movementEpoch;
            m_client->connection.send(QcMsg::PlayerInput{input});
            QcTestUtil::pump();
            ticks(1);
        }
        QCOMPARE(player().input.lastSequence, 509u);
        QVERIFY((player().motion.position - waiting).length() < 0.01);

        const QcBlockPos stone = endFeet.offset(-1, 0, 0);
        QVERIFY(end().world().setBlock(stone, id("qtcraft:stone")));
        send(QcMsg::StartMining{stone});
        ticks(2);
        send(QcMsg::FinishMining{stone});
        ticks(2);
        QCOMPARE(end().world().blockAt(stone), id("qtcraft:stone"));
        QVERIFY(!player().mining.pos);

        // The admin channel still answers; a command may send him elsewhere meanwhile.
        const qsizetype answers = m_client->admin.size();
        send(QcMsg::AdminRequest{7, QcMsg::AdminRequest::Kind::Players, {}});
        ticks(2);
        QVERIFY(std::ranges::any_of(m_client->admin.sliced(answers), [](const QcMessage &message) { return std::holds_alternative<QcMsg::AdminPlayers>(message); }));
        chat(u"/gamemode survival"_s);
        QCOMPARE(player().gameMode, QcGameMode::Survival);
        chat(u"/tp 0.5 70 0.5 in %1"_s.arg(netherName));
        idle(3);
        QCOMPARE(m_client->dimensions.last(), netherName);
        QVERIFY(player().inCredits);
        send(QcMsg::Respawn{});
        idle(2);
        QVERIFY(!player().inCredits);
        QCOMPARE(m_client->dimensions.last(), overworldName);
    }

    // A server that stops while he waits in the credits saves him at home.
    void aStopInTheCreditsSavesHimAtHome()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        joinAtSpawn(config);
        intoTheExitPortal();
        QVERIFY(m_server->stop());
        m_client.reset();
        m_server.reset();

        join(config);
        QCOMPARE(m_client->dimensions.last(), overworldName);
        QVERIFY(!player().inCredits);
        QVERIFY((player().motion.position - spawn()).length() < 2.0);
    }

    // Without an anchor, and with an empty one, the way home ends at the world spawn; the empty
    // anchor stays as it is.
    void withoutAChargedAnchorHomeIsTheSpawn()
    {
        joinAtSpawn();
        const QcBlockPos anchor = m_feet.offset(3, 0, 0);
        QVERIFY(m_server->world().setBlock(anchor, id("qtcraft:soul_anchor")));
        for (const bool withAnchor : {false, true}) {
            player().anchor = withAnchor ? std::optional<QcRespawnAnchor>(QcRespawnAnchor{overworldName, anchor}) : std::nullopt;
            intoTheExitPortal();
            send(QcMsg::Respawn{});
            idle(2);
            QCOMPARE(m_client->dimensions.last(), overworldName);
            QVERIFY2((player().motion.position - spawn()).length() < 2.0, withAnchor ? "empty anchor" : "no anchor");
            QCOMPARE(m_server->world().blockAt(anchor), id("qtcraft:soul_anchor"));
        }
        QCOMPARE(m_client->credits, 1);
        QCOMPARE(m_client->quietCredits, 1);
    }

    // One who leaves while the credits run is saved at home.
    void leavingInTheCreditsSavesHimAtHome()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        joinAtSpawn(config);
        intoTheExitPortal();
        m_client.reset();
        ticks(3);
        QVERIFY(m_server->save());
        m_server.reset();

        join(config);
        QCOMPARE(m_client->dimensions.last(), overworldName);
        QVERIFY(!player().inCredits);
        QVERIFY(player().seenCredits);
        QVERIFY((player().motion.position - spawn()).length() < 2.0);
    }

    // The player file keeps whether he saw the credits; a file of version 14 has not.
    void thePlayerFileKeepsTheCredits()
    {
        QTemporaryDir dir;
        const QcTestWorldFiles storage(dir.path(), m_content);
        QcPlayerData seen;
        seen.seenCredits = true;
        QVERIFY(storage.writePlayer(u"Seen"_s, seen).has_value());
        const QcPlayerStorage::Result read = storage.readPlayer(u"Seen"_s);
        QVERIFY(read && read->player && read->player->seenCredits);

        // Version 14 is the same file without the flag at its end.
        const QByteArray file = storage.playerBytes(seen);
        const QByteArrayView magic = QByteArrayView(file).first(4);
        const QcResult<QcSaveFile::Payload> payload = QcSaveFile::parse(file, u"player"_s, magic, 15);
        QVERIFY(payload && payload->version == 15);
        const QcPlayerStorage::Result older = storage.parsePlayer(u"Old"_s, QcSaveFile::bytes(magic, payload->bytes.chopped(1), 14));
        QVERIFY2(older && older->player, qPrintable(older ? QString() : older.error().error));
        QVERIFY(!older->player->seenCredits);
    }

    // fight.json refuses a newer version and values of the wrong kind; its dragon reads back.
    void theFightFileIsChecked()
    {
        QcDragonFight fight;
        fight.begin();
        fight.adopt(1234567890123ULL);
        const QcResult<QcDragonFight::State> read = QcDragonFight::fromBytes(fight.bytes());
        QVERIFY(read);
        QCOMPARE(read->dragon, 1234567890123ULL);
        QVERIFY(!QcDragonFight::fromBytes(R"({"version": 3, "begun": true})"));
        QVERIFY(!QcDragonFight::fromBytes(R"({"begun": true})"));
        QVERIFY(!QcDragonFight::fromBytes(R"({"version": 1, "begun": 1})"));
        QVERIFY(!QcDragonFight::fromBytes(R"({"version": 1, "beaten": "yes"})"));
        QVERIFY(!QcDragonFight::fromBytes(R"({"version": 1, "dragon": 12})"));
        QVERIFY(QcDragonFight::fromBytes(R"({"version": 1, "begun": true})"));
    }

    // A damaged fight.json is kept aside with a warning; the fight counts as begun and as won only
    // where the exit portal stands open.
    void aDamagedFightFileIsWorkedOutFromTheWorld()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        QVERIFY(m_server->save());
        const QString fightFile = QDir(QcWorldStorage::dimensionDirectory(dir.path(), end().definition())).filePath(QString::fromLatin1(QcDragonFight::fileName));
        m_client.reset();
        m_server.reset();
        QFile damaged(fightFile);
        QVERIFY(damaged.open(QIODevice::WriteOnly | QIODevice::Truncate));
        damaged.write("{ broken");
        damaged.close();

        join(config);
        QVERIFY(waitForArena());
        ticks(2);
        QCOMPARE(end().fight().state().begun, true);
        QCOMPARE(end().fight().state().beaten, false);
        QCOMPARE(end().fight().state().everBeaten, false);
        QVERIFY(m_server->openWarnings().join(u'\n').contains(u"dragon fight"_s));
        QVERIFY(QDir(QFileInfo(fightFile).path()).entryList({u"fight.json*"_s}).size() >= 2);
        QCOMPARE(inEnd(dragonName).size(), 1);
    }
};

QTEST_GUILESS_MAIN(TestEndWayHome)
#include "test_end_way_home.moc"
