// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/projectiles/QcPlayerFishing.h"

#include "common/content/items/QcItemDefinition.h"
#include "common/content/registry/QcContentLoot.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcWeightedChoice.h"
#include "common/gameplay/QcEnchanting.h"
#include "common/physics/QcPhysics.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/projectiles/QcPlayerLaunchers.h"

#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

// How far a bite pulls the bobber under (m); it floats up again by itself.
constexpr double dipDepth = 0.3;
// Seconds the catch flies from the bobber to the player, and how far above the bobber it starts (m).
constexpr double catchFlightSeconds = 0.8;
constexpr double catchLift = 0.6;

int ticksOf(double seconds)
{
    return std::max(1, static_cast<int>(std::lround(seconds / QcPhysics::tickDuration)));
}

// A spectator has no body to fish with (decision E-730): a cast bobber goes.
bool isPresent(const QcServerClient &client)
{
    return client.hasBody();
}

} // namespace

QcPlayerFishing::QcPlayerFishing(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
{
}

int QcPlayerFishing::waitTicks(const QcFishingDefinition &rod, bool raining, QRandomGenerator &random, int lure)
{
    const double seconds = (rod.minSeconds + random.generateDouble() * (rod.maxSeconds - rod.minSeconds)) * (raining ? rod.rainFactor : 1.0);
    if (lure <= 0) {
        return ticksOf(seconds);
    }
    // Lure takes a fixed time off the wait, as in the reference (decision E-1255).
    return ticksOf(std::max(QcEnchanting::lureShortestSeconds, seconds - QcEnchanting::lureSeconds * lure));
}

const QcFishingLoot *QcPlayerFishing::draw(const QcFishingDefinition &rod, QRandomGenerator &random, int luck)
{
    const auto weightOf = [luck](const QcFishingLoot &entry) { return entry.weightAt(luck); };
    const int total = qcWeightTotal(rod.loot, weightOf);
    if (total <= 0) {
        return nullptr;
    }

    const int roll = static_cast<int>(random.bounded(static_cast<quint32>(total)));
    const auto chosen = qcWeightedFind(rod.loot, roll, weightOf);
    return chosen != rod.loot.cend() ? &*chosen : nullptr;
}

bool QcPlayerFishing::use(QcServerClient &client)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    if (!isPresent(client) || !held || !held->fishing) {
        return false;
    }

    // Casting and reeling in share the cooldown of throws, so a held button does not flicker the bobber.
    const QcItemId rod = client.inventory.slot(client.inventory.selectedHotbarSlot()).item;
    const quint64 now = m_state.clock().tick();
    if (now < client.throwReady.value(rod, 0)) {
        return false;
    }

    const bool done = bobberOf(client) ? (reel(client, *held->fishing), true) : cast(client, *held->fishing);
    if (done) {
        client.swung = true;
        client.throwReady.insert(rod, now + static_cast<quint64>(useCooldownTicks));
    }
    return done;
}

bool QcPlayerFishing::rainsAt(QcBlockPos pos) const
{
    return m_rainsAt && m_rainsAt(pos);
}

bool QcPlayerFishing::cast(QcServerClient &client, const QcFishingDefinition &rod)
{
    const QcVec3 eye = QcLineOfSight::eyeOf(client);
    const QcVec3 direction = QcProjectileFlight::direction(client.yaw, client.pitch);
    const QcProjectileManager::Launch shot{.shooter = client.id,
                                           .type = rod.bobber,
                                           .position = eye + direction * QcPlayerLaunchers::muzzle,
                                           .velocity = direction * rod.speed,
                                           .pickup = QcProjectilePickup::Never,
                                           .transient = true};
    const quint32 id = m_state.entities().newId();
    if (!m_state.entities().projectiles().launch(shot, id)) {
        return false;
    }

    client.fishing = {.bobber = id, .slot = client.inventory.selectedHotbarSlot()};
    if (!rod.castSound.isEmpty()) {
        m_sounds.play(rod.castSound, eye);
    }
    return true;
}

void QcPlayerFishing::reel(QcServerClient &client, const QcFishingDefinition &rod)
{
    const QcProjectile *bobber = bobberOf(client);
    const int luck = QcEnchanting::levelOf(m_state.content(), client.inventory.selectedStack(), QcEnchantmentEffect::LuckOfTheSea);
    const QcFishingLoot *loot = bobber && client.fishing.biteTicks > 0 ? draw(rod, m_state.random(), luck) : nullptr;
    if (loot) {
        land(client, *bobber, *loot);
        m_inventory.wearHeld(client);
    }
    stop(client);
}

void QcPlayerFishing::land(const QcServerClient &client, const QcProjectile &bobber, const QcFishingLoot &loot)
{
    // An entry with a table catches one draw of it (decision E-1255): fish, junk or treasure.
    if (!loot.table.isEmpty()) {
        const QList<QcItemStack> caught = QcContentLoot::draw(m_state.content(), loot.table, m_state.random().generate64());
        for (const QcItemStack &stack : caught) {
            throwCatch(client, bobber, stack);
        }
        return;
    }
    if (const std::optional<QcItemId> item = m_state.content().itemId(loot.item)) {
        throwCatch(client, bobber, {*item, loot.count, 0});
    }
}

