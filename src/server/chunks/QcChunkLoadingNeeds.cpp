// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The chunks QcChunkLoading keeps loaded: around players, spawn, forced chunks, chunk loaders, the
// arena of a dragon fight, and the tickets of signals and camera flights.

#include "server/chunks/QcChunkLoading.h"

#include "server/bosses/QcServerDragonFight.h"
#include "server/chunks/QcChunkStreaming.h"
#include "server/core/QcServerState.h"
#include "server/storage/QcBlockEntityRecords.h"

#include <algorithm>

namespace {

// Sorted, so the same world asks for tickets in the same order.
QList<QcChunkPos> sorted(const QSet<QcChunkPos> &chunks)
{
    QList<QcChunkPos> list(chunks.cbegin(), chunks.cend());
    std::ranges::sort(list, {}, [](QcChunkPos chunk) { return std::pair{chunk.x, chunk.z}; });
    return list;
}

} // namespace

template<typename Visit>
void QcChunkLoading::forPlayerChunks(Visit visit) const
{
    for (const auto &client : m_state.clients()) {
        for (const QcChunkPos &chunk : std::as_const(client->view.sentChunks)) {
            visit(chunk);
        }
        const QcChunkPos centre = QcChunkStreaming::chunkOf(client->motion.position);
        const int radius = client->view.distance > 0 ? client->view.distance : m_state.config().viewDistance;
        for (int dx = -radius; dx <= radius; ++dx) {
            for (int dz = -radius; dz <= radius; ++dz) {
                visit(QcChunkPos{centre.x + dx, centre.z + dz});
            }
        }
    }
}

template<typename Visit>
void QcChunkLoading::forSpawnChunks(Visit visit) const
{
    // Spawn chunks only stay in the dimension of the world spawn (decision E-1110).
    if (&m_state.current() != &m_state.spawnDimension()) {
        return;
    }
    const int radius = m_state.info().spawnChunkRadius;
    if (radius <= 0) {
        return;
    }
    const QcChunkPos spawn = m_state.spawnPoint().column().chunk();
    for (int dx = 1 - radius; dx < radius; ++dx) {
        for (int dz = 1 - radius; dz < radius; ++dz) {
            visit(QcChunkPos{spawn.x + dx, spawn.z + dz});
        }
    }
}

template<typename Visit>
void QcChunkLoading::forKeptChunks(Visit visit) const
{
    forSpawnChunks(visit);
    // The arena of a dragon fight while players are there (decision E-1260; the neededInputs of
    // the players cover it).
    const QList<QcChunkPos> arena = QcServerDragonFight::arenaChunks(m_state);
    for (const QcChunkPos &chunk : arena) {
        visit(chunk);
    }
    // world.json keeps the forced chunks of the overworld (decision E-988).
    const QList<QcChunkPos> forced = m_state.current().isOverworld() ? m_state.info().forcedChunks : QList<QcChunkPos>();
    for (const QcChunkPos &chunk : forced) {
        visit(chunk);
    }
    const QList<QcChunkPos> loaders = m_state.world().loaders().chunks(static_cast<qsizetype>(m_state.config().limits.chunkLoaders));
    for (const QcChunkPos &chunk : loaders) {
        visit(chunk);
    }
}

