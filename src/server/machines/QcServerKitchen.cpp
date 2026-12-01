// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcServerKitchen.h"

#include "common/content/registry/QcSoundKeys.h"
#include "common/physics/QcPhysics.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerInventory.h"

using namespace Qt::StringLiterals;

QcServerKitchen::QcServerKitchen(QcServerState &state, QcServerSounds &sounds, QcServerBlocks &blocks, QcServerInventory &inventory,
                                 QcPlayerHealth &health)
    : m_state(state)
    , m_sounds(sounds)
    , m_blocks(blocks)
    , m_inventory(inventory)
    , m_health(health)
    , m_candles(state, sounds, blocks, inventory)
{
}

bool QcServerKitchen::use(QcServerClient &client, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || client.dead) {
        return false;
    }

    const QcBlockDefinition &definition = m_state.content().block(*block);
    if (m_candles.use(client, pos, *block)) {
        return true;
    }
    if (!definition.flame.eatsInto.isEmpty()) {
        return eatCandleCake(client, pos, *block);
    }
    if (definition.bites.isEdible()) {
        return eatBite(client, pos, *block);
    }
    if (definition.cauldron.isCauldron()) {
        return useCauldron(client, pos, *block);
    }
    if (definition.campfire.cooks()) {
        return putOut(client, pos, *block) || putOnCampfire(client, pos, *block);
    }
    return false;
}

bool QcServerKitchen::useCauldron(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    if (!held) {
        return false;
    }

    const QcContentRegistry &content = m_state.content();
    const QcCauldronDefinition &cauldron = content.block(block).cauldron;
    const QcBlockProperty *property = content.block(block).property(u"level"_s);
    if (!property) {
        return false;
    }

    const QStringList &levels = property->values;
    if (const std::optional<bool> snow = useSnow(client, pos, block, levels)) {
        return *snow;
    }
    const qsizetype level = levels.indexOf(content.property(block, u"level"_s));
    const qsizetype top = levels.size() - 1;
    if (held->bottles && level > 0 && !cauldron.bottle.isEmpty()) {
        changeCauldron(client, pos, levels[level - 1], cauldron.bottle);
    } else if (held->name == cauldron.bottle && level >= 0 && level < top) {
        changeCauldron(client, pos, levels[level + 1], held->emptiesTo);
    } else if (held->name == cauldron.bucket && level >= 0) {
        // Also on a full cauldron: the bucket empties, the level stays.
        changeCauldron(client, pos, levels[top], held->emptiesTo);
    } else if (held->scoops && level == top) {
        const QString bucket = cauldron.bucket;
        changeCauldron(client, pos, levels[0], bucket);
    } else if (held->name == cauldron.bottle) {
        // A full cauldron takes no more: the bottle is drunk as anywhere else.
        m_health.consume(client);
    } else {
        return false;
    }
    return true;
}

std::optional<bool> QcServerKitchen::useSnow(QcServerClient &client, QcBlockPos pos, QcBlockId block, const QStringList &levels)
{
    const QcContentRegistry &content = m_state.content();
    const QcItemDefinition *held = m_state.heldItem(client);
    if (!held) {
        return std::nullopt;
    }
    const QcCauldronDefinition &cauldron = content.block(block).cauldron;
    const qsizetype level = levels.indexOf(content.property(block, u"level"_s));

    // An empty bucket takes a full cauldron of powder snow, which becomes an empty cauldron.
    if (!cauldron.empty.isEmpty()) {
        const std::optional<QcBlockId> empty = content.blockId(cauldron.empty);
        if (held->scoops && level == levels.size() - 1 && empty) {
            setCauldron(client, pos, *empty, cauldron.bucket);
            return true;
        }
        return false;
    }

    // A bucket of powder snow or of lava fills an empty cauldron (decisions E-1505, E-1517).
    const QString filler = held->name == cauldron.snowBucket ? cauldron.snow : held->name == cauldron.lavaBucket ? cauldron.lava : QString();
    const std::optional<QcBlockId> filled = filler.isEmpty() ? std::nullopt : content.blockId(filler);
    if (!filled || level != 0) {
        return std::nullopt;
    }
    const QcBlockProperty *filledLevels = content.block(*filled).property(u"level"_s);
    const QcBlockId full = filledLevels ? content.withProperty(*filled, u"level"_s, filledLevels->values.last()) : *filled;
    setCauldron(client, pos, full, held->emptiesTo);
    return true;
}

