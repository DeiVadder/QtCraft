// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcCloudBottling.h"

#include "common/content/registry/QcSoundKeys.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerInventory.h"

QcCloudBottling::QcCloudBottling(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
{
}

bool QcCloudBottling::fill(QcServerClient &client)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    const std::optional<QcAabb> box = held && held->bottles && client.hasBody() ? m_state.entities().boxOf(client) : std::nullopt;
    if (!box) {
        return false;
    }
    const QcVec3 grow{QcLingerDefinition::bottleReach, QcLingerDefinition::bottleReach, QcLingerDefinition::bottleReach};
    QcProjectile *cloud = cloudIn({box->min - grow, box->max + grow});
    const QcProjectileDefinition *definition = cloud ? m_state.content().projectile(cloud->type) : nullptr;
    if (!definition || !definition->linger) {
        return false;
    }

    cloud->shrunk += QcLingerDefinition::bottleShrink;
    m_sounds.play(QString::fromLatin1(QcSoundKeys::bucketFill), cloud->motion.position);
    m_inventory.exchangeHeld(client, definition->linger->bottle);
    m_inventory.send(client);
    return true;
}

QcProjectile *QcCloudBottling::cloudIn(const QcAabb &reach)
{
    for (QcProjectile &cloud : m_state.entities().projectiles().editableAll()) {
        const QcProjectileDefinition *definition = cloud.dormant ? nullptr : m_state.content().projectile(cloud.type);
        const QcLingerDefinition *linger = definition && definition->linger ? &*definition->linger : nullptr;
        if (!linger || linger->bottle.isEmpty() || !m_state.content().itemId(linger->bottle)) {
            continue;
        }

        // The cloud's space: its radius sideways, its height above its centre.
        const double radius = linger->radiusAt(cloud.age, cloud.shrunk);
        const QcVec3 &centre = cloud.motion.position;
        const QcAabb space{{centre.x - radius, centre.y, centre.z - radius}, {centre.x + radius, centre.y + linger->height, centre.z + radius}};
        if (space.intersects(reach)) {
            return &cloud;
        }
    }
    return nullptr;
}
