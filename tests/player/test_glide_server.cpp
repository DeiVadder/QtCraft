// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcAnvil.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/inventory/QcEquipment.h"
#include "common/physics/QcGlideFlight.h"
#include "fixtures/QcServerTestFixture.h"

#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

constexpr int chestSlot = QcMsg::MoveInventoryItem::equipmentSlot + 1;

double horizontal(const QcVec3 &v)
{
    return std::hypot(v.x, v.z);
}

} // namespace

// Gliding on the server (decisions E-1340 to E-1343): the wings in the chest slot open on a jump
// while falling, wear one point a second and stop short of breaking, the anvil mends them with void
// membrane, a held rocket pushes only in a glide and is used up, a wall hurts at speed and a slow
// glide lands without fall damage. Wings take only the enchantments of durable items and the
// curses, wear by the tools' unbreaking chance, a glide costs no movement exhaustion, and only a
// glide step hurts at a wall, softened by Protection and not by armour points.
class TestGlideServer : public QcServerTestFixture
{
    Q_OBJECT

private:
    QcServerClient &player() { return *m_server->entities().clients().front(); }

    void wearWings()
    {
        chat(u"/give shade_wings"_s);
        move(slotOf(item("qtcraft:shade_wings")), chestSlot);
        QCOMPARE(player().equipment.at(QcEquipmentSlot::Chest).item, item("qtcraft:shade_wings"));
    }

    // Lifts the player `height` blocks above the stage, falling slowly.
    void lift(double height)
    {
        player().motion.position.y += height;
        player().motion.velocity = {0.0, -2.0, 0.0};
        player().motion.onGround = false;
    }

    void step(QcPlayerInput input)
    {
        input.sequence = ++m_sequence;
        send(QcMsg::PlayerInput{input});
    }

    void startGlide()
    {
        QcPlayerInput input;
        input.jump = true;
        input.glide = true;
        step(input);
    }

    // Glides `ticks` ticks at a level view, back over the stage every ten ticks so that the glide
    // stays within the loaded chunks.
    void glideOnTheSpot(int ticks)
    {
        const QcVec3 start = player().motion.position;
        for (int i = 0; i < ticks; ++i) {
            if (i % 10 == 0) {
                player().motion.position.x = start.x;
                player().motion.position.z = start.z;
            }
            step({});
        }
    }

    int wingsDamage() { return player().equipment.at(QcEquipmentSlot::Chest).damage; }

    // A stone wall `distance` blocks ahead (towards -Z) of the player lifted 30 blocks.
    void buildWall(int distance)
    {
        const QcBlockPos ahead = m_feet.offset(0, 30, -distance);
        for (int dx = -3; dx <= 3; ++dx) {
            for (int dy = -6; dy <= 6; ++dy) {
                m_server->world().setBlock(ahead.offset(dx, dy, 0), id("qtcraft:stone"));
            }
        }
    }

