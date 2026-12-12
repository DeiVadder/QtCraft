// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bees/QcBeeBrain.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcDayCycle.h"
#include "server/animals/QcMobBreeding.h"
#include "server/bees/QcBeeRules.h"
#include "server/core/QcServerWorld.h"
#include "server/entities/QcCreature.h"
#include "server/mobbrains/QcMobSteering.h"

#include <QList>
#include <QRandomGenerator>

#include <algorithm>
#include <cmath>
#include <functional>
#include <numbers>

using QcBeeRules::middleOf;

namespace {

// The middle of the body of `mob` of the kind `definition`.
QcVec3 bodyMiddle(const QcCreature &mob, const QcMobDefinition &definition)
{
    return mob.motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
}

// The offsets within QcBeeRules::flowerRange, nearest first; offsets of equal distance keep the
// order dy, dz, dx, so the first flower among them is the one a scan in that order finds.
const QList<QcBlockPos> &flowerOffsets()
{
    static const QList<QcBlockPos> offsets = [] {
        QList<QcBlockPos> list = QcBeeRules::offsetsWithin(QcBeeRules::flowerRange, QcBeeRules::flowerRange);
        std::ranges::stable_sort(list, std::ranges::less{}, [](QcBlockPos offset) { return offset.x * offset.x + offset.y * offset.y + offset.z * offset.z; });
        return list;
    }();
    return offsets;
}

} // namespace

QcBeeBrain::Flight QcBeeBrain::flyTo(const QcCreature &mob, const QcMobDefinition &definition, const QcVec3 &point, double speed)
{
    const double feetY = point.y - definition.height * 0.5;
    const QcVec3 flat{point.x - mob.motion.position.x, 0.0, point.z - mob.motion.position.z};
    if (flat.length() < 0.2) {
        return {{{}, speed}, feetY};
    }
    // Slower when close, so it hovers at what it flies to instead of overshooting.
    const double share = std::min(1.0, flat.length());
    return {{flat.normalized() * share, speed}, feetY};
}

QcBeeBrain::QcBeeBrain(const QcContentRegistry &content, QRandomGenerator &random, std::function<bool(QcBlockPos)> rains)
    : m_content(content)
    , m_random(random)
    , m_rains(std::move(rains))
    , m_flower(static_cast<std::size_t>(content.stateCount()))
{
    for (std::size_t id = 0; id < m_flower.size(); ++id) {
        m_flower[id] = content.block(static_cast<QcBlockId>(id)).itemTags.contains(QcBeeRules::flowerTag);
    }
}

bool QcBeeBrain::keepsIn(QcBlockPos pos, double worldTime) const
{
    return QcDayCycle::isNight(worldTime) || (m_rains && m_rains(pos));
}

QcPhysics::Steering QcBeeBrain::think(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int thinkTicks)
{
    if (!mob.bee) {
        return {};
    }
    const int ticks = std::max(1, thinkTicks);
    count(mob, ticks);
    growCrops(mob, context, ticks);
    const Flight flight = decide(mob, definition, context, ticks);
    mob.bee->feetY = flight.feetY;
    return flight.steering;
}

QcBeeBrain::Flight QcBeeBrain::decide(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks)
{
    const QcBeeState &bee = *mob.bee;
    if (const QcMobManager::PlayerView *target = anger(mob, context)) {
        return sting(mob, definition, *target, context);
    }
    if (!bee.hive) {
        findHive(mob, context);
    }
    if (wantsHome(mob, context)) {
        return goHome(mob, definition, context, ticks);
    }
    // In love it flies to the nearest bee in love (QcMobBreeding pairs them when close).
    if (const QcCreature *other = mob.love > 0.0 ? partner(mob, definition, context) : nullptr) {
        mob.yaw = QcMobSteering::yawTowards(other->motion.position - mob.motion.position);
        return flyTo(mob, definition, bodyMiddle(*other, definition), definition.walkSpeed);
    }
    if (const QcMobManager::PlayerView *player = tempter(mob, context)) {
        const QcVec3 eyes = player->position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
        const QcVec3 away = bodyMiddle(mob, definition) - eyes;
        const QcVec3 stop = eyes + (away.length() > 0.0 ? away.normalized() * QcBeeRules::followDistance : QcVec3{});
        mob.yaw = QcMobSteering::yawTowards(eyes - mob.motion.position);
        return flyTo(mob, definition, stop, definition.walkSpeed);
    }
    if (!bee.pollen && !keepsIn(QcPhysics::blockContaining(mob.motion.position), context.worldTime)) {
        if (const Flight flight = pollinate(mob, definition, context, ticks); bee.flower) {
            return flight;
        }
    }
    return wander(mob, definition, context, ticks);
}

