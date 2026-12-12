// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcPortalShapes.h"
#include "common/physics/QcPhysics.h"
#include "fixtures/QcEndPortalFixture.h"
#include "server/projectiles/QcSeekFlight.h"
#include "worldgen/end/QcEndGenerator.h"

#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

// The way into the End (stage 90.2, decisions E-1200 to E-1205): shade eyes fly towards the
// nearest stronghold and drop or break, twelve of them in the frames of a ring light the end
// portal, which leads to the platform of the End; the way back before the guardian is beaten is
// dying, and an end portal in the End leads to the world spawn. Ticks are stepped by hand.
class TestEndPortal : public QcEndPortalFixture
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        m_client.reset();
        m_server.reset();
    }

    // The shipped portal, eye and recipe as the role model has them.
    void theEndPortalIsData()
    {
        const QcPortalDefinition &portal = endPortal();
        QCOMPARE(portal.to, endName());
        QCOMPARE(portal.shape, QcPortalDefinition::Shape::Ring);
        QCOMPARE(portal.minWidth, 5);
        QCOMPARE(portal.maxWidth, 5);
        QCOMPARE(portal.trigger, QcPortalDefinition::Trigger::Item);
        QCOMPARE(portal.triggerItem, u"qtcraft:shade_eye"_s);
        QVERIFY(portal.facesInward);
        QCOMPARE(portal.link, QcPortalDefinition::Link::Fixed);
        QCOMPARE(portal.back, QcPortalDefinition::Back::Respawn);
        QCOMPARE(portal.survivalWait, 0.0);
        QCOMPARE(portal.insertSound, u"qtcraft:block.end_portal_frame.fill"_s);

        const QcProjectileDefinition *eye = m_content->projectile(u"qtcraft:shade_eye"_s);
        QVERIFY(eye && eye->seek);
        QCOMPARE(eye->seek->structure, u"stronghold"_s);
        QCOMPARE(eye->seek->keepChance, 0.8);
        QCOMPARE(eye->seek->reach, 12.0);
        QCOMPARE(eye->seek->rise, 8.0);
        // 80 ticks of flight, as in the role model.
        QCOMPARE(static_cast<int>(std::lround(eye->flightSeconds / QcPhysics::tickDuration)), 80);

        // The client gets what its hand needs of the portal with the content.
        QByteArray bytes;
        QDataStream out(&bytes, QIODevice::WriteOnly);
        m_content->writeTo(out);
        QDataStream in(bytes);
        const QcResult<QcContentRegistry> synced = QcContentRegistry::readFrom(in);
        QVERIFY(synced);
        const QcPortalDefinition *copy = synced->worldgen().portal(u"qtcraft:end"_s);
        QVERIFY(copy);
        QCOMPARE(copy->triggerItem, portal.triggerItem);
        QCOMPARE(copy->trigger, portal.trigger);
        QCOMPARE(copy->insertProperty, portal.insertProperty);
        QCOMPARE(copy->insertValue, portal.insertValue);
        QCOMPARE(copy->frame, portal.frame);
        QCOMPARE(copy->from, portal.from);
        QCOMPARE(copy->to, portal.to);
    }

    // Far away it aims 12 blocks ahead and 8 up; it reaches that point and hovers there; near, it
    // aims at the place itself.
    void theEyeFliesAsInTheRoleModel()
    {
        const QcSeekDefinition seek = *m_content->projectile(u"qtcraft:shade_eye"_s)->seek;
        const QcVec3 start{0.5, 70.0, 0.5};
        const QcVec3 far = QcSeekFlight::aimFor(start, {1000.5, 30.0, 0.5}, seek);
        QVERIFY((far - QcVec3{12.5, 78.0, 0.5}).length() < 1e-9);
        const QcVec3 near{5.5, 30.0, -4.5};
        QVERIFY((QcSeekFlight::aimFor(start, near, seek) - near).length() < 1e-9);

        // The first five ticks by hand with the role model's numbers (blocks per tick): it moves,
        // then its speed along the ground grows by 0.25 % of (distance - speed) and its climb by
        // 1.5 % of (1 - climb).
        struct Tick
        {
            double x, y, speedX, climb;
        };
        static constexpr std::array<Tick, 5> byHand{{{0.5, 70.0, 0.03, 0.015},
                                                     {0.53, 70.015, 0.05985, 0.029775},
                                                     {0.58985, 70.044775, 0.08947575, 0.044328375},
                                                     {0.67932575, 70.089103375, 0.11880374625, 0.058663449375},
                                                     {0.79812949625, 70.147766824375, 0.14776141314375, 0.072783497634375}}};
        QcEntityMotion motion;
        motion.position = start;
        for (const Tick &expected : byHand) {
            motion = QcSeekFlight::step(motion, far, QcPhysics::tickDuration);
            const QcVec3 perTick = motion.velocity * QcPhysics::tickDuration;
            QVERIFY(std::abs(motion.position.x - expected.x) < 1e-9 && std::abs(motion.position.y - expected.y) < 1e-9);
            QVERIFY(std::abs(perTick.x - expected.speedX) < 1e-9 && std::abs(perTick.y - expected.climb) < 1e-9);
            QVERIFY(std::abs(motion.position.z - start.z) < 1e-9 && std::abs(perTick.z) < 1e-9);
        }

        motion.position = start;
        motion.velocity = {};
        double closest = (far - start).length();
        for (int tick = 0; tick < 60; ++tick) {
            motion = QcSeekFlight::step(motion, far, QcPhysics::tickDuration);
            const double distance = std::hypot(far.x - motion.position.x, far.z - motion.position.z);
            // It closes in steadily; within a block of the point it swings round it, braked.
            QVERIFY2(distance <= closest + 0.05 || distance < 1.0, qPrintable(u"tick %1"_s.arg(tick)));
            closest = std::min(closest, distance);
        }
        QVERIFY2((motion.position - far).length() < 0.5, qPrintable(u"%1 %2 %3"_s.arg(motion.position.x).arg(motion.position.y).arg(motion.position.z)));
    }

    // Thrown, it flies through the air for 80 ticks and then drops as an item four times in five,
    // else it shatters; each throw uses an eye. Where no stronghold is it stays in the hand.
    void eyesSeekTheStrongholdAndDropOrBreak()
    {
        joinBesideStronghold();
        holdEyes(eyesPerRound);
        const QcItemId eye = item("qtcraft:shade_eye");

        send(QcMsg::ThrowItem{});
        QCOMPARE(m_server->entities().projectiles().all().size(), 1);
        const QcProjectile &flying = m_server->entities().projectiles().all().constFirst();
        const QcVec3 start = flying.motion.position;
        QVERIFY(flying.transient);
        QCOMPARE(flying.pickup, QcProjectilePickup::Item);
        QVERIFY((flying.target - QcVec3{start.x + 12.0, start.y + 8.0, start.z}).length() < 0.2);
        QVERIFY(m_client->sounds.contains(u"qtcraft:entity.shade_eye.launch"_s));
        ticks(1);
        throwEyes(eyesPerRound - 1);
        QCOMPARE(countOf(eye), 0);
        for (int round = 1; round < eyeThrows / eyesPerRound; ++round) {
            holdEyes(eyesPerRound);
            throwEyes(eyesPerRound);
            QCOMPARE(countOf(eye), 0);
        }
        checkEyesLanded(eyeThrows);
    }

    // In creative mode a throw uses no eye, and as in the role model the eye still drops four
    // times in five (the human's playtest, 2026-11-14; E-1200); only a broken one shatters.
    void creativeEyesDropOrBreakToo()
    {
        joinBesideStronghold();
        chat(u"/gamemode creative"_s);
        holdEyes(1);
        const QcItemId eye = item("qtcraft:shade_eye");
        throwEyes(eyeThrows);
        QVERIFY(!m_server->entities().projectiles().all().isEmpty());
        for (const QcProjectile &flying : m_server->entities().projectiles().all()) {
            QCOMPARE(flying.pickup, QcProjectilePickup::Remove);
        }
        QCOMPARE(countOf(eye), 1);
        checkEyesLanded(eyeThrows);
        QCOMPARE(countOf(eye), 1);
    }

    void noStrongholdNoThrow()
    {
        m_content = QcTestUtil::loadContent();
        join();
        holdEyes(1);
        send(QcMsg::ThrowItem{});
        QVERIFY(m_server->entities().projectiles().all().isEmpty());
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 1);
    }

    // The twelfth eye fills the middle with the portal; frames that do not face the middle light
    // nothing, and an eye goes only into a frame without one (the client asks the same).
    void theLastEyeLightsTheRing()
    {
        m_content = QcTestUtil::loadContent();
        join();
        chat(u"/gamerule mobSpawning false"_s);
        holdEyes(4);
        // The ring north of the player, its empty frame the one next to him (ringSides[3]).
        const QcBlockPos middle = m_feet.offset(0, 0, -3);
        buildRing(middle, 3);
        const QcBlockPos last = frameOf(middle, 3);
        const QString eye = u"qtcraft:shade_eye"_s;
        QCOMPARE(QcPortalShapes::takesInsert(*m_content, eye, *m_server->world().blockAt(last), overworldName()), &endPortal());
        QVERIFY(!QcPortalShapes::takesInsert(*m_content, eye, *m_server->world().blockAt(frameOf(middle, 4)), overworldName()));
        // Only where the portal lights: in its two dimensions, not in the nether.
        QVERIFY(QcPortalShapes::takesInsert(*m_content, eye, *m_server->world().blockAt(last), endName()));
        QVERIFY(!QcPortalShapes::takesInsert(*m_content, eye, *m_server->world().blockAt(last), u"qtcraft:nether"_s));

        insert(last);
        QCOMPARE(m_content->property(*m_server->world().blockAt(last), u"eye"_s), u"true"_s);
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                QVERIFY2(isEndPortal(middle.offset(dx, 0, dz)), qPrintable(u"%1 %2"_s.arg(dx).arg(dz)));
            }
        }
        QCOMPARE(m_server->world().blockLight(middle.offset(0, 1, 0)), 14);
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 3);
        QVERIFY(m_client->sounds.contains(u"qtcraft:block.end_portal_frame.fill"_s));
        QVERIFY(m_client->sounds.contains(u"qtcraft:block.end_portal.spawn"_s));
        QCOMPARE(dimension(overworldName()).portals().entries().size(), 1);

        // South of the player a ring whose frames all face south stays dark (ringSides[0] next
        // to him).
        const QcBlockPos other = m_feet.offset(0, 0, 3);
        buildRing(other, 0, false);
        insert(frameOf(other, 0));
        QCOMPARE(m_content->property(*m_server->world().blockAt(frameOf(other, 0)), u"eye"_s), u"true"_s);
        QVERIFY(!isEndPortal(other));
        QCOMPARE(countOf(item("qtcraft:shade_eye")), 2);
    }

    // Into the portal: the End, on the fresh platform at once, and the advancement; dying there
    // brings him back to the overworld; an end portal in the End leads to the world spawn.
    void thePortalLeadsToTheEndAndDeathBack()
    {
        m_content = QcTestUtil::loadContent();
        join();
        chat(u"/gamerule mobSpawning false"_s);
        const QcVec3 spawn = m_client->motion.position;
        const QcBlockPos middle = m_feet.offset(0, 0, -3);
        buildRing(middle, 3);
        holdEyes(1);
        insert(frameOf(middle, 3));
        QVERIFY(isEndPortal(middle));
        const QcServerClient &raw = *m_server->entities().clients().front();
        chat(u"/tp %1 %2 %3"_s.arg(middle.x + 0.5).arg(middle.y).arg(middle.z + 0.5));
        idle(2);
        QCOMPARE(m_client->dimensions.last(), endName());
        QVERIFY((m_client->motion.position - QcVec3{100.5, 49.0, 0.5}).length() < 0.5);
        QcServerDimension &end = dimension(endName());
        QCOMPARE(end.world().blockAt({102, 48, -2}), id("qtcraft:obsidian"));
        QCOMPARE(end.world().blockAt({100, 51, 0}), qcAirBlockId);
        idle(2);
        const QcAdvancementDefinition *entered = m_content->advancements().find(u"qtcraft:enter_end"_s);
        QVERIFY(entered && raw.advancements.progress.isDone(*entered));

        chat(u"/kill"_s);
        ticks(2);
        send(QcMsg::Respawn{});
        idle(2);
        QCOMPARE(m_client->dimensions.last(), overworldName());
        QVERIFY(std::hypot(m_client->motion.position.x - spawn.x, m_client->motion.position.z - spawn.z) < 3.0);

        // An end portal block in the End (the exit portal once the guardian is beaten) leads home
        // once the client answers the credits (decision E-1265).
        QVERIFY(end.world().setBlock({104, 48, 0}, id("qtcraft:end_portal")));
        chat(u"/tp 104.5 48 0.5 in qtcraft:end"_s);
        idle(3);
        QCOMPARE(m_client->dimensions.last(), endName());
        send(QcMsg::Respawn{});
        idle(2);
        QCOMPARE(m_client->dimensions.last(), overworldName());
        QVERIFY(std::hypot(m_client->motion.position.x - spawn.x, m_client->motion.position.z - spawn.z) < 3.0);

        // Each entry builds the platform anew: a block on it goes, a hole in it is filled.
        QVERIFY(end.world().setBlock({100, 49, 0}, id("qtcraft:stone")));
        QVERIFY(end.world().setBlock({101, 48, 1}, id("qtcraft:dirt")));
        chat(u"/tp %1 %2 %3"_s.arg(middle.x + 0.5).arg(middle.y).arg(middle.z + 0.5));
        idle(2);
        QCOMPARE(m_client->dimensions.last(), endName());
        QCOMPARE(end.world().blockAt({100, 49, 0}), qcAirBlockId);
        QCOMPARE(end.world().blockAt({101, 48, 1}), id("qtcraft:obsidian"));
    }

    // A demonstration world's end has its station round the platform: a deck of end stone, an
    // open exit portal and labels; the platform's cells stay for the link to build.
    void theDemonstrationEndHasItsStation()
    {
        const QcEndGenerator plain(m_content, 42);
        const QcEndGenerator demonstration(m_content, 42, true);
        QVERIFY2(demonstration.warnings().isEmpty(), qPrintable(demonstration.warnings().join(u"; "_s)));
        QVERIFY(plain.station() == nullptr);
        QVERIFY(demonstration.station() && demonstration.station()->placement());

        const std::shared_ptr<QcChunk> chunk = demonstration.generate({6, 0});
        const auto blockAt = [&chunk](int x, int y, int z) { return chunk->block(x - 96, y, z); };
        QCOMPARE(blockAt(97, 48, 3), id("qtcraft:end_stone"));
        QCOMPARE(blockAt(100, 48, 0), qcAirBlockId);
        QCOMPARE(blockAt(106, 48, 0), id("qtcraft:end_portal"));
        QCOMPARE(blockAt(108, 48, 0), id("qtcraft:bedrock"));
        QCOMPARE(plain.generate({6, 0})->block(1, 48, 3), qcAirBlockId);
        QVERIFY(!demonstration.labelsIn({6, 0}).isEmpty());
    }

