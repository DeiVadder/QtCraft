// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "audio/QcAudioEngine.h"

#include "audio/QcAudioLogging.h"
#include "clientcore/sound/QcSoundSpatial.h"
#include "clientcore/sound/QcSoundSynthesizer.h"
#include "common/content/registry/QcSoundKeys.h"

#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

const std::array<QString, 4> &ambienceKeys()
{
    static const std::array<QString, 4> keys = {QString::fromLatin1(QcSoundKeys::ambientWind),
                                                QString::fromLatin1(QcSoundKeys::ambientCave),
                                                QString::fromLatin1(QcSoundKeys::ambientWater),
                                                QString::fromLatin1(QcSoundKeys::ambientRain)};
    return keys;
}

} // namespace

QcAudioEngine::QcAudioEngine(QObject *parent)
    : QObject(parent)
    , m_random(QRandomGenerator::global()->generate())
{
    connect(&m_bankWatcher, &QFutureWatcherBase::finished, this, [this] {
        setBank(m_bankWatcher.result());
        for (const QString &name : bank()->skipped()) {
            qCWarning(lcAudio) << "Sound left out (memory budget):" << name;
        }
        emit bankReady();
    });

    connect(&m_output, &QcAudioOutput::mixerReset, this, &QcAudioEngine::mixerReset);
}

QcAudioEngine::~QcAudioEngine()
{
    // The workers only hold copies of what they need; waiting keeps their results from outliving
    // the watchers.
    m_bankWatcher.waitForFinished();
    m_output.stop();
}

void QcAudioEngine::start(bool enabled)
{
    if (!enabled) {
        qCInfo(lcAudio) << "Audio is switched off";
        return;
    }

    // Without an output device the game plays silently; start() logged why.
    [[maybe_unused]] const bool started = m_output.start();
}

void QcAudioEngine::setContent(std::shared_ptr<const QcContentRegistry> content)
{
    if (content == m_content) {
        return;
    }

    stopWorldSounds();
    m_content = std::move(content);
    buildBank();
}

void QcAudioEngine::buildBank()
{
    setBank(nullptr);
    if (!m_content || !isActive()) {
        return;
    }

    const int rate = m_output.sampleRate();
    m_bankWatcher.setFuture(QtConcurrent::run([content = m_content, rate] {
        return std::make_shared<const QcSoundBank>(QcSoundBank::build(*content, rate));
    }));
}

void QcAudioEngine::mixerReset()
{
    // The new mixer is silent: the voices are gone. Ambience loops start again with the next
    // setAmbience once the bank is ready, music with its next piece.
    m_ambienceVoices = {};
    setBiomeVoice(0);
    setWindVoice(0);
    m_positional.clear();
    m_music.interrupted();
    buildBank();
}

void QcAudioEngine::setVolumes(double master, const QcSoundVolumes &volumes, bool muted)
{
    m_output.withMixer([=](QcAudioMixer &mixer) {
        mixer.setMasterVolume(static_cast<float>(master));
        for (const QcSoundCategory category : QcSoundCategories::all()) {
            mixer.setCategoryVolume(category, static_cast<float>(volumes.volume(category)));
        }
        mixer.setMuted(muted);
    });
}

std::shared_ptr<const QcSampleBuffer> QcAudioEngine::pickVariant(const QcSoundBank::Entry &entry)
{
    if (entry.variants.isEmpty()) {
        return {};
    }

    return entry.variants[m_random.bounded(static_cast<int>(entry.variants.size()))];
}

QcAudioMixer::VoiceId QcAudioEngine::startVoice(const QcSoundBank::Entry &entry, const QcAudioMixer::PlayParameters &parameters)
{
    QcAudioMixer::VoiceId id = 0;
    std::shared_ptr<const QcSampleBuffer> buffer = pickVariant(entry);
    m_output.withMixer([&](QcAudioMixer &mixer) { id = mixer.play(std::move(buffer), parameters); });
    return id;
}

void QcAudioEngine::warnUnknown(const QString &key)
{
    // Bounded, so a server sending ever new names cannot grow it or flood the log.
    constexpr qsizetype maxWarnings = 256;
    if (!m_warned.contains(key) && m_warned.size() < maxWarnings) {
        m_warned.insert(key);
        qCWarning(lcAudio) << "Unknown sound, playing nothing:" << key;
    }
}

