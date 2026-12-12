// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/hooks/QcBenchmarkRun.h"

#include "app/controllers/QcScreenState.h"
#include "app/debug/QcAppLogging.h"
#include "app/input/QcGameInput.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "app/settings/QcTexturePackController.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/session/QcClientSession.h"
#include "clientcore/session/QcClientWorld.h"
#include "clientcore/tick/QcTickTiming.h"
#include "common/core/QcProcessMemory.h"
#include "common/core/QcTickSummary.h"
#include "worlds/QcLocalServerHost.h"

#include <QCoreApplication>
#include <QTimer>

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>

using namespace Qt::StringLiterals;

QcBenchmarkRun::QcBenchmarkRun(QcScreenState &screens, const QcSessionParts &parts, QcGameInput &input,
                               const QcSettingsController &settings, QObject *parent)
    : QObject(parent)
    , m_screens(screens)
    , m_parts(parts)
    , m_input(input)
    , m_settings(settings)
{
}

void QcBenchmarkRun::configure(int seconds, const QString &scenario, const QStringList &packSwitch)
{
    setSeconds(seconds);
    m_packSwitch = packSwitch;

    if (!m_packSwitch.isEmpty()) {
        connect(m_settings.texturePacks(), &QcTexturePackController::atlasBuilt, this, [this] {
            if (m_switch >= 0) {
                m_switches[static_cast<std::size_t>(m_switch)].atlasReady(m_clock.nsecsElapsed());
            }
        });
    }

    m_walk = scenario != u"stand" && scenario != u"light" && scenario != u"liquids";
    m_sprint = scenario != u"walk";
    m_light = scenario == u"light";
    m_liquids = scenario == u"liquids";
}

void QcBenchmarkRun::configureTrack(int seconds, const QString &track, std::function<void(const QcBenchmarkMeasurement &)> finished)
{
    setSeconds(seconds);
    setTrack(track);
    setTrackFinished(std::move(finished));
    m_walk = false;
    m_light = false;
    m_liquids = false;
}

void QcBenchmarkRun::clearTrack()
{
    setSeconds(0);
    setTrack({});
    setTrackFinished({});
}

void QcBenchmarkRun::flightShown(bool showing)
{
    if (!trackFinished()) {
        return;
    }
    if (showing && !isRunning()) {
        startTrack();
    } else if (!showing && isRunning()) {
        finish();
    }
}

void QcBenchmarkRun::startTrack()
{
    resetMeasurement();
    // Called inside a frame, after recordFrame(): the first interval starts with the next frame.
    m_frame.invalidate();
    m_clock.start();
    setRunning(true);
    const int measurement = ++m_measurements;
    if (seconds() > 0) {
        QTimer::singleShot(seconds() * 1000, this, [this, measurement] {
            if (measurement == m_measurements) {
                finish();
            }
        });
    }
}

void QcBenchmarkRun::scheduleStart() const
{
    if (seconds() > 0 && !trackFinished()) {
        QTimer::singleShot(3000, this, &QcBenchmarkRun::start);
    }
}

void QcBenchmarkRun::recordFrame()
{
    if (!isRunning()) {
        return;
    }

    if (!m_frame.isValid()) {
        // The first frame of a track's measurement only starts the clock (see startTrack()).
        m_frame.start();
        return;
    }
    const qint64 ns = m_frame.nsecsElapsed();
    m_frameNs.append(ns);
    if (m_switch >= 0) {
        m_switches[static_cast<std::size_t>(m_switch)].addFrame(m_clock.nsecsElapsed(), ns);
    }
    if (ns > 100'000'000) {
        // A hidden or covered window may stall frames for reasons outside the game.
        const QQuickWindow *window = m_parts.window;
        qCInfo(lcGame) << "Benchmark: frame" << m_frameNs.size() << "took" << ns / 1'000'000 << "ms, window"
                       << (window && window->isExposed() ? "exposed" : "not exposed") << "visibility"
                       << (window ? window->visibility() : QWindow::Hidden) << "active" << (window && window->isActive());
    }
    m_frame.restart();
}

void QcBenchmarkRun::recordGuiFrame(double guiCpuMs, qint64 entityNs, qint64 previewNs, const QList<QcRenderSample> &samples)
{
    if (!isRunning()) {
        return;
    }

    m_frameProfile.addGuiFrame(guiCpuMs, static_cast<double>(entityNs) / 1e6, static_cast<double>(previewNs) / 1e6);
    m_frameProfile.addRenderSamples(samples);
    if (m_switch >= 0) {
        QcPackSwitchHitch &hitch = m_switches[static_cast<std::size_t>(m_switch)];
        const qint64 now = m_clock.nsecsElapsed();
        hitch.addGuiCpu(now, guiCpuMs);
        for (const QcRenderSample &sample : samples) {
            hitch.addRender(now, sample.renderThreadCpuMs, sample.worldRenderMs);
        }
    }
}

