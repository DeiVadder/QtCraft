// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/dimensions/QcServerGateways.h"

#include "common/core/QcWorldConstants.h"
#include "common/physics/QcPhysics.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerState.h"
#include "server/dimensions/QcEntityTravel.h"
#include "server/dimensions/QcPlayerTravel.h"
#include "worldgen/end/QcEndGateways.h"

#include <algorithm>
#include <cmath>

QcServerGateways::QcServerGateways(QcServerState &state, QcServerBlocks &blocks)
    : m_state(state)
    , m_blocks(blocks)
{
}

void QcServerGateways::tick()
{
    carryPlayers();
    carryEntities();
}

const QcGatewayDefinition *QcServerGateways::definitionAt(QcBlockPos cell) const
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(cell);
    if (!block || !m_state.content().isValidBlock(*block)) {
        return nullptr;
    }
    const std::optional<QcGatewayDefinition> &gateway = m_state.content().block(*block).gateway;
    return gateway ? &*gateway : nullptr;
}

std::optional<QcBlockPos> QcServerGateways::gatewayAt(const QcVec3 &position, double width, double height) const
{
    // The cells the body touches, grown by touchMargin.
    const double half = width / 2.0 + touchMargin;
    const QcBlockPos low = QcPhysics::blockContaining({position.x - half, position.y - touchMargin, position.z - half});
    const QcBlockPos high = QcPhysics::blockContaining({position.x + half, position.y + height + touchMargin, position.z + half});
    for (int y = low.y; y <= high.y; ++y) {
        if (const std::optional<QcBlockPos> gateway = gatewayInLayer(y, low, high)) {
            return gateway;
        }
    }
    return std::nullopt;
}

std::optional<QcBlockPos> QcServerGateways::gatewayInLayer(int y, QcBlockPos low, QcBlockPos high) const
{
    for (int x = low.x; x <= high.x; ++x) {
        for (int z = low.z; z <= high.z; ++z) {
            if (definitionAt({x, y, z}) != nullptr) {
                return QcBlockPos{x, y, z};
            }
        }
    }
    return std::nullopt;
}

bool QcServerGateways::mayPass(quint32 id, QcBlockPos gateway) const
{
    const quint64 now = m_state.clock().tick();
    return m_resting.value(id) <= now && m_cooling.value(gateway) <= now;
}

void QcServerGateways::passed(quint32 id, QcBlockPos gateway)
{
    const quint64 now = m_state.clock().tick();
    m_resting.insert(id, now + entityRestTicks);
    m_cooling.insert(gateway, now + gatewayRestTicks);
    // Cooldowns that ended are forgotten now and then.
    if (m_resting.size() > 256) {
        m_resting.removeIf([now](const auto &entry) { return entry.value() <= now; });
        m_cooling.removeIf([now](const auto &entry) { return entry.value() <= now; });
    }
}

std::optional<QcVec3> QcServerGateways::passage(quint32 id, QcBlockPos gateway)
{
    if (!mayPass(id, gateway)) {
        return std::nullopt;
    }
    const std::optional<QcBlockPos> exit = exitOf(gateway);
    if (!exit) {
        return std::nullopt;
    }
    passed(id, gateway);
    return arrivalAt(*exit);
}

void QcServerGateways::carryPlayers()
{
    const QList<QcServerClient *> players(m_state.current().clients().begin(), m_state.current().clients().end());
    for (QcServerClient *player : players) {
        const std::optional<QcBlockPos> gateway = player->hasBody() ? gatewayAt(player->motion.position, QcPhysics::playerWidth, QcPhysics::playerHeight) : std::nullopt;
        // A gateway found holds a gateway block; the check only spells that out.
        const std::optional<QcBlockId> block = gateway ? m_state.world().blockAt(*gateway) : std::nullopt;
        if (!block) {
            continue;
        }
        const QString entered = m_state.content().block(*block).name;
        const std::optional<QcVec3> arrival = passage(player->id, *gateway);
        if (!arrival) {
            continue;
        }
        QcPlayerTravel::move(m_state, *player, m_state.current(), *arrival);
        m_state.advancements().trigger(*player, {.trigger = QcAdvancementTrigger::EnteredBlock, .block = entered});
    }
}

void QcServerGateways::carryEntities()
{
    // First who is in a gateway, then through: finding a far end loads chunks, whose stored
    // creatures, items and projectiles join the very lists searched here.
    const QList<Entering> entered = enteringEntities();
    for (const Entering &entering : entered) {
        if (const std::optional<QcVec3> arrival = passage(entering.id, entering.gateway)) {
            place(entering, *arrival);
        }
    }
}

