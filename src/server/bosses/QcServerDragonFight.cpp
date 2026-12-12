// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcServerDragonFight.h"

#include "common/content/mobs/QcMobHitbox.h"
#include "common/core/QcWorldConstants.h"
#include "common/physics/QcPhysics.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/explosions/QcServerExplosions.h"
#include "server/items/QcServerExperience.h"
#include "worldgen/end/QcEndGateways.h"

#include <QSet>

#include <algorithm>
#include <cmath>

namespace {

// The dragon kind the boss of the current dimension of `state` names; none without one.
std::optional<QcCreatureKindId> bossKind(const QcServerState &state)
{
    const QString &boss = state.current().definition().boss;
    const std::optional<QcCreatureKindId> kind = boss.isEmpty() ? std::nullopt : state.content().mobKind(boss);
    return kind && state.content().mobs()[*kind].dragon ? kind : std::nullopt;
}

// The arena of the current dimension of `state` for the dragon `dragon`; none without one.
std::optional<QcBossArena> arenaOf(const QcServerState &state, const QcDragonDefinition &dragon)
{
    const std::optional<QcBlockId> portal = state.content().blockId(dragon.exitPortal);
    return portal ? state.world().generator().bossArena(*portal) : std::nullopt;
}

// The arena of the boss of the current dimension of `state`; none without a boss or an arena.
std::optional<QcBossArena> bossArena(const QcServerState &state)
{
    const std::optional<QcCreatureKindId> kind = bossKind(state);
    if (!kind) {
        return std::nullopt;
    }
    const std::optional<QcDragonDefinition> &dragon = state.content().mobs()[*kind].dragon;
    return dragon ? arenaOf(state, *dragon) : std::nullopt;
}

// The cell over the highest block of the column of `cell` of `world`, at least `cell` (the role
// model's egg on the height map above the exit portal).
QcBlockPos aboveColumn(const QcServerWorld &world, QcBlockPos cell)
{
    for (int y = QcWorld::worldHeight - 1; y >= cell.y; --y) {
        const std::optional<QcBlockId> block = world.blockAt({cell.x, y, cell.z});
        if (block && *block != qcAirBlockId) {
            return {cell.x, std::min(y + 1, QcWorld::worldHeight - 1), cell.z};
        }
    }
    return cell;
}

} // namespace

QcServerDragonFight::QcServerDragonFight(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks)
    : m_state(state)
    , m_sounds(sounds)
    , m_blocks(blocks)
{
}

int QcServerDragonFight::deathTicks(const QcMobDefinition &definition)
{
    const double seconds = definition.dragon ? definition.dragon->deathSeconds : 0.0;
    return std::max(1, static_cast<int>(std::lround(seconds / QcPhysics::tickDuration)));
}

void QcServerDragonFight::tick()
{
    beginIfDue();
    track();

    QList<quint32> dying;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        if (mob.deathRuns()) {
            dying.append(mob.id);
        }
    }
    for (const quint32 id : dying) {
        die(id);
    }
}

void QcServerDragonFight::breakWalls()
{
    QList<quint32> flying;
    for (const QcCreature &mob : m_state.entities().creatures().mobs()) {
        if (mob.dragon && !mob.deathRuns()) {
            flying.append(mob.id);
        }
    }
    for (const quint32 id : flying) {
        if (const QcCreature *mob = m_state.entities().creatures().find(id)) {
            grief(*mob, m_state.content().mobs()[mob->type]);
        }
    }
}

bool QcServerDragonFight::portalOpen(QcServerState &state)
{
    const std::optional<QcBossArena> arena = bossArena(state);
    if (!arena || arena->openPortal.isEmpty()) {
        return false;
    }
    return std::ranges::all_of(arena->openPortal, [&state](QcPlacedBlock block) {
        state.world().loadChunk(block.pos.chunk());
        return state.world().blockAt(block.pos) == block.block;
    });
}

QList<QcChunkPos> QcServerDragonFight::arenaChunks(const QcServerState &state)
{
    if (state.current().clients().empty() || !bossArena(state)) {
        return {};
    }
    return squareOfArena();
}

