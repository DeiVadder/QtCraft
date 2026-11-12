// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcCircuitFixture.h"
#include "fixtures/QcTestUtil.h"

#include <initializer_list>

using namespace Qt::StringLiterals;

// Slime and honey blocks on pistons (decision E-1303): a glue block takes the blocks beside it
// along and a sticky piston pulls the whole group back, honey and slime do not stick to each
// other, immovable and breaking blocks stay or break, the push limit counts the whole group, a
// pull that cannot happen leaves the blocks, and a chest in a group keeps its contents. Every case
// runs in all four turns (global data).
class TestStickyBlocks : public QcCircuitFixture
{
    Q_OBJECT

private:
    // A block at local (x, y, z), as authored for no turns.
    struct Cell
    {
        int x;
        int y;
        int z;
        const char *name;
    };

    // A lever at (0, 1, 5) on a stone and a sticky piston at (1, 1, 5) pointing east, one block
    // above the floor: glue blocks on the floor would take it along.
    void piston()
    {
        put(0, 0, 5, u"stone"_s);
        put(0, 1, 5, u"lever[attach=floor]"_s);
        put(1, 1, 5, u"sticky_signal_piston[facing=east]"_s);
    }
    // Places `cells` and lets the circuits see them.
    void place(std::initializer_list<Cell> cells)
    {
        for (const Cell &cell : cells) {
            put(cell.x, cell.y, cell.z, QString::fromLatin1(cell.name));
        }
        ticks(1);
    }
    // The cells of `cells` that do not hold their block (by name), with what they hold; empty
    // when all do.
    QString mismatches(std::initializer_list<Cell> cells) const
    {
        QStringList wrong;
        for (const Cell &cell : cells) {
            if (!isBlock(cell.x, cell.y, cell.z, cell.name)) {
                wrong.append(u"(%1, %2, %3) %4 instead of %5"_s.arg(cell.x).arg(cell.y).arg(cell.z).arg(look(cell.x, cell.y, cell.z),
                                                                                                QString::fromLatin1(cell.name)));
            }
        }
        return wrong.join(u"; "_s);
    }
    // Flips the lever and lets the piston finish its move.
    void toggle()
    {
        flip(0, 1, 5);
        ticks(4);
    }
    bool extended() const { return flag(1, 1, 5, u"extended"_s); }
    // A chest with five diamonds at local (x, y, z).
    void chestWithDiamonds(int x, int y, int z)
    {
        put(x, y, z, u"chest[facing=south]"_s);
        QVERIFY(ensureEntity(at(x, y, z)));
        m_server->blockEntities().container(at(x, y, z))->stacks[0] = {item("qtcraft:diamond"), 5, 0};
    }
    // The diamonds in the chest at local (x, y, z); -1 without a chest there.
    int diamondsAt(int x, int y, int z) const
    {
        const QcBlockEntities::Container *chest = m_server->blockEntities().container(at(x, y, z));
        return chest ? chest->stacks[0].count : -1;
    }

private slots:
    void initTestCase() { m_content = QcTestUtil::loadContent(); }

    void initTestCase_data()
    {
        QTest::addColumn<int>("turns");
        for (int turns = 0; turns < 4; ++turns) {
            QTest::addRow("turns %d", turns) << turns;
        }
    }

