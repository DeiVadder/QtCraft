// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/physics/QcGlideFlight.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcProtocol.h"
#include "fixtures/QcTestWorld.h"

#include <QTest>

#include <cmath>

// Gliding with wings in the shared physics (decision E-1340): the role model's lift and drag from
// pitch and speed, the start on a jump while falling, the end on landing and in water, the rocket's
// push (E-1342) and the damage of a wall (E-1343).
namespace {

constexpr QcBlockId stone = 1;
constexpr QcBlockId water = 2;
constexpr double dt = QcPhysics::tickDuration;
constexpr double perTick = 20.0;

QcPlayerInput winged(float pitch = 0.0f)
{
    QcPlayerInput input;
    input.wings = true;
    input.pitch = pitch;
    return input;
}

QcPlayerInput starting(float pitch = 0.0f)
{
    QcPlayerInput input = winged(pitch);
    input.glide = true;
    input.jump = true;
    return input;
}

// A body high above the ground, falling at `sink` m/s.
QcEntityMotion falling(double sink = -2.0)
{
    QcEntityMotion motion;
    motion.position = {0.5, 200.0, 0.5};
    motion.velocity = {0.0, sink, 0.0};
    return motion;
}

void run(QcEntityMotion &motion, const QcPlayerInput &input, const QcBlockAccess &world, int ticks)
{
    for (int i = 0; i < ticks; ++i) {
        motion.stepPlayer(input, world, dt, QcMovement::Walk);
    }
}

double horizontal(const QcVec3 &v)
{
    return std::hypot(v.x, v.z);
}

} // namespace

class TestGlidePhysics : public QObject
{
    Q_OBJECT

private:
    QcContentRegistry m_content = qcMakeTestContent();

private slots:
    void oneTickFollowsTheRoleModel()
    {
        // From rest at a level view facing -Z, written out in blocks per tick: gravity 0.08 less
        // the lift 0.75, a tenth of the fall forward, a tenth of the gap to the view, drag.
        double vy = 0.08 * (-1.0 + 0.75);
        double vz = vy * 0.1;
        vy -= vz;
        vz = vz + (0.0 - vz) * 0.1;
        const QcVec3 v = QcGlideFlight::glided({}, 0.0f, 0.0f, false);
        QCOMPARE(v.x, 0.0);
        QVERIFY(std::abs(v.y - vy * 0.98 * perTick) < 1e-12);
        QVERIFY(std::abs(v.z - vz * 0.99 * perTick) < 1e-12);

        // Looking straight down there is no lift and nothing to steer: only gravity and drag.
        const QcVec3 dive = QcGlideFlight::glided({}, 0.0f, -90.0f, false);
        QVERIFY(std::abs(dive.y - (-0.08 * 0.98 * perTick)) < 1e-9);
        QVERIFY(horizontal(dive) < 1e-9);

        // Slow falling lowers the gravity to 0.01 while sinking.
        const QcVec3 slow = QcGlideFlight::glided({0.0, -1.0, 0.0}, 0.0f, -90.0f, true);
        QVERIFY(std::abs(slow.y - (-1.0 / perTick - 0.01) * 0.98 * perTick) < 1e-9);
    }

    void lookingUpTradesSpeedForClimb()
    {
        // At 20 m/s (1 block per tick) looking 30 degrees up: 0.04 x sin 30 of the speed goes,
        // 3.2 times that comes up.
        const QcVec3 v = QcGlideFlight::glided({0.0, 0.0, -20.0}, 0.0f, 30.0f, false);
        const double level = std::pow(std::cos(qDegreesToRadians(30.0)), 2.0);
        // Gravity less the lift, a tenth of that fall forward, then the climb.
        double vy = 0.08 * (-1.0 + level * 0.75);
        vy += vy * -0.1 * level;
        vy += 0.5 * 0.04 * 3.2;
        vy *= 0.98 * perTick;
        QVERIFY(std::abs(v.y - vy) < 1e-9);
        QVERIFY(v.y > 0.0);
        QVERIFY(horizontal(v) < 20.0);
    }

    void aSteadyGlideCarriesFarForEachMetreDown()
    {
        QcTestWorld world(m_content);
        QcEntityMotion motion = falling();
        motion.stepPlayer(starting(), world, dt, QcMovement::Walk);
        QVERIFY(motion.gliding);
        run(motion, winged(), world, 200);
        QVERIFY(motion.gliding);

        // A level view settles at about 10 blocks forward for each block down.
        const double sink = -motion.velocity.y;
        QVERIFY2(sink > 0.0, qPrintable(QString::number(sink)));
        QVERIFY2(horizontal(motion.velocity) > 8.0 * sink, qPrintable(QString::number(horizontal(motion.velocity) / sink)));
        // A dive is faster than the level glide.
        QcEntityMotion diving = motion;
        run(diving, winged(-40.0f), world, 60);
        QVERIFY(diving.velocity.length() > motion.velocity.length() * 1.5);
    }

    void startsOnlyWithWingsOnAJumpWhileFalling()
    {
        QcTestWorld world(m_content);
        QcEntityMotion motion = falling();
        QcPlayerInput noWings = starting();
        noWings.wings = false;
        motion.stepPlayer(noWings, world, dt, QcMovement::Walk);
        QVERIFY(!motion.gliding);

        motion.stepPlayer(winged(), world, dt, QcMovement::Walk);
        QVERIFY2(!motion.gliding, "falling alone does not open the wings");

        QcEntityMotion rising = falling(5.0);
        rising.stepPlayer(starting(), world, dt, QcMovement::Walk);
        QVERIFY2(!rising.gliding, "a jump on the way up does not open them");

        motion.stepPlayer(starting(), world, dt, QcMovement::Walk);
        QVERIFY(motion.gliding);
        // Taking the wings off ends the glide, and a flier never glides.
        motion.stepPlayer(QcPlayerInput{}, world, dt, QcMovement::Walk);
        QVERIFY(!motion.gliding);
    }

