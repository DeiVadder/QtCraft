// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcServerGliding.h"

#include "common/enchanting/QcArmourEnchanting.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/physics/QcGlideFlight.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/gameplay/QcToolWear.h"

#include <QString>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

[[nodiscard]] double horizontal(const QcVec3 &v)
{
    return std::hypot(v.x, v.z);
}

} // namespace

QcServerGliding::QcServerGliding(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcPlayerHealth &health)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
    , m_health(health)
{
}

quint8 QcServerGliding::fireRocket(QcServerClient &client, quint8 flight)
{
    const QcItemStack &held = client.inventory.selectedStack();
    const QcContentRegistry &content = m_state.content();
    if (flight == 0 || !client.motion.gliding || held.isEmpty() || !content.isValidItem(held.item)) {
        return 0;
    }
    // The rocket in the hand decides how long it pushes, not the client's word.
    const int own = content.item(held.item).rocketFlight;
    if (own <= 0) {
        return 0;
    }

    if (!client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
        m_inventory.send(client);
    }
    m_sounds.play(u"qtcraft:entity.firework_rocket.launch"_s, client.motion.position);
    return static_cast<quint8>(own);
}

void QcServerGliding::afterStep(QcServerClient &client, const Before &before, const QcPhysics::MoveResult &move)
{
    // Hitting a wall at speed in a glide step hurts (the role model's kinetic damage, decision
    // E-1343): armour points do not count, Protection does.
    if (move.glided && (move.blockedX || move.blockedZ)) {
        const double damage = QcGlideFlight::wallDamage(horizontal(before.velocity), horizontal(client.motion.velocity));
        if (damage > 0.0) {
            const int protection = QcArmourEnchanting::protectionPoints(m_state.content(), client.equipment, QcArmourEnchanting::Cause::General);
            m_health.damage(client, QcEnchanting::reducedDamage(damage, protection), {}, QcPlayerHealth::DamageKind::Kinetic);
        }
    }

    if (!client.motion.gliding) {
        client.glideTicks = 0;
        return;
    }
    ++client.glideTicks;
    if (client.glideTicks % QcGlideFlight::wearTicks == 0) {
        wearWings(client);
    }
    // A glide that sinks slowly gathers no fall: it counts again from one block above the body,
    // as the role model's fall distance of 1 (decision E-1343).
    if (client.motion.velocity.y > -QcGlideFlight::softSink) {
        client.fallPeak = client.motion.position.y + 1.0;
    }
}

void QcServerGliding::wearWings(QcServerClient &client)
{
    if (client.rules().infiniteItems) {
        return;
    }
    QcEquipment worn = client.equipment;
    QcItemStack &wings = worn.at(QcEquipmentSlot::Chest);
    const QcContentRegistry &content = m_state.content();
    if (!QcGlideFlight::usableWings(content, wings) || QcToolWear::toolKeeps(m_state, wings)) {
        return;
    }
    // They stop at their last point instead of breaking; the anvil mends them.
    wings.damage = content.item(wings.item).keptDamage(wings.damage + 1);
    m_inventory.equipmentWorn(client, worn, false);
}
