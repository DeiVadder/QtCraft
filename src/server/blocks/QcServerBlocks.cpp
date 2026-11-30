// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/blocks/QcServerBlocks.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/blockrules/QcRails.h"
#include "common/gameplay/QcDropRolls.h"
#include "common/gameplay/QcEnchanting.h"
#include "common/gameplay/QcMining.h"
#include "server/bees/QcBeehives.h"
#include "server/bees/QcBeeRules.h"
#include "server/blocks/QcBlockUpdateQueue.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/core/QcServerWorld.h"
#include "server/items/QcServerExperience.h"
#include "server/mobs/QcInfestation.h"

#include <algorithm>

using namespace Qt::StringLiterals;

QcServerBlocks::QcServerBlocks(QcServerState &state, QcServerSounds &sounds, QcBlockUpdateQueue &updates)
    : m_state(state)
    , m_sounds(sounds)
    , m_updates(updates)
{
}

void QcServerBlocks::setAndBroadcast(QcBlockPos pos, QcBlockId block)
{
    if (setQuietly(pos, block)) {
        sendBlock(pos, block);
    }
}

bool QcServerBlocks::setQuietly(QcBlockPos pos, QcBlockId block)
{
    const QcBlockId before = m_state.world().blockAt(pos).value_or(qcAirBlockId);
    if (!m_state.world().setBlock(pos, block)) {
        return false;
    }

    // A machine replaced by anything but another machine spills its contents, so does a chest
    // replaced by anything but another storage block; a storage block of another size keeps what
    // fits and spills the rest (QcBlockEntities::placed). A sapling placed starts to grow.
    dropSpills();
    if (m_state.blockEntities().isSapling(block) && !m_state.content().isSameBlock(before, block)) {
        m_state.plants().saplingPlaced(m_state.blockEntities(), pos, block);
    }

    m_updates.queueNeighbours(pos, block != qcAirBlockId);
    // Frames and paintings on or in front of it check their wall and room (decision E-790).
    m_state.entities().hangings().noteBlockChange(pos);
    // Rails one block higher or lower beside a rail connect across the slope, where that rail's own
    // neighbours let it meet them (decision E-382).
    if (QcRails::isRail(m_state.content(), before) || QcRails::isRail(m_state.content(), block)) {
        for (const QcBlockPos near : QcRails::shapeNeighbours(pos)) {
            m_updates.queue(near);
        }
    }
    // Circuits nearby look at the change in the next signal step (decision E-335).
    m_state.circuits().noteChange(m_state.world(), pos, before, block);
    return true;
}

void QcServerBlocks::sendBlock(QcBlockPos pos, QcBlockId block) const
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing && client->view.sentChunks.contains(pos.chunk())) {
            client->connection->send(QcMsg::BlockUpdate{pos, block});
        }
    }
}

void QcServerBlocks::dropSpills()
{
    const QList<QcBlockEntities::Spill> spills = m_state.blockEntities().takeSpills();
    for (const QcBlockEntities::Spill &spill : spills) {
        dropStacks(spill.stacks, spill.pos);
        QcServerExperience::drop(m_state, QcServerExperience::takeWhole(m_state, spill.experience),
                                 {spill.pos.x + 0.5, spill.pos.y + 0.5, spill.pos.z + 0.5});
    }
    // The items of campfires that went out or were broken (decision E-772).
    const QList<QcCampfires::Spill> food = m_state.world().campfires().takeSpills();
    for (const QcCampfires::Spill &spill : food) {
        dropStacks(spill.stacks, spill.pos);
    }
}

void QcServerBlocks::breakBlock(QcBlockPos pos, bool drops, const QcItemStack &tool)
{
    const std::optional<QcBlockId> previous = m_state.world().blockAt(pos);
    if (!previous || *previous == qcAirBlockId) {
        return;
    }

    const QcContentRegistry &content = m_state.content();
    const QcBlockDefinition &definition = content.block(*previous);
    // A slab broken out of a double slab drops both halves, a vertical one too (decision E-755).
    const bool doubleSlab = content.property(*previous, u"type"_s) == u"double"_s || content.property(*previous, u"double"_s) == u"true"_s;
    const bool paired = (definition.door || definition.bed) && QcBlockRules::hasPartner(m_state.world(), pos, *previous);
    // A portable container with contents drops as its item carrying them (QcBlockEntities spills
    // it, decision E-832), in creative mode too; empty, it drops as usual.
    const bool carriesContents = m_state.blockEntities().carriesContents(pos, *previous);
    // A named chest or furnace drops its item with the name (decision E-873).
    const QString name = m_state.blockEntities().nameAt(pos);
    // A nest or hive taken whole keeps its honey and bees; else they come out (decision E-1283).
    const std::optional<QcHiveData> hive = drops ? takeHive(pos, *previous, tool) : std::nullopt;

    setAndBroadcast(pos, qcAirBlockId);
    if (m_state.world().blockAt(pos) != qcAirBlockId) {
        return;
    }

    if (paired) {
        breakBlock(QcBlockRules::otherHalf(m_state.world(), pos, *previous), drops, tool);
    }

    m_sounds.playBlock(definition, QcBlockSoundAction::Break, pos);

    // The upper half of a door and the head of a bed drop nothing: the other half carries the item.
    const bool secondHalf = (definition.door && content.property(*previous, u"half"_s) == u"top"_s)
                            || (definition.bed && content.property(*previous, u"part"_s) == u"head"_s);
    const std::optional<QcItemId> hiveItem = hive ? content.itemId(definition.silkTouchDrop) : std::nullopt;
    if (hiveItem) {
        dropStacks({QcItemStack{*hiveItem, 1, 0}.withHive(*hive)}, pos);
    } else if (drops && !secondHalf && !carriesContents) {
        dropBlockItems(*previous, pos, name, tool);
        if (doubleSlab) {
            dropBlockItems(*previous, pos, {}, tool);
        }
        // An infested block lets its creature out (decision E-453), unless silk touch took it
        // whole (decision E-1250).
        if (!takesWhole(*previous, tool)) {
            QcInfestation::release(m_state, definition, pos);
        }
    }

    m_state.plants().blockRemoved(pos, *previous, m_state.world());
}