void QcBenchmarkRun::start()
{
    if (!m_parts.session) {
        return;
    }

    resetMeasurement();
    m_clock.start();
    if (!m_packSwitch.isEmpty()) {
        QTimer::singleShot(seconds() * 1000 / 3, this, [this] { switchPacks(0); });
        QTimer::singleShot(seconds() * 2000 / 3, this, [this] { switchPacks(1); });
    }
    if (m_walk) {
        startWalking();
    } else {
        startStanding();
    }
}

void QcBenchmarkRun::resetMeasurement()
{
    m_frameNs.clear();
    m_frameProfile.clear();
    if (m_parts.server) {
        m_parts.server->resetTickTimes();
    }
    if (m_parts.session) {
        m_parts.session->tickTiming().reset();
    }
    m_parts.meshes->resetStats();
}

void QcBenchmarkRun::startStanding()
{
    m_frame.start();
    setRunning(true);
    QTimer::singleShot(seconds() * 1000, this, &QcBenchmarkRun::finish);
    if (m_light) {
        startTorchRing();
    }
    if (m_liquids) {
        startLiquidRing();
    }
}

void QcBenchmarkRun::startTorchRing()
{
    auto *torches = new QTimer(this);
    auto step = std::make_shared<int>(0);
    connect(torches, &QTimer::timeout, this, [this, torches, step] {
        if (!isRunning() || !m_parts.session) {
            torches->deleteLater();
            return;
        }

        constexpr int ring = 12;
        const int index = (*step / 2) % ring;
        const double angle = index * 2.0 * std::numbers::pi / ring;
        const int x = static_cast<int>(std::lround(std::cos(angle) * 9.0));
        const int z = static_cast<int>(std::lround(std::sin(angle) * 9.0));
        m_parts.session->sendChat(u"/setblock ~%1 ~ ~%2 %3"_s.arg(x).arg(z).arg(*step % 2 == 0 ? u"torch"_s : u"air"_s));
        ++*step;
    });
    torches->start(250);
}

void QcBenchmarkRun::startLiquidRing()
{
    auto *sources = new QTimer(this);
    auto step = std::make_shared<int>(0);
    connect(sources, &QTimer::timeout, this, [this, sources, step] {
        if (!isRunning() || !m_parts.session) {
            sources->deleteLater();
            return;
        }

        constexpr int ring = 6;
        const int index = (*step / 2) % ring;
        const double angle = index * 2.0 * std::numbers::pi / ring;
        const int x = static_cast<int>(std::lround(std::cos(angle) * 8.0));
        const int z = static_cast<int>(std::lround(std::sin(angle) * 8.0));
        const QString source = index % 3 == 2 ? u"lava"_s : u"water"_s;
        m_parts.session->sendChat(u"/setblock ~%1 ~4 ~%2 %3"_s.arg(x).arg(z).arg(*step % 2 == 0 ? source : u"air"_s));
        ++*step;
    });
    sources->start(500);
}

void QcBenchmarkRun::startWalking()
{
    m_screens.setInputEnabled(true);
    using A = QcKeyBindings::Action;
    const QcKeyBindings &keys = m_settings.keys()->bindings();
    QSet<int> held{keys.key(A::Forward, 0)};
    if (m_sprint) {
        held.insert(keys.key(A::Sprint, 0));
        held.insert(keys.key(A::Jump, 0));
    }
    m_input.holdKeys(std::move(held));
    m_frameNs.reserve(static_cast<qsizetype>(seconds()) * 240);
    m_frame.start();
    setRunning(true);
    m_checkpoint = m_parts.session->playerMotion().position;
    QTimer::singleShot(seconds() * 1000, this, &QcBenchmarkRun::finish);

    auto *timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, [this, timer] { steer(timer); });
    timer->start(1500);
}

void QcBenchmarkRun::steer(QTimer *timer)
{
    if (!isRunning() || !m_parts.session) {
        timer->deleteLater();
        return;
    }

    const QcVec3 position = m_parts.session->playerMotion().position;
    const QcVec3 moved = position - m_checkpoint;
    if (std::hypot(moved.x, moved.z) < 4.0) {
        QcPlayerInput intent = m_parts.session->intent();
        intent.yaw = std::fmod(intent.yaw + 67.0f, 360.0f);
        m_parts.session->setIntent(intent);
    }
    m_checkpoint = position;
}