void QcServerKitchen::changeCauldron(QcServerClient &client, QcBlockPos pos, const QString &level, const QString &item)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    setCauldron(client, pos, m_state.content().withProperty(block.value_or(qcAirBlockId), u"level"_s, level), item);
}

void QcServerKitchen::setCauldron(QcServerClient &client, QcBlockPos pos, QcBlockId block, const QString &item)
{
    m_blocks.setAndBroadcast(pos, block);
    m_sounds.play(QString::fromLatin1(QcSoundKeys::bucketFill), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
    // Creative players keep what they hold, like the items they place.
    if (!client.rules().infiniteItems) {
        m_inventory.exchangeHeld(client, item);
        m_inventory.send(client);
    }
}

bool QcServerKitchen::eatBite(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    // Full players and players whose hunger stands still (creative mode) leave the cake as it is; the
    // use is still the cake's, so nothing is placed against it.
    bite(client, pos, block);
    return true;
}

bool QcServerKitchen::eatCandleCake(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    // A lighter lights the candle instead (QcFireIgnition calls light()).
    const QcItemDefinition *held = m_state.heldItem(client);
    if (held && held->ignites) {
        return false;
    }
    // The use is the candle cake's even when nobody eats, so nothing is placed against it.
    const std::optional<QcBlockId> cake = m_state.content().blockId(m_state.content().block(block).flame.eatsInto);
    if (cake && bite(client, pos, *cake)) {
        m_blocks.dropBlockItems(block, pos);
    }
    return true;
}

bool QcServerKitchen::bite(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcBlockDefinition &definition = m_state.content().block(block);
    if (client.hunger.frozen() || !client.hunger.eat(definition.bites.food, definition.bites.saturation)) {
        return false;
    }

    const QcBlockProperty *bites = definition.property(u"bites"_s);
    const qsizetype taken = bites ? bites->values.indexOf(m_state.content().property(block, u"bites"_s)) : -1;
    const bool last = !bites || taken < 0 || taken + 1 >= bites->values.size();
    m_blocks.setAndBroadcast(pos, last ? qcAirBlockId : m_state.content().withProperty(block, u"bites"_s, bites->values[taken + 1]));
    m_sounds.play(QString::fromLatin1(QcSoundKeys::playerEat), client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0});
    m_health.sendFood(client);
    return true;
}

bool QcServerKitchen::putOnCampfire(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcItemStack held = client.inventory.slot(client.inventory.selectedHotbarSlot());
    const QcCampfireDefinition &campfire = m_state.content().block(block).campfire;
    if (held.isEmpty() || !m_state.machineRules().recipeFor(campfire.category, campfire.kinds, held.item)) {
        return false;
    }

    // A full campfire takes nothing more; the use is still the campfire's (the food is not eaten).
    if (m_state.world().campfires().put(pos, campfire.slotCount, held.item) && !client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
    }
    m_sounds.playBlock(m_state.content().block(block), QcBlockSoundAction::Place, pos);
    m_inventory.send(client);
    return true;
}

