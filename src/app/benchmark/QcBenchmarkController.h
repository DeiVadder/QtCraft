// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/benchmark/QcBenchmarkOverrides.h"
#include "app/benchmark/QcBenchmarkResult.h"
#include "app/benchmark/QcBenchmarkStore.h"
#include "common/core/QcResult.h"

#include <QObject>
#include <QStringList>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

#include <optional>
#include <utility>

class QcBenchmarkRun;
class QcFlightRun;
class QcScreenState;
class QcSettingsController;
class QcStartupHooks;
class QcWorldLibraryController;
struct QcBenchmarkMeasurement;
struct QcFlightTrack;
struct QcSessionParts;

// A benchmark run asked for (decision E-1314): the track, the view, how long at most (0: the whole
// track), the view distance (none: the track's), a file to write the result to besides the store,
// and whether the game quits when it is done (--benchmark) instead of showing the result.
struct QcBenchmarkRequest
{
    QString track;
    QcCameraMode camera = QcCameraMode::Behind;
    int seconds = 0;
    std::optional<int> viewDistance;
    QString resultFile;
    bool quitWhenDone = false;
};

// The game's benchmark (GameController.benchmark, decisions E-1310 to E-1314): the tracks of the
// content to choose from, a run of one (the unsaved world of the camera flight, measured by
// QcBenchmarkRun while the flight shows), the saved results (QcBenchmarkStore) and the result
// page's rows, compared with an earlier run. A run starts from the main menu only; the pause menu
// cancels it. When it is done, the game returns to the main menu and the settings show the result
// (resultShown()), or the game quits (--benchmark).
class QcBenchmarkController : public QObject
{
    Q_OBJECT
    QML_NAMED_ELEMENT(BenchmarkController)
    QML_UNCREATABLE("Provided by GameController.benchmark")
    // The tracks to choose from in the content's order: "text" (the title) and "value" (the index).
    Q_PROPERTY(QVariantList tracks READ tracks NOTIFY tracksChanged FINAL)
    Q_PROPERTY(int trackIndex READ trackIndex WRITE setTrackIndex NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QcBenchmarkController::View view READ view WRITE setView NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QcBenchmarkController::State state READ state NOTIFY stateChanged FINAL)
    // Runs measure without VSync and frame limit (decision E-1315; stored, on by default).
    Q_PROPERTY(bool uncapped READ uncapped WRITE setUncapped NOTIFY uncappedChanged FINAL)
    // A run from the page keeps VSync: the window was made with it (it changes after a restart).
    Q_PROPERTY(bool vsyncStays READ vsyncStays NOTIFY uncappedChanged FINAL)
    // The saved runs, newest first: "text" (a line with time, track and frame rate) and "value" (the
    // index); `comparisons` the same after "No comparison" (value -1).
    Q_PROPERTY(QVariantList runs READ runs NOTIFY resultsChanged FINAL)
    Q_PROPERTY(QVariantList comparisons READ comparisons NOTIFY resultsChanged FINAL)
    // The run the result page shows (-1 for none) and the one it compares with (-1 for none).
    Q_PROPERTY(int shownRun READ shownRun WRITE setShownRun NOTIFY shownChanged FINAL)
    Q_PROPERTY(int comparedRun READ comparedRun WRITE setComparedRun NOTIFY shownChanged FINAL)
    // The measured values of the shown run: label, value, other (the compared run's value), change
    // and verdict (BenchmarkComparison.Verdict).
    Q_PROPERTY(QVariantList measures READ measures NOTIFY shownChanged FINAL)
    // What and where the shown run ran: label, value, other and whether the two differ.
    Q_PROPERTY(QVariantList details READ details NOTIFY shownChanged FINAL)
    // What the last run came to when it saved no result (cancelled, no frames, not saved).
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged FINAL)
    // A note when the shown run was measured with VSync or a frame limit, or the two runs differ
    // in them (QcBenchmarkRows::pacingNote); empty otherwise.
    Q_PROPERTY(QString pacingNote READ pacingNote NOTIFY shownChanged FINAL)

