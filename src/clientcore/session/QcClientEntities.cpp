// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcClientEntities.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcPhysics.h"

#include <algorithm>

namespace {

// The creature kind of a spawn; the first kind for the other entity kinds.
QcCreatureKindId creatureTypeOf(const QcMsg::EntitySpawn &spawn)
{
    return spawn.kind == QcEntityKind::Creature ? spawn.creatureType : QcCreatureKindId{};
}

bool isBlockKind(QcEntityKind kind)
{
    return kind == QcEntityKind::FallingBlock || kind == QcEntityKind::MovingBlock || kind == QcEntityKind::PrimedExplosive;
}

// Whether the server sent a player, a stand, a minecart, a known creature, a valid item or a valid falling or
// moving block (the decoder already refused unknown kinds).
bool isKnownEntityType(const QcMsg::EntitySpawn &spawn, const QcContentRegistry *content)
{
    switch (spawn.kind) {
    case QcEntityKind::Creature:
        return content && content->mobs().contains(spawn.creatureType);
    case QcEntityKind::Item:
        return content && !spawn.item.isEmpty() && content->isValidItem(spawn.item.item);
    case QcEntityKind::FallingBlock:
    case QcEntityKind::MovingBlock:
    case QcEntityKind::PrimedExplosive:
        return content && content->isValidBlock(spawn.block) && spawn.block != qcAirBlockId;
    case QcEntityKind::Player:
    case QcEntityKind::ArmourStand:
    case QcEntityKind::Minecart:
    case QcEntityKind::Boat:
        return true;
    case QcEntityKind::ExperienceOrb:
        return spawn.health > 0.0;
    case QcEntityKind::Hanging: {
        // Its own item must hang it, a painting's motif must be one of the item's, a frame's stack known.
        const QcItemDefinition *own = content && content->isValidItem(spawn.held) ? &content->item(spawn.held) : nullptr;
        const bool motif = own && own->hangs && (spawn.hanging.type == QcHangingType::ItemFrame || spawn.hanging.motif < own->hangs->motifs.size());
        return motif && own->hangs->type == spawn.hanging.type && (spawn.item.isEmpty() || content->isValidItem(spawn.item.item));
    }
    case QcEntityKind::Projectile:
        // Drawn as its item (an arrow, decision E-425).
        return content && !spawn.item.isEmpty() && content->isValidItem(spawn.item.item);
    }
    return false;
}

// Armour only for players and armour stands and only of items the content knows (decisions E-232, E-238).
QcEquipment equipmentOf(const QcMsg::EntitySpawn &spawn, const QcContentRegistry *content)
{
    const bool wears = spawn.kind == QcEntityKind::Player || spawn.kind == QcEntityKind::ArmourStand;
    return wears && content ? spawn.equipment.knownTo(*content) : QcEquipment();
}

QcStandPose standOf(const QcMsg::EntitySpawn &spawn)
{
    return spawn.kind == QcEntityKind::ArmourStand ? spawn.stand : QcStandPose();
}

QcHanging hangingOf(const QcMsg::EntitySpawn &spawn)
{
    return spawn.kind == QcEntityKind::Hanging ? spawn.hanging : QcHanging();
}

// Items, projectiles (their look), minecarts (what the cart carries, decision E-386), boats (what
// they are built of, decision E-920) and frames (what they hold, decision E-790) show a stack.
bool showsStack(const QcMsg::EntitySpawn &spawn, const QcContentRegistry *content)
{
    return spawn.kind == QcEntityKind::Item || spawn.kind == QcEntityKind::Projectile || spawn.kind == QcEntityKind::Hanging
           || ((spawn.kind == QcEntityKind::Minecart || spawn.kind == QcEntityKind::Boat) && content && content->isValidItem(spawn.item.item));
}

QcClientEntity entityFromSpawn(const QcMsg::EntitySpawn &spawn, const QcContentRegistry *content)
{
    const bool item = showsStack(spawn, content);

    QcClientEntity entity;
    entity.item = item ? spawn.item : QcItemStack();
    entity.appearance = spawn.appearance;
    entity.equipment = equipmentOf(spawn, content);
    entity.stand = standOf(spawn);
    entity.hanging = hangingOf(spawn);
    entity.pitch = entity.previousPitch = spawn.pitch;
    entity.flags = spawn.flags;
    entity.held = spawn.held;
    entity.heldGlints = spawn.heldGlints;
    entity.beamTarget = spawn.beamTarget;
    entity.id = spawn.id;
    entity.kind = spawn.kind;
    entity.creatureType = creatureTypeOf(spawn);
    entity.block = isBlockKind(spawn.kind) ? spawn.block : qcAirBlockId;
    entity.name = spawn.name;
    entity.position = entity.previousPosition = spawn.position;
    entity.yaw = entity.previousYaw = spawn.yaw;
    entity.health = spawn.health;
    return entity;
}

} // namespace