bool QcServerKitchen::putOut(QcServerClient &client, QcBlockPos pos, QcBlockId block)
{
    const QcItemDefinition *held = m_state.heldItem(client);
    const std::optional<QcBlockId> out = m_state.content().blockId(m_state.content().block(block).campfire.extinguishesInto);
    if (!held || !out || !putsOut(*held)) {
        return false;
    }
    // Putting it out changes the block: in adventure only where the allow-lists permit the held item
    // on it (decision E-735); cooking on it changes no block and stays allowed.
    if (!m_state.info().adventure.permits(client.gameMode, QcAdventureRules::Action::PlaceOn, held, m_state.content().block(block))) {
        return false;
    }

    // The items on it drop (QcCampfires::noteBlock); a bucket is poured out, a shovel wears.
    m_blocks.setAndBroadcast(pos, *out);
    m_sounds.play(QString::fromLatin1(QcSoundKeys::liquidHiss), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
    if (held->placesBlock.isEmpty()) {
        m_inventory.wearHeld(client);
    } else if (!client.rules().infiniteItems) {
        m_inventory.exchangeHeld(client, held->emptiesTo);
    }
    m_inventory.send(client);
    return true;
}

bool QcServerKitchen::putsOut(const QcItemDefinition &held) const
{
    if (held.tool == u"shovel"_s) {
        return true;
    }
    const std::optional<QcBlockId> poured = held.placesBlock.isEmpty() ? std::nullopt : m_state.content().blockId(held.placesBlock);
    return poured && !held.emptiesTo.isEmpty() && m_state.content().block(*poured).liquid && m_state.content().block(*poured).contactDamage <= 0.0;
}

bool QcServerKitchen::light(QcBlockPos pos)
{
    if (m_candles.light(pos)) {
        return true;
    }
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    const std::optional<QcBlockId> lit = block ? m_state.content().blockId(m_state.content().block(*block).campfire.lightsInto) : std::nullopt;
    if (!lit) {
        return false;
    }
    m_blocks.setAndBroadcast(pos, *lit);
    return true;
}

void QcServerKitchen::tick()
{
    if (m_state.world().campfires().size() == 0) {
        return;
    }
    const QList<QcBlockPos> campfires = m_state.world().campfires().positions();
    for (const QcBlockPos &pos : campfires) {
        cook(pos);
    }
    announceChanges();
}

void QcServerKitchen::cook(QcBlockPos pos)
{
    const QcCampfires::Entry *entry = m_state.world().campfires().at(pos);
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!entry || !block || !m_state.isLoadedAt(pos)) {
        return;
    }

    const QcCampfireDefinition &campfire = m_state.content().block(*block).campfire;
    m_state.world().campfires().addCookingTime(pos, QcPhysics::tickDuration);
    QcCampfires::Entry next = *entry;
    QList<QcItemStack> done;
    for (QcCampfires::Slot &slot : next.places) {
        if (slot.stack.isEmpty()) {
            continue;
        }
        const QcSmeltingRecipe *recipe = m_state.machineRules().recipeFor(campfire.category, campfire.kinds, slot.stack.item);
        const std::optional<QcItemId> result = recipe ? m_state.content().itemId(recipe->resultItem) : std::nullopt;
        // An item without a recipe any more (a mod went) comes off as it is.
        if (!result || slot.cooked >= campfire.seconds) {
            done.append(result ? QcItemStack{*result, recipe->resultCount, 0} : slot.stack);
            slot = {};
        }
    }
    // Only a finished item changes the entry; the cooking time was added in place.
    if (done.isEmpty()) {
        return;
    }
    m_state.world().campfires().set(next);
    m_blocks.dropStacks(done, pos);
}

void QcServerKitchen::announceChanges()
{
    const QList<QcBlockPos> changes = m_state.world().campfires().takeChanges();
    for (const QcBlockPos &pos : changes) {
        const QcMsg::CampfireDisplay display = displayOf(m_state.world(), pos);
        for (const auto &client : m_state.clients()) {
            if (client->state == QcServerClient::State::Playing && client->view.sentChunks.contains(pos.chunk())) {
                client->connection->send(display);
            }
        }
    }
}

QcMsg::CampfireDisplay QcServerKitchen::displayOf(const QcServerWorld &world, QcBlockPos pos)
{
    QcMsg::CampfireDisplay display{pos, {}};
    if (const QcCampfires::Entry *entry = world.campfires().at(pos)) {
        for (const QcCampfires::Slot &slot : entry->places) {
            display.items.append(slot.stack.isEmpty() ? qcNoItem : slot.stack.item);
        }
    }
    return display;
}
