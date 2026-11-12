// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/chunks/QcChunkLoading.h"

#include "server/blocks/QcBlockUpdateQueue.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerState.h"
#include "server/machines/QcBlockScreens.h"
#include "server/spawners/QcFurnishing.h"
#include "server/storage/QcBlockEntityRecords.h"
#include "server/storage/QcEntityRecords.h"

#include <QElapsedTimer>

#include <algorithm>

namespace {

// Admitting or unloading chunks longer than this in one tick is logged with what it did.
constexpr qint64 slowPhaseMs = 20;

// Sorted, so the same world loads and unloads in the same order.
QList<QcChunkPos> sorted(QList<QcChunkPos> chunks)
{
    std::ranges::sort(chunks, {}, [](QcChunkPos chunk) { return std::pair{chunk.x, chunk.z}; });
    return chunks;
}

QList<QcChunkPos> sorted(const QSet<QcChunkPos> &chunks)
{
    return sorted(QList<QcChunkPos>(chunks.cbegin(), chunks.cend()));
}

template<typename Value>
QList<QcChunkPos> sortedKeys(const QHash<QcChunkPos, Value> &hash)
{
    return sorted(QList<QcChunkPos>(hash.keyBegin(), hash.keyEnd()));
}

} // namespace

QcChunkLoading::QcChunkLoading(QcServerState &state, QcServerBlocks &blocks, QcBlockUpdateQueue &updates)
    : m_state(state)
    , m_blocks(blocks)
    , m_updates(updates)
    , m_loading([&state, &updates] { return std::make_unique<Loading>(state, updates); })
{
    // Chunks also arrive outside a Scope (a command that loads a chunk of another dimension).
    m_state.addDimensionWiring([this](QcServerDimension &dimension) {
        dimension.world().setArrivalHandler([this, &dimension](QcChunkIo::Arrival &arrival) {
            const QcServerState::Scope scope(m_state, dimension);
            restore(arrival);
        });
        dimension.world().setGroupLoader([this, &dimension](QcChunkPos pos) {
            const QcServerState::Scope scope(m_state, dimension);
            loadGroupNow(pos);
        });
    });
}

QcChunkLoading::Loading &QcChunkLoading::here() const
{
    return m_loading.of(m_state.current());
}

quint64 QcChunkLoading::upcomingTick() const
{
    return m_state.clock().tick() + (m_simulated ? 1 : 0);
}

void QcChunkLoading::loadGroupNow(QcChunkPos pos)
{
    QcServerWorld &world = m_state.world();
    const QcChunkGroups::Group group = QcChunkGroups::of(pos, [this](QcChunkPos chunk) { return marksForLoading(chunk); }, groupLimit());
    if (group.oversize) {
        warnOversize(group);
    }
    QList<QcChunkIo::Arrival> arrivals;
    const QList<QcChunkPos> members = sorted(group.oversize ? QList<QcChunkPos>{pos} : group.chunks);
    for (const QcChunkPos &member : members) {
        if (world.chunk(member)) {
            continue;
        }
        if (const auto waiting = here().waiting.find(member); waiting != here().waiting.end()) {
            arrivals.append(std::move(*waiting));
            here().waiting.erase(waiting);
            here().waitingMarks.remove(member);
            continue;
        }
        arrivals.append(world.produceNow(member));
    }
    for (QcChunkIo::Arrival &arrival : arrivals) {
        world.admit(std::move(arrival));
    }
}

int QcChunkLoading::groupLimit() const
{
    return static_cast<int>(std::max<qint64>(1, m_state.config().limits.chunkGroupLimit));
}

std::optional<quint16> QcChunkLoading::marksForLoading(QcChunkPos pos) const
{
    if (m_state.world().chunk(pos)) {
        return m_state.world().links().marksOf(pos);
    }
    if (const auto waiting = here().waitingMarks.constFind(pos); waiting != here().waitingMarks.cend()) {
        return *waiting;
    }
    // A chunk never stored has no circuits of its own yet (generated circuits link once it is loaded).
    return m_state.world().linkMarksOf(pos);
}

