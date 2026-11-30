// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcFreezing.h"

#include "common/gameplay/QcFrost.h"
#include "common/physics/QcPhysics.h"
#include "common/physics/QcSinking.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerCombat.h"

#include <cstdlib>

namespace {

// Returns whether a body with its feet at `feet` of `width` and `height` is in a block of `world`
// that freezes.
bool freezesAt(const QcBlockAccess &world, const QcVec3 &feet, double width, double height)
{
    const std::optional<QcSinkingDefinition> sinking = QcSinking::inside(world, QcPhysics::boxAt(feet, width, height));
    return sinking && sinking->freezes;
}

} // namespace

QcFreezing::QcFreezing(QcServerState &state, QcServerSounds &sounds, QcPlayerHealth &health)
    : m_state(state)
    , m_sounds(sounds)
    , m_health(health)
{
}

void QcFreezing::tick()
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing) {
            tickPlayer(*client);
        }
    }
    tickCreatures();
}

bool QcFreezing::differs(QcMsg::PlayerFrost sent, QcMsg::PlayerFrost now)
{
    if (sent.fullFrost != now.fullFrost) {
        return true;
    }
    const bool edge = now.frost == 0 || now.frost >= now.fullFrost;
    return std::abs(sent.frost - now.frost) >= sendStep || (edge && sent.frost != now.frost);
}

bool QcFreezing::warded(const QcServerClient &client) const
{
    const QLatin1StringView tag(QcFrost::wardTag);
    for (const QcItemStack &stack : client.equipment.stacks) {
        if (!stack.isEmpty() && m_state.content().isValidItem(stack.item) && m_state.content().item(stack.item).tags.contains(tag)) {
            return true;
        }
    }
    return false;
}

void QcFreezing::tickPlayer(QcServerClient &client)
{
    // A spectator, a creative player and the dead thaw; leather keeps the frost away.
    const bool exposed = client.hasBody() && !client.rules().invulnerable && !warded(client);
    const bool freezing = exposed && freezesAt(m_state.world(), client.motion.position, QcPhysics::playerWidth, QcPhysics::playerHeight);
    if (client.frost.tick(freezing)) {
        m_health.damage(client, playerDamage, {}, QcPlayerHealth::DamageKind::Freezing);
    }
    sendFrost(client);
}

void QcFreezing::sendFrost(QcServerClient &client)
{
    const QcMsg::PlayerFrost now{client.frost.ticks(), QcFrost::fullTicks};
    if (client.sentFrost ? !differs(*client.sentFrost, now) : now.frost == 0) {
        return;
    }
    client.sentFrost = now;
    client.connection->send(now);
}

void QcFreezing::tickCreatures()
{
    QList<std::pair<quint32, double>> frozen;
    for (QcCreature &mob : m_state.entities().creatures().editableMobs()) {
        const QcMobDefinition &definition = m_state.content().mobs()[mob.type];
        const bool freezing = !mob.dormant && definition.frostDamage > 0.0
                              && freezesAt(m_state.world(), mob.motion.position, definition.width, definition.height);
        if (mob.frost.tick(freezing)) {
            frozen.append({mob.id, definition.frostDamage});
        }
    }

    // Hurting may remove a creature, so the damage is dealt after the walk over them.
    for (const auto &[id, damage] : std::as_const(frozen)) {
        QcServerCombat::woundCreature(m_state, m_sounds, id, damage);
    }
}