bool QcClientEntities::spawn(const QcMsg::EntitySpawn &spawn, const QcContentRegistry *content)
{
    if (!isKnownEntityType(spawn, content)) {
        return false;
    }

    const bool item = showsStack(spawn, content);
    // A known entity sent again changed its count (items) or look (players); keep its motion history.
    const auto known = m_entities.find(spawn.id);
    if (known != m_entities.end() && known->kind == spawn.kind && known->creatureType == creatureTypeOf(spawn)) {
        known->item = item ? spawn.item : QcItemStack();
        known->appearance = spawn.appearance;
        known->equipment = equipmentOf(spawn, content);
        known->stand = standOf(spawn);
        known->hanging = hangingOf(spawn);
        known->held = spawn.held;
        known->heldGlints = spawn.heldGlints;
        known->beamTarget = spawn.beamTarget;
        known->name = spawn.name;
        // An orb sent again grew by merging.
        known->health = spawn.health;
        if (known->isArmourStand()) {
            // A stand turned by a command; it never moves otherwise.
            known->yaw = known->previousYaw = spawn.yaw;
        }
        if (known->isProjectile()) {
            // Stuck or falling again (decision E-425); its moves bring the place.
            known->flags = spawn.flags;
        }
        return true;
    }

    const QcClientEntity entity = entityFromSpawn(spawn, content);
    m_entities.insert(entity.id, entity);
    // The motion starts where it appeared, at about the time it appeared.
    m_tracks.remove(entity.id);
    if (m_clock.latestServerMs() >= 0) {
        m_tracks[entity.id].push({static_cast<double>(m_clock.latestServerMs()), spawn.position, spawn.yaw, spawn.pitch}, m_clock.intervalMs());
    }
    return true;
}

void QcClientEntities::moves(const QcMsg::EntityMoves &moves, qint64 localMs)
{
    m_clock.observe(moves.timeMs, localMs);
    for (const QcMsg::EntityMove &move : moves.moves) {
        applyMove(move, static_cast<double>(moves.timeMs));
    }
}

void QcClientEntities::applyMove(const QcMsg::EntityMove &move, double serverMs)
{
    const auto it = m_entities.find(move.id);
    if (it == m_entities.end()) {
        return;
    }

    m_tracks[move.id].push({serverMs, move.position, move.yaw, move.pitch}, m_clock.intervalMs());
    it->health = move.health;
    // A draw that ended and began between two client ticks starts its count anew.
    if (((it->flags ^ move.flags) & QcMsg::Drawing) != 0) {
        it->drawTicks = -1.0;
    }
    it->flags = move.flags;
    it->held = move.held;
    it->heldGlints = move.heldGlints;

    if ((move.flags & QcMsg::Swing) != 0) {
        it->swingTicks = 0;
    }
    if (move.hurt) {
        // Buffered, the flash waits for the motion of the hit (startHurtFlash).
        it->hurtAtMs = serverMs;
        if (!m_buffered) {
            it->hurtTicks = hurtFlashTicks;
            it->hurtAtMs.reset();
        }
    }
}

