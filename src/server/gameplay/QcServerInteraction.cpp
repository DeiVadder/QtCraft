// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcServerInteraction.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/gameplay/QcAirSupply.h"
#include "common/gameplay/QcArmourEnchanting.h"
#include "common/gameplay/QcEffectRules.h"
#include "common/gameplay/QcEnchanting.h"
#include "common/gameplay/QcMining.h"
#include "common/gameplay/QcSwingSpeed.h"
#include "common/physics/QcPhysics.h"
#include "common/physics/QcPlayerInput.h"
#include "common/protocol/QcChatText.h"
#include "server/animals/QcServerAnimals.h"
#include "server/blockentities/QcServerSigns.h"
#include "server/blocks/QcBlockDyeing.h"
#include "server/blocks/QcBlockHopping.h"
#include "server/blocks/QcFireIgnition.h"
#include "server/blocks/QcOpeners.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/boats/QcServerBoats.h"
#include "server/bosses/QcCrystalPlacing.h"
#include "server/bosses/QcHydraSummoning.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/dimensions/QcServerPortals.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcPlayerHealth.h"
#include "server/gameplay/QcServerCombat.h"
#include "server/gameplay/QcServerCrafting.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/gameplay/QcServerStands.h"
#include "server/gameplay/QcToolWear.h"
#include "server/golems/QcServerGolems.h"
#include "server/hanging/QcServerHanging.h"
#include "server/machines/QcBlockScreens.h"
#include "server/machines/QcServerKitchen.h"
#include "server/machines/QcServerWorkstations.h"
#include "server/minecarts/QcServerMinecarts.h"
#include "server/plants/QcServerPlants.h"
#include "server/projectiles/QcCloudBottling.h"
#include "server/signal/QcServerCircuits.h"

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

QcServerInteraction::QcServerInteraction(QcServerState &state, const Parts &parts)
    : m_state(state)
    , m_parts(parts)
    , m_anchors(state, parts.sounds, parts.blocks, parts.inventory, parts.explosions)
{
}

double QcServerInteraction::miningFactor(const QcServerState &state, const QcServerClient &client)
{
    const QcVec3 eyes = client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    const bool submerged = QcAirSupply::submergedAt(state.world(), eyes);
    return QcEffectRules::miningFactor(state.content(), client.effects.all()) * QcArmourEnchanting::miningFactor(state.content(), client.equipment, submerged);
}

