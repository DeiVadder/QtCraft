// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/registry/QcAdvancementDefinition.h"
#include "common/gameplay/QcMining.h"
#include "common/physics/QcPhysics.h"
#include "fixtures/QcServerTestFixture.h"
#include "server/bees/QcBeehives.h"
#include "server/bees/QcBeeRules.h"
#include "server/bees/QcServerBees.h"
#include "server/explosions/QcServerExplosions.h"
#include "server/gameplay/QcServerEffects.h"
#include "server/mobs/QcMobBehaviour.h"
#include "server/storage/QcBlockEntityCodec.h"
#include "server/storage/QcEntityCodec.h"
#include "worldgen/generators/QcTestTerrainGenerator.h"

#include <QBuffer>

#include <cmath>

using namespace Qt::StringLiterals;

// Bees, nests and hives (decisions E-1280 to E-1284): bees go home with pollen and make honey,
// pollinate flowers, stay home at night and in the rain, sting once and die, grow crops, follow
// and breed with flowers; shears and bottles harvest full hives, calm under smoke and angering the
// swarm without it; silk touch keeps the bees and the honey; hives and bees survive saving. Ticks
// are stepped by hand.
namespace {

// Flat test terrain with a bee nest facing south high up in the middle of every chunk.
class NestTerrain : public QcTestTerrainGenerator
{
public:
    static constexpr int nestY = 120;

    explicit NestTerrain(const std::shared_ptr<const QcContentRegistry> &content)
        : QcTestTerrainGenerator(content)
        , m_nest(content->withProperty(*content->blockId(u"qtcraft:bee_nest"_s), u"facing"_s, u"south"_s))
    {
    }

    std::shared_ptr<QcChunk> generate(QcChunkPos pos) const override
    {
        std::shared_ptr<QcChunk> chunk = QcTestTerrainGenerator::generate(pos);
        chunk->setBlock(8, nestY, 8, m_nest);
        return chunk;
    }

private:
    QcBlockId m_nest;
};

} // namespace

class TestBees : public QcServerTestFixture
{
    Q_OBJECT

private:
    static inline const QString poison = u"qtcraft:poison"_s;

    QcCreatureKindId beeType() const { return *m_content->mobKind(u"qtcraft:bee"_s); }
    QcCreature *mob(quint32 id) { return m_server->mobs().find(id); }
    QcServerClient &player() { return *m_server->entities().clients().front(); }
    QcBeehives &hives() { return m_server->world().beehives(); }
    QcBlockPos hivePos() const { return m_feet.offset(3, 0, 0); }

    qsizetype bees() const { return std::ranges::count(m_server->mobs().mobs(), beeType(), &QcCreature::type); }

    int honeyAt(QcBlockPos pos) const
    {
        return m_content->property(*m_server->world().blockAt(pos), QString(QcBeeRules::honeyProperty)).toInt();
    }

    // A survival player by day without rain and without the creatures the chunks brought.
    void joinDay()
    {
        join();
        chat(u"/gamemode survival"_s);
        chat(u"/time set day"_s);
        chat(u"/weather clear"_s);
        m_server->mobs().removeAll();
        ticks(1);
    }

    // A beehive at `pos` with its front to the west (to the player) and `honey`.
    void placeHive(QcBlockPos pos, int honey, int bees = 0)
    {
        const QcBlockId facing = m_content->withProperty(id("qtcraft:beehive"), u"facing"_s, u"west"_s);
        m_server->world().setBlock(pos, m_content->withProperty(facing, QString(QcBeeRules::honeyProperty), QString::number(honey)));
        QVERIFY(hives().at(pos));
        for (int i = 0; i < bees; ++i) {
            hives().at(pos)->bees.append({.ticksInHive = 0});
        }
    }

    quint32 spawn(const QcVec3 &offset)
    {
        const QcVec3 at = QcVec3{m_feet.x + 0.5, static_cast<double>(m_feet.y), m_feet.z + 0.5} + offset;
        return m_server->mobs().spawn(beeType(), at, m_server->entities().newId(), false, true);
    }

    void hold(const char *name)
    {
        const int slot = slotOf(item(name));
        QVERIFY2(slot >= 0 && slot < 9, name);
        send(QcMsg::SelectHotbarSlot{slot});
    }