    void landingAndWaterEndTheGlide()
    {
        QcTestWorld world(m_content);
        world.fillBox({-150, 63, -150}, {150, 63, 150}, stone);
        QcEntityMotion motion = falling();
        motion.position.y = 70.0;
        motion.stepPlayer(starting(), world, dt, QcMovement::Walk);
        QVERIFY(motion.gliding);
        run(motion, winged(-20.0f), world, 80);
        QVERIFY(motion.onGround);
        QVERIFY(!motion.gliding);

        QcTestWorld lake(m_content);
        lake.fillBox({-60, 60, -60}, {60, 66, 60}, water);
        QcEntityMotion swimmer = falling();
        swimmer.position.y = 72.0;
        swimmer.stepPlayer(starting(), lake, dt, QcMovement::Walk);
        QVERIFY(swimmer.gliding);
        for (int i = 0; i < 80 && swimmer.gliding; ++i) {
            swimmer.stepPlayer(winged(-30.0f), lake, dt, QcMovement::Walk);
        }
        QVERIFY(swimmer.inWater);
        QVERIFY(!swimmer.gliding);
    }

    void aCobwebBrakesTheGlide()
    {
        // A slowing block brakes a glide like any other movement (decision E-1340).
        QcContentRegistry content = qcMakeTestContent();
        QcBlockDefinition web;
        web.name = QStringLiteral("test:web");
        web.solid = false;
        web.opaque = false;
        web.slowsInside = 0.25;
        web.faceTextures.fill(QStringLiteral("test:web"));
        const QcResult<QcBlockId> registered = content.registerBlock(web);
        QVERIFY(registered.has_value());
        const QcBlockId webId = *registered;

        QcTestWorld open(content);
        QcTestWorld webbed(content);
        webbed.fillBox({-2, 196, -6}, {2, 203, 2}, webId);
        QcEntityMotion free = falling();
        free.velocity = {0.0, -2.0, -20.0};
        QcEntityMotion caught = free;
        free.stepPlayer(starting(), open, dt, QcMovement::Walk);
        caught.stepPlayer(starting(), webbed, dt, QcMovement::Walk);
        QVERIFY(free.gliding && caught.gliding);
        QVERIFY(!free.slowed);
        QVERIFY(caught.slowed);
        QVERIFY(std::abs(horizontal(caught.velocity) - 0.25 * horizontal(free.velocity)) < 1e-9);
    }

    void aRocketPushesAlongTheViewForItsFlight()
    {
        QCOMPARE(QcGlideFlight::boostTicks(1), 25);
        QCOMPARE(QcGlideFlight::boostTicks(2), 35);
        QCOMPARE(QcGlideFlight::boostTicks(3), 45);

        // One tick of the push from rest: 0.1 of the view plus half of 1.5 along it.
        const QcVec3 pushed = QcGlideFlight::boosted({}, 90.0f, 0.0f);
        QVERIFY(std::abs(pushed.x - (0.1 + 0.75) * perTick) < 1e-9);

        QcTestWorld world(m_content);
        QcEntityMotion motion = falling();
        motion.stepPlayer(starting(), world, dt, QcMovement::Walk);
        QcPlayerInput fire = winged(20.0f);
        fire.rocket = 1;
        motion.stepPlayer(fire, world, dt, QcMovement::Walk);
        QCOMPARE(motion.boostTicks, quint8{24});
        run(motion, winged(20.0f), world, 24);
        QCOMPARE(motion.boostTicks, quint8{0});
        // Near the rocket's 1.5 blocks per tick along the view, climbing.
        QVERIFY2(motion.velocity.length() > 25.0, qPrintable(QString::number(motion.velocity.length())));
        QVERIFY(motion.velocity.y > 0.0);
    }

    void aRocketDoesNothingOutsideAGlide()
    {
        QcTestWorld world(m_content);
        QcEntityMotion motion = falling();
        QcPlayerInput fire = winged();
        fire.rocket = 3;
        motion.stepPlayer(fire, world, dt, QcMovement::Walk);
        QVERIFY(!motion.gliding);
        QCOMPARE(motion.boostTicks, quint8{0});
    }

    void wallsHurtBeyondTheHarmlessLoss()
    {
        // 1 block per tick to a stop: (1 - 0.3) x 10.
        QVERIFY(std::abs(QcGlideFlight::wallDamage(20.0, 0.0) - 7.0) < 1e-9);
        QCOMPARE(QcGlideFlight::wallDamage(6.0, 0.0), 0.0);
        QCOMPARE(QcGlideFlight::wallDamage(20.0, 19.0), 0.0);
    }

    void theProtocolRefusesRocketsBeyondTheLongestFlight()
    {
        QcPlayerInput input;
        input.rocket = static_cast<quint8>(QcGlideFlight::maxRocketFlight);
        QVERIFY(QcProtocol::decode(QcProtocol::encode(QcMsg::PlayerInput{input}), QcProtocol::Peer::Client).has_value());
        input.rocket = static_cast<quint8>(QcGlideFlight::maxRocketFlight + 1);
        QVERIFY(!QcProtocol::decode(QcProtocol::encode(QcMsg::PlayerInput{input}), QcProtocol::Peer::Client).has_value());
    }
};

QTEST_GUILESS_MAIN(TestGlidePhysics)
#include "test_glide_physics.moc"
