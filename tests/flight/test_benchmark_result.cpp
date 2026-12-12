// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkComparison.h"
#include "app/benchmark/QcBenchmarkRows.h"
#include "app/benchmark/QcBenchmarkStore.h"
#include "app/benchmark/QcFrameTimeStats.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QTest>

#include <cstring>

using namespace Qt::StringLiterals;

// The game's benchmark without a window (decisions E-1311 to E-1313): frame time statistics with
// their percentiles and lows, the result's JSON both ways, the store's files and the comparison of
// two runs with the page's rows.
class TestBenchmarkResult : public QObject
{
    Q_OBJECT

private:
    // 100 frames: 1 ms to 100 ms, shuffled.
    static QList<qint64> hundredFrames()
    {
        QList<qint64> ns;
        for (int i = 0; i < 100; ++i) {
            ns.append(static_cast<qint64>((i * 37) % 100 + 1) * 1'000'000);
        }
        return ns;
    }

    static QcBenchmarkResult sample(double meanFps)
    {
        QcBenchmarkResult result;
        result.time = QDateTime(QDate(2026, 11, 12), QTime(19, 15, 27, 42), QTimeZone::UTC);
        result.setup.track = u"qtcraft:overworld_tour"_s;
        result.setup.trackSeconds = 93.0;
        result.setup.camera = QcCameraMode::FirstPerson;
        result.setup.renderMode = QcRenderOptions::Mode::Realistic;
        result.setup.quality = QcRenderOptions::Quality::High;
        result.setup.viewDistance = 12;
        result.setup.width = 2560;
        result.setup.height = 1440;
        result.setup.vsync = true;
        result.setup.frameLimit = 144;
        result.setup.offscreen = true;
        result.machine = {u"Windows 11"_s, u"Some CPU"_s, 28, 65536.0, u"Some GPU"_s, u"D3D11"_s, u"1.2.0"_s, u"abc1234"_s};
        result.complete = true;
        result.frames = QcFrameTimeStats::of(hundredFrames());
        result.frames.meanFps = meanFps;
        result.bench = {{u"gpu_avg_ms"_s, 4.5}, {u"gui_cpu_avg_ms"_s, 0.0}, {u"tick_avg_ms"_s, 1.25}};
        return result;
    }

    static const QcBenchmarkComparison::Row *rowOf(const QList<QcBenchmarkComparison::Row> &rows, const char *id)
    {
        for (const QcBenchmarkComparison::Row &row : rows) {
            if (std::strcmp(row.metric->id, id) == 0) {
                return &row;
            }
        }
        return nullptr;
    }

private slots:
    void percentilesByNearestRank()
    {
        const QList<double> sorted{1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0, 9.0, 10.0};
        QCOMPARE(QcFrameTimeStats::percentile(sorted, 0.5), 6.0);
        QCOMPARE(QcFrameTimeStats::percentile(sorted, 0.95), 10.0);
        QCOMPARE(QcFrameTimeStats::percentile(sorted, 0.0), 1.0);
        QCOMPARE(QcFrameTimeStats::percentile(sorted, 1.0), 10.0);
        QCOMPARE(QcFrameTimeStats::percentile({}, 0.5), 0.0);

        // The same rank as the BENCH line's integer form size * 99 / 100 for every size.
        for (qsizetype size = 1; size <= 2000; ++size) {
            QList<double> values;
            for (qsizetype i = 0; i < size; ++i) {
                values.append(static_cast<double>(i));
            }
            QCOMPARE(QcFrameTimeStats::percentile(values, 0.99), static_cast<double>(std::min(size - 1, size * 99 / 100)));
        }
    }

    void statsOfFrames()
    {
        const QcFrameTimeStats stats = QcFrameTimeStats::of(hundredFrames());
        QCOMPARE(stats.frames, 100);
        QCOMPARE(stats.meanMs, 50.5);
        QCOMPARE(stats.seconds, 5.05);
        QCOMPARE(stats.p50Ms, 51.0);
        QCOMPARE(stats.p95Ms, 96.0);
        QCOMPARE(stats.p99Ms, 100.0);
        QCOMPARE(stats.maxMs, 100.0);
        QVERIFY(std::abs(stats.meanFps - 100.0 / 5.05) < 1e-9);
        // The slowest 1 % is the one 100 ms frame; 0.1 % still takes one frame.
        QCOMPARE(stats.low1Fps, 10.0);
        QCOMPARE(stats.low01Fps, 10.0);

        QVERIFY(QcFrameTimeStats::of({}) == QcFrameTimeStats{});
        // The slowest 10 % of 100 frames: 91 to 100 ms, 955.0 ms together.
        QList<double> sortedMs;
        for (int i = 1; i <= 100; ++i) {
            sortedMs.append(i);
        }
        QVERIFY(std::abs(QcFrameTimeStats::lowFps(sortedMs, 0.1) - 10.0 * 1000.0 / 955.0) < 1e-9);
    }

