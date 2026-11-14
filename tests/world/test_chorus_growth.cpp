// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcServerTestFixture.h"

using namespace Qt::StringLiterals;

// Chorus on the server (decisions E-1360 and E-1361): flowers grow by random ticks, a plant whose
// hold is broken falls apart from there upwards, and chorus fruit teleports its eater to a safe
// place nearby, with a cooldown. Ticks are stepped by hand.
class TestChorusGrowth : public QcServerTestFixture
{
    Q_OBJECT

private:
    void set(QcBlockPos pos, const char *name) { QVERIFY(m_server->world().setBlock(pos, id(name))); }
    QString nameAt(QcBlockPos pos) const
    {
        const std::optional<QcBlockId> block = m_server->world().blockAt(pos);
        return block ? m_content->block(*block).name : QString();
    }

    void hold(const char *name)
    {
        const int slot = slotOf(item(name));
        QVERIFY2(slot >= 0 && slot < 9, name);
        send(QcMsg::SelectHotbarSlot{slot});
    }

    // End stone under the stage and air above it, up to 12 blocks.
    void endStage()
    {
        for (int dx = -3; dx <= 3; ++dx) {
            for (int dz = -3; dz <= 3; ++dz) {
                set(m_feet.offset(dx, -1, dz), "qtcraft:end_stone");
                for (int dy = 4; dy <= 12; ++dy) {
                    QVERIFY(m_server->world().setBlock(m_feet.offset(dx, dy, dz), qcAirBlockId));
                }
            }
        }
    }

private slots:
    // A flower on end stone grows up in random ticks and leaves a stem below it.
    void flowersGrowOnEndStone()
    {
        QcServerConfig config;
        config.limits.randomTicksPerSection = 4096;
        config.limitsFromServer = true;
        join(config);
        endStage();
        const QcBlockPos flower = m_feet.offset(2, 0, 2);
        set(flower, "qtcraft:chorus_flower");
        for (int tick = 0; tick < 200 && nameAt(flower) == u"qtcraft:chorus_flower"_s; ++tick) {
            ticks(1);
        }
        QCOMPARE(nameAt(flower), u"qtcraft:chorus_plant"_s);
        // Each new flower sounded where it grew (decision E-1393).
        QcTestUtil::pump();
        QVERIFY(m_client->sounds.contains(u"qtcraft:block.chorus_flower.grow"_s));
        int flowers = 0;
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                flowers += nameAt(flower.offset(dx, 1, dz)) == u"qtcraft:chorus_flower"_s ? 1 : 0;
            }
        }
        QVERIFY(flowers >= 1);
        // The stem joins the end stone below and the flower above.
        const QcBlockId stem = *m_server->world().blockAt(flower);
        QCOMPARE(m_content->property(stem, u"down"_s), u"true"_s);
    }

    // Breaking the lowest stem breaks the whole plant above it; stems drop chorus fruit half of
    // the time, the flower drops itself.
    void brokenHoldsBreakThePlantAbove()
    {
        join();
        endStage();
        const QcBlockPos base = m_feet.offset(-2, 0, -2);
        for (int dy = 0; dy < 4; ++dy) {
            set(base.offset(0, dy, 0), "qtcraft:chorus_plant");
        }
        set(base.offset(1, 3, 0), "qtcraft:chorus_plant");
        set(base.offset(1, 4, 0), "qtcraft:chorus_flower");
        set(base.offset(0, 4, 0), "qtcraft:chorus_flower");
        ticks(2);
        QCOMPARE(nameAt(base.offset(1, 4, 0)), u"qtcraft:chorus_flower"_s);

        chat(u"/setblock %1 %2 %3 air"_s.arg(base.x).arg(base.y).arg(base.z));
        for (int tick = 0; tick < 40 && nameAt(base.offset(1, 4, 0)) != u"qtcraft:air"_s; ++tick) {
            ticks(1);
        }
        for (int dy = 0; dy <= 4; ++dy) {
            QCOMPARE(nameAt(base.offset(0, dy, 0)), u"qtcraft:air"_s);
        }
        QCOMPARE(nameAt(base.offset(1, 3, 0)), u"qtcraft:air"_s);
        QCOMPARE(nameAt(base.offset(1, 4, 0)), u"qtcraft:air"_s);
        QCOMPARE(droppedCount(item("qtcraft:chorus_flower")), 2);
    }

    // Chorus fruit is eaten at full hunger, puts the eater on a safe place within 8 blocks and
    // waits a second before the next one.
    void chorusFruitTeleportsWithACooldown()
    {
        join();
        chat(u"/gamemode survival"_s);
        endStage();
        chat(u"/give chorus_fruit 3"_s);
        hold("qtcraft:chorus_fruit");
        const QcVec3 before = m_client->motion.position;
        send(QcMsg::ConsumeItem{});
        QCOMPARE(countOf(item("qtcraft:chorus_fruit")), 2);
        ticks(1);
        const QcVec3 after = m_server->entities().clients().front()->motion.position;
        QVERIFY(after.x != before.x || after.z != before.z || after.y != before.y);
        QVERIFY(std::abs(after.x - before.x) <= 8.5 && std::abs(after.z - before.z) <= 8.5);
        const std::optional<QcBlockId> under = m_server->world().blockAt(
            {static_cast<int>(std::floor(after.x)), static_cast<int>(std::floor(after.y)) - 1, static_cast<int>(std::floor(after.z))});
        QVERIFY(under && m_content->block(*under).solid);

        send(QcMsg::ConsumeItem{});
        QCOMPARE(countOf(item("qtcraft:chorus_fruit")), 2);
        ticks(20);
        send(QcMsg::ConsumeItem{});
        QCOMPARE(countOf(item("qtcraft:chorus_fruit")), 1);
    }
};

QTEST_GUILESS_MAIN(TestChorusGrowth)
#include "test_chorus_growth.moc"
