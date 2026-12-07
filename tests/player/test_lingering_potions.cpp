// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/effects/QcPotionParser.h"
#include "common/content/registry/QcContentSerializer.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcProtocol.h"
#include "fixtures/QcMachineFixture.h"
#include "server/dimensions/QcServerDimension.h"
#include "server/machines/QcBrewingRules.h"

#include <QJsonArray>
#include <QJsonObject>

using namespace Qt::StringLiterals;

// Lingering potions (decisions E-1400 to E-1404): shade breath caught in a glass bottle near the
// dragon's clouds, brewed with splash potions into lingering potions that leave its bottle, and the
// cloud a thrown lingering potion leaves with the role model's numbers; the colour of the liquid
// that reaches the client for the cloud's particles (decision E-1407).
class TestLingeringPotions : public QcMachineFixture
{
    Q_OBJECT

private:
    static constexpr int brewTicks = static_cast<int>(20.0 * QcPhysics::tickRate);

    QcServerClient &player() { return *m_server->entities().clients().front(); }
    QcProjectileManager &projectiles() { return m_server->entities().projectiles(); }

    // The floor point in the middle of local cell (x, 0, z).
    QcVec3 floorAt(int x, int z) const
    {
        const QcBlockPos cell = at(x, 0, z);
        return {cell.x + 0.5, static_cast<double>(cell.y), cell.z + 0.5};
    }

    // A pig standing at local (x, 0, z).
    quint32 pigAt(int x, int z)
    {
        return m_server->entities().creatures().spawn(*m_content->mobKind(u"qtcraft:pig"_s), floorAt(x, z), m_server->entities().newId());
    }

    // A cloud of the kind `type` of `shooter` lying at local (x, 0, z); returns its id.
    quint32 cloudAt(const QString &type, int x, int z, quint32 shooter = 0)
    {
        const quint32 id = m_server->entities().newId();
        const QcProjectileManager::Launch launch{.shooter = shooter, .type = type, .position = floorAt(x, z), .velocity = {}, .pickup = QcProjectilePickup::Never, .damageFactor = 1.0, .transient = true, .target = {}, .homingTarget = 0};
        return projectiles().launch(launch, id) ? id : 0;
    }

    // The ticks of the effect `name` in `effects`; 0 without it.
    static int ticksIn(const QList<QcStatusEffect> &effects, const QString &name)
    {
        const auto it = std::ranges::find_if(effects, [&name](const QcStatusEffect &effect) { return effect.name == name; });
        return it == effects.end() ? 0 : it->ticksLeft;
    }

    int ticksOn(quint32 mob, const QString &name) const
    {
        const QcCreature *creature = m_server->entities().creatures().find(mob);
        return creature && creature->effects ? ticksIn(creature->effects->all(), name) : 0;
    }

    // Ticks until `done` holds, at most `limit` ticks; returns whether it did.
    bool tickUntil(const std::function<bool()> &done, int limit)
    {
        for (int i = 0; i < limit && !done(); ++i) {
            ticks(1);
        }
        return done();
    }

    // The base content with `potion` as the file of a mod's potion.
    static std::shared_ptr<QcContentRegistry> contentWith(const QJsonObject &potion)
    {
        auto content = std::make_shared<QcContentRegistry>();
        if (!QcBaseContent::loadInto(*content)) {
            QcTestUtil::failCase(QStringLiteral("cannot load the base content"));
        }
        content->potionCatalog().registerPotion(*QcPotionParser::parsePotion(potion, u"mod"_s));
        static_cast<void>(content->finish());
        return content;
    }

    // The liquid colour of the item `name` of `content`; none for an unknown item.
    static std::optional<quint32> liquidOf(const QcContentRegistry &content, const QString &name)
    {
        const std::optional<QcItemId> id = content.itemId(name);
        return id ? content.item(*id).liquidColour : std::nullopt;
    }

