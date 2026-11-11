// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcPlayerThrows.h"

#include "common/physics/QcPhysics.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/mobbrains/QcArcherBrain.h"
#include "server/projectiles/QcSeekFlight.h"
#include "server/projectiles/QcServerProjectiles.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <cmath>

QcPlayerThrows::QcPlayerThrows(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcServerProjectiles &projectiles)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
    , m_projectiles(projectiles)
{
}

bool QcPlayerThrows::throwHeld(QcServerClient &client)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    if (client.dead || client.state != QcServerClient::State::Playing || !held || !held->throwable || held->projectile.isEmpty()) {
        return false;
    }

    const int slot = client.inventory.selectedHotbarSlot();
    const QcItemStack stack = client.inventory.slot(slot);
    const quint64 now = m_state.clock().tick();
    if (now < client.throwReady.value(stack.item, 0)) {
        return false;
    }

    const bool creative = client.rules().infiniteItems;
    const QcProjectileDefinition *kind = m_state.content().projectile(held->projectile);
    std::optional<QcProjectileManager::Launch> shot;
    if (kind && kind->seek) {
        shot = seekingShot(client, *kind);
    } else {
        const QcVec3 eye = QcLineOfSight::eyeOf(client);
        const QcVec3 direction = QcProjectileFlight::direction(client.yaw, client.pitch);
        const QcVec3 velocity = QcArcherBrain::spread(direction * held->throwable->speed, held->throwable->inaccuracyDegrees, m_state.random());
        shot = QcProjectileManager::Launch{client.id, held->projectile, eye + direction * QcPlayerLaunchers::muzzle, velocity};
    }
    if (!shot) {
        return false;
    }
    shot->pickup = creative ? QcProjectilePickup::Remove : QcProjectilePickup::Item;
    if (!m_projectiles.launch(*shot)) {
        return false;
    }
    if (kind && kind->seek && !kind->launchSound.isEmpty()) {
        m_sounds.play(kind->launchSound, shot->position);
    }

    client.swung = true;
    client.throwReady.insert(stack.item, now + static_cast<quint64>(std::lround(held->throwable->cooldownSeconds / QcPhysics::tickDuration)));
    if (!creative) {
        client.inventory.setSlot(slot, stack.count > 1 ? stack.withCount(stack.count - 1) : QcItemStack{});
        m_inventory.send(client);
    }
    return true;
}

std::optional<QcProjectileManager::Launch> QcPlayerThrows::seekingShot(const QcServerClient &client, const QcProjectileDefinition &kind) const
{
    // Only called for a kind that seeks.
    const QcSeekDefinition &seek = *kind.seek; // NOLINT(bugprone-unchecked-optional-access)
    const QcVec3 middle = client.motion.position + QcVec3{0.0, QcPhysics::playerHeight / 2.0, 0.0};
    const QcLocateResult found = m_state.world().generator().locate(seek.structure, QcPhysics::blockContaining(middle), 0);
    if (!found.place) {
        return std::nullopt;
    }
    const QcBlockPos at = found.place->at;
    // The role model aims at the block corner of the place found.
    const QcVec3 place{static_cast<double>(at.x), static_cast<double>(at.y), static_cast<double>(at.z)};
    QcProjectileManager::Launch shot{client.id, kind.name, middle, {}};
    shot.transient = true;
    shot.target = QcSeekFlight::aimFor(middle, place, seek);
    return shot;
}
