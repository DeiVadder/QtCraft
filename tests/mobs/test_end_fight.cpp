// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcPhysics.h"
#include "mobs/QcEndFightFixture.h"
#include "server/bosses/QcDragonFight.h"
#include "server/storage/QcPlayerReturn.h"
#include "server/storage/QcWorldStorage.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <algorithm>

using namespace Qt::StringLiterals;

// The fight in the End (stage 91.1b, decisions E-1260 to E-1265): the dragon and the crystals
// come with the first player, the fight is kept in fight.json, the dragon dies over ten seconds
// and drops 12000 experience the first time and 500 after, the exit portal opens and the egg
// comes once, the dragon breaks blocks under mobGriefing but spares the arena's own, and the way
// home leads to the soul anchor without its charge and shows the credits once. Ticks are stepped
// by hand.
class TestEndFight : public QcEndFightFixture
{
    Q_OBJECT

private:
    // Where the stage in the nether lies: a room of air over netherrack.
    static constexpr QcBlockPos netherFeet{200, 70, 200};

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // The End names its boss, the dragon its fight, the exit portal leads home with the credits.
    void theFightIsData()
    {
        QCOMPARE(m_content->worldgen().dimension(endName)->boss, dragonName);
        QCOMPARE(m_content->worldgen().dimension(u"qtcraft:overworld"_s)->boss, QString{});
        QCOMPARE(dragon().crystals, u"qtcraft:shade_crystal"_s);
        QCOMPARE(dragon().experience, 12000);
        QCOMPARE(dragon().laterExperience, 500);
        // 200 ticks of dying, rising 20 blocks as in the role model.
        QCOMPARE(QcServerDragonFight::deathTicks(dragonKind()), 200);
        QCOMPARE(dragon().deathRise * dragon().deathSeconds, 20.0);
        QCOMPARE(dragon().exitPortal, u"qtcraft:end_portal"_s);
        QCOMPARE(dragon().egg, u"qtcraft:shade_egg"_s);
        for (const char *spared : {"bedrock", "end_stone", "obsidian", "iron_bars", "end_portal", "fire"}) {
            QVERIFY2(dragon().spares.contains(u"qtcraft:"_s + QString::fromLatin1(spared)), spared);
        }
        const QcPortalDefinition &portal = *m_content->worldgen().portal(endName);
        QCOMPARE(portal.back, QcPortalDefinition::Back::Respawn);
        QVERIFY(portal.credits);
        QVERIFY(m_content->blockId(dragon().egg).has_value());
    }

    // The first player in the End brings the crystals onto the pillars and the dragon over the
    // podium, once.
    void theFirstPlayerBeginsTheFight()
    {
        join();
        QVERIFY(!end().fight().state().begun);
        goToEnd();
        QVERIFY(end().fight().state().begun);
        const QList<const QcCreature *> crystals = inEnd(dragon().crystals);
        QCOMPARE(crystals.size(), arena().crystals.size());
        QVERIFY(arena().crystals.size() >= 10);
        const QList<QcBlockPos> pillars = arena().crystals;
        for (const QcBlockPos &pillar : pillars) {
            QVERIFY2(std::ranges::any_of(crystals, [&pillar](const QcCreature *crystal) { return QcPhysics::blockContaining(crystal->motion.position) == pillar; }),
                     qPrintable(u"%1 %2 %3"_s.arg(pillar.x).arg(pillar.y).arg(pillar.z)));
        }
        QCOMPARE(inEnd(dragonName).size(), 1);

        // Back home and in again: nothing more comes.
        chat(u"/tp %1 %2 %3 in qtcraft:overworld"_s.arg(m_feet.x + 0.5).arg(m_feet.y).arg(m_feet.z + 0.5));
        idle(3);
        goToEnd();
        QCOMPARE(inEnd(dragonName).size(), 1);
        QCOMPARE(inEnd(dragon().crystals).size(), arena().crystals.size());
    }

