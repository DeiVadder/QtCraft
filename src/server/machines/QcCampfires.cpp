// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcCampfires.h"

#include <algorithm>
#include <utility>

bool QcCampfires::Entry::isEmpty() const
{
    return std::ranges::all_of(places, [](const Slot &slot) { return slot.stack.isEmpty(); });
}

QcCampfires::QcCampfires(const QcContentRegistry &content)
{
    const auto count = static_cast<std::size_t>(content.stateCount());
    m_slots.resize(count);
    for (std::size_t id = 0; id < count; ++id) {
        m_slots[id] = content.block(static_cast<QcBlockId>(id)).campfire.slotCount;
    }
}

void QcCampfires::noteBlock(QcBlockPos pos, QcBlockId after)
{
    const Entry *it = m_entries.find(pos);
    if (!it) {
        return;
    }

    // A campfire with fewer slots keeps the items that fit, the rest spill.
    const int count = slotsOf(after);
    Entry kept = *it;
    Spill spill{pos, {}};
    for (int index = count; index < QcCampfireDefinition::maxSlots; ++index) {
        if (!kept.places[static_cast<std::size_t>(index)].stack.isEmpty()) {
            spill.stacks.append(kept.places[static_cast<std::size_t>(index)].stack);
        }
        kept.places[static_cast<std::size_t>(index)] = {};
    }
    if (!spill.stacks.isEmpty()) {
        m_spills.append(std::move(spill));
    }
    set(kept);
}


void QcCampfires::restore(const QList<Entry> &entries, const QcChunk &chunk)
{
    for (const Entry &entry : entries) {
        if (entry.pos.chunk() == chunk.pos() && slotsOf(chunk.block(entry.pos.localX(), entry.pos.y, entry.pos.localZ())) > 0) {
            set(entry);
            noteBlock(entry.pos, chunk.block(entry.pos.localX(), entry.pos.y, entry.pos.localZ()));
        }
    }
}

bool QcCampfires::put(QcBlockPos pos, int slotCount, QcItemId item)
{
    Entry entry = m_entries.value(pos, Entry{pos, {}});
    for (int index = 0; index < std::min(slotCount, QcCampfireDefinition::maxSlots); ++index) {
        Slot &slot = entry.places[static_cast<std::size_t>(index)];
        if (slot.stack.isEmpty()) {
            slot = {QcItemStack{item, 1, 0}, 0.0};
            set(entry);
            return true;
        }
    }
    return false;
}

void QcCampfires::set(const Entry &entry)
{
    const Entry *it = m_entries.find(entry.pos);
    const bool changed = !it ? !entry.isEmpty() : !std::ranges::equal(it->places, entry.places, {}, &Slot::stack, &Slot::stack);
    if (changed) {
        m_changes.append(entry.pos);
    }
    if (entry.isEmpty()) {
        remove(entry.pos);
        return;
    }
    m_entries.insert(entry.pos, entry);
}

void QcCampfires::addCookingTime(QcBlockPos pos, double seconds)
{
    Entry *it = m_entries.find(pos);
    if (!it) {
        return;
    }
    for (Slot &slot : it->places) {
        slot.cooked += slot.stack.isEmpty() ? 0.0 : seconds;
    }
}

QList<QcBlockPos> QcCampfires::takeChanges()
{
    return qcSortedUnique(std::exchange(m_changes, {}));
}

QList<QcCampfires::Spill> QcCampfires::takeSpills()
{
    QList<Spill> spills = std::move(m_spills);
    m_spills.clear();
    return spills;
}

void QcCampfires::clear()
{
    m_entries.clear();
    m_changes.clear();
    m_spills.clear();
}

void QcCampfires::remove(QcBlockPos pos)
{
    m_entries.remove(pos);
}