QList<QcServerGateways::Entering> QcServerGateways::enteringEntities() const
{
    QList<Entering> found;
    const auto &kinds = m_state.content().mobs();
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        const bool stays = QcEntityTravel::staysBehind(m_state.content(), mob);
        if (const std::optional<QcBlockPos> gateway = !stays ? gatewayAt(mob.motion.position, kinds[mob.type].width, kinds[mob.type].height) : std::nullopt) {
            found.append({QcEntityKind::Creature, mob.id, *gateway});
        }
    }
    for (const QcItemEntity &item : m_state.entities().items().items()) {
        if (const std::optional<QcBlockPos> gateway = gatewayAt(item.motion.position, smallSize, smallSize)) {
            found.append({QcEntityKind::Item, item.id, *gateway});
        }
    }
    for (const QcProjectile &projectile : m_state.entities().projectiles().all()) {
        if (const std::optional<QcBlockPos> gateway = projectile.stuck ? std::nullopt : gatewayAt(projectile.motion.position, smallSize, smallSize)) {
            found.append({QcEntityKind::Projectile, projectile.id, *gateway});
        }
    }
    return found;
}

void QcServerGateways::place(const Entering &entering, const QcVec3 &arrival)
{
    QcEntities &entities = m_state.entities();
    if (entering.kind == QcEntityKind::Creature) {
        if (QcCreature *mob = entities.creatures().find(entering.id)) {
            mob->motion.position = arrival;
            mob->motion.velocity = {};
        }
        return;
    }
    if (entering.kind == QcEntityKind::Item) {
        QList<QcItemEntity> &items = entities.items().editableItems();
        if (const auto item = std::ranges::find(items, entering.id, &QcItemEntity::id); item != items.end()) {
            item->motion.position = arrival;
            item->motion.velocity = {};
        }
        return;
    }
    // A thrown pearl flies on from the far end, as in the role model.
    if (QcProjectile *projectile = entities.projectiles().find(entering.id)) {
        projectile->motion.position = arrival;
    }
}

std::optional<QcBlockPos> QcServerGateways::exitOf(QcBlockPos gateway)
{
    QcGatewayLinks &links = m_state.current().gateways();
    if (const std::optional<QcBlockPos> known = links.exitOf(gateway)) {
        return known;
    }
    const QcGatewayDefinition *definition = definitionAt(gateway);
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> frame = definition ? content.blockId(definition->frame) : std::nullopt;
    const std::optional<QcBlockId> island = definition ? content.blockId(definition->island) : std::nullopt;
    const std::optional<QcBlockId> gatewayBlock = m_state.world().blockAt(gateway);
    if (!frame || !island || !gatewayBlock) {
        return std::nullopt;
    }
    if (!links.hasRoom()) {
        qCWarning(lcServer) << "The end gateway at" << gateway.x << gateway.y << gateway.z << "finds no far end: already" << QcGatewayLinks::maxLinks << "links";
        return std::nullopt;
    }

    const QcVec3 point = tentativeExit(gateway);
    std::optional<QcBlockPos> ground = groundIn(*m_state.world().loadChunk(QcPhysics::blockContaining(point).chunk()));
    if (!ground) {
        // The role model's end island where the far end finds no land.
        const QcBlockPos top = QcPhysics::blockContaining({point.x + 0.5, static_cast<double>(QcEndGateways::height), point.z + 0.5});
        build(QcEndGateways::island(top, static_cast<quint64>(m_state.info().seed), *island));
        ground = top;
    }
    loadAround(*ground, tallestReach);
    QcBlockPos exit = tallest(*ground, tallestReach, std::nullopt).offset(0, exitAbove, 0);
    // The frame reaches a block above and below the gateway; all of it inside the world.
    exit.y = std::min(exit.y, QcWorld::worldHeight - 2);
    build(QcEndGateways::frame(exit, *gatewayBlock, *frame));
    links.link(gateway, exit);
    links.link(exit, gateway);
    qCInfo(lcServer) << "The end gateway at" << gateway.x << gateway.y << gateway.z << "leads to" << exit.x << exit.y << exit.z;
    return exit;
}

QcVec3 QcServerGateways::arrivalAt(QcBlockPos exit)
{
    // A link known from before: the far end's chunks may not be loaded yet.
    loadAround(exit, arrivalReach);
    // Not onto the frame of the gateway there (the role model leaves out bedrock).
    const QcGatewayDefinition *there = definitionAt(exit);
    const std::optional<QcBlockId> frame = there ? m_state.content().blockId(there->frame) : std::nullopt;
    const QcBlockPos ground = tallest(exit.offset(0, 2, 0), arrivalReach, frame);
    return {ground.x + 0.5, ground.y + 1.0, ground.z + 0.5};
}