    // The fight's file keeps its three facts; a damaged one is refused, a missing one is a fresh
    // fight.
    void theFightFileReadsBack()
    {
        QcDragonFight fight;
        QCOMPARE(fight.changes(), 0u);
        fight.begin();
        fight.beat();
        QCOMPARE(fight.changes(), 2u);
        const QcResult<QcDragonFight::State> read = QcDragonFight::fromBytes(fight.bytes());
        QVERIFY(read);
        QCOMPARE(*read, (QcDragonFight::State{.begun = true, .everBeaten = true, .beaten = true}));
        QVERIFY(!QcDragonFight::fromBytes("{ broken"));

        QTemporaryDir dir;
        const QcResult<QcDragonFight::State> missing = QcDragonFight::read(dir.path());
        QVERIFY(missing);
        QCOMPARE(*missing, QcDragonFight::State{});
    }

    // The dragon dies over 200 ticks, rising, and drops 12000 experience; the exit portal opens and
    // the egg stands on its column. A second dragon drops 500 and leaves no egg. All of it stays
    // after a reload, and no new dragon comes.
    void theDragonDiesAndOpensThePortal()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        const quint32 first = stillDragon();
        const double startY = end().entities().creatures().find(first)->motion.position.y;
        chat(u"/mob %1 kill"_s.arg(first));
        ticks(100);
        const QcCreature *rising = end().entities().creatures().find(first);
        QVERIFY(rising && rising->dragon->dying());
        QVERIFY(rising->motion.position.y > startY + 8.0);
        QVERIFY(m_client->sounds.contains(dragonKind().deathSound));
        ticks(QcServerDragonFight::deathTicks(dragonKind()));
        QVERIFY(!end().entities().creatures().find(first));
        QCOMPARE(end().entities().orbs().totalPoints(), 12000);

        const QcBossArena opened = arena();
        QVERIFY(!opened.openPortal.isEmpty());
        for (const QcPlacedBlock &block : opened.openPortal) {
            QCOMPARE(end().world().blockAt(block.pos), block.block);
        }
        QCOMPARE(end().world().blockAt(opened.egg), id("qtcraft:shade_egg"));
        QCOMPARE(end().fight().state(), (QcDragonFight::State{.begun = true, .everBeaten = true, .beaten = true, .gateways = 1}));

        // A second dragon: 500 and no egg.
        QVERIFY(end().world().setBlock(opened.egg, qcAirBlockId));
        end().world().loadChunk({0, 0});
        end().entities().creatures().spawn(*m_content->mobKind(dragonName), {0.5, 120.0, 0.5}, m_server->entities().newId());
        ticks(1);
        QCOMPARE(killAndWait(stillDragon()), 500);
        QCOMPARE(end().world().blockAt(opened.egg), qcAirBlockId);

