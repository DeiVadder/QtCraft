// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcSpawnerActivity.h"

#include <QTest>

#include <algorithm>
#include <cmath>

// How the client shows a monster spawner working (decisions E-1451 to E-1453): it works while the
// local player is within its range of the block's centre; then its creature turns by
// 1000 / (delay + 200) a tick, faster the nearer the next cycle, and it gives off one smoke and one
// flame inside its block each tick; idle, the creature stands still and nothing comes off; a
// cycle's creatures each puff 20 smoke and 20 flames around the block.
class TestSpawnerActivity : public QObject
{
    Q_OBJECT

private:
    static constexpr QcBlockPos at{10, 40, -7};

    static QcMsg::SpawnerDisplay displayOf(quint32 delay, int spawned = 0)
    {
        return {at, 2, delay, 16.0, static_cast<quint8>(spawned)};
    }

    static QcVec3 centre() { return {at.x + 0.5, at.y + 0.5, at.z + 0.5}; }

    static qsizetype countOf(const QList<QcSpawnerActivity::Emission> &emissions, QcParticleKind kind)
    {
        return std::ranges::count_if(emissions, [kind](const QcSpawnerActivity::Emission &emission) { return emission.kind == kind; });
    }

    static bool inside(const QcVec3 &point, QcBlockPos cell, double margin)
    {
        const auto within = [margin](double value, int low) { return value >= low - margin && value <= low + 1.0 + margin; };
        return within(point.x, cell.x) && within(point.y, cell.y) && within(point.z, cell.z);
    }

private slots:
    // Active within 16 blocks of the block's centre, measured in a straight line; the range the
    // server sent counts.
    void activeByDistance()
    {
        QVERIFY(QcSpawnerActivity::isActive(at, 16.0, centre()));
        QVERIFY(QcSpawnerActivity::isActive(at, 16.0, centre() + QcVec3{16.0, 0.0, 0.0}));
        QVERIFY(!QcSpawnerActivity::isActive(at, 16.0, centre() + QcVec3{16.01, 0.0, 0.0}));
        QVERIFY(!QcSpawnerActivity::isActive(at, 16.0, centre() + QcVec3{12.0, 0.0, 12.0}));
        QVERIFY(QcSpawnerActivity::isActive(at, 24.0, centre() + QcVec3{12.0, 0.0, 12.0}));

        QcSpawnerActivity activity;
        activity.show(displayOf(300));
        activity.tick(centre() + QcVec3{0.0, 0.0, 20.0});
        QVERIFY(!activity.spawners()[at].active);
        activity.tick(centre() + QcVec3{0.0, 0.0, 15.0});
        QVERIFY(activity.spawners()[at].active);
        // A spectator or a dead player wakes none.
        activity.tick(std::nullopt);
        QVERIFY(!activity.spawners()[at].active);
        QVERIFY(activity.emissions().size() == 2);
    }

    // The role model's spin: 1000 / (delay + 200) a tick, 2.5 at a delay of 200, 5 at 0; drawn ten
    // times as many degrees. The delay counts down only while it works.
    void spinSpeedFollowsTheDelay()
    {
        QCOMPARE(QcSpawnerActivity::spinStep(200), 2.5);
        QCOMPARE(QcSpawnerActivity::spinStep(0), 5.0);
        QCOMPARE(QcSpawnerActivity::spinStep(800), 1.0);
        QVERIFY(QcSpawnerActivity::spinStep(100) > QcSpawnerActivity::spinStep(101));

        QcSpawnerActivity activity;
        activity.show(displayOf(201));
        const double start = activity.spawners()[at].spin;
        activity.tick(centre());
        const QcSpawnerActivity::Spawner &spawner = activity.spawners()[at];
        QCOMPARE(spawner.delay, 200u);
        QCOMPARE(spawner.spin - spawner.previousSpin, 2.5);
        QCOMPARE(spawner.previousSpin, start);
        QCOMPARE(QcSpawnerActivity::yawAt(spawner, 0.5), std::fmod((start + 1.25) * 10.0, 360.0));

        // Idle: nothing turns, nothing counts down.
        activity.tick(centre() + QcVec3{40.0, 0.0, 0.0});
        QCOMPARE(activity.spawners()[at].delay, 200u);
        QCOMPARE(activity.spawners()[at].spin, activity.spawners()[at].previousSpin);

        // At 0 it stays at the fastest turn until the server's next delay arrives.
        activity.show(displayOf(0));
        activity.tick(centre());
        QCOMPARE(activity.spawners()[at].delay, 0u);
        QCOMPARE(activity.spawners()[at].spin - activity.spawners()[at].previousSpin, 5.0);
        activity.show(displayOf(600));
        activity.tick(centre());
        QCOMPARE(activity.spawners()[at].spin - activity.spawners()[at].previousSpin, 1000.0 / 799.0);
    }

