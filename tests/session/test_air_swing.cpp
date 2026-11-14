// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcClientEntities.h"
#include "fixtures/QcPredictionFixture.h"

#include <QTest>

using namespace Qt::StringLiterals;

// A left click that reaches nothing swings into the air (decision E-1449): the own arm swings, the
// server hears of it (QcMsg::SwingArm) and the others see the swing; a held button adds no swings
// (decision E-1450). Aimed at a block or a creature the click mines or hits instead.
class TestAirSwing : public QObject
{
    Q_OBJECT

private:
    using TickMode = QcClientSession::TickMode;

    std::shared_ptr<const QcContentRegistry> m_content = QcTestUtil::loadContent();
    std::unique_ptr<QcPredictionFixture> m_fixture;

    QcPredictionFixture &fixture() { return *m_fixture; }

    std::unique_ptr<QcClientSession> join(const QString &name)
    {
        auto session = fixture().join(name, TickMode::Manual);
        if (!session || !fixture().flattenAround(*session)) {
            QcTestUtil::failCase(u"no flat ground"_s);
        }
        return session;
    }

    // Turns the player of `session` to the sky and waits until the hand targets nothing.
    bool lookUp(QcClientSession &session)
    {
        QcPlayerInput intent = session.prediction().intent();
        intent.pitch = 90.0f;
        session.setIntent(intent);
        return fixture().waitFor([&session] { return !session.hand().target() && !session.hand().targetEntity(); });
    }

    // The swing ticks of the player `name` as `observer` sees him; -1 when he does not swing or
    // is not seen.
    static int swingOf(const QcClientSession &observer, const QString &name)
    {
        for (const QcClientEntity &entity : observer.entities()) {
            if (entity.kind == QcEntityKind::Player && entity.name == name) {
                return entity.swingTicks;
            }
        }
        return -1;
    }

    // What the press of the mining button sends through a second hand on the view of `session`.
    static QList<QcMessage> pressSends(QcClientSession &session)
    {
        const QcClientEntities entities;
        QList<QcMessage> sent;
        QcHandActions hand({session.prediction(), session.inventoryMirror(), entities, session.vitals()}, session.gameMode(),
                           [&sent](const QcMessage &message) { sent.append(message); }, [](const QcSoundCue &) {},
                           [](const QList<QcMsg::BlockUpdate> &) { return 0u; });
        hand.setDimension(session.worldMirror().dimension().name);
        hand.refreshTarget(*session.world(), *session.worldMirror().content());
        hand.setMining(true);
        if (hand.swingIntoAir() != QcHandActions::HandEffect::Swing && !sent.isEmpty()) {
            QcTestUtil::failCase(u"sent without a swing"_s);
        }
        return sent;
    }

private slots:
    void init() { m_fixture = std::make_unique<QcPredictionFixture>(m_content); }
    void cleanup() { m_fixture.reset(); }

    void aClickIntoTheAirSwingsForEveryone()
    {
        QVERIFY(fixture().startHost(QcGameMode::Survival, u"air_swing"_s));
        std::unique_ptr<QcClientSession> ann = join(u"Ann"_s);
        std::unique_ptr<QcClientSession> bob = join(u"Bob"_s);
        QVERIFY(ann && bob);
        // Away from Bob, who stands in the same spot and would be the target.
        const QcBlockPos away = QcPredictionFixture::feet(*ann).offset(3, 0, 0);
        ann->sendChat(u"/tp %1 %2 %3"_s.arg(away.x + 0.5).arg(away.y).arg(away.z + 0.5));
        QVERIFY(fixture().waitFor([&] { return QcPredictionFixture::feet(*ann) == away; }));
        QVERIFY(lookUp(*ann));
        QVERIFY(fixture().waitFor([&] { return !bob->entities().empty() && swingOf(*bob, u"Ann"_s) < 0; }));
        QCOMPARE(ann->localPose(0.0).swingProgress, -1.0);

        // The press swings the own arm at once and reaches Bob through the server.
        ann->setMining(true);
        QCOMPARE(ann->localPose(0.0).swingProgress, 0.0);
        QVERIFY(fixture().waitFor([&] { return swingOf(*bob, u"Ann"_s) >= 0; }));

        // Holding the button swings no more (decision E-1450): the swing ends and stays ended.
        QVERIFY(fixture().waitFor([&] { return ann->localPose(0.0).swingProgress < 0.0 && swingOf(*bob, u"Ann"_s) < 0; }));
        for (int tick = 0; tick < 2 * QcLocalAnimation::swingTicks; ++tick) {
            fixture().tickManual();
            QTest::qWait(5);
            QCOMPARE(ann->localPose(0.0).swingProgress, -1.0);
        }
        QCOMPARE(swingOf(*bob, u"Ann"_s), -1);
        ann->setMining(false);

        // A new press swings again.
        ann->setMining(true);
        QCOMPARE(ann->localPose(0.0).swingProgress, 0.0);
        ann->setMining(false);
        fixture().forget(bob.get());
        fixture().forget(ann.get());
    }

    void onlyAClickThatReachesNothingSendsASwing()
    {
        QVERIFY(fixture().startHost(QcGameMode::Survival, u"air_swing_target"_s));
        std::unique_ptr<QcClientSession> ann = join(u"Ann"_s);
        QVERIFY(ann);

        QVERIFY(lookUp(*ann));
        const QList<QcMessage> air = pressSends(*ann);
        QCOMPARE(air.size(), 1);
        QVERIFY(std::holds_alternative<QcMsg::SwingArm>(air.front()));

        // Aimed at the ground the press mines; it does not swing into the air.
        const QcBlockPos ground = QcPredictionFixture::feet(*ann).offset(1, -1, 0);
        QVERIFY(QcPredictionFixture::aim(*ann, ground, QcBlockFace::Up));
        QVERIFY(pressSends(*ann).isEmpty());

        // A spectator only looks (decision E-730): no swing.
        QVERIFY(lookUp(*ann));
        ann->sendChat(u"/gamemode spectator"_s);
        QVERIFY(fixture().waitFor([&] { return ann->gameMode().mode() == QcGameMode::Spectator; }));
        QVERIFY(pressSends(*ann).isEmpty());
        fixture().forget(ann.get());
    }
};

QTEST_MAIN(TestAirSwing)
#include "test_air_swing.moc"