    void init()
    {
        QFETCH_GLOBAL(int, turns);
        m_turns = turns;
    }

    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void slimeTakesItsNeighboursAlong()
    {
        buildArea();
        piston();
        // Obsidian beside the slime stays where it is; the stone at (2, 2, 6) is stuck only to the
        // stone above the slime, which is no glue.
        place({{2, 1, 5, "slime_block"}, {2, 2, 5, "stone"}, {2, 1, 6, "oak_planks"}, {2, 1, 4, "obsidian"}, {2, 2, 6, "stone"}});

        toggle();
        QVERIFY(extended());
        QCOMPARE(mismatches({{3, 1, 5, "slime_block"}, {3, 2, 5, "stone"}, {3, 1, 6, "oak_planks"}, {2, 1, 4, "obsidian"}, {2, 2, 6, "stone"},
                             {2, 2, 5, "air"}}),
                 QString());

        // Retracting, the sticky piston pulls the whole group back.
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {2, 2, 5, "stone"}, {2, 1, 6, "oak_planks"}, {3, 1, 5, "air"}, {3, 2, 5, "air"},
                             {3, 1, 6, "air"}}),
                 QString());
    }

    void honeyAndSlimeDoNotStick()
    {
        buildArea();
        piston();
        // Side by side across the move: the honey above the slime stays.
        place({{2, 1, 5, "slime_block"}, {2, 2, 5, "honey_block"}});
        toggle();
        QCOMPARE(mismatches({{3, 1, 5, "slime_block"}, {2, 2, 5, "honey_block"}}), QString());
        toggle();
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}}), QString());

        // In a line the slime pushes the honey, but pulls only itself back: the halves part.
        putAt(at(2, 2, 5), qcAirBlockId);
        place({{3, 1, 5, "honey_block"}, {3, 2, 5, "stone"}});
        toggle();
        QCOMPARE(mismatches({{3, 1, 5, "slime_block"}, {4, 1, 5, "honey_block"}, {4, 2, 5, "stone"}}), QString());
        toggle();
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {3, 1, 5, "air"}, {4, 1, 5, "honey_block"}, {4, 2, 5, "stone"}}), QString());
    }

    void honeySticksLikeSlimeAndBreaksWhatGivesWay()
    {
        buildArea();
        piston();
        // A torch in the way of a stuck block breaks.
        place({{2, 1, 5, "honey_block"}, {2, 1, 6, "honey_block"}, {2, 2, 6, "stone"}, {3, 0, 6, "stone"}, {3, 1, 6, "torch"}});
        toggle();
        QCOMPARE(mismatches({{3, 1, 5, "honey_block"}, {3, 1, 6, "honey_block"}, {3, 2, 6, "stone"}, {2, 2, 6, "air"}}), QString());
    }

    void aPulledGroupBreaksWhatGivesWay()
    {
        buildArea();
        piston();
        place({{2, 1, 5, "slime_block"}});
        toggle();
        // A stone stuck to the pulled slime comes back into the cell of a torch, which breaks.
        place({{3, 1, 6, "stone"}, {2, 0, 6, "stone"}, {2, 1, 6, "torch"}});
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {2, 1, 6, "stone"}, {3, 1, 5, "air"}, {3, 1, 6, "air"}}), QString());
    }

    void theLimitCountsTheWholeGroup()
    {
        buildArea();
        piston();
        // The slime, three blocks stuck to it and nine pushed in front: 13 blocks are too many.
        place({{2, 1, 5, "slime_block"}, {2, 2, 5, "stone"}, {2, 1, 4, "stone"}, {2, 1, 6, "stone"}});
        for (int x = 3; x < 12; ++x) {
            put(x, 1, 5, u"stone"_s);
        }
        ticks(1);
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}}), QString());

        // Twelve move.
        flip(0, 1, 5);
        ticks(1);
        putAt(at(11, 1, 5), qcAirBlockId);
        ticks(1);
        toggle();
        QVERIFY(extended());
        QCOMPARE(mismatches({{3, 1, 5, "slime_block"}, {3, 1, 4, "stone"}, {11, 1, 5, "stone"}}), QString());
    }

    void aStuckBlockAgainstAWallStopsThePiston()
    {
        buildArea();
        piston();
        // The stone stuck to the slime would have to move into obsidian.
        place({{2, 1, 5, "slime_block"}, {2, 1, 6, "stone"}, {3, 1, 6, "obsidian"}});
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {2, 1, 6, "stone"}}), QString());
    }

    void aPullThatCannotHappenLeavesTheBlocks()
    {
        buildArea();
        piston();
        place({{2, 1, 5, "slime_block"}});
        toggle();
        QVERIFY(extended());

        // Blocked: the stone stuck to the slime would have to come back into obsidian. The piston
        // retracts all the same and the group stays.
        place({{3, 2, 5, "stone"}, {2, 2, 5, "obsidian"}});
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "air"}, {3, 1, 5, "slime_block"}, {3, 2, 5, "stone"}, {2, 2, 5, "obsidian"}}), QString());
    }

    void aPullOverTheLimitLeavesTheBlocks()
    {
        buildArea();
        piston();
        place({{2, 1, 5, "slime_block"}});
        toggle();
        QVERIFY(extended());

        // A sheet of 12 slime blocks across the pull (y 1 to 4, z 4 to 6) and a stone glued to it
        // behind: 13 blocks are too many to pull.
        for (int y = 1; y <= 4; ++y) {
            for (int z = 4; z <= 6; ++z) {
                put(3, y, z, u"slime_block"_s);
            }
        }
        place({{4, 1, 5, "stone"}});
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "air"}, {3, 1, 5, "slime_block"}, {3, 4, 6, "slime_block"}, {4, 1, 5, "stone"}}), QString());

        // Without the stone the twelve come back.
        putAt(at(4, 1, 5), qcAirBlockId);
        toggle();
        toggle();
        QVERIFY(!extended());
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {2, 4, 6, "slime_block"}, {3, 1, 5, "air"}, {3, 4, 6, "air"}}), QString());
    }

    void aChestInAGroupTakesItsContents()
    {
        buildArea();
        piston();
        place({{2, 1, 5, "slime_block"}});
        chestWithDiamonds(2, 1, 6);
        ticks(1);
        toggle();
        QCOMPARE(mismatches({{3, 1, 5, "slime_block"}, {3, 1, 6, "chest"}, {2, 1, 6, "air"}}), QString());
        QCOMPARE(diamondsAt(3, 1, 6), 5);
        QCOMPARE(diamondsAt(2, 1, 6), -1);

        // Pulled back, it brings them along.
        toggle();
        QCOMPARE(mismatches({{2, 1, 5, "slime_block"}, {2, 1, 6, "chest"}, {3, 1, 6, "air"}}), QString());
        QCOMPARE(diamondsAt(2, 1, 6), 5);
        QCOMPARE(diamondsAt(3, 1, 6), -1);
    }

    void theBaseStaysBesideAGroup()
    {
        buildArea();
        piston();
        // A slime above the piston base is glued to the group in front: it moves along, the base
        // beside it stays and extends.
        place({{2, 1, 5, "slime_block"}, {2, 2, 5, "slime_block"}, {1, 2, 5, "slime_block"}});
        toggle();
        QVERIFY(extended());
        QCOMPARE(mismatches({{1, 1, 5, "sticky_signal_piston"}, {3, 1, 5, "slime_block"}, {3, 2, 5, "slime_block"}, {2, 2, 5, "slime_block"},
                             {1, 2, 5, "air"}}),
                 QString());
    }
};

QTEST_GUILESS_MAIN(TestStickyBlocks)
#include "test_sticky_blocks.moc"