    // Uses the held item on the west face of the block at `pos`.
    void useOn(QcBlockPos pos) { send(QcMsg::UseItem{pos, QcBlockFace::West, {0.0, 0.5, 0.5}}); }

    void mine(QcBlockPos pos)
    {
        const QcBlockDefinition &block = m_content->block(*m_server->world().blockAt(pos));
        send(QcMsg::StartMining{pos});
        ticks(static_cast<int>(std::ceil(QcMining::breakSeconds(block, nullptr) * QcPhysics::tickRate)) + 1);
        send(QcMsg::FinishMining{pos});
        QCOMPARE(*m_server->world().blockAt(pos), qcAirBlockId);
    }

    // Steps up to `limit` ticks until `done` holds; returns whether it did.
    bool tickUntil(int limit, const std::function<bool()> &done)
    {
        for (int i = 0; i < limit && !done(); ++i) {
            ticks(1);
        }
        return done();
    }

    // Whether every bee outside chases the player after the next tick.
    bool allAngry()
    {
        ticks(1);
        return std::ranges::all_of(m_server->mobs().mobs(), [this](const QcCreature &bee) {
            return bee.type != beeType() || (bee.provokedBy == player().id && bee.chasing == player().id);
        });
    }

    // A closed shaft of one cell at `pos` (two cells high, a roof above) with a poppy at its
    // bottom, which keeps a crowd of bees in one cell.
    void buildShaft(QcBlockPos pos)
    {
        for (int dy = 0; dy <= 2; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                for (int dz = -1; dz <= 1; ++dz) {
                    const bool inside = dx == 0 && dz == 0 && dy < 2;
                    m_server->world().setBlock(pos.offset(dx, dy, dz), inside ? qcAirBlockId : id("qtcraft:glass"));
                }
            }
        }
        m_server->world().setBlock(pos, id("qtcraft:poppy"));
    }

    // `count` bees in the middle of the cell above `pos`.
    QList<quint32> crowdAt(QcBlockPos pos, int count)
    {
        QList<quint32> crowd;
        for (int i = 0; i < count; ++i) {
            const QcVec3 at{pos.x + 0.5, pos.y + 0.6, pos.z + 0.5};
            crowd.append(m_server->mobs().spawn(beeType(), at, m_server->entities().newId(), false, true));
        }
        return crowd;
    }