void QcServerInteraction::finishMining(QcServerClient &client, QcBlockPos pos)
{
    const bool sameTarget = client.mining.pos && *client.mining.pos == pos;
    client.mining.pos.reset();

    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!sameTarget || !block || *block == qcAirBlockId || !QcLineOfSight::isWithinReach(client, pos) || !QcLineOfSight::canSee(m_state.world(), client, pos)
        || !permits(client, QcAdventureRules::Action::Break, pos)) {
        // Resend the true block so a client that predicted the break shows it again.
        if (block) {
            client.connection->send(QcMsg::BlockUpdate{pos, *block});
        }
        return;
    }

    const QcBlockDefinition &definition = m_state.content().block(*block);
    const QcItemDefinition *held = m_state.heldItem(client);
    // Shears (the item that carves) cut a tripwire without setting its hooks off (decision E-782);
    // only a break that happens disarms it.
    const auto disarmCutWire = [&] {
        if (held && held->carves && definition.signal.kind == QcSignalKind::Tripwire) {
            m_state.world().setBlock(pos, m_state.content().withProperty(*block, u"disarmed"_s, u"true"_s));
        }
    };

    if (client.rules().instantBreak) {
        // Creative mode: every block breaks at once, without drops or wear (decision E-282).
        disarmCutWire();
        m_parts.blocks.breakBlock(pos, false);
        m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::BlockBroken, .block = definition.name});
        m_parts.animals.barter().alarm(client, definition.name, false);
        return;
    }

    const QcItemStack heldStack = client.inventory.selectedStack();
    const int efficiency = QcEnchanting::levelOf(m_state.content(), heldStack, QcEnchantmentEffect::Efficiency);
    // Haste counts as it was when the mining began or as it is now, whichever is faster: the client
    // may have mined on with an effect that ended meanwhile (decision E-992).
    const double haste = std::max(client.mining.startFactor, miningFactor(m_state, client));
    const double seconds = QcMining::breakSeconds(definition, held, QcEnchanting::speedBonus(efficiency)) / haste;
    // In the players' time, so the mining takes as long at every tick rate.
    constexpr qint64 tickNs = static_cast<qint64>(QcPhysics::tickDuration * 1e9);
    const qint64 requiredNs = static_cast<qint64>(std::ceil(seconds * QcPhysics::tickRate)) * tickNs;
    const qint64 toleranceNs = (miningToleranceTicks - 1) * tickNs + std::max(tickNs, m_state.clock().lastTickNs());
    if (seconds < 0.0 || m_state.clock().playerTimeNs() - client.mining.startNs + toleranceNs < requiredNs) {
        client.connection->send(QcMsg::BlockUpdate{pos, *block});
        return;
    }

    // Drops fall into the world as items (decision E-028). The bees of a nest or hive come out at
    // the player before it goes (decision E-1283).
    disarmCutWire();
    m_parts.animals.bees().brokenBy(pos, client.id, heldStack);
    m_parts.blocks.breakBlock(pos, QcMining::canHarvest(definition, held), heldStack);
    m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::BlockBroken, .block = definition.name});
    // Gold and containers the creatures that barter guard (decision E-1081).
    m_parts.animals.barter().alarm(client, definition.name, false);
    client.hunger.exhaust(QcHunger::mineBlock);

    if (held && held->durability > 0) {
        const int slot = client.inventory.selectedHotbarSlot();
        client.inventory.setSlot(slot, QcToolWear::worn(m_state, client.inventory.slot(slot)));
    }

    m_parts.inventory.send(client);
}

void QcServerInteraction::useItem(QcServerClient &client, const QcMsg::UseItem &message)
{
    client.swung = true;

    // Nothing is used, placed or scooped through walls; the client may have predicted a placement.
    if (!QcLineOfSight::canSee(m_state.world(), client, message.target)) {
        if (const std::optional<QcBlockId> clicked = m_state.world().blockAt(message.target)) {
            client.connection->send(QcMsg::BlockUpdate{message.target, *clicked});
        }
        rejectPlacement(client, qcNeighbour(message.target, message.face));
        return;
    }

    if (useClickedBlock(client, message.target)) {
        return;
    }
    // Soul anchors and beds that explode (decisions E-1112, E-1113); the client may have predicted
    // the held block placed against them.
    if (!client.sneaking && QcLineOfSight::isWithinReach(client, message.target) && m_anchors.use(client, message.target)) {
        rejectPlacement(client, qcNeighbour(message.target, message.face));
        return;
    }

    const QcItemDefinition *held = m_state.heldItem(client);
    // Adventure mode (decision E-735): the held item acts on the block only where the world's
    // allow-lists permit it; food that would plant is eaten instead.
    if (!permits(client, QcAdventureRules::Action::PlaceOn, message.target)) {
        if (const std::optional<QcBlockId> clicked = m_state.world().blockAt(message.target)) {
            client.connection->send(QcMsg::BlockUpdate{message.target, *clicked});
        }
        rejectPlacement(client, qcNeighbour(message.target, message.face));
        if (held && held->food > 0) {
            m_parts.health.consume(client);
        }
        return;
    }

    const std::optional<QcBlockId> clicked = m_state.world().blockAt(message.target);
    if (held && (held->scoops || held->bottles)) {
        // A cloud with a bottle item comes before the water aimed at (decision E-1402).
        if (held->bottles && QcCloudBottling(m_state, m_parts.sounds, m_parts.inventory).fill(client)) {
            return;
        }
        if (takeLiquid(client, message.target, *held)) {
            noteUse(client, held, clicked);
        }
        return;
    }

    const bool reshaped = m_parts.plants.till(client, message.target, message.face, held)
                          || m_parts.plants.flatten(client, message.target, message.face, held)
                          || m_parts.plants.fertilize(client, message.target, held)
                          || m_parts.plants.carve(client, message.target, message.face, held)
                          || m_parts.plants.strip(client, message.target, held)
                          || QcBlockDyeing(m_state, m_parts.blocks, m_parts.sounds, m_parts.inventory).dye(client, message.target, held);
    if (reshaped || m_parts.portals.use(client, message) || m_parts.ignition.use(client, message)) {
        noteUse(client, held, clicked);
        return;
    }
    if (m_parts.stands.place(client, message) || m_parts.minecarts.place(client, message) || m_parts.boats.place(client, message)
        || QcServerHanging(m_state, m_parts.sounds, m_parts.inventory).place(client, message) || QcCrystalPlacing(m_state, m_parts.inventory).place(client, message)) {
        return;
    }
    placeHeld(client, message, held);
}