private:
    // Throws over many eyes so the share of drops is measured, not guessed: with the fixed world
    // seed the outcome is the same each run.
    static constexpr int eyeThrows = 200;
    // Eyes given at a time in survival, fewer than a stack.
    static constexpr int eyesPerRound = 50;

    // Joins beside a stronghold 2000 blocks east, under a fixed world seed and without mobs.
    void joinBesideStronghold()
    {
        m_content = QcTestUtil::loadContent();
        QcServerConfig config;
        config.seed = 1027;
        join(config, std::make_unique<QcStrongholdTestTerrain>(m_content, QcBlockPos{2000, 30, 0}));
        chat(u"/gamerule mobSpawning false"_s);
    }

    // Throws `count` eyes, one per tick.
    void throwEyes(int count)
    {
        for (int i = 0; i < count; ++i) {
            send(QcMsg::ThrowItem{});
            ticks(1);
        }
    }

    // Lets the `thrown` eyes land and checks them: each ends with the death sound, about four in
    // five drop as an item, and exactly the others shatter.
    void checkEyesLanded(int thrown)
    {
        ticks(100);
        QVERIFY(m_server->entities().projectiles().all().isEmpty());
        const int kept = droppedCount(item("qtcraft:shade_eye"));
        // 80 % of 200 is 160; three standard deviations are about 17.
        QVERIFY2(kept >= 143 && kept <= 177, qPrintable(QString::number(kept)));
        QCOMPARE(m_client->sounds.count(u"qtcraft:entity.shade_eye.death"_s), thrown);
        QCOMPARE(m_client->sounds.count(u"qtcraft:entity.shade_eye.shatter"_s), thrown - kept);
    }
};

QTEST_GUILESS_MAIN(TestEndPortal)
#include "test_end_portal.moc"
