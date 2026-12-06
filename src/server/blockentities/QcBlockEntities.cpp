// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/blockentities/QcBlockEntities.h"

#include "common/gameplay/QcPortableContainers.h"

#include <algorithm>
#include <utility>

bool QcBlockEntities::Machine::isCold() const
{
    return std::ranges::all_of(stacks, [](const QcItemStack &stack) { return stack.isEmpty(); }) && burnRemaining <= 0.0
           && burnSeconds <= 0.0 && progress <= 0.0;
}

bool QcBlockEntities::Machine::isIdle() const
{
    return isCold() && experience <= 0.0 && name.isEmpty();
}

bool QcBlockEntities::Container::isFilled() const
{
    return std::ranges::any_of(stacks, [](const QcItemStack &stack) { return !stack.isEmpty(); });
}

bool QcBlockEntities::Container::isPlain() const
{
    return readyAt == 0 && name.isEmpty() && !isFilled();
}

QcBlockEntities::QcBlockEntities(std::shared_ptr<const QcContentRegistry> content)
    : m_content(std::move(content))
{
    m_plain.resize(static_cast<std::size_t>(m_content->stateCount()));
    for (std::size_t id = 0; id < m_plain.size(); ++id) {
        const QcBlockDefinition &block = m_content->block(static_cast<QcBlockId>(id));
        m_plain[id] = containerSlots(static_cast<QcBlockId>(id)) == 0 && !block.machine.isMachine() && !block.sapling.isSapling();
    }
}

int QcBlockEntities::containerSlots(QcBlockId block) const
{
    return m_content->isValidBlock(block) && !m_content->block(block).personalContainer ? m_content->block(block).containerSlots : 0;
}

bool QcBlockEntities::isPersonal(QcBlockId block) const
{
    return m_content->isValidBlock(block) && m_content->block(block).personalContainer;
}

const QcMachineDefinition *QcBlockEntities::machineOf(QcBlockId block) const
{
    if (!m_content->isValidBlock(block)) {
        return nullptr;
    }
    const QcMachineDefinition &machine = m_content->block(block).machine;
    return machine.isMachine() ? &machine : nullptr;
}

bool QcBlockEntities::isSapling(QcBlockId block) const
{
    return m_content->isValidBlock(block) && m_content->block(block).sapling.isSapling();
}

QcSignalKind QcBlockEntities::kindOf(QcBlockId block) const
{
    return m_content->isValidBlock(block) ? m_content->block(block).signal.kind : QcSignalKind::None;
}

void QcBlockEntities::index(QcBlockPos pos, QList<QcBlockPos> ChunkIndex::*list)
{
    (m_byChunk[pos.chunk()].*list).append(pos);
}

void QcBlockEntities::unindex(QcBlockPos pos, QList<QcBlockPos> ChunkIndex::*list)
{
    const auto chunk = m_byChunk.find(pos.chunk());
    if (chunk == m_byChunk.end()) {
        return;
    }
    // Swapped with the last one: the order of a chunk's index does not matter.
    QList<QcBlockPos> &positions = (*chunk).*list;
    const qsizetype at = positions.indexOf(pos);
    if (at >= 0) {
        positions.swapItemsAt(at, positions.size() - 1);
        positions.removeLast();
    }
    if (chunk->isEmpty()) {
        m_byChunk.erase(chunk);
    }
}

template<typename Entry>
void QcBlockEntities::removeEntry(QHash<QcBlockPos, Entry> QcBlockEntities::*table, QList<QcBlockPos> ChunkIndex::*positions, QcBlockPos pos)
{
    if ((this->*table).remove(pos)) {
        unindex(pos, positions);
    }
}

