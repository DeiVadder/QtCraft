// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcServerDragonRevival.h"

#include "common/geometry/QcAabb.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/bosses/QcServerDragonFight.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerState.h"
#include "server/explosions/QcServerExplosions.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace {

// The box of `mob` of `definition` (its feet in the middle of the bottom).
QcAabb bodyOf(const QcCreature &mob, const QcMobDefinition &definition)
{
    const QcVec3 &at = mob.motion.position;
    const double half = definition.width / 2.0;
    return {{at.x - half, at.y, at.z - half}, {at.x + half, at.y + definition.height, at.z + half}};
}

QcAabb cellBox(QcBlockPos cell)
{
    return {{static_cast<double>(cell.x), static_cast<double>(cell.y), static_cast<double>(cell.z)}, {cell.x + 1.0, cell.y + 1.0, cell.z + 1.0}};
}

// The persistent ids of the crystals `crystal` (of `definition`) among `mobs` whose bodies touch
// `box`.
QList<quint64> crystalsTouching(const QList<QcCreature> &mobs, QcCreatureKindId crystal, const QcMobDefinition &definition, const QcAabb &box)
{
    QList<quint64> touching;
    for (const QcCreature &mob : mobs) {
        if (mob.type == crystal && mob.uid != 0 && bodyOf(mob, definition).intersects(box)) {
            touching.append(mob.uid);
        }
    }
    return touching;
}

// Sets the blocks of `blocks` that are air (`air`) or not and that the world does not hold yet.
void setChanged(QcServerState &state, QcServerBlocks &setter, const QList<QcPlacedBlock> &blocks, bool air)
{
    for (const QcPlacedBlock &block : blocks) {
        if ((block.block == qcAirBlockId) != air) {
            continue;
        }
        state.world().loadChunk(block.pos.chunk());
        if (state.world().blockAt(block.pos) != block.block) {
            setter.setAndBroadcast(block.pos, block.block);
        }
    }
}

} // namespace

QcServerDragonRevival::QcServerDragonRevival(QcServerState &state, QcServerBlocks &blocks, QcServerExplosions &explosions, QcServerDragonFight &fight)
    : m_state(state)
    , m_blocks(blocks)
    , m_explosions(explosions)
    , m_fight(fight)
{
}

void QcServerDragonRevival::tick()
{
    QcDragonFight &fight = m_state.current().fight();
    const QcDragonDefinition *dragon = this->dragon();
    // Only with players there and the arena loaded, its creatures with it (the role model's
    // fight ticks only with players near); a crystal placed before waits for that.
    if (dragon == nullptr || !m_fight.arenaLoaded()) {
        return;
    }
    // A loaded arena exists; the check only spells that out.
    const std::optional<QcBossArena> &placed = m_fight.arena();
    if (!placed) {
        return;
    }
    const bool asked = fight.takeRevivalAsk();
    const QcBossArena &arena = *placed;
    const std::optional<QcDragonFight::Revival> revival = fight.state().revival;
    if (!revival) {
        // The role model's tryRespawn: after a crystal was placed, in a fight that was won.
        const std::optional<QList<quint64>> crystals = asked && fight.state().beaten ? crystalsOnPortal(arena, *dragon) : std::nullopt;
        if (crystals) {
            begin(arena, *crystals);
        }
        return;
    }
    if (!crystalsStand(*revival)) {
        abort(arena);
        return;
    }
    step(arena, *dragon);
    if (fight.state().revival) {
        aim(*fight.state().revival);
    }
}

std::optional<QcBlockPos> QcServerDragonRevival::beamTarget()
{
    const std::optional<QcDragonFight::Revival> &revival = m_state.current().fight().state().revival;
    if (!revival) {
        return std::nullopt;
    }
    const std::optional<QcBossArena> &arena = m_fight.arena();
    if (revival->stage != QcRevivalStage::SummoningPillars || !arena || arena->crystals.isEmpty()) {
        return beamMiddle;
    }
    return arena->crystals[std::min(revival->ticks / pillarTicks, static_cast<int>(arena->crystals.size()) - 1)];
}

const QcDragonDefinition *QcServerDragonRevival::dragon() const
{
    const QString &boss = m_state.current().definition().boss;
    const std::optional<QcCreatureKindId> kind = boss.isEmpty() ? std::nullopt : m_state.content().mobKind(boss);
    if (!kind) {
        return nullptr;
    }
    const std::optional<QcDragonDefinition> &dragon = m_state.content().mobs()[*kind].dragon;
    return dragon ? &*dragon : nullptr;
}

