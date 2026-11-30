// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/player/QcClientVitals.h"
#include "common/gameplay/QcFrost.h"
#include "common/physics/QcSinking.h"
#include "common/protocol/QcProtocol.h"
#include "fixtures/QcPlayerUseFixture.h"
#include "server/gameplay/QcFreezing.h"

using namespace Qt::StringLiterals;

// Powder snow (decision E-1505): the block's sinking from the data, a player sinking in slowly
// and freezing (the frost's rhythm, its damage, the PlayerFrost messages and what the client
// makes of them), leather boots that walk on top, leather that wards off the frost, creatures
// that freeze or do not (a zombie, a stray), the bucket that takes the block and the cauldron
// that takes the powder snow bucket and gives it back. Ticks are stepped by hand.
class TestPowderSnow : public QcPlayerUseFixture
{
    Q_OBJECT

private:
    // A pit of powder snow `depth` blocks deep under the player's feet, three wide, on stone.
    void pit(int depth)
    {
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                for (int dy = 1; dy <= depth; ++dy) {
                    putAt(m_feet.offset(dx, -dy, dz), id("qtcraft:powder_snow"));
                }
                putAt(m_feet.offset(dx, -depth - 1, dz), id("qtcraft:stone"));
            }
        }
    }

    double feetY() { return player().motion.position.y; }

    // Puts on the armour piece `name` from the hand.
    void wear(const QString &name)
    {
        hold(name);
        send(QcMsg::ConsumeItem{});
        ticks(1);
    }

    QString level(QcBlockPos pos) const { return m_content->property(*m_server->world().blockAt(pos), u"level"_s); }