public:
    // The view of a run: the own figure from behind or the eyes of the figure.
    enum class View { ThirdPerson, FirstPerson };
    Q_ENUM(View)
    // Idle in the main menu; InWorld while a world runs that is no benchmark; Running during a run.
    enum class State { Idle, InWorld, Running };
    Q_ENUM(State)

    // What a run is made of; all of them outlive the controller.
    struct Parts
    {
        QcBenchmarkRun &run;
        QcFlightRun &flight;
        QcStartupHooks &startup;
        QcSettingsController &settings;
        const QcWorldLibraryController &library;
        const QcScreenState &screens;
        const QcSessionParts &session;
    };

    explicit QcBenchmarkController(const Parts &parts, QObject *parent = nullptr);

    [[nodiscard]] QVariantList tracks() const;
    [[nodiscard]] int trackIndex() const { return m_trackIndex; }
    void setTrackIndex(int index);
    [[nodiscard]] View view() const { return m_view; }
    void setView(View view);
    [[nodiscard]] State state() const;
    [[nodiscard]] bool uncapped() const { return m_uncapped; }
    void setUncapped(bool uncapped);
    [[nodiscard]] bool vsyncStays() const;
    [[nodiscard]] QVariantList runs() const;
    [[nodiscard]] QVariantList comparisons() const;
    [[nodiscard]] int shownRun() const { return m_shownRun; }
    void setShownRun(int index);
    [[nodiscard]] int comparedRun() const { return m_comparedRun; }
    void setComparedRun(int index);
    [[nodiscard]] QVariantList measures() const;
    [[nodiscard]] QVariantList details() const;
    [[nodiscard]] QString notice() const { return m_notice; }
    [[nodiscard]] QString pacingNote() const;

    // Reads the tracks of the content and the saved results again (the page shows); the choices
    // stay while both are the same, a new run is shown at once.
    Q_INVOKABLE void refresh();
    // Runs the chosen track with the chosen view (the page's Start).
    Q_INVOKABLE void start();
    // Runs `asked` (also --benchmark); an error when no run can start now.
    [[nodiscard]] QcStatus start(const QcBenchmarkRequest &asked);
    // The store the results go to.
    void setStore(QcBenchmarkStore store) { m_store = std::move(store); }

signals:
    void tracksChanged();
    void selectionChanged();
    void stateChanged();
    void uncappedChanged();
    void resultsChanged();
    void shownChanged();
    void noticeChanged();
    // The run's world is to start (QcGameController::startSingleplayer).
    void worldRequested(const QString &worldName, const QString &seedText, const QVariantMap &setup);
    // The run's world is to end (QcGameController::leaveGame).
    void leaveRequested();
    // A run started from the menu is over: the settings are to show its page.
    void resultShown();

private:
    // The measurement arrived (from inside a frame): concluded after it.
    void measured(const QcBenchmarkMeasurement &measurement);
    void conclude(const QcBenchmarkMeasurement &measurement);
    // The result of `measurement`; none without frames.
    [[nodiscard]] std::optional<QcBenchmarkResult> resultOf(const QcBenchmarkMeasurement &measurement) const;
    // Saves `result`; what to tell the player when it could not.
    [[nodiscard]] QcStatus save(const QcBenchmarkResult &result) const;
    // The pause menu opened or the world ended under a run: it is cancelled.
    void watchScreens();
    void cancel(const QString &reason);
    // Gives the overridden settings and the spawn column back.
    void restore();
    // The run the result page compares `index` with by default: the next older one of its track.
    [[nodiscard]] int defaultComparison(int index) const;
    // The track's title in the player's language (content key "flight.<namespace>.<name>").
    [[nodiscard]] QString trackTitle(const QString &name) const;
    void setRunning(bool running);
    [[nodiscard]] bool running() const { return m_running; }
    void setNotice(const QString &notice);
    [[nodiscard]] const QList<QcBenchmarkResult> &results() const { return m_results; }
    [[nodiscard]] const QcBenchmarkRequest &request() const { return m_request; }
    [[nodiscard]] bool cancelled() const { return m_cancelled; }
    void setCancelled(bool cancelled) { m_cancelled = cancelled; }
    [[nodiscard]] const QcBenchmarkStore &store() const { return m_store; }
    [[nodiscard]] const QStringList &trackNames() const { return m_trackNames; }
    // The parts of refresh().
    void refreshTracks();
    void refreshResults();
    void setTrackNames(const QStringList &names) { m_trackNames = names; }
    // Sets the chosen track without the signal (setTrackIndex() checks and signals).
    void chooseTrack(int index);
    void setResults(QList<QcBenchmarkResult> results) { m_results = std::move(results); }
    // Shows the run `shown` compared with `compared` (-1 for none each).
    void showRuns(int shown, int compared);

    Parts m_parts;
    QcBenchmarkStore m_store;
    // The names of the tracks on offer.
    QStringList m_trackNames;
    int m_trackIndex = 0;
    View m_view = View::ThirdPerson;
    bool m_running = false;
    // The run cancelled itself; its measurement is dropped.
    bool m_cancelled = false;
    QcBenchmarkRequest m_request;
    // The run's view distance, camera and frame limit, given back when it ends.
    QcBenchmarkOverrides m_overrides;
    bool m_uncapped = true;
    QList<QcBenchmarkResult> m_results;
    int m_shownRun = -1;
    int m_comparedRun = -1;
    QString m_notice;
};
