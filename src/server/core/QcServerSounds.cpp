// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/core/QcServerSounds.h"

#include "common/content/registry/QcSoundKeys.h"
#include "server/core/QcServerState.h"
#include "server/tick/QcTickScheduler.h"

#include <algorithm>

QcServerSounds::QcServerSounds(QcServerState &state, const QcTickScheduler &ticks)
    : m_state(state)
    , m_ticks(ticks)
{
}

void QcServerSounds::play(const QString &key, const QcVec3 &position, float volume, float pitch)
{
    if (m_ticks.sprinting()) {
        return;
    }

    const QcSoundDefinition *sound = key.isEmpty() ? nullptr : m_state.content().assets().sound(key);
    if (!sound) {
        return;
    }

    const double range = sound->range * std::max(1.0, static_cast<double>(volume));
    const QcMsg::SoundEvent event{key, position, volume, pitch};

    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing && (client->motion.position - position).length() <= range) {
            client->connection->send(event);
        }
    }
}

void QcServerSounds::playEverywhere(const QString &key, const QcVec3 &source)
{
    if (m_ticks.sprinting() || key.isEmpty() || !m_state.content().assets().sound(key)) {
        return;
    }
    // The role model's global events reach every player of every dimension.
    for (const auto &client : m_state.allClients()) {
        if (client->state != QcServerClient::State::Playing) {
            continue;
        }
        const QcVec3 ears = client->motion.position;
        const QcVec3 towards = (source - ears).normalized();
        client->connection->send(QcMsg::SoundEvent{key, ears + towards * globalDistance, 1.0f, 1.0f});
    }
}

void QcServerSounds::playBlock(const QcBlockDefinition &definition, QcBlockSoundAction action, QcBlockPos pos)
{
    play(QcSoundKeys::blockSound(definition, action), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
}
