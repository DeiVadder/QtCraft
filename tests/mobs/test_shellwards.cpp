// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/gameplay/QcEffectRules.h"
#include "common/inventory/QcContainerCrafting.h"
#include "common/protocol/QcEntityMessages.h"
#include "mobs/QcShadewalkerFixture.h"
#include "server/mobbrains/QcShellBrain.h"
#include "server/projectiles/QcProjectileFlight.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

// The creatures and things of package 93.1 (decisions E-1210 to E-1215): the shellward that opens,
// shoots homing sparks of levitation, shrugs off blows while shut and teleports when its block
// goes; the shade mite with its short life and the shadewalkers that hunt it; the void membrane;
// the shell box that keeps its contents when dyed and does not open from the hand. Ticks are
// stepped by hand.
class TestShellwards : public QcShadewalkerFixture
{
    Q_OBJECT

private:
    const QcMobDefinition &kind(const char *name) const { return m_content->mobs()[type(name)]; }

    // The stacks of `item` in the player's inventory on the server.
    QList<QcItemStack> held(const char *name)
    {
        QList<QcItemStack> found;
        for (const QcItemStack &stack : player().inventory.allSlots()) {
            if (!stack.isEmpty() && stack.item == item((u"qtcraft:"_s + QString::fromLatin1(name)).toLatin1().constData())) {
                found.append(stack);
            }
        }
        return found;
    }

    void joinSurvivalArena()
    {
        joinArena();
        chat(u"/gamemode survival"_s);
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
        m_content = QcTestUtil::loadContent();
    }

    void theyComeFromData()
    {
        const QcMobDefinition &shellward = kind("shellward");
        QCOMPARE(shellward.ai, QcMobDefinition::Ai::Shell);
        QVERIFY(shellward.shell && !shellward.archer.projectile.isEmpty() && shellward.teleport && shellward.hostile);
        QCOMPARE(shellward.maxHealth, 30.0);
        QCOMPARE(shellward.shell->closedArmour, 20.0);
        QVERIFY(std::ranges::any_of(shellward.parts, [](const QcMobPart &part) { return part.lift > 0.0; }));
        const QcProjectileDefinition *spark = m_content->projectile(shellward.archer.projectile);
        QVERIFY(spark && spark->homing > 0.0);

        const QcMobDefinition &mite = kind("shade_mite");
        QCOMPARE(mite.maxHealth, 8.0);
        QCOMPARE(mite.lifeSeconds, 120.0);
        QVERIFY(kind("shadewalker").hunts.contains(u"qtcraft:shade_mite"_s));
        const QcHitEffect *spawn = m_content->projectile(u"qtcraft:shade_pearl"_s)->effect(QcHitEffect::spawn);
        QVERIFY(spawn && spawn->subject == u"qtcraft:shade_mite"_s);

        // A shell box is carried with its contents but opens only where it stands; a backpack opens
        // from the hand.
        QVERIFY(m_content->item(item("qtcraft:shell_box")).portableContainer);
        QVERIFY(!m_content->item(item("qtcraft:shell_box")).opensFromHand);
        QVERIFY(!m_content->item(item("qtcraft:red_shell_box")).opensFromHand);
        QVERIFY(m_content->item(item("qtcraft:backpack")).opensFromHand);
    }

    void levitationLiftsWhateverElse()
    {
        const QList<QcStatusEffect> floating{{u"qtcraft:levitation"_s, 2, 100}};
        QCOMPARE(QcEffectRules::movement(*m_content, floating).rise, 2.0f);
        QCOMPARE(QcEffectRules::movement(*m_content, {}).rise, 0.0f);

        // In open air a levitating body rises towards its lift and keeps it, without gravity.
        const QcContentRegistry content = qcMakeTestContent();
        QcTestWorld world(content);
        QcEntityMotion motion;
        motion.position = {0.5, 80.0, 0.5};
        QcPhysics::Steering steering;
        steering.rise = 2.0;
        for (int tick = 0; tick < 60; ++tick) {
            (void)motion.step(steering, {0.6, 1.8}, world, QcPhysics::tickDuration);
        }
        QVERIFY2(std::abs(motion.velocity.y - 2.0) < 0.01, qPrintable(QString::number(motion.velocity.y)));
        QVERIFY(motion.position.y > 82.0);
    }

    void aSparkSteersTowardsItsTarget()
    {
        QcProjectile spark;
        spark.homingTarget = 9;
        spark.motion.position = {0.0, 0.0, 0.0};
        spark.motion.velocity = {3.0, 0.0, 0.0};
        QcProjectileDefinition definition;
        definition.homing = 0.2;
        const QList<QcProjectileFlight::Body> bodies{{9, QcAabb{{-0.5, 0.0, 9.5}, {0.5, 2.0, 10.5}}}};
        const QcVec3 homed = QcProjectileFlight::homedVelocity(spark, definition, bodies, QcPhysics::tickDuration);
        QVERIFY(homed.z > 0.0 && homed.x < 3.0);
        QVERIFY(std::abs(homed.length() - 3.0) < 1e-9);
        // Without its target among the bodies it flies on as it was.
        spark.homingTarget = 4;
        QCOMPARE(QcProjectileFlight::homedVelocity(spark, definition, bodies, QcPhysics::tickDuration), spark.motion.velocity);
    }