bool QcServerInteraction::permits(const QcServerClient &client, QcAdventureRules::Action action, QcBlockPos pos) const
{
    if (!client.rules().buildByAllowList) {
        return true;
    }

    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !m_state.content().isValidBlock(*block)) {
        return false;
    }
    return m_state.info().adventure.permits(client.gameMode, action, m_state.heldItem(client), m_state.content().block(*block));
}

bool QcServerInteraction::useClickedBlock(QcServerClient &client, QcBlockPos target)
{
    // Every use below needs a block, and a sneaking player places against it instead.
    const std::optional<QcBlockId> clickedBlock = m_state.world().blockAt(target);
    if (!clickedBlock || client.sneaking) {
        return false;
    }

    if (openScreen(client, target, *clickedBlock)) {
        return true;
    }

    // Glow berries off a cave vine (decision E-1498).
    if (m_parts.plants.pick(client, target)) {
        return true;
    }

    if (m_state.content().block(*clickedBlock).toggles && QcLineOfSight::isWithinReach(client, target)) {
        QcOpeners(m_state, m_parts.sounds, m_parts.blocks).toggle(target, *clickedBlock);
        return true;
    }

    // A dye colours a sign's text, glow ink makes it glow, else the sign opens its editor
    // (decisions E-830, E-1541, E-766).
    QcBlockDyeing dyeing(m_state, m_parts.blocks, m_parts.sounds, m_parts.inventory);
    if (dyeing.dyeSign(client, target, m_state.heldItem(client)) || dyeing.inkSign(client, target, m_state.heldItem(client))
        || QcServerSigns(m_state).openEditor(client, target)) {
        return true;
    }

    // Cake and campfires (decisions E-772, E-773).
    if (QcLineOfSight::isWithinReach(client, target) && m_parts.kitchen.use(client, target)) {
        return true;
    }

    // Shears and glass bottles harvest full nests and hives (decision E-1283).
    if (QcLineOfSight::isWithinReach(client, target) && m_parts.animals.bees().harvest().use(client, target)) {
        return true;
    }

    // The shade egg hops away (decision E-1382).
    if (hop(client, target)) {
        return true;
    }

    // Levers, buttons and repeaters (decision E-339); a spammed switch is ignored beyond its budget.
    if (m_state.content().block(*clickedBlock).signal.isUsable() && QcLineOfSight::isWithinReach(client, target)) {
        if (client.input.rateLimiter.allow(QcRateLimiter::Kind::Switch, m_state.clock().playerTimeNs())) {
            m_parts.circuits.use(target);
        }
        return true;
    }

    return false;
}

