// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/flight/QcFlightTrackParser.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcInProcessTransport.h"
#include "common/world/QcDayCycle.h"
#include "common/world/QcGeneratorVersion.h"
#include "fixtures/QcServerTestFixture.h"
#include "fixtures/QcTestUtil.h"
#include "server/chunks/QcChunkLoading.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerConfig.h"
#include "server/core/QcServerSystems.h"
#include "server/dimensions/QcServerDimension.h"
#include "server/gameplay/QcFlightPilot.h"
#include "server/weather/QcServerWeather.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <QJsonDocument>
#include <QTemporaryDir>

#include <cmath>
#include <utility>

using namespace Qt::StringLiterals;

// Camera flights on the server (decisions E-1292, E-1293, E-1296): /flight moves the player along
// the track by the ticks, ignores his inputs, holds a moment, ends at the last waypoint, holds the
// track's time and weather and puts the world's back, loads the chunks ahead with tickets of its
// own, reports the flight in the player state and ends when the player dies, may no longer fly,
// changes the dimension or leaves.
class TestFlightServer : public QcServerTestFixture
{
    Q_OBJECT

private:
    // East over the test terrain at about 19 m/s, then up and north.
    static QcFlightTrack lineTrack()
    {
        const QString text = uR"({"name": "test_line", "world": {"version": %1, "timeOfDay": 0.25, "weather": "rain"}, "preloadSeconds": 4,
            "waypoints": [{"time": 0, "position": [8, 100, 8]}, {"time": 6, "position": [120, 100, 8]},
                          {"time": 10, "position": [120, 110, -60]}]})"_s.arg(QcGeneratorVersion::lastFrozen);
        const QcResult<QcFlightTrack> track = QcFlightTrackParser::parseFlight(QJsonDocument::fromJson(text.toUtf8()).object(), u"qtcraft"_s);
        if (!track) {
            qWarning() << track.error();
            return {};
        }
        return *track;
    }

    void addTrack()
    {
        auto content = std::make_shared<QcContentRegistry>(*m_content);
        content->registerFlight(lineTrack());
        m_content = content;
    }

    // Joins with the track in the content, in the creative mode (a flight needs a mode that flies).
    void joinWithTrack(QcServerConfig config = {})
    {
        addTrack();
        join(std::move(config));
        chat(u"/gamemode creative"_s);
        ticks(1);
    }

    // The player of the test, in whichever dimension he is (a /tp moves him to the nether's list).
    QcServerClient &player()
    {
        for (const QString &name : {u"qtcraft:overworld"_s, u"qtcraft:nether"_s}) {
            const QcResult<QcServerDimension *> dimension = m_server->openDimension(name);
            if (dimension && !(*dimension)->clients().empty()) {
                return *(*dimension)->clients().front();
            }
        }
        return *m_server->entities().clients().front();
    }

    QcVec3 feetAt(double seconds) const
    {
        return QcFlightPath(lineTrack()).at(seconds).eye - QcVec3{0.0, QcPhysics::eyeHeight(false), 0.0};
    }

    // An input that would run, jump and turn the player.
    void push()
    {
        QcPlayerInput input;
        input.sequence = ++m_sequence;
        input.forward = 1.0f;
        input.jump = true;
        input.yaw = 123.0f;
        send(QcMsg::PlayerInput{input});
    }

    QString lastReply() const { return m_client->chatKeys.isEmpty() ? QString() : m_client->chatKeys.constLast().key; }

    // Whether the game rule `rule` is on, as /gamerule tells.
    bool ruleOn(const QString &rule)
    {
        chat(u"/gamerule "_s + rule);
        return lastReply() == u"%1 is true"_s;
    }

    // A second player "Other" joined to the server.
    std::unique_ptr<RawClient> joinOther()
    {
        auto [serverEnd, clientEnd] = QcInProcessTransport::createPair();
        m_server->addClient(std::move(serverEnd));
        auto other = std::make_unique<RawClient>(std::move(clientEnd));
        other->hello(u"Other"_s);
        QcTestUtil::pump();
        ticks(2);
        return other;
    }

    // The raw client leaves and comes back as the same player.
    void rejoin()
    {
        m_client.reset();
        QcTestUtil::pump();
        ticks(3);
        QVERIFY(m_server->entities().clients().empty());
        auto [serverEnd, clientEnd] = QcInProcessTransport::createPair();
        m_server->addClient(std::move(serverEnd), m_origin);
        m_client = std::make_unique<RawClient>(std::move(clientEnd));
        m_client->hello(u"Raw"_s);
        QcTestUtil::pump();
        ticks(2);
    }

    // Breaks the block at `pos` as the creative player does.
    void mine(QcBlockPos pos)
    {
        send(QcMsg::StartMining{pos});
        send(QcMsg::FinishMining{pos, 0});
        ticks(2);
    }

