// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobHitbox.h"
#include "common/physics/QcPhysics.h"
#include "mobs/QcEndFightFixture.h"
#include "server/bosses/QcDragonBrain.h"
#include "server/bosses/QcDragonFight.h"
#include "server/storage/QcWorldStorage.h"

#include <QDir>
#include <QFile>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>

using namespace Qt::StringLiterals;

// The death of the shade dragon and what it breaks (stage 91.1b, decisions E-1262, E-1263; the
// role model's ender dragon): a dying dragon flies over the exit portal held at 1 health before
// its death runs, nothing hurts, heals or griefs it once it dies, a dragon saved while it dies
// dies on without a second reward, only the fight's own dragon wins the fight, only its head,
// neck and body break blocks (not the wings or the tail) and only those it does not spare, and
// /mob kill tells what came of the blow. Ticks are stepped by hand.
class TestEndFightDeath : public QcEndFightFixture
{
    Q_OBJECT

private:
    // The cells of the blocks `box` reaches.
    static QSet<QcBlockPos> cellsOf(const QcAabb &box)
    {
        QSet<QcBlockPos> cells;
        const QcBlockPos low = QcPhysics::blockContaining(box.min);
        const QcBlockPos high = QcPhysics::blockContaining(box.max);
        for (int x = low.x; x <= high.x; ++x) {
            for (int y = low.y; y <= high.y; ++y) {
                for (int z = low.z; z <= high.z; ++z) {
                    cells.insert({x, y, z});
                }
            }
        }
        return cells;
    }

    // The cells the parts of `mob` reach that break blocks (`breaking`) or the others.
    QSet<QcBlockPos> partCells(const QcCreature &mob, bool breaking) const
    {
        const QList<QcMobHitbox> &parts = dragonKind().hitboxes;
        const QList<QcAabb> boxes = QcMobHitboxes::boxes(parts, mob.motion.position, mob.yaw);
        QSet<QcBlockPos> cells;
        for (qsizetype i = 0; i < boxes.size(); ++i) {
            if (parts[i].breaks == breaking) {
                cells.unite(cellsOf(boxes[i]));
            }
        }
        return cells;
    }

    // A dragon facing north in the overworld 30 blocks over the player, its chunks loaded, perched
    // (it does not fly away).
    QcCreature &dragonOverhead()
    {
        const QcBlockPos centre = m_feet.offset(0, 30, 0);
        loadAround(centre, 2);
        const quint32 dragonId = m_server->mobs().spawn(*m_content->mobKind(dragonName), {centre.x + 0.5, static_cast<double>(centre.y), centre.z + 0.5}, m_server->entities().newId());
        QcCreature &mob = *m_server->mobs().find(dragonId);
        mob.yaw = 0.0f;
        mob.dragon->enter(QcDragonPhase::Scanning);
        return mob;
    }

    // Fills every cell the parts of `mob` reach with stone, but `others` in the cells of its
    // breaking parts by turns.
    void fillAround(const QcCreature &mob, const char *others)
    {
        int turn = 0;
        const QSet<QcBlockPos> cells = partCells(mob, true) + partCells(mob, false);
        for (const QcBlockPos &cell : cells) {
            QVERIFY(m_server->world().setBlock(cell, id(++turn % 3 == 0 ? others : "qtcraft:stone")));
        }
    }

    // How many of `cells` hold the block `name`.
    int count(const QSet<QcBlockPos> &cells, const char *name)
    {
        return static_cast<int>(std::ranges::count_if(cells, [&](QcBlockPos cell) { return m_server->world().blockAt(cell) == id(name); }));
    }

