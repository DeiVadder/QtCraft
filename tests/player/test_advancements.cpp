// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/protocol/QcChatText.h"
#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestUtil.h"
#include "server/advancements/QcAdvancementMatch.h"
#include "server/dimensions/QcServerDimension.h"
#include "server/storage/QcPlayerRecords.h"
#include "server/storage/QcPlayerStorage.h"
#include "server/storage/QcSaveFile.h"
#include "worldgen/nether/QcNetherGenerator.h"

#include <QScopeGuard>
#include <QTemporaryDir>

#include <atomic>

using namespace Qt::StringLiterals;

// The adventure guide on the server (decision E-923): the triggers the gameplay reports, the
// location checks, the messages to the client (snapshot after joining, deltas with the toast),
// /advancement, the player file with advancements the content does not know, and the cost per tick.
// Ticks are stepped by hand.
class TestAdvancements : public QcServerTestFixture
{
    Q_OBJECT

private:
    QcServerClient &player() { return *m_server->entities().clients().front(); }

    bool done(const char *name)
    {
        const QcAdvancementDefinition *definition = m_content->advancements().find(QString::fromLatin1(name));
        return definition && player().advancements.progress.isDone(*definition);
    }

    // A second player on the server, playing.
    std::unique_ptr<RawClient> joinOther()
    {
        auto [serverEnd, clientEnd] = QcInProcessTransport::createPair();
        m_server->addClient(std::move(serverEnd), m_origin);
        auto other = std::make_unique<RawClient>(std::move(clientEnd));
        other->hello(u"Other"_s);
        QcTestUtil::pump();
        ticks(2);
        return other;
    }

    // The entries the client got after the snapshot, in order.
    QList<QcMsg::AdvancementProgress::Entry> deltas() const
    {
        QList<QcMsg::AdvancementProgress::Entry> entries;
        for (const QcMsg::AdvancementProgress &message : std::as_const(m_client->advancements)) {
            if (!message.reset) {
                entries.append(message.entries);
            }
        }
        return entries;
    }

    bool announced(const QString &name) const
    {
        const QList<QcMsg::AdvancementProgress::Entry> entries = deltas();
        return std::ranges::any_of(entries, [&name](const auto &entry) { return entry.advancement == name && entry.announce && entry.done; });
    }

    void hold(const char *name)
    {
        chat(u"/give %1"_s.arg(QString::fromLatin1(name)));
        send(QcMsg::SelectHotbarSlot{slotOf(item(name))});
    }

    void trigger(const QcAdvancementEvent &event) { m_server->systems().advancements.trigger(player(), event); }

    static constexpr int firstBottle = QcMsg::MoveInventoryItem::machineOutputSlot;

    quint64 brewedEvents() const { return m_server->systems().advancements.events(QcAdvancementTrigger::PotionBrewed); }

    // Puts `block` at `pos` and tells the circuits, as a placement would (hoppers).
    void place(QcBlockPos pos, QcBlockId block)
    {
        const QcBlockId before = m_server->world().blockAt(pos).value_or(qcAirBlockId);
        QVERIFY(m_server->world().setBlock(pos, block));
        m_server->circuitState().noteChange(m_server->world(), pos, before, block);
    }

    // A brewing stand next to the player, open on its screen.
    QcBlockPos openStand()
    {
        const QcBlockPos stand = m_feet.offset(2, 0, 0);
        place(stand, id("qtcraft:brewing_stand"));
        [[maybe_unused]] const bool made = ensureEntity(stand);
        send(QcMsg::UseItem{stand, QcBlockFace::West});
        ticks(1);
        return stand;
    }

    // Three potions of healing in the bottle slots of the stand at `pos`.
    void fillBottles(QcBlockPos pos)
    {
        QList<QcItemStack> &stacks = m_server->blockEntities().machine(pos)->stacks;
        for (int slot = QcBrewerDefinition::firstBottleSlot; slot < QcBrewerDefinition::firstBottleSlot + 3; ++slot) {
            stacks[slot] = QcItemStack{item("qtcraft:healing_potion"), 1, 0};
        }
        ticks(1);
    }

    quint32 spawnMob(const char *kind, int dx, int dz)
    {
        const QcVec3 at{m_feet.x + dx + 0.5, static_cast<double>(m_feet.y), m_feet.z + dz + 0.5};
        return m_server->mobs().spawn(*m_content->mobKind(QString::fromLatin1(kind)), at, m_server->entities().newId(), false, true);
    }