void QcBeeBrain::count(QcCreature &mob, int ticks)
{
    QcBeeState &bee = *mob.bee;
    bee.stayOutTicks = std::max(0, bee.stayOutTicks - ticks);
    bee.hiveSearchCooldown = std::max(0, bee.hiveSearchCooldown - ticks);
    bee.flowerSearchCooldown = std::max(0, bee.flowerSearchCooldown - ticks);
    bee.ticksWithoutPollen = bee.pollen ? 0 : bee.ticksWithoutPollen + ticks;
    if (!bee.stung) {
        return;
    }
    // Without its sting it dies by chance, every stingDeathCheck ticks with a rising chance, at the
    // latest after stingDeathTicks; each check these ticks passed counts.
    const int before = bee.stingTicks;
    bee.stingTicks += ticks;
    for (int check = before / QcBeeRules::stingDeathCheck + 1; check * QcBeeRules::stingDeathCheck <= bee.stingTicks && !bee.dies; ++check) {
        const int odds = std::clamp(QcBeeRules::stingDeathTicks - check * QcBeeRules::stingDeathCheck, 1, QcBeeRules::stingDeathTicks);
        bee.dies = m_random.bounded(odds) == 0;
    }
    mob.provokedBy = 0;
}

const QcMobManager::PlayerView *QcBeeBrain::anger(QcCreature &mob, const Context &context)
{
    // A blow of a player angers it for 20 to 39 seconds; one that stung has no sting left.
    if (mob.struckBy != 0 && !mob.bee->stung) {
        mob.provokedBy = mob.struckBy;
        mob.angerTimer = m_random.bounded(QcBeeRules::angerMinSeconds, QcBeeRules::angerMaxSeconds + 1);
    }
    mob.struckBy = 0;
    const QList<QcMobManager::PlayerView> none;
    const QList<QcMobManager::PlayerView> &players = context.players ? *context.players : none;
    const auto target = std::ranges::find(players, mob.provokedBy, &QcMobManager::PlayerView::entityId);
    if (mob.provokedBy == 0 || mob.angerTimer <= 0.0 || target == players.end() || !target->alive || !target->targetable) {
        mob.provokedBy = 0;
        mob.chasing = 0;
        return nullptr;
    }
    mob.chasing = mob.provokedBy;
    return &*target;
}

QcBeeBrain::Flight QcBeeBrain::sting(QcCreature &mob, const QcMobDefinition &definition, const QcMobManager::PlayerView &target,
                                     const Context &context)
{
    const QcVec3 chest = target.position + QcVec3{0.0, QcPhysics::playerHeight * 0.5, 0.0};
    const QcVec3 towards = chest - bodyMiddle(mob, definition);
    mob.yaw = QcMobSteering::yawTowards(towards);
    if (towards.length() > definition.attackRange || mob.attackCooldown > 0.0) {
        return flyTo(mob, definition, chest, definition.chaseSpeed);
    }

    // The sting: poison from its kind's blow effects (QcServerCreatures::strike), then it is calm.
    mob.attackCooldown = definition.attackCooldown;
    mob.attackedThisTick = true;
    if (context.hits) {
        context.hits->append(
        {.playerEntityId = target.entityId, .damage = definition.attackDamage, .knockback = towards.normalized(), .mobType = mob.type, .mob = mob.id});
    }
    mob.bee->stung = true;
    mob.provokedBy = 0;
    mob.angerTimer = 0.0;
    mob.chasing = 0;
    return {{{}, definition.walkSpeed}, std::nullopt};
}

