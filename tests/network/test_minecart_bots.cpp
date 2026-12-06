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

using QcBotRequests::command;
using QcBotRequests::describe;

} // namespace

// Riding a minecart over TCP (stage 32.1, decision E-382): a dedicated server in its own process
// lays a track by console; a bot client in its own process places a cart, gets in through the
// control interface, pushes it along with the forward key and gets out again. The server moves the
// rider; the bot's client shows itself in the cart and never corrects its prediction, also when it
// gets in and out. A second bot watches the cart roll.
class TestMinecartBots : public QObject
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

    bool put(int dx, int dy, int dz, const QString &block)
    {
        return m_server.console(u"setblock %1 %2 %3 %4"_s.arg(m_x + dx).arg(m_y + dy).arg(m_z + dz).arg(block), u"Set qtcraft:"_s);
    }

    // The id of the first minecart `bot` sees; -1 for none.
    static qint64 cartSeenBy(QcBotProcess &bot)
    {
        const QJsonArray entities = bot.request(command(u"entities"_s, {{u"radius"_s, 64}})).value(u"entities"_s).toArray();
        for (const auto &entity : entities) {
            if (entity.toObject().value(u"type"_s) == u"minecart"_s) {
                return entity.toObject().value(u"id"_s).toInteger();
            }
        }
        return -1;
    }

    static QJsonArray cartPosition(QcBotProcess &bot, qint64 id)
    {
        const QJsonArray entities = bot.request(command(u"entities"_s, {{u"radius"_s, 64}})).value(u"entities"_s).toArray();
        for (const auto &entity : entities) {
            if (entity.toObject().value(u"id"_s).toInteger() == id) {
                return entity.toObject().value(u"position"_s).toArray();
            }
        }
        return {};
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_root.isValid());
        QVERIFY2(m_server.start(headless, m_root.filePath(u"server"_s), {u"--seed"_s, u"32"_s, u"--view-distance"_s, u"2"_s, u"--time-limit"_s, u"600"_s}),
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

    void rideWithoutCorrections()
    {
        // A straight track east of Alice, two blocks to her side.
        for (int dx = 0; dx <= 24; ++dx) {
            QVERIFY(put(dx, 0, 2, u"rail"_s));
        }
        const QJsonObject given = m_alice.request(command(u"chat"_s, {{u"text"_s, u"/give minecart"_s}}));
        QVERIFY2(given.value(u"ok"_s).toBool(), qPrintable(describe(given)));
        QVERIFY(m_alice.request(command(u"wait"_s, {{u"ticks"_s, 5}})).value(u"ok"_s).toBool());
        // Looking at the top of the ground under the rail, the view meets the rail on it first.
        const QJsonObject placed =
            m_alice.request(command(u"use"_s, {{u"x"_s, m_x + 1}, {u"y"_s, m_y - 1}, {u"z"_s, m_z + 2}, {u"face"_s, u"up"_s}}));
        QVERIFY2(placed.value(u"ok"_s).toBool(), qPrintable(describe(placed)));

        qint64 cart = -1;
        QVERIFY(QTest::qWaitFor([&] { return (cart = cartSeenBy(m_alice)) >= 0; }, timeoutMs));
        QVERIFY(QTest::qWaitFor([&] { return cartSeenBy(m_bob) == cart; }, timeoutMs));

        const QJsonObject ride = m_alice.request(command(u"ride"_s, {{u"entity"_s, cart}}));
        QVERIFY2(ride.value(u"ok"_s).toBool() && ride.value(u"riding"_s).toInteger() == cart, qPrintable(describe(ride)));

        // Pushed along by the forward key while looking east, the cart and its rider roll.
        QVERIFY(m_alice.request(command(u"look"_s, {{u"yaw"_s, 90.0}, {u"pitch"_s, 0.0}})).value(u"ok"_s).toBool());
        const QJsonObject before = m_alice.request(command(u"status"_s));
        const QJsonObject pushed = m_alice.request(command(u"move"_s, {{u"forward"_s, 1.0}, {u"ticks"_s, 40}}));
        QVERIFY2(pushed.value(u"ok"_s).toBool(), qPrintable(describe(pushed)));
        const QJsonObject rolling = m_alice.request(command(u"wait"_s, {{u"ticks"_s, 20}}));
        const double travelled = rolling.value(u"position"_s).toArray()[0].toDouble() - before.value(u"position"_s).toArray()[0].toDouble();
        QVERIFY2(travelled > 2.0, qPrintable(describe(rolling)));
        QCOMPARE(rolling.value(u"riding"_s).toInteger(), cart);
        QVERIFY2(rolling.value(u"largestCorrection"_s).toDouble() < 1e-9, qPrintable(describe(rolling)));

        // Bob sees the cart where it rolled to.
        QVERIFY(QTest::qWaitFor([&] { return cartPosition(m_bob, cart).at(0).toDouble() > m_x + 3.0; }, timeoutMs));

        // Out again: no correction either, and walking on afterwards predicts as before.
        const QJsonObject left = m_alice.request(command(u"leave"_s));
        QVERIFY2(left.value(u"ok"_s).toBool() && left.value(u"riding"_s).isNull(), qPrintable(describe(left)));
        const QJsonObject walked = m_alice.request(command(u"move"_s, {{u"forward"_s, 1.0}, {u"ticks"_s, 20}}));
        QVERIFY2(walked.value(u"ok"_s).toBool(), qPrintable(describe(walked)));
        QVERIFY2(walked.value(u"largestCorrection"_s).toDouble() < 1e-9, qPrintable(describe(walked)));
    }
};

QTEST_GUILESS_MAIN(TestMinecartBots)
#include "test_minecart_bots.moc"