void QcAudioEngine::play(const QcSoundCue &cue, const QcSoundSpatial::Listener &listener)
{
    if (!isActive() || !bank()) {
        return;
    }

    const QcSoundBank::Entry *entry = bank()->find(cue.key);
    if (!entry) {
        warnUnknown(cue.key);
        return;
    }

    const QcSoundDefinition &sound = entry->definition;
    QcSoundSpatial::Source source = QcSoundSpatial::source(sound, cue);
    // Kept in the source, so that the voice stays at its loudness while the listener moves.
    source.volume *= static_cast<float>(1.0 - sound.volumeVariation * m_random.generateDouble());
    const QcSoundSpatial::Placement placement = QcSoundSpatial::hear(source, listener);
    if (placement.gain < audibleGain) {
        return;
    }

    const double pitch = cue.pitch * (1.0 + sound.pitchVariation * (2.0 * m_random.generateDouble() - 1.0));
    std::shared_ptr<const QcSampleBuffer> buffer = pickVariant(*entry);
    m_output.withMixer([&](QcAudioMixer &mixer) {
        m_positional.start(mixer, std::move(buffer), cue.key, source, {placement.gain, placement.pan, pitch, entry->category, false});
    });
}

void QcAudioEngine::moveListener(const QcSoundSpatial::Listener &listener)
{
    m_listener = listener;
    if (!isActive()) {
        return;
    }

    m_output.withMixer([&](QcAudioMixer &mixer) { m_positional.update(mixer, listener); });
}

void QcAudioEngine::playUi(const QString &key)
{
    if (!isActive() || !bank()) {
        return;
    }

    const QcSoundBank::Entry *entry = bank()->find(key);
    if (!entry) {
        warnUnknown(key);
        return;
    }

    const double pitch = 1.0 + entry->definition.pitchVariation * (2.0 * m_random.generateDouble() - 1.0);
    startVoice(*entry, {static_cast<float>(entry->definition.volume), 0.0f, pitch, entry->category, false});
}

void QcAudioEngine::setAmbience(QcAmbience::Levels levels)
{
    m_ambience = levels;
    if (!isActive() || !bank()) {
        return;
    }

    // The biome's loop takes the place of wind and cave (the nether has neither, decision E-1122).
    const float open = 1.0f - std::clamp(biomeLevel(), 0.0f, 1.0f);
    const std::array<float, 4> values = {levels.wind * open, levels.cave * open, levels.water, levels.rain};
    for (std::size_t i = 0; i < values.size(); ++i) {
        const QcSoundBank::Entry *entry = bank()->find(ambienceKeys()[i]);
        if (!entry) {
            continue;
        }

        const float gain = values[i] * static_cast<float>(entry->definition.volume);
        QcAudioMixer::VoiceId &voice = m_ambienceVoices[i];
        if (voice == 0) {
            // Levels fade in from zero, so the loop starts quietly.
            if (gain >= audibleGain) {
                voice = startVoice(*entry, {gain, 0.0f, 1.0, entry->category, true});
            }
        } else {
            m_output.withMixer([voice, gain](QcAudioMixer &mixer) { mixer.setGain(voice, gain); });
        }
    }
}

void QcAudioEngine::setBiomeAmbience(const QString &key, float level)
{
    setBiomeLevel(key.isEmpty() ? 0.0f : level);
    if (key != biomeLoop()) {
        const QcAudioMixer::VoiceId old = biomeVoice();
        setBiomeVoice(0);
        m_output.withMixer([old](QcAudioMixer &mixer) { mixer.stop(old); });
        setBiomeLoop(key);
    }
    if (!isActive() || !bank() || key.isEmpty()) {
        return;
    }

    setBiomeVoice(loopAt(key, level, biomeVoice()));
}

void QcAudioEngine::setGlideWind(float level)
{
    if (!isActive() || !bank()) {
        return;
    }
    setWindVoice(loopAt(QString::fromLatin1(QcMotionSounds::windKey), level, windVoice()));
}

QcAudioMixer::VoiceId QcAudioEngine::loopAt(const QString &key, float level, QcAudioMixer::VoiceId voice)
{
    const QcSoundBank::Entry *entry = bank()->find(key);
    if (!entry) {
        warnUnknown(key);
        return voice;
    }
    const float gain = level * static_cast<float>(entry->definition.volume);
    if (voice == 0) {
        // Levels fade in from zero, so the loop starts quietly.
        return gain >= audibleGain ? startVoice(*entry, {gain, 0.0f, 1.0, entry->category, true}) : 0;
    }
    m_output.withMixer([voice, gain](QcAudioMixer &mixer) { mixer.setGain(voice, gain); });
    return voice;
}

void QcAudioEngine::stopWorldSounds()
{
    // The music plays on: the director fades it when the place's family changes (decision E-1137).
    const QcAudioMixer::VoiceId music = m_music.voice();
    m_output.withMixer([music](QcAudioMixer &mixer) { mixer.stopAllExcept(music); });
    m_ambienceVoices = {};
    m_ambience = {};
    setBiomeVoice(0);
    setBiomeLoop({});
    setBiomeLevel(0.0f);
    setWindVoice(0);
    m_positional.clear();
}
