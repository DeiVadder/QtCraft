// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The test hook `--pose draw:<0..1>` (decision E-984): the frozen draw that the pictures of a bow
// rely on; `--pose glide[:<degrees>]` (decisions E-1344, E-1345): the frozen glide of worn wings.

#include "app/rendering/QcForcedPose.h"
#include "clientcore/figures/QcGlidePose.h"
#include "clientcore/figures/QcWingPose.h"
#include "common/physics/QcGlideFlight.h"

#include <QTest>

using namespace Qt::StringLiterals;

class TestForcedPose : public QObject
{
    Q_OBJECT

private slots:
    void drawReadsItsPower()
    {
        QcForcedPose forced;
        QVERIFY(!forced.draw());

        forced.set(u"draw:0.5"_s);
        QCOMPARE(forced.draw(), std::optional(0.5));
        forced.set(u"draw:1"_s);
        QCOMPARE(forced.draw(), std::optional(1.0));
        forced.set(u"draw:0"_s);
        QCOMPARE(forced.draw(), std::optional(0.0));
    }

    void drawStaysWithinAFullDraw()
    {
        QcForcedPose forced;
        forced.set(u"draw:3"_s);
        QCOMPARE(forced.draw(), std::optional(1.0));
        forced.set(u"draw:-2"_s);
        QCOMPARE(forced.draw(), std::optional(0.0));
    }

    void otherTextIsNoDraw()
    {
        QcForcedPose forced;
        for (const QString &pose : {u"draw"_s, u"draw:"_s, u"draw:much"_s, u"swing:0.5"_s, u"hurt:0.5"_s}) {
            forced.set(pose);
            QVERIFY2(!forced.draw(), qPrintable(pose));
        }
    }

    // The frozen power reaches the pose of the local player; other poses leave the draw alone.
    void theLocalPoseCarriesTheDraw()
    {
        QcForcedPose forced;
        forced.set(u"draw:0.25"_s);
        QCOMPARE(forced.local({}).drawProgress, 0.25);
        QCOMPARE(forced.creature({}).drawProgress, 0.25);

        forced.set(u"sneak"_s);
        QCOMPARE(forced.local({}).drawProgress, -1.0);
        QCOMPARE(forced.creature({}).drawProgress, -1.0);
    }

    void glideReadsItsPitch()
    {
        QcForcedPose forced;
        QVERIFY(!forced.glide());

        forced.set(u"glide"_s);
        QCOMPARE(forced.glide(), std::optional(QcForcedPose::defaultGlidePitch));
        forced.set(u"glide:-60"_s);
        QCOMPARE(forced.glide(), std::optional(-60.0));
        forced.set(u"glide:15.5"_s);
        QCOMPARE(forced.glide(), std::optional(15.5));
        forced.set(u"glide:-200"_s);
        QCOMPARE(forced.glide(), std::optional(-90.0));
        forced.set(u"glide:120"_s);
        QCOMPARE(forced.glide(), std::optional(90.0));
    }

    void otherTextIsNoGlide()
    {
        QcForcedPose forced;
        for (const QString &pose : {u"glide:"_s, u"glide:steep"_s, u"gliding"_s, u"fly"_s, u"fall"_s, u"draw:0.5"_s}) {
            forced.set(pose);
            QVERIFY2(!forced.glide(), qPrintable(pose));
        }
    }

    // The local player lies fully in the glide at its pitch, off the ground, the wings spread by it;
    // creatures stay as they are.
    void theLocalPoseLiesInTheGlide()
    {
        QcForcedPose forced;
        forced.set(u"glide"_s);
        const QcEntityPose level = forced.local({});
        QVERIFY(level.glide);
        QCOMPARE(level.glide->pitch, QcForcedPose::defaultGlidePitch);
        QCOMPARE(level.glide->roll, 0.0);
        QCOMPARE(level.glide->centre, QcGlidePose::bodyMiddle);
        QCOMPARE(level.glide->amount, 1.0);
        QVERIFY(!level.onGround);
        QVERIFY(!forced.creature({}).glide);

        // A slight descent spreads the wings nearly fully, a steep dive folds them.
        const double spread = QcWingPose::of(level).roll;
        QVERIFY2(spread > QcWingPose::restOut + 0.8 * (QcWingPose::spreadOut - QcWingPose::restOut), qPrintable(QString::number(spread)));
        forced.set(u"glide:-60"_s);
        const QcEntityPose dive = forced.local({});
        QCOMPARE(dive.glide->pitch, -60.0);
        QVERIFY(QcWingPose::of(dive).roll < spread);

        forced.set(u"sneak"_s);
        QVERIFY(!forced.local({}).glide);
    }

    // The eyes lie with the gliding body as in a real glide (decision E-1345).
    void aForcedGlideLowersTheEyes()
    {
        QcForcedPose forced;
        QCOMPARE(forced.eyeHeight(1.62), 1.62);
        forced.set(u"sneak"_s);
        QCOMPARE(forced.eyeHeight(1.27), 1.27);
        forced.set(u"glide:-60"_s);
        QCOMPARE(forced.eyeHeight(1.62), QcGlideFlight::eyeHeight);
    }
};

QTEST_GUILESS_MAIN(TestForcedPose)
#include "test_forced_pose.moc"