    // A world whose every block lies in a fortress, known only once the server had the
    // structures planned (QcServerWorld::planStructureSitesInBackground) after the test allowed
    // planning.
    class LatePlans : public QcTestTerrainGenerator
    {
    public:
        using QcTestTerrainGenerator::QcTestTerrainGenerator;

        QcStructureSites structureSitesNear(QcBlockPos from, int reach) const override
        {
            ++m_asked;
            m_planned = m_planned || m_allowed;
            return QcTestTerrainGenerator::structureSitesNear(from, reach);
        }
        std::optional<QString> structureAt(QcBlockPos at) const override
        {
            Q_UNUSED(at);
            return planned() ? std::optional(u"fortress"_s) : std::nullopt;
        }
        bool planned() const { return m_planned; }
        int asked() const { return m_asked; }
        void allow() const { m_allowed = true; }

    private:
        mutable std::atomic<bool> m_planned = false;
        mutable std::atomic<bool> m_allowed = false;
        mutable std::atomic<int> m_asked = 0;
    };

    // The base content with advancements for uses on creatures: a bone, wheat and a gold ingot.
    static std::shared_ptr<const QcContentRegistry> contentWithUses()
    {
        auto content = std::make_shared<QcContentRegistry>(*QcTestUtil::loadContent());
        for (const char *item : {"bone", "wheat", "gold_ingot"}) {
            QcAdvancementDefinition use;
            use.name = u"test:%1_on_creature"_s.arg(QString::fromLatin1(item));
            use.icon = u"qtcraft:stick"_s;
            QcAdvancementCriterion criterion{u"use"_s, QcAdvancementTrigger::ItemUsedOnEntity, {}};
            criterion.conditions.item = u"qtcraft:"_s + QString::fromLatin1(item);
            use.criteria = {criterion};
            use.requirements = {{u"use"_s}};
            content->advancements().add(use);
        }
        return content;
    }

private slots:
    void init() { join(); }

    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void joiningSendsTheWholeProgressOnce()
    {
        QVERIFY(!m_client->advancements.isEmpty());
        QVERIFY(m_client->advancements.constFirst().reset);
        QVERIFY(m_client->advancements.constFirst().entries.isEmpty());
        ticks(5);
        QCOMPARE(std::ranges::count_if(m_client->advancements, [](const auto &message) { return message.reset; }), 1);
    }

    void obtainingAnItemReachesTheRootWithAToast()
    {
        QVERIFY(!done("qtcraft:adventure"));
        chat(u"/give oak_log"_s);
        ticks(1);
        QVERIFY(done("qtcraft:adventure"));
        QVERIFY(announced(u"qtcraft:adventure"_s));
        // Another log changes nothing more.
        const qsizetype before = deltas().size();
        chat(u"/give birch_log"_s);
        ticks(1);
        QCOMPARE(deltas().size(), before);
    }

    void craftingCountsTheResult()
    {
        chat(u"/give oak_planks 4"_s);
        send(QcMsg::CraftRecipe{u"qtcraft:crafting_table"_s, 1});
        ticks(1);
        QVERIFY(done("qtcraft:crafting_table"));
        QVERIFY(!done("qtcraft:wooden_pickaxe"));
    }

    void placingAndBreakingBlocksCount()
    {
        hold("qtcraft:torch");
        send(QcMsg::UseItem{m_feet.offset(2, -1, 0), QcBlockFace::Up});
        QVERIFY(done("qtcraft:torch"));

        chat(u"/gamemode creative"_s);
        const QcBlockPos stone = m_feet.offset(-2, 0, 0);
        m_server->world().setBlock(stone, id("qtcraft:stone"));
        send(QcMsg::StartMining{stone});
        send(QcMsg::FinishMining{stone});
        QCOMPARE(m_server->world().blockAt(stone), std::optional<QcBlockId>(qcAirBlockId));
        QVERIFY(done("qtcraft:stone_age"));
    }

    void killingAMonsterCounts()
    {
        hold("qtcraft:diamond_sword");
        const quint32 zombie = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:zombie"_s), {m_feet.x + 1.5, static_cast<double>(m_feet.y), m_feet.z + 0.5}, 500);
        for (int blow = 0; blow < 10 && m_server->mobs().find(zombie); ++blow) {
            send(QcMsg::AttackEntity{zombie});
            ticks(20);
        }
        QVERIFY(!m_server->mobs().find(zombie));
        QVERIFY(done("qtcraft:monster_hunter"));
    }