void QcChunkLoading::updateTickets()
{
    const quint64 now = m_state.clock().tick();
    QcChunkTickets::Limits limits;
    limits.perTick = static_cast<qsizetype>(m_state.config().limits.chunkTicketsPerTick);
    limits.total = static_cast<qsizetype>(m_state.config().limits.chunkTickets);
    limits.ticks = static_cast<quint64>(m_state.config().limits.chunkTicketTicks);
    here().tickets.setLimits(limits);
    const QSet<QcChunkPos> holding = here().signalChunks.waitingChunks();
    const QSet<QcChunkPos> passing = here().signalChunks.chunksWithSignals();
    const auto isLoaded = [this](QcChunkPos chunk) { return m_state.world().chunk(chunk) != nullptr; };
    here().flightTickets.expire(now, isLoaded);
    here().tickets.expire(now, isLoaded,
                     [this, &holding, &passing](QcChunkPos chunk) {
                         using Use = QcChunkTickets::Use;
                         if (holding.contains(chunk)) {
                             return Use::Waiting;
                         }
                         return passing.contains(chunk) || m_state.blockEntities().schedule().hasEntriesIn(chunk) ? Use::Busy : Use::Free;
                     });

    // Forced chunks, spawn chunks and those of chunk loaders load like those around a player.
    forKeptChunks([this](QcChunkPos chunk) {
        if (!m_state.world().chunk(chunk) && !m_state.world().isRequested(chunk) && !here().waiting.contains(chunk)) {
            request(chunk);
        }
    });

    // A signal that reached a part of its line that is not loaded asks for that chunk (decision E-376).
    // A refused wish is asked again in the following ticks while the signal waits, so a signal is
    // never left waiting in a chunk that then leaves (decision E-378).
    const QSet<QcChunkPos> fresh = m_state.circuits().takeTicketWishes();
    const QList<QcChunkPos> wishes = sorted(fresh);
    for (const QcChunkPos &chunk : wishes) {
        requestTicket(here().tickets, chunk, now, false);
    }
    const QList<QcChunkPos> waiting = sorted(here().signalChunks.targets());
    for (const QcChunkPos &chunk : waiting) {
        if (!fresh.contains(chunk)) {
            requestTicket(here().tickets, chunk, now, true);
        }
    }
}

void QcChunkLoading::requestStrays(const QSet<QcChunkPos> &strays)
{
    for (const QcChunkPos &chunk : strays) {
        if (!m_state.world().isRequested(chunk)) {
            request(chunk);
        }
    }
}

QSet<QcChunkPos> QcChunkLoading::neededChunks() const
{
    QSet<QcChunkPos> needed;
    const auto add = [&needed](QcChunkPos chunk) { needed.insert(chunk); };
    forPlayerChunks(add);
    forKeptChunks(add);
    needed.unite(here().signalChunks.waitingChunks());
    for (const QcChunkTickets *pool : {&here().tickets, &here().flightTickets}) {
        const QList<QcChunkPos> chunks = pool->chunks();
        needed.unite(QSet<QcChunkPos>(chunks.cbegin(), chunks.cend()));
    }
    return needed;
}

QcChunkLoading::NeededInputs QcChunkLoading::neededInputs() const
{
    NeededInputs inputs;
    inputs.loadedEpoch = m_state.world().loadedEpoch();
    inputs.links = m_state.world().links().changes();
    inputs.players.reserve(m_state.clients().size());
    for (const auto &client : m_state.clients()) {
        inputs.players.push_back({client, QcChunkStreaming::chunkOf(client->motion.position), client->view.distance, client->view.sentChanges});
    }
    if (m_state.current().isOverworld()) {
        inputs.forced = m_state.info().forcedChunks;
    }
    inputs.spawnRadius = &m_state.current() == &m_state.spawnDimension() ? m_state.info().spawnChunkRadius : 0;
    if (inputs.spawnRadius > 0) {
        inputs.spawn = m_state.spawnPoint().column().chunk();
    }
    inputs.loaders = m_state.world().loaders().changes();
    inputs.loaderLimit = m_state.config().limits.chunkLoaders;
    // Both counts only grow: their sum changes with either.
    inputs.tickets = here().tickets.changes() + here().flightTickets.changes();
    inputs.waitingSignals = here().signalChunks.waitingChunks();
    return inputs;
}

bool QcChunkLoading::preload(QcChunkPos chunk, quint64 lifeTicks)
{
    const QcServerLimits &limits = m_state.config().limits;
    // Flights with different horizons share the pool: a ticket lasts the longest asked for.
    here().flightTickets.setLimits({.perTick = static_cast<qsizetype>(limits.flightChunksPerTick), .total = static_cast<qsizetype>(limits.flightChunks), .ticks = std::max(here().flightTickets.limits().ticks, lifeTicks)});
    return requestTicket(here().flightTickets, chunk, upcomingTick(), true);
}

bool QcChunkLoading::requestTicket(QcChunkTickets &pool, QcChunkPos chunk, quint64 now, bool retry)
{
    if (m_state.world().chunk(chunk) || pool.contains(chunk)) {
        return true;
    }
    // The ticket weighs the group that comes with the chunk.
    const QcChunkGroups::Group group = QcChunkGroups::of(chunk, [this](QcChunkPos pos) { return marksForLoading(pos); }, groupLimit());
    if (!pool.request(chunk, now, group.oversize ? 1 : group.chunks.size(), retry)) {
        return false;
    }
    request(chunk);
    return true;
}
