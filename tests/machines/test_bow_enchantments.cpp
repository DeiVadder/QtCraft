// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/enchanting/QcBowEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/enchanting/QcEnchantingTable.h"
#include "fixtures/QcTestUtil.h"
#include "machines/QcEnchantingFixture.h"
#include "server/mobs/QcMobManager.h"

#include <QSet>

#include <cmath>

using namespace Qt::StringLiterals;

// The bow enchantments like the reference (decisions E-1475, E-1477): their values and
// conflicts, what the table offers, the pure rules, and in the server the damage of power, the
// push of punch, the fire of flame (on creatures, campfires and explosives) and the arrows of
// infinity; the advancements of the bow.
class TestBowEnchantments : public QcEnchantingFixture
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

    QcProjectileManager &projectiles() { return m_server->entities().projectiles(); }

    // The block's name at `pos`.
    QString blockAt(QcBlockPos pos) const { return m_content->block(*m_server->world().blockAt(pos)).name; }

    bool done(const char *name)
    {
        const QcAdvancementDefinition *definition = m_content->advancements().find(QString::fromLatin1(name));
        return definition && player().advancements.progress.isDone(*definition);
    }

    // A bow with `enchantments` in the selected hotbar slot and `arrows` plain arrows in the
    // inventory (on the server only); the player looks east and `pitch` degrees up.
    void armBow(QList<QcEnchantment> enchantments, int arrows, float pitch)
    {
        QcInventory &inventory = player().inventory;
        for (int slot = 0; slot < QcInventory::slotCount; ++slot) {
            inventory.setSlot(slot, {});
        }
        inventory.setSlot(inventory.selectedHotbarSlot(), stackOf("qtcraft:bow", std::move(enchantments)));
        if (arrows > 0) {
            inventory.setSlot(inventory.selectedHotbarSlot() + 1, QcItemStack{item("qtcraft:arrow"), arrows, 0});
        }
        player().yaw = 90.0f;
        player().pitch = pitch;
    }

    // What a fully drawn shot did to a fresh creature of `name` three blocks east.
    struct Shot
    {
        quint32 mob = 0;
        double healthLost = 0.0;
        double push = 0.0;
        int burning = 0;
    };

    Shot shootAt(const QString &name, QList<QcEnchantment> enchantments)
    {
        armBow(std::move(enchantments), 8, -15.0f);
        const QcVec3 at{player().motion.position.x + 3.0, player().motion.position.y, player().motion.position.z};
        const quint32 mob = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:"_s + name), at, m_server->entities().newId());
        QcCreature *target = m_server->mobs().find(mob);
        target->noAi = true;
        target->health = 40.0;
        if (!m_server->systems().projectiles.launchers().shoot(player(), 1.0)) {
            QcTestUtil::failCase(u"no shot"_s);
            return {};
        }
        // The tick of the hit: the push before friction takes it.
        for (int tick = 0; tick < 10 && m_server->mobs().find(mob)->health >= 40.0; ++tick) {
            ticks(1);
        }
        const QcCreature *struck = m_server->mobs().find(mob);
        const QcVec3 velocity = struck->motion.velocity;
        return {mob, 40.0 - struck->health, std::hypot(velocity.x, velocity.z), struck->burnTicks};
    }

    // Puts `block` three blocks east at the feet and shoots a fully drawn arrow from `bow` at it.
    void shootAtBlock(const char *block, QList<QcEnchantment> bow)
    {
        // The arrows of earlier shots would fall from there onto the new block.
        projectiles().clear();
        putAt(m_feet.offset(3, 0, 0), id(block));
        armBow(std::move(bow), 8, -25.0f);
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        ticks(10);
    }

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // Values of the reference (1.21): levels, weights, power ranges, bows only, infinity against
    // mending.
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
        };
        static constexpr std::array<Expected, 4> expected{{
            {"power", 5, 10, 1, 10, 15},
            {"punch", 2, 2, 12, 20, 25},
            {"flame", 1, 2, 20, 0, 30},
            {"infinity", 1, 1, 20, 0, 30},
        }};
        for (const Expected &one : expected) {
            const QcEnchantmentDefinition &definition = enchantment(QString::fromLatin1(one.name));
            QVERIFY2(definition.maxLevel == one.maxLevel, one.name);
            QVERIFY2(definition.weight == one.weight, one.name);
            QVERIFY2(definition.lowestPower(1) == one.minPower, one.name);
            QVERIFY2(definition.lowestPower(2) == one.minPower + one.perLevel || one.maxLevel == 1, one.name);
            QVERIFY2(definition.highestPower(1) == one.minPower + one.spread, one.name);
            QVERIFY2(!definition.treasure && !definition.curse && definition.randomLoot, one.name);
            QVERIFY2(QcEnchanting::appliesTo(definition, m_content->item(item("qtcraft:bow"))), one.name);
            QVERIFY2(!QcEnchanting::appliesTo(definition, m_content->item(item("qtcraft:iron_sword"))), one.name);
        }
        QVERIFY(QcEnchanting::conflict(enchantment(u"infinity"_s), enchantment(u"mending"_s)));
        QVERIFY(QcEnchanting::conflict(enchantment(u"mending"_s), enchantment(u"infinity"_s)));
        QVERIFY(!QcEnchanting::conflict(enchantment(u"power"_s), enchantment(u"infinity"_s)));
        QVERIFY(!QcEnchanting::conflict(enchantment(u"punch"_s), enchantment(u"flame"_s)));
    }

    // The table offers all four for a bow, at low costs power only, and never mending.
    void theTableOffersThemForBows()
    {
        QSet<QString> high;
        QSet<QString> low;
        for (quint32 seed = 0; seed < 400; ++seed) {
            const QList<QcEnchantment> offered = QcEnchantingTable::enchantmentsFor(*m_content, stackOf("qtcraft:bow"), 30, seed, false);
            for (const QcEnchantment &one : offered) {
                high.insert(one.name);
            }
            const QList<QcEnchantment> lowOffered = QcEnchantingTable::enchantmentsFor(*m_content, stackOf("qtcraft:bow"), 3, seed, false);
            for (const QcEnchantment &one : lowOffered) {
                low.insert(one.name);
            }
        }
        for (const QString &name : {u"power"_s, u"punch"_s, u"flame"_s, u"infinity"_s, u"unbreaking"_s}) {
            QVERIFY2(high.contains(u"qtcraft:"_s + name), qPrintable(name));
        }
        QVERIFY(!high.contains(u"qtcraft:mending"_s));
        QVERIFY(low.contains(u"qtcraft:power"_s));
        QVERIFY(!low.contains(u"qtcraft:punch"_s) && !low.contains(u"qtcraft:flame"_s) && !low.contains(u"qtcraft:infinity"_s));
    }

    // The pure rules: power's damage factor, punch's push, flame's fire, infinity only for the
    // plain arrow.
    void theRules()
    {
        QCOMPARE(QcBowEnchanting::damageFactor(0), 1.0);
        QCOMPARE(QcBowEnchanting::damageFactor(1), 1.5);
        QCOMPARE(QcBowEnchanting::damageFactor(5), 2.5);
        QCOMPARE(QcBowEnchanting::punchKnockback(0), 0.0);
        QCOMPARE(QcBowEnchanting::punchKnockback(2), 3.0);

        const QcItemStack bow = stackOf("qtcraft:bow", {{u"qtcraft:power"_s, 3}, {u"qtcraft:punch"_s, 1}, {u"qtcraft:flame"_s, 1}, {u"qtcraft:infinity"_s, 1}});
        const QcItemDefinition &arrow = m_content->item(item("qtcraft:arrow"));
        const QcItemDefinition &tipped = m_content->item(item("qtcraft:poison_tipped_arrow"));
        const QcBowEnchanting::Shot shot = QcBowEnchanting::shotOf(*m_content, bow, &arrow);
        QCOMPARE(shot.damageFactor, 2.0);
        QCOMPARE(shot.punch, 1);
        QCOMPARE(shot.burns, QcBowEnchanting::flameTicks);
        QVERIFY(shot.infinite);
        QVERIFY(!QcBowEnchanting::shotOf(*m_content, bow, &tipped).infinite);
        QVERIFY(!QcBowEnchanting::shotOf(*m_content, bow, nullptr).infinite);
        const QcBowEnchanting::Shot plain = QcBowEnchanting::shotOf(*m_content, stackOf("qtcraft:bow"), &arrow);
        QCOMPARE(plain.damageFactor, 1.0);
        QCOMPARE(plain.punch, 0);
        QCOMPARE(plain.burns, 0);
        QVERIFY(!plain.infinite);
    }

    // Power V deals 2.5 times the damage (rounded up), punch II pushes farther, flame sets the
    // creature alight for 5 s.
    void powerPunchAndFlameInTheServer()
    {
        join();
        const Shot plain = shootAt(u"cow"_s, {});
        QVERIFY(plain.healthLost > 0.0);
        QCOMPARE(plain.burning, 0);
        m_server->mobs().remove(plain.mob);

        const Shot strong = shootAt(u"cow"_s, {{u"qtcraft:power"_s, 5}});
        QVERIFY2(strong.healthLost >= 2.0 * plain.healthLost, qPrintable(u"%1 %2"_s.arg(plain.healthLost).arg(strong.healthLost)));
        m_server->mobs().remove(strong.mob);

        const Shot punched = shootAt(u"cow"_s, {{u"qtcraft:punch"_s, 2}});
        QVERIFY2(punched.push > 2.0 * plain.push, qPrintable(u"%1 %2"_s.arg(plain.push).arg(punched.push)));
        QCOMPARE(punched.healthLost, plain.healthLost);
        m_server->mobs().remove(punched.mob);

        const Shot flaming = shootAt(u"cow"_s, {{u"qtcraft:flame"_s, 1}});
        QVERIFY2(flaming.burning > QcServerProjectiles::burningShotTicks - 10, qPrintable(QString::number(flaming.burning)));
    }

    // A burning arrow flies in flames, lights an unlit campfire and primes an explosive.
    void flameLightsCampfiresAndExplosives()
    {
        join();
        shootAtBlock("qtcraft:unlit_campfire", {{u"qtcraft:flame"_s, 1}});
        QCOMPARE(blockAt(m_feet.offset(3, 0, 0)), u"qtcraft:campfire"_s);
        const QcProjectile &arrow = projectiles().all().last();
        QVERIFY(arrow.burnTicks > QcBowEnchanting::flameTicks - 20);

        // A plain arrow leaves the campfire unlit.
        shootAtBlock("qtcraft:unlit_campfire", {});
        QCOMPARE(blockAt(m_feet.offset(3, 0, 0)), u"qtcraft:unlit_campfire"_s);

        shootAtBlock("qtcraft:explosive", {{u"qtcraft:flame"_s, 1}});
        QVERIFY(blockAt(m_feet.offset(3, 0, 0)) != u"qtcraft:explosive"_s);
    }

    // Infinity keeps the plain arrow (one must be there) and its shot is not picked up; tipped
    // arrows are used up.
    void infinityKeepsThePlainArrow()
    {
        join();
        armBow({{u"qtcraft:infinity"_s, 1}}, 1, 0.0f);
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        QCOMPARE(player().inventory.countOf(item("qtcraft:arrow")), 1);
        QCOMPARE(projectiles().all().last().pickup, QcProjectilePickup::Remove);

        armBow({{u"qtcraft:infinity"_s, 1}}, 0, 0.0f);
        QVERIFY(!m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        player().inventory.setSlot(1, QcItemStack{item("qtcraft:poison_tipped_arrow"), 2, 0});
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        QCOMPARE(player().inventory.countOf(item("qtcraft:poison_tipped_arrow")), 1);
        QCOMPARE(projectiles().all().last().pickup, QcProjectilePickup::Item);

        // Without infinity the plain arrow goes.
        armBow({}, 1, 0.0f);
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        QCOMPARE(player().inventory.countOf(item("qtcraft:arrow")), 0);
    }

    // Take aim: an arrow that hurts a creature; sniper duel: a skeleton killed 50 blocks away or
    // more (decision E-1477).
    void bowAdvancements()
    {
        const QcAdvancementDefinition *duel = m_content->advancements().find(u"qtcraft:sniper_duel"_s);
        QVERIFY(duel);
        QCOMPARE(duel->criteria.constFirst().conditions.minDistance, 50);
        QCOMPARE(m_content->advancements().find(u"qtcraft:take_aim"_s)->criteria.constFirst().trigger, QcAdvancementTrigger::PlayerHurtEntity);

        join();
        QVERIFY(!done("qtcraft:take_aim"));
        const Shot near = shootAt(u"skeleton"_s, {});
        QVERIFY(near.healthLost > 0.0);
        QVERIFY(done("qtcraft:take_aim"));
        // Killed three blocks away: no sniper duel.
        m_server->mobs().find(near.mob)->health = 1.0;
        m_server->mobs().find(near.mob)->hurt.clear();
        // Back where the first arrow found it.
        m_server->mobs().find(near.mob)->motion.position = player().motion.position + QcVec3{3.0, 0.0, 0.0};
        m_server->mobs().find(near.mob)->motion.velocity = {};
        QVERIFY(m_server->systems().projectiles.launchers().shoot(player(), 1.0));
        ticks(5);
        QVERIFY(!m_server->mobs().find(near.mob));
        QVERIFY(!done("qtcraft:sniper_duel"));

        // A skeleton 52 blocks east, killed by the player's arrow.
        const QcVec3 far{player().motion.position.x + 52.0, player().motion.position.y + 30.0, player().motion.position.z};
        for (int cx = 0; cx <= 4; ++cx) {
            m_server->world().loadChunk({m_feet.chunk().x + cx, m_feet.chunk().z});
        }
        const quint32 skeleton = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:skeleton"_s), far, m_server->entities().newId());
        m_server->mobs().find(skeleton)->noAi = true;
        m_server->mobs().find(skeleton)->health = 1.0;
        const QcProjectileManager::Launch shot{.shooter = player().id,
                                               .type = u"qtcraft:arrow"_s,
                                               .position = far + QcVec3{-1.5, 0.9, 0.0},
                                               .velocity = {40.0, 0.0, 0.0}};
        QVERIFY(m_server->systems().projectiles.launch(shot));
        ticks(3);
        QVERIFY(!m_server->mobs().find(skeleton));
        QVERIFY(done("qtcraft:sniper_duel"));
    }
};

QTEST_GUILESS_MAIN(TestBowEnchantments)
#include "test_bow_enchantments.moc"
