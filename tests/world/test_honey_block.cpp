// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/content/registry/QcAdvancementDefinition.h"
#include "common/content/registry/QcContentSerializer.h"
#include "common/inventory/QcCrafting.h"
#include "common/physics/QcEntityMotion.h"
#include "common/physics/QcPhysics.h"
#include "common/physics/QcPlayerInput.h"
#include "common/physics/QcWallSlide.h"
#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestCrafting.h"
#include "fixtures/QcTestStage.h"
#include "fixtures/QcTestWorld.h"

#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

// Honey and honeycomb blocks (decisions E-1300 to E-1302, E-1304): recipes, slow walking and low
// jumps on honey, softer falls on honey and hay, sliding down the side of honey (the speed, no
// slide on top or away from the wall, the fall that starts again) and the advancement for it.
class TestHoneyBlock : public QcServerTestFixture
{
    Q_OBJECT

private:
    QcBlockId block(const char *name) const { return *m_content->blockId(u"qtcraft:"_s + QString::fromLatin1(name)); }
    QcItemId baseItem(const char *name) const { return *m_content->itemId(u"qtcraft:"_s + QString::fromLatin1(name)); }
    QcServerClient &player() { return *m_server->entities().clients().front(); }

    // The result and count of a crafting grid of `size` x `size` with the listed cells filled;
    // empty when no recipe matches.
    std::pair<QString, int> crafted(const QList<std::pair<int, const char *>> &cells, int size) const
    {
        return QcTestUtil::crafted(*m_content, cells, size);
    }

    // A stone floor at y = 63 with `ground` on top of it at y = 64.
    QcTestWorld floorWorld(const char *ground) const
    {
        QcTestWorld world(*m_content);
        world.fillBox({-20, 63, -20}, {20, 63, 20}, block("stone"));
        world.fillBox({-20, 64, -20}, {20, 64, 20}, block(ground));
        return world;
    }
    // A stone floor at y = 63 and a honey wall at x = 0, z -2..2, from y = 64 up to y = 83, of
    // `content`.
    static QcTestWorld wallWorld(const QcContentRegistry &content)
    {
        QcTestWorld world(content);
        world.fillBox({-20, 63, -20}, {20, 63, 20}, *content.blockId(u"qtcraft:stone"_s));
        world.fillBox({0, 64, -2}, {0, 83, 2}, *content.blockId(u"qtcraft:honey_block"_s));
        return world;
    }
    // The content as the client gets it: written by the server and read back.
    static QcResult<QcContentRegistry> roundTrip(const QcContentRegistry &content)
    {
        QByteArray bytes;
        {
            QDataStream out(&bytes, QIODevice::WriteOnly);
            QcContentSerializer::write(content, out);
        }
        QDataStream in(bytes);
        return QcContentSerializer::read(in);
    }
    static QcEntityMotion standingAt(double y)
    {
        QcEntityMotion motion;
        motion.position = {0.5, y, 0.5};
        motion.onGround = true;
        return motion;
    }
    // Distance walked north in `ticks` ticks from a standstill on the ground of `world`.
    static double walked(const QcBlockAccess &world, double y, int ticks)
    {
        QcEntityMotion motion = standingAt(y);
        QcPlayerInput input;
        input.forward = 1.0f;
        for (int tick = 0; tick < ticks; ++tick) {
            motion.stepPlayer(input, world, QcPhysics::tickDuration, QcMovement::Walk);
        }
        return std::abs(motion.position.z - 0.5);
    }
    // Highest rise above the ground of one standing jump.
    static double jumpHeight(const QcBlockAccess &world, double y)
    {
        QcEntityMotion motion = standingAt(y);
        // Settle on the block first (honey is lower than a full block).
        for (int tick = 0; tick < 5; ++tick) {
            motion.stepPlayer({}, world, QcPhysics::tickDuration, QcMovement::Walk);
        }
        const double floor = motion.position.y;
        QcPlayerInput input;
        input.jump = true;
        double peak = floor;
        for (int tick = 0; tick < 30; ++tick) {
            motion.stepPlayer(input, world, QcPhysics::tickDuration, QcMovement::Walk);
            input.jump = false;
            peak = std::max(peak, motion.position.y);
        }
        return peak - floor;
    }
    // A player-sized body falling from `y` at `x` (pressing west into the wall with `press`);
    // returns the fastest fall seen after half a second, whether it slid and where it landed.
    struct Fall
    {
        double fastest = 0.0;
        bool slid = false;
        double landedY = 0.0;
    };
    static Fall fallBeside(const QcBlockAccess &world, double x, bool press, double y = 80.0)
    {
        QcEntityMotion motion;
        motion.position = {x, y, 0.5};
        QcPhysics::Steering steering;
        steering.wish = press ? QcVec3{-1.0, 0.0, 0.0} : QcVec3{};
        steering.speed = press ? QcPhysics::walkSpeed : 0.0;
        Fall fall;
        for (int tick = 0; tick < 400 && !motion.onGround; ++tick) {
            motion.step(steering, {}, world, QcPhysics::tickDuration);
            if (tick >= 10) {
                fall.fastest = std::min(fall.fastest, motion.velocity.y);
            }
            fall.slid = fall.slid || motion.slideWall.has_value();
        }
        fall.landedY = motion.position.y;
        return fall;
    }