void QcBlockEntities::placed(QcBlockPos pos, QcBlockId before, QcBlockId after)
{
    // Most block changes (terrain, liquids, circuits) hold no entry and keep the kind of component.
    if (isPlain(before) && isPlain(after) && kindOf(before) == kindOf(after)) {
        return;
    }

    // A machine first, then a container: the order in which their contents drop.
    placedMachine(pos, after);
    placedContainer(pos, before, after);
    // Another state of the same sapling (mods may give saplings states) keeps the timer.
    if (!m_content->isValidBlock(before) || !m_content->isValidBlock(after) || !m_content->isSameBlock(before, after)) {
        removeSapling(pos);
    }
    placedMemory(pos, before, after);
}

void QcBlockEntities::placedMachine(QcBlockPos pos, QcBlockId after)
{
    if (const QcMachineDefinition *definition = machineOf(after)) {
        ensure(pos, after);
        fitMachine(pos, *definition);
        // Another state may no longer show the bottles of the slots (a stand set onto a stand).
        if (Machine *held = machine(pos)) {
            held->shownBottles = -1;
        }
        return;
    }

    const auto it = m_machines.constFind(pos);
    if (it != m_machines.constEnd()) {
        spill(pos, it->stacks, it->experience);
        removeEntry(&QcBlockEntities::m_machines, &ChunkIndex::machines, pos);
    }
}

void QcBlockEntities::fitMachine(QcBlockPos pos, const QcMachineDefinition &definition)
{
    Machine *held = machine(pos);
    const qsizetype slotTotal = definition.slotCount();
    if (!held || held->stacks.size() == slotTotal) {
        return;
    }
    // A mod took the stand and left a furnace (or the other way round): what has no slot falls out.
    spill(pos, held->stacks.mid(slotTotal), 0.0);
    held->stacks.resize(slotTotal);
}

void QcBlockEntities::placedContainer(QcBlockPos pos, QcBlockId before, QcBlockId after)
{
    const int slotCount = containerSlots(after);
    Container *existing = container(pos);
    if (!existing) {
        if (slotCount > 0) {
            ensure(pos, after);
        }
        return;
    }

    // A portable container that leaves takes its contents along as one item (decision E-832);
    // another state of the same block (its facing) keeps them.
    if (isPortable(before) && !(m_content->isValidBlock(after) && m_content->isSameBlock(before, after))) {
        spillPortable(before, *existing);
        removeEntry(&QcBlockEntities::m_containers, &ChunkIndex::containers, pos);
        if (slotCount > 0) {
            ensure(pos, after);
        }
        return;
    }

    if (slotCount == 0) {
        spill(pos, existing->stacks);
        removeEntry(&QcBlockEntities::m_containers, &ChunkIndex::containers, pos);
    } else if (existing->stacks.size() != slotCount) {
        // A container of another size keeps what fits and spills the rest.
        QList<QcItemStack> cut = existing->stacks.size() > slotCount ? existing->stacks.mid(slotCount) : QList<QcItemStack>();
        existing->stacks.resize(slotCount);
        spill(pos, std::move(cut));
    }
}

bool QcBlockEntities::Memory::forgetUnfitting(QcSignalKind kind)
{
    if (kind != QcSignalKind::Torch) {
        torchOffTicks.clear();
        burntOutUntil = 0;
    }
    if (kind != QcSignalKind::Opener) {
        powered = false;
    }
    if (kind != QcSignalKind::Piston) {
        extendingSince.reset();
    }
    return isEmpty();
}

void QcBlockEntities::placedMemory(QcBlockPos pos, QcBlockId before, QcBlockId after)
{
    const QcSignalKind now = kindOf(after);
    if (kindOf(before) == now) {
        return;
    }

    if (now != QcSignalKind::Hopper) {
        if (Container *hopper = container(pos)) {
            hopper->readyAt = 0;
        }
    }

    const auto it = m_memories.find(pos);
    if (it != m_memories.end() && it->forgetUnfitting(now)) {
        removeEntry(&QcBlockEntities::m_memories, &ChunkIndex::memories, pos);
    }
}

bool QcBlockEntities::isPortable(QcBlockId block) const
{
    return m_content->isValidBlock(block) && m_content->block(block).portableContainer && m_content->block(block).containerSlots > 0;
}

