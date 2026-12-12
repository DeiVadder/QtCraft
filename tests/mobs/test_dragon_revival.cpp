// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mobs/QcEndFightFixture.h"
#include "server/bosses/QcDragonFight.h"
#include "server/bosses/QcServerDragonRevival.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>

#include <algorithm>

using namespace Qt::StringLiterals;

// Calling the shade dragon back (stage 91.2, decision E-1380; the role model's respawn of the
// ender dragon): four shade crystals on the edges of the exit portal of a won fight close it,
// rebuild the pillars one by one with fresh crystals on them and bring a new dragon, which gives
// 500 experience and no egg. The stage is saved and goes on after a reload; a crystal on the
// portal that breaks stops it and opens the portal again. Ticks are stepped by hand.
class TestDragonRevival : public QcEndFightFixture
{
    Q_OBJECT

private:
    inline static const QString crystalName = u"qtcraft:shade_crystal"_s;

    // Gives the raw client `count` shade crystals in the hand.
    void holdCrystals(int count)
    {
        chat(u"/give shade_crystal %1"_s.arg(count));
        ticks(1);
        const int slot = slotOf(item("qtcraft:shade_crystal"));
        QVERIFY(slot >= 0 && slot < QcInventory::hotbarSize);
        send(QcMsg::SelectHotbarSlot{slot});
        ticks(1);
    }

    // The rim block below the revival cell `cell`: one further out from the column.
    static QcBlockPos rimBelow(QcBlockPos cell)
    {
        const auto sign = [](int value) { return (value > 0) - (value < 0); };
        return {cell.x + sign(cell.x), cell.y - 1, cell.z + sign(cell.z)};
    }

    // Into the End, the dragon killed, its egg taken away; the player stands on the column.
    void winTheFight()
    {
        goToEnd();
        QVERIFY(killAndWait(stillDragon()) > 0);
        QVERIFY(end().fight().state().beaten);
        const QcBossArena won = arena();
        QVERIFY(end().world().setBlock(won.egg, qcAirBlockId));
        const QcBlockPos top = won.egg;
        chat(u"/tp %1 %2 %3 in %4"_s.arg(top.x + 0.5).arg(top.y).arg(top.z + 0.5).arg(endName));
        idle(2);
    }

    // Sets a crystal on the rim at the arena's revival cells from `first` on.
    void placeOnThePortal(qsizetype first = 0)
    {
        holdCrystals(4);
        const qsizetype standing = inEnd(crystalName).size();
        const QList<QcBlockPos> cells = arena().revivalCells.sliced(first);
        for (const QcBlockPos &cell : cells) {
            const QcBlockPos rim = rimBelow(cell);
            QCOMPARE(end().world().blockAt(rim), id("qtcraft:bedrock"));
            const qsizetype before = inEnd(crystalName).size();
            send(QcMsg::UseItem{rim, QcBlockFace::Up});
            ticks(1);
            QVERIFY2(inEnd(crystalName).size() == before + 1, qPrintable(u"rim %1 %2 %3, player %4 %5 %6"_s.arg(rim.x).arg(rim.y).arg(rim.z).arg(player().motion.position.x).arg(player().motion.position.y).arg(player().motion.position.z)));
        }
        QCOMPARE(inEnd(crystalName).size(), standing + arena().revivalCells.size() - first);
    }

    // The stage of the revival under way; none for none.
    std::optional<QcRevivalStage> stage()
    {
        const std::optional<QcDragonFight::Revival> &revival = end().fight().state().revival;
        return revival ? std::optional{revival->stage} : std::nullopt;
    }

    // Whether the world holds each of `blocks`.
    bool holds(const QList<QcPlacedBlock> &blocks)
    {
        return std::ranges::all_of(blocks, [this](QcPlacedBlock block) { return end().world().blockAt(block.pos) == block.block; });
    }