bool QcBeeBrain::wantsHome(const QcCreature &mob, const Context &context) const
{
    const QcBeeState &bee = *mob.bee;
    if (!bee.hive || bee.stung || bee.stayOutTicks > 0 || mob.provokedBy != 0) {
        return false;
    }
    return bee.pollen || bee.ticksWithoutPollen > QcBeeRules::withoutPollenTicks
           || keepsIn(QcPhysics::blockContaining(mob.motion.position), context.worldTime);
}

QcBeeBrain::Flight QcBeeBrain::goHome(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks)
{
    QcBeeState &bee = *mob.bee;
    if (!bee.hive) {
        return wander(mob, definition, context, ticks);
    }
    const QcBlockPos hive = *bee.hive;
    const QcVec3 entrance = middleOf(hive);
    const double distance = (entrance - bodyMiddle(mob, definition)).length();
    bee.travelTicks += ticks;
    // A hive gone, too far or not reached in time is forgotten (the role model's blacklist).
    if (!context.world.beehives().at(hive) || distance > QcBeeRules::tooFarAway || bee.travelTicks > QcBeeRules::maxTravelTicks) {
        bee.hive.reset();
        bee.travelTicks = 0;
        return wander(mob, definition, context, ticks);
    }
    if (distance <= QcBeeRules::enterDistance) {
        bee.entering = true;
    }
    return flyTo(mob, definition, entrance, definition.walkSpeed);
}

void QcBeeBrain::findHive(QcCreature &mob, const Context &context)
{
    QcBeeState &bee = *mob.bee;
    if (bee.hiveSearchCooldown > 0) {
        return;
    }
    bee.hiveSearchCooldown = QcBeeRules::hiveSearchTicks;
    const QcBeehives &hives = context.world.beehives();
    double best = QcBeeRules::hiveRange;
    const QList<QcBlockPos> positions = hives.positions();
    for (const QcBlockPos &pos : positions) {
        const QcBeehives::Entry *entry = hives.at(pos);
        const std::optional<QcBlockId> block = context.world.blockAt(pos);
        const double distance = (middleOf(pos) - mob.motion.position).length();
        if (entry && block && entry->bees.size() < hives.capacityOf(*block) && distance < best) {
            best = distance;
            bee.hive = pos;
        }
    }
}

const QcMobManager::PlayerView *QcBeeBrain::tempter(const QcCreature &mob, const Context &context) const
{
    if (!context.players || mob.bee->pollen) {
        return nullptr;
    }
    const QcMobManager::PlayerView *nearest = nullptr;
    double best = QcBeeRules::followRange;
    for (const QcMobManager::PlayerView &player : *context.players) {
        const bool flower = m_content.isValidItem(player.held) && m_content.item(player.held).tags.contains(QcBeeRules::flowerTag);
        const double distance = (player.position - mob.motion.position).length();
        // Spectators tempt nobody (the role model's TemptGoal skips them).
        if (player.alive && player.targetable && flower && distance < best) {
            nearest = &player;
            best = distance;
        }
    }
    return nearest;
}

const QcCreature *QcBeeBrain::partner(const QcCreature &mob, const QcMobDefinition &definition, const Context &context) const
{
    const QcCreature *nearest = nullptr;
    double best = definition.breeding.partnerDistance * QcMobBreeding::seekFactor;
    for (const QcCreature &other : context.mobs) {
        const double distance = (other.motion.position - mob.motion.position).length();
        if (&other != &mob && other.type == mob.type && other.love > 0.0 && !other.dormant && distance < best) {
            nearest = &other;
            best = distance;
        }
    }
    return nearest;
}