    // The player stands at local (x, 0, z) with `held` in his hand.
    void holdAt(int x, int z, const QcItemStack &held)
    {
        player().motion.position = floorAt(x, z);
        player().inventory.setSlot(player().inventory.selectedHotbarSlot(), held);
    }

private slots:
    void init() { buildArea(); }

    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void theCloudHasTheNumbersOfTheRoleModel()
    {
        const QcProjectileDefinition *cloud = m_content->projectile(u"qtcraft:poison_lingering_potion_cloud"_s);
        QVERIFY(cloud && cloud->linger);
        const QcLingerDefinition &linger = *cloud->linger;
        QCOMPARE(linger.radius, 3.0);
        QCOMPARE(linger.waitSeconds, 0.5);
        QCOMPARE(linger.seconds, 30.0);
        QCOMPARE(linger.reapplySeconds, 1.0);
        QCOMPARE(linger.radiusOnUse, -0.5);
        QCOMPARE(linger.strength, 0.5);
        QCOMPARE(linger.height, 0.5);
        QVERIFY(!linger.sparesShooter);
        QVERIFY(linger.bottle.isEmpty());
        // It shrinks to nothing over its 30 s; it goes once it is below half a block.
        QCOMPARE(linger.radiusAt(0.5 + 15.0), 1.5);
        QVERIFY(linger.lasts(0.5 + 24.9, 0.0));
        QVERIFY(!linger.lasts(0.5 + 25.1, 0.0));
        QCOMPARE(linger.effects.size(), 1);
        QCOMPARE(linger.effects.constFirst().seconds, 45.0 / 4.0);

        // Every lingering potion has its cloud, a base without effects an empty one.
        for (const QcPotionDefinition &potion : m_content->potionCatalog().potions()) {
            const std::optional<QcItemId> bottle = m_content->potionCatalog().itemOf(potion.name, QcPotionForm::Lingering);
            const QcProjectileDefinition *thrown = bottle ? m_content->projectile(m_content->item(*bottle).name) : nullptr;
            QCOMPARE(thrown != nullptr, potion.hasForm(QcPotionForm::Lingering));
            if (thrown) {
                QVERIFY2(m_content->projectile(thrown->leaves) && m_content->projectile(thrown->leaves)->linger, qPrintable(potion.name));
                QCOMPARE(m_content->projectile(thrown->leaves)->linger->effects.size(), potion.effects.size());
            }
        }
    }

    // A potion of several effects takes the mean of their colours weighted by level (the role
    // model's amplifier + 1), its bottle's texture and its arrow too; without effects water blue.
    void aMixedPotionTakesTheWeightedColour()
    {
        // The turtle master: slowness IV (#5a6c81) and resistance III (#99453a).
        const QJsonArray effects{QJsonObject{{u"effect"_s, u"qtcraft:slowness"_s}, {u"seconds"_s, 20}, {u"level"_s, 4}},
                                 QJsonObject{{u"effect"_s, u"qtcraft:resistance"_s}, {u"seconds"_s, 20}, {u"level"_s, 3}}};
        const std::shared_ptr<QcContentRegistry> turtle = contentWith({{u"name"_s, u"turtle_master"_s}, {u"effects"_s, effects}});
        // Each channel (4 · c₁ + 3 · c₂) / 7, rounded down: 0x75, 0x5b, 0x62.
        constexpr quint32 mixed = 0x755b62;
        for (const char *name : {"mod:turtle_master_potion", "mod:turtle_master_splash_potion", "mod:turtle_master_lingering_potion", "mod:turtle_master_tipped_arrow"}) {
            QCOMPARE(liquidOf(*turtle, QString::fromLatin1(name)), std::optional<quint32>(mixed));
        }
        const QcTextureDefinition *texture = turtle->assets().texture(u"mod:turtle_master_lingering_potion"_s);
        QVERIFY(texture);
        QCOMPARE(texture->procedural.value(u"secondary"_s).toString(), u"#755b62"_s);

        const std::shared_ptr<QcContentRegistry> plain = contentWith({{u"name"_s, u"plain"_s}});
        QCOMPARE(liquidOf(*plain, u"mod:plain_lingering_potion"_s), std::optional<quint32>(0x385dc6));
        // One effect: its colour; a potion's own colour wins; no liquid in the dragon's breath.
        QCOMPARE(liquidOf(*m_content, u"qtcraft:regeneration_lingering_potion"_s), std::optional<quint32>(0xcd5cab));
        QCOMPARE(liquidOf(*m_content, u"qtcraft:poison_lingering_potion"_s), std::optional<quint32>(0x4e9331));
        QVERIFY(liquidOf(*m_content, u"qtcraft:awkward_potion"_s).has_value());
        QVERIFY(!liquidOf(*m_content, u"qtcraft:shade_breath"_s).has_value());
    }

