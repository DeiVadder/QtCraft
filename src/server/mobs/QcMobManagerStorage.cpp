// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// What QcMobManager keeps with the world (decision E-420): the creatures as stored entries and
// back, with their persistent ids.

#include "server/mobs/QcMobManager.h"

#include "server/core/QcServerLogging.h"

#include <algorithm>

namespace {

// The persistent ids of the creatures in the world.
QSet<quint64> loadedUids(const QList<QcCreature> &mobs)
{
    QSet<quint64> uids;
    for (const QcCreature &mob : mobs) {
        if (mob.persistent) {
            uids.insert(mob.uid);
        }
    }
    return uids;
}

} // namespace

quint64 QcMobManager::uniqueUid(quint64 saved, const QSet<quint64> &taken)
{
    if (!taken.contains(saved)) {
        return saved;
    }

    const quint64 uid = (*m_nextUid)++;
    qCWarning(lcServer).noquote() << QStringLiteral("A loaded creature has the persistent id %1 of another one; it gets %2").arg(saved).arg(uid);
    return uid;
}

QcMobManager::Stored QcMobManager::storedOf(const QcCreature &mob)
{
    const std::optional<QcVillagerRecord> villager =
        mob.isVillager() ? std::optional<QcVillagerRecord>(*mob.villager) : std::nullopt;
    Stored stored;
    stored.type = mob.type;
    stored.position = mob.motion.position;
    stored.yaw = mob.yaw;
    stored.health = mob.health;
    stored.breedCooldown = mob.breedCooldown;
    stored.growUp = mob.growUp;
    stored.bred = mob.bred;
    stored.villager = villager;
    stored.uid = mob.uid;
    if (mob.effects) {
        stored.effects = mob.effects->all();
    }
    stored.layTimer = mob.layTimer;
    stored.kept = mob.kept;
    stored.playerBuilt = mob.golem && mob.golem->playerBuilt;
    stored.hydraCharge = mob.hydra ? mob.hydra->chargeTicks : 0;
    stored.hornsLost = mob.hornsLost;
    stored.bee = mob.bee ? std::optional<QcBeeRecord>(mob.bee->record()) : std::nullopt;
    if (mob.dragon) {
        stored.dragonPhase = mob.dragon->phase;
        stored.dragonTicks = mob.dragon->phaseTicks;
    }
    stored.carried = mob.carried;
    stored.keptForBlock = mob.keptForBlock && mob.carried != qcAirBlockId;
    stored.confined = mob.confined;
    stored.saddled = mob.saddled;
    stored.noAi = mob.noAi;
    if (mob.isTame()) {
        stored.tame = QcTameState{.owner = mob.tame->owner, .sitting = mob.tame->sitting, .collar = mob.tame->collar};
    }
    stored.parentUid = mob.parentUid;
    stored.parentChunk = mob.parentChunk;
    stored.name = mob.name;
    if (mob.barter && mob.barter->holds()) {
        stored.barter = mob.barter->saved();
    }
    return stored;
}

QList<QcMobManager::Stored> QcMobManager::persistentMobs() const
{
    QList<Stored> stored;
    for (const QcCreature &mob : m_mobs) {
        if (mob.persistent) {
            stored.append(storedOf(mob));
        }
    }
    return stored;
}

void QcMobManager::restore(const QList<Stored> &mobs, const QSet<QcChunkPos> &populated, const std::function<quint32()> &nextEntityId)
{
    m_populated.unite(populated);
    QSet<quint64> uids = loadedUids(m_mobs);
    for (const Stored &stored : mobs) {
        if (!m_content->mobs().contains(stored.type)) {
            continue;
        }

        QcCreature mob;
        mob.id = nextEntityId();
        mob.type = stored.type;
        mob.motion.position = stored.position;
        mob.yaw = stored.yaw;
        // Only a dragon saved while its death ran keeps no health (decision E-1262).
        const bool dying = m_content->mobs()[stored.type].dragon && stored.dragonPhase == QcDragonPhase::Dying;
        mob.health = std::clamp(stored.health, dying ? 0.0 : 0.1, m_content->mobs()[stored.type].maxHealth);
        mob.persistent = true;
        mob.dormant = true;
        mob.breedCooldown = std::max(0.0, stored.breedCooldown);
        mob.growUp = std::max(0.0, stored.growUp);
        mob.bred = stored.bred;
        mob.kept = stored.kept;
        if (!stored.effects.isEmpty()) {
            mob.effects.emplace().restore(stored.effects);
        }
        mob.layTimer = stored.layTimer;
        mob.parentUid = stored.parentUid;
        mob.parentChunk = stored.parentChunk;
        mob.confined = stored.confined;
        mob.noAi = stored.noAi;
        mob.name = stored.name;
        if (stored.tame && !stored.tame->owner.isEmpty()) {
            mob.tame.emplace(QcTameState{.owner = stored.tame->owner, .sitting = stored.tame->sitting, .collar = stored.tame->collar});
            mob.pose = stored.tame->sitting ? QcPose::Sitting : QcPose::Standing;
        }
        carryBlock(mob, stored.carried);
        mob.keptForBlock = stored.keptForBlock && mob.carried != qcAirBlockId;
        mob.saddled = stored.saddled;
        mob.hornsLost = std::min<quint8>(stored.hornsLost, 2);
        // The counter is saved with the chunks in one journal, so it lies beyond every saved id; this
        // only guards against a world.json put back by hand.
        *m_nextUid = std::max(*m_nextUid, stored.uid + 1);
        mob.uid = uniqueUid(stored.uid, uids);
        uids.insert(mob.uid);
        mob.restoreBrainState(m_content->mobs()[stored.type], stored.playerBuilt, stored.hydraCharge, stored.bee);
        if (dying) {
            mob.resumeDeath(stored.dragonTicks);
        }
        if (m_content->mobs()[stored.type].barter) {
            mob.barter.emplace(stored.barter.value_or(QcBarterState{}));
        }
        if (m_content->mobs()[stored.type].villager) {
            static_cast<QcVillagerRecord &>(mob.villager.emplace()) = stored.villager.value_or(QcVillagerRecord{});
            // A profession the content no longer has (a mod was removed): unemployed.
            const QcVillagerSettings &species = m_content->villagerSettingsOf(stored.type);
            if (!species.profession(mob.villager->profession)) {
                mob.villager->profession = species.unemployed;
            }
        }
        m_mobs.append(std::move(mob));
        ++m_generation;
    }
    relinkFamilies();
}
