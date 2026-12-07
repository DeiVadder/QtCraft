// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcClientSession.h"
#include "common/inventory/QcEquipment.h"
#include "common/protocol/QcPlayerMessages.h"
#include "fixtures/QcFlatLocalHost.h"
#include "fixtures/QcLatencySession.h"
#include "fixtures/QcTestUtil.h"

#include <QTest>

using namespace Qt::StringLiterals;

namespace {

constexpr int timeoutMs = 30'000;
constexpr int delayMs = 100;
constexpr int jitterMs = 50;

} // namespace

// The prediction of a glide with wings and a rocket's push (decisions E-1340, E-1342) against the
// real server across a link with a round trip of 200 to 300 ms: the client opens the wings on a
// jump while falling and fires the held rocket, the server checks the wings and the rocket itself
// and steps the same inputs, so neither needs a correction.
class TestGlideClient : public QObject
{
    Q_OBJECT

private:
    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    std::unique_ptr<QcLocalServerHost> m_host;
    std::unique_ptr<QcClientSession> m_session;

    void start()
    {
        m_host = qcFlatSurvivalHost(m_content);
        QVERIFY(m_host->startError().isEmpty());
        m_session = qcLatencySession(*m_host, u"Player"_s, delayMs, jitterMs, static_cast<quint32>(delayMs * 11 + jitterMs));
        QVERIFY(qcWaitUntilStanding(*m_session, timeoutMs));
        m_session->sendChat(u"/gamerule mobSpawning false"_s);
    }

    // Puts on the wings and holds rockets in the first hotbar slot.
    void equip()
    {
        const QcItemId wings = *m_content->itemId(u"qtcraft:shade_wings"_s);
        m_session->sendChat(u"/give qtcraft:shade_wings 1"_s);
        QTRY_COMPARE_WITH_TIMEOUT(m_session->inventory().slot(0).item, wings, timeoutMs);
        m_session->inventoryMirror().moveItem(0, QcMsg::MoveInventoryItem::equipmentSlot + 1);
        QTRY_COMPARE_WITH_TIMEOUT(m_session->inventoryMirror().equipment().at(QcEquipmentSlot::Chest).item, wings, timeoutMs);
        m_session->sendChat(u"/give qtcraft:firework_rocket 4"_s);
        QTRY_COMPARE_WITH_TIMEOUT(m_session->inventory().slot(0).count, 4, timeoutMs);
        m_session->selectHotbarSlot(0);
    }

    // Runs `ticks` client ticks with `intent`.
    void run(int ticks, const QcPlayerInput &intent)
    {
        m_session->setIntent(intent);
        QVERIFY(qcRunTicks(*m_session, ticks, timeoutMs) >= ticks);
    }

private slots:
    void cleanup()
    {
        m_session.reset();
        if (m_host) {
            std::ignore = m_host->shutdown();
        }
        m_host.reset();
    }

    void aGlideWithARocketNeedsNoCorrection()
    {
        start();
        equip();
        if (QTest::currentTestFailed()) {
            return;
        }
        const QcVec3 at = m_session->playerMotion().position;
        m_session->sendChat(u"/tp Player %1 %2 %3"_s.arg(at.x).arg(at.y + 60.0).arg(at.z));
        QVERIFY(QTest::qWaitFor([&] { return m_session->playerMotion().position.y > at.y + 30.0; }, timeoutMs));
        QVERIFY(QTest::qWaitFor([&] { return m_session->playerMotion().velocity.y < 0.0; }, timeoutMs));
        m_session->resetCorrections();

        // A jump while falling opens the wings; the view points steeply up, so that the push keeps
        // the glide over the loaded chunks.
        constexpr float up = 70.0f;
        run(2, {.jump = true, .pitch = up});
        run(3, {.pitch = up});
        QVERIFY(m_session->playerMotion().gliding);
        const double before = m_session->playerMotion().position.y;
        QVERIFY(m_session->pressUse());
        m_session->releaseUse();
        run(30, {.pitch = up});
        QVERIFY(m_session->playerMotion().gliding);
        QVERIFY2(m_session->playerMotion().position.y > before, qPrintable(QString::number(m_session->playerMotion().position.y - before)));
        QTRY_COMPARE_WITH_TIMEOUT(m_session->inventory().slot(0).count, 3, timeoutMs);

        // The answers to every input arrive.
        run(10, {.pitch = up});
        const quint32 last = m_session->prediction().lastSequence();
        QTRY_VERIFY_WITH_TIMEOUT(m_session->prediction().lastAcknowledged() >= last, timeoutMs);
        const double largest = m_session->prediction().largestCorrection();
        QVERIFY2(largest == 0.0, qPrintable(u"corrected by %1 m"_s.arg(largest)));
    }
};

QTEST_MAIN(TestGlideClient)
#include "test_glide_client.moc"