    // The colour reaches the client with the content (protocol 118).
    void theLiquidColourGoesWithTheContent()
    {
        QVERIFY(QcProtocol::version >= 118u);
        QByteArray bytes;
        {
            QDataStream out(&bytes, QIODevice::WriteOnly);
            QcContentSerializer::write(*m_content, out);
        }
        QDataStream in(bytes);
        const QcResult<QcContentRegistry> copy = QcContentSerializer::read(in);
        QVERIFY(copy.has_value());
        QCOMPARE(liquidOf(*copy, u"qtcraft:regeneration_lingering_potion"_s), std::optional<quint32>(0xcd5cab));
        QCOMPARE(liquidOf(*copy, u"qtcraft:poison_tipped_arrow"_s), std::optional<quint32>(0x4e9331));
        QVERIFY(!liquidOf(*copy, u"qtcraft:shade_breath"_s).has_value());
        QVERIFY(!liquidOf(*copy, u"qtcraft:stone"_s).has_value());
    }

    void aThrownLingeringPotionLeavesACloud()
    {
        const QcVec3 above = floorAt(4, 4) + QcVec3{0.0, 2.0, 0.0};
        QVERIFY(m_server->systems().projectiles.launch({0, u"qtcraft:speed_lingering_potion"_s, above, {0.0, -6.0, 0.0}}));
        QVERIFY(tickUntil([&] { return projectiles().all().size() == 1 && projectiles().all().front().type.endsWith(u"_cloud"_s); }, 40));
        const QcProjectile &cloud = projectiles().all().front();
        QCOMPARE(cloud.type, u"qtcraft:speed_lingering_potion_cloud"_s);
        QVERIFY(cloud.transient);
        QVERIFY(std::abs(cloud.motion.position.y - floorAt(4, 4).y) < 0.5);
    }

    void aBodyInTheCloudGetsAQuarterOfTheTimeAndTheCloudShrinks()
    {
        const quint32 pig = pigAt(4, 4);
        const quint32 cloud = cloudAt(u"qtcraft:speed_lingering_potion_cloud"_s, 4, 4);
        QVERIFY(cloud != 0);
        // Nothing during the wait of half a second.
        ticks(8);
        QCOMPARE(ticksOn(pig, u"qtcraft:speed"_s), 0);

        QVERIFY(tickUntil([&] { return ticksOn(pig, u"qtcraft:speed"_s) > 0; }, 10));
        // 180 s for the drink, a quarter in the cloud.
        QVERIFY(ticksOn(pig, u"qtcraft:speed"_s) > 890);
        QCOMPARE(projectiles().find(cloud)->shrunk, 0.5);

        // Again only after a second.
        ticks(15);
        QCOMPARE(projectiles().find(cloud)->shrunk, 0.5);
        ticks(10);
        QCOMPARE(projectiles().find(cloud)->shrunk, 1.0);
    }

    // The projectiles tick once in each open dimension; with a second one open a cloud still
    // reaches a body only once a second (decision E-1556).
    void aCloudRepeatsOncePerSecondWithTwoDimensionsOpen()
    {
        // The pass of a dimension runs only while it has projectiles: a cloud there too.
        const QcResult<QcServerDimension *> nether = m_server->openDimension(u"qtcraft:nether"_s);
        QVERIFY(nether);
        (*nether)->world().loadChunk({0, 0});
        const QcProjectileManager::Launch there{.shooter = 0, .type = u"qtcraft:speed_lingering_potion_cloud"_s, .position = {8.5, 70.0, 8.5}, .velocity = {}, .pickup = QcProjectilePickup::Never, .damageFactor = 1.0, .transient = true, .target = {}, .homingTarget = 0};
        QVERIFY((*nether)->entities().projectiles().launch(there, m_server->entities().newId()));
        static_cast<void>(pigAt(4, 4));
        const quint32 cloud = cloudAt(u"qtcraft:speed_lingering_potion_cloud"_s, 4, 4);
        QVERIFY(cloud != 0);
        QVERIFY(tickUntil([&] { return projectiles().find(cloud)->shrunk > 0.0; }, 20));
        QCOMPARE(projectiles().find(cloud)->shrunk, 0.5);
        ticks(15);
        QCOMPARE(projectiles().find(cloud)->shrunk, 0.5);
        ticks(10);
        QCOMPARE(projectiles().find(cloud)->shrunk, 1.0);
        QCOMPARE((*nether)->entities().projectiles().all().size(), 1);
    }

    void instantEffectsActAtHalfStrength()
    {
        const quint32 pig = pigAt(4, 4);
        QVERIFY(cloudAt(u"qtcraft:harming_lingering_potion_cloud"_s, 4, 4) != 0);
        const auto health = [&] { return m_server->entities().creatures().find(pig)->health; };
        QVERIFY(tickUntil([&] { return health() < 10.0; }, 30));
        // Harming I deals 6, the cloud half of it.
        QCOMPARE(health(), 7.0);
    }