    // A survival player on a stone floor with `ground` under the cell he stands in.
    void stage(const char *ground)
    {
        join();
        QcTestUtil::clearStage(*m_server, m_feet, 6, 24, id("qtcraft:stone"));
        m_server->world().setBlock(m_feet.offset(0, -1, 0), block(ground));
        chat(u"/gamerule mobSpawning false"_s);
        chat(u"/gamemode survival"_s);
        ticks(1);
    }
    void input(QcPlayerInput intent)
    {
        intent.sequence = ++m_sequence;
        intent.movementEpoch = m_client->healths.isEmpty() ? quint16{0} : m_client->healths.constLast().movementEpoch;
        m_client->connection.send(QcMsg::PlayerInput{intent});
        QcTestUtil::pump();
        ticks(1);
    }
    // Lets the player fall from (x, feet + height, z) without input until he lands; returns the
    // health lost.
    double fallFrom(double x, double height, double z)
    {
        const double before = player().health;
        player().motion.position = {x, m_feet.y + height, z};
        player().fallPeak = m_feet.y + height;
        player().motion.velocity = {};
        player().motion.onGround = false;
        for (int tick = 0; tick < 400 && !player().motion.onGround; ++tick) {
            input({});
        }
        if (!player().motion.onGround) {
            QcTestUtil::failCase(u"The player fell from %1 m without landing"_s.arg(height));
        }
        return before - player().health;
    }
    bool done(const char *name) const
    {
        const QcAdvancementDefinition *definition = m_content->advancements().find(u"qtcraft:"_s + QString::fromLatin1(name));
        return definition && m_server->entities().clients().front()->advancements.progress.isDone(*definition);
    }

    quint32 m_sequence = 0;

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    void recipes()
    {
        join();
        const QList<std::pair<int, const char *>> bottles{{0, "honey_bottle"}, {1, "honey_bottle"}, {2, "honey_bottle"}, {3, "honey_bottle"}};
        QCOMPARE(crafted(bottles, 2), std::make_pair(u"qtcraft:honey_block"_s, 1));
        const QList<std::pair<int, const char *>> back{{0, "honey_block"}, {1, "glass_bottle"}, {2, "glass_bottle"}, {3, "glass_bottle"}, {4, "glass_bottle"}};
        QCOMPARE(crafted(back, 3), std::make_pair(u"qtcraft:honey_bottle"_s, 4));
        const QList<std::pair<int, const char *>> combs{{0, "honeycomb"}, {1, "honeycomb"}, {2, "honeycomb"}, {3, "honeycomb"}};
        QCOMPARE(crafted(combs, 2), std::make_pair(u"qtcraft:honeycomb_block"_s, 1));
        QCOMPARE(crafted({{0, "honey_bottle"}}, 2), std::make_pair(u"qtcraft:sugar"_s, 3));
        // The honey bottles leave their glass bottles in the grid.
        QCOMPARE(QcCrafting::remainderOf(*m_content, baseItem("honey_bottle")), baseItem("glass_bottle"));
        // No way back from the honeycomb block.
        QCOMPARE(crafted({{0, "honeycomb_block"}}, 2).first, QString());
    }