QList<QcChunkPos> QcServerDragonFight::squareOfArena()
{
    const qsizetype side = qsizetype{2} * arenaChunkRadius + 1;
    QList<QcChunkPos> chunks;
    chunks.reserve(side * side);
    for (int x = -arenaChunkRadius; x <= arenaChunkRadius; ++x) {
        for (int z = -arenaChunkRadius; z <= arenaChunkRadius; ++z) {
            chunks.append({x, z});
        }
    }
    return chunks;
}

bool QcServerDragonFight::inArena(QcChunkPos chunk)
{
    return std::abs(chunk.x) <= arenaChunkRadius && std::abs(chunk.z) <= arenaChunkRadius;
}

const std::optional<QcBossArena> &QcServerDragonFight::arena()
{
    const QString &name = m_state.current().name();
    const auto known = arenas().constFind(name);
    if (known != arenas().constEnd()) {
        return *known;
    }
    return keepArena(name, bossArena(m_state));
}

bool QcServerDragonFight::arenaLoaded()
{
    if (m_state.current().clients().empty() || !arena()) {
        return false;
    }
    const QList<QcChunkPos> chunks = squareOfArena();
    return std::ranges::all_of(chunks, [this](QcChunkPos chunk) { return m_state.world().chunk(chunk) != nullptr; });
}

void QcServerDragonFight::beginIfDue()
{
    QcServerDimension &dimension = m_state.current();
    const QString &boss = dimension.definition().boss;
    if (boss.isEmpty() || dimension.fight().state().begun || dimension.clients().empty()) {
        return;
    }
    // What the arena holds already (saved creatures in its chunks) is known first.
    if (arena() && !arenaLoaded()) {
        return;
    }
    // Begun once, whatever comes of it: a fight without its creatures has nothing to begin.
    dimension.fight().begin();
    const std::optional<QcCreatureKindId> kind = m_state.content().mobKind(boss);
    const QcCreatureKindId dragonKind = kind.value_or(QcCreatureKindId{});
    const std::optional<QcDragonDefinition> *dragon = kind ? &m_state.content().mobs()[dragonKind].dragon : nullptr;
    if (dragon == nullptr || !*dragon) {
        qCWarning(lcServer) << "The boss" << boss << "of the dimension" << dimension.name() << "is no dragon";
        return;
    }
    // A demonstration world's end has no fight (QcEndGenerator::bossArena).
    const std::optional<QcBossArena> &here = arena();
    if (!here) {
        return;
    }

    QcMobManager &creatures = m_state.entities().creatures();
    const std::optional<QcCreatureKindId> crystal = m_state.content().mobKind((*dragon)->crystals);
    // Crystals in the arena already (a fight.json gone missing) stay the only ones.
    const bool crystalsThere = crystal && std::ranges::any_of(creatures.mobs(), [&crystal](const QcCreature &mob) {
        return mob.type == *crystal && inArena(QcPhysics::blockContaining(mob.motion.position).chunk());
    });
    if (crystal && !crystalsThere) {
        for (const QcBlockPos &feet : here->crystals) {
            m_state.world().loadChunk(feet.chunk());
            creatures.spawn(*crystal, {feet.x + 0.5, static_cast<double>(feet.y), feet.z + 0.5}, m_state.entities().newId());
        }
    }
    // One that came before (a command) is the dragon of the fight.
    const auto before = std::ranges::find_if(creatures.mobs(), [dragonKind](const QcCreature &mob) { return mob.type == dragonKind; });
    dimension.fight().adopt(before != creatures.mobs().end() ? before->uid : bringDragon(dragonKind));
    qCInfo(lcServer) << "The dragon fight of" << dimension.name() << "began";
}

