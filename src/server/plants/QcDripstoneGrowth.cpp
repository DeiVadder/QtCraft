// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/plants/QcDripstoneGrowth.h"

#include "common/blockrules/QcDripstoneRules.h"
#include "server/blocks/QcLiquidFlow.h"

using namespace Qt::StringLiterals;
using QcDripstoneRules::Thickness;

QcDripstoneGrowth::QcDripstoneGrowth(std::shared_ptr<const QcContentRegistry> content)
    : m_content(std::move(content))
{
}

bool QcDripstoneGrowth::randomTick(const QcBlockAccess &world, QcBlockPos pos, QcBlockId block, QRandomGenerator &random,
                                   const SetBlock &setBlock) const
{
    if (!QcDripstoneRules::isSpike(*m_content, block) || !isStalactiteStart(world, pos)) {
        return false;
    }
    // Two draws as in the role model: one for the drip, one for the growth.
    const bool dripped = drip(world, pos, random.generateDouble(), setBlock);
    if (random.generateDouble() >= growthChance) {
        return dripped;
    }
    const bool downward = random.bounded(2) == 0;
    return grow(world, pos, downward, setBlock) || dripped;
}

bool QcDripstoneGrowth::isStalactiteStart(const QcBlockAccess &world, QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    const std::optional<QcBlockId> above = world.blockAt(pos.offset(0, 1, 0));
    return block && above && QcDripstoneRules::direction(*m_content, *block) == QcBlockFace::Down
           && !QcDripstoneRules::isSpike(*m_content, *above);
}

bool QcDripstoneGrowth::isSourceOf(QcBlockId block, const QString &name) const
{
    return !name.isEmpty() && m_content->isValidBlock(block) && m_content->block(block).name == name
           && QcLiquidFlow::isSource(*m_content, block);
}

bool QcDripstoneGrowth::drip(const QcBlockAccess &world, QcBlockPos pos, double draw, const SetBlock &setBlock) const
{
    const std::optional<QcBlockId> spike = world.blockAt(pos);
    const QcBlockPos above = pos.offset(0, 2, 0);
    const std::optional<QcBlockId> source = world.blockAt(above);
    if (!spike || !source || !QcDripstoneRules::isSpike(*m_content, *spike) || draw >= waterDripChance) {
        return false;
    }

    // The liquid above the block it hangs from; mud gives its water.
    const QcDripstoneDefinition &dripstone = m_content->block(*spike).dripstone;
    const bool mud = m_content->isValidBlock(*source) && !dripstone.mud.isEmpty() && m_content->block(*source).name == dripstone.mud;
    const bool water = mud || isSourceOf(*source, dripstone.water);
    const bool lava = !water && isSourceOf(*source, dripstone.lava);
    if ((!water && !lava) || draw >= (water ? waterDripChance : lavaDripChance)) {
        return false;
    }
    const std::optional<QcBlockPos> tip = tipOf(world, pos, dripReach);
    if (!tip) {
        return false;
    }
    if (mud) {
        const std::optional<QcBlockId> clay = m_content->blockId(dripstone.clay);
        return clay && setBlock(above, *clay);
    }

    const std::optional<QcBlockPos> cauldron = cauldronBelow(world, *tip, *source);
    const std::optional<QcBlockId> next = cauldron ? filled(world.blockAt(*cauldron).value_or(qcAirBlockId), *source) : std::nullopt;
    return next && setBlock(*cauldron, *next);
}

std::optional<QcBlockPos> QcDripstoneGrowth::tipOf(const QcBlockAccess &world, QcBlockPos from, int reach) const
{
    const std::optional<QcBlockId> first = world.blockAt(from);
    const std::optional<QcBlockFace> towards = first ? QcDripstoneRules::direction(*m_content, *first) : std::nullopt;
    if (!towards) {
        return std::nullopt;
    }
    QcBlockPos at = from;
    for (int step = 0; step <= reach; ++step) {
        const std::optional<QcBlockId> block = world.blockAt(at);
        if (!block || QcDripstoneRules::direction(*m_content, *block) != towards) {
            return std::nullopt;
        }
        if (QcDripstoneRules::isTip(*m_content, *block, *towards, false)) {
            return at;
        }
        at = qcNeighbour(at, *towards);
    }
    return std::nullopt;
}

bool QcDripstoneGrowth::dripsThrough(const QcBlockAccess &world, QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    if (!block || !m_content->isValidBlock(*block)) {
        return false;
    }
    const QcBlockDefinition &definition = m_content->block(*block);
    return *block == qcAirBlockId || (!definition.liquid && !definition.opaque && m_content->state(*block).collision.isEmpty());
}

std::optional<QcBlockPos> QcDripstoneGrowth::cauldronBelow(const QcBlockAccess &world, QcBlockPos tip, QcBlockId liquid) const
{
    QcBlockPos at = tip;
    for (int step = 0; step < dripReach; ++step) {
        at = at.offset(0, -1, 0);
        const std::optional<QcBlockId> block = world.blockAt(at);
        if (block && filled(*block, liquid)) {
            return at;
        }
        if (!dripsThrough(world, at)) {
            return std::nullopt;
        }
    }
    return std::nullopt;
}