bool QcServerInteraction::openScreen(QcServerClient &client, QcBlockPos target, QcBlockId clickedBlock)
{
    // Using a machine opens its screen, a crafting table its 3 x 3 grid.
    const bool storage = m_state.blockEntities().containerSlots(clickedBlock) > 0 || m_state.blockEntities().isPersonal(clickedBlock);

    if ((m_state.machineRules().machineOf(clickedBlock) || storage) && QcLineOfSight::isWithinReach(client, target)) {
        m_parts.screens.open(client, target);
        if (storage) {
            m_parts.animals.barter().alarm(client, m_state.content().block(clickedBlock).name, true);
        }
        return true;
    }

    if (m_state.content().block(clickedBlock).opensCrafting && QcLineOfSight::isWithinReach(client, target)) {
        m_parts.crafting.openCraftingTable(client, target);
        return true;
    }

    // The stonecutter, the enchanting table, the anvil, the smithing table, the beacon and the
    // grindstone.
    return QcLineOfSight::isWithinReach(client, target) && m_parts.workstations.open(client, target);
}

bool QcServerInteraction::hop(const QcServerClient &client, QcBlockPos target)
{
    QcBlockHopping hopping(m_state, m_parts.blocks);
    if (!client.hasBody() || !hopping.hops(target) || !QcLineOfSight::isWithinReach(client, target) || !QcLineOfSight::canSee(m_state.world(), client, target)) {
        return false;
    }
    hopping.hop(target);
    return true;
}

bool QcServerInteraction::hitBlock(QcServerClient &client, QcBlockPos target)
{
    // In creative mode the hit breaks it, as in the role model; where a player may not break the
    // block (adventure mode), the hit does nothing to it either.
    return client.gameMode != QcGameMode::Creative && !client.dead && permits(client, QcAdventureRules::Action::Break, target) && hop(client, target);
}

void QcServerInteraction::placeHeld(QcServerClient &client, const QcMsg::UseItem &message, const QcItemDefinition *held)
{
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> clicked = m_state.world().blockAt(message.target);
    const std::optional<QcBlockId> placed = held ? content.blockId(held->placesBlock) : std::nullopt;
    const bool clickedLiquid = clicked && content.isValidBlock(*clicked) && content.block(*clicked).liquid;
    // A floating block (a lily pad, decision E-774) goes onto the surface of the liquid it was aimed
    // at, never into a liquid further down a column.
    const std::optional<QcBlockId> above = m_state.world().blockAt(message.target.offset(0, 1, 0));
    const bool surface = above && content.isValidBlock(*above) && !content.block(*above).liquid;
    const bool floating = placed && clickedLiquid && surface && content.block(*placed).floats;
    const QcBlockFace face = floating ? QcBlockFace::Up : message.face;
    const bool clickedSolid = clicked && content.isValidBlock(*clicked) && !clickedLiquid;
    // The view the client predicted the placement with, else that of its latest input (decision E-853).
    // The decoder rejects non-finite values; the ranges are enforced here.
    const QcMsg::UseItem::View sent = message.view.value_or(QcMsg::UseItem::View{client.yaw, client.pitch});
    const QcMsg::UseItem::View view{qcWrappedYaw(sent.yaw), std::clamp(sent.pitch, -90.0F, 90.0F)};
    const std::optional<QcPlacedBlock> placement =
        placed && (clickedSolid || floating) && *clicked != qcAirBlockId
            ? QcBlockRules::placement(m_state.world(), *placed, {message.target, face, message.hit, view.yaw, view.pitch})
            : std::nullopt;

    const QcBlockPos target = placement ? placement->pos : qcNeighbour(message.target, face);
    const std::optional<QcBlockId> existing = m_state.world().blockAt(target);
    // A fish bucket whose fish may not come out (decision E-501) pours nothing.
    if (!placement || !existing || !QcLineOfSight::isWithinReach(client, target) || !mayPlace(client, placement->block, *placed, target)
        || !QcServerAnimals::mayRelease(m_state, *held, QcServerAnimals::releasePoint(target))) {
        rejectPlacement(client, target);
        // Food that plants (carrots, potatoes) is eaten where it cannot be planted (decision E-292).
        if (held && held->food > 0) {
            m_parts.health.consume(client);
        }
        return;
    }

    applyPlacement(client, *held, placement->block, target);
}

