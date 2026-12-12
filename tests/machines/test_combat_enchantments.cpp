// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/recipes/QcLootTables.h"
#include "common/enchanting/QcArmourEnchanting.h"
#include "common/enchanting/QcCombatEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/enchanting/QcEnchantingTable.h"
#include "common/enchanting/QcLootEnchanting.h"
#include "common/gameplay/QcAirSupply.h"
#include "common/gameplay/QcMining.h"
#include "common/physics/QcPhysics.h"
#include "fixtures/QcTestUtil.h"
#include "fixtures/QcTestWorld.h"
#include "machines/QcEnchantingFixture.h"
#include "server/mobs/QcMobManager.h"

#include <QSet>

#include <cmath>

using namespace Qt::StringLiterals;

// The melee and armour enchantments like the reference (decisions E-1470..E-1474): their values
// and conflicts, what the table and random loot offer, the pure rules of each, the movement ones
// stepped in the shared physics, and in the server the extra damage against undead and arthropods,
// bane's slowness, fire aspect, knockback, the sweep, thorns, respiration, aqua affinity and frost
// walker on magma.
class TestCombatEnchantments : public QcEnchantingFixture
{
    Q_OBJECT

private:
    const QcEnchantmentDefinition &enchantment(const QString &name) const
    {
        const QcEnchantmentDefinition *found = m_content->enchantment(u"qtcraft:"_s + name);
        if (!found) {
            QcTestUtil::failCase(u"no enchantment "_s + name);
        }
        return *found;
    }

    QcBlockId block(const char *name) const { return *m_content->stateId(QString::fromLatin1(name)); }

    // Puts a fresh `tool` with `enchantments` into the selected hotbar slot (on the server only).
    void holdWith(const char *tool, QList<QcEnchantment> enchantments = {})
    {
        player().inventory.setSlot(player().inventory.selectedHotbarSlot(), stackOf(tool, std::move(enchantments)));
    }

    // What one blow of the held item did to a fresh creature of `name` two blocks east.
    struct Blow
    {
        quint32 mob = 0;
        double healthLost = 0.0;
        double push = 0.0;
    };