void QcChunkLoading::warnOversize(const QcChunkGroups::Group &group)
{
    ++here().oversizeGroups;
    const QcChunkPos first = group.chunks.constFirst();
    if (!here().oversizeWarned.contains(first)) {
        here().oversizeWarned.insert(first);
        qCWarning(lcServer) << "Circuits around chunk" << first.x << first.z << "connect more than" << groupLimit()
                            << "chunks (chunkGroupLimit); they load chunk by chunk and wait at the edge of the loaded area";
    }
}

void QcChunkLoading::request(QcChunkPos pos)
{
    QcServerWorld &world = m_state.world();
    // Beyond the technical bound of the world (decision E-883) nothing is generated or saved.
    if (!pos.isInsideWorld() || world.chunk(pos) || here().waiting.contains(pos)) {
        return;
    }
    if (m_state.config().loadChunksAtOnce) {
        loadGroupNow(pos);
        return;
    }
    // Asked for before (streaming asks every tick until it comes): its group was asked for then.
    if (world.isRequested(pos)) {
        return;
    }
    const QcChunkGroups::Group group = QcChunkGroups::of(pos, [this](QcChunkPos chunk) { return marksForLoading(chunk); }, groupLimit());
    if (group.oversize) {
        warnOversize(group);
        world.requestChunk(pos);
        return;
    }
    for (const QcChunkPos &member : group.chunks) {
        if (!world.chunk(member) && !here().waiting.contains(member)) {
            world.requestChunk(member);
        }
    }
}

void QcChunkLoading::admitArrivals()
{
    QElapsedTimer timer;
    timer.start();
    QcServerWorld &world = m_state.world();
    const qsizetype loadedBefore = world.loadedChunkCount();
    std::vector<QcChunkIo::Arrival> arrived = world.collectArrivals();
    for (QcChunkIo::Arrival &arrival : arrived) {
        const QcChunkPos pos = arrival.pos;
        here().waitingMarks.insert(pos, world.links().marksOf(*arrival.blocks));
        here().waiting.emplace(pos, std::move(arrival));
    }

    // A chunk enters with its whole group, all in this tick; missing members are asked for.
    const QList<QcChunkPos> waiting = sortedKeys(here().waiting);
    for (const QcChunkPos &pos : waiting) {
        if (here().waiting.contains(pos)) {
            admitGroup(pos);
        }
    }

    // A long admission is named with what it did, so a stall in this phase can be told from one of
    // the whole process (decision E-378).
    if (const qint64 ms = timer.elapsed(); ms >= slowPhaseMs) {
        qCWarning(lcServer) << "Admitting chunks took" << ms << "ms:" << arrived.size() << "arrived," << world.loadedChunkCount() - loadedBefore
                            << "entered," << here().waiting.size() << "wait for their group";
    }
}

void QcChunkLoading::admitGroup(QcChunkPos pos)
{
    QcServerWorld &world = m_state.world();
    const QcChunkGroups::Group group = QcChunkGroups::of(pos, [this](QcChunkPos chunk) { return marksForLoading(chunk); }, groupLimit());
    if (group.oversize) {
        warnOversize(group);
    }
    const QList<QcChunkPos> members = sorted(group.oversize ? QList<QcChunkPos>{pos} : group.chunks);
    const auto present = [&](QcChunkPos member) { return world.chunk(member) || here().waiting.contains(member); };
    if (!std::ranges::all_of(members, present)) {
        for (const QcChunkPos &member : members) {
            if (!present(member)) {
                world.requestChunk(member);
            }
        }
        return;
    }
    for (const QcChunkPos &member : members) {
        if (const auto it = here().waiting.find(member); it != here().waiting.end()) {
            QcChunkIo::Arrival arrival = std::move(*it);
            here().waiting.erase(it);
            here().waitingMarks.remove(member);
            world.admit(std::move(arrival));
        }
    }
}