void QcBenchmarkRun::switchPacks(int index)
{
    if (!isRunning()) {
        return;
    }

    m_switch = index;
    m_switches[static_cast<std::size_t>(index)].start(m_clock.nsecsElapsed());
    // The whole selection at once (one atlas build) and only for this run: the player's stored
    // selection stays as it was (decision E-332).
    QcTexturePackController *packs = m_settings.texturePacks();
    if (index == 0) {
        m_packsBefore = packs->activeSelection();
        packs->selectForRun(QcPackSwitchHitch::selectionWith(m_packsBefore, m_packSwitch));
    } else {
        packs->selectForRun(m_packsBefore);
    }
}

void QcBenchmarkRun::finish()
{
    if (!isRunning()) {
        return;
    }
    setRunning(false);
    m_input.clearKeys();
    QList<qint64> sorted = m_frameNs;
    std::ranges::sort(sorted);
    if (sorted.isEmpty()) {
        qCWarning(lcGame) << "Benchmark: no frames rendered";
        if (trackFinished()) {
            handOn({});
        } else {
            QCoreApplication::exit(1);
        }
        return;
    }

    const double p99Ms = static_cast<double>(sorted[std::min(sorted.size() - 1, sorted.size() * 99 / 100)]) / 1e6;
    const QString line = benchLine(sorted, p99Ms);
    qCInfo(lcGame).noquote() << line;
    logReport(sorted, p99Ms);
    for (int i = 0; i <= m_switch; ++i) {
        qCInfo(lcGame).noquote() << u"PACKSWITCH %1 packs=%2 %3"_s.arg(i == 0 ? u"on"_s : u"off"_s, m_packSwitch.join(u','),
                                                                    m_switches[static_cast<std::size_t>(i)].summary());
    }
    if (trackFinished()) {
        handOn({m_frameNs, line});
        return;
    }
    QCoreApplication::quit();
}

void QcBenchmarkRun::handOn(const QcBenchmarkMeasurement &measurement)
{
    // The run of the track is over: the next world measures nothing unless configured again.
    const std::function<void(const QcBenchmarkMeasurement &)> finished = trackFinished();
    clearTrack();
    finished(measurement);
}

QString QcBenchmarkRun::benchLine(const QList<qint64> &sorted, double p99Ms) const
{
    qint64 total = 0;
    for (const qint64 ns : sorted) {
        total += ns;
    }

    const QcTickSummary ticks = m_parts.server ? m_parts.server->tickStats() : QcTickSummary();
    const double averageMs = static_cast<double>(total) / static_cast<double>(sorted.size()) / 1e6;
    const qsizetype entities = m_parts.session ? m_parts.session->entities().size() : 0;

    // Block changes until their sections show (with their light), the most sections and light jobs
    // waiting at once, and the light thread's work per job.
    const QcMeshScheduler::Stats mesh = m_parts.meshes->stats();
    const double latencyMs = mesh.latencySamples > 0 ? mesh.latencyTotalMs / static_cast<double>(mesh.latencySamples) : 0.0;
    const double lightMs = mesh.lightJobs > 0 ? mesh.lightTotalMs / static_cast<double>(mesh.lightJobs) : 0.0;

    return u"BENCH frame_avg_ms=%1 frame_p99_ms=%2 tick_avg_ms=%3 tick_worst_ms=%4 peak_rss_mb=%5 entities=%6 "
                                u"change_mesh_avg_ms=%7 change_mesh_max_ms=%8 change_sections=%9 mesh_backlog_max=%10 "
                                u"light_jobs=%11 light_job_avg_ms=%12 light_job_max_ms=%13 mesh_jobs=%14 mesh_job_avg_ms=%15 mesh_job_max_ms=%16 "
                                u"tick_late_avg_ms=%17 tick_late_p99_ms=%18 tick_late_max_ms=%19 ticks=%20 ticks_skipped=%21 %22 %23"_s
                                    .arg(averageMs, 0, 'f', 3)
                                    .arg(p99Ms, 0, 'f', 3)
                                    .arg(ticks.averageMs, 0, 'f', 3)
                                    .arg(ticks.worstMs, 0, 'f', 3)
                                    .arg(QcProcessMemory::peakMb(), 0, 'f', 1)
                                    .arg(entities)
                                    .arg(latencyMs, 0, 'f', 3)
                                    .arg(mesh.latencyWorstMs, 0, 'f', 3)
                                    .arg(mesh.latencySamples)
                                    .arg(mesh.worstBacklog)
                                    .arg(mesh.lightJobs)
                                    .arg(lightMs, 0, 'f', 3)
                                    .arg(mesh.lightWorstMs, 0, 'f', 3)
                                    .arg(mesh.meshJobs)
                                    .arg(mesh.meshJobs > 0 ? mesh.meshTotalMs / static_cast<double>(mesh.meshJobs) : 0.0, 0, 'f', 3)
                                    .arg(mesh.meshWorstMs, 0, 'f', 3)
                                    .arg(ticks.lateAverageMs, 0, 'f', 3)
                                    .arg(ticks.lateP99Ms, 0, 'f', 3)
                                    .arg(ticks.lateMaxMs, 0, 'f', 3)
                                    .arg(ticks.ticks)
                                    .arg(ticks.skipped)
                                    .arg(m_frameProfile.summary(), ticks.phasePairs())
                                    + u' ' + entityPairs() + u' ' + clientTickPairs() + u' ' + memoryPairs();
}