    void aShellwardOpensAndShootsAtAPlayer()
    {
        joinSurvivalArena();
        const quint32 shellward = spawn("shellward", 0, -8);
        // The client's view of its pitch, which carries how far the shell is open.
        std::optional<float> seenPitch;
        m_client->onEntityMessage = [&seenPitch, shellward](const QcMessage &message) {
            if (const auto *moves = std::get_if<QcMsg::EntityMoves>(&message)) {
                for (const QcMsg::EntityMove &move : moves->moves) {
                    seenPitch = move.id == shellward ? std::optional{move.pitch} : seenPitch;
                }
            }
        };
        std::optional<QcProjectile> shot;
        int shotTick = 0;
        for (int tick = 0; tick < 200 && !shot; ++tick, shotTick = tick) {
            ticks(1);
            for (const QcProjectile &projectile : m_server->entities().projectiles().all()) {
                if (projectile.shooter == shellward) {
                    shot = projectile;
                }
            }
        }
        QVERIFY(shot);
        QCOMPARE(shot->homingTarget, player().id);
        // A new target waits a full cooldown before the first shot.
        QVERIFY2(shotTick >= 19, qPrintable(QString::number(shotTick)));
        QVERIFY(mob(shellward)->shell->open > 0.5);
        QcTestUtil::pump();
        QVERIFY(seenPitch && QcMsg::shellOpenAt(*seenPitch) > 0.5);
        // The lid sounded as it began to open (decision E-1393).
        QVERIFY(m_client->sounds.contains(u"qtcraft:mob.shellward.open"_s));
        m_client->onEntityMessage = {};

        // The spark reaches the player, hurts and lifts him.
        for (int tick = 0; tick < 200 && !player().effects.find(u"qtcraft:levitation"_s); ++tick) {
            ticks(1);
        }
        QVERIFY(player().effects.find(u"qtcraft:levitation"_s));
        QVERIFY(player().health < QcServerClient::maxHealth);
    }

    void aShellwardFindingItsTargetAgainWaitsToShoot()
    {
        joinArena();
        chat(u"/gamemode creative"_s);
        const quint32 shellward = spawn("shellward", 0, -8);
        ticks(20);
        QCOMPARE(mob(shellward)->chasing, 0u);
        // Its shot was due when it lost its last target; a player in survival is a new target.
        mob(shellward)->shell->shotSeconds = 0.0;
        chat(u"/gamemode survival"_s);
        for (int tick = 0; tick < 15; ++tick) {
            ticks(1);
            const auto &projectiles = m_server->entities().projectiles().all();
            QVERIFY(std::ranges::none_of(projectiles, [shellward](const QcProjectile &shot) { return shot.shooter == shellward; }));
        }
        QCOMPARE(mob(shellward)->chasing, player().id);
    }

    void aShutShellTakesLittleFromBlowsOnly()
    {
        joinArena();
        const quint32 shellward = spawn("shellward", 0, -8);
        QVERIFY(mob(shellward)->shell->closed());
        m_server->entities().creatures().damage({.creature = shellward, .damage = 10.0, .from = player().motion.position, .attacker = player().id});
        QVERIFY2(mob(shellward)->health > 30.0 - 5.0, qPrintable(QString::number(mob(shellward)->health)));
        // Damage that is no blow (fire, poison) goes past its armour, and each one counts as a hurt.
        const double before = mob(shellward)->health;
        mob(shellward)->hurt = {};
        // It survives the hurt (hurt() tells only of a death).
        QVERIFY(!m_server->entities().creatures().hurt(shellward, 4.0));
        QCOMPARE(mob(shellward)->health, before - 4.0);
        QCOMPARE(mob(shellward)->shell->hurts, 2);
    }

    void arrowsBounceOffAShutShell()
    {
        joinArena();
        const quint32 shellward = spawn("shellward", 0, -6);
        mob(shellward)->noAi = true;
        QcProjectileManager::Launch launch;
        launch.shooter = player().id;
        launch.type = u"qtcraft:arrow"_s;
        launch.position = mob(shellward)->motion.position + QcVec3{0.0, 0.5, 3.0};
        launch.velocity = {0.0, 0.0, -30.0};
        QVERIFY(m_server->entities().projectiles().launch(launch, m_server->entities().newId()));
        ticks(10);
        QCOMPARE(mob(shellward)->health, kind("shellward").maxHealth);
        // Open, the same shot hurts it.
        mob(shellward)->shell->open = 1.0;
        launch.position = mob(shellward)->motion.position + QcVec3{0.0, 0.5, 3.0};
        QVERIFY(m_server->entities().projectiles().launch(launch, m_server->entities().newId()));
        ticks(10);
        QVERIFY(mob(shellward)->health < kind("shellward").maxHealth);
    }