void QcClientEntities::remove(QcMsg::EntityRemove removed)
{
    m_tracks.remove(removed.id);
    QcClientEntity gone = m_entities.take(removed.id);
    if (removed.died && gone.id == removed.id && !gone.isItem() && !gone.isExperienceOrb() && !gone.isProjectile()) {
        gone.deathTicks = 0;
        gone.previousPosition = gone.position;
        m_dying.insert(gone.id, gone);
    }
}

void QcClientEntities::advanceDraw(QcClientEntity &entity, double serverTicks)
{
    entity.drawStep = serverTicks;
    entity.glideTicks = (entity.flags & QcMsg::Gliding) != 0 && entity.isPlayer() ? entity.glideTicks + serverTicks : 0.0;
    if ((entity.flags & QcMsg::Drawing) == 0) {
        entity.drawTicks = -1.0;
    } else {
        entity.drawTicks = entity.drawTicks < 0.0 ? 0.0 : entity.drawTicks + serverTicks;
    }
}

void QcClientEntities::tick(qint64 localMs, double serverTicks)
{
    const std::optional<double> shown = m_clock.advance(localMs);
    for (QcClientEntity &entity : m_entities) {
        advancePose(entity, shown);
        entity.hurtTicks = std::max(0, entity.hurtTicks - 1);
        startHurtFlash(entity, shown);
        if (entity.swingTicks >= 0) {
            ++entity.swingTicks;
            if (entity.swingTicks >= swingTicks) {
                entity.swingTicks = -1;
            }
        }
        advanceDraw(entity, std::max(0.0, serverTicks));
    }

    for (QcClientEntity &dying : m_dying) {
        ++dying.deathTicks;
    }
    m_dying.removeIf([](const auto &entry) { return entry.value().deathTicks >= deathTicks; });
}

void QcClientEntities::advancePose(QcClientEntity &entity, std::optional<double> shown)
{
    entity.previousPosition = entity.position;
    entity.previousYaw = entity.yaw;
    entity.previousPitch = entity.pitch;

    // Frames interpolate from the start of the tick to its end, so the tick's end shows the pose
    // one tick after the shown moment.
    const auto track = m_tracks.find(entity.id);
    if (track != m_tracks.end() && !track->isEmpty()) {
        const bool buffered = m_buffered && shown;
        const QcSnapshotBuffer::Snapshot pose = buffered ? track->at(*shown + QcPhysics::tickDuration * 1000.0) : track->newest();
        if (buffered) {
            track->dropBefore(*shown);
        }
        entity.position = pose.position;
        entity.yaw = pose.yaw;
        entity.pitch = pose.pitch;
    }

    // A teleport shows at once instead of sweeping through everything in between.
    if ((entity.position - entity.previousPosition).length() > QcSnapshotBuffer::teleportMetres) {
        entity.previousPosition = entity.position;
        entity.previousYaw = entity.yaw;
        entity.previousPitch = entity.pitch;
    }

    entity.lastStep = std::hypot(entity.position.x - entity.previousPosition.x, entity.position.z - entity.previousPosition.z);
    entity.walkDistance += entity.lastStep;
    entity.speed += (entity.lastStep * QcPhysics::tickRate - entity.speed) * speedSmoothing;
}

void QcClientEntities::startHurtFlash(QcClientEntity &entity, std::optional<double> shown)
{
    // The tick's end shows the pose one tick after the shown moment (advancePose); the flash starts
    // when that pose is the one of the hurt. Before the clock knows a moment it starts at once.
    const double shownEnd = shown ? *shown + QcPhysics::tickDuration * 1000.0 : 0.0;
    if (entity.hurtAtMs && (!shown || shownEnd >= *entity.hurtAtMs)) {
        entity.hurtTicks = hurtFlashTicks;
        entity.hurtAtMs.reset();
    }
}