QList<QcItemStack> QcBlockEntities::fillPortable(QcBlockPos pos, const QcItemStack &stack)
{
    Container *held = container(pos);
    if (!held || !stack.hasContents()) {
        return held ? QList<QcItemStack>() : stack.contents();
    }
    const int slotCount = static_cast<int>(held->stacks.size());
    held->stacks = QcPortableContainers::slotsOf(*m_content, stack, slotCount);
    return QcPortableContainers::leftOver(*m_content, stack, slotCount);
}

bool QcBlockEntities::carriesContents(QcBlockPos pos, QcBlockId block) const
{
    const Container *held = isPortable(block) ? container(pos) : nullptr;
    return held && held->isFilled();
}

void QcBlockEntities::spillPortable(QcBlockId block, const Container &held)
{
    // Empty, it drops as the block's usual drop (QcServerBlocks::breakBlock, with its name).
    if (!held.isFilled()) {
        return;
    }

    // Its item with the contents and its name (decision E-873); should the item be missing or the
    // data refused, the contents spill one by one, so nothing is lost.
    const std::optional<QcItemId> item = m_content->itemId(m_content->block(block).name);
    QcItemData data;
    data.contents = held.stacks;
    data.name = held.name;
    const std::optional<QcItemStack> filled = item ? QcItemStack{*item, 1, 0}.tryWithData(data.normalized()) : std::nullopt;
    spill(held.pos, filled ? QList<QcItemStack>{*filled} : held.stacks);
}

QString QcBlockEntities::nameAt(QcBlockPos pos) const
{
    if (const Container *held = container(pos)) {
        return held->name;
    }
    const Machine *working = machine(pos);
    return working ? working->name : QString();
}

bool QcBlockEntities::setName(QcBlockPos pos, const QString &name)
{
    if (Container *held = container(pos)) {
        held->name = name;
        return true;
    }
    if (Machine *working = machine(pos)) {
        working->name = name;
        return true;
    }
    return false;
}

void QcBlockEntities::spill(QcBlockPos pos, QList<QcItemStack> stacks, double experience)
{
    stacks.removeIf([](const QcItemStack &stack) { return stack.isEmpty(); });
    if (!stacks.isEmpty() || experience > 0.0) {
        m_spills.append({pos, std::move(stacks), experience});
    }
}

void QcBlockEntities::chunkArrived(const QcChunk &chunk, quint32 sections)
{
    reconcile(chunk);

    for (int index = 0; index < QcWorld::sectionCount; ++index) {
        if ((sections & (1u << index)) != 0) {
            ensureSection(chunk, index);
        }
    }
}

void QcBlockEntities::ensureSection(const QcChunk &chunk, int sectionIndex)
{
    // Palette entries first, so the cells are compared by index only.
    const QcChunkSection &section = chunk.section(sectionIndex);
    const QList<QcBlockId> &palette = section.palette();
    QList<bool> holds(palette.size());
    for (qsizetype i = 0; i < palette.size(); ++i) {
        holds[i] = containerSlots(palette[i]) > 0 || machineOf(palette[i]);
    }

    const QcBlockPos corner{chunk.pos().x * QcWorld::chunkSize, sectionIndex * QcWorld::sectionHeight, chunk.pos().z * QcWorld::chunkSize};
    for (int cell = 0; cell < QcWorld::blocksPerSection; ++cell) {
        const quint16 entry = section.paletteIndex(cell);
        if (!holds[entry]) {
            continue;
        }
        const int x = cell % QcWorld::chunkSize;
        const int z = cell / QcWorld::chunkSize % QcWorld::chunkSize;
        const int y = cell / (QcWorld::chunkSize * QcWorld::chunkSize);
        ensure(corner.offset(x, y, z), palette[entry]);
    }
}

