// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/mobs/QcMobVariants.h"
#include "mobs/QcMobStageFixture.h"
#include "server/animals/QcGoatLeap.h"
#include "server/animals/QcRamState.h"

#include <QRandomGenerator>

using namespace Qt::StringLiterals;

// Goats (decisions E-1506, E-1507): the kinds from the data, the screaming goat as a variant of
// the goat (breed, chances, a draw only for kinds with variants), the leap's arc and where a goat
// can stand, a ram that hits a player (damage, a push further than a blow's) and one that runs into
// stone and breaks off a horn as an item, horns kept with the world, and the goat horn's sound and
// its rest. Ticks are stepped by hand.
class TestGoats : public QcMobStageFixture
{
    Q_OBJECT

private:
    const QcMobDefinition &definitionOf(const QString &name) const { return m_content->mobs()[kind(name)]; }

    QcCreature &mob(quint32 id) { return *m_server->mobs().find(id); }

    // Lets the goat `id` ram at once.
    void rampUp(quint32 id)
    {
        ticks(1);
        mob(id).ram->ramTicks = 1;
        mob(id).ram->leapTicks = 100000;
    }

private slots:
    void init() { joinStage(); }

    void goatsComeFromData()
    {
        const QcMobDefinition &goat = definitionOf(u"goat"_s);
        QCOMPARE(goat.ai, QcMobDefinition::Ai::Rammer);
        QVERIFY(goat.ram && goat.leap);
        QCOMPARE(goat.maxHealth, 10.0);
        QCOMPARE(goat.attackDamage, 2.0);
        QCOMPARE(goat.ram->minDistance, 4.0);
        QCOMPARE(goat.ram->maxDistance, 7.0);
        QCOMPARE(goat.ram->horn, u"qtcraft:goat_horn"_s);
        QCOMPARE(goat.milkItem, u"qtcraft:milk_bucket"_s);
        QVERIFY(goat.breeding.food.contains(u"qtcraft:wheat"_s));

        const QcMobDefinition &screaming = definitionOf(u"screaming_goat"_s);
        QCOMPARE(screaming.variant.ofKind, std::optional(kind(u"goat"_s)));
        QCOMPARE(screaming.variant.chance, 0.02);
        // It comes only as a goat's variant, never on its own.
        QCOMPARE(screaming.spawnWeight, 0.0);
        QVERIFY(screaming.ram->maxSeconds < goat.ram->minSeconds);

        const QcItemDefinition &horn = m_content->item(item("qtcraft:goat_horn"));
        QVERIFY(horn.horn);
        QCOMPARE(horn.horn->cooldownSeconds, 7.0);
    }

    void theScreamingGoatIsAVariantOfTheGoat()
    {
        const QcCreatureKindId goat = kind(u"goat"_s);
        const QcCreatureKindId screaming = kind(u"screaming_goat"_s);
        QCOMPARE(QcMobVariants::breedOf(*m_content, screaming), goat);
        QCOMPARE(QcMobVariants::breedOf(*m_content, goat), goat);
        QVERIFY(QcMobVariants::hasVariants(*m_content, goat));
        QVERIFY(!QcMobVariants::hasVariants(*m_content, kind(u"cow"_s)));
        QCOMPARE(QcMobVariants::roll(*m_content, goat, 0.01), screaming);
        QCOMPARE(QcMobVariants::roll(*m_content, goat, 0.02), goat);
        QCOMPARE(QcMobVariants::roll(*m_content, goat, 0.9), goat);

        // A kind without variants leaves the random sequence alone.
        QRandomGenerator drawn(7);
        QRandomGenerator untouched(7);
        QCOMPARE(QcMobVariants::roll(*m_content, kind(u"cow"_s), drawn), kind(u"cow"_s));
        QCOMPARE(drawn.generate(), untouched.generate());

        // About one goat in fifty screams.
        QRandomGenerator random(1505);
        int screamers = 0;
        for (int i = 0; i < 10000; ++i) {
            screamers += QcMobVariants::roll(*m_content, goat, random) == screaming ? 1 : 0;
        }
        QVERIFY2(screamers > 140 && screamers < 260, qPrintable(QString::number(screamers)));
    }

