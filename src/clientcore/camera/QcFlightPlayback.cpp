// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/camera/QcFlightPlayback.h"

#include "clientcore/camera/QcFlightCamera.h"
#include "clientcore/figures/QcGlidePose.h"
#include "common/physics/QcPhysics.h"

#include <algorithm>
#include <cmath>
#include <utility>

void QcFlightPlayback::start(QcFlightPath path, quint64 tick, std::optional<double> holdSeconds)
{
    if (holdSeconds) {
        holdSeconds = std::clamp(*holdSeconds, 0.0, path.duration());
    }
    setPath(std::move(path));
    setAnchor({.seconds = 0.0, .tick = tick});
    setHoldSeconds(holdSeconds);
}

void QcFlightPlayback::stop()
{
    setPath(std::nullopt);
    setHoldSeconds(std::nullopt);
}

bool QcFlightPlayback::resync(double seconds, quint64 tick)
{
    if (!path() || holdSeconds() || std::abs(secondsAt(tick, 0.0) - seconds) <= resyncTolerance) {
        return false;
    }
    setAnchor({.seconds = std::clamp(seconds, 0.0, path()->duration()), .tick = tick});
    return true;
}

double QcFlightPlayback::secondsAt(quint64 tick, double alpha) const
{
    if (!path()) {
        return 0.0;
    }
    if (holdSeconds()) {
        return *holdSeconds();
    }
    const double ticks = static_cast<double>(tick - std::min(tick, anchor().tick)) + std::clamp(alpha, 0.0, 1.0);
    return std::min(anchor().seconds + ticks * QcPhysics::tickDuration, path()->duration());
}

double QcFlightPlayback::progress(quint64 tick, double alpha) const
{
    const double duration = path() ? path()->duration() : 0.0;
    return duration > 0.0 ? secondsAt(tick, alpha) / duration : 0.0;
}

std::optional<QcFlightPlayback::View> QcFlightPlayback::viewAt(quint64 tick, double alpha, QcCameraMode mode) const
{
    if (!path()) {
        return std::nullopt;
    }
    View shown = view(*path(), secondsAt(tick, alpha), mode);
    shown.held = holdSeconds().has_value();
    shown.finished = !shown.held && shown.sample.seconds >= path()->duration();
    return shown;
}

QcFlightPlayback::View QcFlightPlayback::view(const QcFlightPath &path, double seconds, QcCameraMode mode)
{
    View shown;
    shown.sample = path.at(seconds);
    shown.feet = shown.sample.eye - QcVec3{0.0, QcPhysics::eyeHeight(false), 0.0};
    // The figure lies along its motion with the middle of its body on the track's eye, so the
    // camera looks at its middle (decision E-1297).
    shown.heading = QcGlidePose::heading(shown.sample.velocity, shown.sample.look.yaw);
    shown.glide = QcGlidePose::fromMotion(shown.sample.velocity, turnRate(path, seconds), QcPhysics::eyeHeight(false));
    shown.camera = QcFlightCamera::place(shown.sample, mode);
    shown.finished = shown.sample.seconds >= path.duration();
    return shown;
}

double QcFlightPlayback::turnRate(const QcFlightPath &path, double seconds)
{
    const QcFlightSample before = path.at(std::max(0.0, seconds - turnSpan));
    const QcFlightSample after = path.at(std::min(path.duration(), seconds + turnSpan));
    const double span = after.seconds - before.seconds;
    if (span <= 0.0) {
        return 0.0;
    }
    const double from = QcGlidePose::heading(before.velocity, before.look.yaw);
    const double to = QcGlidePose::heading(after.velocity, after.look.yaw);
    // The shorter way round: a turn through north is not a turn the long way back.
    const double turn = std::remainder(to - from, 360.0);
    return turn / span;
}

QcEntityPose QcFlightPlayback::figurePose(QcEntityPose pose, const View &view)
{
    pose.speed = 0.0;
    pose.onGround = false;
    pose.flying = true;
    pose.sneaking = false;
    pose.sprinting = false;
    pose.headPitch = static_cast<float>(view.sample.look.pitch);
    pose.headYaw = 0.0f;
    pose.glide = view.glide;
    return pose;
}