bool QcServerInteraction::mayPlace(QcServerClient &client, QcBlockId state, QcBlockId placed, QcBlockPos target) const
{
    const QcContentRegistry &content = m_state.content();
    // Saplings need suitable ground.
    const QcBlockDefinition &placedDefinition = content.block(state);
    const std::optional<QcBlockId> ground = m_state.world().blockAt(target.offset(0, -1, 0));
    if (placedDefinition.sapling.isSapling() && !m_state.plants().canPlant(placed, ground)) {
        return false;
    }

    if (placedDefinition.containerSlots > 0 && !placedDefinition.personalContainer && m_state.blockEntities().isContainerTableFull()) {
        client.connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "Too many chests in the world (at most %1)"),
            {QString::number(m_state.blockEntities().limits().containers)}));
        return false;
    }

    // A player's chunk loaders are limited (decision E-377).
    const qint64 loaderLimit = m_state.config().limits.chunkLoadersPerPlayer;
    if (m_state.world().loaders().isLoader(state) && m_state.world().loaders().countOf(client.name) >= loaderLimit) {
        client.connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "You have placed as many chunk loaders as you may (%1)"),
            {QString::number(loaderLimit)}));
        return false;
    }

    if (placedDefinition.machine.isMachine() && m_state.blockEntities().isMachineTableFull()) {
        client.connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "Too many machines in the world (at most %1)"),
            {QString::number(m_state.blockEntities().limits().machines)}));
        return false;
    }

    // Nobody, player or mob, may end up inside what is placed (both halves of a door or bed).
    QList<QcAabb> boxes;
    const QcVec3 corner{static_cast<double>(target.x), static_cast<double>(target.y), static_cast<double>(target.z)};
    const QcBlockPos other = QcBlockRules::otherHalf(m_state.world(), target, state);
    for (const QcAabb &box : content.state(state).collision) {
        boxes.append(box.moved(corner));
        if (placedDefinition.door || placedDefinition.bed) {
            boxes.append(box.moved(corner
                + QcVec3{static_cast<double>(other.x - target.x), static_cast<double>(other.y - target.y),
                static_cast<double>(other.z - target.z)}));
        }
    }

    return !m_state.entities().overlapsLiving(boxes);
}

void QcServerInteraction::applyPlacement(QcServerClient &client, const QcItemDefinition &held, QcBlockId state, QcBlockPos target)
{
    const QcContentRegistry &content = m_state.content();
    const QcBlockDefinition &placedDefinition = content.block(state);
    const QcItemStack placedStack = client.inventory.selectedStack();
    m_parts.blocks.setAndBroadcast(target, state);
    // A cell that refused the block keeps the stack in the hand, contents and all.
    if (m_state.world().blockAt(target) != state) {
        rejectPlacement(client, target);
        return;
    }
    // A backpack takes the contents its item carries (decision E-832).
    if (placedStack.hasContents()) {
        m_parts.blocks.dropStacks(m_state.blockEntities().fillPortable(target, placedStack), target);
    }
    // A nest or hive taken with silk touch gets its honey and bees back (decision E-1283).
    m_parts.animals.bees().harvest().placed(target, placedStack);
    // A chest or furnace placed from a named item keeps the name (decision E-873).
    if (!placedStack.name().isEmpty()) {
        m_state.blockEntities().setName(target, placedStack.name());
    }
    if (placedDefinition.door) {
        m_parts.blocks.setAndBroadcast(target.offset(0, 1, 0), content.withProperty(state, u"half"_s, u"top"_s));
    }
    if (placedDefinition.bed) {
        m_parts.blocks.setAndBroadcast(QcBlockRules::otherHalf(m_state.world(), target, state), content.withProperty(state, u"part"_s, u"head"_s));
    }

    // Setting the block made its chest, machine or sapling timer (QcServerBlocks::setQuietly); a chunk
    // loader belongs to the player who placed it.
    m_state.world().loaders().setOwner(target, client.name);
    m_parts.sounds.playBlock(placedDefinition, QcBlockSoundAction::Place, target);
    m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::BlockPlaced, .block = placedDefinition.name});
    // A placed sign asks for its text (decision E-766).
    QcServerSigns(m_state).openEditor(client, target);
    // A golem's head on its body brings it to life (decision E-471).
    m_parts.golems.build(target);
    // Three charred skulls on a T of soul blocks summon the charred hydra (decision E-1125).
    QcHydraSummoning(m_state, m_parts.blocks).summon(target);
    // A fish bucket lets its fish out into the water it pours, kept with the world (decision E-501).
    QcServerAnimals::release(m_state, held, QcServerAnimals::releasePoint(target));

    const bool pours = !held.emptiesTo.isEmpty() && content.itemId(held.emptiesTo);
    if (pours) {
        m_parts.sounds.play(QString::fromLatin1(QcSoundKeys::bucketEmpty), {target.x + 0.5, target.y + 0.5, target.z + 0.5});
    }
    // In creative mode the held stack (a full bucket too) stays as it is (decision E-282).
    if (pours && !client.rules().infiniteItems) {
        // A poured bucket stays in the hand, empty.
        m_parts.inventory.exchangeHeld(client, held.emptiesTo);
    } else if (!client.rules().infiniteItems) {
        client.inventory.removeFromSlot(client.inventory.selectedHotbarSlot(), 1);
    }
    m_parts.inventory.send(client);
}