    void ridingAMinecartCounts()
    {
        m_server->world().setBlock(m_feet.offset(2, 0, 0), id("qtcraft:rail"));
        ticks(2);
        hold("qtcraft:minecart");
        send(QcMsg::UseItem{m_feet.offset(2, 0, 0), QcBlockFace::Up});
        QCOMPARE(m_server->carts().all().size(), 1);
        send(QcMsg::UseEntity{m_server->carts().all().constFirst().id});
        QVERIFY(done("qtcraft:minecart"));
        QVERIFY(!done("qtcraft:boat"));
    }

    void levelsAndEffectsCount()
    {
        chat(u"/xp add Raw 29 levels"_s);
        ticks(1);
        QVERIFY(!done("qtcraft:level_thirty"));
        chat(u"/xp add Raw 1 levels"_s);
        ticks(1);
        QVERIFY(done("qtcraft:level_thirty"));

        // The base tree has no effect advancement: the event reaches matching like the others.
        const QcAdvancementConditions poison{.effect = u"qtcraft:poison"_s};
        QVERIFY(QcAdvancementMatch::matches(*m_content, poison, {.trigger = QcAdvancementTrigger::EffectGained, .effect = u"qtcraft:poison"_s}));
        QVERIFY(!QcAdvancementMatch::matches(*m_content, poison, {.trigger = QcAdvancementTrigger::EffectGained, .effect = u"qtcraft:hunger"_s}));
    }

    void locationIsCheckedOnlyAfterMoving()
    {
        ticks(QcServerAdvancements::locationInterval * 2);
        const quint64 checks = m_server->systems().advancements.locationChecks();
        ticks(QcServerAdvancements::locationInterval * 5);
        // Standing still costs no location checks.
        QCOMPARE(m_server->systems().advancements.locationChecks(), checks);
        QVERIFY(!done("qtcraft:deep_down"));

        chat(u"/tp Raw %1 10 %2"_s.arg(m_feet.x).arg(m_feet.z));
        ticks(QcServerAdvancements::locationInterval);
        QVERIFY(done("qtcraft:deep_down"));
        QVERIFY(!done("qtcraft:mountain_top"));
        QVERIFY(!done("qtcraft:village"));
        QVERIFY(m_server->systems().advancements.locationChecks() <= checks + 2);
    }

    void eventsMatchTheirConditions()
    {
        trigger({.trigger = QcAdvancementTrigger::ItemSmelted, .item = u"qtcraft:gold_ingot"_s});
        QVERIFY(!done("qtcraft:iron"));
        trigger({.trigger = QcAdvancementTrigger::ItemSmelted, .item = u"qtcraft:iron_ingot"_s});
        QVERIFY(done("qtcraft:iron"));
        trigger({.trigger = QcAdvancementTrigger::ItemUsedOnBlock, .item = u"qtcraft:stick"_s, .block = u"qtcraft:dirt"_s});
        QVERIFY(!done("qtcraft:farming"));
        trigger({.trigger = QcAdvancementTrigger::ItemUsedOnBlock, .item = u"qtcraft:iron_hoe"_s, .block = u"qtcraft:dirt"_s});
        QVERIFY(done("qtcraft:farming"));
        trigger({.trigger = QcAdvancementTrigger::EntityBred, .entity = u"qtcraft:cow"_s});
        trigger({.trigger = QcAdvancementTrigger::EntityTamed, .entity = u"qtcraft:wolf"_s});
        trigger({.trigger = QcAdvancementTrigger::VillagerTrade, .item = u"qtcraft:emerald"_s});
        trigger({.trigger = QcAdvancementTrigger::ItemEnchanted, .item = u"qtcraft:book"_s});
        QVERIFY(done("qtcraft:breeding") && done("qtcraft:tame") && done("qtcraft:trade") && done("qtcraft:enchanter"));
        // A tag of items matches the blocks it holds (beds).
        trigger({.trigger = QcAdvancementTrigger::BlockPlaced, .block = u"qtcraft:blue_bed"_s});
        QVERIFY(done("qtcraft:shelter"));
    }

