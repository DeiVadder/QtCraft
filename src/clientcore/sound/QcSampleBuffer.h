// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QtGlobal>

#include <span>
#include <type_traits>
#include <vector>

/*! \brief Mono PCM audio, 16 bit (decision E-1190).

    Immutable once rendered; shared between the mixer's voices. Rendering works in float and
    stores the result with quantised(): half the memory of floats, the quantisation noise lies
    about 96 dB below full scale. */
struct QcSampleBuffer
{
    /*! The stored value of the level 1.0; -1.0 is stored as its negative. */
    static constexpr float fullScale = 32767.0f;
    /*! The level of one stored step, 1 / fullScale. */
    static constexpr float step = 1.0f / fullScale;

    /*! The samples, -fullScale to fullScale for the levels -1 to 1. */
    std::vector<qint16> samples;
    /*! Samples per second. */
    int sampleRate = 44100;
    /*! Looping buffers end where they begin, so playing them back to back has no seam. */
    bool loop = false;

    /*! Returns a buffer holding \a levels (clamped to [-1, 1]) at \a sampleRate, looping when
        \a loop. Levels that are not finite become 0; their count is logged once per call. */
    [[nodiscard]] static QcSampleBuffer quantised(std::span<const float> levels, int sampleRate, bool loop = false);

    /*! Returns the level of sample \a index, in [-1, 1]. */
    [[nodiscard]] float level(std::size_t index) const { return static_cast<float>(samples[index]) * step; }
    /*! Returns the levels of all samples, in [-1, 1]. */
    [[nodiscard]] std::vector<float> levels() const;
    /*! Returns the length in seconds; 0 without a sample rate. */
    double seconds() const { return sampleRate > 0 ? static_cast<double>(samples.size()) / sampleRate : 0.0; }
};

// The sound bank's budget (QcSoundBank::maxBytes) counts 16-bit samples.
static_assert(std::is_same_v<decltype(QcSampleBuffer::samples)::value_type, qint16>);
