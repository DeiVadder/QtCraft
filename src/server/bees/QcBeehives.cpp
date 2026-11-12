// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bees/QcBeehives.h"

#include "common/content/registry/QcContentRegistry.h"

#include <algorithm>

QcBeehives::QcBeehives(const QcContentRegistry &content)
    : m_capacity(static_cast<std::size_t>(content.stateCount()))
{
    for (std::size_t id = 0; id < m_capacity.size(); ++id) {
        m_capacity[id] = content.block(static_cast<QcBlockId>(id)).hiveBees;
    }
}

void QcBeehives::noteChunk(QcChunkPos pos, const QcChunk &chunk)
{
    forgetChunk(pos);
    const auto hive = [this](QcBlockId id) { return isHive(id); };
    for (int index = 0; index < QcWorld::sectionCount; ++index) {
        const QcChunkSection &section = chunk.section(index);
        if (std::ranges::any_of(section.palette(), hive)) {
            const QcBlockPos corner{pos.x * QcWorld::chunkSize, index * QcWorld::sectionHeight, pos.z * QcWorld::chunkSize};
            section.forEachCell(corner, hive, [this](QcBlockPos block) { addHive(block); });
        }
    }
}

void QcBeehives::noteBlock(QcBlockPos pos, QcBlockId block)
{
    if (!isHive(block)) {
        removeHive(pos);
        return;
    }
    addHive(pos);
    // A hive that became a smaller one (another mod's block) lets out what no longer fits.
    Entry &entry = m_hives[pos];
    while (entry.bees.size() > capacityOf(block)) {
        release(pos, entry.bees.takeLast());
    }
}

void QcBeehives::forgetChunk(QcChunkPos pos)
{
    const QList<QcBlockPos> hives = m_hivesByChunk.take(pos);
    for (const QcBlockPos &hive : hives) {
        m_hives.remove(hive);
    }
}

QList<QcBeehives::Entry> QcBeehives::savedOf(QcChunkPos pos) const
{
    QList<QcBlockPos> inChunk = m_hivesByChunk.value(pos);
    std::ranges::sort(inChunk);
    QList<Entry> saved;
    for (const QcBlockPos &hive : std::as_const(inChunk)) {
        if (const Entry *entry = at(hive); entry && !entry->bees.isEmpty()) {
            saved.append(*entry);
        }
    }
    return saved;
}

void QcBeehives::restore(const QList<Entry> &hives, const QcChunk &chunk)
{
    for (const Entry &saved : hives) {
        if (Entry *entry = at(saved.pos); entry && saved.pos.chunk() == chunk.pos()) {
            const QcBlockId block = chunk.block(saved.pos.localX(), saved.pos.y, saved.pos.localZ());
            entry->bees = saved.bees.mid(0, capacityOf(block));
        }
    }
}

QcBeehives::Entry *QcBeehives::at(QcBlockPos pos)
{
    const auto it = m_hives.find(pos);
    return it == m_hives.end() ? nullptr : &*it;
}

const QcBeehives::Entry *QcBeehives::at(QcBlockPos pos) const
{
    const auto it = m_hives.constFind(pos);
    return it == m_hives.constEnd() ? nullptr : &*it;
}

QList<QcBlockPos> QcBeehives::positions() const
{
    return m_hives.keys();
}

QList<QcHiveBee> QcBeehives::takeWhole(QcBlockPos pos)
{
    Entry *entry = at(pos);
    return entry ? std::exchange(entry->bees, {}) : QList<QcHiveBee>();
}

void QcBeehives::addHive(QcBlockPos pos)
{
    if (!m_hives.contains(pos)) {
        m_hives.insert(pos, Entry{pos, {}});
        m_hivesByChunk[pos.chunk()].append(pos);
    }
}

void QcBeehives::removeHive(QcBlockPos pos)
{
    const auto entry = m_hives.constFind(pos);
    if (entry == m_hives.constEnd()) {
        return;
    }
    for (const QcHiveBee &bee : entry->bees) {
        release(pos, bee);
    }
    m_hives.erase(entry);
    const auto chunk = m_hivesByChunk.find(pos.chunk());
    chunk->removeOne(pos);
    if (chunk->isEmpty()) {
        m_hivesByChunk.erase(chunk);
    }
}
