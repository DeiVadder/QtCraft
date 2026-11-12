// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkRows.h"

#include <QCoreApplication>
#include <QLocale>

#include <array>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The texts of the page in the player's language (context "QcBenchmarkRows").
QString text(const char *source)
{
    return QCoreApplication::translate("QcBenchmarkRows", source);
}

QString cameraText(const QcBenchmarkResult &result)
{
    return result.setup.camera == QcCameraMode::FirstPerson ? QCoreApplication::translate("QcBenchmarkRows", "First person") : QCoreApplication::translate("QcBenchmarkRows", "Third person");
}

QString lengthText(const QcBenchmarkResult &result)
{
    const QString seconds = QString::number(result.frames.seconds, 'f', 1);
    return result.complete ? QCoreApplication::translate("QcBenchmarkRows", "%1 s, the whole track").arg(seconds)
                           : QCoreApplication::translate("QcBenchmarkRows", "%1 s of %2 s (cut short)").arg(seconds, QString::number(result.setup.trackSeconds, 'f', 0));
}

QString framesText(const QcBenchmarkResult &result)
{
    return QString::number(result.frames.frames);
}

QString versionText(const QcBenchmarkResult &result)
{
    return u"%1 (git %2)"_s.arg(result.machine.version, result.machine.commit);
}

QString osText(const QcBenchmarkResult &result)
{
    return result.machine.os;
}

QString cpuText(const QcBenchmarkResult &result)
{
    return QCoreApplication::translate("QcBenchmarkRows", "%1, %2 threads").arg(result.machine.cpu).arg(result.machine.cores);
}

QString memoryText(const QcBenchmarkResult &result)
{
    return result.machine.memoryMb > 0.0 ? QCoreApplication::translate("QcBenchmarkRows", "%1 GiB").arg(result.machine.memoryMb / 1024.0, 0, 'f', 1) : QCoreApplication::translate("QcBenchmarkRows", "unknown");
}

QString gpuText(const QcBenchmarkResult &result)
{
    return result.machine.gpu.isEmpty() ? QCoreApplication::translate("QcBenchmarkRows", "unknown") : result.machine.gpu;
}

QString apiText(const QcBenchmarkResult &result)
{
    return result.machine.graphicsApi.isEmpty() ? QCoreApplication::translate("QcBenchmarkRows", "unknown") : result.machine.graphicsApi;
}

QString renderText(const QcBenchmarkResult &result)
{
    if (result.setup.renderMode == QcRenderOptions::Mode::Classic) {
        return QCoreApplication::translate("QcBenchmarkRows", "Classic");
    }
    static constexpr std::array<const char *, 3> qualities{QT_TRANSLATE_NOOP("QcBenchmarkRows", "Realistic, low"),
                                                           QT_TRANSLATE_NOOP("QcBenchmarkRows", "Realistic, medium"),
                                                           QT_TRANSLATE_NOOP("QcBenchmarkRows", "Realistic, high")};
    return text(qualities[static_cast<std::size_t>(result.setup.quality)]);
}

QString viewDistanceText(const QcBenchmarkResult &result)
{
    return QCoreApplication::translate("QcBenchmarkRows", "%1 chunks").arg(result.setup.viewDistance);
}

QString resolutionText(const QcBenchmarkResult &result)
{
    return u"%1 × %2"_s.arg(result.setup.width).arg(result.setup.height);
}

QString vsyncText(const QcBenchmarkResult &result)
{
    return result.setup.vsync ? QCoreApplication::translate("QcBenchmarkRows", "On") : QCoreApplication::translate("QcBenchmarkRows", "Off");
}

QString drawnText(const QcBenchmarkResult &result)
{
    return result.setup.offscreen ? text(QT_TRANSLATE_NOOP("QcBenchmarkRows", "Offscreen (a test run)")) : text(QT_TRANSLATE_NOOP("QcBenchmarkRows", "In the window"));
}

QString limitText(const QcBenchmarkResult &result)
{
    return result.setup.frameLimit > 0 ? QCoreApplication::translate("QcBenchmarkRows", "%1 FPS").arg(result.setup.frameLimit) : QCoreApplication::translate("QcBenchmarkRows", "Unlimited");
}

// The rows after the track and the time, in their order.
struct Detail
{
    const char *label = "";
    QString (*of)(const QcBenchmarkResult &) = nullptr;
};

constexpr std::array<Detail, 14> detailRows{{
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "View"), cameraText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Measured"), lengthText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Game version"), versionText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Operating system"), osText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Processor"), cpuText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Memory"), memoryText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Graphics adapter"), gpuText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Graphics API"), apiText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Render mode"), renderText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "View distance"), viewDistanceText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Picture size"), resolutionText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "VSync during the run"), vsyncText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Frame rate limit during the run"), limitText},
    {QT_TRANSLATE_NOOP("QcBenchmarkRows", "Drawn"), drawnText},
}};