void QcServerDragonFight::track()
{
    QcServerDimension &dimension = m_state.current();
    QcDragonFight &fight = dimension.fight();
    const std::optional<QcCreatureKindId> kind = bossKind(m_state);
    // Only with the arena loaded, its creatures with it: a dragon in a chunk still on its way
    // from disk is not gone (the role model's isArenaLoaded).
    if (!kind || !fight.state().begun || fight.state().beaten || !arenaLoaded()) {
        return;
    }
    const QcMobManager &creatures = m_state.entities().creatures();
    const quint64 uid = fight.state().dragon;
    const bool seen = uid != 0 && std::ranges::any_of(creatures.mobs(), [uid](const QcCreature &mob) { return mob.uid == uid; });
    if (!fight.lookedFor(seen)) {
        return;
    }
    // The role model adopts a dragon it finds, else brings a new one.
    const auto other = std::ranges::find_if(creatures.mobs(), [&](const QcCreature &mob) { return mob.type == *kind && mob.uid != 0; });
    fight.adopt(other != creatures.mobs().end() ? other->uid : bringDragon(*kind));
    qCInfo(lcServer) << "The dragon fight of" << dimension.name() << "found its dragon" << fight.state().dragon;
}

quint64 QcServerDragonFight::bringDragon(QcCreatureKindId kind)
{
    const QcVec3 at{0.5, spawnHeight, 0.5};
    m_state.world().loadChunk(QcPhysics::blockContaining(at).chunk());
    QcMobManager &creatures = m_state.entities().creatures();
    const QcCreature *dragon = creatures.find(creatures.spawn(kind, at, m_state.entities().newId()));
    return dragon ? dragon->uid : 0;
}

void QcServerDragonFight::die(quint32 id)
{
    QcCreature *mob = m_state.entities().creatures().find(id);
    if (!mob) {
        return;
    }
    const QcMobDefinition &definition = m_state.content().mobs()[mob->type];
    QcDragonState &state = *mob->dragon;
    const int total = deathTicks(definition);
    const int tick = ++state.phaseTicks;
    mob->motion.position.y += definition.dragon->deathRise * QcPhysics::tickDuration; // NOLINT(bugprone-unchecked-optional-access): only creatures of Ai::Dragon carry its state
    mob->motion.velocity = {};
    state.velocity = {};
    state.settle();

    if (tick == 1) {
        m_sounds.playEverywhere(definition.deathSound, mob->motion.position);
        // The player who dealt the last blow killed it.
        for (const auto &client : m_state.clients()) {
            if (mob->struckBy != 0 && client->id == mob->struckBy) {
                m_state.advancements().trigger(*client, {.trigger = QcAdvancementTrigger::EntityKilled, .entity = definition.name, .projectile = {}});
            }
        }
    }
    mob->hurtUnsent = mob->hurtUnsent || tick % flashTicks == 1;
    if (tick >= static_cast<int>(total * blastsFrom)) {
        showBurst(*mob);
    }

    // Only the fight's own dragon wins it: one called in beside it does not.
    const bool own = mob->uid != 0 && mob->uid == m_state.current().fight().state().dragon;
    const int experience = experienceOf(definition, own);
    const QcVec3 orbs = mob->motion.position;
    if (tick > static_cast<int>(total * experienceFrom) && tick % experienceEvery == 0) {
        QcServerExperience::drop(m_state, static_cast<int>(std::floor(experience * experienceShare)), orbs);
    }
    if (tick < total) {
        return;
    }
    QcServerExperience::drop(m_state, static_cast<int>(std::floor(experience * lastShare)), orbs);
    m_state.entities().creatures().remove(id);
    if (own) {
        win(definition);
    }
}

int QcServerDragonFight::experienceOf(const QcMobDefinition &definition, bool own) const
{
    if (!definition.dragon) {
        return 0;
    }
    const bool first = own && fightsHere(definition) && !m_state.current().fight().state().everBeaten;
    return first ? definition.dragon->experience : definition.dragon->laterExperience;
}

bool QcServerDragonFight::fightsHere(const QcMobDefinition &definition) const
{
    return !definition.name.isEmpty() && m_state.current().definition().boss == definition.name;
}