QcBeeBrain::Flight QcBeeBrain::pollinate(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks)
{
    QcBeeState &bee = *mob.bee;
    const std::optional<QcBlockId> block = bee.flower ? context.world.blockAt(*bee.flower) : std::nullopt;
    if (bee.flower && (!block || !isFlower(*block) || bee.travelTicks > QcBeeRules::pollinateGiveUpTicks)) {
        bee.flower.reset();
    }
    if (!bee.flower && bee.flowerSearchCooldown == 0) {
        bee.flower = findFlower(mob, context);
        bee.travelTicks = 0;
        bee.pollinateTicks = 0;
        bee.flowerSearchCooldown = bee.flower ? 0 : m_random.bounded(QcBeeRules::flowerSearchMinTicks, QcBeeRules::flowerSearchMaxTicks + 1);
    }
    if (!bee.flower) {
        return {};
    }

    // It hovers just above the flower until it carries pollen.
    const QcVec3 above{bee.flower->x + 0.5, bee.flower->y + 0.6 + definition.height * 0.5, bee.flower->z + 0.5};
    const QcVec3 off = above - bodyMiddle(mob, definition);
    if (QcVec3{off.x, 0.0, off.z}.length() < 0.6 && std::abs(off.y) < 0.8) {
        bee.pollinateTicks += ticks;
        if (bee.pollinateTicks >= QcBeeRules::pollinateTicks) {
            bee.pollen = true;
            bee.cropsGrown = 0;
            bee.travelTicks = 0;
        }
    } else {
        bee.travelTicks += ticks;
    }
    return flyTo(mob, definition, above, definition.walkSpeed);
}

std::optional<QcBlockPos> QcBeeBrain::findFlower(const QcCreature &mob, const Context &context) const
{
    const QcBlockPos at = QcPhysics::blockContaining(mob.motion.position);
    for (const QcBlockPos &offset : flowerOffsets()) {
        const QcBlockPos pos = at.offset(offset.x, offset.y, offset.z);
        const std::optional<QcBlockId> block = context.world.blockAt(pos);
        if (block && isFlower(*block)) {
            return pos;
        }
    }
    return std::nullopt;
}

QcBeeBrain::Flight QcBeeBrain::wander(QcCreature &mob, const QcMobDefinition &definition, const Context &context, int ticks)
{
    const QcBeeState &bee = *mob.bee;
    mob.wanderTimer -= context.dt * ticks;
    if (mob.wanderTimer <= 0.0 || mob.blockedLastTick) {
        mob.wanderTimer = 1.0 + m_random.bounded(3.0);
        const double angle = m_random.bounded(2.0 * std::numbers::pi);
        mob.wanderDirection = {std::sin(angle), 0.0, -std::cos(angle)};
        // Far from its hive it wanders back towards it.
        if (bee.hive) {
            const QcVec3 home = middleOf(*bee.hive) - mob.motion.position;
            if (QcVec3{home.x, 0.0, home.z}.length() > QcBeeRules::homeRadius) {
                mob.wanderDirection = QcVec3{home.x, 0.0, home.z}.normalized();
            }
        }
    }
    if (mob.wanderDirection.length() > 0.0) {
        mob.yaw = QcMobSteering::yawTowards(mob.wanderDirection);
    }
    return {{mob.wanderDirection * 0.6, definition.walkSpeed}, std::nullopt};
}

void QcBeeBrain::growCrops(QcCreature &mob, const Context &context, int ticks)
{
    QcBeeState &bee = *mob.bee;
    // A chance of 1 in cropGrowOdds per tick: of `ticks` in cropGrowOdds over these ticks.
    if (!bee.pollen || bee.cropsGrown >= QcBeeRules::maxCropsGrown || m_random.bounded(QcBeeRules::cropGrowOdds) >= ticks) {
        return;
    }
    for (int depth = 1; depth <= QcBeeRules::cropGrowDepth; ++depth) {
        const QcBlockPos pos = QcPhysics::blockContaining(mob.motion.position).offset(0, -depth, 0);
        const std::optional<QcBlockId> block = context.world.blockAt(pos);
        if (block && m_content.isValidBlock(*block) && m_content.block(*block).crop.isCrop()) {
            bee.grows = pos;
            return;
        }
    }
}