QcVec3 QcServerGateways::tentativeExit(QcBlockPos gateway)
{
    const QcVec3 flat{static_cast<double>(gateway.x), 0.0, static_cast<double>(gateway.z)};
    const QcVec3 direction = flat.length() > 0.0 ? flat.normalized() : QcVec3{1.0, 0.0, 0.0};
    QcVec3 point = direction * searchDistance;
    // Back towards the origin while the chunk holds land, then out while it holds none.
    for (int step = 0; step < searchSteps && !emptyAt(point); ++step) {
        point = point - direction * searchStep;
    }
    for (int step = 0; step < searchSteps && emptyAt(point); ++step) {
        point = point + direction * searchStep;
    }
    return point;
}

bool QcServerGateways::emptyAt(const QcVec3 &point)
{
    const std::shared_ptr<const QcChunk> chunk = m_state.world().loadChunk(QcPhysics::blockContaining(point).chunk());
    for (int section = 0; chunk && section < QcWorld::sectionCount; ++section) {
        if (!chunk->section(section).isEmpty()) {
            return false;
        }
    }
    return true;
}

std::optional<QcBlockPos> QcServerGateways::groundIn(const QcChunk &chunk) const
{
    std::optional<QcBlockPos> best;
    for (int x = 0; x < QcWorld::chunkSize; ++x) {
        for (int z = 0; z < QcWorld::chunkSize; ++z) {
            const std::optional<QcBlockPos> ground = groundInColumn(chunk, x, z);
            if (ground && (!best || originDistance(*ground) < originDistance(*best))) {
                best = ground;
            }
        }
    }
    return best;
}

std::optional<QcBlockPos> QcServerGateways::groundInColumn(const QcChunk &chunk, int x, int z) const
{
    const QcWorldGenerator &generator = m_state.world().generator();
    const QcBlockPos corner{chunk.pos().x * QcWorld::chunkSize, 0, chunk.pos().z * QcWorld::chunkSize};
    const int top = std::min(chunk.highestNonAir(x, z), QcWorld::worldHeight - 3);
    std::optional<QcBlockPos> best;
    for (int y = lowestGround; y <= top; ++y) {
        const QcBlockPos cell = corner.offset(x, y, z);
        if (!generator.isNaturalGround(chunk.block(x, y, z)) || full(cell.offset(0, 1, 0)) || full(cell.offset(0, 2, 0))) {
            continue;
        }
        if (!best || originDistance(cell) < originDistance(*best)) {
            best = cell;
        }
    }
    return best;
}

double QcServerGateways::originDistance(QcBlockPos cell)
{
    // From the middle of the cell, as in the role model; squared, only compared.
    const QcVec3 middle{cell.x + 0.5, cell.y + 0.5, cell.z + 0.5};
    return middle.dot(middle);
}

QcBlockPos QcServerGateways::tallest(QcBlockPos from, int reach, std::optional<QcBlockId> skipped) const
{
    std::optional<QcBlockPos> found;
    for (int dx = -reach; dx <= reach; ++dx) {
        for (int dz = -reach; dz <= reach; ++dz) {
            if (dx == 0 && dz == 0) {
                continue;
            }
            if (const std::optional<QcBlockPos> cell = fullBelow(from.offset(dx, 0, dz), found ? found->y : 0, skipped)) {
                found = cell;
            }
        }
    }
    return found.value_or(from);
}

std::optional<QcBlockPos> QcServerGateways::fullBelow(QcBlockPos top, int floor, std::optional<QcBlockId> skipped) const
{
    for (int y = top.y; y > floor; --y) {
        const QcBlockPos cell{top.x, y, top.z};
        if (full(cell) && (!skipped || m_state.world().blockAt(cell) != skipped)) {
            return cell;
        }
    }
    return std::nullopt;
}

bool QcServerGateways::full(QcBlockPos cell) const
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(cell);
    if (!block || !m_state.content().isValidBlock(*block)) {
        return false;
    }
    const QcBlockState &state = m_state.content().state(*block);
    return state.fullCube && !state.collision.isEmpty();
}

void QcServerGateways::loadAround(QcBlockPos centre, int reach)
{
    const QcChunkPos low = centre.offset(-reach, 0, -reach).chunk();
    const QcChunkPos high = centre.offset(reach, 0, reach).chunk();
    for (int x = low.x; x <= high.x; ++x) {
        for (int z = low.z; z <= high.z; ++z) {
            m_state.world().loadChunk({x, z});
        }
    }
}

void QcServerGateways::build(const QList<QcPlacedBlock> &blocks)
{
    for (const QcPlacedBlock &block : blocks) {
        m_state.world().loadChunk(block.pos.chunk());
        m_blocks.setAndBroadcast(block.pos, block.block);
    }
}