    void honeySlowsWalkingAndJumping()
    {
        const QcTestWorld stone = floorWorld("stone");
        const QcTestWorld honey = floorWorld("honey_block");
        const double onStone = walked(stone, 65.0, 60);
        const double onHoney = walked(honey, 64.9375, 60);
        QVERIFY2(onHoney > 0.3 * onStone && onHoney < 0.5 * onStone, qPrintable(u"%1 vs %2"_s.arg(onHoney).arg(onStone)));
        // Half the jump velocity: about a quarter of the height.
        const double high = jumpHeight(stone, 65.0);
        const double low = jumpHeight(honey, 64.9375);
        QVERIFY2(low > 0.2 * high && low < 0.3 * high, qPrintable(u"%1 vs %2"_s.arg(low).arg(high)));
        QCOMPARE(m_content->block(block("honey_block")).surfaceSpeed, 0.4);
        QCOMPARE(m_content->block(block("honey_block")).surfaceJump, 0.5);
    }

    void bodiesSlideDownTheSide()
    {
        const QcTestWorld world = wallWorld(*m_content);
        // Pressed against the east side of the wall (from below its top at 84) it slides at 1 m/s.
        const Fall pressed = fallBeside(world, 1.4, true);
        QVERIFY(pressed.slid);
        QVERIFY2(std::abs(pressed.fastest - QcWallSlide::slideSpeed) < 1e-9, qPrintable(QString::number(pressed.fastest)));
        // Touching it without pushing (in its cell) it slides as well, as in the role model.
        const double touching = 1.0 - 0.0625 + QcPhysics::playerWidth / 2.0;
        QVERIFY(fallBeside(world, touching, false).slid);
        // A body a little away from the wall falls freely.
        const Fall apart = fallBeside(world, 1.0 + QcPhysics::playerWidth / 2.0 + 0.1, false);
        QVERIFY(!apart.slid);
        QVERIFY(apart.fastest < QcWallSlide::slidingBelow);
        // One falling onto the top of the wall does not slide either.
        const Fall onTop = fallBeside(world, 0.5, false, 90.0);
        QVERIFY(!onTop.slid);
        QCOMPARE(onTop.landedY, 84.0 - 0.0625);
    }

    void aSlowerFallDoesNotSlide()
    {
        // Touching the wall from a standstill in the air: the first tick falls slower than the
        // threshold and does not slide; the fall speeds up and slides once past it.
        const QcTestWorld world = wallWorld(*m_content);
        QcEntityMotion motion;
        motion.position = {1.0 - 0.0625 + QcPhysics::playerWidth / 2.0, 75.0, 0.5};
        motion.step({}, {}, world, QcPhysics::tickDuration);
        QVERIFY2(motion.velocity.y < 0.0 && motion.velocity.y >= QcWallSlide::slidingBelow, qPrintable(QString::number(motion.velocity.y)));
        QVERIFY(!motion.slideWall);
        for (int step = 1; step < 10 && !motion.slideWall; ++step) {
            motion.step({}, {}, world, QcPhysics::tickDuration);
        }
        // It slides down the honey block it touches.
        QVERIFY(motion.slideWall);
        QCOMPARE(motion.slideWall->x, 0);
        QCOMPARE(motion.slideWall->z, 0);
        QCOMPARE(motion.velocity.y, QcWallSlide::slideSpeed);

        // Rising or falling slower than the threshold keeps the velocity; faster, the sideways part
        // shrinks with the fall.
        QCOMPARE(QcWallSlide::slid({1.0, -2.0, 0.5}), QcVec3(1.0, QcWallSlide::slideSpeed, 0.5));
        const QcVec3 fast = QcWallSlide::slid({2.0, -4.0, 0.0});
        QCOMPARE(fast.y, QcWallSlide::slideSpeed);
        QCOMPARE(fast.x, 0.5);
    }

