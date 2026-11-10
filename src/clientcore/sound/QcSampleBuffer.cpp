// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/sound/QcSampleBuffer.h"

#include "clientcore/debug/QcClientLogging.h"

#include <algorithm>
#include <cmath>

QcSampleBuffer QcSampleBuffer::quantised(std::span<const float> levels, int sampleRate, bool loop)
{
    QcSampleBuffer buffer;
    buffer.sampleRate = sampleRate;
    buffer.loop = loop;
    buffer.samples.reserve(levels.size());
    qsizetype notFinite = 0;
    for (const float level : levels) {
        if (!std::isfinite(level)) {
            ++notFinite;
            buffer.samples.push_back(0);
            continue;
        }
        buffer.samples.push_back(static_cast<qint16>(std::lround(std::clamp(level, -1.0f, 1.0f) * fullScale)));
    }

    if (notFinite > 0) {
        qCWarning(lcSound) << "Stored" << notFinite << "of" << levels.size() << "levels that were not finite as silence";
    }
    return buffer;
}

std::vector<float> QcSampleBuffer::levels() const
{
    std::vector<float> result;
    result.reserve(samples.size());
    for (std::size_t i = 0; i < samples.size(); ++i) {
        result.push_back(level(i));
    }
    return result;
}