std::optional<QcBlockId> QcDripstoneGrowth::filled(QcBlockId cauldron, QcBlockId liquid) const
{
    if (!m_content->isValidBlock(cauldron) || !m_content->isValidBlock(liquid)) {
        return std::nullopt;
    }
    const QcBlockDefinition &definition = m_content->block(cauldron);
    const QcBlockProperty *levels = definition.property(u"level"_s);
    if (!definition.cauldron.isCauldron() || !levels) {
        return std::nullopt;
    }

    // Water raises a cauldron of water (also an empty one) by a level; lava fills an empty one.
    const QcCauldronDefinition &kind = definition.cauldron;
    const QString &bucket = m_content->block(liquid).flow.bucket;
    const qsizetype level = levels->values.indexOf(m_content->property(cauldron, u"level"_s));
    if (!kind.bottle.isEmpty() && bucket == kind.bucket && level >= 0 && level + 1 < levels->values.size()) {
        return m_content->withProperty(cauldron, u"level"_s, levels->values[level + 1]);
    }
    const std::optional<QcBlockId> lava = kind.lava.isEmpty() ? std::nullopt : m_content->blockId(kind.lava);
    if (level != 0 || !lava || bucket != kind.lavaBucket) {
        return std::nullopt;
    }
    const QcBlockProperty *full = m_content->block(*lava).property(u"level"_s);
    return full ? m_content->withProperty(*lava, u"level"_s, full->values.last()) : *lava;
}

bool QcDripstoneGrowth::grow(const QcBlockAccess &world, QcBlockPos pos, bool downward, const SetBlock &setBlock) const
{
    // Only under the block of dripstone with a water source above it.
    const std::optional<QcBlockId> spike = world.blockAt(pos);
    const std::optional<QcBlockId> holder = world.blockAt(pos.offset(0, 1, 0));
    const std::optional<QcBlockId> water = world.blockAt(pos.offset(0, 2, 0));
    if (!spike || !holder || !water || !QcDripstoneRules::isSpike(*m_content, *spike) || !m_content->isValidBlock(*holder)) {
        return false;
    }
    const QcDripstoneDefinition &dripstone = m_content->block(*spike).dripstone;
    const std::optional<QcBlockPos> tip = tipOf(world, pos, growthReach);
    if (m_content->block(*holder).name != dripstone.block || !isSourceOf(*water, dripstone.water) || !tip) {
        return false;
    }

    // The tip grows only into air or onto a tip pointing back at it.
    const std::optional<QcBlockId> ahead = world.blockAt(tip->offset(0, -1, 0));
    const bool free = ahead == qcAirBlockId || (ahead && QcDripstoneRules::isTip(*m_content, *ahead, QcBlockFace::Up, false));
    if (!free) {
        return false;
    }
    return downward ? growTip(world, *tip, QcBlockFace::Down, setBlock) : growBelow(world, *tip, setBlock);
}

bool QcDripstoneGrowth::growTip(const QcBlockAccess &world, QcBlockPos tip, QcBlockFace towards, const SetBlock &setBlock) const
{
    const std::optional<QcBlockId> spike = world.blockAt(tip);
    const QcBlockPos next = qcNeighbour(tip, towards);
    const std::optional<QcBlockId> ahead = world.blockAt(next);
    if (!spike || !ahead) {
        return false;
    }
    const QcBlockFace back = towards == QcBlockFace::Down ? QcBlockFace::Up : QcBlockFace::Down;
    if (QcDripstoneRules::isTip(*m_content, *ahead, back, false)) {
        // The two tips meet and merge.
        const bool first = setBlock(tip, QcDripstoneRules::spikeState(*m_content, *spike, towards, Thickness::TipMerge));
        const bool second = setBlock(next, QcDripstoneRules::spikeState(*m_content, *spike, back, Thickness::TipMerge));
        return first || second;
    }
    const bool open = *ahead == qcAirBlockId || isSourceOf(*ahead, m_content->block(*spike).dripstone.water);
    return open && setBlock(next, QcDripstoneRules::spikeState(*m_content, *spike, towards, Thickness::Tip));
}

bool QcDripstoneGrowth::growBelow(const QcBlockAccess &world, QcBlockPos tip, const SetBlock &setBlock) const
{
    const std::optional<QcBlockId> spike = world.blockAt(tip);
    QcBlockPos at = tip;
    for (int step = 0; step < stalagmiteReach && spike; ++step) {
        at = at.offset(0, -1, 0);
        const std::optional<QcBlockId> block = world.blockAt(at);
        if (!block || !m_content->isValidBlock(*block) || m_content->block(*block).liquid) {
            return false;
        }
        // A stalagmite's tip grows into air or onto the stalactite's tip above it (canTipGrow).
        const std::optional<QcBlockId> above = world.blockAt(at.offset(0, 1, 0));
        const bool open = above == qcAirBlockId || (above && QcDripstoneRules::isTip(*m_content, *above, QcBlockFace::Down, false));
        if (QcDripstoneRules::isTip(*m_content, *block, QcBlockFace::Up, false) && open) {
            return growTip(world, at, QcBlockFace::Up, setBlock);
        }
        // A new stalagmite on a floor that holds it, not standing in water.
        const std::optional<QcBlockId> floor = world.blockAt(at.offset(0, -1, 0));
        const bool wet = floor && m_content->isValidBlock(*floor) && m_content->block(*floor).liquid;
        if (*block == qcAirBlockId && QcDripstoneRules::isHeld(world, at, QcBlockFace::Up) && !wet) {
            return setBlock(at, QcDripstoneRules::spikeState(*m_content, *spike, QcBlockFace::Up, Thickness::Tip));
        }
        if (!dripsThrough(world, at)) {
            return false;
        }
    }
    return false;
}