void QcServerBlocks::dropBlockItems(QcBlockId block, QcBlockPos pos, const QString &name, const QcItemStack &tool)
{
    dropItemsWithoutExperience(block, pos, name, tool);

    // Ores give experience with their drops (decision E-398), not when silk touch took them whole.
    if (takesWhole(block, tool)) {
        return;
    }
    const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
    QcServerExperience::drop(m_state, QcServerExperience::roll(m_state, m_state.content().block(block).experience), centre);
}

void QcServerBlocks::dropItemsWithoutExperience(QcBlockId block, QcBlockPos pos, const QString &name, const QcItemStack &tool)
{
    const QcContentRegistry &content = m_state.content();
    const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
    const auto spawn = [&](QcItemId item, int count) {
        const QcItemStack stack{item, count, 0};
        m_state.entities().items().spawnScattered(holdsName(item) && !name.isEmpty() ? stack.withName(name) : stack, centre, m_state.entities().newId());
    };
    // Silk touch takes the block whole (decision E-1250).
    if (takesWhole(block, tool)) {
        if (const std::optional<QcItemId> item = content.itemId(content.block(block).silkTouchDrop)) {
            spawn(*item, 1);
        }
        return;
    }

    const int fortune = QcEnchanting::levelOf(content, tool, QcEnchantmentEffect::Fortune);
    const bool withTool = QcMining::usesTool(content.block(block), content.isValidItem(tool.item) ? &content.item(tool.item) : nullptr);
    bool previousDropped = false;
    for (const QcItemDrop &drop : content.block(block).drops) {
        // Crops give their harvest only when ripe (decision E-289); an "otherwise" entry only
        // when the one before it did not drop (decision E-1252); a "withTool" entry only to the
        // block's tool (decision E-1528).
        const bool applies = (withTool || !drop.withTool) && std::ranges::all_of(drop.when, [&](const QcShapeCondition &condition) {
            return condition.values.contains(content.property(block, condition.property));
        });
        if (!applies || (drop.otherwise && previousDropped)) {
            previousDropped = false;
            continue;
        }
        previousDropped = QcDropRolls::drops(drop, fortune, m_state.random());
        const std::optional<QcItemId> item = previousDropped ? content.itemId(drop.item) : std::nullopt;
        if (item) {
            const int count = QcDropRolls::count(drop, fortune, m_state.random());
            if (count > 0) {
                spawn(*item, count);
            }
        }
    }
}

std::optional<QcHiveData> QcServerBlocks::takeHive(QcBlockPos pos, QcBlockId block, const QcItemStack &tool)
{
    QcBeehives &hives = m_state.world().beehives();
    if (!hives.isHive(block) || !takesWhole(block, tool)) {
        return std::nullopt;
    }
    const int honey = m_state.content().property(block, QString(QcBeeRules::honeyProperty)).toInt();
    return QcHiveData{.honeyLevel = std::clamp(honey, 0, QcHiveData::maxHoney), .bees = hives.takeWhole(pos)};
}

bool QcServerBlocks::takesWhole(QcBlockId block, const QcItemStack &tool) const
{
    const QcContentRegistry &content = m_state.content();
    return !content.block(block).silkTouchDrop.isEmpty() && QcEnchanting::levelOf(content, tool, QcEnchantmentEffect::SilkTouch) > 0;
}

bool QcServerBlocks::holdsName(QcItemId item) const
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block = content.isValidItem(item) ? content.blockId(content.item(item).placesBlock) : std::nullopt;
    return block && (m_state.blockEntities().containerSlots(*block) > 0 || m_state.blockEntities().machineOf(*block));
}

void QcServerBlocks::dropStacks(const QList<QcItemStack> &stacks, QcBlockPos pos)
{
    const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
    for (const QcItemStack &stack : stacks) {
        if (!stack.isEmpty()) {
            m_state.entities().items().spawnScattered(stack, centre, m_state.entities().newId());
        }
    }
}