    // The end and the caves of 1.2.0 (decision E-1567) with the events that already exist: the
    // egg and a caught axolotl in the inventory, the shellward's levitation, glow ink on a sign.
    void theEndAndTheCavesUseTheirEvents()
    {
        chat(u"/give shade_egg"_s);
        chat(u"/give axolotl_bucket"_s);
        chat(u"/effect give Raw levitation 2 1"_s);
        ticks(1);
        QVERIFY(done("qtcraft:next_brood"));
        QVERIFY(done("qtcraft:cutest_hunter"));
        QVERIFY(done("qtcraft:view_from_above"));

        trigger({.trigger = QcAdvancementTrigger::ItemUsedOnBlock, .item = u"qtcraft:ink_sac"_s, .block = u"qtcraft:cherry_sign"_s});
        QVERIFY(!done("qtcraft:bright_words"));
        trigger({.trigger = QcAdvancementTrigger::ItemUsedOnBlock, .item = u"qtcraft:glow_ink_sac"_s, .block = u"qtcraft:cherry_sign"_s});
        QVERIFY(done("qtcraft:bright_words"));
    }

    // The Nether branch (decisions E-1160 to E-1163): arriving in another dimension, the biome
    // and the structure of the player's own dimension, a creature killed with a projectile.
    void theNetherCountsInItsOwnDimension()
    {
        // Only the wailer's own fireball sent back brings the challenge.
        trigger({.trigger = QcAdvancementTrigger::EntityKilled, .entity = u"qtcraft:wailer"_s, .projectile = u"qtcraft:arrow"_s});
        QVERIFY(!done("qtcraft:return_fireball"));
        trigger({.trigger = QcAdvancementTrigger::EntityKilled, .entity = u"qtcraft:wailer"_s, .projectile = u"qtcraft:fireball"_s});
        QVERIFY(done("qtcraft:return_fireball"));

        const QcAdvancementConditions inFortress{.structure = u"fortress"_s, .dimension = u"qtcraft:nether"_s};
        QVERIFY(QcAdvancementMatch::matchesPlace(inFortress, {.y = 70, .dimension = u"qtcraft:nether"_s, .biome = {}, .structure = u"fortress"_s}));
        QVERIFY(!QcAdvancementMatch::matchesPlace(inFortress, {.y = 70, .dimension = u"qtcraft:nether"_s, .biome = {}, .structure = u"bastion"_s}));
        QVERIFY(!QcAdvancementMatch::matchesPlace(inFortress, {.y = 70, .dimension = u"qtcraft:overworld"_s, .biome = {}, .structure = u"fortress"_s}));

        const QcResult<QcServerDimension *> nether = m_server->openDimension(u"qtcraft:nether"_s);
        QVERIFY(nether);
        const QcBlockPos feet{8, 70, 8};
        QcServerWorld &world = (*nether)->world();
        world.loadChunk(feet.chunk());
        for (int dy = -1; dy <= 2; ++dy) {
            QVERIFY(world.setBlock(feet.offset(0, dy, 0), dy < 0 ? id("qtcraft:netherrack") : qcAirBlockId));
        }
        ticks(QcServerAdvancements::locationInterval);
        QVERIFY(!done("qtcraft:enter_nether"));

        // In the nether the player is no longer in the lists of the overworld that player() reads.
        const QcServerClient &raw = player();
        const QcAdvancementProgress &progress = raw.advancements.progress;
        chat(u"/tp Raw %1 %2 %3 in qtcraft:nether"_s.arg(feet.x + 0.5).arg(feet.y).arg(feet.z + 0.5));
        ticks(QcServerAdvancements::locationInterval + 1);
        QCOMPARE(raw.dimension, u"qtcraft:nether"_s);
        QVERIFY(progress.has(u"qtcraft:enter_nether"_s, u"entered"_s));
        // The biome is the nether's where he stands, not the overworld's at the same column.
        const QString biome = world.generator().biomeAt(feet.x, feet.z);
        QVERIFY2(progress.has(u"qtcraft:nether_biomes"_s, biome.section(u':', 1)), qPrintable(biome));
        QCOMPARE(progress.criteria(u"qtcraft:nether_biomes"_s).size(), 1);
    }

