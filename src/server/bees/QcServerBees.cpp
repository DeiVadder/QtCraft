// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bees/QcServerBees.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/enchanting/QcEnchanting.h"
#include "common/physics/QcPhysics.h"
#include "common/world/QcDayCycle.h"
#include "server/bees/QcBeehives.h"
#include "server/bees/QcBeeRules.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerState.h"
#include "server/core/QcServerWorld.h"
#include "server/entities/QcCreature.h"
#include "server/plants/QcPlantManager.h"
#include "server/villages/QcVillagerBehaviour.h"

#include <QRandomGenerator>

#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The player with the entity id `id` who has a body in the world, or null.
const QcServerClient *playerOf(const QcServerState &state, quint32 id)
{
    for (const QcServerClient *client : state.clients()) {
        if (id != 0 && client->id == id && client->hasBody()) {
            return client;
        }
    }
    return nullptr;
}

} // namespace

QcServerBees::QcServerBees(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory)
    : m_state(state)
    , m_blocks(blocks)
    , m_harvest(state, sounds, blocks, inventory, *this)
{
    const QcMobKinds mobs = state.content().mobs();
    for (const QcCreatureKindId kind : mobs.ids()) {
        if (mobs[kind].ai == QcMobDefinition::Ai::Bee) {
            m_kind = kind;
            break;
        }
    }
}

void QcServerBees::tick()
{
    tickCreatures();
    tickHives();
    // Trees grown from saplings next to flowers bring their nest with bees (decision E-1282).
    const QList<QcBlockPos> grown = m_state.plants().takeGrownNests();
    for (const QcBlockPos &pos : grown) {
        if (QcBeehives::Entry *nest = m_state.world().beehives().at(pos); nest && nest->bees.isEmpty()) {
            nest->bees = wildBees(m_state.random());
        }
    }
    // Hives burnt, blown up or replaced let their bees out calm: no player did it (the role
    // model's emergency without a player).
    const QList<QcBeehives::Release> released = m_state.world().beehives().takeReleased();
    for (const QcBeehives::Release &release : released) {
        letOut(release.pos, release.bee, Exit::Emergency);
    }
}

void QcServerBees::tickCreatures()
{
    QcMobManager &creatures = m_state.entities().creatures();
    QList<quint32> bees;
    for (const QcCreature &mob : creatures.mobs()) {
        if (mob.bee && !mob.dormant) {
            bees.append(mob.id);
        }
    }

    for (const quint32 id : bees) {
        QcCreature *mob = creatures.find(id);
        if (!mob) {
            continue;
        }
        if (const std::optional<QcBlockPos> crop = std::exchange(mob->bee->grows, std::nullopt)) {
            growCrop(*crop);
            ++mob->bee->cropsGrown;
        }
        if (mob->bee->dies) {
            creatures.hurt(id, mob->health + 1.0);
        } else if (std::exchange(mob->bee->entering, false) && admit(*mob)) {
            creatures.remove(id);
        }
    }
}

bool QcServerBees::admit(QcCreature &mob)
{
    QcBeehives &hives = m_state.world().beehives();
    QcBeehives::Entry *hive = mob.bee->hive ? hives.at(*mob.bee->hive) : nullptr;
    const std::optional<QcBlockId> block = hive ? m_state.world().blockAt(hive->pos) : std::nullopt;
    if (!hive || !block || hive->bees.size() >= hives.capacityOf(*block)) {
        // A full hive: it stays out a while and then looks for another (the role model's).
        mob.bee->stayOutTicks = QcBeeRules::stayOutTicks;
        mob.bee->hive.reset();
        return false;
    }

    const bool pollen = mob.bee->pollen;
    hive->bees.append({.pollen = pollen,
                       .health = mob.health,
                       .growUp = mob.growUp,
                       .ticksInHive = 0,
                       .minTicks = pollen ? QcBeeRules::minTicksWithPollen : QcBeeRules::minTicksWithoutPollen,
                       .name = mob.name});
    return true;
}