private slots:
    void beesComeFromData()
    {
        const QcMobDefinition &bee = m_content->mobs()[beeType()];
        QCOMPARE(bee.ai, QcMobDefinition::Ai::Bee);
        QVERIFY(bee.hover && !bee.hostile && !bee.flying && !bee.spawnsNaturally());
        QCOMPARE(bee.maxHealth, 10.0);
        QCOMPARE(bee.blowEffects.size(), 1);
        QCOMPARE(bee.blowEffects.front().name, poison);
        QVERIFY(bee.breeding.food.contains(u"qtcraft:poppy"_s));
        QCOMPARE(m_content->block(id("qtcraft:beehive")).hiveBees, 3);
        QCOMPARE(m_content->block(id("qtcraft:bee_nest")).hiveBees, 3);
        QVERIFY(m_content->block(id("qtcraft:bee_nest")).drops.isEmpty());
        QCOMPARE(m_content->block(id("qtcraft:bee_nest")).silkTouchDrop, u"qtcraft:bee_nest"_s);
        for (const char *flower : {"qtcraft:dandelion", "qtcraft:poppy", "qtcraft:cornflower", "qtcraft:lily_of_the_valley"}) {
            QVERIFY2(m_content->item(item(flower)).tags.contains(QcBeeRules::flowerTag), flower);
        }
        const QcItemDefinition &honey = m_content->item(item("qtcraft:honey_bottle"));
        QCOMPARE(honey.food, 6);
        QCOMPARE(honey.cures, QStringList{poison});
        QCOMPARE(honey.emptiesTo, u"qtcraft:glass_bottle"_s);
        QVERIFY(std::ranges::any_of(m_content->recipes(), [](const QcRecipeDefinition &recipe) { return recipe.resultItem == u"qtcraft:beehive"_s; }));
    }

    void aBeeWithPollenGoesHomeAndMakesHoney()
    {
        joinDay();
        placeHive(hivePos(), 0);
        const quint32 id = spawn({-1.0, 0.0, 0.0});
        mob(id)->bee->hive = hivePos();
        mob(id)->bee->pollen = true;
        QVERIFY(tickUntil(400, [this] { return !hives().at(hivePos())->bees.isEmpty(); }));
        QCOMPARE(bees(), 0);
        const QcHiveBee inside = hives().at(hivePos())->bees.front();
        QVERIFY(inside.pollen);
        QCOMPARE(inside.minTicks, QcBeeRules::minTicksWithPollen);

        // When its stay is over it comes out of the front, and its pollen became honey.
        hives().at(hivePos())->bees.front().ticksInHive = QcBeeRules::minTicksWithPollen - 1;
        ticks(2);
        QVERIFY(hives().at(hivePos())->bees.isEmpty());
        QCOMPARE(bees(), 1);
        QVERIFY(honeyAt(hivePos()) >= 1);
        const QcCreature &out = m_server->mobs().mobs().front();
        QCOMPARE(out.bee->hive, std::optional(hivePos()));
        QVERIFY(!out.bee->pollen);
        QVERIFY(out.motion.position.x < hivePos().x + 0.5);
    }

    void aBeePollinatesAFlower()
    {
        joinDay();
        m_server->world().setBlock(m_feet.offset(2, 0, 1), id("qtcraft:poppy"));
        const quint32 id = spawn({0.0, 0.0, 0.0});
        QVERIFY(tickUntil(1500, [&] { return mob(id)->bee->pollen; }));
        QCOMPARE(mob(id)->bee->cropsGrown, 0);
    }

    void beesStayHomeAtNightAndInTheRain()
    {
        joinDay();
        placeHive(hivePos(), 0, 1);
        hives().at(hivePos())->bees.front().ticksInHive = 5000;
        chat(u"/time set night"_s);
        ticks(5);
        QCOMPARE(hives().at(hivePos())->bees.size(), 1);
        // The rain sets in over some ticks; then its stay is over again.
        chat(u"/time set day"_s);
        chat(u"/weather rain"_s);
        hives().at(hivePos())->bees.front().ticksInHive = 0;
        ticks(60);
        hives().at(hivePos())->bees.front().ticksInHive = 5000;
        ticks(5);
        QCOMPARE(hives().at(hivePos())->bees.size(), 1);
        chat(u"/weather clear"_s);
        ticks(60);
        QVERIFY(hives().at(hivePos())->bees.isEmpty());
        QCOMPARE(bees(), 1);

        // At night the bee outside flies home.
        chat(u"/time set night"_s);
        QVERIFY(tickUntil(400, [this] { return !hives().at(hivePos())->bees.isEmpty(); }));
        QCOMPARE(bees(), 0);
    }

    void aStruckBeeStingsOnceAndDies()
    {
        joinDay();
        const quint32 id = spawn({2.0, 0.0, 0.0});
        mob(id)->struckBy = player().id;
        QVERIFY(tickUntil(200, [this] { return player().effects.find(poison) != nullptr; }));
        QVERIFY(player().health < QcServerClient::maxHealth);
        QVERIFY(mob(id)->bee->stung);
        QCOMPARE(mob(id)->provokedBy, 0u);

        // Without its sting it stings no more and dies within a minute.
        mob(id)->struckBy = player().id;
        QVERIFY(tickUntil(QcBeeRules::stingDeathTicks + 20, [&] { return mob(id) == nullptr; }));
    }

    void harvestingWithoutSmokeAngersTheSwarm()
    {
        joinDay();
        placeHive(hivePos(), QcHiveData::maxHoney, 2);
        // Bees that leave in an emergency keep their pollen and bring no honey.
        hives().at(hivePos())->bees.front().pollen = true;
        const quint32 outside = spawn({0.0, 1.0, -2.0});
        chat(u"/give shears"_s);
        hold("qtcraft:shears");
        useOn(hivePos());
        QCOMPARE(countOf(item("qtcraft:honeycomb")), QcBeeRules::combsPerHarvest);
        QCOMPARE(honeyAt(hivePos()), 0);
        QCOMPARE(std::ranges::count_if(m_server->mobs().mobs(), [](const QcCreature &bee) { return bee.bee && bee.bee->pollen; }), 1);
        QVERIFY(hives().at(hivePos())->bees.isEmpty());
        QCOMPARE(bees(), 3);
        QVERIFY(allAngry());
        QVERIFY(mob(outside));

        // An empty hive gives nothing.
        useOn(hivePos());
        QCOMPARE(countOf(item("qtcraft:honeycomb")), QcBeeRules::combsPerHarvest);
    }

    void smokeKeepsTheBeesCalm()
    {
        joinDay();
        const QcBlockPos hive = hivePos().offset(0, 2, 0);
        m_server->world().setBlock(hivePos(), id("qtcraft:campfire"));
        placeHive(hive, QcHiveData::maxHoney, 2);
        chat(u"/give glass_bottle 2"_s);
        hold("qtcraft:glass_bottle");
        useOn(hive);
        QCOMPARE(countOf(item("qtcraft:honey_bottle")), 1);
        QCOMPARE(countOf(item("qtcraft:glass_bottle")), 1);
        QCOMPARE(honeyAt(hive), 0);
        QCOMPARE(hives().at(hive)->bees.size(), 2);
        QCOMPARE(bees(), 0);

        // A solid block between the fire and the hive stops the smoke.
        m_server->world().setBlock(hivePos().offset(0, 1, 0), id("qtcraft:stone"));
        m_server->world().setBlock(hive, m_content->withProperty(*m_server->world().blockAt(hive), QString(QcBeeRules::honeyProperty), u"5"_s));
        useOn(hive);
        QCOMPARE(countOf(item("qtcraft:honey_bottle")), 2);
        QCOMPARE(bees(), 2);
    }

    void aBottleOverSmokeEarnsBeeOurGuest()
    {
        // The advancement of a calm harvest (decision E-1304): a bottle on a full hive over smoke.
        joinDay();
        const QcBlockPos hive = hivePos().offset(0, 2, 0);
        const QString full = QString::number(QcHiveData::maxHoney);
        const auto refill = [&] {
            const QcBlockId block = *m_server->world().blockAt(hive);
            m_server->world().setBlock(hive, m_content->withProperty(block, QString(QcBeeRules::honeyProperty), full));
        };
        const QcAdvancementDefinition *guest = m_content->advancements().find(u"qtcraft:bee_our_guest"_s);
        QVERIFY(guest);
        placeHive(hive, QcHiveData::maxHoney);
        chat(u"/give glass_bottle 2"_s);
        chat(u"/give shears"_s);

        // Without smoke it does not count.
        hold("qtcraft:glass_bottle");
        useOn(hive);
        QCOMPARE(countOf(item("qtcraft:honey_bottle")), 1);
        QVERIFY(!player().advancements.progress.isDone(*guest));

        // Over a campfire shears do not count either.
        m_server->world().setBlock(hivePos(), id("qtcraft:campfire"));
        refill();
        hold("qtcraft:shears");
        useOn(hive);
        QCOMPARE(honeyAt(hive), 0);
        QVERIFY(!player().advancements.progress.isDone(*guest));

        refill();
        hold("qtcraft:glass_bottle");
        useOn(hive);
        QCOMPARE(countOf(item("qtcraft:honey_bottle")), 2);
        QVERIFY(player().advancements.progress.isDone(*guest));
    }

    void silkTouchKeepsTheBeesAndTheHoney()
    {
        joinDay();
        placeHive(hivePos(), 3, 2);
        chat(u"/give diamond_axe"_s);
        hold("qtcraft:diamond_axe");
        chat(u"/enchant silk_touch"_s);
        mine(hivePos());
        idle(40);
        QCOMPARE(bees(), 0);
        const auto dropped = std::ranges::find(m_server->items().items(), item("qtcraft:beehive"), [](const QcItemEntity &drop) { return drop.stack.item; });
        QVERIFY(dropped != m_server->items().items().end());
        const QcHiveData carried = dropped->stack.itemData().hive;
        QCOMPARE(carried.honeyLevel, 3);
        QCOMPARE(carried.bees.size(), 2);

        // Placed again it has them back.
        constexpr int slot = 7;
        player().inventory.setSlot(slot, dropped->stack);
        send(QcMsg::SelectHotbarSlot{slot});
        send(QcMsg::UseItem{hivePos().offset(0, -1, 0), QcBlockFace::Up, {0.5, 1.0, 0.5}});
        QVERIFY(hives().at(hivePos()));
        QCOMPARE(hives().at(hivePos())->bees.size(), 2);
        QCOMPARE(honeyAt(hivePos()), 3);

        // Broken without silk touch the bees come out angry.
        send(QcMsg::SelectHotbarSlot{8});
        mine(hivePos());
        QCOMPARE(bees(), 2);
        QVERIFY(allAngry());
    }

    void aBreakOverSmokeKeepsTheReleasedBeesOutButAngersTheSwarm()
    {
        // Smoke calms the bees that come out of a broken hive: they stay out of hives a while and
        // keep their pollen (no honey in an emergency); the swarm around turns on the player all
        // the same (the role model's playerDestroy: release, then angerNearbyBees).
        joinDay();
        const QcBlockPos hive = hivePos().offset(0, 2, 0);
        m_server->world().setBlock(hivePos(), id("qtcraft:campfire"));
        placeHive(hive, 0, 2);
        hives().at(hive)->bees.front().pollen = true;
        mine(hive);
        QCOMPARE(bees(), 2);
        QCOMPARE(std::ranges::count_if(m_server->mobs().mobs(), [](const QcCreature &bee) { return bee.bee->pollen; }), 1);
        QVERIFY(std::ranges::all_of(m_server->mobs().mobs(), [](const QcCreature &bee) {
            return bee.bee->stayOutTicks > QcBeeRules::stayOutTicks - 5;
        }));
        QVERIFY(allAngry());
    }

    void breakingAHiveAngersTheSwarm()
    {
        joinDay();
        placeHive(hivePos(), 0);
        const quint32 near = spawn({-2.0, 1.0, 3.0});
        const quint32 far = spawn({-2.0, 1.0, -20.0});
        mine(hivePos());
        ticks(1);
        QCOMPARE(mob(near)->provokedBy, player().id);
        QCOMPARE(mob(far)->provokedBy, 0u);
    }

    void aBlockedFrontKeepsTheBeesInButNotInAnEmergency()
    {
        joinDay();
        placeHive(hivePos(), 0, 1);
        m_server->world().setBlock(hivePos().offset(-1, 0, 0), id("qtcraft:stone"));
        hives().at(hivePos())->bees.front().ticksInHive = 5000;
        ticks(5);
        QCOMPARE(hives().at(hivePos())->bees.size(), 1);
        QCOMPARE(bees(), 0);

        // Broken, its bee comes out of the hive's own cell.
        mine(hivePos());
        QCOMPARE(bees(), 1);
        QCOMPARE(QcPhysics::blockContaining(m_server->mobs().mobs().front().motion.position + QcVec3{0.0, 0.1, 0.0}).x, hivePos().x);
    }

    void aReplacedOrExplodedHiveLetsItsBeesOutCalm()
    {
        // Without a player the bees come out calm (decision E-1283): replaced by a command, blown up.
        joinDay();
        placeHive(hivePos(), 0, 2);
        chat(u"/setblock %1 %2 %3 qtcraft:stone"_s.arg(hivePos().x).arg(hivePos().y).arg(hivePos().z));
        QVERIFY(!hives().at(hivePos()));
        // They come out with the bees' next tick.
        QVERIFY(tickUntil(3, [this] { return bees() == 2; }));
        const auto calm = [this] {
            return std::ranges::all_of(m_server->mobs().mobs(), [](const QcCreature &bee) { return bee.provokedBy == 0 && bee.chasing == 0; });
        };
        ticks(1);
        QVERIFY(calm());

        m_server->mobs().removeAll();
        const QcBlockPos far = hivePos().offset(6, 0, 0);
        placeHive(far, 0, 2);
        m_server->systems().explosions.explode({QcVec3{far.x + 0.5, far.y + 0.5, far.z + 0.5}, 2.0, true, false});
        // The blast breaks its cells over the next ticks.
        QVERIFY(tickUntil(20, [&] { return !hives().at(far) && bees() > 0; }));
        QVERIFY(calm());
    }

    void aNestChunkKeepsItsBeesWhenItComesBack()
    {
        // The nests of a chunk get their bees once, when it is first furnished: a chunk generated
        // again while its bees are out gets no new ones (decision E-1282).
        m_unloadChunks = true;
        join({}, std::make_unique<NestTerrain>(m_content));
        const QcChunkPos far{m_feet.chunk().x + 20, m_feet.chunk().z};
        const QcBlockPos nest{far.x * QcWorld::chunkSize + 8, NestTerrain::nestY, far.z * QcWorld::chunkSize + 8};
        m_server->world().loadChunk(far);
        QVERIFY(m_server->world().blockEntityExtras().isFurnished(far));
        QVERIFY(hives().at(nest));
        const qsizetype wild = hives().at(nest)->bees.size();
        QVERIFY(wild >= QcBeeRules::wildBeesMin && wild <= QcBeeRules::wildBeesMax);

        // Its bees fly out (and away); the chunk leaves and comes back.
        hives().at(nest)->bees.clear();
        ticks(200);
        QVERIFY(!m_server->world().chunk(far));
        m_server->world().loadChunk(far);
        QVERIFY(hives().at(nest));
        QVERIFY(hives().at(nest)->bees.isEmpty());
    }

    void crowdedBeesKeepTheirPace()
    {
        // A crowd in one cell thinks in turns (QcMobCrowd::Tier::Throttled) and still pollinates in
        // the role model's time; in the densest crowd (Idle) a bee that stung still dies.
        joinDay();
        chat(u"/gamerule maxEntityCramming 0"_s);
        const QcBlockPos shaft = m_feet.offset(-2, 0, -2);
        buildShaft(shaft);
        const QList<quint32> crowd = crowdAt(shaft, 12);
        const auto withPollen = [&] { return std::ranges::count_if(crowd, [&](quint32 bee) { return mob(bee) && mob(bee)->bee->pollen; }); };
        ticks(1);
        QCOMPARE(m_server->mobs().behaviour().tiersLastTick().throttled, 12);
        QVERIFY(tickUntil(QcBeeRules::pollinateTicks + 300, [&] { return withPollen() == crowd.size(); }));

        m_server->mobs().removeAll();
        const QList<quint32> stung = crowdAt(shaft, 30);
        for (const quint32 bee : stung) {
            mob(bee)->bee->stung = true;
        }
        ticks(1);
        QCOMPARE(m_server->mobs().behaviour().tiersLastTick().idle, 30);
        QVERIFY(tickUntil(QcBeeRules::stingDeathTicks + 100, [this] { return bees() == 0; }));
    }

    void beesWithPollenGrowCrops()
    {
        // A bee with pollen over a field now and then makes the crop below it grow by a stage.
        joinDay();
        const QcBlockDefinition &wheat = m_content->block(id("qtcraft:wheat_crop"));
        const QString first = m_content->property(id("qtcraft:wheat_crop"), wheat.crop.property);
        for (int dx = -3; dx <= 3; ++dx) {
            for (int dz = -3; dz <= 3; ++dz) {
                m_server->world().setBlock(m_feet.offset(dx, -1, dz), id("qtcraft:farmland"));
                m_server->world().setBlock(m_feet.offset(dx, 0, dz), id("qtcraft:wheat_crop"));
            }
        }
        const auto grown = [&] {
            int count = 0;
            for (int dx = -3; dx <= 3; ++dx) {
                for (int dz = -3; dz <= 3; ++dz) {
                    count += m_content->property(*m_server->world().blockAt(m_feet.offset(dx, 0, dz)), wheat.crop.property) != first ? 1 : 0;
                }
            }
            return count;
        };
        const quint32 id = spawn({0.0, 0.0, 0.0});
        mob(id)->bee->pollen = true;
        QVERIFY(tickUntil(400, [&] { return mob(id)->bee->cropsGrown > 0; }));
        QCOMPARE(grown(), mob(id)->bee->cropsGrown);
    }

    void honeyCuresPoison()
    {
        joinDay();
        // Honey is taken at full hunger too (the role model's honey bottle is always drinkable).
        QVERIFY(QcServerEffects::givePlayer(*m_content, player(), {poison, 1, 600}));
        QCOMPARE(player().hunger.food(), QcHunger::maxFood);
        chat(u"/give honey_bottle"_s);
        hold("qtcraft:honey_bottle");
        send(QcMsg::ConsumeItem{});
        QVERIFY(player().effects.find(poison) == nullptr);
        QCOMPARE(player().hunger.food(), QcHunger::maxFood);
        QCOMPARE(countOf(item("qtcraft:honey_bottle")), 0);
        QCOMPARE(countOf(item("qtcraft:glass_bottle")), 1);
    }

    void beesFollowFlowersAndBreed()
    {
        joinDay();
        chat(u"/give poppy 2"_s);
        hold("qtcraft:poppy");
        const quint32 far = spawn({3.0, 0.0, 3.0});
        const auto distance = [&] { return mob(far) ? (mob(far)->motion.position - player().motion.position).length() : 100.0; };
        QVERIFY(distance() > 4.0);
        QVERIFY(tickUntil(200, [&] { return distance() < QcBeeRules::followDistance + 1.0; }));

        const quint32 other = spawn({1.5, 0.0, 1.0});
        QVERIFY(mob(far) && mob(other));
        mob(far)->motion.position = player().motion.position + QcVec3{1.5, 0.0, -1.0};
        send(QcMsg::UseEntity{far});
        send(QcMsg::UseEntity{other});
        QCOMPARE(countOf(item("qtcraft:poppy")), 0);
        QVERIFY(tickUntil(600, [this] { return bees() == 3; }));
    }

    void aBeeInLoveWithoutAPartnerWanders()
    {
        // No other bee in love within reach: it wanders (changing direction now and then) instead
        // of flying off after nothing.
        joinDay();
        const quint32 lonely = spawn({2.0, 0.0, 2.0});
        mob(lonely)->love = 30.0;
        QList<QcVec3> directions;
        for (int tick = 0; tick < 200 && mob(lonely); ++tick) {
            ticks(1);
            const QcVec3 direction = mob(lonely)->wanderDirection;
            if (directions.isEmpty() || (directions.constLast() - direction).length() > 1e-6) {
                directions.append(direction);
            }
        }
        QVERIFY(mob(lonely));
        QVERIFY(mob(lonely)->love > 0.0);
        QVERIFY2(directions.size() >= 2, "the bee never wandered");
    }

    void hivesAndBeesSurviveSaving()
    {
        QcBlockEntityRecord record;
        record.chunk = {0, 0};
        QcHiveBee bee{.pollen = true, .health = 7.5, .growUp = 30.0, .ticksInHive = 120, .minTicks = 2400, .name = u"Maja"_s};
        record.hives = {{.pos = {3, 64, 5}, .bees = {bee, QcHiveBee{}}}};
        QcLoadWarnings warnings;
        const QcResult<QcBlockEntityRecord> read = QcBlockEntityCodec::decode(QcBlockEntityCodec::encode(record, *m_content), {0, 0}, *m_content, warnings);
        QVERIFY(read.has_value());
        QCOMPARE(read->hives, record.hives);

        QcEntityRecord entities;
        entities.chunk = {0, 0};
        QcMobManager::Stored stored{.type = beeType(), .position = {8.5, 65.0, 8.5}, .health = 9.0, .villager = std::nullopt, .uid = 12};
        stored.bee = QcBeeRecord{.hive = QcBlockPos{3, 64, 5}, .pollen = true, .stung = false, .cropsGrown = 4, .stayOutTicks = 50};
        entities.creatures = {{stored, 0}};
        const QcResult<QcEntityRecord> back = QcEntityCodec::decode(QcEntityCodec::encode(entities, *m_content), {0, 0}, *m_content, warnings);
        QVERIFY(back.has_value());
        QCOMPARE(back->creatures.size(), 1);
        QCOMPARE(back->creatures.front().entry.bee, stored.bee);

        // The data a silk-touched hive's item carries.
        QByteArray bytes;
        QDataStream out(&bytes, QIODevice::WriteOnly);
        const QcHiveData data{.honeyLevel = 4, .bees = {bee}};
        data.write(out);
        QDataStream in(bytes);
        QCOMPARE(QcHiveData::read(in, QcItemData::maxNameLength), std::optional(data));
    }

    void wildNestsHoldTwoOrThreeBees()
    {
        // Fixed seeds and one drawn for this run (decision E-846).
        for (const qint64 seed : {qint64{981}, qint64{4711}, QcTestUtil::randomSeed()}) {
            QRandomGenerator random(static_cast<quint32>(seed));
            for (int i = 0; i < 50; ++i) {
                const QList<QcHiveBee> wild = QcServerBees::wildBees(random);
                QVERIFY(wild.size() >= QcBeeRules::wildBeesMin && wild.size() <= QcBeeRules::wildBeesMax);
                QVERIFY(std::ranges::all_of(wild, [](const QcHiveBee &bee) { return bee.ticksInHive < QcBeeRules::minTicksWithoutPollen; }));
            }
        }
    }
};

QTEST_GUILESS_MAIN(TestBees)
#include "test_bees.moc"