void QcBlockEntities::reconcile(const QcChunk &chunk)
{
    const auto kept = m_byChunk.constFind(chunk.pos());
    if (kept == m_byChunk.constEnd()) {
        return;
    }

    // Copied first: fitting an entry may take it (and the chunk's index) away.
    const ChunkIndex positions = *kept; // NOLINT(performance-unnecessary-copy-initialization): see above
    const auto blockAt = [&chunk](QcBlockPos pos) { return chunk.block(pos.localX(), pos.y, pos.localZ()); };
    for (const QcBlockPos &pos : positions.machines) {
        placedMachine(pos, blockAt(pos));
    }
    for (const QcBlockPos &pos : positions.containers) {
        // The block before is unknown (a save, a mod taken away): what does not fit spills stack by stack.
        placedContainer(pos, blockAt(pos), blockAt(pos));
        if (Container *hopper = container(pos); hopper && kindOf(blockAt(pos)) != QcSignalKind::Hopper) {
            hopper->readyAt = 0;
        }
    }
    for (const QcBlockPos &pos : positions.saplings) {
        if (!isSapling(blockAt(pos))) {
            removeSapling(pos);
        }
    }
    for (const QcBlockPos &pos : positions.memories) {
        const auto it = m_memories.find(pos);
        if (it != m_memories.end() && it->forgetUnfitting(kindOf(blockAt(pos)))) {
            removeEntry(&QcBlockEntities::m_memories, &ChunkIndex::memories, pos);
        }
    }
}

template<typename Entry>
bool QcBlockEntities::relocateEntry(QHash<QcBlockPos, Entry> QcBlockEntities::*table, QList<QcBlockPos> ChunkIndex::*positions,
                                    QcBlockPos from, QcBlockPos to)
{
    QHash<QcBlockPos, Entry> &entries = this->*table;
    if (!entries.contains(from) || entries.contains(to)) {
        return false;
    }
    Entry entry = entries.take(from);
    if constexpr (requires { entry.pos; }) {
        entry.pos = to;
    }
    entries.insert(to, std::move(entry));
    unindex(from, positions);
    index(to, positions);
    return true;
}

void QcBlockEntities::relocate(QcBlockPos from, QcBlockPos to)
{
    relocateEntry(&QcBlockEntities::m_containers, &ChunkIndex::containers, from, to);
    if (relocateEntry(&QcBlockEntities::m_machines, &ChunkIndex::machines, from, to)) {
        m_machines[to].shownBottles = -1;
    }
    relocateEntry(&QcBlockEntities::m_memories, &ChunkIndex::memories, from, to);
    if (relocateEntry(&QcBlockEntities::m_saplingAt, &ChunkIndex::saplings, from, to)) {
        m_saplings[m_saplingAt.value(to)].pos = to;
    }
    m_schedule.relocate(from, to);
}

void QcBlockEntities::forgetChunk(QcChunkPos chunk)
{
    const ChunkIndex positions = m_byChunk.take(chunk);
    for (const QcBlockPos &pos : positions.containers) {
        m_containers.remove(pos);
    }
    for (const QcBlockPos &pos : positions.machines) {
        m_machines.remove(pos);
    }
    for (const QcBlockPos &pos : positions.memories) {
        m_memories.remove(pos);
    }
    for (const QcBlockPos &pos : positions.saplings) {
        m_saplings.erase(m_saplingAt.take(pos));
    }
    m_schedule.forgetChunk(chunk);
}

QList<QcBlockEntities::Spill> QcBlockEntities::takeSpills()
{
    return std::exchange(m_spills, {});
}

QcBlockEntities::Container *QcBlockEntities::container(QcBlockPos pos)
{
    const auto it = m_containers.find(pos);
    return it == m_containers.end() ? nullptr : &*it;
}

const QcBlockEntities::Container *QcBlockEntities::container(QcBlockPos pos) const
{
    const auto it = m_containers.constFind(pos);
    return it == m_containers.constEnd() ? nullptr : &*it;
}