        QVERIFY(m_server->save());
        const QString fightFile = QDir(QcWorldStorage::dimensionDirectory(dir.path(), end().definition())).filePath(QString::fromLatin1(QcDragonFight::fileName));
        QVERIFY2(QFile::exists(fightFile), qPrintable(fightFile));
        m_client.reset();
        m_server.reset();
        join(config);
        ticks(3);
        QCOMPARE(end().fight().state(), (QcDragonFight::State{.begun = true, .everBeaten = true, .beaten = true, .gateways = 1}));
        QCOMPARE(inEnd(dragonName).size(), 0);
    }

    // A dragon called in beside the fight's own dies, but the fight goes on while the other lives.
    void aSecondDragonDoesNotEndTheFight()
    {
        join();
        goToEnd();
        const quint32 own = stillDragon();
        chat(u"/mob %1 noai off"_s.arg(own));
        end().world().loadChunk({0, 0});
        const quint32 extra = end().entities().creatures().spawn(*m_content->mobKind(dragonName), {0.5, 150.0, 0.5}, m_server->entities().newId());
        chat(u"/mob %1 noai on"_s.arg(extra));
        chat(u"/mob %1 kill"_s.arg(extra));
        ticks(QcServerDragonFight::deathTicks(dragonKind()) + 1);
        QVERIFY(!end().entities().creatures().find(extra));
        QVERIFY(end().entities().creatures().find(own));
        QVERIFY(!end().fight().state().beaten);
        QCOMPARE(end().world().blockAt(arena().egg), qcAirBlockId);
    }

    // Under mobGriefing the dragon's body breaks stone but not end stone; without it nothing.
    void theDragonBreaksWhatIsNotSpared()
    {
        join();
        chat(u"/gamemode creative"_s);
        chat(u"/gamerule mobSpawning false"_s);
        const QcBlockPos centre = m_feet.offset(0, 30, 0);
        loadAround(centre, 2);
        const quint32 dragonId = m_server->mobs().spawn(*m_content->mobKind(dragonName), {centre.x + 0.5, static_cast<double>(centre.y), centre.z + 0.5}, m_server->entities().newId());
        const auto fill = [&] {
            for (int dx = -12; dx <= 12; ++dx) {
                for (int dz = -12; dz <= 12; ++dz) {
                    for (int dy = -2; dy <= 10; ++dy) {
                        QVERIFY(m_server->world().setBlock(centre.offset(dx, dy, dz), id((dx + dz) % 2 == 0 ? "qtcraft:stone" : "qtcraft:end_stone")));
                    }
                }
            }
        };
        const auto count = [&](const char *name) {
            int found = 0;
            for (int dx = -12; dx <= 12; ++dx) {
                for (int dz = -12; dz <= 12; ++dz) {
                    for (int dy = -2; dy <= 10; ++dy) {
                        found += m_server->world().blockAt(centre.offset(dx, dy, dz)) == id(name) ? 1 : 0;
                    }
                }
            }
            return found;
        };

        chat(u"/gamerule mobGriefing false"_s);
        fill();
        const int stone = count("qtcraft:stone");
        const int endStone = count("qtcraft:end_stone");
        ticks(1);
        QVERIFY(m_server->mobs().find(dragonId));
        QCOMPARE(count("qtcraft:stone"), stone);

        chat(u"/gamerule mobGriefing true"_s);
        ticks(1);
        QVERIFY(count("qtcraft:stone") < stone - 20);
        QCOMPARE(count("qtcraft:end_stone"), endStone);
    }

    // The exit portal leads to the soul anchor without taking its charge once the credits end, and
    // shows them the first time only.
    void theWayHomeLeadsToTheAnchorWithTheCredits()
    {
        join();
        floor(dimension(netherName).world(), netherFeet, "qtcraft:netherrack");
        const QcBlockPos anchor = netherFeet.offset(2, 0, 0);
        QVERIFY(dimension(netherName).world().setBlock(anchor, id("qtcraft:soul_anchor_2")));
        player().anchor = QcRespawnAnchor{netherName, anchor};
        QVERIFY(!player().seenCredits);

        for (int trip = 1; trip <= 2; ++trip) {
            goToEnd();
            QVERIFY(end().world().setBlock(endFeet.offset(2, -1, 0), id("qtcraft:end_portal")));
            chat(u"/tp %1 %2 %3"_s.arg(endFeet.x + 2.5).arg(endFeet.y - 1).arg(endFeet.z + 0.5));
            idle(3);
            // He waits in the End until his client answers the credits.
            QCOMPARE(m_client->dimensions.last(), endName);
            QCOMPARE(m_client->credits + m_client->quietCredits, trip);
            QVERIFY(player().inCredits);
            send(QcMsg::Respawn{});
            idle(2);
            QVERIFY(!player().inCredits);
            QCOMPARE(m_client->dimensions.last(), netherName);
            QVERIFY2((m_client->motion.position - QcVec3{anchor.x + 0.5, static_cast<double>(anchor.y), anchor.z + 0.5}).length() < 3.0, qPrintable(u"trip %1"_s.arg(trip)));
            QCOMPARE(dimension(netherName).world().blockAt(anchor), id("qtcraft:soul_anchor_2"));
            QCOMPARE(m_client->credits, 1);
            QCOMPARE(m_client->quietCredits, trip - 1);
            QVERIFY(player().seenCredits);
        }
    }
};

QTEST_GUILESS_MAIN(TestEndFight)
#include "test_end_fight.moc"