void QcChunkLoading::restore(QcChunkIo::Arrival &arrival)
{
    const QcChunkPos pos = arrival.pos;
    QStringList warnings = arrival.warnings;
    warnings.append(QcBlockEntityRecords::apply({arrival.blockEntities}, m_state.blockEntities(), m_state.circuits(), m_state.hoppers(),
                                                upcomingTick()));
    // What this version does not read waits for the next save of the chunk (decision E-440).
    m_state.world().blockEntityExtras().keepParts(pos, std::move(arrival.blockEntities.kept));
    // What was kept is fitted to the blocks (a mod took a block away); spills drop in the next tick.
    if (const std::shared_ptr<const QcChunk> chunk = m_state.world().chunk(pos)) {
        m_state.blockEntities().reconcile(*chunk);
        QcBlockScreens::releaseViewers(m_state, pos);
        // Burning fires go on with their steps (decision E-392); fire blocks left without one are
        // adopted as new sparks in the next fire step.
        m_state.world().fires().restore(arrival.blockEntities.fires, upcomingTick(), *chunk);
        // Spawners go on with their kinds and delays; a chunk not furnished yet whose blocks were just
        // generated gets the generator's chest loot and spawner kinds (decision E-520). Blocks read
        // from disk were generated and furnished when they first came; asking again would plan
        // regions on the tick thread for nothing. Only the chunks a generator switch stored in its
        // ring (decision E-1042) come without ever having been furnished: blocks in the version
        // map and no record of block entities. furnish() ends early where nothing could be put in.
        m_state.world().spawners().restore(arrival.blockEntities.spawners, *chunk);
        m_state.world().campfires().restore(arrival.blockEntities.campfires, *chunk);
        m_state.world().signs().restore(arrival.blockEntities.signs, *chunk);
        m_state.world().beacons().restore(arrival.blockEntities.beacons);
        m_state.world().beehives().restore(arrival.blockEntities.hives, *chunk);
        if (arrival.blockEntities.furnished) {
            m_state.world().blockEntityExtras().noteFurnished(pos);
        }
        const bool storedByASwitch = !arrival.hasBlockEntityRecord && m_state.world().isVersionMapped(pos);
        if (arrival.generated || storedByASwitch) {
            QcFurnishing::furnish(m_state, pos);
            // A chunk whose liquids start to flow changes by that, so it arrives generated only once.
            arrival.blockEntities.blockUpdates.append(m_state.world().generator().liquidStartsIn(*chunk));
        }
    }

    const bool commandMode = m_updates.commandMode();
    m_updates.setCommandMode(true);
    for (const QcBlockPos &update : std::as_const(arrival.blockEntities.blockUpdates)) {
        m_updates.queue(update);
    }
    m_updates.setCommandMode(commandMode);

    warnings.append(QcEntityRecords::apply(arrival.entities, m_state.entities()));
    if (arrival.entities.populated) {
        m_state.entities().creatures().notePopulated(pos);
    }
    for (const QString &warning : std::as_const(warnings)) {
        qCWarning(lcServer) << "Chunk" << pos.x << pos.z << warning;
    }
}

