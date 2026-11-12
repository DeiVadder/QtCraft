// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcClientSession.h"
#include "fixtures/QcTestUtil.h"
#include "server/core/QcServerConfig.h"
#include "worldgen/generators/QcWorldGenerators.h"
#include "worlds/QcLocalServerHost.h"

#include <QSignalSpy>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 30'000;
const QString endName = u"qtcraft:end"_s;
const QString overworldName = u"qtcraft:overworld"_s;

} // namespace

// A client session through the exit portal of the End (decision E-1265): the credits show the
// first time until the player closes them, which sends him home; the second time they do not
// show and the session answers at once.
class TestCreditsClient : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    std::unique_ptr<QcLocalServerHost> m_host;
    std::unique_ptr<QcClientSession> m_session;

    void start()
    {
        QcServerConfig config;
        config.viewDistance = 2;
        config.seed = 1;
        config.generator = QString::fromLatin1(QcWorldGenerators::flat);
        config.defaultGameMode = QcGameMode::Creative;
        m_host = std::make_unique<QcLocalServerHost>(config, m_content, QcWorldGenerators::create(config.generator, m_content, 1, {}, QcGeneratorVersion::current));
        QVERIFY(m_host->startError().isEmpty());
        m_session = std::make_unique<QcClientSession>(m_host->connectClient(), u"Player"_s);
        m_session->start();
        QTRY_VERIFY_WITH_TIMEOUT(m_session->state() == QcClientSession::State::Playing, timeoutMs);
    }

    QString dimension() const { return m_session->worldMirror().dimension().name; }

    // Into the End and into a patch of its exit portal there; `moves` counts the dimension changes.
    void intoTheExitPortal(const QSignalSpy &moves)
    {
        const qsizetype before = moves.count();
        m_session->sendChat(u"/tp 100.5 70 0.5 in %1"_s.arg(endName));
        QTRY_VERIFY_WITH_TIMEOUT(moves.count() > before, timeoutMs);
        m_session->sendChat(u"/fill 99 67 -1 101 71 1 qtcraft:end_portal"_s);
    }

private slots:
    void cleanup()
    {
        if (m_session) {
            m_session->disconnectFromServer();
            m_session.reset();
        }
        if (m_host) {
            QVERIFY(m_host->shutdown().has_value());
            m_host.reset();
        }
    }

    void theCreditsShowOnceAndLeadHome()
    {
        start();
        QSignalSpy changes(m_session.get(), &QcClientSession::creditsChanged);
        QSignalSpy moves(m_session.get(), &QcClientSession::dimensionChanged);
        intoTheExitPortal(moves);
        QTRY_VERIFY_WITH_TIMEOUT(m_session->creditsShown(), timeoutMs);
        // He waits in the End until they close.
        QTest::qWait(300);
        QCOMPARE(dimension(), endName);
        m_session->closeCredits();
        QVERIFY(!m_session->creditsShown());
        QTRY_COMPARE_WITH_TIMEOUT(dimension(), overworldName, timeoutMs);
        QCOMPARE(changes.count(), 2);
        // Closing again does nothing.
        m_session->closeCredits();
        QCOMPARE(changes.count(), 2);

        // The second time the session answers without showing them.
        const qsizetype home = moves.count();
        intoTheExitPortal(moves);
        QTRY_VERIFY_WITH_TIMEOUT(moves.count() >= home + 2, timeoutMs);
        QCOMPARE(dimension(), overworldName);
        QVERIFY(!m_session->creditsShown());
        QCOMPARE(changes.count(), 2);
    }
};

QTEST_MAIN(TestCreditsClient)
#include "test_credits_client.moc"
