// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/plants/QcPlantGrowth.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/blockrules/QcBuddingRules.h"
#include "common/blockrules/QcChorusRules.h"
#include "common/geometry/QcBlockFace.h"
#include "server/core/QcServerWorld.h"

#include <QList>

#include <algorithm>

using namespace Qt::StringLiterals;

QcPlantGrowth::QcPlantGrowth(std::shared_ptr<const QcContentRegistry> content, quint64 seed)
    : m_content(std::move(content))
    , m_random(static_cast<quint32>(seed ^ 0x6A0Fu))
    , m_crops(m_content, randomTickSeconds)
    , m_dripstone(m_content)
{
    for (QcBlockId id = 0; static_cast<qsizetype>(id) < m_content->stateCount(); ++id) {
        if (m_content->block(id).hasRandomTicks()) {
            m_growing.insert(id);
        }
    }
}

template<typename Visit>
void QcPlantGrowth::forRandomPlants(const QcChunk &chunk, quint32 sections, Visit visit)
{
    const QcChunkPos pos = chunk.pos();
    for (int index = 0; index < QcWorld::sectionCount; ++index) {
        if ((sections & (1u << index)) == 0 || !mayHoldPlants(chunk.section(index))) {
            continue;
        }

        for (int i = 0; i < m_randomTicksPerSection; ++i) {
            // A random cell of the section: x, z and y in 16 values each.
            const int cell = static_cast<int>(m_random.bounded(4096u));
            const int x = cell % 16;
            const int z = cell / 16 % 16;
            const int y = index * QcWorld::sectionHeight + cell / 256;
            if (growing().contains(chunk.block(x, y, z))) {
                visit(QcBlockPos{pos.x * QcWorld::chunkSize + x, y, pos.z * QcWorld::chunkSize + z});
            }
        }
    }
}

void QcPlantGrowth::tick(const QcServerWorld &world, const SetBlock &setBlock)
{
    // Only sections that may hold a growing plant: a scan of every loaded section per tick cost
    // more than the rest of the tick.
    const QcSectionMarks &marks = world.marks();
    if (growing().isEmpty() || marks.isEmpty(QcBlockTrait::RandomTicks)) {
        return;
    }

    // In a fixed order of chunks, so the same seed draws the same random cells in every run (the
    // hash order differs between processes).
    const QList<QcChunkPos> &order = marks.orderedChunks(QcBlockTrait::RandomTicks);

    // Collected first: setting blocks while holding a chunk snapshot would copy the chunk.
    QList<QcBlockPos> ticked;
    for (const QcChunkPos pos : std::as_const(order)) {
        if (const std::shared_ptr<const QcChunk> chunk = world.chunk(pos)) {
            forRandomPlants(*chunk, marks.sectionsOf(pos, QcBlockTrait::RandomTicks), [&ticked](QcBlockPos plant) { ticked.append(plant); });
        }
    }

    for (const QcBlockPos &pos : std::as_const(ticked)) {
        randomTick(world, pos, setBlock);
    }
}

bool QcPlantGrowth::randomTick(const QcServerWorld &world, QcBlockPos pos, const SetBlock &setBlock)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block || !growing().contains(*block)) {
        return false;
    }
    if (m_content->block(*block).chorus.isFlower()) {
        return growChorus(world, pos, *block, setBlock);
    }
    if (m_content->block(*block).dripstone.isSpike()) {
        return m_dripstone.randomTick(world, pos, *block, m_random, setBlock);
    }
    if (m_content->block(*block).budding.buds()) {
        return growBud(world, pos, m_content->block(*block).budding, setBlock);
    }
    if (!m_content->block(*block).growth.grows()) {
        return m_crops.randomTick(world, pos, *block, m_random, setBlock);
    }
    if (m_random.generateDouble() >= growthChance(*block)) {
        return false;
    }

    const std::optional<QcBlockPos> target = growthTarget(world, pos);
    const std::optional<QcBlockId> grown = tipOf(*block);
    return target && grown && setBlock(*target, *grown);
}

std::optional<QcBlockPos> QcPlantGrowth::growthTarget(const QcBlockAccess &world, QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block || !growing().contains(*block) || !m_content->block(*block).growth.grows()) {
        return std::nullopt;
    }

    // Only the tip grows, the lowest block of a hanging plant; the column counts every block of
    // the same kind behind it.
    const int step = m_content->block(*block).support == QcBlockSupport::Above ? -1 : 1;
    const QcBlockPos tip = pos.offset(0, step, 0);
    if (world.blockAt(tip) != qcAirBlockId || !tip.isInsideWorldHeight()) {
        return std::nullopt;
    }
    // The kin it hangs from count too (cave vines with and without berries, decision E-1498).
    const QcBlockDefinition &plant = m_content->block(*block);
    const auto samePlant = [&](QcBlockPos at) {
        const std::optional<QcBlockId> other = world.blockAt(at);
        return other && m_content->isValidBlock(*other)
               && (m_content->isSameBlock(*other, *block) || (plant.support == QcBlockSupport::Above && plant.groundBlocks.contains(m_content->block(*other).name)));
    };
    QcBlockPos base = pos;
    int height = 1;
    while (samePlant(base.offset(0, -step, 0))) {
        base = base.offset(0, -step, 0);
        ++height;
    }

    const bool rooted = QcBlockRules::isSupported(world, base, *block) && world.blockAt(base.offset(0, -step, 0)).has_value();
    if (height >= m_content->block(*block).growth.maxHeight || !rooted) {
        return std::nullopt;
    }
    return tip;
}