std::optional<QList<quint64>> QcServerDragonRevival::crystalsOnPortal(const QcBossArena &arena, const QcDragonDefinition &dragon) const
{
    const std::optional<QcCreatureKindId> crystal = m_state.content().mobKind(dragon.crystals);
    if (!crystal || arena.revivalCells.isEmpty()) {
        return std::nullopt;
    }
    const QcMobDefinition &kind = m_state.content().mobs()[*crystal];
    QList<quint64> found;
    for (const QcBlockPos &cell : arena.revivalCells) {
        const QList<quint64> touching = crystalsTouching(m_state.entities().creatures().mobs(), *crystal, kind, cellBox(cell));
        if (touching.isEmpty()) {
            return std::nullopt;
        }
        for (const quint64 uid : touching) {
            if (!found.contains(uid)) {
                found.append(uid);
            }
        }
    }
    return found;
}

void QcServerDragonRevival::begin(const QcBossArena &arena, const QList<quint64> &crystals)
{
    m_state.current().fight().beginRevival(crystals);
    // The role model takes the open portal away and builds it closed.
    setChanged(m_state, m_blocks, arena.closedPortal, true);
    setChanged(m_state, m_blocks, arena.closedPortal, false);
    qCInfo(lcServer) << "The dragon of" << m_state.current().name() << "is called back by" << crystals.size() << "crystals";
}

bool QcServerDragonRevival::crystalsStand(const QcDragonFight::Revival &revival) const
{
    const auto &mobs = m_state.entities().creatures().mobs();
    return std::ranges::all_of(revival.crystals, [&mobs](quint64 uid) {
        return std::ranges::any_of(mobs, [uid](const QcCreature &mob) { return mob.uid == uid; });
    });
}

void QcServerDragonRevival::aim(const QcDragonFight::Revival &revival)
{
    const std::optional<QcBlockPos> target = beamTarget();
    for (QcCreature &mob : m_state.entities().creatures().editableMobs()) {
        if (mob.uid == 0) {
            continue;
        }
        // The role model's four turn to the middle or the pillar summoned, the new pillars'
        // crystals beam to the middle until the dragon comes.
        if (revival.crystals.contains(mob.uid)) {
            setBeam(mob, target);
        } else if (revival.pillarCrystals.contains(mob.uid)) {
            mob.invulnerable = true;
            setBeam(mob, beamMiddle);
        }
    }
}

void QcServerDragonRevival::release(const QcDragonFight::Revival &revival)
{
    for (QcCreature &mob : m_state.entities().creatures().editableMobs()) {
        if (mob.uid == 0 || (!revival.crystals.contains(mob.uid) && !revival.pillarCrystals.contains(mob.uid))) {
            continue;
        }
        mob.invulnerable = false;
        setBeam(mob, std::nullopt);
    }
}

void QcServerDragonRevival::setBeam(QcCreature &crystal, std::optional<QcBlockPos> target)
{
    if (crystal.beamTarget == target) {
        return;
    }
    crystal.beamTarget = target;
    m_state.entities().markStale(crystal.id);
}

void QcServerDragonRevival::abort(const QcBossArena &arena)
{
    QcDragonFight &fight = m_state.current().fight();
    release(*fight.state().revival); // NOLINT(bugprone-unchecked-optional-access): only called with a revival under way
    fight.endRevival(false);
    // The pillars stay. The role model's onCrystalDestroyed leaves the portal closed until the
    // next fight; ours opens it again, so a broken call does not lock the way home (E-1380).
    setChanged(m_state, m_blocks, arena.openPortal, true);
    setChanged(m_state, m_blocks, arena.openPortal, false);
    qCInfo(lcServer) << "The revival of the dragon of" << m_state.current().name() << "broke off: a crystal on the portal is gone";
}

void QcServerDragonRevival::step(const QcBossArena &arena, const QcDragonDefinition &dragon)
{
    QcDragonFight &fight = m_state.current().fight();
    const QcDragonFight::Revival revival = *fight.state().revival; // NOLINT(bugprone-unchecked-optional-access): tick() checked it
    switch (revival.stage) {
    case QcRevivalStage::Start:
        fight.advanceRevival(QcRevivalStage::PreparingPillars, 0);
        return;
    case QcRevivalStage::PreparingPillars:
        if (revival.ticks >= preparingTicks) {
            fight.advanceRevival(QcRevivalStage::SummoningPillars, 0);
        } else {
            fight.advanceRevival(QcRevivalStage::PreparingPillars, revival.ticks + 1);
        }
        return;
    case QcRevivalStage::SummoningPillars:
        summonPillar(arena, dragon, revival.ticks);
        return;
    case QcRevivalStage::SummoningDragon:
        summonDragon(revival.ticks);
        return;
    }
}

