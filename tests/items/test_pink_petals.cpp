// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestUtil.h"

using namespace Qt::StringLiterals;

// Pink petals through the server (decision E-1492), as in the role model: petals placed onto
// petals add a bunch up to four, bone meal adds one and on four bunches drops a petal, and broken
// petals drop one item per bunch.
class TestPinkPetals : public QcServerTestFixture
{
    Q_OBJECT

private:
    void hold(const char *name)
    {
        const int slot = slotOf(item(name));
        QVERIFY2(slot >= 0 && slot < 9, name);
        send(QcMsg::SelectHotbarSlot{slot});
    }

    [[nodiscard]] QString amountAt(QcBlockPos pos) const
    {
        const QcBlockId block = *m_server->world().blockAt(pos);
        if (!m_content->isSameBlock(block, id("qtcraft:pink_petals"))) {
            return m_content->block(block).name;
        }
        return m_content->property(block, u"amount"_s);
    }

private slots:
    void petalsPlacedOntoPetalsAddABunch()
    {
        join();
        chat(u"/give pink_petals 8"_s);
        hold("qtcraft:pink_petals");
        const QcBlockPos ground = m_feet.offset(2, -1, 0);
        const QcBlockPos petals = ground.offset(0, 1, 0);

        send(QcMsg::UseItem{ground, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"1"_s);

        // Aimed at the petals themselves, then at the ground under them again.
        send(QcMsg::UseItem{petals, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"2"_s);
        send(QcMsg::UseItem{ground, QcBlockFace::Up});
        idle(2);
        send(QcMsg::UseItem{petals, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"4"_s);
        QCOMPARE(countOf(item("qtcraft:pink_petals")), 4);

        // Four bunches are full: nothing more goes into that cell, and none onto the petals.
        send(QcMsg::UseItem{petals, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"4"_s);
        QCOMPARE(amountAt(petals.offset(0, 1, 0)), u"qtcraft:air"_s);
        QCOMPARE(countOf(item("qtcraft:pink_petals")), 4);
    }

    void boneMealAddsABunchAndDropsOneWhenFull()
    {
        join();
        chat(u"/give bone_meal 3"_s);
        hold("qtcraft:bone_meal");
        const QcBlockPos petals = m_feet.offset(2, 0, 0);
        const QcBlockId three = m_content->withProperty(id("qtcraft:pink_petals"), u"amount"_s, u"3"_s);
        m_server->world().setBlock(petals, three);

        send(QcMsg::UseItem{petals, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"4"_s);
        QCOMPARE(droppedCount(item("qtcraft:pink_petals")), 0);

        send(QcMsg::UseItem{petals, QcBlockFace::Up});
        idle(2);
        QCOMPARE(amountAt(petals), u"4"_s);
        QCOMPARE(droppedCount(item("qtcraft:pink_petals")), 1);
        QCOMPARE(countOf(item("qtcraft:bone_meal")), 1);
    }

    void brokenPetalsDropOneItemPerBunch()
    {
        join();
        const QcBlockPos petals = m_feet.offset(2, 0, 0);
        m_server->world().setBlock(petals, m_content->withProperty(id("qtcraft:pink_petals"), u"amount"_s, u"3"_s));
        send(QcMsg::StartMining{petals});
        send(QcMsg::FinishMining{petals});
        idle(2);
        QCOMPARE(*m_server->world().blockAt(petals), qcAirBlockId);
        QCOMPARE(droppedCount(item("qtcraft:pink_petals")), 3);
    }
};

QTEST_MAIN(TestPinkPetals)
#include "test_pink_petals.moc"