QString timeText(const QcBenchmarkResult &result)
{
    return QLocale().toString(result.time.toLocalTime(), QLocale::ShortFormat);
}

// `marked`: a difference is shown (a setting or the machine, not the time or a count of the run).
QVariantMap detailRow(const QString &label, const QString &value, const std::optional<QString> &other, bool marked = true)
{
    return {{u"label"_s, label}, {u"value"_s, value}, {u"other"_s, other.value_or(QString())}, {u"differs"_s, marked && other && *other != value}};
}

QString changeText(double percent)
{
    // A real minus sign, as typeset numbers have.
    const QString number = QString::number(std::abs(percent), 'f', 1);
    // A change that rounds to zero has no sign.
    if (number == u"0.0") {
        return u"0.0 %"_s;
    }
    return (percent < 0.0 ? u"−"_s : u"+"_s) + number + u" %"_s;
}

} // namespace

namespace QcBenchmarkRows {

QString formatted(double value, QcBenchmarkMetric::Unit unit)
{
    using Unit = QcBenchmarkMetric::Unit;
    switch (unit) {
    case Unit::FramesPerSecond:
        return QCoreApplication::translate("QcBenchmarkRows", "%1 FPS").arg(value, 0, 'f', 1);
    case Unit::Milliseconds:
        return QCoreApplication::translate("QcBenchmarkRows", "%1 ms").arg(value, 0, 'f', 2);
    case Unit::Megabytes:
        return QCoreApplication::translate("QcBenchmarkRows", "%1 MiB").arg(value, 0, 'f', 0);
    case Unit::Count:
        break;
    }
    return QString::number(value, 'f', 0);
}

QVariantList measures(const QcBenchmarkResult &shown, const QcBenchmarkResult *other)
{
    QVariantList rows;
    const QList<QcBenchmarkComparison::Row> compared = QcBenchmarkComparison::rows(shown, other);
    for (const QcBenchmarkComparison::Row &row : compared) {
        const QcBenchmarkMetric &metric = *row.metric;
        rows.append(QVariantMap{
            {u"label"_s, QCoreApplication::translate("QcBenchmarkComparison", metric.label)},
            {u"value"_s, formatted(row.value, metric.unit)},
            {u"other"_s, row.other ? formatted(*row.other, metric.unit) : QString()},
            {u"change"_s, row.changePercent ? changeText(*row.changePercent) : QString()},
            {u"verdict"_s, static_cast<int>(row.verdict)},
        });
    }
    return rows;
}

QVariantList details(const QcBenchmarkResult &shown, const QcBenchmarkResult *other, const std::function<QString(const QString &)> &trackTitle)
{
    const auto otherText = [other](QString (*of)(const QcBenchmarkResult &)) {
        return other ? std::optional<QString>(of(*other)) : std::nullopt;
    };

    QVariantList rows;
    rows.append(detailRow(QCoreApplication::translate("QcBenchmarkRows", "Track"), trackTitle(shown.setup.track), other ? std::optional<QString>(trackTitle(other->setup.track)) : std::nullopt));
    rows.append(detailRow(QCoreApplication::translate("QcBenchmarkRows", "Time"), timeText(shown), otherText(timeText), false));
    for (const Detail &detail : detailRows) {
        rows.append(detailRow(text(detail.label), detail.of(shown), otherText(detail.of)));
    }
    rows.append(detailRow(QCoreApplication::translate("QcBenchmarkRows", "Frames"), framesText(shown), otherText(framesText), false));
    return rows;
}

bool pacingDiffers(const QcBenchmarkResult &a, const QcBenchmarkResult &b)
{
    return a.setup.vsync != b.setup.vsync || a.setup.frameLimit != b.setup.frameLimit;
}

QString pacingNote(const QcBenchmarkResult &shown, const QcBenchmarkResult *other)
{
    if (other && pacingDiffers(shown, *other)) {
        return QCoreApplication::translate("QcBenchmarkRows", "The two runs differ in VSync or frame rate limit: their frame rates do not compare.");
    }
    if (shown.setup.vsync || shown.setup.frameLimit > 0) {
        return QCoreApplication::translate("QcBenchmarkRows", "This run had VSync or a frame rate limit: its frame rate stops at that limit.");
    }
    return {};
}

QString runLine(const QcBenchmarkResult &result, const QString &trackTitle)
{
    return QCoreApplication::translate("QcBenchmarkRows", "%1 · %2 · %3").arg(timeText(result), trackTitle, formatted(result.frames.meanFps, QcBenchmarkMetric::Unit::FramesPerSecond));
}

} // namespace QcBenchmarkRows
