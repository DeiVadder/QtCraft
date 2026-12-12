// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkOverrides.h"
#include "app/controllers/QcGameController.h"
#include "app/display/QcDisplaySettings.h"
#include "app/settings/QcSettingsController.h"

#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;

// What a benchmark run holds and gives back (decisions E-1314, E-1315): view distance, camera and
// no frame limit for the run, the player's values after it, also after a cancelled run; the page's
// switch "Measure uncapped", on by default and stored.
class TestBenchmarkOverrides : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_data.isValid());
        qputenv("QTCRAFT_DATA_DIR", m_data.path().toUtf8());
    }

    void runHoldsAndGivesBack()
    {
        QcGameController game;
        QcSettingsController &settings = *game.settings();
        QcDisplaySettings &display = *settings.display();
        settings.setViewDistance(10);
        settings.setCameraModeValue(QcCameraMode::FirstPerson);
        display.setFrameLimit(QcDisplaySettings::FrameLimit::Fps60);
        display.setForeground(true);
        QQuickWindow window;
        display.showWindow(window);
        QCOMPARE(display.activeFrameLimit(), 60);

        QcBenchmarkOverrides overrides(settings);
        overrides.apply(4, QcCameraMode::Behind, true);
        QVERIFY(overrides.active());
        QCOMPARE(settings.viewDistance(), 4);
        QCOMPARE(settings.cameraModeValue(), QcCameraMode::Behind);
        QCOMPARE(display.activeFrameLimit(), 0);
        QCOMPARE(display.frameLimit(), QcDisplaySettings::FrameLimit::Fps60);
        // A second apply keeps the values from before the first.
        overrides.apply(6, QcCameraMode::Behind, true);

        // The run ends, or is cancelled: the same way back.
        overrides.restore();
        QVERIFY(!overrides.active());
        QCOMPARE(settings.viewDistance(), 10);
        QCOMPARE(settings.cameraModeValue(), QcCameraMode::FirstPerson);
        QCOMPARE(display.activeFrameLimit(), 60);
        QVERIFY(!display.uncappedHeld());
        overrides.restore();
        QCOMPARE(settings.viewDistance(), 10);

        // Measured with the limit: it stays.
        overrides.apply(4, QcCameraMode::Behind, false);
        QCOMPARE(display.activeFrameLimit(), 60);
        overrides.restore();
    }

    void uncappedByDefaultAndStored()
    {
        {
            QcGameController game;
            QVERIFY(game.benchmark()->uncapped());
            QQmlEngine engine;
            QQmlComponent component(&engine);
            component.setData("import QtCraft\nBenchmarkPage {}\n", QUrl(u"qrc:/test_benchmark_overrides.qml"_s));
            const std::unique_ptr<QObject> page(component.createWithInitialProperties({{u"game"_s, QVariant::fromValue(&game)}}));
            QVERIFY2(page, qPrintable(component.errorString()));
            QObject *toggle = page->findChild<QObject *>(u"benchmarkUncapped"_s);
            QVERIFY(toggle);
            QVERIFY(toggle->property("checked").toBool());
            QVERIFY(QMetaObject::invokeMethod(toggle, "click"));
            QVERIFY(!game.benchmark()->uncapped());
        }
        QcGameController again;
        QVERIFY(!again.benchmark()->uncapped());
        again.benchmark()->setUncapped(true);
    }

private:
    QTemporaryDir m_data;
};

QTEST_MAIN(TestBenchmarkOverrides)
#include "test_benchmark_overrides.moc"