void QcServerBees::tickHives()
{
    const QList<QcBlockPos> positions = m_state.world().beehives().positions();
    for (const QcBlockPos &pos : positions) {
        tickHive(pos);
    }
}

void QcServerBees::tickHive(QcBlockPos pos)
{
    QcBeehives &hives = m_state.world().beehives();
    QcBeehives::Entry *hive = hives.at(pos);
    if (!hive || hive->bees.isEmpty()) {
        return;
    }
    const bool leave = mayLeave(pos);
    for (qsizetype index = 0; index < hive->bees.size();) {
        QcHiveBee &bee = hive->bees[index];
        ++bee.ticksInHive;
        if (leave && bee.ticksInHive >= bee.minTicks) {
            const QcHiveBee leaving = bee;
            if (letOut(pos, leaving, Exit::Delivered) != 0) {
                hive = hives.at(pos);
                hive->bees.removeAt(index);
                continue;
            }
        }
        ++index;
    }
}

bool QcServerBees::mayLeave(QcBlockPos pos) const
{
    const QcMobManager &creatures = m_state.entities().creatures();
    return !QcDayCycle::isNight(m_state.info().worldTime) && !creatures.villagers().rainsAt(pos);
}

quint32 QcServerBees::letOut(QcBlockPos pos, const QcHiveBee &bee, Exit exit)
{
    const std::optional<QcBlockPos> cell = exitOf(pos, exit);
    if (!cell || !m_kind) {
        return 0;
    }
    QcMobManager &creatures = m_state.entities().creatures();
    const quint32 id = creatures.spawn(*m_kind, {cell->x + 0.5, static_cast<double>(cell->y), cell->z + 0.5}, m_state.entities().newId(), false, true);
    QcCreature *mob = creatures.find(id);
    if (!mob || !mob->bee) {
        return 0;
    }

    mob->health = bee.health;
    mob->growUp = bee.growUp;
    mob->name = bee.name;
    mob->bee->hive = pos;
    // After its stay its pollen goes into the hive as honey (the role model's HONEY_DELIVERED); in
    // an emergency it keeps it.
    if (exit != Exit::Delivered) {
        mob->bee->pollen = bee.pollen;
    } else if (bee.pollen && m_state.world().beehives().at(pos)) {
        addHoney(pos);
    }
    return id;
}

std::optional<QcBlockPos> QcServerBees::exitOf(QcBlockPos pos, Exit exit) const
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    const bool emergency = exit == Exit::Emergency;
    // The bees of a hive that is gone come out of its cell.
    if (!block || !m_state.world().beehives().isHive(*block)) {
        return emergency ? std::optional(pos) : std::nullopt;
    }
    const std::optional<QcBlockFace> facing = QcBlockRules::faceFromName(content.property(*block, u"facing"_s));
    const QcFaceOffset step = qcFaceOffset(facing.value_or(QcBlockFace::Up));
    const QcBlockPos front = pos.offset(step.dx, step.dy, step.dz);
    const std::optional<QcBlockId> there = m_state.world().blockAt(front);
    if (there && content.isValidBlock(*there) && content.state(*there).collision.isEmpty()) {
        return front;
    }
    // A blocked front keeps them in, but in an emergency they come out of the hive's middle (the
    // role model's).
    return emergency ? std::optional(pos) : std::nullopt;
}

void QcServerBees::addHoney(QcBlockPos pos)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block) {
        return;
    }
    const int level = content.property(*block, QString(QcBeeRules::honeyProperty)).toInt();
    if (level >= QcHiveData::maxHoney) {
        return;
    }
    const int added = m_state.random().generateDouble() < QcBeeRules::doubleHoneyChance ? 2 : 1;
    const int next = std::min(QcHiveData::maxHoney, level + added);
    m_blocks.setAndBroadcast(pos, content.withProperty(*block, QString(QcBeeRules::honeyProperty), QString::number(next)));
}