void QcChunkLoading::unloadUnneeded()
{
    const QcServerWorld &world = m_state.world();
    if (m_state.config().keepChunksLoaded) {
        return;
    }
    // Nothing that decides which chunks are needed or how they are linked changed since a pass that
    // let none leave (the needed set and the groups are costly to build every tick). keepChangedChunks depends on every block set.
    NeededInputs inputs = neededInputs();
    const bool keepChanged = m_state.config().keepChangedChunks;
    if (!keepChanged && here().settled == inputs) {
        return;
    }
    here().settled.reset();
    const QSet<QcChunkPos> needed = neededChunks();
    QSet<QcChunkPos> candidates;
    const QList<QcChunkPos> loaded = world.loadedChunks();
    for (const QcChunkPos &pos : loaded) {
        if (!needed.contains(pos) && !(keepChanged && world.saves().differsFromGenerated(pos))) {
            candidates.insert(pos);
        }
    }
    // A signal on its way finishes before its chunk leaves (decision E-410); a pass that kept one
    // is not settled, the next tick looks again.
    const QSet<QcChunkPos> held = here().signalChunks.passing(candidates, here().circuitChunks);
    candidates.subtract(held);
    const bool holding = !held.isEmpty();
    here().circuitChunks = circuitChunks();
    if (candidates.isEmpty()) {
        if (!holding) {
            here().settled = std::move(inputs);
        }
        return;
    }

    const QSet<QcChunkPos> leaving = leavingGroups(candidates);
    if (leaving.isEmpty() && !holding) {
        here().settled = std::move(inputs);
    }
    unload(leaving);
}

QSet<QcChunkPos> QcChunkLoading::leavingGroups(const QSet<QcChunkPos> &candidates)
{
    // A group leaves only as a whole, when none of its chunks is needed (decision E-375).
    const auto loadedMarks = [this](QcChunkPos chunk) { return this->loadedMarks(chunk); };
    const qsizetype budget = static_cast<qsizetype>(m_state.config().limits.chunkUnloadsPerTick);
    QSet<QcChunkPos> decided;
    QSet<QcChunkPos> leaving;
    const QList<QcChunkPos> ordered = sorted(candidates);
    for (const QcChunkPos &pos : ordered) {
        if (leaving.size() >= budget) {
            break;
        }
        if (decided.contains(pos)) {
            continue;
        }
        const QcChunkGroups::Group group = QcChunkGroups::of(pos, loadedMarks, groupLimit());
        if (group.oversize) {
            warnOversize(group);
            decided.insert(pos);
            leaving.insert(pos);
            continue;
        }
        const bool unneeded = std::ranges::all_of(group.chunks, [&candidates](QcChunkPos member) { return candidates.contains(member); });
        for (const QcChunkPos &member : group.chunks) {
            decided.insert(member);
            if (unneeded) {
                leaving.insert(member);
            }
        }
    }
    return leaving;
}

std::optional<quint16> QcChunkLoading::loadedMarks(QcChunkPos chunk) const
{
    const QcServerWorld &world = m_state.world();
    return world.chunk(chunk) ? std::optional<quint16>(world.links().marksOf(chunk)) : std::nullopt;
}

QSet<QcChunkPos> QcChunkLoading::circuitChunks() const
{
    QSet<QcChunkPos> kept = here().signalChunks.waitingChunks();
    const QList<QcChunkPos> tickets = here().tickets.chunks();
    for (const QcChunkPos &chunk : tickets) {
        kept.insert(chunk);
    }

    QSet<QcChunkPos> chunks = kept;
    for (const QcChunkPos &chunk : std::as_const(kept)) {
        if (!m_state.world().chunk(chunk)) {
            continue;
        }
        const QcChunkGroups::Group group = QcChunkGroups::of(chunk, [this](QcChunkPos pos) { return loadedMarks(pos); }, groupLimit());
        if (!group.oversize) {
            chunks.unite(QSet<QcChunkPos>(group.chunks.cbegin(), group.chunks.cend()));
        }
    }
    return chunks;
}

