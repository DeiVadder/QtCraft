// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcServerCandles.h"

#include "common/content/registry/QcSoundKeys.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcServerInventory.h"

using namespace Qt::StringLiterals;

QcServerCandles::QcServerCandles(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory)
    : m_state(state)
    , m_sounds(sounds)
    , m_blocks(blocks)
    , m_inventory(inventory)
{
}

bool QcServerCandles::use(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcBlockDefinition &definition = m_state.content().block(block);
    if (definition.bites.isEdible()) {
        return putOnCake(client, pos, block);
    }
    // Only an empty hand puts a flame out; flint and steel lights it through the fire (light()).
    return definition.flame.lights && !m_state.heldItem(client) && putOut(pos, block);
}

bool QcServerCandles::light(QcBlockPos pos)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    const QcContentRegistry &content = m_state.content();
    if (!block || !content.isValidBlock(*block) || !content.block(*block).flame.lights || content.property(*block, u"lit"_s) == u"true"_s) {
        return false;
    }
    // The lighter plays its own sound (QcFireIgnition).
    m_blocks.setAndBroadcast(pos, content.withProperty(*block, u"lit"_s, u"true"_s));
    return true;
}

bool QcServerCandles::putOut(QcBlockPos pos, QcBlockId block)
{
    const QcContentRegistry &content = m_state.content();
    if (content.property(block, u"lit"_s) != u"true"_s) {
        return false;
    }
    m_blocks.setAndBroadcast(pos, content.withProperty(block, u"lit"_s, u"false"_s));
    m_sounds.play(QString::fromLatin1(QcSoundKeys::liquidHiss), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
    return true;
}

bool QcServerCandles::putOnCake(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcContentRegistry &content = m_state.content();
    const QcItemDefinition *held = m_state.heldItem(client);
    const std::optional<QcBlockId> candle = held && !held->placesBlock.isEmpty() ? content.blockId(held->placesBlock) : std::nullopt;
    const std::optional<QcBlockId> cake = candle ? content.blockId(content.block(*candle).flame.cake) : std::nullopt;
    const QcBlockProperty *bites = content.block(block).property(u"bites"_s);
    if (!cake || (bites && content.property(block, u"bites"_s) != bites->values.constFirst())) {
        return false;
    }
    // Putting a candle on changes the block: in adventure only where the allow-lists permit it
    // (decision E-735).
    if (!m_state.info().adventure.permits(client.gameMode, QcAdventureRules::Action::PlaceOn, held, content.block(block))) {
        return false;
    }

    m_blocks.setAndBroadcast(pos, *cake);
    m_sounds.playBlock(content.block(*candle), QcBlockSoundAction::Place, pos);
    if (!client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
        m_inventory.send(client);
    }
    return true;
}
