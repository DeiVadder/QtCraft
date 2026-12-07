// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcVec3.h"

#include <QString>

class QcServerState;
class QcTickScheduler;

/*! \brief Sends sound events to the clients that can hear them. */
class QcServerSounds
{
public:
    QcServerSounds(QcServerState &state, const QcTickScheduler &ticks);

    /*! Sends the sound \a key at \a position with \a volume and \a pitch to every playing client
        within the sound's range (its definition's range, longer for louder events). Unknown sounds
        are not sent, nor any sound during a sprint: it skips game time, its sounds would only be a
        burst of noise (decision E-249). */
    void play(const QString &key, const QcVec3 &position, float volume = 1.0f, float pitch = 1.0f);
    /*! Sends the sound \a key to every playing client of every dimension, wherever he is,
        globalDistance metres from him towards \a source (the role model's global events: the
        shade dragon's death, decision E-1262); like play() not during a sprint. */
    void playEverywhere(const QString &key, const QcVec3 &source);
    /*! How far from a client a sound of playEverywhere() sounds. */
    static constexpr double globalDistance = 2.0;
    /*! Plays the sound of \a action of the block \a definition at the middle of \a pos. */
    void playBlock(const QcBlockDefinition &definition, QcBlockSoundAction action, QcBlockPos pos);

private:
    QcServerState &m_state;
    const QcTickScheduler &m_ticks;
};