    void aLeapFollowsAFreeArc()
    {
        const QcVec3 from{0.5, 70.0, 0.5};
        const QcVec3 to{4.5, 72.0, 0.5};
        const QcVec3 velocity = QcGoatLeap::arcVelocity(from, to);
        // The apex lies a metre above the landing, and the arc ends there.
        const double rise = velocity.y * velocity.y / (2.0 * QcPhysics::gravity);
        QCOMPARE(qRound(rise * 1000.0), 3000);
        const double seconds = (to.x - from.x) / velocity.x;
        QVERIFY(qAbs(from.y + velocity.y * seconds - 0.5 * QcPhysics::gravity * seconds * seconds - to.y) < 1e-9);
        QCOMPARE(velocity.z, 0.0);

        // On the stage floor a goat stands; in the air above it or in the floor it does not.
        floorOf("qtcraft:stone", 6);
        const QcPhysics::BodySize size{.width = 0.9, .height = 1.3};
        const QcVec3 feet{m_feet.x + 0.5, static_cast<double>(m_feet.y), m_feet.z + 0.5};
        QVERIFY(QcGoatLeap::standsAt(m_server->world(), feet, size));
        QVERIFY(!QcGoatLeap::standsAt(m_server->world(), feet + QcVec3{0.0, 2.0, 0.0}, size));
        QVERIFY(!QcGoatLeap::standsAt(m_server->world(), feet - QcVec3{0.0, 0.5, 0.0}, size));

        // A wall in the way closes the arc.
        const QcVec3 there = feet + QcVec3{4.0, 0.0, 0.0};
        QVERIFY(QcGoatLeap::arcClear(m_server->world(), feet, QcGoatLeap::arcVelocity(feet, there), there, size));
        for (int dy = 0; dy <= 4; ++dy) {
            m_server->world().setBlock(m_feet.offset(2, dy, 0), id("qtcraft:stone"));
        }
        QVERIFY(!QcGoatLeap::arcClear(m_server->world(), feet, QcGoatLeap::arcVelocity(feet, there), there, size));
    }

    void aGoatLeapsWhenItsPauseIsOver()
    {
        floorOf("qtcraft:stone", 8);
        const quint32 goat = spawn(u"goat"_s, 0, 0);
        ticks(1);
        mob(goat).ram->ramTicks = 100000;
        mob(goat).ram->leapTicks = 1;
        const QcVec3 start = mob(goat).motion.position;
        bool leapt = false;
        for (int i = 0; i < 40 && !leapt; ++i) {
            ticks(1);
            leapt = mob(goat).ram->leap.length() > 0.0;
        }
        QVERIFY(leapt);
        ticks(40);
        QVERIFY(std::hypot(mob(goat).motion.position.x - start.x, mob(goat).motion.position.z - start.z) > 1.0);
        QVERIFY(mob(goat).ram->leapTicks > 20 * 20);
    }

    void aRamHitsAPlayerAndPushesHimFar()
    {
        floorOf("qtcraft:stone", 10);
        const quint32 goat = spawn(u"goat"_s, 5, 0);
        rampUp(goat);
        const double health = player().health;
        bool hit = false;
        for (int i = 0; i < 80 && !hit; ++i) {
            ticks(1);
            hit = player().health < health;
        }
        QVERIFY(hit);
        QCOMPARE(player().health, health - 2.0);
        // Pushed away from the goat, which came from the east, at more than a blow's speed (the
        // client moves the player; the server sends the push).
        QVERIFY(player().motion.velocity.x < -QcMobManager::knockbackSpeed * 1.5);
        ticks(10);
        QVERIFY(!mob(goat).ram->busy());
    }

    void aRamIntoStoneBreaksOffAHorn()
    {
        floorOf("qtcraft:stone", 10);
        // A pig behind a stone wall: the goat charges at it and runs into the wall.
        chat(u"/gamemode creative"_s);
        for (int dz = -2; dz <= 2; ++dz) {
            for (int dy = 0; dy <= 2; ++dy) {
                m_server->world().setBlock(m_feet.offset(3, dy, dz), id("qtcraft:stone"));
            }
        }
        const quint32 pig = spawn(u"pig"_s, 6, 0);
        mob(pig).noAi = true;
        const quint32 goat = spawn(u"goat"_s, 0, 0);
        rampUp(goat);
        for (int i = 0; i < 80 && mob(goat).hornsLost == 0; ++i) {
            ticks(1);
        }
        QCOMPARE(mob(goat).hornsLost, quint8{1});
        ticks(2);
        QCOMPARE(droppedCount(item("qtcraft:goat_horn")), 1);

        // Both horns gone: no more break off.
        mob(goat).hornsLost = 2;
        rampUp(goat);
        ticks(80);
        QCOMPARE(mob(goat).hornsLost, quint8{2});
        QCOMPARE(droppedCount(item("qtcraft:goat_horn")), 1);
    }

    void hornsAreKeptWithTheWorld()
    {
        const quint32 goat = spawn(u"goat"_s, 2, 2);
        QCOMPARE(QcMobManager::storedOf(mob(goat)).hornsLost, quint8{0});
        mob(goat).hornsLost = 1;
        QCOMPARE(QcMobManager::storedOf(mob(goat)).hornsLost, quint8{1});
    }

    void theHornSoundsAndRests()
    {
        hold("qtcraft:goat_horn");
        const qsizetype before = m_client->sounds.size();
        send(QcMsg::ConsumeItem{});
        ticks(1);
        QCOMPARE(m_client->sounds.size(), before + 1);
        QVERIFY(m_client->sounds.constLast().endsWith(u"item.goat_horn.sound"_s));
        // Resting: a second blow right after is silent; the horn is not used up.
        send(QcMsg::ConsumeItem{});
        ticks(1);
        QCOMPARE(m_client->sounds.size(), before + 1);
        QCOMPARE(countOf(item("qtcraft:goat_horn")), 1);
        ticks(7 * 20);
        send(QcMsg::ConsumeItem{});
        ticks(1);
        QCOMPARE(m_client->sounds.size(), before + 2);
    }
};

QTEST_GUILESS_MAIN(TestGoats)
#include "test_goats.moc"