    void aShellwardWithoutItsBlockTeleports()
    {
        joinArena();
        const quint32 shellward = spawn("shellward", 4, 4);
        const QcVec3 before = mob(shellward)->motion.position;
        QVERIFY(QcShellBrain::sitsOnBlock(*mob(shellward), m_server->world()));
        // A block lower down would still catch it: the column under it is emptied.
        for (int down = 1; down <= 3; ++down) {
            m_server->world().setBlock(QcPhysics::blockContaining(before).offset(0, -down, 0), qcAirBlockId);
        }
        for (int tick = 0; tick < 40 && (mob(shellward)->motion.position - before).length() < 1.0; ++tick) {
            ticks(1);
        }
        QVERIFY((mob(shellward)->motion.position - before).length() >= 1.0);
        QVERIFY(QcShellBrain::sitsOnBlock(*mob(shellward), m_server->world()));
    }

    void aMiteLivesTwoMinutesUnlessNamed()
    {
        joinArena(noon);
        const quint32 mite = spawn("shade_mite", 6, 6, true);
        const quint32 named = spawn("shade_mite", -6, 6, true);
        mob(named)->name = u"Fritz"_s;
        mob(mite)->lived = kind("shade_mite").lifeSeconds - 0.2;
        mob(named)->lived = kind("shade_mite").lifeSeconds - 0.2;
        ticks(20);
        QVERIFY(!mob(mite));
        QVERIFY(mob(named));
    }

    void shadewalkersHuntMites()
    {
        joinArena(noon);
        chat(u"/gamemode creative"_s);
        const quint32 shadewalker = spawn("shadewalker", -4, 4, true);
        const quint32 mite = spawn("shade_mite", 2, 4, true);
        // The creative player strikes nothing: what hurts the mite is the shadewalker hunting it.
        for (int tick = 0; tick < 400 && mob(mite) && mob(mite)->health >= kind("shade_mite").maxHealth; ++tick) {
            ticks(1);
        }
        QVERIFY(mob(shadewalker));
        QCOMPARE(mob(shadewalker)->prey, mite);
        QVERIFY(mob(mite) && mob(mite)->health <= kind("shade_mite").maxHealth - kind("shadewalker").attackDamage + 1e-9);
    }

    void dyeingAShellBoxKeepsItsContents()
    {
        const QcItemStack filled = QcItemStack{item("qtcraft:shell_box"), 1, 0}.withContents({QcItemStack{item("qtcraft:dirt"), 5, 0}});
        const QList<QcItemStack> grid{filled, QcItemStack{item("qtcraft:red_dye"), 1, 0}, {}, {}};
        const std::optional<QcItemStack> dyed = QcContainerCrafting::result(*m_content, grid, 2);
        QVERIFY(dyed);
        QCOMPARE(dyed->item, item("qtcraft:red_shell_box"));
        QCOMPARE(dyed->contents(), filled.contents());

        // Two filled stacks, or a filled stack in a recipe that does not keep contents, give nothing.
        QVERIFY(!QcContainerCrafting::result(*m_content, {filled, filled, {}, {}}, 2));
        const QcItemStack backpack = QcItemStack{item("qtcraft:backpack"), 1, 0}.withContents({QcItemStack{item("qtcraft:dirt"), 1, 0}});
        QVERIFY(!QcContainerCrafting::result(*m_content, {backpack, {}, {}, {}}, 2));
    }

    void craftingAFilledBoxCarriesItOnce()
    {
        joinArena();
        const QcItemStack filled = QcItemStack{item("qtcraft:shell_box"), 1, 0}.withContents({QcItemStack{item("qtcraft:dirt"), 5, 0}});
        player().crafting.grid[0] = filled;
        player().crafting.grid[1] = QcItemStack{item("qtcraft:red_dye"), 2, 0};
        send(QcMsg::QuickMoveItem{QcMsg::QuickMoveItem::craftingResultSlot});
        QCOMPARE(held("red_shell_box").size(), 1);
        QCOMPARE(held("red_shell_box").constFirst().contents(), filled.contents());
        QVERIFY(player().crafting.grid[0].isEmpty());
        QCOMPARE(player().crafting.grid[1].count, 1);

        // An empty box keeps its name.
        player().crafting.grid[0] = QcItemStack{item("qtcraft:shell_box"), 1, 0}.withName(u"Loot"_s);
        send(QcMsg::TakeCraftingResult{});
        QCOMPARE(held("red_shell_box").size(), 2);
        QCOMPARE(held("red_shell_box").constLast().itemData().name, u"Loot"_s);
        QVERIFY(player().crafting.grid[1].isEmpty());
    }

    void theVoidMembraneBrewsSlowFalling()
    {
        const auto membrane = std::ranges::find_if(m_content->recipes(), [](const QcRecipeDefinition &recipe) { return recipe.resultItem == u"qtcraft:void_membrane"_s; });
        QVERIFY(membrane != m_content->recipes().end());
        QCOMPARE(membrane->resultCount, 2);
        const auto brews = std::ranges::find_if(m_content->potionCatalog().recipes(), [](const auto &brew) { return brew.ingredient == u"qtcraft:void_membrane"_s; });
        QVERIFY(brews != m_content->potionCatalog().recipes().end());
    }
};

QTEST_GUILESS_MAIN(TestShellwards)
#include "test_shellwards.moc"
