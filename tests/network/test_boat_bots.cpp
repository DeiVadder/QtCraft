// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "fixtures/QcBotProcess.h"
#include "fixtures/QcServerProcess.h"

#include <QJsonArray>
#include <QTemporaryDir>
#include <QTest>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 60'000;
const QString headless = QStringLiteral(QTCRAFT_HEADLESS_PATH);
// The lake east of Alice: from 2 to lakeEnd blocks east, three blocks to either side, two deep.
constexpr int lakeEnd = 40;

using QcBotRequests::command;
using QcBotRequests::describe;

} // namespace

// Driving a boat over TCP (decision E-920): a dedicated server in its own process digs a lake by
// console; a bot client in its own process places a boat on it, gets in through the control
// interface and paddles across the lake to the far bank, where it gets out onto the shore. The
// client predicts the boat with the shared physics and the server steps it with the same inputs:
// the prediction is never corrected. A second bot watches the boat cross.
class TestBoatBots : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_root;
    QcServerProcess m_server;
    QcBotProcess m_alice{u"Alice"_s, m_root.filePath(u"bots/Alice"_s)};
    QcBotProcess m_bob{u"Bob"_s, m_root.filePath(u"bots/Bob"_s)};
    int m_x = 0;
    int m_y = 0;
    int m_z = 0;

    // The entity `bot` sees with this id or, for -1, the first boat; empty for none.
    static QJsonObject boatSeenBy(QcBotProcess &bot, qint64 id = -1)
    {
        const QJsonArray entities = bot.request(command(u"entities"_s, {{u"radius"_s, 96}})).value(u"entities"_s).toArray();
        for (const auto &entity : entities) {
            const QJsonObject object = entity.toObject();
            if (object.value(u"type"_s) == u"boat"_s && (id < 0 || object.value(u"id"_s).toInteger() == id)) {
                return object;
            }
        }
        return {};
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_root.isValid());
        QVERIFY2(m_server.start(headless, m_root.filePath(u"server"_s), {u"--seed"_s, u"79"_s, u"--view-distance"_s, u"4"_s, u"--time-limit"_s, u"600"_s}),
                 qPrintable(m_server.output()));
        QVERIFY(m_server.console(u"gamerule mobSpawning false"_s, u"mobSpawning"_s));

        m_alice.joinAndWait(headless, m_server.port());
        m_bob.joinAndWait(headless, m_server.port());
        // Bob steps aside to watch; the bots join on the same spot.
        QVERIFY(m_bob.request(command(u"look"_s, {{u"yaw"_s, 270.0}, {u"pitch"_s, 0.0}})).value(u"ok"_s).toBool());
        QVERIFY(m_bob.request(command(u"move"_s, {{u"forward"_s, 1.0}, {u"ticks"_s, 15}})).value(u"ok"_s).toBool());
        QVERIFY(m_server.console(u"op Alice"_s, u"Alice"_s));
        const QJsonArray position = m_alice.request(command(u"status"_s)).value(u"position"_s).toArray();
        m_x = static_cast<int>(std::floor(position[0].toDouble()));
        m_y = static_cast<int>(std::floor(position[1].toDouble()));
        m_z = static_cast<int>(std::floor(position[2].toDouble()));
        // The lake, its surface a little below the ground the bots stand on.
        QVERIFY(m_server.console(u"fill %1 %2 %3 %4 %5 %6 water"_s.arg(m_x + 2).arg(m_y - 2).arg(m_z - 3).arg(m_x + lakeEnd).arg(m_y - 1).arg(m_z + 3),
                        u"Filled"_s));
    }

    void cleanupTestCase()
    {
        for (QcBotProcess *bot : {&m_alice, &m_bob}) {
            if (bot->process().state() != QProcess::NotRunning) {
                QCOMPARE(bot->quit(), 0);
            }
        }
        if (m_server.isRunning()) {
            QCOMPARE(m_server.stop(), 0);
        }
    }

    void driveAcrossTheLakeWithoutCorrections()
    {
        const QJsonObject given = m_alice.request(command(u"chat"_s, {{u"text"_s, u"/give oak_boat"_s}}));
        QVERIFY2(given.value(u"ok"_s).toBool(), qPrintable(describe(given)));
        QVERIFY(m_alice.request(command(u"wait"_s, {{u"ticks"_s, 5}})).value(u"ok"_s).toBool());
        // Used on the water east of Alice, the boat lies on the surface pointing the way she looks.
        const QJsonObject placed = m_alice.request(command(u"use"_s, {{u"x"_s, m_x + 3}, {u"y"_s, m_y - 1}, {u"z"_s, m_z}, {u"face"_s, u"up"_s}}));
        QVERIFY2(placed.value(u"ok"_s).toBool(), qPrintable(describe(placed)));

        qint64 boat = -1;
        QVERIFY(QTest::qWaitFor([&] { return (boat = boatSeenBy(m_alice).value(u"id"_s).toInteger(-1)) >= 0; }, timeoutMs));
        QVERIFY(QTest::qWaitFor([&] { return !boatSeenBy(m_bob, boat).isEmpty(); }, timeoutMs));

        const QJsonObject ride = m_alice.request(command(u"ride"_s, {{u"entity"_s, boat}}));
        QVERIFY2(ride.value(u"ok"_s).toBool() && ride.value(u"riding"_s).toInteger() == boat, qPrintable(describe(ride)));

        // Steer the boat round to the east (it points where Alice looked when she placed it),
        // then paddle until it lies against the far bank.
        const double startX = m_alice.request(command(u"status"_s)).value(u"position"_s).toArray()[0].toDouble();
        for (int turn = 0; turn < 40; ++turn) {
            const double yaw = boatSeenBy(m_alice, boat).value(u"yaw"_s).toDouble();
            const double off = std::remainder(yaw - 90.0, 360.0);
            if (std::abs(off) < 4.0) {
                break;
            }
            const QJsonObject turned = m_alice.request(command(u"move"_s, {{u"strafe"_s, off > 0.0 ? -1.0 : 1.0}, {u"ticks"_s, 1}}));
            QVERIFY2(turned.value(u"ok"_s).toBool(), qPrintable(describe(turned)));
        }
        const QJsonObject paddled = m_alice.request(command(u"move"_s, {{u"forward"_s, 1.0}, {u"ticks"_s, 200}}));
        QVERIFY2(paddled.value(u"ok"_s).toBool(), qPrintable(describe(paddled)));
        const QJsonObject across = m_alice.request(command(u"wait"_s, {{u"ticks"_s, 10}}));
        const double crossed = across.value(u"position"_s).toArray()[0].toDouble() - startX;
        QVERIFY2(crossed > lakeEnd - 10.0, qPrintable(describe(across)));
        QCOMPARE(across.value(u"riding"_s).toInteger(), boat);
        QVERIFY2(across.value(u"largestCorrection"_s).toDouble() < 1e-9, qPrintable(describe(across)));

        // Bob sees the boat at the far bank.
        QVERIFY(QTest::qWaitFor([&] { return boatSeenBy(m_bob, boat).value(u"position"_s).toArray().at(0).toDouble() > m_x + lakeEnd - 5.0; },
                                timeoutMs));

        // Out onto the shore beyond the lake: no correction, and she stands on the ground there.
        const QJsonObject left = m_alice.request(command(u"leave"_s));
        QVERIFY2(left.value(u"ok"_s).toBool() && left.value(u"riding"_s).isNull(), qPrintable(describe(left)));
        const QJsonObject ashore = m_alice.request(command(u"wait"_s, {{u"ticks"_s, 10}}));
        const QJsonArray feet = ashore.value(u"position"_s).toArray();
        QVERIFY2(feet[0].toDouble() > m_x + lakeEnd + 0.9, qPrintable(describe(ashore)));
        QCOMPARE(feet[1].toDouble(), static_cast<double>(m_y));
        QVERIFY2(ashore.value(u"largestCorrection"_s).toDouble() < 1e-9, qPrintable(describe(ashore)));
    }
};

QTEST_GUILESS_MAIN(TestBoatBots)
#include "test_boat_bots.moc"
