// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcGameController.h"
#include "app/controllers/QcPlayerController.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {
constexpr int timeoutMs = 60'000;
} // namespace

// The credits overlay (Screens.qml binds PlayerController.creditsShown, decision E-1265) through
// the real game controller: the session wiring tells QML of a new session, and leaving the game
// during the credits closes them (QcPlayerController::sessionChanged from QcSessionWiring and
// QcGameController::stopSession), so the next world does not start under them.
class TestCreditsOverlay : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_data;

    // Starts a flat creative world in the End; whether its session is wired (one change of the
    // credits from the wiring) within the time.
    static bool startInTheEnd(QcGameController &game, const QSignalSpy &changes, const QString &name)
    {
        const qsizetype before = changes.count();
        game.startSingleplayer(name, u"1"_s, {{u"generator"_s, u"flat"_s}, {u"gameMode"_s, u"creative"_s}, {u"startDimension"_s, u"qtcraft:end"_s}});
        return game.phase() != QcGameController::Phase::Error && QTest::qWaitFor([&] { return changes.count() > before; }, timeoutMs);
    }

    // Fills the player's place with exit portal until the credits show; whether they did.
    static bool intoTheCredits(QcGameController &game)
    {
        QElapsedTimer waited;
        waited.start();
        while (!game.player()->creditsShown() && waited.elapsed() < timeoutMs) {
            game.sendChat(u"/fill ~-1 ~-1 ~-1 ~1 ~1 ~1 qtcraft:end_portal"_s);
            QTest::qWait(200);
        }
        return game.player()->creditsShown();
    }

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        qputenv("QTCRAFT_DATA_DIR", m_data.path().toUtf8());
    }

    void theCreditsCloseWithTheSession()
    {
        QcGameController game;
        QSignalSpy changes(game.player(), &QcPlayerController::creditsChanged);
        QVERIFY(startInTheEnd(game, changes, u"Credits one"_s));
        QVERIFY(intoTheCredits(game));
        const qsizetype shown = changes.count();

        // Leaving the game during the credits closes them.
        game.leaveGame();
        QCOMPARE(game.phase(), QcGameController::Phase::Menu);
        QCOMPARE(changes.count(), shown + 1);
        QVERIFY(!game.player()->creditsShown());

        // The next world starts without them, told by its wiring.
        QVERIFY(startInTheEnd(game, changes, u"Credits two"_s));
        QCOMPARE(changes.count(), shown + 2);
        QVERIFY(!game.player()->creditsShown());
        game.leaveGame();
    }
};

QTEST_MAIN(TestCreditsOverlay)
#include "test_credits_overlay.moc"
