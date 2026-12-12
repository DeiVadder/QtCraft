// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/sound/QcMotionSounds.h"

#include "clientcore/session/QcClientEntity.h"
#include "common/content/mobs/QcMobJoint.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcEntityMotion.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcEntityMessages.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace {

// The swing of the wings (QcJointPose::anglesOf without a phase) at the client tick `tick`.
double swingAt(quint64 tick)
{
    const double seconds = static_cast<double>(tick) * QcPhysics::tickDuration;
    return std::sin(2.0 * std::numbers::pi * seconds / QcMobJoint::beatSeconds);
}

} // namespace

bool QcMotionSounds::beats(quint64 tick)
{
    return tick > 0 && swingAt(tick - 1) < flapLevel && swingAt(tick) >= flapLevel;
}

float QcMotionSounds::windAt(double speed, int glidingTicks)
{
    if (glidingTicks < windDelayTicks) {
        return 0.0f;
    }
    // The role model: the square of the speed over the square of its full speed, faded in.
    const double level = std::clamp(speed * speed / (fullWindSpeed * fullWindSpeed), 0.0, 1.0);
    const double ramp = std::min(1.0, static_cast<double>(glidingTicks - windDelayTicks) / windRampTicks);
    return static_cast<float>(level * ramp);
}

QList<QcSoundCue> QcMotionSounds::update(const QcEntityMotion &player, const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content,
                                         quint64 tick)
{
    QList<QcSoundCue> cues;
    if (beats(tick)) {
        for (const QcClientEntity &entity : entities) {
            const QcMobDefinition *kind = entity.creature(content);
            const bool flies = kind && !kind->flapSound.isEmpty() && entity.deathTicks < 0 && QcMsg::perchedAt(entity.pitch) < perchedShare;
            if (flies) {
                cues.append({kind->flapSound, entity.position + QcVec3{0.0, kind->height * 0.5, 0.0}, 1.0f, 1.0f, QcSoundCue::Origin::Local, tick});
            }
        }
    }

    // The role model's rocket bursts as its flight ends.
    if (std::exchange(m_boost, player.boostTicks) > 0 && player.boostTicks == 0) {
        cues.append({QString::fromLatin1(blastKey), player.position, 1.0f, 1.0f, QcSoundCue::Origin::Local, tick});
    }

    setGlidingTicks(player.gliding ? glidingTicks() + 1 : 0);
    setWind(windAt(player.velocity.length(), glidingTicks()));
    return cues;
}
