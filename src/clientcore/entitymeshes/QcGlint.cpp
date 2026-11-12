// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcGlint.h"

#include "common/physics/QcPhysics.h"

#include <cmath>

namespace QcGlint {

float seconds(double ticks)
{
    if (!std::isfinite(ticks) || ticks <= 0.0) {
        return 0.0f;
    }
    return static_cast<float>(std::fmod(ticks / QcPhysics::tickRate, periodSeconds));
}

} // namespace QcGlint