    // A fortress through the location check (decision E-1160), where a fortress of the nether
    // stands.
    void aFortressCountsWhereItStands()
    {
        const QcNetherGenerator twin(m_content, 0);
        std::shared_ptr<const QcFortressPlan> plan;
        for (int region = 0; region < 64 && !plan; ++region) {
            plan = twin.fortress().planOf(region % 8 - 4, region / 8 - 4);
        }
        QVERIFY(plan);
        const QcBlockPos middle = plan->middle();
        QCOMPARE(twin.structureAt(middle), std::optional(u"fortress"_s));

        const QcServerClient &raw = player();
        chat(u"/tp Raw %1 %2 %3 in qtcraft:nether"_s.arg(middle.x + 0.5).arg(middle.y).arg(middle.z + 0.5));
        ticks(QcServerAdvancements::locationInterval + 1);
        QVERIFY(raw.advancements.progress.has(u"qtcraft:fortress"_s, u"fortress"_s));
        QVERIFY(!raw.advancements.progress.has(u"qtcraft:bastion"_s, u"bastion"_s));
    }

    // A region not planned yet (a reopened world reads its chunks from the disk): the look does not
    // know the structure, asks for planning on a generation thread and looks at the same block
    // again until it knows.
    void aStructureIsLookedAtAgainOnceItsRegionIsPlanned()
    {
        cleanup();
        auto content = std::make_shared<QcContentRegistry>(*QcTestUtil::loadContent());
        QcAdvancementDefinition inside;
        inside.name = u"test:inside"_s;
        inside.icon = u"qtcraft:stick"_s;
        QcAdvancementCriterion criterion{u"inside"_s, QcAdvancementTrigger::Location, {}};
        criterion.conditions.structure = u"fortress"_s;
        inside.criteria = {criterion};
        inside.requirements = {{u"inside"_s}};
        content->advancements().add(inside);
        m_content = content;
        auto generator = std::make_unique<LatePlans>(m_content);
        const LatePlans &plans = *generator;
        join({}, std::move(generator));

        QTRY_VERIFY_WITH_TIMEOUT((ticks(QcServerAdvancements::locationInterval), plans.asked() > 0), 10000);
        ticks(QcServerAdvancements::locationInterval * 2);
        QVERIFY(!player().advancements.progress.has(u"test:inside"_s, u"inside"_s));
        // The player has not moved: a later look asks again and meets it.
        plans.allow();
        QTRY_VERIFY_WITH_TIMEOUT((ticks(QcServerAdvancements::locationInterval), player().advancements.progress.has(u"test:inside"_s, u"inside"_s)),
                                 10000);
        QVERIFY(plans.planned());
    }

    void smeltingCountsWhenTheOutputIsTaken()
    {
        const QcBlockPos furnace = openFurnace();
        chat(u"/give raw_iron 1"_s);
        chat(u"/give coal 1"_s);
        move(slotOf(item("qtcraft:raw_iron")), inputSlot);
        move(slotOf(item("qtcraft:coal")), fuelSlot);
        for (int i = 0; i < 20 * 12 && m_server->blockEntities().machine(furnace)->stacks[2].isEmpty(); ++i) {
            ticks(1);
        }
        QCOMPARE(m_server->blockEntities().machine(furnace)->stacks[2].count, 1);
        // Smelted but not taken: nothing yet.
        QVERIFY(!done("qtcraft:iron"));
        move(outputSlot, 20);
        QVERIFY(done("qtcraft:iron"));
    }

    void potionsTakenFromAStandCountAsBrewed()
    {
        // Each potion a player takes out of a bottle slot counts once (decision E-1107), by hand
        // or by a quick move; an ingredient and what a hopper pulls out count for nothing.
        const QcBlockPos stand = openStand();
        const quint64 before = brewedEvents();
        chat(u"/give nether_wart 1"_s);
        move(slotOf(item("qtcraft:nether_wart")), inputSlot);
        move(inputSlot, 20);
        QCOMPARE(brewedEvents(), before);
        QVERIFY(!done("qtcraft:brewing"));

        fillBottles(stand);
        move(firstBottle, 21);
        QCOMPARE(brewedEvents(), before + 1);
        QVERIFY(done("qtcraft:brewing"));

        fillBottles(stand);
        for (int slot = firstBottle; slot < firstBottle + 3; ++slot) {
            send(QcMsg::QuickMoveItem{slot});
        }
        QCOMPARE(brewedEvents(), before + 1 + 3);
        QCOMPARE(countOf(item("qtcraft:healing_potion")), 4);

        // A hopper under the stand takes the bottles out without a player.
        fillBottles(stand);
        place(stand.offset(0, -1, 0), m_content->withProperty(id("qtcraft:signal_hopper"), u"facing"_s, u"down"_s));
        [[maybe_unused]] const bool hopper = ensureEntity(stand.offset(0, -1, 0));
        ticks(60);
        QVERIFY(std::ranges::all_of(m_server->blockEntities().machine(stand)->stacks.mid(QcBrewerDefinition::firstBottleSlot, 3),
                                    [](const QcItemStack &stack) { return stack.isEmpty(); }));
        QCOMPARE(brewedEvents(), before + 1 + 3);
    }

