// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/benchmark/QcBenchmarkController.h"

#include "app/benchmark/QcBenchmarkMachineInfo.h"
#include "app/benchmark/QcBenchmarkRows.h"
#include "app/controllers/QcScreenState.h"
#include "app/controllers/QcWorldLibraryController.h"
#include "app/debug/QcAppLogging.h"
#include "app/display/QcDisplaySettings.h"
#include "app/hooks/QcBenchmarkRun.h"
#include "app/hooks/QcFlightRun.h"
#include "app/hooks/QcOffscreenRender.h"
#include "app/hooks/QcStartupHooks.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "common/content/registry/QcContentNames.h"
#include "common/content/registry/QcContentRegistry.h"
#include "worldgen/benchmark/QcBenchmarkWorlds.h"

#include <QCoreApplication>
#include <QSettings>
#include <QTimer>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// Where the page's switch is stored.
constexpr auto uncappedKey = "benchmark/uncapped";

} // namespace

QcBenchmarkController::QcBenchmarkController(const Parts &parts, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
    , m_store(QcBenchmarkStore::inDataRoot())
    , m_overrides(parts.settings)
{
    const QSettings file(QcSettingsController::settingsPath(), QSettings::IniFormat);
    m_uncapped = file.value(QLatin1StringView(uncappedKey), true).toBool();
    connect(&m_parts.screens, &QcScreenState::phaseChanged, this, &QcBenchmarkController::stateChanged);
    watchScreens();
}

QVariantList QcBenchmarkController::tracks() const
{
    QVariantList choices;
    for (qsizetype i = 0; i < trackNames().size(); ++i) {
        choices.append(QVariantMap{{u"text"_s, trackTitle(trackNames()[i])}, {u"value"_s, static_cast<int>(i)}});
    }
    return choices;
}

void QcBenchmarkController::setTrackIndex(int index)
{
    if (index < 0 || index >= trackNames().size()) {
        qCWarning(lcGame) << "Benchmark: no track" << index << "among" << trackNames().size();
        return;
    }
    // The same track again (the list sets it on every choice) changes nothing.
    if (index == trackIndex()) {
        return;
    }
    chooseTrack(index);
    emit selectionChanged();
}

void QcBenchmarkController::chooseTrack(int index)
{
    m_trackIndex = index;
}

void QcBenchmarkController::setView(View view)
{
    // The same view again changes nothing.
    if (view == m_view) {
        return;
    }
    m_view = view;
    emit selectionChanged();
}

QcBenchmarkController::State QcBenchmarkController::state() const
{
    if (running()) {
        return State::Running;
    }
    return m_parts.screens.phase() == QcScreenState::Phase::Menu ? State::Idle : State::InWorld;
}

void QcBenchmarkController::setUncapped(bool uncapped)
{
    // The same value again changes nothing.
    if (uncapped == m_uncapped) {
        return;
    }
    m_uncapped = uncapped;
    QSettings file(QcSettingsController::settingsPath(), QSettings::IniFormat);
    file.setValue(QLatin1StringView(uncappedKey), uncapped);
    emit uncappedChanged();
}

bool QcBenchmarkController::vsyncStays() const
{
    return uncapped() && !QcOffscreenRender::requested() && m_parts.settings.display()->vsyncInEffect();
}

QString QcBenchmarkController::pacingNote() const
{
    if (shownRun() < 0) {
        return {};
    }
    return QcBenchmarkRows::pacingNote(results()[shownRun()], comparedRun() >= 0 ? &results()[comparedRun()] : nullptr);
}

QVariantList QcBenchmarkController::runs() const
{
    QVariantList choices;
    for (qsizetype i = 0; i < results().size(); ++i) {
        const QcBenchmarkResult &result = results()[i];
        choices.append(QVariantMap{{u"text"_s, QcBenchmarkRows::runLine(result, trackTitle(result.setup.track))}, {u"value"_s, static_cast<int>(i)}});
    }
    return choices;
}

QVariantList QcBenchmarkController::comparisons() const
{
    QVariantList choices{QVariantMap{{u"text"_s, tr("No comparison")}, {u"value"_s, -1}}};
    choices.append(runs());
    return choices;
}

void QcBenchmarkController::setShownRun(int index)
{
    if (index < -1 || index >= results().size()) {
        qCWarning(lcGame) << "Benchmark: no saved run" << index << "among" << results().size();
        return;
    }
    // The same run again changes nothing (the list sets it on every choice).
    if (index == shownRun()) {
        return;
    }
    showRuns(index, defaultComparison(index));
}

void QcBenchmarkController::setComparedRun(int index)
{
    if (index < -1 || index >= results().size()) {
        qCWarning(lcGame) << "Benchmark: no saved run" << index << "to compare with among" << results().size();
        return;
    }
    // The same run again changes nothing.
    if (index == comparedRun()) {
        return;
    }
    showRuns(shownRun(), index);
}

void QcBenchmarkController::showRuns(int shown, int compared)
{
    m_shownRun = shown;
    m_comparedRun = compared;
    emit shownChanged();
}

QVariantList QcBenchmarkController::measures() const
{
    if (shownRun() < 0) {
        return {};
    }
    return QcBenchmarkRows::measures(results()[shownRun()], comparedRun() >= 0 ? &results()[comparedRun()] : nullptr);
}

QVariantList QcBenchmarkController::details() const
{
    if (shownRun() < 0) {
        return {};
    }
    return QcBenchmarkRows::details(results()[shownRun()], comparedRun() >= 0 ? &results()[comparedRun()] : nullptr,
                                    [this](const QString &name) { return trackTitle(name); });
}

void QcBenchmarkController::refresh()
{
    refreshTracks();
    refreshResults();
}

void QcBenchmarkController::refreshTracks()
{
    QStringList names;
    for (const QcFlightTrack &track : m_parts.library.content().flights()) {
        // Tracks of a prepared world this game does not have (a mod's) are left out, and those of
        // the world the player is in (the credits', decision E-1667).
        if (!track.world.current && (track.world.prepared.isEmpty() || QcBenchmarkWorlds::isKnown(track.world.prepared))) {
            names.append(track.name);
        }
    }
    // The same tracks again (the page shows anew) keep the choice.
    if (names == trackNames()) {
        return;
    }
    const QString chosen = trackIndex() < trackNames().size() ? trackNames()[trackIndex()] : QString();
    setTrackNames(names);
    chooseTrack(static_cast<int>(std::max<qsizetype>(0, names.indexOf(chosen))));
    emit tracksChanged();
    emit selectionChanged();
}

void QcBenchmarkController::refreshResults()
{
    QList<QcBenchmarkResult> found = store().results();
    const auto timeOf = [](const QcBenchmarkResult &result) { return result.time; };
    // The same runs again (the page shows anew) keep the shown and the compared run.
    if (std::ranges::equal(found, results(), {}, timeOf, timeOf)) {
        return;
    }
    setResults(std::move(found));
    emit resultsChanged();
    const int newest = results().isEmpty() ? -1 : 0;
    showRuns(newest, defaultComparison(newest));
}

void QcBenchmarkController::start()
{
    if (trackNames().isEmpty()) {
        qCWarning(lcGame) << "Benchmark: the content has no track to fly";
        return;
    }
    QcBenchmarkRequest asked;
    asked.track = trackNames()[trackIndex()];
    asked.camera = view() == View::FirstPerson ? QcCameraMode::FirstPerson : QcCameraMode::Behind;
    if (const QcStatus started = start(asked); !started) {
        qCWarning(lcGame).noquote() << u"Benchmark: "_s + started.error();
        setNotice(started.error());
    }
}

QcStatus QcBenchmarkController::start(const QcBenchmarkRequest &asked)
{
    if (state() != State::Idle) {
        return qcError(tr("A benchmark runs from the main menu only."));
    }
    const QString name = QcContentNames::qualify(asked.track, u"qtcraft"_s);
    const QcFlightTrack *track = m_parts.library.content().flight(name);
    if (track == nullptr || track->world.current) {
        return qcError(tr("There is no camera flight '%1'").arg(asked.track));
    }
    if (!track->world.prepared.isEmpty() && !QcBenchmarkWorlds::isKnown(track->world.prepared)) {
        return qcError(tr("The camera flight '%1' needs the prepared world '%2', which this game does not have").arg(name, track->world.prepared));
    }

    m_request = asked;
    m_request.track = name;
    setCancelled(false);
    setNotice({});
    m_parts.flight.configure(*track, std::nullopt);
    const std::array<int, 2> column = m_parts.flight.spawnColumn();
    m_parts.startup.setSpawnColumn(column[0], column[1]);
    m_overrides.apply(asked.viewDistance.value_or(track->world.viewDistance), asked.camera, uncapped());
    m_parts.run.configureTrack(asked.seconds, name, [this](const QcBenchmarkMeasurement &measurement) { measured(measurement); });
    setRunning(true);
    qCInfo(lcGame).noquote() << u"Benchmark %1 (%2) starts"_s.arg(name, QString::fromLatin1(QcViewCamera::name(asked.camera)));
    emit worldRequested(u"Benchmark"_s, QString::number(track->world.seed), m_parts.flight.worldSetup());
    return {};
}

void QcBenchmarkController::measured(const QcBenchmarkMeasurement &measurement)
{
    // Called from within a frame (the flight stopped showing): the world ends after it.
    QTimer::singleShot(0, this, [this, measurement] { conclude(measurement); });
}

void QcBenchmarkController::conclude(const QcBenchmarkMeasurement &measurement)
{
    if (!running()) {
        return;
    }
    setRunning(false);
    std::optional<QcBenchmarkResult> result = cancelled() ? std::nullopt : resultOf(measurement);
    QcStatus saved = result ? save(*result) : qcError(cancelled() ? notice() : tr("The benchmark drew no frames."));
    if (request().quitWhenDone) {
        restore();
        QCoreApplication::exit(saved ? 0 : 1);
        return;
    }

    restore();
    // A world that failed keeps its error screen (its text says why); the page shows the notice later.
    const QcScreenState::Phase phase = m_parts.screens.phase();
    const bool failed = phase == QcScreenState::Phase::Error || phase == QcScreenState::Phase::Disconnected;
    if (!failed) {
        emit leaveRequested();
    }
    refresh();
    setNotice(saved ? QString() : saved.error());
    if (!failed) {
        QTimer::singleShot(0, this, &QcBenchmarkController::resultShown);
    }
}

std::optional<QcBenchmarkResult> QcBenchmarkController::resultOf(const QcBenchmarkMeasurement &measurement) const
{
    if (measurement.frameNs.isEmpty()) {
        return std::nullopt;
    }
    const QcFlightTrack *track = m_parts.library.content().flight(request().track);
    if (track == nullptr) {
        return std::nullopt;
    }

    QcBenchmarkResult result;
    result.time = QDateTime::currentDateTimeUtc();
    result.setup = QcBenchmarkMachineInfo::setup(*track, request().camera, m_parts.settings, m_parts.session.window);
    result.machine = QcBenchmarkMachineInfo::current();
    result.complete = m_parts.flight.reachedEnd();
    result.frames = QcFrameTimeStats::of(measurement.frameNs);
    result.bench = QcBenchmarkResult::benchValues(measurement.benchLine);
    return result;
}

QcStatus QcBenchmarkController::save(const QcBenchmarkResult &result) const
{
    const QcResult<QString> path = store().save(result);
    if (!path) {
        qCWarning(lcGame).noquote() << path.error();
        return qcError(tr("The result could not be saved: %1").arg(path.error()));
    }
    qCInfo(lcGame).noquote() << u"Benchmark %1: %2 frames in %3 s, mean %4 FPS, 1 % low %5 FPS, p99 %6 ms; saved as %7"_s.arg(result.setup.track)
                                    .arg(result.frames.frames)
                                    .arg(result.frames.seconds, 0, 'f', 1)
                                    .arg(result.frames.meanFps, 0, 'f', 1)
                                    .arg(result.frames.low1Fps, 0, 'f', 1)
                                    .arg(result.frames.p99Ms, 0, 'f', 2)
                                    .arg(*path);
    if (!request().resultFile.isEmpty()) {
        if (const QcStatus written = QcBenchmarkStore::write(result, request().resultFile); !written) {
            qCWarning(lcGame).noquote() << written.error();
            return qcError(written.error());
        }
        qCInfo(lcGame).noquote() << u"Benchmark result written to %1"_s.arg(request().resultFile);
    }
    return {};
}

void QcBenchmarkController::watchScreens()
{
    // The pause menu stops a run from the menu (the frames behind it would not be the track's); a
    // run of the command line goes on, as its window may lose the focus. A world that ends ends it.
    connect(&m_parts.screens, &QcScreenState::overlayChanged, this, [this] {
        if (running() && !request().quitWhenDone && QcScreenState::isPauseMenu(m_parts.screens.overlay())) {
            cancel(tr("The benchmark was cancelled."));
        }
    });
    connect(&m_parts.screens, &QcScreenState::phaseChanged, this, [this] {
        const QcScreenState::Phase phase = m_parts.screens.phase();
        if (running() && phase != QcScreenState::Phase::Loading && phase != QcScreenState::Phase::Playing) {
            cancel(tr("The benchmark ended with its world."));
        }
    });
}

void QcBenchmarkController::cancel(const QString &reason)
{
    if (cancelled()) {
        return;
    }
    setCancelled(true);
    setNotice(reason);
    qCInfo(lcGame).noquote() << u"Benchmark %1 cancelled: %2"_s.arg(request().track, reason);
    // A measurement under way is handed on when the flight stops showing; else none comes.
    const bool measuring = m_parts.run.isRunning();
    m_parts.flight.abandon();
    if (!measuring) {
        measured({});
    }
}

void QcBenchmarkController::restore()
{
    m_overrides.restore();
    m_parts.startup.clearSpawnColumn();
    // The next own world neither flies the track nor measures it.
    m_parts.flight.clear();
    m_parts.run.clearTrack();
}

int QcBenchmarkController::defaultComparison(int index) const
{
    if (index < 0) {
        return -1;
    }
    for (qsizetype older = index + 1; older < results().size(); ++older) {
        if (results()[older].setup.track == results()[index].setup.track) {
            return static_cast<int>(older);
        }
    }
    return -1;
}

QString QcBenchmarkController::trackTitle(const QString &name) const
{
    const qsizetype colon = name.indexOf(u':');
    const QString key = u"flight.%1.%2"_s.arg(name.left(std::max<qsizetype>(colon, 0)), name.mid(colon + 1));
    const QString title = m_parts.library.content().translations().translate(key, m_parts.settings.contentLanguage());
    return title == key ? name.mid(colon + 1) : title;
}

void QcBenchmarkController::setRunning(bool running)
{
    if (running == m_running) {
        return;
    }
    m_running = running;
    emit stateChanged();
}

void QcBenchmarkController::setNotice(const QString &notice)
{
    if (notice == m_notice) {
        return;
    }
    m_notice = notice;
    emit noticeChanged();
}
