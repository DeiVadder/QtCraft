// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcCircuitFixture.h"
#include "fixtures/QcTestUtil.h"
#include "worldgen/benchmark/QcFlyingMachine.h"

#include <utility>

using namespace Qt::StringLiterals;

// The slime and honey flying machine of the benchmark world "machines" (QcFlyingMachine, decision
// E-1330), built block by block: it stands until the slime its rear observer watches is placed,
// then keeps travelling east one block every 6 ticks like the two-piston machines of the role
// model, and stops whole at an immovable wall. Every case runs in all four turns (global data).
class TestFlyingMachine : public QcCircuitFixture
{
    Q_OBJECT

private:
    // The machine stands three blocks above the floor (slime would stick to it), its rear piston
    // at local (1 + east, machineY, 5), heading east.
    static constexpr int machineY = 3;

    // The local cell of the part `part` of a machine `east` blocks from its start.
    static QcBlockPos cellOf(const QcFlyingMachine::Part &part, int east)
    {
        return {1 + east + part.offset.x, machineY + part.offset.y, 5 + part.offset.z};
    }

    // Builds the machine block by block, letting the circuits see it; the last part, the slime
    // its rear observer watches, sets it off and is left out when `start` is false.
    void buildMachine(bool start)
    {
        const QList<QcFlyingMachine::Part> parts = QcFlyingMachine::parts();
        for (qsizetype i = 0; i + 1 < parts.size(); ++i) {
            const QcBlockPos cell = cellOf(parts[i], 0);
            put(cell.x, cell.y, cell.z, QString::fromLatin1(parts[i].state));
        }
        ticks(4);
        if (start) {
            const QcBlockPos cell = cellOf(parts.last(), 0);
            put(cell.x, cell.y, cell.z, QString::fromLatin1(parts.last().state));
        }
    }

    // How far east of its start the rear piston is; -1 when it is not in its row.
    int rearPistonAt() const
    {
        for (int x = 0; x < areaSize; ++x) {
            if (isBlock(x, machineY, 5, "signal_piston")) {
                return x - 1;
            }
        }
        return -1;
    }

    // The parts of the machine `east` blocks from its start that are not where they belong (the
    // last one left out unless `whole`), by block name.
    QString misplaced(int east, bool whole = true) const
    {
        QList<QcFlyingMachine::Part> parts = QcFlyingMachine::parts();
        if (!whole) {
            parts.removeLast();
        }
        QStringList wrong;
        for (const QcFlyingMachine::Part &part : std::as_const(parts)) {
            const QcBlockPos cell = cellOf(part, east);
            const QString name = QString::fromLatin1(part.state).section(u'[', 0, 0);
            if (!isBlock(cell.x, cell.y, cell.z, qPrintable(name))) {
                wrong.append(u"(%1, %2, %3) %4 instead of %5"_s.arg(cell.x).arg(cell.y).arg(cell.z).arg(look(cell.x, cell.y, cell.z), name));
            }
        }
        return wrong.join(u"; "_s);
    }

private slots:
    void initTestCase() { m_content = QcTestUtil::loadContent(); }

    void initTestCase_data() { addTurnRows(); }
    void init() { takeTurns(); }
    void cleanup() { closeWorld(); }

    void anUnstartedMachineStands()
    {
        buildArea();
        buildMachine(false);
        ticks(40);
        QCOMPARE(misplaced(0, false), QString());
    }

    void theMachineKeepsTravelling()
    {
        buildArea();
        buildMachine(true);
        // The observer fires 2 ticks after its slime arrives, then the rear half follows every
        // 6 ticks; in between the front half is a block ahead.
        ticks(2 + QcFlyingMachine::ticksPerBlock * 5 + 1);
        QCOMPARE(rearPistonAt(), 5);
        ticks(QcFlyingMachine::ticksPerBlock * 3);
        QCOMPARE(rearPistonAt(), 8);
    }

    void theMachineStopsAtAnImmovableWall()
    {
        buildArea();
        // Obsidian across the way: the front half reaches it after five blocks.
        for (int y = machineY - 1; y <= machineY + 2; ++y) {
            for (int z = 4; z <= 8; ++z) {
                put(9, y, z, u"obsidian"_s);
            }
        }
        buildMachine(true);
        ticks(2 + 6 * 12);
        // The front half's last honey stands against the wall; the machine is whole.
        QCOMPARE(rearPistonAt(), 5);
        QCOMPARE(misplaced(5), QString());
        ticks(30);
        QCOMPARE(rearPistonAt(), 5);
        QCOMPARE(misplaced(5), QString());
    }
};

QTEST_GUILESS_MAIN(TestFlyingMachine)
#include "test_flying_machine.moc"