private slots:
    void init()
    {
        join();
        chat(u"/gamemode survival"_s);
    }

    void powderSnowSinksFromData()
    {
        const QcBlockDefinition &snow = m_content->block(id("qtcraft:powder_snow"));
        QVERIFY(!snow.solid);
        QVERIFY(snow.sinking.sinks());
        QCOMPARE(snow.sinking.speed, 0.4);
        QCOMPARE(snow.sinking.sinkSpeed, 2.35);
        QCOMPARE(snow.sinking.climbSpeed, 6.0);
        QVERIFY(snow.sinking.freezes);
        QCOMPARE(snow.sinking.bucket, u"qtcraft:powder_snow_bucket"_s);
        QVERIFY(snow.keepsSpawnsAway());
        QCOMPARE(QcSinking::verticalSpeed(snow.sinking, -10.0, false), -2.35);
        QCOMPARE(QcSinking::verticalSpeed(snow.sinking, 3.0, false), 3.0);
        QCOMPARE(QcSinking::verticalSpeed(snow.sinking, -10.0, true), 6.0);

        // Leather wards off the frost, leather boots tread on the snow.
        const QcItemDefinition &boots = m_content->item(baseItem(u"leather_boots"_s));
        QVERIFY(boots.tags.contains(u"qtcraft:treads_powder_snow"_s));
        QVERIFY(boots.tags.contains(QLatin1StringView(QcFrost::wardTag)));
        QVERIFY(m_content->item(baseItem(u"leather_helmet"_s)).tags.contains(QLatin1StringView(QcFrost::wardTag)));
        QVERIFY(!m_content->item(baseItem(u"iron_boots"_s)).tags.contains(u"qtcraft:treads_powder_snow"_s));
    }

    void frostGrowsThawsAndHurts()
    {
        QcFrost frost;
        for (int i = 0; i < QcFrost::fullTicks - 1; ++i) {
            QVERIFY(!frost.tick(true));
        }
        QVERIFY(!frost.full());
        QVERIFY(!frost.tick(true));
        QVERIFY(frost.full());
        QCOMPARE(frost.share(), 1.0);

        // Fully frozen: a hit every 40 ticks.
        for (int i = 0; i < QcFrost::damageIntervalTicks - 2; ++i) {
            QVERIFY(!frost.tick(true));
        }
        QVERIFY(frost.tick(true));
        for (int i = 0; i < QcFrost::damageIntervalTicks - 1; ++i) {
            QVERIFY(!frost.tick(true));
        }
        QVERIFY(frost.tick(true));

        // Out of the snow it thaws twice as fast as it came.
        QVERIFY(!frost.tick(false));
        QCOMPARE(frost.ticks(), QcFrost::fullTicks - 2);
        for (int i = 0; i < 69; ++i) {
            QVERIFY(!frost.tick(false));
        }
        QCOMPARE(frost.ticks(), 0);
        frost.reset();
        QCOMPARE(frost.ticks(), 0);
    }

    void frostMessagesGoOnlyWhenTheRimChanges()
    {
        QVERIFY(!QcFreezing::differs({0, 140}, {0, 140}));
        QVERIFY(!QcFreezing::differs({10, 140}, {12, 140}));
        QVERIFY(QcFreezing::differs({10, 140}, {14, 140}));
        QVERIFY(QcFreezing::differs({138, 140}, {140, 140}));
        QVERIFY(QcFreezing::differs({2, 140}, {0, 140}));

        const auto decoded = QcProtocol::decode(QcProtocol::encode(QcMsg::PlayerFrost{70, 140}), QcProtocol::Peer::Server);
        QVERIFY(decoded.has_value());
        QCOMPARE(std::get<QcMsg::PlayerFrost>(*decoded).frost, 70);
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(QcMsg::PlayerFrost{141, 140}), QcProtocol::Peer::Server).has_value());
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(QcMsg::PlayerFrost{1, 140}), QcProtocol::Peer::Client).has_value());

        QcClientVitals vitals;
        QCOMPARE(vitals.frost(), 0.0);
        QCOMPARE(vitals.apply(QcMsg::PlayerFrost{70, 140}), QcClientVitals::Change::Frost);
        QCOMPARE(vitals.frost(), 0.5);
    }

    void aPlayerSinksSlowlyAndFreezes()
    {
        pit(2);
        const double top = feetY();
        idle(4);
        // No faster than the sink speed.
        QVERIFY(feetY() >= top - 4 * 2.35 / 20.0 - 1e-6);
        QVERIFY(feetY() < top - 0.1);
        idle(40);
        QCOMPARE(feetY(), top - 2.0);
        QVERIFY(player().frost.ticks() > 30);
        QVERIFY(player().sentFrost.has_value());

        // Fully frozen after seven seconds, then a point every two seconds; no fall damage.
        for (int i = 0; i < QcFrost::fullTicks && !player().frost.full(); ++i) {
            idle(1);
        }
        QVERIFY(player().frost.full());
        const double health = player().health;
        idle(QcFrost::damageIntervalTicks);
        QCOMPARE(player().health, health - QcFreezing::playerDamage);
        idle(QcFrost::damageIntervalTicks);
        QCOMPARE(player().health, health - 2 * QcFreezing::playerDamage);
        QCOMPARE(player().sentFrost->frost, QcFrost::fullTicks);
    }

    void leatherBootsWalkOnTop()
    {
        wear(u"leather_boots"_s);
        pit(2);
        const double top = feetY();
        idle(40);
        QCOMPARE(feetY(), top);
        // On top it is not in the snow, and leather keeps the frost away anyway.
        QCOMPARE(player().frost.ticks(), 0);
    }

    void leatherWardsOffTheFrost()
    {
        wear(u"leather_helmet"_s);
        pit(2);
        idle(60);
        QVERIFY(feetY() < m_feet.y - 1.0);
        QCOMPARE(player().frost.ticks(), 0);
        QVERIFY(!player().sentFrost.has_value());
    }

    void creaturesFreezeUnlessTheyAreOfTheCold()
    {
        chat(u"/gamemode creative"_s);
        const QcBlockPos cell = m_feet.offset(4, 0, 0);
        for (int dy = 0; dy <= 1; ++dy) {
            putAt(cell.offset(0, dy, 0), id("qtcraft:powder_snow"));
            putAt(cell.offset(3, dy, 0), id("qtcraft:powder_snow"));
        }
        const QcVec3 zombieAt{cell.x + 0.5, static_cast<double>(cell.y), cell.z + 0.5};
        const quint32 zombie = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:zombie"_s), zombieAt, m_server->entities().newId(), false, true);
        const quint32 stray = m_server->mobs().spawn(*m_content->mobKind(u"qtcraft:stray"_s), zombieAt + QcVec3{3.0, 0.0, 0.0},
                                                     m_server->entities().newId(), false, true);
        m_server->mobs().find(zombie)->noAi = true;
        m_server->mobs().find(stray)->noAi = true;
        const double zombieHealth = m_server->mobs().find(zombie)->health;
        const double strayHealth = m_server->mobs().find(stray)->health;
        ticks(QcFrost::fullTicks + QcFrost::damageIntervalTicks);
        QCOMPARE(m_server->mobs().find(zombie)->health, zombieHealth - 1.0);
        QCOMPARE(m_server->mobs().find(stray)->health, strayHealth);
        QCOMPARE(m_server->mobs().find(stray)->frost.ticks(), 0);
    }

    void aBucketTakesPowderSnow()
    {
        const QcBlockPos snow = m_feet.offset(2, 0, 0);
        putAt(snow, id("qtcraft:powder_snow"));
        hold(u"bucket"_s);
        send(QcMsg::UseItem{snow, QcBlockFace::West});
        ticks(1);
        QCOMPARE(*m_server->world().blockAt(snow), qcAirBlockId);
        QCOMPARE(countOf(baseItem(u"powder_snow_bucket"_s)), 1);
        QCOMPARE(countOf(baseItem(u"bucket"_s)), 0);
    }

    void aCauldronTakesPowderSnowAndGivesItBack()
    {
        const QcBlockPos pot = m_feet.offset(2, 0, 0);
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"0"_s));
        hold(u"powder_snow_bucket"_s);
        send(QcMsg::UseItem{pot, QcBlockFace::West});
        ticks(1);
        QCOMPARE(m_content->block(*m_server->world().blockAt(pot)).name, u"qtcraft:powder_snow_cauldron"_s);
        QCOMPARE(level(pot), u"3"_s);
        QCOMPARE(countOf(baseItem(u"bucket"_s)), 1);

        // The empty bucket takes it back; the cauldron is an empty one again.
        send(QcMsg::UseItem{pot, QcBlockFace::West});
        ticks(1);
        QCOMPARE(m_content->block(*m_server->world().blockAt(pot)).name, u"qtcraft:cauldron"_s);
        QCOMPARE(level(pot), u"0"_s);
        QCOMPARE(countOf(baseItem(u"powder_snow_bucket"_s)), 1);

        // A water cauldron with water in it does not take powder snow.
        putAt(pot, m_content->withProperty(id("qtcraft:cauldron"), u"level"_s, u"1"_s));
        send(QcMsg::UseItem{pot, QcBlockFace::West});
        ticks(1);
        QCOMPARE(m_content->block(*m_server->world().blockAt(pot)).name, u"qtcraft:cauldron"_s);
    }
};

QTEST_GUILESS_MAIN(TestPowderSnow)
#include "test_powder_snow.moc"