    void survivalWithGriefing(bool griefing)
    {
        chat(u"/gamerule mobSpawning false"_s);
        chat(u"/gamerule mobGriefing %1"_s.arg(griefing ? u"true"_s : u"false"_s));
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // A blow that kills it holds it at 1 health while it flies over the exit portal; within
    // deathNear of it its death runs, and the fight's own dragon wins the fight.
    void aDyingDragonFliesOverThePortalFirst()
    {
        join();
        goToEnd();
        const quint32 dragonId = inEnd(dragonName).constFirst()->id;
        QCOMPARE(end().fight().state().dragon, inEnd(dragonName).constFirst()->uid);
        chat(u"/mob %1 kill"_s.arg(dragonId));
        QcCreature *mob = end().entities().creatures().find(dragonId);
        QVERIFY(mob && mob->dragon->dying());
        QCOMPARE(mob->health, 1.0);
        QVERIFY(!mob->deathRuns());
        // Nothing hurts it on its way.
        m_client->chatLines.clear();
        chat(u"/mob %1 kill"_s.arg(dragonId));
        QVERIFY2(m_client->chatLines.constLast().contains(u"dying"_s), qPrintable(m_client->chatLines.constLast()));
        QCOMPARE(mob->wouldTake(50.0), QcHurtWindow::Take::Ignored);

        int ticksToDeath = 0;
        for (; ticksToDeath < 2000 && !mob->deathRuns(); ++ticksToDeath) {
            QCOMPARE(mob->health, 1.0);
            ticks(1);
            mob = end().entities().creatures().find(dragonId);
            QVERIFY(mob);
        }
        QVERIFY2(mob->deathRuns(), qPrintable(u"%1 ticks"_s.arg(ticksToDeath)));
        QVERIFY(ticksToDeath > 20);
        QVERIFY((mob->dragon->perch - mob->motion.position).length() < QcDragonBrain::deathNear + 2.0);
        ticks(QcServerDragonFight::deathTicks(dragonKind()) + 1);
        QVERIFY(!end().entities().creatures().find(dragonId));
        QVERIFY(end().fight().state().beaten);
    }

    // Once its death runs nothing hurts it, no crystal heals it, it bites and buffets nobody and
    // breaks nothing; a perched dragon dies in place at once.
    void aDyingDragonIsLeftAlone()
    {
        join();
        survivalWithGriefing(false);
        const quint32 dragonId = dragonOverhead().id;
        const QcVec3 at{m_feet.x + 0.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        // Spawning moves the creatures in memory: the dragon is looked up again after it. The
        // crystal stands clear of the stone below, which would hurt it and set it off.
        const quint32 crystal = m_server->mobs().spawn(*m_content->mobKind(dragon().crystals), at + QcVec3{14.0, 0.0, 0.0}, m_server->entities().newId());
        QcCreature &mob = *m_server->mobs().find(dragonId);
        mob.motion.position = at;
        mob.dragon->crystal = crystal;
        chat(u"/mob %1 kill"_s.arg(dragonId));
        const QcCreature *dying = m_server->mobs().find(dragonId);
        QVERIFY(dying && dying->deathRuns());
        const double health = player().health;

        survivalWithGriefing(true);
        const QSet<QcBlockPos> body = partCells(*dying, true);
        for (const QcBlockPos &cell : body) {
            if (cell.y > m_feet.y + 1) {
                QVERIFY(m_server->world().setBlock(cell, id("qtcraft:stone")));
            }
        }
        const int stone = count(body, "qtcraft:stone");
        chat(u"/mob %1 kill"_s.arg(dragonId));
        ticks(10);
        dying = m_server->mobs().find(dragonId);
        QVERIFY(dying);
        QCOMPARE(dying->health, 0.0);
        QCOMPARE(dying->wouldTake(100.0), QcHurtWindow::Take::Ignored);
        QCOMPARE(count(body, "qtcraft:stone"), stone);
        QCOMPARE(player().health, health);
    }

    // A dragon saved while its death runs dies on after a reload, and its experience comes once.
    void aDragonSavedWhileDyingDiesOn()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        const quint32 first = stillDragon();
        chat(u"/mob %1 kill"_s.arg(first));
        ticks(60);
        // The player waits above it, so its chunks load again with him.
        const QcVec3 above = end().entities().creatures().find(first)->motion.position + QcVec3{0.0, 20.0, 0.0};
        chat(u"/tp %1 %2 %3"_s.arg(above.x).arg(above.y).arg(above.z));
        QVERIFY(m_server->save());
        m_client.reset();
        m_server.reset();

        join(config);
        ticks(2);
        const QList<const QcCreature *> dragons = inEnd(dragonName);
        QCOMPARE(dragons.size(), 1);
        QVERIFY(dragons.constFirst()->deathRuns());
        QVERIFY(dragons.constFirst()->dragon->phaseTicks >= 60);
        QCOMPARE(dragons.constFirst()->uid, end().fight().state().dragon);
        ticks(QcServerDragonFight::deathTicks(dragonKind()));
        QCOMPARE(inEnd(dragonName).size(), 0);
        QCOMPARE(end().entities().orbs().totalPoints(), 12000);
        QVERIFY(end().fight().state().beaten);
    }

    // The fight keeps the persistent id of its dragon; one that went unseen for long is replaced by
    // another of its kind, or a new one.
    void theFightFindsItsDragonAgain()
    {
        join();
        goToEnd();
        const quint64 own = end().fight().state().dragon;
        QVERIFY(own != 0);
        end().entities().creatures().remove(inEnd(dragonName).constFirst()->id);
        ticks(QcDragonFight::unseenTicks - 5);
        QCOMPARE(inEnd(dragonName).size(), 0);
        ticks(10);
        QCOMPARE(inEnd(dragonName).size(), 1);
        QVERIFY(end().fight().state().dragon != own);
        QCOMPARE(end().fight().state().dragon, inEnd(dragonName).constFirst()->uid);
    }

    // While a player is in the End its arena stays loaded, far as he may be from it: the fight's
    // dragon is seen there and no second one comes (the role model's arena tickets).
    void aFarPlayerKeepsTheArenaAndItsDragon()
    {
        join();
        goToEnd();
        const quint64 own = end().fight().state().dragon;
        stillDragon();
        ticks(QcDragonFight::unseenTicks + 20);
        QVERIFY(arenaLoaded());
        QCOMPARE(inEnd(dragonName).size(), 1);
        QCOMPARE(end().fight().state().dragon, own);
    }

    // A world whose fight.json went missing or is damaged starts or searches only once the arena
    // is loaded: the saved dragon is adopted and the crystals stay the ones there were.
    void aLostFightFileFindsTheSavedCreatures_data()
    {
        QTest::addColumn<QByteArray>("file");
        QTest::newRow("missing") << QByteArray();
        QTest::newRow("damaged") << QByteArray("{ broken");
    }

    void aLostFightFileFindsTheSavedCreatures()
    {
        QFETCH(QByteArray, file);
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        goToEnd();
        const quint64 own = inEnd(dragonName).constFirst()->uid;
        const qsizetype crystals = inEnd(dragon().crystals).size();
        QVERIFY(m_server->save());
        const QString fightFile = QDir(QcWorldStorage::dimensionDirectory(dir.path(), end().definition())).filePath(QString::fromLatin1(QcDragonFight::fileName));
        m_client.reset();
        m_server.reset();
        QVERIFY(QFile::remove(fightFile));
        if (!file.isEmpty()) {
            QFile damaged(fightFile);
            QVERIFY(damaged.open(QIODevice::WriteOnly));
            damaged.write(file);
        }

        join(config);
        QVERIFY(waitForArena());
        ticks(5);
        QCOMPARE(inEnd(dragonName).size(), 1);
        QCOMPARE(inEnd(dragonName).constFirst()->uid, own);
        QCOMPARE(end().fight().state().dragon, own);
        QCOMPARE(inEnd(dragon().crystals).size(), crystals);
    }

    // Under mobGriefing the head, neck and body remove every block they reach but the spared ones,
    // the wings and the tail none; without the rule, confined or without a mind it breaks nothing.
    void onlyHeadNeckAndBodyBreakBlocks()
    {
        join();
        survivalWithGriefing(false);
        QcCreature &mob = dragonOverhead();
        const quint32 dragonId = mob.id;
        const QSet<QcBlockPos> breaking = partCells(mob, true);
        const QSet<QcBlockPos> others = partCells(mob, false) - breaking;
        QVERIFY(others.size() > 20);
        fillAround(mob, "qtcraft:end_stone");
        // Fire on stone the body does not reach stays too (the role model's transparent blocks).
        QList<QcBlockPos> fires;
        for (const QcBlockPos &cell : breaking) {
            if (!breaking.contains(cell.offset(0, -1, 0)) && fires.size() < 3) {
                QVERIFY(m_server->world().setBlock(cell.offset(0, -1, 0), id("qtcraft:stone")));
                QVERIFY(m_server->world().setBlock(cell, id("qtcraft:fire")));
                fires.append(cell);
            }
        }
        QVERIFY(!fires.isEmpty());
        const int stone = count(breaking, "qtcraft:stone");
        const int endStone = count(breaking, "qtcraft:end_stone");
        const int otherStone = count(others, "qtcraft:stone");
        ticks(1);
        QCOMPARE(count(breaking, "qtcraft:stone"), stone);

        // Confined or without a mind it breaks nothing either.
        survivalWithGriefing(true);
        m_server->mobs().find(dragonId)->confined = true;
        ticks(1);
        QCOMPARE(count(breaking, "qtcraft:stone"), stone);
        m_server->mobs().find(dragonId)->confined = false;
        chat(u"/mob %1 noai on"_s.arg(dragonId));
        QCOMPARE(count(breaking, "qtcraft:stone"), stone);
        chat(u"/mob %1 noai off"_s.arg(dragonId));
        ticks(1);
        QCOMPARE(count(breaking, "qtcraft:stone"), 0);
        QCOMPARE(count(breaking, "qtcraft:end_stone"), endStone);
        QCOMPARE(count(others, "qtcraft:stone"), otherStone);
        for (const QcBlockPos &fire : std::as_const(fires)) {
            QCOMPARE(m_server->world().blockAt(fire), id("qtcraft:fire"));
        }
        QVERIFY(!m_client->explosions.isEmpty());
    }

    // /mob kill tells what came of the blow, for a creature by id and by its kind.
    void killTellsWhatCameOfIt()
    {
        join();
        survivalWithGriefing(false);
        const QcVec3 at{m_feet.x + 2.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        const quint32 cow = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:cow"_s), at, m_server->entities().newId());
        m_client->chatLines.clear();
        chat(u"/mob %1 kill"_s.arg(cow));
        QVERIFY(!m_server->mobs().find(cow));
        QVERIFY2(m_client->chatLines.constLast().contains(u"was killed"_s), qPrintable(m_client->chatLines.constLast()));

        const quint32 pig = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:pig"_s), at, m_server->entities().newId());
        chat(u"/mob pig kill"_s);
        QVERIFY(!m_server->mobs().find(pig));
        chat(u"/mob nosuchkind kill"_s);
        QVERIFY2(m_client->chatLines.constLast().contains(u"No creature"_s), qPrintable(m_client->chatLines.constLast()));
    }
};

QTEST_GUILESS_MAIN(TestEndFightDeath)
#include "test_end_fight_death.moc"