QString QcBenchmarkRun::clientTickPairs() const
{
    // How punctually the client session ticked beside the frames (decision E-560).
    const QcTickTiming::Summary ticks = m_parts.session ? m_parts.session->tickTiming().summary() : QcTickTiming::Summary();
    return u"client_tick_late_avg_ms=%1 client_tick_late_p99_ms=%2 client_tick_late_max_ms=%3 client_ticks=%4 client_ticks_missed=%5"_s
        .arg(ticks.lateAverageMs, 0, 'f', 3)
        .arg(ticks.lateP99Ms, 0, 'f', 3)
        .arg(ticks.lateMaxMs, 0, 'f', 3)
        .arg(ticks.ticks)
        .arg(ticks.missed);
}

QString QcBenchmarkRun::memoryPairs() const
{
    // The physical footprint adds GPU memory the process owns but has not mapped; the blocks and
    // block light are the client's copies (the server in the same process keeps its own).
    const QcClientWorld *world = m_parts.session ? m_parts.session->world() : nullptr;
    const QcClientWorld::Memory blocks = world ? world->memory() : QcClientWorld::Memory();
    constexpr double mb = QcProcessMemory::bytesPerMb;
    return u"peak_footprint_mb=%1 client_chunks=%2 client_paletted_sections=%3 client_blocks_mb=%4 client_light_mb=%5"_s
        .arg(QcProcessMemory::peakFootprintMb(), 0, 'f', 1)
        .arg(blocks.chunks)
        .arg(blocks.palettedSections)
        .arg(static_cast<double>(blocks.bytes) / mb, 0, 'f', 1)
        .arg(static_cast<double>(m_parts.meshes->lightBytes()) / mb, 0, 'f', 1);
}

QString QcBenchmarkRun::entityPairs() const
{
    // What the server has at the end beside what the client shows (`entities`), and what the
    // player carries: tells items picked up from items not sent (crowd, decision E-332).
    const QcLocalServerHost::EntityCounts server = m_parts.server ? m_parts.server->entityCounts() : QcLocalServerHost::EntityCounts();
    int carried = 0;
    if (m_parts.session) {
        for (const QcItemStack &stack : m_parts.session->inventory().allSlots()) {
            carried += stack.isEmpty() ? 0 : stack.count;
        }
    }
    return u"server_mobs=%1 server_items=%2 inventory_items=%3 server_block_entities=%4 block_entity_problems=%5 entity_problems=%6"_s
        .arg(server.mobs)
        .arg(server.items)
        .arg(carried)
        .arg(server.blockEntities)
        .arg(server.blockEntityProblems)
        .arg(server.entityProblems);
}

void QcBenchmarkRun::logReport(const QList<qint64> &sorted, double p99Ms) const
{
    qint64 total = 0;
    for (const qint64 ns : sorted) {
        total += ns;
    }

    const double averageFps = static_cast<double>(sorted.size()) * 1e9 / static_cast<double>(total);
    const double worstMs = static_cast<double>(sorted.constLast()) / 1e6;
    // A walk names where it ended, a track's run the track.
    const QcVec3 position = m_parts.session ? m_parts.session->playerMotion().position : QcVec3{};
    const QString place = track().isEmpty() ? u"walked to %1 / %2"_s.arg(position.x, 0, 'f', 0).arg(position.z, 0, 'f', 0) : u"track %1"_s.arg(track());
    const QString report = u"Benchmark: %1 frames in %2 s, average %3 FPS, 99th percentile frame %4 ms (%5 FPS), worst %6 ms, "
                           u"view distance %7, %8, %9 chunks loaded"_s.arg(sorted.size())
                               .arg(seconds())
                               .arg(averageFps, 0, 'f', 1)
                               .arg(p99Ms, 0, 'f', 2)
                               .arg(1000.0 / p99Ms, 0, 'f', 1)
                               .arg(worstMs, 0, 'f', 2)
                               .arg(m_settings.viewDistance())
                               .arg(place)
                               .arg(m_parts.session && m_parts.session->world() ? m_parts.session->world()->chunkCount() : 0);

    qCInfo(lcGame).noquote() << report;
}