void QcServerBees::growCrop(QcBlockPos pos)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !content.isValidBlock(*block)) {
        return;
    }
    const QcBlockDefinition &definition = content.block(*block);
    const QcBlockProperty *stages = definition.property(definition.crop.property);
    const qsizetype stage = stages ? stages->values.indexOf(content.property(*block, definition.crop.property)) : -1;
    // Bees leave ripe crops and those no fertilizer grows (nether wart) as they are.
    if (!definition.crop.fertilizable || stage < 0 || stage + 1 >= stages->values.size()) {
        return;
    }
    m_blocks.setAndBroadcast(pos, content.withProperty(*block, definition.crop.property, stages->values[stage + 1]));
}

void QcServerBees::releaseAll(QcBlockPos pos, quint32 player, bool calm)
{
    QcBeehives::Entry *hive = m_state.world().beehives().at(pos);
    if (!hive) {
        return;
    }
    const QList<QcHiveBee> bees = std::exchange(hive->bees, {});
    const QcServerClient *client = playerOf(m_state, player);
    for (const QcHiveBee &bee : bees) {
        QcCreature *mob = m_state.entities().creatures().find(letOut(pos, bee, Exit::Emergency));
        // Only those near the player turn on him (emptyAllLivingFromHive).
        if (!mob || !client || (client->motion.position - mob->motion.position).length() > QcBeeRules::releaseAngerReach) {
            continue;
        }
        if (calm) {
            mob->bee->stayOutTicks = QcBeeRules::stayOutTicks;
        } else {
            mob->struckBy = player;
        }
    }
}

void QcServerBees::releaseCalm(QcBlockPos pos)
{
    QcBeehives &hives = m_state.world().beehives();
    QcBeehives::Entry *hive = hives.at(pos);
    if (!hive) {
        return;
    }
    QList<QcHiveBee> kept;
    const QList<QcHiveBee> bees = std::exchange(hive->bees, {});
    for (const QcHiveBee &bee : bees) {
        if (letOut(pos, bee, Exit::Released) == 0) {
            kept.append(bee);
        }
    }
    if (QcBeehives::Entry *still = hives.at(pos)) {
        still->bees = kept;
    }
}

void QcServerBees::angerSwarm(QcBlockPos pos, quint32 player)
{
    const QcVec3 middle = QcBeeRules::middleOf(pos);
    QcMobManager &creatures = m_state.entities().creatures();
    QList<quint32> near;
    for (const QcCreature &mob : creatures.mobs()) {
        const QcVec3 off = mob.motion.position - middle;
        const bool inside = std::abs(off.x) <= QcBeeRules::swarmReach && std::abs(off.z) <= QcBeeRules::swarmReach
                            && std::abs(off.y) <= QcBeeRules::swarmHeight;
        if (mob.bee && !mob.bee->stung && inside) {
            near.append(mob.id);
        }
    }
    for (const quint32 id : near) {
        if (QcCreature *mob = creatures.find(id)) {
            mob->struckBy = player;
        }
    }
}

void QcServerBees::brokenBy(QcBlockPos pos, quint32 player, const QcItemStack &tool)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !m_state.world().beehives().isHive(*block)) {
        return;
    }
    // Silk touch takes the bees along in the item (QcServerBlocks::breakBlock).
    if (!content.block(*block).silkTouchDrop.isEmpty() && QcEnchanting::levelOf(content, tool, QcEnchantmentEffect::SilkTouch) > 0) {
        return;
    }
    releaseAll(pos, player, m_harvest.smoked(pos));
    angerSwarm(pos, player);
}

QList<QcHiveBee> QcServerBees::wildBees(QRandomGenerator &random)
{
    QList<QcHiveBee> bees;
    const int count = random.bounded(QcBeeRules::wildBeesMin, QcBeeRules::wildBeesMax + 1);
    for (int index = 0; index < count; ++index) {
        bees.append({.ticksInHive = random.bounded(QcBeeRules::minTicksWithoutPollen - 1)});
    }
    return bees;
}