QcBlockEntities::Machine *QcBlockEntities::machine(QcBlockPos pos)
{
    const auto it = m_machines.find(pos);
    return it == m_machines.end() ? nullptr : &*it;
}

const QcBlockEntities::Machine *QcBlockEntities::machine(QcBlockPos pos) const
{
    const auto it = m_machines.constFind(pos);
    return it == m_machines.constEnd() ? nullptr : &*it;
}

bool QcBlockEntities::ensure(QcBlockPos pos, QcBlockId block)
{
    bool holds = false;
    if (const int slotCount = containerSlots(block); slotCount > 0) {
        if (!m_containers.contains(pos) && !isContainerTableFull()) {
            m_containers.insert(pos, {pos, QList<QcItemStack>(slotCount), 0});
            index(pos, &ChunkIndex::containers);
        }
        holds = m_containers.contains(pos);
    }

    if (const QcMachineDefinition *definition = machineOf(block)) {
        if (!m_machines.contains(pos) && !isMachineTableFull()) {
            Machine created;
            created.pos = pos;
            created.stacks.resize(definition->slotCount());
            m_machines.insert(pos, created);
            index(pos, &ChunkIndex::machines);
        }
        holds = m_machines.contains(pos);
    }
    return holds;
}

bool QcBlockEntities::putContainer(const Container &container)
{
    if (container.stacks.isEmpty()) {
        return false;
    }
    if (!m_containers.contains(container.pos)) {
        index(container.pos, &ChunkIndex::containers);
    }
    m_containers.insert(container.pos, container);
    return true;
}

bool QcBlockEntities::putMachine(const Machine &machine)
{
    if (!m_machines.contains(machine.pos)) {
        index(machine.pos, &ChunkIndex::machines);
    }
    m_machines.insert(machine.pos, machine);
    return true;
}

bool QcBlockEntities::plantSapling(QcBlockPos pos, double remaining)
{
    removeSapling(pos);
    if (saplingCount() >= m_limits.saplings) {
        return false;
    }
    return putSapling({pos, remaining, m_nextSaplingOrder});
}

bool QcBlockEntities::putSapling(Sapling sapling)
{
    if (m_saplingAt.contains(sapling.pos) || m_saplings.contains(sapling.order)) {
        return false;
    }
    m_nextSaplingOrder = std::max(m_nextSaplingOrder, sapling.order + 1);
    m_saplingAt.insert(sapling.pos, sapling.order);
    m_saplings.emplace(sapling.order, sapling);
    index(sapling.pos, &ChunkIndex::saplings);
    return true;
}

const QcBlockEntities::Sapling *QcBlockEntities::sapling(QcBlockPos pos) const
{
    const auto at = m_saplingAt.constFind(pos);
    if (at == m_saplingAt.constEnd()) {
        return nullptr;
    }
    const auto it = m_saplings.find(*at);
    return it == m_saplings.end() ? nullptr : &it->second;
}

void QcBlockEntities::setSaplingRemaining(QcBlockPos pos, double remaining)
{
    if (const auto at = m_saplingAt.constFind(pos); at != m_saplingAt.constEnd()) {
        m_saplings[*at].remaining = remaining;
    }
}

void QcBlockEntities::removeSapling(QcBlockPos pos)
{
    const auto at = m_saplingAt.constFind(pos);
    if (at == m_saplingAt.constEnd()) {
        return;
    }
    m_saplings.erase(*at);
    m_saplingAt.erase(at);
    unindex(pos, &ChunkIndex::saplings);
}

QList<QcBlockEntities::Sapling> QcBlockEntities::saplingsInOrder() const
{
    QList<Sapling> saplings;
    saplings.reserve(static_cast<qsizetype>(m_saplings.size()));
    for (const auto &[order, sapling] : m_saplings) {
        saplings.append(sapling);
    }
    return saplings;
}

QList<quint64> QcBlockEntities::saplingOrders() const
{
    QList<quint64> orders;
    orders.reserve(static_cast<qsizetype>(m_saplings.size()));
    for (const auto &[order, sapling] : m_saplings) {
        orders.append(order);
    }
    return orders;
}