    // The turn wraps without turning back between two ticks.
    void spinWrapsForward()
    {
        QcSpawnerActivity activity;
        activity.show(displayOf(0));
        for (int tick = 0; tick < 200; ++tick) {
            activity.tick(centre());
            const QcSpawnerActivity::Spawner &spawner = activity.spawners()[at];
            QVERIFY(spawner.spin < 360.0);
            QCOMPARE(spawner.spin - spawner.previousSpin, 5.0);
        }
    }

    // One smoke and one flame inside the block each tick while it works, none while idle; old
    // ones leave the list after keptTicks.
    void particlesOnlyWhileActive()
    {
        QcSpawnerActivity activity;
        activity.show(displayOf(300));
        activity.tick(centre() + QcVec3{30.0, 0.0, 0.0});
        QVERIFY(activity.emissions().isEmpty());

        activity.tick(centre());
        QCOMPARE(countOf(activity.emissions(), QcParticleKind::Smoke), 1);
        QCOMPARE(countOf(activity.emissions(), QcParticleKind::Flame), 1);
        for (const QcSpawnerActivity::Emission &emission : activity.emissions()) {
            QVERIFY(inside(emission.position, at, 0.0));
        }
        QCOMPARE(activity.emissions().at(0).position, activity.emissions().at(1).position);

        for (int tick = 0; tick < 10; ++tick) {
            activity.tick(centre());
        }
        QCOMPARE(activity.emissions().size(), 2 * static_cast<qsizetype>(QcSpawnerActivity::keptTicks));
        for (quint64 tick = 0; tick < QcSpawnerActivity::keptTicks; ++tick) {
            activity.tick(centre() + QcVec3{0.0, 30.0, 0.0});
        }
        QVERIFY(activity.emissions().isEmpty());
    }

    // A cycle that brought forth creatures puffs 20 smoke and 20 flames for each within a block of
    // the block's centre, near or far; since() hands each emission once.
    void spawnPuffs()
    {
        QcSpawnerActivity activity;
        activity.show(displayOf(300, 3));
        QCOMPARE(countOf(activity.emissions(), QcParticleKind::Smoke), 60);
        QCOMPARE(countOf(activity.emissions(), QcParticleKind::Flame), 60);
        for (const QcSpawnerActivity::Emission &emission : activity.emissions()) {
            QVERIFY(inside(emission.position, at, 0.5));
        }

        const quint64 last = activity.emissions().constLast().serial;
        QVERIFY(activity.since(last).isEmpty());
        activity.tick(centre());
        QCOMPARE(activity.since(last).size(), 2);
        // A list that started anew hands all it has.
        QcSpawnerActivity fresh;
        fresh.show(displayOf(300, 1));
        QCOMPARE(fresh.since(last).size(), 40);
    }

    // A display without a kind forgets the spawner; a chunk that leaves takes its spawners along.
    void forgetsSpawners()
    {
        QcSpawnerActivity activity;
        activity.show(displayOf(300));
        activity.show({{at.x + 40, at.y, at.z}, 1, 0, 16.0, 0});
        QCOMPARE(activity.spawners().size(), 2);
        activity.show({at, -1, 0, 16.0, 0});
        QCOMPARE(activity.spawners().size(), 1);
        activity.removeChunk(QcBlockPos{at.x + 40, at.y, at.z}.chunk());
        QVERIFY(activity.spawners().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestSpawnerActivity)
#include "test_spawner_activity.moc"