    void breedingTamingAndFeedingCount()
    {
        cleanup();
        m_content = contentWithUses();
        join();

        const quint32 first = spawnMob("qtcraft:cow", 2, 0);
        const quint32 second = spawnMob("qtcraft:cow", -2, 1);
        hold("qtcraft:wheat");
        chat(u"/give wheat 1"_s);
        send(QcMsg::UseEntity{first});
        send(QcMsg::UseEntity{second});
        QVERIFY(done("test:wheat_on_creature"));
        for (int i = 0; i < 100 && !done("qtcraft:breeding"); ++i) {
            ticks(1);
        }
        QVERIFY(done("qtcraft:breeding"));

        // Taming feeds bones; it counts as taming, not as a use on the creature.
        hold("qtcraft:bone");
        chat(u"/give bone 30"_s);
        const quint32 wolf = spawnMob("qtcraft:wolf", 0, 2);
        for (int i = 0; i < 30 && !m_server->mobs().find(wolf)->isTame(); ++i) {
            send(QcMsg::UseEntity{wolf});
        }
        QVERIFY(m_server->mobs().find(wolf)->isTame());
        QVERIFY(done("qtcraft:tame"));
        QVERIFY(!done("test:bone_on_creature"));
    }

    // An ingot a creature refuses is no use on it, one it takes is (decision E-1081).
    void aRefusedGiftIsNoUse()
    {
        cleanup();
        m_content = contentWithUses();
        join();
        const quint32 tuskling = spawnMob("qtcraft:tuskling", 2, 0);
        hold("qtcraft:gold_ingot");
        m_server->mobs().find(tuskling)->growUp = 100.0;
        send(QcMsg::UseEntity{tuskling});
        QVERIFY(!m_server->mobs().find(tuskling)->barter->admires());
        QVERIFY(!done("test:gold_ingot_on_creature"));
        m_server->mobs().find(tuskling)->growUp = 0.0;
        send(QcMsg::UseEntity{tuskling});
        QVERIFY(m_server->mobs().find(tuskling)->barter->admires());
        QVERIFY(done("test:gold_ingot_on_creature"));
    }

    void damagedAdvancementsCostOnlyTheProgress()
    {
        QTemporaryDir dir;
        const QcPlayerStorage storage(dir.path(), m_content);
        QcPlayerData data;
        data.motion.position = {0.5, 70.0, 0.5};
        data.experience = QcExperience(5, 0);
        QVERIFY(data.advancements.grant(u"qtcraft:iron"_s, u"iron"_s));
        const QcResult<QcSaveFile::Payload> payload = QcSaveFile::parse(storage.bytes(data), u"p"_s, "QCPL", QcTestUtil::playerFileVersion);
        QVERIFY(payload);

        // The advancements are the last field of version 9 (version 10 adds the air after them,
        // version 11 the dimension, version 12 the extra health and the saturation, version 13 the
        // flag of the soul anchor, version 14 the shade chests, version 15 the credits): a byte array whose criteria count is forged.
        const auto air = static_cast<qsizetype>(sizeof(qint32)) + static_cast<qsizetype>(sizeof(quint32)) + 2 * data.dimension.size() + 1
                         + static_cast<qsizetype>(2 * sizeof(double)) + 1 + QcTestUtil::playerFileTailBytes;
        QByteArray damaged = payload->bytes.chopped(air + static_cast<qsizetype>(sizeof(quint32)) + data.advancements.bytes().size());
        QDataStream out(&damaged, QIODevice::Append);
        out.setVersion(QcSaveFile::streamVersion);
        out << QByteArray::fromHex("0001" "00000001" "00000002" "0078" "fffffff0");
        const QcPlayerStorage::Result read = storage.parse(u"Raw"_s, QcSaveFile::bytes("QCPL", damaged, 9));
        QVERIFY(read && read->player);
        QCOMPARE(read->player->experience.level(), 5);
        QVERIFY(read->player->advancements.isEmpty());
        QVERIFY(std::ranges::any_of(read->warnings, [](const QString &warning) { return warning.contains(u"advancements are damaged"_s); }));
    }