QcBlockEntities::Sapling *QcBlockEntities::saplingByOrder(quint64 order)
{
    const auto it = m_saplings.find(order);
    return it == m_saplings.end() ? nullptr : &it->second;
}

const QcBlockEntities::Memory *QcBlockEntities::memory(QcBlockPos pos) const
{
    const auto it = m_memories.constFind(pos);
    return it == m_memories.constEnd() ? nullptr : &*it;
}

QcBlockEntities::Memory &QcBlockEntities::memoryAt(QcBlockPos pos)
{
    auto it = m_memories.find(pos);
    if (it == m_memories.end()) {
        it = m_memories.insert(pos, {});
        index(pos, &ChunkIndex::memories);
    }
    return *it;
}

void QcBlockEntities::prune(quint64 now, quint64 torchWindow, quint64 extensionTicks)
{
    QList<QcBlockPos> empty;
    for (auto it = m_memories.begin(); it != m_memories.end(); ++it) {
        Memory &memory = *it;
        if (!memory.torchOffTicks.isEmpty() && memory.torchOffTicks.constLast() + torchWindow <= now) {
            memory.torchOffTicks.clear();
        }
        if (memory.burntOutUntil != 0 && memory.burntOutUntil <= now) {
            memory.burntOutUntil = 0;
        }
        if (memory.extendingSince && *memory.extendingSince + extensionTicks <= now) {
            memory.extendingSince.reset();
        }
        if (memory.isEmpty()) {
            empty.append(it.key());
        }
    }
    for (const QcBlockPos &pos : std::as_const(empty)) {
        removeEntry(&QcBlockEntities::m_memories, &ChunkIndex::memories, pos);
    }
    for (Container &container : m_containers) {
        if (container.readyAt != 0 && container.readyAt <= now) {
            container.readyAt = 0;
        }
    }
}

const QcBlockEntities::ChunkIndex *QcBlockEntities::chunkIndex(QcChunkPos pos) const
{
    const auto it = m_byChunk.constFind(pos);
    return it == m_byChunk.constEnd() ? nullptr : &*it;
}

void QcBlockEntities::chunkLeft(QcChunkPos pos)
{
    const ChunkIndex *index = chunkIndex(pos);
    if (!index) {
        return;
    }

    const ChunkIndex positions = *index;
    for (const QcBlockPos &entry : positions.containers) {
        if (m_containers[entry].isPlain()) {
            removeEntry(&QcBlockEntities::m_containers, &ChunkIndex::containers, entry);
        }
    }
    for (const QcBlockPos &entry : positions.machines) {
        if (m_machines[entry].isIdle()) {
            removeEntry(&QcBlockEntities::m_machines, &ChunkIndex::machines, entry);
        }
    }
}

std::optional<QcBlockEntities::Chunk> QcBlockEntities::chunk(QcChunkPos pos) const
{
    const auto it = m_byChunk.constFind(pos);
    if (it == m_byChunk.constEnd()) {
        return std::nullopt;
    }

    Chunk chunk;
    for (const QcBlockPos &entry : it->containers) {
        chunk.containers.insert(entry, m_containers.value(entry));
    }
    for (const QcBlockPos &entry : it->machines) {
        chunk.machines.insert(entry, m_machines.value(entry));
    }
    for (const QcBlockPos &entry : it->saplings) {
        if (const Sapling *found = sapling(entry)) {
            chunk.saplings.insert(entry, *found);
        }
    }
    for (const QcBlockPos &entry : it->memories) {
        chunk.memories.insert(entry, m_memories.value(entry));
    }
    return chunk;
}

void QcBlockEntities::clear()
{
    m_containers.clear();
    m_machines.clear();
    m_memories.clear();
    m_saplings.clear();
    m_saplingAt.clear();
    m_byChunk.clear();
    m_schedule.clear();
    m_spills.clear();
}