void QcServerDragonFight::win(const QcMobDefinition &definition)
{
    if (!fightsHere(definition) || !definition.dragon) {
        return;
    }
    QcDragonFight &fight = m_state.current().fight();
    const bool first = !fight.state().everBeaten;
    fight.beat();
    const QcDragonDefinition &dragon = *definition.dragon;
    const std::optional<QcBossArena> arena = arenaOf(m_state, dragon);
    if (!arena) {
        return;
    }
    openGateway(*arena, dragon);
    for (const QcPlacedBlock &block : arena->openPortal) {
        m_state.world().loadChunk(block.pos.chunk());
        m_blocks.setAndBroadcast(block.pos, block.block);
    }
    const std::optional<QcBlockId> egg = m_state.content().blockId(dragon.egg);
    const QcBlockPos eggAt = aboveColumn(m_state.world(), arena->egg);
    if (first && egg) {
        m_blocks.setAndBroadcast(eggAt, *egg);
    }
    qCInfo(lcServer) << "The dragon of" << m_state.current().name() << "is beaten; the exit portal is open below" << eggAt.x << eggAt.y << eggAt.z;
}

void QcServerDragonFight::openGateway(const QcBossArena &arena, const QcDragonDefinition &dragon)
{
    QcDragonFight &fight = m_state.current().fight();
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> gateway = content.blockId(dragon.gateway);
    const std::optional<QcBlockId> frame = gateway ? content.blockId(content.block(*gateway).gateway.value_or(QcGatewayDefinition{}).frame) : std::nullopt;
    if (!frame || fight.state().gateways >= arena.gateways.size()) {
        return;
    }
    const QcBlockPos at = arena.gateways[fight.state().gateways];
    fight.openGateway();
    const QList<QcPlacedBlock> blocks = QcEndGateways::frame(at, *gateway, *frame);
    for (const QcPlacedBlock &block : blocks) {
        m_state.world().loadChunk(block.pos.chunk());
        m_blocks.setAndBroadcast(block.pos, block.block);
    }
    qCInfo(lcServer) << "An end gateway opened at" << at.x << at.y << at.z;
}

void QcServerDragonFight::grief(const QcCreature &mob, const QcMobDefinition &definition)
{
    if (!definition.dragon || !mob.mayGrief(m_state.info().mobGriefing)) {
        return;
    }
    const QList<bool> &spared = sparedBy(definition);
    const QList<QcBlockPos> cells = QcMobHitboxes::bodyCells(definition.hitboxes, QcMobHitboxes::boxes(definition.hitboxes, mob.motion.position, mob.yaw));
    QSet<QcBlockPos> broken;
    for (const QcBlockPos &cell : cells) {
        const std::optional<QcBlockId> block = m_state.world().blockAt(cell);
        if (block && *block != qcAirBlockId && m_state.content().isValidBlock(*block) && !spared[static_cast<qsizetype>(*block)]) {
            broken.insert(cell);
        }
    }
    if (broken.isEmpty()) {
        return;
    }
    // The role model removes them without drops and shows a burst there.
    for (const QcBlockPos &cell : std::as_const(broken)) {
        m_blocks.setAndBroadcast(cell, qcAirBlockId);
    }
    const QcBlockPos shown = *broken.cbegin();
    QcServerExplosions::show(m_state, {shown.x + 0.5, shown.y + 0.5, shown.z + 0.5}, wallBurstPower);
}

const QList<bool> &QcServerDragonFight::sparedBy(const QcMobDefinition &definition)
{
    const auto known = spared().constFind(definition.name);
    if (known != spared().constEnd()) {
        return *known;
    }
    const QcContentRegistry &content = m_state.content();
    QList<bool> spared(content.stateCount(), false);
    const QStringList &names = definition.dragon->spares; // NOLINT(bugprone-unchecked-optional-access): grief() checked it
    for (qsizetype id = 0; id < content.stateCount(); ++id) {
        spared[id] = names.contains(content.block(static_cast<QcBlockId>(id)).name);
    }
    return keepSpared(definition.name, spared);
}

void QcServerDragonFight::showBurst(const QcCreature &mob)
{
    QRandomGenerator &random = m_state.random();
    const auto spread = [&random](double reach) { return (random.generateDouble() - 0.5) * 2.0 * reach; };
    const QcVec3 centre = mob.motion.position + QcVec3{spread(blastSpread), 2.0 + spread(blastSpread / 2.0), spread(blastSpread)};
    QcServerExplosions::show(m_state, centre, blastPower);
}