void QcPlayerFishing::throwCatch(const QcServerClient &client, const QcProjectile &bobber, const QcItemStack &stack)
{
    // Thrown from just above the water (in it, the water's drag would hold it back) so that it comes
    // down at the player's feet after catchFlightSeconds, against gravity; the drag of items makes it
    // fall a little short, close enough to be picked up.
    const QcVec3 from = bobber.motion.position + QcVec3{0.0, catchLift, 0.0};
    const QcVec3 to = client.motion.position + QcVec3{0.0, 0.5, 0.0};
    const double t = catchFlightSeconds;
    const QcVec3 velocity{(to.x - from.x) / t, (to.y - from.y) / t + QcPhysics::gravity * t * 0.5, (to.z - from.z) / t};
    QcItemEntityManager::Drop drop;
    drop.stack = stack;
    drop.position = from;
    drop.velocity = velocity;
    drop.pickupDelay = 0.0;
    m_state.entities().items().spawn(drop, m_state.entities().newId());
}

void QcPlayerFishing::tick()
{
    for (const auto &client : m_state.clients()) {
        if (client->fishing.bobber == 0) {
            continue;
        }

        QcProjectile *bobber = bobberOf(*client);
        const QcFishingDefinition *rod = isPresent(*client) ? rodOf(*client) : nullptr;
        if (!bobber || !rod || !tickBobber(*client, *bobber, *rod)) {
            stop(*client);
        }
    }
    removeStrays();
}

void QcPlayerFishing::removeStrays()
{
    QList<QcProjectile> &all = m_state.entities().projectiles().editableAll();
    if (std::ranges::none_of(all, &QcProjectile::transient)) {
        return;
    }

    QSet<quint32> cast;
    for (const auto &client : m_state.clients()) {
        cast.insert(client->fishing.bobber);
    }
    // Only bobbers: other projectiles are transient too (a shade eye, decision E-1200).
    QSet<QString> bobbers;
    for (const QcItemDefinition &item : m_state.content().items()) {
        if (item.fishing) {
            bobbers.insert(item.fishing->bobber);
        }
    }
    all.removeIf([&cast, &bobbers](const QcProjectile &projectile) {
        return projectile.transient && bobbers.contains(projectile.type) && !cast.contains(projectile.id);
    });
}

bool QcPlayerFishing::tickBobber(QcServerClient &client, QcProjectile &bobber, const QcFishingDefinition &rod)
{
    if ((bobber.motion.position - client.motion.position).length() > rod.maxDistance) {
        return false;
    }

    // Out of the water (still flying, on land) nothing bites; the wait starts once it floats.
    QcServerClient::Fishing &fishing = client.fishing;
    if (!bobber.motion.inWater) {
        fishing.waitTicks = -1;
        fishing.biteTicks = 0;
        return true;
    }

    if (fishing.biteTicks > 0) {
        // The fish got away: the next one comes after a new wait.
        if (--fishing.biteTicks == 0) {
            fishing.waitTicks = -1;
        }
        return true;
    }
    if (fishing.waitTicks < 0) {
        const QcBlockPos at = QcPhysics::blockContaining(bobber.motion.position);
        const int lure = QcEnchanting::levelOf(m_state.content(), client.inventory.selectedStack(), QcEnchantmentEffect::Lure);
        fishing.waitTicks = waitTicks(rod, rainsAt(at), m_state.random(), lure);
    }
    if (--fishing.waitTicks <= 0) {
        bite(client, bobber, rod);
    }
    return true;
}

void QcPlayerFishing::bite(QcServerClient &client, QcProjectile &bobber, const QcFishingDefinition &rod)
{
    client.fishing.waitTicks = 0;
    client.fishing.biteTicks = ticksOf(rod.biteSeconds);
    bobber.motion.position.y -= dipDepth;
    bobber.motion.velocity = {};
    if (!rod.biteSound.isEmpty()) {
        m_sounds.play(rod.biteSound, bobber.motion.position);
    }
}

const QcFishingDefinition *QcPlayerFishing::rodOf(const QcServerClient &client) const
{
    const QcItemDefinition *held = m_state.heldItem(client);
    const bool sameSlot = client.inventory.selectedHotbarSlot() == client.fishing.slot;
    return sameSlot && held && held->fishing ? &*held->fishing : nullptr;
}

QcProjectile *QcPlayerFishing::bobberOf(const QcServerClient &client)
{
    if (client.fishing.bobber == 0) {
        return nullptr;
    }
    QList<QcProjectile> &all = m_state.entities().projectiles().editableAll();
    const auto it = std::ranges::find(all, client.fishing.bobber, &QcProjectile::id);
    return it == all.end() ? nullptr : &*it;
}

void QcPlayerFishing::stop(QcServerClient &client)
{
    const quint32 id = client.fishing.bobber;
    client.fishing = {};
    if (id != 0) {
        m_state.entities().projectiles().editableAll().removeIf([id](const QcProjectile &projectile) { return projectile.id == id; });
    }
}
