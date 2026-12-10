// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcGameController.h"
#include "app/controllers/QcScreenState.h"
#include "app/hooks/QcFlightRun.h"
#include "app/preview/QcPreviewSource.h"
#include "app/session/QcSceneryFlight.h"
#include "app/settings/QcSettingsController.h"
#include "app/settings/QcTexturePackController.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 30000;

} // namespace

// The world behind the main menu in the game (decision E-1669), without a window: it starts once
// the game's start is over and the run allows it, without the content loaded by the audio, and it
// is no world for the menu: the character previews keep the menu's atlas, also when the texture
// packs change behind the menu.
class TestSceneryMenu : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        qputenv("QTCRAFT_DATA_DIR", m_data.path().toUtf8());
    }

    void thePreviewsKeepTheMenusAtlasBehindTheMenu()
    {
        QcGameController game;
        QcTexturePackController &packs = *game.settings()->texturePacks();
        int built = 0;
        connect(&packs, &QcTexturePackController::atlasBuilt, this, [&built] { ++built; });
        game.screens()->setStarting(false);
        game.scenery()->setAllowed(true);
        QTRY_VERIFY_WITH_TIMEOUT(game.scenery()->running(), timeoutMs);
        QCOMPARE(game.phase(), QcScreenState::Phase::Menu);
        QVERIFY(game.flight()->scenery());

        // The world got its atlas before it played and asked for its flight; the previews stayed
        // the menu's.
        QTRY_VERIFY_WITH_TIMEOUT(game.flight()->phase() != QcFlightRun::Phase::Idle, timeoutMs);
        QVERIFY(!game.preview()->inWorld());

        // The packs read again: the world behind the menu gets the new atlas, the menu draws its
        // previews anew from its own.
        const quint64 before = game.preview()->version();
        const int builtBefore = built;
        packs.refresh();
        QTRY_VERIFY_WITH_TIMEOUT(built > builtBefore, timeoutMs);
        QTRY_VERIFY_WITH_TIMEOUT(game.preview()->version() != before, timeoutMs);
        QVERIFY(!game.preview()->inWorld());

        // The setting switched off ends the world behind the menu.
        game.settings()->setMenuFlight(false);
        QTRY_VERIFY_WITH_TIMEOUT(!game.scenery()->running(), timeoutMs);
        QVERIFY(!game.screens()->sceneryShown());
    }

private:
    QTemporaryDir m_data;
};

QTEST_MAIN(TestSceneryMenu)
#include "test_scenery_menu.moc"