    // The health a glide at thirty metres a second into a wall eight blocks ahead takes, and the
    // damage of that hit before any protection.
    struct WallHit
    {
        double lost = 0.0;
        double unprotected = 0.0;
    };
    WallHit hitAWall()
    {
        lift(30.0);
        startGlide();
        buildWall(8);
        player().motion.velocity = {0.0, -1.0, -30.0};
        const double before = player().health;
        for (int i = 0; i < 10; ++i) {
            const double speed = horizontal(player().motion.velocity);
            step({});
            if (player().health < before) {
                return {.lost = before - player().health, .unprotected = QcGlideFlight::wallDamage(speed, horizontal(player().motion.velocity))};
            }
        }
        return {};
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void wingsOpenOnAJumpWhileFalling()
    {
        join();
        lift(40.0);
        startGlide();
        QVERIFY2(!player().motion.gliding, "no glide without wings");

        wearWings();
        lift(0.0);
        startGlide();
        QVERIFY(player().motion.gliding);
        QVERIFY(m_client->motion.gliding);
    }

    void wingsWearASecondAndStopBeforeBreaking()
    {
        join();
        wearWings();
        lift(60.0);
        startGlide();
        glideOnTheSpot(2 * QcGlideFlight::wearTicks - 1);
        QVERIFY(player().motion.gliding);
        QCOMPARE(wingsDamage(), 2);
        QCOMPARE(m_client->equipment.at(QcEquipmentSlot::Chest).damage, 2);

        // One point short of their durability they stay worn, but no longer glide.
        const int durability = m_content->item(item("qtcraft:shade_wings")).durability;
        player().equipment.at(QcEquipmentSlot::Chest).damage = durability - 2;
        glideOnTheSpot(QcGlideFlight::wearTicks + 1);
        QCOMPARE(wingsDamage(), durability - 1);
        QVERIFY(!player().motion.gliding);
        QCOMPARE(player().equipment.at(QcEquipmentSlot::Chest).item, item("qtcraft:shade_wings"));
        startGlide();
        QVERIFY(!player().motion.gliding);
    }

    void wingsTakeNoWearFromHits()
    {
        QcEquipment worn;
        worn.at(QcEquipmentSlot::Chest) = {item("qtcraft:shade_wings"), 1, 0};
        QVERIFY(worn.wear(*m_content, 8.0).isEmpty());
        QCOMPARE(worn.at(QcEquipmentSlot::Chest).damage, 0);
    }

    void voidMembraneMendsTheWingsAtTheAnvil()
    {
        // A quarter of the 432 points for each membrane, as the role model's phantom membrane.
        const QcItemStack wings{item("qtcraft:shade_wings"), 1, 400};
        const QcAnvil::Result one = QcAnvil::result(*m_content, wings, {item("qtcraft:void_membrane"), 1, 0}, QString());
        QCOMPARE(one.output.damage, 400 - 108);
        QCOMPARE(one.rightUsed, 1);
        const QcAnvil::Result all = QcAnvil::result(*m_content, wings, {item("qtcraft:void_membrane"), 8, 0}, QString());
        QCOMPARE(all.output.damage, 0);
        QCOMPARE(all.rightUsed, 4);
        QVERIFY(QcAnvil::result(*m_content, wings, {item("qtcraft:leather"), 1, 0}, QString()).isEmpty());
    }

    void aRocketPushesOnlyInAGlideAndIsUsedUp()
    {
        join();
        wearWings();
        chat(u"/give firework_rocket_2 4"_s);
        const QcItemId rocket = item("qtcraft:firework_rocket_2");
        send(QcMsg::SelectHotbarSlot{slotOf(rocket)});

        QcPlayerInput fire;
        fire.rocket = 1;
        step(fire);
        QCOMPARE(countOf(rocket), 4);
        QCOMPARE(player().motion.boostTicks, quint8{0});

        lift(60.0);
        startGlide();
        // The held rocket's own flight counts, not the one the client asks for.
        step(fire);
        QCOMPARE(countOf(rocket), 3);
        QCOMPARE(player().motion.boostTicks, static_cast<quint8>(QcGlideFlight::boostTicks(2) - 1));
    }

    void aRocketIsRefusedWithoutOneInTheHand()
    {
        join();
        wearWings();
        lift(60.0);
        startGlide();
        QcPlayerInput fire;
        fire.rocket = 3;
        step(fire);
        QVERIFY(player().motion.gliding);
        QCOMPARE(player().motion.boostTicks, quint8{0});
    }

    void aWallHurtsAtSpeed()
    {
        join();
        wearWings();
        // Thirty metres a second towards the wall: 1.5 blocks a tick, 12 points less 3 at most.
        const WallHit hit = hitAWall();
        QVERIFY2(hit.lost > 6.0 && hit.lost < 13.0, qPrintable(QString::number(hit.lost)));
        QVERIFY(std::abs(hit.lost - hit.unprotected) < 1e-9);
    }

    void protectionSoftensAWallAndArmourPointsDoNot()
    {
        join();
        wearWings();
        // An iron helmet's armour points would take more than Protection IV's 16 %.
        const QcItemStack helmet{item("qtcraft:iron_helmet"), 1, 0};
        player().equipment.at(QcEquipmentSlot::Head) = helmet.withEnchantments({{u"qtcraft:protection"_s, 4}});
        const WallHit hit = hitAWall();
        QVERIFY(hit.unprotected > 6.0);
        QVERIFY2(std::abs(hit.lost - hit.unprotected * 0.84) < 1e-9, qPrintable(QString::number(hit.lost)));
    }

    void aGlideEndingThisTickTakesNoWallDamage()
    {
        join();
        wearWings();
        lift(30.0);
        startGlide();
        QVERIFY(player().motion.gliding);
        buildWall(1);
        // The wings are gone: this tick is a fall, not a glide, and it stops at the wall.
        player().equipment.at(QcEquipmentSlot::Chest) = {};
        player().motion.velocity = {0.0, -1.0, -30.0};
        const double before = player().health;
        step({});
        QVERIFY(!player().motion.gliding);
        QCOMPARE(player().motion.velocity.z, 0.0);
        QCOMPARE(player().health, before);
    }

    void aGlideCostsNoMovementExhaustion()
    {
        join();
        wearWings();
        lift(60.0);
        startGlide();
        player().motion.velocity = {0.0, -1.0, -20.0};
        const double exhaustion = player().hunger.exhaustion();
        const double saturation = player().hunger.saturation();
        QcPlayerInput sprinting;
        sprinting.forward = 1.0f;
        sprinting.sprint = true;
        const QcVec3 start = player().motion.position;
        for (int i = 0; i < 40; ++i) {
            if (i % 10 == 0) {
                player().motion.position.x = start.x;
                player().motion.position.z = start.z;
            }
            step(sprinting);
        }
        QVERIFY(player().motion.gliding);
        QCOMPARE(player().hunger.exhaustion(), exhaustion);
        QCOMPARE(player().hunger.saturation(), saturation);
    }

    void wingsTakeOnlyTheEnchantmentsOfDurableItemsAndCurses()
    {
        const QcItemDefinition &wings = m_content->item(item("qtcraft:shade_wings"));
        const auto applies = [this, &wings](const QString &name) {
            const QcEnchantmentDefinition *enchantment = m_content->enchantment(u"qtcraft:"_s + name);
            return enchantment && QcEnchanting::appliesTo(*enchantment, wings);
        };
        QVERIFY(m_content->enchantment(u"qtcraft:protection"_s));
        QVERIFY(applies(u"unbreaking"_s));
        QVERIFY(applies(u"mending"_s));
        QVERIFY(applies(u"binding_curse"_s));
        QVERIFY(applies(u"vanishing_curse"_s));
        QVERIFY(!applies(u"protection"_s));
        QVERIFY(!applies(u"feather_falling"_s));
    }

    void unbreakingSparesWingsByTheToolsChance()
    {
        // Unbreaking III keeps a use with 3/4 as for tools, not 0.7 as for armour: 60 points of
        // wear give about 15, the armour chance about 42.
        join();
        player().equipment.at(QcEquipmentSlot::Chest) = QcItemStack{item("qtcraft:shade_wings"), 1, 0}.withEnchantments({{u"qtcraft:unbreaking"_s, 3}});
        lift(60.0);
        startGlide();
        const QcVec3 start = player().motion.position;
        for (int i = 0; i < 60 * QcGlideFlight::wearTicks; ++i) {
            if (i % 10 == 0) {
                player().motion.position = start;
                player().motion.velocity = {0.0, -1.0, 0.0};
            }
            step({});
        }
        QVERIFY(player().motion.gliding);
        QVERIFY2(wingsDamage() > 3 && wingsDamage() < 28, qPrintable(QString::number(wingsDamage())));
    }

    void aSlowGlideLandsSoftly()
    {
        join();
        wearWings();
        lift(8.0);
        startGlide();
        const QcVec3 start = player().motion.position;
        for (int i = 0; i < 200 && !player().motion.onGround; ++i) {
            // Keep the glide over the stage, falling as it does.
            player().motion.position.x = start.x;
            player().motion.position.z = start.z;
            step({});
        }
        QVERIFY(player().motion.onGround);
        QVERIFY(!player().motion.gliding);
        QCOMPARE(m_client->health, QcServer::playerMaxHealth);
    }
};

QTEST_GUILESS_MAIN(TestGlideServer)
#include "test_glide_server.moc"