    // Whether each of the four crystals of the revival under way beams to `target`.
    bool beamsTo(QcBlockPos target)
    {
        const std::optional<QcDragonFight::Revival> &revival = end().fight().state().revival;
        return revival && std::ranges::all_of(inEnd(crystalName), [&revival, target](const QcCreature *mob) {
                   return !revival->crystals.contains(mob->uid) || mob->beamTarget == target;
               });
    }

    // Steps ticks while a revival is under way, at most `limit`; returns how many it took.
    int runRevival(int limit)
    {
        int ran = 0;
        for (; ran < limit && end().fight().state().revival; ++ran) {
            ticks(1);
        }
        return ran;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // The fight's file keeps a revival under way, with its crystals; one in a fight that is not
    // won, or with an unknown stage, is not taken.
    void theRevivalIsSaved()
    {
        QcDragonFight fight;
        fight.begin();
        fight.beat();
        QCOMPARE(fight.openGateway(), 1);
        QCOMPARE(fight.openGateway(), 2);
        fight.beginRevival({11, 12, 13, 14});
        fight.advanceRevival(QcRevivalStage::SummoningPillars, 57);
        fight.addPillarCrystal(21);
        const QcResult<QcDragonFight::State> read = QcDragonFight::fromBytes(fight.bytes());
        QVERIFY(read);
        QCOMPARE(*read, fight.state());
        QCOMPARE(read->gateways, 2);
        QCOMPARE(read->revival->stage, QcRevivalStage::SummoningPillars);
        QCOMPARE(read->revival->ticks, 57);
        QCOMPARE(read->revival->crystals, (QList<quint64>{11, 12, 13, 14}));
        QCOMPARE(read->revival->pillarCrystals, QList<quint64>{21});

        const QJsonObject file = QJsonDocument::fromJson(fight.bytes()).object();
        QJsonObject unknown = file;
        QJsonObject later = file[u"revival"_s].toObject();
        later[u"stage"_s] = u"later"_s;
        unknown[u"revival"_s] = later;
        QVERIFY(!QcDragonFight::fromBytes(QJsonDocument(unknown).toJson()));
        QJsonObject unbeaten = file;
        unbeaten[u"beaten"_s] = false;
        const QcResult<QcDragonFight::State> lost = QcDragonFight::fromBytes(QJsonDocument(unbeaten).toJson());
        QVERIFY(lost);
        QVERIFY(!lost->revival);

        fight.endRevival(true);
        QVERIFY(!fight.state().revival);
        QVERIFY(!fight.state().beaten);
        QVERIFY(fight.state().everBeaten);
    }

    // Crystals go only onto obsidian and bedrock, with room above; in the End without a won fight
    // nothing starts.
    void crystalsGoOnObsidianOrBedrock()
    {
        join();
        chat(u"/gamemode creative"_s);
        holdCrystals(3);
        const QcBlockPos stone = m_feet.offset(2, -1, 0);
        const QcBlockPos obsidian = m_feet.offset(-2, -1, 0);
        const QcBlockPos covered = m_feet.offset(0, -1, 2);
        QVERIFY(m_server->world().setBlock(stone, id("qtcraft:stone")));
        QVERIFY(m_server->world().setBlock(obsidian, id("qtcraft:obsidian")));
        QVERIFY(m_server->world().setBlock(covered, id("qtcraft:bedrock")));
        QVERIFY(m_server->world().setBlock(covered.offset(0, 1, 0), id("qtcraft:stone")));
        const auto crystals = [this] {
            return std::ranges::count_if(m_server->mobs().mobs(), [this](const QcCreature &mob) { return m_content->mobs()[mob.type].name == crystalName; });
        };
        send(QcMsg::UseItem{stone, QcBlockFace::Up});
        send(QcMsg::UseItem{covered, QcBlockFace::Up});
        ticks(2);
        QCOMPARE(crystals(), 0);
        send(QcMsg::UseItem{obsidian, QcBlockFace::Up});
        ticks(2);
        QCOMPARE(crystals(), 1);
        const QcCreature &placed = *std::ranges::find_if(m_server->mobs().mobs(), [this](const QcCreature &mob) { return m_content->mobs()[mob.type].name == crystalName; });
        QCOMPARE(placed.motion.position, (QcVec3{obsidian.x + 0.5, obsidian.y + 1.0, obsidian.z + 0.5}));
        // The room above is taken now.
        send(QcMsg::UseItem{obsidian, QcBlockFace::Up});
        ticks(2);
        QCOMPARE(crystals(), 1);

        // Survival mode takes one from the hand.
        chat(u"/gamemode survival"_s);
        holdCrystals(2);
        const int before = player().inventory.slot(player().inventory.selectedHotbarSlot()).count;
        QVERIFY(m_server->world().setBlock(m_feet.offset(-2, -1, -2), id("qtcraft:bedrock")));
        send(QcMsg::UseItem{m_feet.offset(-2, -1, -2), QcBlockFace::Up});
        ticks(2);
        QCOMPARE(crystals(), 2);
        QCOMPARE(player().inventory.slot(player().inventory.selectedHotbarSlot()).count, before - 1);
    }

    // Four crystals on the portal: it closes, the pillars come back one by one with crystals
    // that nothing hurts meanwhile, and after the stages a new dragon flies; the four are gone.
    // Saved in the middle, the revival goes on after the reload. The new dragon gives 500 and
    // no egg, and opens the next gateway.
    void theDragonComesBack()
    {
        QTemporaryDir dir;
        QcServerConfig config;
        config.worldDirectory = dir.path();
        join(config);
        winTheFight();
        const QcBossArena won = arena();
        QCOMPARE(end().fight().state().gateways, 1);
        // A broken pillar: its top gone with its crystal.
        const QList<QcPlacedBlock> pillar = end().world().generator().bossPillar(0);
        QVERIFY(!pillar.isEmpty());
        const QcBlockPos pillarTop = won.crystals.constFirst().offset(0, -1, 0);
        QVERIFY(end().world().setBlock(pillarTop, qcAirBlockId));
        const QList<const QcCreature *> crystals = inEnd(crystalName);
        for (const QcCreature *mob : crystals) {
            if ((mob->motion.position - QcVec3{pillarTop.x + 0.5, pillarTop.y + 1.0, pillarTop.z + 0.5}).length() < 1.0) {
                end().entities().creatures().remove(mob->id);
                break;
            }
        }
        placeOnThePortal();
        ticks(1);
        QCOMPARE(stage(), QcRevivalStage::PreparingPillars);
        QVERIFY(holds(won.closedPortal));
        QVERIFY(beamsTo(QcServerDragonRevival::beamMiddle));
        ticks(QcServerDragonRevival::preparingTicks + 1);
        QCOMPARE(stage(), QcRevivalStage::SummoningPillars);
        QVERIFY(beamsTo(won.crystals.constFirst()));
        ticks(QcServerDragonRevival::pillarTicks);
        QVERIFY(holds(pillar));
        const std::optional<QcDragonFight::Revival> saved = end().fight().state().revival;
        QVERIFY(saved && !saved->pillarCrystals.isEmpty());
        const auto &mobs = end().entities().creatures().mobs();
        const auto shielded = std::ranges::find(mobs, saved->pillarCrystals.constFirst(), &QcCreature::uid);
        QVERIFY(shielded != mobs.end() && shielded->invulnerable);
        QCOMPARE(shielded->beamTarget, std::optional{QcServerDragonRevival::beamMiddle});
        // The client hears of the beams with the crystals' spawns.
        QVERIFY(std::ranges::any_of(m_client->spawns, [](const QcMsg::EntitySpawn &spawn) { return spawn.beamTarget == QcServerDragonRevival::beamMiddle; }));

        QVERIFY(m_server->save());
        m_client.reset();
        m_server.reset();
        join(config);
        QVERIFY(end().fight().state().revival);
        QCOMPARE(end().fight().state().revival->stage, QcRevivalStage::SummoningPillars);
        QCOMPARE(end().fight().state().revival->crystals, saved->crystals);
        QVERIFY(end().fight().state().revival->ticks >= saved->ticks);
        QVERIFY(waitForArena());

        const int ran = runRevival(2000);
        QVERIFY2(!end().fight().state().revival, qPrintable(u"%1 ticks"_s.arg(ran)));
        QVERIFY(!end().fight().state().beaten);
        QVERIFY(end().fight().state().everBeaten);
        QCOMPARE(inEnd(dragonName).size(), 1);
        QCOMPARE(inEnd(crystalName).size(), won.crystals.size());
        QVERIFY(std::ranges::none_of(inEnd(crystalName), [](const QcCreature *mob) { return mob->beamTarget.has_value() || mob->invulnerable; }));
        QVERIFY(holds(won.closedPortal));
        const QcAdvancementDefinition *summoned = m_content->advancements().find(u"qtcraft:respawn_dragon"_s);
        QVERIFY(summoned && player().advancements.progress.isDone(*summoned));

        QCOMPARE(killAndWait(stillDragon()), 500);
        QCOMPARE(end().world().blockAt(won.egg), qcAirBlockId);
        QVERIFY(holds(won.openPortal));
        QCOMPARE(end().fight().state().gateways, 2);
        QCOMPARE(end().world().blockAt(won.gateways[1]), id("qtcraft:end_gateway"));
    }

    // Crystals summoned by the command onto the four cells call the dragon back like placed ones
    // (decision E-1380): the player faces north (yaw 0), so each comes 3 m ahead of him.
    void summonedCrystalsCallItBack()
    {
        join();
        winTheFight();
        const qsizetype before = inEnd(crystalName).size();
        const QList<QcBlockPos> cells = arena().revivalCells;
        for (const QcBlockPos &cell : cells) {
            chat(u"/tp %1 %2 %3 in %4"_s.arg(cell.x + 0.5).arg(cell.y - 0.5).arg(cell.z + 3.5).arg(endName));
            chat(u"/summon shade_crystal"_s);
            ticks(1);
        }
        QCOMPARE(inEnd(crystalName).size(), before + arena().revivalCells.size());
        ticks(2);
        QVERIFY(stage().has_value());
        QVERIFY(holds(arena().closedPortal));
    }

    // A crystal on the portal that is gone ends the revival: the portal opens again and the
    // pillar crystals can be hurt. Without all four nothing starts.
    void aLostCrystalStopsTheRevival()
    {
        join();
        winTheFight();
        const QcBossArena won = arena();
        holdCrystals(3);
        const QList<QcBlockPos> cells = won.revivalCells.first(3);
        for (const QcBlockPos &cell : cells) {
            send(QcMsg::UseItem{rimBelow(cell), QcBlockFace::Up});
            ticks(1);
        }
        ticks(3);
        QVERIFY(!end().fight().state().revival);
        placeOnThePortal(3);
        ticks(QcServerDragonRevival::preparingTicks + QcServerDragonRevival::pillarTicks + 3);
        QCOMPARE(stage(), QcRevivalStage::SummoningPillars);
        const quint64 lost = end().fight().state().revival->crystals.constFirst();
        const QList<quint64> pillarCrystals = end().fight().state().revival->pillarCrystals;
        const auto &mobs = end().entities().creatures().mobs();
        end().entities().creatures().remove(std::ranges::find(mobs, lost, &QcCreature::uid)->id);
        ticks(1);
        QVERIFY(!end().fight().state().revival);
        QVERIFY(end().fight().state().beaten);
        QVERIFY(holds(won.openPortal));
        for (const QcCreature &mob : end().entities().creatures().mobs()) {
            QVERIFY(!pillarCrystals.contains(mob.uid) || !mob.invulnerable);
        }
    }
};

QTEST_GUILESS_MAIN(TestDragonRevival)
#include "test_dragon_revival.moc"
