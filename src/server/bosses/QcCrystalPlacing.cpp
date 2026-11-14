// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcCrystalPlacing.h"

#include "common/core/QcAabb.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcServerInventory.h"

#include <algorithm>

QcCrystalPlacing::QcCrystalPlacing(QcServerState &state, QcServerInventory &inventory)
    : m_state(state)
    , m_inventory(inventory)
{
}

bool QcCrystalPlacing::place(QcServerClient &client, const QcMsg::UseItem &message)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    if (held == nullptr || held->placesCreature.isEmpty()) {
        return false;
    }
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> clicked = m_state.world().blockAt(message.target);
    const std::optional<QcCreatureKindId> kind = content.mobKind(held->placesCreature);
    const bool onIt = clicked && content.isValidBlock(*clicked) && held->placesOn.contains(content.block(*clicked).name);
    const QcBlockPos feet = message.target.offset(0, 1, 0);
    if (client.dead || !kind || !onIt || !QcLineOfSight::isWithinReach(client, message.target) || !isFree(feet)) {
        m_inventory.send(client);
        return true;
    }

    m_state.entities().creatures().spawn(*kind, {feet.x + 0.5, static_cast<double>(feet.y), feet.z + 0.5}, m_state.entities().newId());
    if (!client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
    }
    m_inventory.send(client);
    if (!m_state.current().definition().boss.isEmpty()) {
        m_state.current().fight().askRevival();
    }
    return true;
}

bool QcCrystalPlacing::isFree(QcBlockPos feet) const
{
    if (m_state.world().blockAt(feet) != qcAirBlockId) {
        return false;
    }
    // The role model's box of one by two by one blocks over the clicked block.
    const QcAabb room{{static_cast<double>(feet.x), static_cast<double>(feet.y), static_cast<double>(feet.z)}, {feet.x + 1.0, feet.y + 2.0, feet.z + 1.0}};
    const auto &kinds = m_state.content().mobs();
    const bool creature = std::ranges::any_of(m_state.entities().creatures().mobs(), [&](const QcCreature &mob) {
        const QcMobDefinition &kind = kinds[mob.type];
        const QcVec3 &at = mob.motion.position;
        const QcAabb body{{at.x - kind.width / 2.0, at.y, at.z - kind.width / 2.0}, {at.x + kind.width / 2.0, at.y + kind.height, at.z + kind.width / 2.0}};
        return body.intersects(room);
    });
    const bool player = std::ranges::any_of(m_state.current().clients(), [&room](const QcServerClient *other) {
        const QcVec3 &at = other->motion.position;
        constexpr double half = QcPhysics::playerWidth / 2.0;
        const QcAabb body{{at.x - half, at.y, at.z - half}, {at.x + half, at.y + QcPhysics::playerHeight, at.z + half}};
        return other->hasBody() && body.intersects(room);
    });
    return !creature && !player;
}
