// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "audio/QcAudioOutput.h"
#include "audio/QcMusicPlayer.h"
#include "clientcore/sound/QcAmbience.h"
#include "clientcore/sound/QcAudioMixer.h"
#include "clientcore/sound/QcMotionSounds.h"
#include "clientcore/sound/QcPositionalVoices.h"
#include "clientcore/sound/QcSoundBank.h"
#include "clientcore/sound/QcSoundCue.h"
#include "clientcore/sound/QcSoundSpatial.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcAtmosphere.h"

#include <QFutureWatcher>
#include <QObject>
#include <QRandomGenerator>
#include <QSet>

#include <array>
#include <memory>
#include <utility>

/*! \brief Everything the graphical client hears: sound cues placed around the listener, UI sounds,
    the four ambience loops and the background music.

    Lives in the GUI thread; rendering the sound bank and music pieces happens on worker threads, so
    no frame ever waits for synthesis. */
class QcAudioEngine : public QObject
{
    Q_OBJECT

public:
    /*! Quieter voices are not worth a mixer voice. */
    static constexpr float audibleGain = 0.002f;

    /*! A silent engine, child of \a parent; start() opens the output. */
    explicit QcAudioEngine(QObject *parent = nullptr);
    ~QcAudioEngine() override;
    Q_DISABLE_COPY_MOVE(QcAudioEngine)

    /*! Opens the output device; with \a enabled false no device is touched and the game is
        silent. */
    void start(bool enabled);
    /*! Returns whether an output device plays. */
    bool isActive() const { return m_output.isActive(); }
    /*! Returns the output (device, mixer). */
    QcAudioOutput &output() { return m_output; }

    /*! Renders the sounds of \a content in the background; until that is done cues are skipped. */
    void setContent(std::shared_ptr<const QcContentRegistry> content);
    /*! Returns the content of the sounds, null before setContent(). */
    const QcContentRegistry *content() const { return m_content.get(); }
    /*! Returns whether the sound bank of the content is rendered (bankReady()). */
    bool isBankReady() const { return bank() != nullptr; }
    /*! Sets the volumes, each from 0 to 1: \a master over all and \a volumes of the sound
        categories (decision E-1150); \a muted silences everything. */
    void setVolumes(double master, const QcSoundVolumes &volumes, bool muted);

    /*! Plays \a cue as \a listener hears it; its voice follows the listener until it ends
        (moveListener). */
    void play(const QcSoundCue &cue, const QcSoundSpatial::Listener &listener);
    /*! Places the playing positional voices anew for where \a listener is now (every tick). */
    void moveListener(const QcSoundSpatial::Listener &listener);
    /*! Returns where moveListener() placed the listener last (also while the output is
        inactive). */
    const QcSoundSpatial::Listener &listener() const { return m_listener; }
    /*! Plays the sound \a key without a position (menu clicks). */
    void playUi(const QString &key);
    /*! Sets the \a levels of the ambience loops; a loop starts with its first audible level. The
        biome's loop (setBiomeAmbience) takes the place of wind and cave by its level. */
    void setAmbience(QcAmbience::Levels levels);
    /*! Plays the ambience loop \a key of the biome the listener stands in at \a level (0..1;
        decision E-1122); another key stops the old loop. An empty key plays none. */
    void setBiomeAmbience(const QString &key, float level);
    /*! Plays the wind of a fast glide (QcMotionSounds::windKey, decision E-1395) at \a level
        (0..1); it starts with its first audible level and stays quiet below it. */
    void setGlideWind(float level);
    /*! The composed pieces from the next one on follow \a style (a biome's music, decision
        E-1123); none: the place's own style (E-1156). */
    void setMusicStyle(const std::optional<QcMusicStyle> &style) { m_music.setStyle(style); }
    /*! Background music plays while \a enabled (in the menus and in a world), with pauses
        between pieces (QcMusicDirector, decision E-1137). */
    void setMusicEnabled(bool enabled) { m_music.setEnabled(enabled); }
    /*! Returns the background music (its director: tracks, source, where the player is). */
    QcMusicPlayer &music() { return m_music; }
    /*! Stops ambience, music and effects (leaving a world). */
    void stopWorldSounds();

signals:
    /*! The sound bank of the content is rendered; cues play from now on. */
    void bankReady();

private:
    void buildBank();
    // The output runs a fresh mixer at a new rate: rebuilds what was rendered for the old one.
    void mixerReset();
    std::shared_ptr<const QcSampleBuffer> pickVariant(const QcSoundBank::Entry &entry);
    QcAudioMixer::VoiceId startVoice(const QcSoundBank::Entry &entry, const QcAudioMixer::PlayParameters &parameters);
    // The looped sound `key` at `level` on `voice` (0: none yet): starts it at its first audible
    // level, else sets its gain; returns its voice.
    [[nodiscard]] QcAudioMixer::VoiceId loopAt(const QString &key, float level, QcAudioMixer::VoiceId voice);
    // The looped sound of `entry` at `level` on `voice`, as loopAt.
    [[nodiscard]] QcAudioMixer::VoiceId loopEntry(const QcSoundBank::Entry &entry, float level, QcAudioMixer::VoiceId voice);
    void warnUnknown(const QString &key);
    // The sound bank built for the content, null until it is ready.
    const std::shared_ptr<const QcSoundBank> &bank() const { return m_bank; }
    void setBank(std::shared_ptr<const QcSoundBank> bank) { m_bank = std::move(bank); }

    QcAudioOutput m_output;
    std::shared_ptr<const QcContentRegistry> m_content;
    std::shared_ptr<const QcSoundBank> m_bank;
    QFutureWatcher<std::shared_ptr<const QcSoundBank>> m_bankWatcher;
    QcMusicPlayer m_music{m_output};
    std::array<QcAudioMixer::VoiceId, 4> m_ambienceVoices{};
    QcAmbience::Levels m_ambience;
    // The biome's ambience loop (decision E-1122): its key, level and voice (0: none).
    const QString &biomeLoop() const { return m_biomeLoop; }
    void setBiomeLoop(const QString &key) { m_biomeLoop = key; }
    float biomeLevel() const { return m_biomeLevel; }
    void setBiomeLevel(float level) { m_biomeLevel = level; }
    QcAudioMixer::VoiceId biomeVoice() const { return m_biomeVoice; }
    void setBiomeVoice(QcAudioMixer::VoiceId voice) { m_biomeVoice = voice; }
    QString m_biomeLoop;
    float m_biomeLevel = 0.0f;
    QcAudioMixer::VoiceId m_biomeVoice = 0;
    // The glide wind's voice (decision E-1395), 0 for none.
    QcAudioMixer::VoiceId windVoice() const { return m_windVoice; }
    void setWindVoice(QcAudioMixer::VoiceId voice) { m_windVoice = voice; }
    QcAudioMixer::VoiceId m_windVoice = 0;
    QcPositionalVoices m_positional;
    QcSoundSpatial::Listener m_listener;
    QRandomGenerator m_random;
    QSet<QString> m_warned;
};