    void theThrowerStandsInHisCloudToo()
    {
        holdAt(4, 4, {});
        QVERIFY(cloudAt(u"qtcraft:regeneration_lingering_potion_cloud"_s, 4, 4, player().id) != 0);
        QVERIFY(tickUntil([&] { return ticksIn(player().effects.all(), u"qtcraft:regeneration"_s) > 0; }, 30));
        QVERIFY(ticksIn(player().effects.all(), u"qtcraft:regeneration"_s) > 200);
    }

    void aCloudThatShrankTooSmallGoes()
    {
        const quint32 cloud = cloudAt(u"qtcraft:speed_lingering_potion_cloud"_s, 4, 4);
        ticks(2);
        QVERIFY(projectiles().find(cloud));
        projectiles().find(cloud)->shrunk = 2.6;
        ticks(2);
        QVERIFY(!projectiles().find(cloud));
    }

    void aGlassBottleCatchesTheDragonsBreath()
    {
        const quint32 cloud = cloudAt(u"qtcraft:shade_breath_perched"_s, 2, 4);
        // Five blocks off the middle of a cloud of radius five: the bottle reaches it.
        holdAt(9, 4, stack("qtcraft:glass_bottle", 2));
        send(QcMsg::ConsumeItem{});
        QCOMPARE(player().inventory.countOf(item("qtcraft:shade_breath")), 1);
        QCOMPARE(player().inventory.countOf(item("qtcraft:glass_bottle")), 1);
        QCOMPARE(projectiles().find(cloud)->shrunk, 0.5);

        ticks(5);
        const QcAdvancementDefinition *mint = m_content->advancements().find(u"qtcraft:bottled_breath"_s);
        QVERIFY(mint && player().advancements.progress.isDone(*mint));
        QCOMPARE(mint->parent, u"qtcraft:kill_dragon"_s);
    }

    void onlyTheDragonsCloudsFillABottle()
    {
        QVERIFY(cloudAt(u"qtcraft:speed_lingering_potion_cloud"_s, 4, 4) != 0);
        holdAt(5, 4, stack("qtcraft:glass_bottle", 1));
        send(QcMsg::ConsumeItem{});
        QCOMPARE(player().inventory.countOf(item("qtcraft:glass_bottle")), 1);
        QCOMPARE(player().inventory.countOf(item("qtcraft:shade_breath")), 0);

        // Too far from the dragon's cloud, nothing either.
        QVERIFY(cloudAt(u"qtcraft:shade_breath"_s, 0, 0) != 0);
        holdAt(9, 9, stack("qtcraft:glass_bottle", 1));
        send(QcMsg::ConsumeItem{});
        QCOMPARE(player().inventory.countOf(item("qtcraft:shade_breath")), 0);
    }

    void shadeBreathBrewsLingeringPotionsAndLeavesItsBottle()
    {
        put(0, 0, 0, u"brewing_stand"_s);
        fill(0, 0, 0, {stack("qtcraft:shade_breath", 1), stack("qtcraft:ember_dust", 1), stack("qtcraft:speed_splash_potion", 1), stack("qtcraft:poison_splash_potion", 1), stack("qtcraft:speed_potion", 1)});
        ticks(brewTicks + 3);
        QCOMPARE(countIn(0, 0, 0, "qtcraft:speed_lingering_potion"), 1);
        QCOMPARE(countIn(0, 0, 0, "qtcraft:poison_lingering_potion"), 1);
        QCOMPARE(countIn(0, 0, 0, "qtcraft:speed_potion"), 1);
        QCOMPARE(slotsAt(0, 0, 0)[QcBrewingRules::ingredientSlot].item, item("qtcraft:glass_bottle"));
        QCOMPARE(slotsAt(0, 0, 0)[QcBrewingRules::ingredientSlot].count, 1);
    }

    void withMoreBreathLeftTheBottleDropsOut()
    {
        put(2, 0, 2, u"brewing_stand"_s);
        fill(2, 0, 2, {stack("qtcraft:shade_breath", 3), stack("qtcraft:ember_dust", 1), stack("qtcraft:speed_splash_potion", 1), {}, {}});
        ticks(brewTicks + 3);
        QCOMPARE(countIn(2, 0, 2, "qtcraft:speed_lingering_potion"), 1);
        QCOMPARE(countIn(2, 0, 2, "qtcraft:shade_breath"), 2);
        QCOMPARE(droppedCount(item("qtcraft:glass_bottle")), 1);
    }
};

QTEST_GUILESS_MAIN(TestLingeringPotions)
#include "test_lingering_potions.moc"
