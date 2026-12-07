// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bees/QcHiveHarvest.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/inventory/QcItemStack.h"
#include "server/advancements/QcServerAdvancements.h"
#include "server/bees/QcBeehives.h"
#include "server/bees/QcBeeRules.h"
#include "server/bees/QcServerBees.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerClient.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/core/QcServerWorld.h"
#include "server/gameplay/QcServerInventory.h"

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// The sound shears make at a hive.
constexpr auto shearSound = "qtcraft:block.beehive.shear";

} // namespace

QcHiveHarvest::QcHiveHarvest(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory, QcServerBees &bees)
    : m_state(state)
    , m_sounds(sounds)
    , m_blocks(blocks)
    , m_inventory(inventory)
    , m_bees(bees)
{
}

int QcHiveHarvest::honeyAt(QcBlockPos pos) const
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !m_state.world().beehives().isHive(*block)) {
        return -1;
    }
    return m_state.content().property(*block, QString(QcBeeRules::honeyProperty)).toInt();
}

QList<QcItemStack> QcHiveHarvest::take(QcBlockPos pos, const QcItemStack &tool)
{
    const QcContentRegistry &content = m_state.content();
    if (honeyAt(pos) < QcHiveData::maxHoney || !content.isValidItem(tool.item)) {
        return {};
    }
    const QcItemDefinition &held = content.item(tool.item);
    const QcVec3 middle = QcBeeRules::middleOf(pos);
    QList<QcItemStack> taken;
    if (held.carves) {
        if (const std::optional<QcItemId> comb = content.itemId(QString(QcBeeRules::honeycombItem))) {
            taken.append({*comb, QcBeeRules::combsPerHarvest, 0});
            m_sounds.play(QString::fromLatin1(shearSound), middle);
        }
    } else if (held.bottles) {
        if (const std::optional<QcItemId> bottle = content.itemId(QString(QcBeeRules::honeyBottleItem))) {
            taken.append({*bottle, 1, 0});
            m_sounds.play(QString::fromLatin1(QcSoundKeys::bottleCatch), middle);
        }
    }
    if (!taken.isEmpty()) {
        const QcBlockId block = m_state.world().blockAt(pos).value_or(qcAirBlockId);
        m_blocks.setAndBroadcast(pos, content.withProperty(block, QString(QcBeeRules::honeyProperty), u"0"_s));
    }
    return taken;
}

bool QcHiveHarvest::use(QcServerClient &client, QcBlockPos pos)
{
    const QcItemStack tool = client.inventory.selectedStack();
    const QList<QcItemStack> taken = take(pos, tool);
    if (taken.isEmpty()) {
        return false;
    }

    if (m_state.content().item(tool.item).carves) {
        m_inventory.giveOrThrow(client, taken.front());
        m_inventory.wearHeld(client);
    } else if (!client.rules().infiniteItems) {
        m_inventory.exchangeHeld(client, QString(QcBeeRules::honeyBottleItem));
    } else {
        m_inventory.giveOrThrow(client, taken.front());
    }
    m_inventory.send(client);

    // Over smoke the bees stay calm, which an advancement asks for (decision E-1304).
    if (smoked(pos)) {
        const QcBlockId hive = m_state.world().blockAt(pos).value_or(qcAirBlockId);
        const QcContentRegistry &content = m_state.content();
        m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::SafelyHarvestHoney, .item = content.item(tool.item).name,
                                                .block = content.block(hive).name});
        return true;
    }

    // Without smoke the swarm around an occupied hive turns on the player, and the bees inside
    // come out at him (the role model's order: angerNearbyBees, then the release).
    const QcBeehives::Entry *hive = m_state.world().beehives().at(pos);
    if (hive && !hive->bees.isEmpty()) {
        m_bees.angerSwarm(pos, client.id);
    }
    m_bees.releaseAll(pos, client.id, false);
    return true;
}

QList<QcItemStack> QcHiveHarvest::dispense(QcBlockPos pos, const QcItemStack &tool)
{
    const QList<QcItemStack> taken = take(pos, tool);
    // As the role model's dispensers: the bees come out calm, smoke or not, since no player
    // harvested.
    if (!taken.isEmpty()) {
        m_bees.releaseCalm(pos);
    }
    return taken;
}

void QcHiveHarvest::placed(QcBlockPos pos, const QcItemStack &stack)
{
    const QcHiveData carried = stack.itemData().hive;
    QcBeehives::Entry *hive = m_state.world().beehives().at(pos);
    if (!hive || carried.isEmpty()) {
        return;
    }

    const QcContentRegistry &content = m_state.content();
    const QcBlockId block = m_state.world().blockAt(pos).value_or(qcAirBlockId);
    const qsizetype room = m_state.world().beehives().capacityOf(block);
    hive->bees = carried.bees.mid(0, room);
    if (carried.honeyLevel > 0) {
        const int level = std::clamp(carried.honeyLevel, 0, QcHiveData::maxHoney);
        m_blocks.setAndBroadcast(pos, content.withProperty(block, QString(QcBeeRules::honeyProperty), QString::number(level)));
    }
}

bool QcHiveHarvest::smoked(QcBlockPos pos) const
{
    const QcContentRegistry &content = m_state.content();
    for (int depth = 1; depth <= QcBeeRules::smokeReach; ++depth) {
        const std::optional<QcBlockId> block = m_state.world().blockAt(pos.offset(0, -depth, 0));
        if (!block || !content.isValidBlock(*block)) {
            return false;
        }
        // The first block in the way decides, as the role model's fence-post test.
        if (!content.state(*block).collision.isEmpty()) {
            return content.block(*block).campfire.cooks();
        }
    }
    return false;
}