    void requirementsNeedEveryGroup()
    {
        chat(u"/give diamond_helmet"_s);
        chat(u"/give diamond_boots"_s);
        ticks(1);
        QVERIFY(!done("qtcraft:diamond_armour"));
        QCOMPARE(player().advancements.progress.criteria(u"qtcraft:diamond_armour"_s).size(), 2);
        chat(u"/give diamond_chestplate"_s);
        chat(u"/give diamond_leggings"_s);
        ticks(1);
        QVERIFY(done("qtcraft:diamond_armour"));
        QVERIFY(announced(u"qtcraft:diamond_armour"_s));
    }

    void commandsGrantRevokeAndQuery()
    {
        chat(u"/advancement grant Raw iron"_s);
        QVERIFY(done("qtcraft:iron"));
        chat(u"/advancement grant Raw everything"_s);
        for (const QcAdvancementDefinition &advancement : m_content->advancements().items()) {
            QVERIFY2(player().advancements.progress.isDone(advancement), qPrintable(advancement.name));
        }
        chat(u"/advancement query Raw"_s);
        QVERIFY(m_client->chatKeys.constLast().key.contains(u"has reached"_s));
        chat(u"/advancement revoke Raw qtcraft:iron"_s);
        QVERIFY(!done("qtcraft:iron"));
        chat(u"/advancement revoke Raw everything"_s);
        QVERIFY(player().advancements.progress.isEmpty());
        chat(u"/advancement grant Raw nothing_like_this"_s);
        QVERIFY(m_client->chatKeys.constLast().key.contains(u"Unknown advancement"_s));

        // The client heard of each change: the grant announced, the revoke not.
        ticks(1);
        QVERIFY(std::ranges::any_of(deltas(), [](const auto &entry) { return entry.advancement == u"qtcraft:iron"_s && !entry.done; }));
    }

    // The other players read it in the chat (decision E-924), with the title as a content key and the
    // wording by the frame; the player himself has the toast. Neither an advancement with
    // "announce": false nor the game rule announceAdvancements off says anything.
    void reachingOneIsAnnouncedToTheOthers()
    {
        cleanup();
        auto content = std::make_shared<QcContentRegistry>(*QcTestUtil::loadContent());
        QcAdvancementDefinition quiet = *content->advancements().find(u"qtcraft:map"_s);
        quiet.announce = false;
        content->advancements().add(quiet);
        m_content = content;
        const auto restore = qScopeGuard([this] { m_content = QcTestUtil::loadContent(); });
        join();
        const std::unique_ptr<RawClient> second = joinOther();
        RawClient &other = *second;
        const auto announcements = [&other] {
            return std::ranges::count_if(other.chatKeys, [](const QcMsg::ChatMessage &line) { return line.key.endsWith(u"[%2]"_s); });
        };

        chat(u"/give oak_log"_s);
        ticks(1);
        QCOMPARE(announcements(), 1);
        const QcMsg::ChatMessage &line = other.chatKeys.constLast();
        QCOMPARE(line.key, u"%1 has made the advancement [%2]"_s);
        QCOMPARE(line.arguments, (QStringList{u"Raw"_s, u"Adventure Guide"_s}));
        QCOMPARE(line.contentKeys, (QStringList{QString(), u"advancement.qtcraft.adventure"_s}));
        QVERIFY(std::ranges::none_of(m_client->chatKeys, [](const QcMsg::ChatMessage &own) { return own.key.contains(u"has made"_s); }));

        chat(u"/advancement grant Raw diamonds"_s);
        QCOMPARE(other.chatKeys.constLast().key, u"%1 has reached the goal [%2]"_s);
        chat(u"/advancement grant Raw diamond_armour"_s);
        QCOMPARE(other.chatKeys.constLast().key, u"%1 has completed the challenge [%2]"_s);
        QCOMPARE(announcements(), 3);

        chat(u"/advancement grant Raw map"_s);
        QCOMPARE(announcements(), 3);
        chat(u"/gamerule announceAdvancements false"_s);
        chat(u"/advancement grant Raw iron"_s);
        QVERIFY(done("qtcraft:iron"));
        QCOMPARE(announcements(), 3);
    }