void QcChunkLoading::unload(const QSet<QcChunkPos> &chunks)
{
    if (chunks.isEmpty()) {
        return;
    }
    QElapsedTimer timer;
    timer.start();
    QcServerWorld &world = m_state.world();
    // Contents spilled in this tick lie on the ground before the items are taken.
    m_blocks.dropSpills();
    const QHash<QcChunkPos, QcEntityRecord> entities = QcEntityRecords::take(m_state.entities(), chunks);
    const QHash<QcChunkPos, QList<QcBlockPos>> updates = m_updates.takeChunks(chunks);
    const QHash<QcChunkPos, QList<QcBlockPos>> flows = m_state.liquids().takeChunks(chunks);
    const quint64 now = upcomingTick();

    const QList<QcChunkPos> leaving = sorted(chunks);
    for (const QcChunkPos &pos : leaving) {
        QcChunkIo::Departure departure;
        departure.pos = pos;
        departure.blockEntities.chunk = pos;
        departure.blockEntities.kept = world.blockEntityExtras().takeParts(pos);
        departure.blockEntities.takeFrom(m_state.blockEntities(), m_state.circuits(), m_state.hoppers(), now);
        departure.blockEntities.blockUpdates = updates.value(pos);
        departure.blockEntities.blockUpdates.append(flows.value(pos));
        departure.blockEntities.fires = world.fires().takeChunk(pos, now);
        departure.blockEntities.spawners = world.spawners().takeChunk(pos);
        departure.blockEntities.campfires = world.campfires().takeChunk(pos);
        departure.blockEntities.signs = world.signs().takeChunk(pos);
        departure.blockEntities.beacons = world.beacons().savedOf(pos);
        departure.blockEntities.hives = world.beehives().savedOf(pos);
        departure.blockEntities.furnished = world.blockEntityExtras().isFurnished(pos);
        departure.blockEntities.pruneKept();
        departure.entities = entities.value(pos);
        departure.entities.chunk = pos;
        departure.entities.populated = m_state.entities().creatures().isPopulated(pos);
        m_state.entities().creatures().forgetPopulated(pos);
        departure.marks = world.links().marksOf(pos);
        const bool quarantined = world.saves().isQuarantined(pos);
        departure.blocks = world.remove(pos);
        // Back in the world, a signal it took along is held again for a ticket's time (E-410).
        here().signalChunks.forget(pos);
        ++here().unloaded;
        if (!quarantined && world.saves().storage()) {
            world.saves().noteKept(departure);
            world.saves().storage()->keep(std::move(departure));
        }
    }
    if (const qint64 ms = timer.elapsed(); ms >= slowPhaseMs) {
        qCWarning(lcServer) << "Unloading" << chunks.size() << "chunks took" << ms << "ms";
    }
}

void QcChunkLoading::loadStraysNow()
{
    QSet<QcChunkPos> strays;
    const QcServerWorld &world = m_state.world();
    m_state.entities().forEach([&](const QcEntity &entity) {
        if (entity.kind != QcEntityKind::Player && !world.chunk(QcEntities::chunkOf(entity))) {
            strays.insert(QcEntities::chunkOf(entity));
        }
    });
    for (const QcItemEntityManager::Drop &drop : m_state.entities().items().queued()) {
        if (const QcChunkPos chunk = QcPhysics::blockContaining(drop.position).chunk(); !world.chunk(chunk)) {
            strays.insert(chunk);
        }
    }
    const QList<QcChunkPos> ordered = sorted(strays);
    for (const QcChunkPos &chunk : ordered) {
        m_state.world().loadChunk(chunk);
    }
}

