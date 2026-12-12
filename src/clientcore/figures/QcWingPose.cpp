// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/figures/QcWingPose.h"

#include "clientcore/figures/QcEntityPose.h"

#include <QtMath>

#include <algorithm>
#include <cmath>

namespace QcWingPose {

double spreadOf(double pitch)
{
    if (pitch >= 0.0) {
        return 1.0;
    }
    const double down = std::sin(qDegreesToRadians(std::min(90.0, -pitch)));
    return 1.0 - std::pow(down, 1.5);
}

QcAnimator::BoneRotation of(const QcEntityPose &pose)
{
    const bool crouching = pose.sneaking && pose.onGround && !pose.glide;
    const double back = crouching ? crouchBack : restBack;
    const double out = crouching ? crouchOut : restOut;
    if (!pose.glide) {
        return {-back, out, 0.0};
    }

    const double share = std::clamp(pose.glide->amount, 0.0, 1.0) * spreadOf(pose.glide->pitch);
    return {-(back + (spreadBack - back) * share), out + (spreadOut - out) * share, 0.0};
}

} // namespace QcWingPose