bool QcPlantGrowth::growChorus(const QcServerWorld &world, QcBlockPos pos, QcBlockId flower, const SetBlock &setBlock)
{
    // Every random tick of a living flower grows the plant, dies or waits for room (decision E-1360).
    const QcBlockDefinition &definition = m_content->block(flower);
    QcChorusSketch sketch(QcChorusRules::look(world, definition));
    sketch.growFlower(pos, m_content->property(flower, u"age"_s).toInt(), [this](int bound) { return static_cast<int>(m_random.bounded(static_cast<quint32>(bound))); });

    // All cells change before the block updates check what holds them.
    bool changed = false;
    for (const QcChorusSketch::Grown &grown : sketch.grown()) {
        if (const std::optional<QcBlockId> block = QcChorusRules::blockOf(*m_content, flower, grown)) {
            changed = setBlock(grown.pos, *block) || changed;
        }
    }

    soundFlowers(definition.chorus, sketch.grown());

    // Then the stems among the cells and beside them join what lies around them now.
    for (const QcChorusSketch::Grown &grown : sketch.grown()) {
        changed = joinStem(world, grown.pos, setBlock) || changed;
        for (const QcBlockFace face : qcAllBlockFaces) {
            changed = joinStem(world, qcNeighbour(grown.pos, face), setBlock) || changed;
        }
    }
    return changed;
}

bool QcPlantGrowth::growBud(const QcServerWorld &world, QcBlockPos pos, const QcBuddingDefinition &budding, const SetBlock &setBlock)
{
    // One face in `chance` ticks, the face drawn among the six (decision E-1526).
    if (m_random.generateDouble() >= budding.chance) {
        return false;
    }
    const QcBlockFace face = qcAllBlockFaces[static_cast<std::size_t>(m_random.bounded(static_cast<quint32>(qcAllBlockFaces.size())))];
    const QcBlockPos target = qcNeighbour(pos, face);
    const std::optional<QcBlockId> there = target.isInsideWorldHeight() ? world.blockAt(target) : std::nullopt;
    const std::optional<QcBlockId> grown = there ? QcBuddingRules::grownAt(*m_content, budding, *there, face) : std::nullopt;
    return grown && setBlock(target, *grown);
}

void QcPlantGrowth::soundFlowers(const QcChorusDefinition &chorus, const QList<QcChorusSketch::Grown> &grown)
{
    // Each new flower sounds where it is, as the role model's level events 1033 and 1034.
    for (const QcChorusSketch::Grown &cell : grown) {
        const QString &key = cell.age >= QcChorusSketch::deadAge ? chorus.deathSound : chorus.growSound;
        if (cell.cell == QcChorusSketch::Cell::Flower && !key.isEmpty()) {
            m_sounds.append({key, QcVec3{cell.pos.x + 0.5, cell.pos.y + 0.5, cell.pos.z + 0.5}});
        }
    }
}

bool QcPlantGrowth::joinStem(const QcServerWorld &world, QcBlockPos pos, const SetBlock &setBlock) const
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block || !m_content->block(*block).chorus.isStem()) {
        return false;
    }
    const QcBlockId joined = QcChorusRules::connectedState(world, pos, *block);
    return joined != *block && setBlock(pos, joined);
}

std::optional<QcBlockId> QcPlantGrowth::tipOf(QcBlockId block)
{
    // A new tip is the plant's tip block, now and then its variant (decision E-1498).
    const QcGrowthDefinition &growth = m_content->block(block).growth;
    if (!growth.tipVariant.isEmpty() && m_random.generateDouble() < growth.tipVariantChance) {
        return m_content->blockId(growth.tipVariant);
    }
    return m_content->blockId(growth.tip.isEmpty() ? m_content->block(block).name : growth.tip);
}

double QcPlantGrowth::growthChance(QcBlockId block) const
{
    const QcGrowthDefinition &growth = m_content->block(block).growth;
    return growth.grows() ? std::min(1.0, randomTickSeconds / growth.averageSeconds) : 0.0;
}

bool QcPlantGrowth::mayHoldPlants(const QcChunkSection &section) const
{
    if (section.isEmpty()) {
        return false;
    }
    const QList<QcBlockId> &palette = section.palette();
    return std::ranges::any_of(palette, [this](QcBlockId id) { return growing().contains(id); });
}