QList<QcChunkIo::Departure> QcChunkLoading::departuresForSave()
{
    QcServerWorld &world = m_state.world();
    QHash<QcChunkPos, QcEntityRecord> entities = QcEntityRecords::collect(m_state.entities());
    QHash<QcChunkPos, QcBlockEntityRecord> blockEntities;
    const QList<QcBlockEntityRecord> records =
        QcBlockEntityRecords::collect(m_state.blockEntities(), m_state.circuits(), upcomingTick(), world.blockEntityExtras().keptParts());
    for (const QcBlockEntityRecord &record : records) {
        blockEntities.insert(record.chunk, record);
    }

    QList<QcChunkIo::Departure> departures;
    const QList<QcChunkPos> loaded = sorted(world.loadedChunks());
    departures.reserve(loaded.size());
    for (const QcChunkPos &pos : loaded) {
        if (world.saves().isQuarantined(pos)) {
            continue;
        }
        QcChunkIo::Departure departure;
        departure.pos = pos;
        departure.blocks = world.takeChanged(pos);
        departure.blockEntities = blockEntities.take(pos);
        departure.blockEntities.chunk = pos;
        departure.blockEntities.fires = world.fires().savedOf(pos, upcomingTick());
        departure.blockEntities.spawners = world.spawners().savedOf(pos);
        departure.blockEntities.campfires = world.campfires().savedOf(pos);
        departure.blockEntities.signs = world.signs().savedOf(pos);
        departure.blockEntities.beacons = world.beacons().savedOf(pos);
        departure.blockEntities.hives = world.beehives().savedOf(pos);
        departure.blockEntities.furnished = world.blockEntityExtras().isFurnished(pos);
        // Kept parts go back with the record; tails of entries gone since are dropped for good.
        departure.blockEntities.kept = world.blockEntityExtras().keptParts().value(pos);
        departure.blockEntities.pruneKept();
        world.blockEntityExtras().keepParts(pos, departure.blockEntities.kept);
        departure.entities = entities.take(pos);
        departure.entities.chunk = pos;
        departure.entities.populated = m_state.entities().creatures().isPopulated(pos);
        departure.marks = world.links().marksOf(pos);
        world.saves().noteKept(departure);
        departures.append(std::move(departure));
    }
    if (!blockEntities.isEmpty() || !entities.isEmpty()) {
        qCWarning(lcServer) << "A save found block entities or entities in" << blockEntities.size() + entities.size()
                            << "chunks that are not loaded; they are kept in memory only";
    }
    return departures;
}

QcChunkGroups::Group QcChunkLoading::groupOf(QcChunkPos pos) const
{
    const QcServerWorld &world = m_state.world();
    return QcChunkGroups::of(
        pos, [&world](QcChunkPos chunk) { return world.chunk(chunk) ? std::optional<quint16>(world.links().marksOf(chunk)) : std::nullopt; },
        groupLimit());
}

QcChunkLoading::Numbers QcChunkLoading::numbers() const
{
    Numbers numbers;
    const QcServerWorld &world = m_state.world();
    numbers.loaded = world.loadedChunkCount();
    numbers.stored = world.saves().storedChunkCount();
    numbers.waiting = here().waiting.size() + world.pendingGenerationCount();
    numbers.tickets = here().tickets.count();
    numbers.refusedTickets = here().tickets.refused();
    numbers.forced = m_state.info().forcedChunks.size();
    numbers.spawnChunks = m_state.info().spawnChunkRadius > 0 ? (2 * m_state.info().spawnChunkRadius - 1) * (2 * m_state.info().spawnChunkRadius - 1) : 0;
    numbers.loaders = m_state.world().loaders().count();
    numbers.unsaved = world.saves().storage() ? world.saves().storage()->pendingChunks() : 0;
    numbers.unloaded = here().unloaded;
    numbers.oversizeGroups = here().oversizeGroups;

    // Groups of more than one chunk among the loaded ones.
    QSet<QcChunkPos> seen;
    const QList<QcChunkPos> loaded = world.loadedChunks();
    for (const QcChunkPos &pos : loaded) {
        if (seen.contains(pos) || world.links().marksOf(pos) == 0) {
            continue;
        }
        const QcChunkGroups::Group group = groupOf(pos);
        for (const QcChunkPos &member : group.chunks) {
            seen.insert(member);
        }
        if (group.chunks.size() > 1) {
            ++numbers.groups;
            numbers.largestGroup = std::max(numbers.largestGroup, group.chunks.size());
        }
    }
    return numbers;
}