    // /advancement grant … everything: at most announcementsPerTick lines, the rest folded into one
    // with its count and the plural; after a revoke, reaching one again is announced again.
    void aFloodOfReachedOnesFoldsIntoOneLine()
    {
        const std::unique_ptr<RawClient> other = joinOther();
        const auto lines = [&other] {
            return std::ranges::count_if(other->chatKeys, [](const QcMsg::ChatMessage &line) { return line.key.endsWith(u"[%2]"_s) || line.key.contains(u"%n more"_s); });
        };
        const qsizetype announced = std::ranges::count_if(m_content->advancements().items(), [](const auto &advancement) { return advancement.announce; });
        QVERIFY(announced > QcServerAdvancements::announcementsPerTick + 1);

        chat(u"/advancement grant Raw everything"_s);
        ticks(1);
        QCOMPARE(lines(), QcServerAdvancements::announcementsPerTick + 1);
        const QcMsg::ChatMessage &folded = other->chatKeys.constLast();
        const qsizetype rest = announced - QcServerAdvancements::announcementsPerTick;
        QCOMPARE(folded.key, u"%1 has made %n more advancements"_s);
        QCOMPARE(folded.arguments, (QStringList{u"Raw"_s, QString::number(rest)}));
        QCOMPARE(folded.text, u"Raw has made %1 more advancements"_s.arg(rest));
        QCOMPARE(QcChatText::display(folded), folded.text);
        ticks(2);
        QCOMPARE(lines(), QcServerAdvancements::announcementsPerTick + 1);

        chat(u"/advancement revoke Raw everything"_s);
        ticks(1);
        chat(u"/advancement grant Raw iron"_s);
        ticks(1);
        QCOMPARE(lines(), QcServerAdvancements::announcementsPerTick + 2);
        QVERIFY(other->chatKeys.constLast().key.endsWith(u"[%2]"_s));
    }

    void commandsNeedAnOperator()
    {
        cleanup();
        join(notOperator());
        chat(u"/advancement grant Raw everything"_s);
        QVERIFY(player().advancements.progress.isEmpty());
    }

    void playerFileKeepsUnknownAdvancements()
    {
        QTemporaryDir dir;
        const QcPlayerStorage storage(dir.path(), m_content);
        QcPlayerData data;
        data.motion.position = {0.5, 70.0, 0.5};
        QVERIFY(data.advancements.grant(u"qtcraft:iron"_s, u"iron"_s));
        QVERIFY(data.advancements.grant(u"removedmod:quest"_s, u"step"_s));
        QVERIFY(storage.write(u"Raw"_s, data));
        const QcPlayerStorage::Result read = storage.read(u"Raw"_s);
        QVERIFY(read && read->player);
        QCOMPARE(read->player->advancements, data.advancements);
        QVERIFY(read->player->advancements.has(u"removedmod:quest"_s, u"step"_s));
    }

    void progressComesBackAfterRejoining()
    {
        chat(u"/advancement grant Raw iron"_s);
        player().advancements.progress.grant(u"removedmod:quest"_s, u"step"_s);
        const QcPlayerData saved = QcPlayerRecords::of(player(), *m_content).player;
        QcServerClient fresh;
        QcPlayerRecords::restore(fresh, saved);
        QCOMPARE(fresh.advancements.progress, player().advancements.progress);
    }

    void costPerTickStaysFlat()
    {
        // Nothing happening: no criterion is compared, whatever the number of ticks.
        ticks(QcServerAdvancements::locationInterval * 3);
        const quint64 comparisons = m_server->systems().advancements.comparisons();
        ticks(QcServerAdvancements::locationInterval * 10);
        QCOMPARE(m_server->systems().advancements.comparisons(), comparisons);

        // An event compares only the criteria of its trigger that are not met yet.
        trigger({.trigger = QcAdvancementTrigger::RideVehicle, .vehicle = u"boat"_s});
        QCOMPARE(m_server->systems().advancements.comparisons(), comparisons + 2);
        trigger({.trigger = QcAdvancementTrigger::RideVehicle, .vehicle = u"boat"_s});
        QCOMPARE(m_server->systems().advancements.comparisons(), comparisons + 3);
    }
};

QTEST_GUILESS_MAIN(TestAdvancements)
#include "test_advancements.moc"