void QcServerInteraction::rejectPlacement(QcServerClient &client, QcBlockPos target)
{
    for (const QcBlockPos pos : {target, target.offset(0, 1, 0)}) {
        if (const std::optional<QcBlockId> block = m_state.world().blockAt(pos)) {
            client.connection->send(QcMsg::BlockUpdate{pos, *block});
        }
    }
    m_parts.inventory.send(client);
}

bool QcServerInteraction::scoopLiquid(QcServerClient &client, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !m_state.content().isValidBlock(*block) || !QcLineOfSight::isWithinReach(client, pos)) {
        return false;
    }

    // A liquid's source, or a block a bucket takes whole (powder snow, decision E-1505).
    const QcBlockDefinition &definition = m_state.content().block(*block);
    const bool liquid = definition.liquid && QcLiquidFlow::isSource(m_state.content(), *block);
    const QString &bucket = liquid ? definition.flow.bucket : definition.sinking.bucket;
    if ((!liquid && definition.liquid) || bucket.isEmpty() || !m_state.content().itemId(bucket)) {
        return false;
    }

    m_parts.blocks.setAndBroadcast(pos, qcAirBlockId);
    m_parts.sounds.play(QString::fromLatin1(QcSoundKeys::bucketFill), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
    m_parts.inventory.exchangeHeld(client, bucket);
    m_parts.inventory.send(client);
    return true;
}

bool QcServerInteraction::fillBottle(QcServerClient &client, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block || !m_state.content().isValidBlock(*block) || !QcLineOfSight::isWithinReach(client, pos)) {
        return false;
    }

    const QcBlockDefinition &definition = m_state.content().block(*block);
    if (!definition.liquid || definition.flow.bottle.isEmpty() || !m_state.content().itemId(definition.flow.bottle)) {
        return false;
    }

    m_parts.sounds.play(QString::fromLatin1(QcSoundKeys::bucketFill), {pos.x + 0.5, pos.y + 0.5, pos.z + 0.5});
    m_parts.inventory.exchangeHeld(client, definition.flow.bottle);
    m_parts.inventory.send(client);
    return true;
}

bool QcServerInteraction::takeLiquid(QcServerClient &client, QcBlockPos target, const QcItemDefinition &held)
{
    if (held.bottles ? fillBottle(client, target) : scoopLiquid(client, target)) {
        return true;
    }
    if (const std::optional<QcBlockId> block = m_state.world().blockAt(target)) {
        client.connection->send(QcMsg::BlockUpdate{target, *block});
    }
    m_parts.inventory.send(client);
    return false;
}