    Blow strike(const QString &name)
    {
        const QcVec3 at{m_feet.x + 2.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        const quint32 mob = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:"_s + name), at, m_server->entities().newId());
        m_server->mobs().find(mob)->noAi = true;
        const double before = m_server->mobs().find(mob)->health;
        player().attackCooldown = 0.0;
        send(QcMsg::AttackEntity{mob});
        const QcCreature *struck = m_server->mobs().find(mob);
        if (!struck) {
            QcTestUtil::failCase(u"the blow killed the "_s + name);
            return {};
        }
        const QcVec3 velocity = struck->motion.velocity;
        return {mob, before - struck->health, std::hypot(velocity.x, velocity.z)};
    }

    // The ticks of fire a blow with fire aspect of `level` left on a cow.
    int burnOfBlow(int level)
    {
        holdWith("qtcraft:iron_sword", {{u"qtcraft:fire_aspect"_s, level}});
        const Blow blow = strike(u"cow"_s);
        const int burning = m_server->mobs().find(blow.mob)->burnTicks;
        m_server->mobs().remove(blow.mob);
        return burning;
    }

    // Glass walls and ceiling around the cells at `cell` and above, both filled with water.
    void flood(QcBlockPos cell)
    {
        for (int dy = 0; dy <= 2; ++dy) {
            for (const QcBlockPos side : {cell.offset(1, dy, 0), cell.offset(-1, dy, 0), cell.offset(0, dy, 1), cell.offset(0, dy, -1)}) {
                m_server->world().setBlock(side, block("qtcraft:glass"));
            }
        }
        m_server->world().setBlock(cell.offset(0, 2, 0), block("qtcraft:glass"));
        m_server->world().setBlock(cell, block("qtcraft:water"));
        m_server->world().setBlock(cell.offset(0, 1, 0), block("qtcraft:water"));
    }

    // Whether the glass at eye height east breaks with the held pickaxe in the time it takes dry.
    bool minesInDryTime()
    {
        const QcBlockPos pos = m_feet.offset(1, 1, 0);
        const QcItemDefinition *tool = &m_content->item(player().inventory.selectedStack().item);
        const double seconds = QcMining::breakSeconds(m_content->block(block("qtcraft:glass")), tool);
        send(QcMsg::StartMining{pos});
        ticks(static_cast<int>(std::ceil(seconds * QcPhysics::tickRate)) + 1);
        send(QcMsg::FinishMining{pos});
        const bool broken = *m_server->world().blockAt(pos) == qcAirBlockId;
        m_server->world().setBlock(pos, block("qtcraft:glass"));
        return broken;
    }

    // A floor of `floor` at y 64 on stone (water two cells deep above it when `water`), the start
    // at (0.5, 65, 0.5).
    QcTestWorld floorWorld(const char *floor, bool water = false) const
    {
        QcTestWorld world(*m_content);
        world.fillBox({-60, 63, -20}, {60, 63, 20}, block("qtcraft:stone"));
        world.fillBox({-60, 64, -20}, {60, 64, 20}, block(floor));
        if (water) {
            world.fillBox({-60, 65, -20}, {60, 66, 20}, block("qtcraft:water"));
        }
        return world;
    }

    // The speed east after walking (or sneaking) for 60 ticks from a standstill with `worn`.
    static double walkedSpeed(const QcBlockAccess &world, QcWornEnchantments worn, bool sneak)
    {
        QcEntityMotion motion;
        motion.position = {0.5, 65.0, 0.5};
        motion.onGround = true;
        QcPlayerInput east;
        east.yaw = 90.0f;
        east.forward = 1.0f;
        east.sneak = sneak;
        east.worn = worn;
        for (int tick = 0; tick < 60; ++tick) {
            motion.stepPlayer(east, world, QcPhysics::tickDuration, QcMovement::Walk);
        }
        return motion.velocity.x;
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // Values of the reference (1.21): levels, weights, power ranges, items, table items, treasure.
    void valuesLikeTheReference()
    {
        struct Expected
        {
            const char *name;
            int maxLevel;
            int weight;
            int minPower;
            int perLevel;
            int spread;
            const char *items;
            bool treasure;
        };
        static constexpr std::array<Expected, 17> expected{{
            {"sharpness", 5, 10, 1, 11, 20, "weapon", false},
            {"smite", 5, 5, 5, 8, 20, "weapon", false},
            {"bane_of_arthropods", 5, 5, 5, 8, 20, "weapon", false},
            {"knockback", 2, 5, 5, 20, 50, "weapon", false},
            {"fire_aspect", 2, 2, 10, 20, 50, "weapon", false},
            {"sweeping_edge", 3, 2, 5, 9, 15, "weapon", false},
            {"protection", 4, 10, 1, 11, 11, "armour", false},
            {"fire_protection", 4, 5, 10, 8, 8, "armour", false},
            {"blast_protection", 4, 2, 5, 8, 8, "armour", false},
            {"projectile_protection", 4, 5, 3, 6, 6, "armour", false},
            {"thorns", 3, 1, 10, 20, 50, "armour", false},
            {"respiration", 3, 2, 10, 10, 30, "armour_head", false},
            {"aqua_affinity", 1, 2, 1, 0, 40, "armour_head", false},
            {"depth_strider", 3, 2, 10, 10, 15, "armour_feet", false},
            {"frost_walker", 2, 2, 10, 10, 15, "armour_feet", true},
            {"soul_speed", 3, 1, 10, 10, 15, "armour_feet", true},
            {"swift_sneak", 3, 1, 25, 25, 50, "armour_legs", true},
        }};
        for (const Expected &one : expected) {
            const QcEnchantmentDefinition &definition = enchantment(QString::fromLatin1(one.name));
            QVERIFY2(definition.maxLevel == one.maxLevel, one.name);
            QVERIFY2(definition.weight == one.weight, one.name);
            QVERIFY2(definition.minPower == one.minPower, one.name);
            QVERIFY2(definition.powerPerLevel == one.perLevel, one.name);
            QVERIFY2(definition.powerSpread == one.spread, one.name);
            QVERIFY2(definition.items.contains(QString::fromLatin1(one.items)), one.name);
            QVERIFY2(definition.treasure == one.treasure, one.name);
            QVERIFY2(!definition.curse, one.name);
            const bool fromLoot = QByteArrayView(one.name) != "soul_speed" && QByteArrayView(one.name) != "swift_sneak";
            QVERIFY2(definition.randomLoot == fromLoot, one.name);
        }
    }

    // Damage enchantments, protections and depth strider with frost walker exclude each other;
    // the items each goes on.
    void conflictsAndItems()
    {
        const QStringList damage{u"sharpness"_s, u"smite"_s, u"bane_of_arthropods"_s};
        const QStringList protections{u"protection"_s, u"fire_protection"_s, u"blast_protection"_s, u"projectile_protection"_s};
        for (const QStringList &family : {damage, protections}) {
            for (const QString &one : family) {
                for (const QString &other : family) {
                    QVERIFY2(one == other || QcEnchanting::conflict(enchantment(one), enchantment(other)), qPrintable(one + u' ' + other));
                }
            }
        }
        QVERIFY(QcEnchanting::conflict(enchantment(u"depth_strider"_s), enchantment(u"frost_walker"_s)));
        QVERIFY(!QcEnchanting::conflict(enchantment(u"thorns"_s), enchantment(u"protection"_s)));
        QVERIFY(!QcEnchanting::conflict(enchantment(u"knockback"_s), enchantment(u"fire_aspect"_s)));

        // Thorns goes on all armour, from the table on chestplates only; an axe takes smite.
        QCOMPARE(enchantment(u"thorns"_s).tableItems, QStringList{u"armour_chest"_s});
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"thorns"_s), m_content->item(item("qtcraft:iron_boots"))));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"smite"_s), m_content->item(item("qtcraft:iron_axe"))));
        QVERIFY(!QcEnchanting::appliesTo(enchantment(u"knockback"_s), m_content->item(item("qtcraft:iron_axe"))));
        QVERIFY(!QcEnchanting::appliesTo(enchantment(u"respiration"_s), m_content->item(item("qtcraft:iron_boots"))));
        QVERIFY(QcEnchanting::appliesTo(enchantment(u"swift_sneak"_s), m_content->item(item("qtcraft:iron_leggings"))));
    }

    // The table offers the weapon and armour enchantments, never the treasures; enchanted loot
    // with treasures may give frost walker, but soul speed and swift sneak only where a table
    // names them (decision E-1470).
    void tableAndLootLeaveOutTheTreasures()
    {
        QSet<QString> table;
        QSet<QString> treasureLoot;
        // Low costs too: projectile protection reaches a power of 27 at most.
        for (quint32 seed = 0; seed < 600; ++seed) {
            const int cost = seed % 2 == 0 ? 30 : 8;
            for (const char *name : {"qtcraft:diamond_sword", "qtcraft:diamond_boots", "qtcraft:diamond_helmet", "qtcraft:diamond_leggings"}) {
                const QList<QcEnchantment> offered = QcEnchantingTable::enchantmentsFor(*m_content, stackOf(name), cost, seed, false);
                for (const QcEnchantment &one : offered) {
                    table.insert(one.name);
                }
                const QList<QcEnchantment> treasures = QcEnchantingTable::enchantmentsFor(*m_content, stackOf(name), cost, seed, true);
                for (const QcEnchantment &one : treasures) {
                    treasureLoot.insert(one.name);
                }
            }
        }
        for (const QString &offered : {u"smite"_s, u"bane_of_arthropods"_s, u"knockback"_s, u"fire_aspect"_s, u"sweeping_edge"_s, u"respiration"_s,
                                       u"aqua_affinity"_s, u"depth_strider"_s, u"fire_protection"_s, u"projectile_protection"_s}) {
            QVERIFY2(table.contains(u"qtcraft:"_s + offered), qPrintable(offered));
        }
        for (const QString &treasure : {u"frost_walker"_s, u"soul_speed"_s, u"swift_sneak"_s}) {
            QVERIFY2(!table.contains(u"qtcraft:"_s + treasure), qPrintable(treasure));
        }
        QVERIFY(treasureLoot.contains(u"qtcraft:frost_walker"_s));
        QVERIFY(!treasureLoot.contains(u"qtcraft:soul_speed"_s));
        QVERIFY(!treasureLoot.contains(u"qtcraft:swift_sneak"_s));

        // Random loot: books never get the two; a table naming soul speed gives it, at 1 to 3.
        QSet<QString> books;
        for (quint32 seed = 0; seed < 2000; ++seed) {
            const QList<QcEnchantment> drawn = QcLootEnchanting::randomEnchantment(*m_content, stackOf("qtcraft:book"), {}, seed);
            for (const QcEnchantment &one : drawn) {
                books.insert(one.name);
            }
            const QList<QcEnchantment> named = QcLootEnchanting::randomEnchantment(*m_content, stackOf("qtcraft:golden_boots"), {u"qtcraft:soul_speed"_s}, seed);
            QCOMPARE(named.size(), 1);
            QCOMPARE(named.front().name, u"qtcraft:soul_speed"_s);
            QVERIFY(named.front().level >= 1 && named.front().level <= 3);
        }
        QVERIFY(books.contains(u"qtcraft:frost_walker"_s));
        QVERIFY(!books.contains(u"qtcraft:soul_speed"_s));
        QVERIFY(!books.contains(u"qtcraft:swift_sneak"_s));
        QVERIFY(!QcLootEnchanting::randomCandidate(enchantment(u"soul_speed"_s), m_content->item(item("qtcraft:diamond_helmet")), {u"qtcraft:soul_speed"_s}));

        // The bastion's soul speed book and boots name it.
        const QcLootTableDefinition *bastion = m_content->lootTables().find(u"qtcraft:bastion_other"_s);
        QVERIFY(bastion);
        int naming = 0;
        for (const QcLootTableDefinition::Pool &pool : bastion->pools) {
            for (const QcLootTableDefinition::Entry &entry : pool.entries) {
                naming += entry.enchant && entry.enchant->options == QStringList{u"qtcraft:soul_speed"_s} ? 1 : 0;
            }
        }
        QCOMPARE(naming, 2);
    }

    // The pure rules: damage per creature, bane's slowness, fire, the sweep's share.
    void meleeRules()
    {
        const QcMobDefinition &husk = m_content->mobs()[*m_content->mobKind(u"qtcraft:husk"_s)];
        const QcMobDefinition &spider = m_content->mobs()[*m_content->mobKind(u"qtcraft:spider"_s)];
        const QcMobDefinition &cow = m_content->mobs()[*m_content->mobKind(u"qtcraft:cow"_s)];
        QVERIFY(husk.undead && !husk.arthropod);
        QVERIFY(spider.arthropod && !spider.undead);
        for (const char *arthropod : {"cave_spider", "bee", "silverfish", "shade_mite"}) {
            QVERIFY2(m_content->mobs()[*m_content->mobKind(u"qtcraft:"_s + QString::fromLatin1(arthropod))].arthropod, arthropod);
        }
        const QcItemStack smite = stackOf("qtcraft:iron_sword", {{u"qtcraft:smite"_s, 5}});
        const QcItemStack bane = stackOf("qtcraft:iron_sword", {{u"qtcraft:bane_of_arthropods"_s, 3}});
        const QcItemStack sharp = stackOf("qtcraft:iron_sword", {{u"qtcraft:sharpness"_s, 5}});
        QCOMPARE(QcCombatEnchanting::damageBonus(*m_content, smite, husk), 12.5);
        QCOMPARE(QcCombatEnchanting::damageBonus(*m_content, smite, cow), 0.0);
        QCOMPARE(QcCombatEnchanting::damageBonus(*m_content, bane, spider), 7.5);
        QCOMPARE(QcCombatEnchanting::damageBonus(*m_content, bane, husk), 0.0);
        QCOMPARE(QcCombatEnchanting::damageBonus(*m_content, sharp, cow), 3.0);

        // Slowness IV for 1.5 s up to 1.5 s + 0.5 s per level above I.
        QCOMPARE(QcCombatEnchanting::baneSlownessTicks(0, 0.5), 0);
        QCOMPARE(QcCombatEnchanting::baneSlownessTicks(1, 0.99), 30);
        QCOMPARE(QcCombatEnchanting::baneSlownessTicks(5, 0.0), 30);
        QCOMPARE(QcCombatEnchanting::baneSlownessTicks(5, 0.999), 70);
        QCOMPARE(QcCombatEnchanting::fireTicks(2), 160);
        QCOMPARE(QcCombatEnchanting::sweepShare(0), 0.0);
        QCOMPARE(QcCombatEnchanting::sweepShare(1), 0.5);
        QCOMPARE(QcCombatEnchanting::sweepShare(3), 0.75);
    }

    // Protection points per cause (capped at 20), shorter burning, weaker blast push, the thorns
    // chance and damage, respiration's chance, mining under water.
    void armourRules()
    {
        using QcArmourEnchanting::Cause;
        QcEquipment worn;
        worn.at(QcEquipmentSlot::Head) = stackOf("qtcraft:iron_helmet", {{u"qtcraft:fire_protection"_s, 4}, {u"qtcraft:aqua_affinity"_s, 1}});
        worn.at(QcEquipmentSlot::Chest) = stackOf("qtcraft:iron_chestplate", {{u"qtcraft:blast_protection"_s, 4}});
        worn.at(QcEquipmentSlot::Legs) = stackOf("qtcraft:iron_leggings", {{u"qtcraft:projectile_protection"_s, 3}});
        worn.at(QcEquipmentSlot::Feet) = stackOf("qtcraft:iron_boots", {{u"qtcraft:protection"_s, 2}, {u"qtcraft:feather_falling"_s, 4}});
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::General), 2);
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::Fire), 10);
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::Blast), 10);
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::Projectile), 8);
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::Fall), 14);
        worn.at(QcEquipmentSlot::Chest) = stackOf("qtcraft:iron_chestplate", {{u"qtcraft:fire_protection"_s, 4}});
        worn.at(QcEquipmentSlot::Legs) = stackOf("qtcraft:iron_leggings", {{u"qtcraft:fire_protection"_s, 4}});
        QCOMPARE(QcArmourEnchanting::protectionPoints(*m_content, worn, Cause::Fire), 20);

        // Three pieces of fire protection IV: 12 levels shorten burning to nothing; blast IV
        // alone pushes 40 % less.
        QCOMPARE(QcArmourEnchanting::burnTicks(*m_content, worn, 160), 0);
        QcEquipment blast;
        blast.at(QcEquipmentSlot::Chest) = stackOf("qtcraft:iron_chestplate", {{u"qtcraft:blast_protection"_s, 4}});
        QVERIFY(std::abs(QcArmourEnchanting::blastPushShare(*m_content, blast) - 0.4) < 1e-9);
        QCOMPARE(QcArmourEnchanting::burnTicks(*m_content, blast, 160), 160);
        QCOMPARE(QcArmourEnchanting::blastPushShare(*m_content, QcEquipment{}), 1.0);

        QVERIFY(QcArmourEnchanting::thornsAnswer(3, 0.44));
        QVERIFY(!QcArmourEnchanting::thornsAnswer(3, 0.46));
        QVERIFY(!QcArmourEnchanting::thornsAnswer(0, 0.0));
        QCOMPARE(QcArmourEnchanting::thornsDamage(0.0), 1.0);
        QCOMPARE(QcArmourEnchanting::thornsDamage(0.999), 4.0);
        QVERIFY(QcArmourEnchanting::keepsAir(3, 0.74));
        QVERIFY(!QcArmourEnchanting::keepsAir(3, 0.76));
        QVERIFY(!QcArmourEnchanting::keepsAir(0, 0.0));

        // Under water a fifth of the speed, all of it with aqua affinity, the same on land.
        QCOMPARE(QcArmourEnchanting::miningFactor(*m_content, QcEquipment{}, true), 0.2);
        QCOMPARE(QcArmourEnchanting::miningFactor(*m_content, worn, true), 1.0);
        QCOMPARE(QcArmourEnchanting::miningFactor(*m_content, QcEquipment{}, false), 1.0);

        // The movement ones as the physics reads them.
        QcEquipment feet;
        feet.at(QcEquipmentSlot::Feet) = stackOf("qtcraft:iron_boots", {{u"qtcraft:depth_strider"_s, 2}, {u"qtcraft:soul_speed"_s, 3}});
        feet.at(QcEquipmentSlot::Legs) = stackOf("qtcraft:iron_leggings", {{u"qtcraft:swift_sneak"_s, 3}});
        const QcWornEnchantments movement = QcArmourEnchanting::movement(*m_content, feet);
        QCOMPARE(movement, (QcWornEnchantments{.depthStrider = 2, .soulSpeed = 3, .swiftSneak = 3}));
        QVERIFY(std::abs(movement.sneakingShare() - 0.75) < 1e-9);
        QVERIFY(std::abs(movement.waterGrip(true) - 2.0 / 3.0) < 1e-9);
        QVERIFY(std::abs(movement.waterGrip(false) - 1.0 / 3.0) < 1e-9);
        QVERIFY(std::abs(movement.soulSpeedFactor() - 1.615) < 1e-9);
    }

    // Swift sneak, depth strider and soul speed in the shared physics, ticked by hand.
    void movementInThePhysics()
    {
        const QcTestWorld stone = floorWorld("qtcraft:stone");
        const double sneaking = walkedSpeed(stone, {}, true);
        const double swift = walkedSpeed(stone, {.depthStrider = 0, .soulSpeed = 0, .swiftSneak = 3}, true);
        const double walking = walkedSpeed(stone, {}, false);
        QVERIFY2(std::abs(sneaking - QcPhysics::sneakSpeed) < 0.1, qPrintable(QString::number(sneaking)));
        QVERIFY2(std::abs(swift - 0.75 * QcPhysics::walkSpeed) < 0.15, qPrintable(QString::number(swift)));
        QVERIFY(std::abs(walkedSpeed(stone, {.depthStrider = 3, .soulSpeed = 3, .swiftSneak = 0}, false) - walking) < 1e-9);

        // On the floor of water: depth strider III walks as fast as on land.
        const QcTestWorld water = floorWorld("qtcraft:stone", true);
        const double wading = walkedSpeed(water, {}, false);
        const double striding = walkedSpeed(water, {.depthStrider = 3, .soulSpeed = 0, .swiftSneak = 0}, false);
        QVERIFY2(striding > 1.5 * wading, qPrintable(u"%1 %2"_s.arg(wading).arg(striding)));
        QVERIFY2(striding > 0.8 * walking, qPrintable(QString::number(striding)));

        // Soul sand slows, soul speed III makes it faster than walking on stone.
        const QcTestWorld soul = floorWorld("qtcraft:soul_sand");
        const double slowed = walkedSpeed(soul, {}, false);
        const double quick = walkedSpeed(soul, {.depthStrider = 0, .soulSpeed = 3, .swiftSneak = 0}, false);
        QVERIFY2(slowed < 0.6 * walking, qPrintable(QString::number(slowed)));
        QVERIFY2(quick > 1.4 * walking, qPrintable(QString::number(quick)));
        QVERIFY(std::abs(walkedSpeed(floorWorld("qtcraft:soul_soil"), {.depthStrider = 0, .soulSpeed = 1, .swiftSneak = 0}, false) - 1.405 * walking) < 0.2);
    }

    // Smite against the undead, bane of arthropods against a spider with its slowness.
    void smiteAndBaneInTheServer()
    {
        join();
        holdWith("qtcraft:iron_sword");
        const Blow plain = strike(u"husk"_s);
        m_server->mobs().remove(plain.mob);
        holdWith("qtcraft:iron_sword", {{u"qtcraft:smite"_s, 2}});
        const Blow smitten = strike(u"husk"_s);
        QVERIFY2(std::abs(smitten.healthLost - plain.healthLost - 5.0) < 0.01, qPrintable(u"%1 %2"_s.arg(plain.healthLost).arg(smitten.healthLost)));
        m_server->mobs().remove(smitten.mob);
        // Smite does nothing to a cow.
        const Blow cow = strike(u"cow"_s);
        QVERIFY(std::abs(cow.healthLost - plain.healthLost) < 0.01);
        m_server->mobs().remove(cow.mob);

        holdWith("qtcraft:iron_sword", {{u"qtcraft:bane_of_arthropods"_s, 1}});
        const Blow bane = strike(u"spider"_s);
        QVERIFY(std::abs(bane.healthLost - plain.healthLost - 2.5) < 0.01);
        const QcCreature *spider = m_server->mobs().find(bane.mob);
        QVERIFY(spider->effects);
        const QcStatusEffect *slowness = spider->effects->find(u"qtcraft:slowness"_s);
        QVERIFY(slowness);
        QCOMPARE(slowness->level, QcCombatEnchanting::baneSlownessLevel);
        QVERIFY(slowness->ticksLeft <= QcCombatEnchanting::baneShortestTicks && slowness->ticksLeft >= QcCombatEnchanting::baneShortestTicks - 2);
    }

    // Fire aspect sets the creature alight for 4 s per level; knockback pushes it farther.
    void fireAspectAndKnockback()
    {
        join();
        QVERIFY(burnOfBlow(2) >= QcCombatEnchanting::fireTicks(2) - 2);
        QVERIFY(burnOfBlow(1) <= QcCombatEnchanting::fireTicks(1));

        holdWith("qtcraft:iron_sword");
        const Blow plain = strike(u"cow"_s);
        m_server->mobs().remove(plain.mob);
        holdWith("qtcraft:iron_sword", {{u"qtcraft:knockback"_s, 2}});
        const Blow pushed = strike(u"cow"_s);
        QVERIFY2(pushed.push > 2.0 * plain.push, qPrintable(u"%1 %2"_s.arg(plain.push).arg(pushed.push)));
    }

    // A sword's blow on the ground sweeps the creature next to the struck one: 1 without
    // sweeping edge, 1 + 3/4 of the blow with sweeping edge III; an axe does not sweep.
    void sweepHitsTheNeighbours()
    {
        join();
        const double base = m_content->item(item("qtcraft:iron_sword")).attackDamage;
        const auto sweptLoss = [&](const char *tool, QList<QcEnchantment> enchantments) {
            holdWith(tool, std::move(enchantments));
            player().motion.onGround = true;
            const QcVec3 at{m_feet.x + 2.5, static_cast<double>(m_feet.y), m_feet.z + 1.6};
            const quint32 neighbour = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:cow"_s), at, m_server->entities().newId());
            m_server->mobs().find(neighbour)->noAi = true;
            const Blow blow = strike(u"cow"_s);
            const double lost = m_content->mobs()[m_server->mobs().find(neighbour)->type].maxHealth - m_server->mobs().find(neighbour)->health;
            m_server->mobs().remove(blow.mob);
            m_server->mobs().remove(neighbour);
            return lost;
        };
        QVERIFY(std::abs(sweptLoss("qtcraft:iron_sword", {}) - 1.0) < 0.01);
        QVERIFY(std::abs(sweptLoss("qtcraft:iron_sword", {{u"qtcraft:sweeping_edge"_s, 3}}) - (1.0 + 0.75 * base)) < 0.01);
        QCOMPARE(sweptLoss("qtcraft:iron_axe", {}), 0.0);
    }

    // A husk that strikes a player wearing a thorns III chestplate gets hurt back.
    void thornsHurtTheAttacker()
    {
        join();
        player().equipment.at(QcEquipmentSlot::Chest) = stackOf("qtcraft:diamond_chestplate", {{u"qtcraft:thorns"_s, 3}});
        const QcVec3 at{m_feet.x + 1.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        const quint32 husk = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:husk"_s), at, m_server->entities().newId());
        const double full = m_server->mobs().find(husk)->health;
        for (int i = 0; i < 600 && m_server->mobs().find(husk)->health >= full && !player().dead; ++i) {
            ticks(1);
        }
        QVERIFY(player().health < 20.0);
        QVERIFY(m_server->mobs().find(husk)->health < full);
        QVERIFY(player().equipment.at(QcEquipmentSlot::Chest).damage >= QcArmourEnchanting::thornsWear);
    }

    // Respiration III keeps about three breaths in four; aqua affinity mines under water at the
    // speed on land.
    void respirationAndAquaAffinity()
    {
        join();
        player().equipment.at(QcEquipmentSlot::Head) = stackOf("qtcraft:iron_helmet", {{u"qtcraft:respiration"_s, 3}});
        flood(m_feet);
        ticks(300);
        // 75 expected; 150 is far beyond.
        QVERIFY2(player().air.air() > QcAirSupply::maxAir - 150, qPrintable(QString::number(player().air.air())));
        player().equipment.at(QcEquipmentSlot::Head) = {};
        ticks(300);
        QVERIFY(player().air.air() < QcAirSupply::maxAir - 200);

        holdWith("qtcraft:iron_pickaxe");
        QVERIFY(!minesInDryTime());
        player().equipment.at(QcEquipmentSlot::Head) = stackOf("qtcraft:iron_helmet", {{u"qtcraft:aqua_affinity"_s, 1}});
        QVERIFY(minesInDryTime());
    }

    // Frost walker boots keep the heat of magma away; without them it hurts.
    void frostWalkerOnMagma()
    {
        join();
        m_server->world().setBlock(m_feet.offset(0, -1, 0), block("qtcraft:magma_block"));
        player().equipment.at(QcEquipmentSlot::Feet) = stackOf("qtcraft:iron_boots", {{u"qtcraft:frost_walker"_s, 2}});
        ticks(60);
        QCOMPARE(player().health, 20.0);
        player().equipment.at(QcEquipmentSlot::Feet) = {};
        ticks(60);
        QVERIFY(player().health < 20.0);
    }
};

QTEST_MAIN(TestCombatEnchantments)
#include "test_combat_enchantments.moc"
