// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/sound/QcSampleBuffer.h"
#include "common/content/registry/QcSoundDefinition.h"

#include <QList>
#include <QString>

#include <atomic>
#include <vector>

/*! \brief Renders sound definitions into PCM.

    Deterministic: the same definition, variant and sample rate always give the same samples.
    Every rendering is normalised to \c {peak}, so it never clips; the layers' gains only weigh
    them against each other and the definition's volume is applied at play time. */
class QcSoundSynthesizer
{
public:
    /*! Sample rate the sounds are rendered at unless asked otherwise. */
    static constexpr int defaultSampleRate = 44100;
    /*! Level every rendering is normalised to. */
    static constexpr float peak = 0.9f;
    /*! Loops are blended over this share of their length (at most maxLoopBlendSeconds) to hide
        the seam. \qcshared */
    static constexpr double loopBlendShare = 0.25;
    static constexpr double maxLoopBlendSeconds = 0.3;
    /*! Non-looping layers fade out over their last few milliseconds so they end without a click. */
    static constexpr double endFadeSeconds = 0.003;

    /*! Returns the seed of \a variant, from the sound's \a name, so that renaming a sound
        changes its noise. */
    static quint32 seedOf(const QString &name, int variant);
    /*! Returns the variant \a variant of \a sound at \a sampleRate. */
    static QcSampleBuffer render(const QcSoundDefinition &sound, int variant, int sampleRate = defaultSampleRate);
    /*! Returns arbitrary \a layers rendered with the noise of \a seed, as a loop when \a loop,
        at \a sampleRate (music is many notes); only the values' finiteness is required. */
    static QcSampleBuffer renderLayers(const QList<QcSoundLayer> &layers, quint32 seed, bool loop,
                                       int sampleRate = defaultSampleRate);
    /*! Returns the levels renderLayers() stores, in float: \a layers mixed with the noise of
        \a seed at \a sampleRate, blended into a loop when \a loop and normalised to \c {peak}:
        every level is finite and within [-peak, peak]; empty without layers or sample rate. */
    [[nodiscard]] static std::vector<float> layerLevels(const QList<QcSoundLayer> &layers, quint32 seed, bool loop, int sampleRate);
    /*! Returns \a layers mixed with the noise of \a seed at \a sampleRate, not normalised: the
        building block of renderLayers() for music that is processed further (reverb). The mix is
        \a seconds long (layers cut off there), or as long as the layers when \a seconds is 0, so
        a caller can mix straight into the final length. When \a stop is set (checked before each
        layer), mixing stops and the result is empty. */
    [[nodiscard]] static std::vector<float> mixLayers(const QList<QcSoundLayer> &layers, quint32 seed, int sampleRate, double seconds,
                                                      const std::atomic<bool> *stop = nullptr);
    /*! Returns \a samples scaled so that the loudest is \c {peak}; samples that are not finite
        become 0. */
    [[nodiscard]] static std::vector<float> normalised(std::vector<float> samples);
};