void QcServerInteraction::noteUse(QcServerClient &client, const QcItemDefinition *held, std::optional<QcBlockId> clicked)
{
    if (held && clicked) {
        const QcAdvancementEvent event{.trigger = QcAdvancementTrigger::ItemUsedOnBlock, .item = held->name, .block = m_state.content().block(*clicked).name};
        m_state.advancements().trigger(client, event);
    }
}

QcServerInteraction::UseOnEntity QcServerInteraction::useOnEntity(const QcServerClient &client, quint32 entityId) const
{
    const QcCreature *mob = m_state.entities().creatures().find(entityId);
    const QcItemDefinition *held = m_state.heldItem(client);
    if (!mob || !held || !m_state.content().mobs().contains(mob->type)) {
        return {};
    }
    return {held->name, m_state.content().mobs()[mob->type].name};
}

void QcServerInteraction::noteUse(QcServerClient &client, const UseOnEntity &use)
{
    if (!use.item.isEmpty()) {
        m_state.advancements().trigger(client, {.trigger = QcAdvancementTrigger::ItemUsedOnEntity, .item = use.item, .entity = use.entity});
    }
}

void QcServerInteraction::useEntity(QcServerClient &client, quint32 entityId)
{
    client.swung = true;
    // Tameable creatures first: taming, healing, collars and sitting (decision E-480).
    if (m_parts.animals.tend(client, entityId)) {
        return;
    }
    const UseOnEntity use = useOnEntity(client, entityId);
    // A creature that barters takes its currency from the hand (decision E-1081). The currency is
    // never used otherwise on it, even when it refuses now.
    if (const QcServerBarter::Giving giving = m_parts.animals.barter().give(client, entityId); giving != QcServerBarter::Giving::NotTheCurrency) {
        if (giving == QcServerBarter::Giving::Given) {
            noteUse(client, use);
        }
        return;
    }
    // A cow takes the bucket before anything else is done with it (decision E-500).
    if (m_parts.animals.milk(client, entityId)) {
        noteUse(client, use);
        return;
    }
    // Food the animal eats is never eaten by the player instead, even when the animal refuses it now.
    if (const QcServerAnimals::Feeding feeding = m_parts.animals.feed(client, entityId); feeding != QcServerAnimals::Feeding::NotItsFood) {
        if (feeding == QcServerAnimals::Feeding::Fed) {
            noteUse(client, use);
        }
        return;
    }

    const QcCreature *mob = m_state.entities().creatures().find(entityId);
    const QcItemDefinition *held = m_state.heldItem(client);
    if (mob && held && m_parts.golems.repair(client, entityId, held)) {
        noteUse(client, use);
        return;
    }
    if (!mob || !held) {
        return;
    }

    const QcMobDefinition &definition = m_state.content().mobs()[mob->type];
    const QcVec3 eye = client.motion.position + QcVec3{0.0, QcPhysics::playerEyeHeight, 0.0};
    const QcVec3 centre = mob->motion.position + QcVec3{0.0, definition.height * 0.5, 0.0};
    if (definition.catchWith != held->name || !m_state.content().itemId(definition.catchItem)
        || (centre - eye).length() > QcServerCombat::attackReach + definition.width + 1.0
        || !QcLineOfSight::canSee(m_state.world(), client, QcServerAnimals::shownBox(definition, *mob))) {
        // Food and armour aimed at a creature that does not take them are eaten or put on.
        m_parts.health.consume(client);
        return;
    }

    noteUse(client, use);
    m_state.entities().creatures().remove(entityId);
    m_parts.sounds.play(definition.catchSound, centre);
    m_parts.inventory.exchangeHeld(client, definition.catchItem);
    m_parts.inventory.send(client);
}

void QcServerInteraction::swingWhileMining()
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing && client->mining.pos
            && (m_state.clock().tick() - client->mining.startTick) % QcSwingSpeed::of(client->effects.all()).ticks() == 0) {
            client->swung = true;
        }
    }
}