    void resultJsonRoundTrip()
    {
        const QcBenchmarkResult result = sample(144.0);
        const std::optional<QcBenchmarkResult> read = QcBenchmarkResult::fromJson(result.toJson());
        QVERIFY(read);
        QVERIFY(*read == result);
        // VSync and the limit in effect during the run (decision E-1315).
        QVERIFY(read->setup.vsync);
        QCOMPARE(read->setup.frameLimit, 144);
        QCOMPARE(result.fileName(), u"20261112-191527-042.json"_s);

        QJsonObject newer = result.toJson();
        newer.insert(u"format"_s, QcBenchmarkResult::format + 1);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"format"_s));
        QVERIFY(!QcBenchmarkResult::fromJson(newer));
        QJsonObject noFrames = result.toJson();
        noFrames.remove(u"frames"_s);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"no valid time or frame times"_s));
        QVERIFY(!QcBenchmarkResult::fromJson(noFrames));
    }

    void benchValuesOfALine()
    {
        const QMap<QString, double> values = QcBenchmarkResult::benchValues(u"BENCH frame_avg_ms=6.5 frame_p99_ms=8 name=abc =3 gpu_avg_ms=0.000"_s);
        QCOMPARE(values.size(), 3);
        QCOMPARE(values.value(u"frame_avg_ms"_s), 6.5);
        QCOMPARE(values.value(u"frame_p99_ms"_s), 8.0);
        QVERIFY(values.contains(u"gpu_avg_ms"_s));
    }

    void storeSavesAndListsNewestFirst()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QcBenchmarkStore store(dir.filePath(u"benchmarks"_s));
        QCOMPARE(store.results().size(), 0);

        QcBenchmarkResult older = sample(120.0);
        QcBenchmarkResult newer = sample(150.0);
        newer.time = older.time.addSecs(60);
        QVERIFY(store.save(newer));
        const QcResult<QString> path = store.save(older);
        QVERIFY(path);
        QVERIFY(path->endsWith(older.fileName()));
        // A broken file is skipped, not deleted.
        QFile broken(QDir(store.directory()).filePath(u"broken.json"_s));
        QVERIFY(broken.open(QIODevice::WriteOnly));
        broken.write("{ not json");
        broken.close();

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression(u"broken.json is no JSON object"_s));
        const QList<QcBenchmarkResult> results = store.results();
        QCOMPARE(results.size(), 2);
        QVERIFY(results[0] == newer);
        QVERIFY(results[1] == older);
        QVERIFY(broken.exists());

        const QString file = dir.filePath(u"elsewhere.json"_s);
        QVERIFY(QcBenchmarkStore::write(older, file));
        QVERIFY(QcBenchmarkStore::read(file) == std::optional<QcBenchmarkResult>(older));
    }

    void comparisonOfTwoRuns()
    {
        QcBenchmarkResult shown = sample(150.0);
        QcBenchmarkResult other = sample(120.0);
        shown.bench.insert(u"tick_avg_ms"_s, 1.26);
        other.bench.insert(u"gpu_avg_ms"_s, 6.0);

        const QList<QcBenchmarkComparison::Row> rows = QcBenchmarkComparison::rows(shown, &other);
        const QcBenchmarkComparison::Row *fps = rowOf(rows, "meanFps");
        QVERIFY(fps);
        QCOMPARE(*fps->changePercent, 25.0);
        QCOMPARE(fps->verdict, QcBenchmarkComparison::Verdict::Better);
        // Less GPU time per frame is better.
        const QcBenchmarkComparison::Row *gpu = rowOf(rows, "gpu_avg_ms");
        QVERIFY(gpu);
        QCOMPARE(*gpu->changePercent, -25.0);
        QCOMPARE(gpu->verdict, QcBenchmarkComparison::Verdict::Better);
        // Under two percent counts as the same.
        QCOMPARE(rowOf(rows, "tick_avg_ms")->verdict, QcBenchmarkComparison::Verdict::Same);
        // Not measured (0) or missing: no row.
        QVERIFY(!rowOf(rows, "gui_cpu_avg_ms"));
        QVERIFY(!rowOf(rows, "render_cpu_avg_ms"));
        QCOMPARE(QcBenchmarkComparison::verdict(QcBenchmarkMetric::Better::Lower, 5.0), QcBenchmarkComparison::Verdict::Worse);
        QCOMPARE(QcBenchmarkComparison::verdict(QcBenchmarkMetric::Better::Neither, 50.0), QcBenchmarkComparison::Verdict::None);

        // Without another run: values only.
        const QList<QcBenchmarkComparison::Row> alone = QcBenchmarkComparison::rows(shown, nullptr);
        for (const QcBenchmarkComparison::Row &row : alone) {
            QVERIFY(!row.other);
            QCOMPARE(row.verdict, QcBenchmarkComparison::Verdict::None);
        }
    }

    void rowsOfThePage()
    {
        QcBenchmarkResult shown = sample(150.0);
        QcBenchmarkResult other = sample(120.0);
        other.setup.viewDistance = 8;
        other.time = shown.time.addSecs(60);
        other.frames.frames = 99;

        const QVariantList measures = QcBenchmarkRows::measures(shown, &other);
        QVERIFY(!measures.isEmpty());
        const QVariantMap first = measures.first().toMap();
        QCOMPARE(first.value(u"value"_s).toString(), u"150.0 FPS"_s);
        QCOMPARE(first.value(u"other"_s).toString(), u"120.0 FPS"_s);
        QCOMPARE(first.value(u"change"_s).toString(), u"+25.0 %"_s);
        QCOMPARE(first.value(u"verdict"_s).toInt(), static_cast<int>(QcBenchmarkComparison::Verdict::Better));
        // The mean frame time is the same in both (only the FPS differ): no sign.
        QCOMPARE(measures.at(3).toMap().value(u"change"_s).toString(), u"0.0 %"_s);

        const QVariantList details = QcBenchmarkRows::details(shown, &other, [](const QString &name) { return name.toUpper(); });
        QCOMPARE(details.first().toMap().value(u"value"_s).toString(), u"QTCRAFT:OVERWORLD_TOUR"_s);
        int differing = 0;
        for (const QVariant &row : details) {
            differing += row.toMap().value(u"differs"_s).toBool() ? 1 : 0;
        }
        // Only the view distance is marked: the time and the frame count of a run always differ.
        QCOMPARE(differing, 1);
        QCOMPARE(QcBenchmarkRows::formatted(6.9876, QcBenchmarkMetric::Unit::Milliseconds), u"6.99 ms"_s);
    }

    // A run with VSync or a limit, and two runs that differ in them, get a note (decision E-1315).
    void pacingNotes()
    {
        QcBenchmarkResult capped = sample(144.0);
        QcBenchmarkResult uncapped = sample(300.0);
        uncapped.setup.vsync = false;
        uncapped.setup.frameLimit = 0;
        QVERIFY(QcBenchmarkRows::pacingNote(uncapped, nullptr).isEmpty());
        QVERIFY(QcBenchmarkRows::pacingNote(uncapped, &uncapped).isEmpty());
        QVERIFY(QcBenchmarkRows::pacingNote(capped, nullptr).contains(u"stops at that limit"_s));
        QVERIFY(QcBenchmarkRows::pacingDiffers(uncapped, capped));
        QVERIFY(QcBenchmarkRows::pacingNote(uncapped, &capped).contains(u"do not compare"_s));

        QcBenchmarkResult limited = uncapped;
        limited.setup.frameLimit = 60;
        QVERIFY(QcBenchmarkRows::pacingDiffers(uncapped, limited));
        // The rows of VSync and limit are marked where they differ.
        int differing = 0;
        const QVariantList details = QcBenchmarkRows::details(uncapped, &capped, [](const QString &name) { return name; });
        for (const QVariant &row : details) {
            differing += row.toMap().value(u"differs"_s).toBool() ? 1 : 0;
        }
        QCOMPARE(differing, 2);
    }
};

QTEST_GUILESS_MAIN(TestBenchmarkResult)
#include "test_benchmark_result.moc"