    void theClientSlidesLikeTheServer()
    {
        // The slide reaches the client with the content, so its prediction (stepPlayer with the
        // content it read) slides down the wall exactly as the server's step does, tick by tick.
        const QcResult<QcContentRegistry> read = roundTrip(*m_content);
        QVERIFY2(read, qPrintable(read ? QString() : read.error()));
        for (qsizetype i = 0; i < m_content->blocks().size(); ++i) {
            QCOMPARE(read->blocks()[i].slidesDown, m_content->blocks()[i].slidesDown);
        }
        QVERIFY(read->block(*read->blockId(u"qtcraft:honey_block"_s)).slidesDown);

        const QcTestWorld server = wallWorld(*m_content);
        const QcTestWorld client = wallWorld(*read);
        QcEntityMotion onServer;
        onServer.position = {1.0 - 0.0625 + QcPhysics::playerWidth / 2.0, 80.0, 0.5};
        QcEntityMotion onClient = onServer;
        int slidTicks = 0;
        for (int tick = 0; tick < 400 && !onServer.onGround; ++tick) {
            onServer.stepPlayer({}, server, QcPhysics::tickDuration, QcMovement::Walk);
            onClient.stepPlayer({}, client, QcPhysics::tickDuration, QcMovement::Walk);
            QCOMPARE(onClient.position, onServer.position);
            QCOMPARE(onClient.velocity, onServer.velocity);
            QCOMPARE(onClient.slideWall, onServer.slideWall);
            slidTicks += onServer.slideWall ? 1 : 0;
        }
        QVERIFY(onServer.onGround);
        // Most of the 16 m down it slid.
        QVERIFY2(slidTicks > 100, qPrintable(QString::number(slidTicks)));
    }

    void honeyAndHaySoftenFalls()
    {
        stage("stone");
        const double x = m_feet.x + 0.5;
        const double z = m_feet.z + 0.5;
        QCOMPARE(fallFrom(x, 13.0, z), 10.0);
        player().health = QcServerClient::maxHealth;
        m_server->world().setBlock(m_feet.offset(0, -1, 0), block("honey_block"));
        // A fifth, rounded up: 10 x 0.2 = 2.
        QCOMPARE(fallFrom(x, 13.0, z), 2.0);
        player().health = QcServerClient::maxHealth;
        m_server->world().setBlock(m_feet.offset(0, -1, 0), block("hay_block"));
        QCOMPARE(fallFrom(x, 13.0, z), 2.0);
    }

    void slidingBreaksTheFall()
    {
        stage("stone");
        // A honey wall 20 high west of the player; he falls beside it, touching it, unhurt.
        for (int dy = 0; dy < 20; ++dy) {
            m_server->world().setBlock(m_feet.offset(-1, dy, 0), block("honey_block"));
        }
        ticks(1);
        const double touching = m_feet.x - 0.0625 + QcPhysics::playerWidth / 2.0;
        QCOMPARE(fallFrom(touching, 18.0, m_feet.z + 0.5), 0.0);
        QVERIFY(done("sticky_situation"));
    }
};

QTEST_GUILESS_MAIN(TestHoneyBlock)
#include "test_honey_block.moc"