void QcServerDragonRevival::summonPillar(const QcBossArena &arena, const QcDragonDefinition &dragon, int ticks)
{
    QcDragonFight &fight = m_state.current().fight();
    const int index = ticks / pillarTicks;
    if (index >= arena.crystals.size()) {
        fight.advanceRevival(QcRevivalStage::SummoningDragon, 0);
        return;
    }
    // The beams turn to the pillar at the start of its share, it rises at the end.
    if (ticks % pillarTicks == pillarTicks - 1) {
        rebuildPillar(arena, dragon, index);
    }
    fight.advanceRevival(QcRevivalStage::SummoningPillars, ticks + 1);
}

void QcServerDragonRevival::rebuildPillar(const QcBossArena &arena, const QcDragonDefinition &dragon, int index)
{
    const QList<QcPlacedBlock> blocks = m_state.world().generator().bossPillar(index);
    const QcBlockPos top = arena.crystals[index];
    const QcVec3 feet{top.x + 0.5, static_cast<double>(top.y), top.z + 0.5};
    const std::optional<QcCreatureKindId> crystal = m_state.content().mobKind(dragon.crystals);
    QcMobManager &creatures = m_state.entities().creatures();

    // As in the role model: the room cleared, a blast on the top, then the pillar.
    const QcVec3 centre{top.x + 0.5, top.y - 1.0, top.z + 0.5};
    setChanged(m_state, m_blocks, blocks, true);
    m_explosions.explode({.centre = centre, .power = pillarBlastPower, .breaksBlocks = true, .fire = false});
    setChanged(m_state, m_blocks, blocks, false);
    if (!crystal) {
        return;
    }
    destroyOldCrystals(*crystal, feet, centre);
    const QcCreature *seated = creatures.find(creatures.spawn(*crystal, feet, m_state.entities().newId()));
    if (seated != nullptr && seated->uid != 0) {
        m_state.current().fight().addPillarCrystal(seated->uid);
    }
}

void QcServerDragonRevival::destroyOldCrystals(QcCreatureKindId crystal, const QcVec3 &feet, const QcVec3 &centre)
{
    // The role model's blast destroys a crystal still on the pillar; a crystal broken by a blast
    // bursts no further (QcMobManager::noteBurst). One the blast did not reach goes the same way.
    QcMobManager &creatures = m_state.entities().creatures();
    QList<quint32> old;
    for (const QcCreature &mob : creatures.mobs()) {
        if (mob.type == crystal && (mob.motion.position - feet).length() < 1.0) {
            old.append(mob.id);
        }
    }
    for (const quint32 id : std::as_const(old)) {
        const double health = creatures.find(id) != nullptr ? creatures.find(id)->health : 0.0;
        std::ignore = creatures.damage({.creature = id, .damage = health + 1.0, .from = centre, .knockback = 0.0, .blast = true});
    }
}

void QcServerDragonRevival::summonDragon(int ticks)
{
    if (ticks >= summonTicks) {
        finish();
        return;
    }
    m_state.current().fight().advanceRevival(QcRevivalStage::SummoningDragon, ticks + 1);
}

void QcServerDragonRevival::finish()
{
    QcDragonFight &fight = m_state.current().fight();
    const QcDragonFight::Revival revival = *fight.state().revival; // NOLINT(bugprone-unchecked-optional-access): only called with a revival under way
    QcMobManager &creatures = m_state.entities().creatures();
    QList<QcVec3> blasts;
    for (const quint64 uid : revival.crystals) {
        const auto it = std::ranges::find(creatures.mobs(), uid, &QcCreature::uid);
        if (it != creatures.mobs().end()) {
            blasts.append(it->motion.position);
            creatures.remove(it->id);
        }
    }
    for (const QcVec3 &at : std::as_const(blasts)) {
        m_explosions.explode({.centre = at, .power = crystalBlastPower, .breaksBlocks = false, .fire = false});
    }
    release(revival);
    fight.endRevival(true);

    const std::optional<QcCreatureKindId> kind = m_state.content().mobKind(m_state.current().definition().boss);
    fight.adopt(kind ? m_fight.bringDragon(*kind) : 0);
    const QString &name = m_state.current().definition().boss;
    for (QcServerClient *client : m_state.current().clients()) {
        const QcVec3 &at = client->motion.position;
        if (client->hasBody() && std::hypot(at.x, at.z) <= noticeReach) {
            m_state.advancements().trigger(*client, {.trigger = QcAdvancementTrigger::EntitySummoned, .entity = name});
        }
    }
    qCInfo(lcServer) << "The dragon of" << m_state.current().name() << "came back";
}