private slots:
    void flightFollowsTheTrackByTicks()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        QVERIFY(player().flight.has_value());
        QCOMPARE(lastReply(), u"Flight %1 started (%2 s)"_s);
        QCOMPARE(player().motion.position, feetAt(0.0));

        for (int step = 0; step < 4; ++step) {
            ticks(10);
            push();
            const double seconds = QcFlightPilot::secondsAt(*player().flight, m_server->tickCount());
            QVERIFY(seconds > 0.0);
            QCOMPARE(player().motion.position, feetAt(seconds));
            QVERIFY(player().motion.flying);
            // The client hears where the server put him and the track's seconds; his inputs did not
            // move or turn him.
            QCOMPARE(m_client->motion.position, player().motion.position);
            QCOMPARE(m_client->flight.starts, 1U);
            QCOMPARE(m_client->flight.seconds, std::optional<double>(seconds));
            QVERIFY(std::abs(player().yaw - static_cast<float>(QcFlightPath(lineTrack()).at(seconds).look.yaw)) < 1e-3f);
        }
    }

    void flightHoldsAMomentAndStops()
    {
        joinWithTrack();
        chat(u"/flight start qtcraft:test_line 4"_s);
        ticks(30);
        push();
        QCOMPARE(player().motion.position, feetAt(4.0));
        QCOMPARE(QcFlightPilot::secondsAt(*player().flight, m_server->tickCount() + 1000), 4.0);
        QCOMPARE(m_client->flight.seconds, std::optional<double>(4.0));
        chat(u"/flight stop"_s);
        QVERIFY(!player().flight);
        QCOMPARE(lastReply(), u"Flight stopped"_s);
        // The client hears that the flight is over.
        ticks(1);
        QVERIFY(!m_client->flight.seconds);
        chat(u"/flight stop"_s);
        QCOMPARE(lastReply(), u"You are not on a camera flight"_s);
    }

    void flightEndsAtTheLastWaypoint()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(10 * 20 + 5);
        QVERIFY(!player().flight);
        QCOMPARE(player().motion.position, feetAt(10.0));
        QVERIFY(!m_client->flight.seconds);
    }

    void flightHoldsTimeAndWeatherAndPutsThemBack()
    {
        joinWithTrack();
        // Day 2, in the evening, clear sky: the flight takes noon of the same day.
        chat(u"/time set %1"_s.arg(2.8 * QcDayCycle::dayLength));
        const double before = m_server->worldTime();
        const QcWeatherKind weatherBefore = m_server->systems().weather.state().kind;
        QVERIFY(weatherBefore != QcWeatherKind::Rain);
        QVERIFY(ruleOn(u"daylightCycle"_s) && ruleOn(u"weatherCycle"_s));

        chat(u"/flight start test_line"_s);
        QCOMPARE(m_server->worldTime(), 2.25 * QcDayCycle::dayLength);
        ticks(40);
        QCOMPARE(m_server->worldTime(), 2.25 * QcDayCycle::dayLength);
        QCOMPARE(m_server->systems().weather.state().kind, QcWeatherKind::Rain);
        QVERIFY(!ruleOn(u"daylightCycle"_s) && !ruleOn(u"weatherCycle"_s));

        chat(u"/flight stop"_s);
        ticks(1);
        QVERIFY(std::abs(m_server->worldTime() - before) < 1.0);
        QCOMPARE(m_server->systems().weather.state().kind, weatherBefore);
        QVERIFY(ruleOn(u"daylightCycle"_s) && ruleOn(u"weatherCycle"_s));
        // The time runs again.
        ticks(20);
        QVERIFY(m_server->worldTime() > before);
    }

    // Two flyers share the held world: one ending (by /flight stop or by leaving) keeps it held for
    // the other, and the last one ending gives back what the world had before the first started.
    void twoFlyersHoldTheWorldUntilTheLastEnds()
    {
        QcServerConfig config;
        config.operators = {u"Raw"_s, u"Other"_s};
        joinWithTrack(config);
        chat(u"/time set %1"_s.arg(2.8 * QcDayCycle::dayLength));
        const double before = m_server->worldTime();
        const QcWeatherKind weatherBefore = m_server->systems().weather.state().kind;
        QVERIFY(weatherBefore != QcWeatherKind::Rain);
        std::unique_ptr<RawClient> other = joinOther();
        const auto otherSays = [&other](const QString &text) {
            other->connection.send(QcMsg::ChatInput{text});
            QcTestUtil::pump();
        };
        otherSays(u"/gamemode creative"_s);
        ticks(1);
        const auto held = [this] {
            return m_server->worldTime() == 2.25 * QcDayCycle::dayLength && m_server->systems().weather.state().kind == QcWeatherKind::Rain
                   && !ruleOn(u"daylightCycle"_s) && !ruleOn(u"weatherCycle"_s);
        };

        chat(u"/flight start test_line"_s);
        otherSays(u"/flight start test_line 2"_s);
        ticks(5);
        QCOMPARE(m_server->entities().clients().size(), std::size_t{2});
        QVERIFY(m_server->entities().clients().back()->flight);
        // The first ends by /flight stop: the other still flies, the world stays held.
        chat(u"/flight stop"_s);
        ticks(20);
        QVERIFY(!player().flight);
        QVERIFY(held());

        // He flies again; the other leaves: still held for him.
        chat(u"/flight start test_line 1"_s);
        other.reset();
        QcTestUtil::pump();
        ticks(20);
        QCOMPARE(m_server->entities().clients().size(), std::size_t{1});
        QVERIFY(player().flight);
        QVERIFY(held());

        // The last flight ends: the rules, time and weather from before the first one come back.
        chat(u"/flight stop"_s);
        ticks(1);
        QVERIFY(std::abs(m_server->worldTime() - before) < 1.0);
        QCOMPARE(m_server->systems().weather.state().kind, weatherBefore);
        QVERIFY(ruleOn(u"daylightCycle"_s) && ruleOn(u"weatherCycle"_s));
    }

    void flightRefusesWhatItCannotFly()
    {
        joinWithTrack();
        chat(u"/flight start nowhere"_s);
        QCOMPARE(lastReply(), u"There is no camera flight %1"_s);
        chat(u"/flight start test_line 11"_s);
        QCOMPARE(lastReply(), u"The moment must be from 0 to %1 s"_s);
        chat(u"/flight start test_line -1"_s);
        QCOMPARE(lastReply(), u"The moment must be from 0 to %1 s"_s);
        chat(u"/flight start test_line nan"_s);
        QCOMPARE(lastReply(), u"The moment must be from 0 to %1 s"_s);
        chat(u"/flight fly"_s);
        QCOMPARE(lastReply(), u"Usage: /flight start <track> [<seconds>], /flight stop or /flight"_s);
        QVERIFY(!player().flight);
        // Every start counts in the player state, refused or not.
        ticks(1);
        QCOMPARE(m_client->flight.starts, 4U);
        QVERIFY(!m_client->flight.seconds);
        chat(u"/flight"_s);
        QCOMPARE(lastReply(), u"Tracks: %1"_s);
        QVERIFY(m_client->chatKeys.constLast().arguments.value(0).contains(u"qtcraft:test_line"_s));

        // Only operators fly.
        m_content = std::make_shared<QcContentRegistry>(*m_content);
        join(notOperator());
        chat(u"/flight start test_line"_s);
        QVERIFY(!player().flight);
    }

    void flightNeedsAModeThatFlies()
    {
        addTrack();
        join();
        const QcVec3 feet = player().motion.position;
        chat(u"/flight start test_line"_s);
        QCOMPARE(lastReply(), u"A camera flight needs a game mode that lets you fly"_s);
        QVERIFY(!player().flight);
        QCOMPARE(player().motion.position, feet);
        ticks(1);
        QCOMPARE(m_client->flight.starts, 1U);
        QVERIFY(!m_client->flight.seconds);
        QVERIFY(ruleOn(u"daylightCycle"_s));
    }

    void flightEndsWhenTheModeNoLongerFlies()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(10);
        chat(u"/gamemode survival"_s);
        ticks(1);
        QVERIFY(!player().flight);
        QVERIFY(ruleOn(u"daylightCycle"_s));
        QVERIFY(!m_client->flight.seconds);
    }

    void flightEndsWhenThePlayerDies()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(10);
        chat(u"/kill"_s);
        ticks(1);
        QVERIFY(player().dead);
        QVERIFY(!player().flight);
        QVERIFY(ruleOn(u"daylightCycle"_s) && ruleOn(u"weatherCycle"_s));
    }

    void flightEndsInAnotherDimension()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(10);
        chat(u"/tp 0.5 120 0.5 in qtcraft:nether"_s);
        ticks(2);
        QCOMPARE(player().dimension, u"qtcraft:nether"_s);
        QVERIFY(!player().flight);
        QVERIFY(ruleOn(u"daylightCycle"_s));

        // An overworld track does not start in the nether.
        chat(u"/flight start test_line"_s);
        QCOMPARE(lastReply(), u"The camera flight %1 runs in the dimension %2"_s);
        QVERIFY(!player().flight);
    }

    // A prepared world's track flies only in that world (decision E-1331).
    void aPreparedTrackFliesOnlyInItsWorld()
    {
        joinWithTrack();
        chat(u"/flight start horde_arena"_s);
        QCOMPARE(lastReply(), u"The camera flight %1 runs in the prepared world %2"_s);
        QVERIFY(!player().flight);
        m_client.reset();
        m_server.reset();

        QcServerConfig config;
        config.generator = QString::fromLatin1(QcWorldGenerators::benchmark);
        config.generatorOptions = u"horde"_s;
        config.generatorVersion = QcGeneratorVersion::lastFrozen;
        join(config, QcWorldGenerators::create(config.generator, m_content, 0, config.generatorOptions, config.generatorVersion));
        chat(u"/gamemode creative"_s);
        chat(u"/flight start horde_arena"_s);
        QCOMPARE(lastReply(), u"Flight %1 started (%2 s)"_s);
        QVERIFY(player().flight);
    }

    void leavingMidFlightPutsTheWorldBackAndRejoinsWithoutAFall()
    {
        // A world on disk, so the server keeps the player between his sessions.
        QTemporaryDir folder;
        QVERIFY(folder.isValid());
        QcServerConfig config;
        config.worldDirectory = folder.path();
        joinWithTrack(config);
        // Held, so he leaves at the place the test reads (a running flight would move him on in the
        // ticks before the server sees him go).
        chat(u"/flight start test_line 2"_s);
        ticks(5);
        const QcVec3 left = player().motion.position;
        QCOMPARE(left, feetAt(2.0));
        rejoin();
        QVERIFY(!player().flight);
        // The world's rules came back when he left, before his leaving was saved.
        QVERIFY(ruleOn(u"daylightCycle"_s) && ruleOn(u"weatherCycle"_s));
        // He comes back where he left, flying on (creative), and neither falls nor gets hurt.
        QVERIFY2((player().motion.position - left).length() < 0.01, qPrintable(u"back at %1 %2 %3"_s.arg(player().motion.position.x).arg(player().motion.position.y).arg(player().motion.position.z)));
        QVERIFY(player().motion.flying);
        // A client keeps the flight the server reported in its inputs.
        for (int i = 0; i < 40; ++i) {
            QcPlayerInput input;
            input.sequence = ++m_sequence;
            input.flying = true;
            send(QcMsg::PlayerInput{input});
            ticks(1);
        }
        QVERIFY(player().motion.flying);
        QVERIFY((player().motion.position - left).length() < 0.5);
        QCOMPARE(player().health, QcServerClient::maxHealth);
    }

    void anotherPlayerSeesTheFlight()
    {
        joinWithTrack();
        std::unique_ptr<RawClient> other = joinOther();
        const quint32 flyer = player().id;
        QcVec3 seen;
        other->onEntityMessage = [&seen, flyer](const QcMessage &message) {
            if (const auto *moves = std::get_if<QcMsg::EntityMoves>(&message)) {
                for (const QcMsg::EntityMove &move : moves->moves) {
                    if (move.id == flyer) {
                        seen = move.position;
                    }
                }
            }
        };
        chat(u"/flight start test_line 1"_s);
        ticks(5);
        QcTestUtil::pump();
        QVERIFY2((seen - feetAt(1.0)).length() < 0.01, qPrintable(u"seen at %1 %2 %3"_s.arg(seen.x).arg(seen.y).arg(seen.z)));
        // Another moment, still within the other's range of entities.
        chat(u"/flight start test_line 2"_s);
        ticks(5);
        QcTestUtil::pump();
        QVERIFY2((seen - feetAt(2.0)).length() < 0.01, qPrintable(u"seen at %1 %2 %3"_s.arg(seen.x).arg(seen.y).arg(seen.z)));
    }

    void flightLoadsTheChunksAhead()
    {
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(1);
        // Tickets of flights for chunks on the track ahead, beyond what the view around the player
        // needs; none of the circuits'.
        const QList<QcChunkPos> tickets = m_server->chunkLoading().flightTickets().chunks();
        QVERIFY(!tickets.isEmpty());
        QCOMPARE(m_server->chunkLoading().tickets().count(), 0);
        const QcChunkPos ahead = QcPhysics::chunkContaining(feetAt(4.0));
        const QcChunkPos here = QcPhysics::chunkContaining(player().motion.position);
        QVERIFY(qcChunkDistance(ahead, here) > m_viewDistance + 1);
        bool loaded = false;
        for (int tick = 0; tick < 400 && !loaded; ++tick) {
            ticks(1);
            QcTestUtil::pump();
            loaded = m_server->world().chunk(ahead) != nullptr;
            // The test waits at the start: the held flight keeps asking for the chunks ahead.
            player().flight->startTick = m_server->tickCount();
        }
        QVERIFY2(loaded, "the chunk 4 s ahead on the track was never loaded");
    }

    void flightTicketsLeaveTheCircuitsTheirs()
    {
        // A wide view and a tight limit: the flight fills its own tickets, not those of circuits.
        m_viewDistance = 6;
        QcServerConfig config;
        config.limits.flightChunks = 40;
        joinWithTrack(config);
        chat(u"/flight start test_line"_s);
        ticks(20);
        const QcChunkTickets &flights = m_server->chunkLoading().flightTickets();
        const QcChunkTickets &circuits = m_server->chunkLoading().tickets();
        QVERIFY(flights.given() > 0);
        QVERIFY(flights.weight() <= 40);
        QCOMPARE(circuits.given(), quint64{0});
        QCOMPARE(circuits.weight(), 0);
        QVERIFY(circuits.canGive());
        QCOMPARE(circuits.limits().total, 256);
    }

    void ticketsOutlastTheHorizon()
    {
        // A ticket asked for at the end of the preload time lasts until the player got there, also
        // for the longest preload time a track may have.
        QcFlightTrack track = lineTrack();
        for (const double preload : {0.0, 4.0, 6.0, 60.0}) {
            track.preloadSeconds = preload;
            const quint64 life = QcFlightPilot::ticketTicks(QcFlightPath(track));
            QVERIFY(static_cast<double>(life) * QcPhysics::tickDuration >= preload + 1.0);
        }
        joinWithTrack();
        chat(u"/flight start test_line"_s);
        ticks(1);
        QCOMPARE(m_server->chunkLoading().flightTickets().limits().ticks, QcFlightPilot::ticketTicks(QcFlightPath(lineTrack())));
    }

    void blockActionsAreIgnoredInFlight()
    {
        joinWithTrack();
        chat(u"/flight start test_line 0"_s);
        ticks(2);
        const QcVec3 feet = player().motion.position;
        const QcBlockPos below{static_cast<int>(std::floor(feet.x)), static_cast<int>(std::floor(feet.y)) - 1, static_cast<int>(std::floor(feet.z))};
        m_server->world().setBlock(below, id("qtcraft:stone"));
        mine(below);
        QCOMPARE(m_server->world().blockAt(below), std::optional<QcBlockId>(id("qtcraft:stone")));
        // Without the flight the same blow breaks it.
        chat(u"/flight stop"_s);
        mine(below);
        QVERIFY(m_server->world().blockAt(below) != std::optional<QcBlockId>(id("qtcraft:stone")));
    }
};

QTEST_GUILESS_MAIN(TestFlightServer)
#include "test_flight_server.moc"
