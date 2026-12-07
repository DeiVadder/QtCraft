// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcBlockScreens.h"

#include "common/inventory/QcPortableContainers.h"
#include "common/physics/QcPhysics.h"
#include "common/protocol/QcChatText.h"
#include "server/blocks/QcServerBlocks.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/machines/QcContainerLids.h"

using namespace Qt::StringLiterals;

namespace {

// Whether `block` is a container that counts its viewers.
bool countsViewers(const QcServerState &state, QcBlockId block)
{
    return state.content().isValidBlock(block) && state.content().block(block).signal.kind == QcSignalKind::Viewers;
}

// Whether the viewers of `block` change its state: their count or its lid (decision E-1221).
bool isWatched(const QcServerState &state, QcBlockId block)
{
    return countsViewers(state, block) || QcContainerLids::hasLid(state.content(), block);
}

} // namespace

QcBlockScreens::QcBlockScreens(QcServerState &state, QcServerBlocks &blocks, QcServerSounds &sounds)
    : m_state(state)
    , m_blocks(blocks)
    , m_containerSounds(state, sounds)
{
}

QcBlockScreens::Viewers &QcBlockScreens::here() const
{
    return m_perDimension.of(m_state.current());
}

QcBlockEntities::Machine *QcBlockScreens::openMachineOf(const QcServerClient &client)
{
    if (!client.screen.open) {
        return nullptr;
    }

    const std::optional<QcBlockId> block = m_state.world().blockAt(*client.screen.open);
    return block && m_state.machineRules().machineOf(*block) ? m_state.blockEntities().machine(*client.screen.open) : nullptr;
}

std::optional<QcBlockScreens::OpenContainer> QcBlockScreens::openContainerOf(QcServerClient &client)
{
    if (client.screen.held) {
        return heldContainerOf(client);
    }
    if (client.screen.cart != 0) {
        QcMinecart *cart = m_state.entities().minecarts().find(client.screen.cart);
        if (!cart || cart->stacks.isEmpty()) {
            return std::nullopt;
        }
        return OpenContainer{&cart->stacks, {}, cart->id};
    }
    if (!client.screen.open) {
        return std::nullopt;
    }

    const std::optional<QcBlockId> block = m_state.world().blockAt(*client.screen.open);
    if (block && m_state.blockEntities().isPersonal(*block)) {
        return OpenContainer{&client.personalStorage, *client.screen.open, 0, false, QcMsg::OpenMachine::noHeldSlot, true};
    }
    QcBlockEntities::Container *container = block && m_state.blockEntities().containerSlots(*block) > 0
                                                ? m_state.blockEntities().container(*client.screen.open)
                                                : nullptr;
    if (!container) {
        return std::nullopt;
    }
    // A container exists only for a block that is there.
    const bool portable = m_state.blockEntities().isPortable(block.value_or(qcAirBlockId));
    return OpenContainer{&container->stacks, container->pos, 0, portable, QcMsg::OpenMachine::noHeldSlot};
}

std::optional<QcBlockScreens::OpenContainer> QcBlockScreens::heldContainerOf(QcServerClient &client)
{
    // The item in the locked slot is the truth; the working copy follows it.
    if (!client.screen.held) {
        return std::nullopt;
    }
    QcServerClient::HeldContainer &held = *client.screen.held;
    const QcItemStack &stack = client.inventory.slot(held.slot);
    const QcContentRegistry &content = m_state.content();
    const std::optional<QcBlockId> block =
        QcPortableContainers::isPortable(content, stack.item) ? content.blockId(content.item(stack.item).placesBlock) : std::nullopt;
    const int slotCount = block ? content.block(*block).containerSlots : 0;
    if (stack.isEmpty() || slotCount <= 0) {
        return std::nullopt;
    }
    held.stacks = QcPortableContainers::slotsOf(content, stack, slotCount);
    return OpenContainer{&held.stacks, {}, 0, true, held.slot};
}

std::optional<QList<QcItemStack>> QcBlockScreens::openHeld(QcServerClient &client)
{
    const int slot = client.inventory.selectedHotbarSlot();
    const QcItemStack stack = client.inventory.slot(slot);
    // A shell box opens only where it stands (decision E-1215).
    if (client.dead || !QcPortableContainers::isPortable(m_state.content(), stack.item) || !m_state.content().item(stack.item).opensFromHand) {
        return std::nullopt;
    }

    closeOtherScreens(client);
    client.screen.open.reset();
    client.screen.cart = 0;
    client.screen.held = QcServerClient::HeldContainer{slot, {}};
    const std::optional<OpenContainer> container = heldContainerOf(client);
    if (!container) {
        client.screen.held.reset();
        return std::nullopt;
    }

    // The item keeps only what its slots show; the rest goes back to the player.
    QList<QcItemStack> leftOver = QcPortableContainers::leftOver(m_state.content(), stack, static_cast<int>(container->stacks->size()));
    if (!leftOver.isEmpty()) {
        const std::optional<QcItemStack> trimmed = stack.tryWithContents(*container->stacks);
        if (!trimmed) {
            qCWarning(lcServer) << "A held backpack whose contents cannot be trimmed to its slots stays closed, slot" << slot;
            client.screen.held.reset();
            return std::nullopt;
        }
        client.inventory.setSlot(slot, *trimmed);
    }

    client.screen.sent.reset();
    QcMsg::OpenMachine open;
    open.heldSlot = slot;
    client.connection->send(open);
    send(client, true);
    return leftOver;
}

bool QcBlockScreens::hasScreen(const QcServerClient &client)
{
    return client.screen.open || client.screen.cart != 0 || client.screen.held;
}

void QcBlockScreens::openCart(QcServerClient &client, const QcMinecart &cart)
{
    if (cart.stacks.isEmpty()) {
        return;
    }
    closeOtherScreens(client);
    client.screen.open.reset();
    client.screen.held.reset();
    client.screen.cart = cart.id;
    client.screen.sent.reset();
    client.connection->send(QcMsg::OpenMachine{QcPhysics::blockContaining(cart.motion.position), {}, cart.id});
    send(client, true);
}

void QcBlockScreens::containerChanged(QcServerClient &client, const OpenContainer &container, bool changed)
{
    // A held backpack has no place in the world, a personal container's slots are the player's.
    if (container.heldSlot >= 0 || container.personal) {
        send(client, true);
        return;
    }
    if (container.cart == 0) {
        sendToViewers(container.pos);
        if (changed) {
            m_state.noteContents(container.pos);
        }
        return;
    }

    sendToCartViewers(container.cart);
    const QcMinecart *cart = m_state.entities().minecarts().find(container.cart);
    if (changed && cart) {
        // A comparator reading the detector rail under the cart (decision E-385).
        m_state.noteContents(QcPhysics::blockContaining(cart->motion.position));
    }
}

void QcBlockScreens::sendToCartViewers(quint32 cart)
{
    for (const auto &other : m_state.clients()) {
        if (other->screen.cart == cart) {
            send(*other, true);
        }
    }
}

void QcBlockScreens::open(QcServerClient &client, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = m_state.world().blockAt(pos);
    if (!block) {
        return;
    }
    QcBlockEntities &entities = m_state.blockEntities();
    if (entities.isPersonal(*block)) {
        // The slots are the player's own, kept with him in every dimension; the block holds nothing.
        show(client, QcMsg::OpenMachine{.pos = pos, .category = {}, .name = {}});
        return;
    }
    if (entities.containerSlots(*block) > 0) {
        // The block's container exists unless the table was full when it was placed.
        if (!entities.ensure(pos, *block)) {
            client.connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "Too many chests in the world (at most %1)"),
                {QString::number(entities.limits().containers)}));
            return;
        }

        show(client, QcMsg::OpenMachine{.pos = pos, .category = {}, .name = entities.nameAt(pos)});
        return;
    }

    const QcMachineDefinition *definition = m_state.machineRules().machineOf(*block);
    if (!definition) {
        return;
    }

    if (!entities.ensure(pos, *block)) {
        client.connection->send(QcChatText::message(QT_TRANSLATE_NOOP("QcServerMessages", "Too many machines in the world (at most %1)"),
            {QString::number(entities.limits().machines)}));
        return;
    }

    show(client, QcMsg::OpenMachine{.pos = pos, .category = definition->category, .name = entities.nameAt(pos)});
}

void QcBlockScreens::show(QcServerClient &client, const QcMsg::OpenMachine &open)
{
    closeOtherScreens(client);
    client.screen.held.reset();
    client.screen.cart = 0;
    client.screen.open = open.pos;
    client.screen.sent.reset();
    client.connection->send(open);
    send(client, true);
}

void QcBlockScreens::setWorkstationCloser(QcWorkstation kind, std::function<void(QcServerClient &)> closer)
{
    m_workstationClosers.at(static_cast<std::size_t>(kind)) = std::move(closer);
}

void QcBlockScreens::closeOtherScreens(QcServerClient &client)
{
    closeWorkstationsExcept(client);
    endTrade(client);
}

void QcBlockScreens::closeWorkstationsExcept(QcServerClient &client, std::optional<QcWorkstation> keep)
{
    // Each closer gives the slots of its screen back and does nothing when it is not open.
    std::size_t kind = 0;
    for (const std::function<void(QcServerClient &)> &closer : m_workstationClosers) {
        const bool kept = keep && static_cast<std::size_t>(*keep) == kind;
        if (!kept && closer) {
            closer(client);
        }
        ++kind;
    }
}

void QcBlockScreens::endTrade(QcServerClient &client)
{
    if (client.screen.trading == 0) {
        return;
    }

    // QcServerTrading::update releases the villager, whose trader no longer trades with it.
    client.screen.trading = 0;
    client.screen.sentTrade.reset();
    client.connection->send(QcMsg::CloseTrade{});
}

void QcBlockScreens::closeAll(QcServerClient &client)
{
    closeOtherScreens(client);
    close(client, true);
    client.screen.sign.reset();
}

void QcBlockScreens::close(QcServerClient &client, bool notify)
{
    if (!hasScreen(client)) {
        return;
    }

    client.screen.open.reset();
    client.screen.cart = 0;
    client.screen.held.reset();
    client.screen.sent.reset();

    if (notify) {
        client.connection->send(QcMsg::CloseMachine{});
    }
}

void QcBlockScreens::send(QcServerClient &client, bool force)
{
    if (const std::optional<OpenContainer> container = openContainerOf(client)) {
        sendContainer(client, *container, force);
        return;
    }

    const QcBlockEntities::Machine *machine = openMachineOf(client);
    if (!machine) {
        return;
    }

    QcMsg::MachineState state;
    state.pos = machine->pos;
    state.stacks = machine->stacks;
    state.burn = static_cast<float>(m_state.machineRules().burnFraction(*machine));
    state.progress = static_cast<float>(m_state.machineRules().progressFraction(*machine, m_state.world().blockAt(machine->pos).value_or(qcAirBlockId)));

    // Bars move in steps of one percent; smaller changes are not worth a message.
    const auto percent = [](float value) { return qRound(value * 100.0f); };
    const std::optional<QcMsg::MachineState> &sent = client.screen.sent;
    if (!force && sent && sent->stacks == state.stacks && percent(sent->burn) == percent(state.burn)
        && percent(sent->progress) == percent(state.progress)) {
        return;
    }

    client.screen.sent = state;
    client.connection->send(state);
}

void QcBlockScreens::sendContainer(QcServerClient &client, const OpenContainer &container, bool force)
{
    QcMsg::MachineState state;
    // The client knows a cart's screen by its entity.
    state.pos = container.pos;
    state.entity = container.cart;
    state.stacks = *container.stacks;

    if (force || !client.screen.sent || client.screen.sent->stacks != state.stacks) {
        client.screen.sent = state;
        client.connection->send(state);
    }
}

void QcBlockScreens::sendToViewers(QcBlockPos pos)
{
    for (const auto &other : m_state.clients()) {
        if (other->screen.cart == 0 && other->screen.open == pos) {
            send(*other, true);
        }
    }
}

void QcBlockScreens::update()
{
    for (const auto &client : m_state.clients()) {
        if (client->state != QcServerClient::State::Playing || !hasScreen(*client)) {
            continue;
        }

        // The screen closes when the machine or cart is gone, its chunk unloaded or the player walked away.
        if (client->dead || (!openMachineOf(*client) && !openContainerOf(*client)) || !canReach(*client)) {
            close(*client, true);
        } else {
            send(*client);
        }
    }
    updateViewers();
    m_containerSounds.update();
}

void QcBlockScreens::updateViewers()
{
    QHash<QcBlockPos, int> viewers;
    for (const auto &client : m_state.clients()) {
        const std::optional<QcBlockPos> open = client->screen.cart == 0 ? client->screen.open : std::nullopt;
        if (!open || client->state != QcServerClient::State::Playing || client->dead) {
            continue;
        }
        if (isWatched(m_state, m_state.world().blockAt(*open).value_or(qcAirBlockId))) {
            ++viewers[*open];
        }
    }

    // Those looked into now and those nobody looks into any more.
    QHash<QcBlockPos, int> changed = here().viewers;
    changed.insert(viewers);
    const QcContentRegistry &content = m_state.content();
    for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
        const std::optional<QcBlockId> block = m_state.world().blockAt(it.key());
        if (!block || !isWatched(m_state, *block)) {
            continue;
        }
        const int count = viewers.value(it.key());
        const QcBlockId lidded = QcContainerLids::withLid(content, *block, count > 0);
        QcBlockId next = lidded;
        if (countsViewers(m_state, next)) {
            next = content.withProperty(next, u"power"_s, QString::number(std::min(count, QcSignalDefinition::maxPower)));
        }
        if (next == *block) {
            continue;
        }
        if (next == lidded) {
            // Only the lid moved: no neighbour, observer or circuit hears of it (decision E-1221).
            m_state.world().setBlock(it.key(), next);
            m_blocks.sendBlock(it.key(), next);
        } else {
            m_blocks.setAndBroadcast(it.key(), next);
        }
    }
    here().viewers = std::move(viewers);
}

void QcBlockScreens::releaseViewers(QcServerState &state, QcChunkPos chunk)
{
    // Personal containers keep no block entity; their lids are found by the chunk's palettes.
    QcContainerLids::closeAll(state.world(), state.content(), chunk);
    const QcBlockEntities::ChunkIndex *index = state.blockEntities().chunkIndex(chunk);
    if (!index) {
        return;
    }
    // A copy: the index may change with the blocks.
    const QList<QcBlockPos> containers = index->containers;
    for (const QcBlockPos &pos : containers) {
        const QcBlockId block = state.world().blockAt(pos).value_or(qcAirBlockId);
        if (countsViewers(state, block) && state.content().property(block, u"power"_s) != u"0"_s) {
            const QcBlockId released = state.content().withProperty(block, u"power"_s, u"0"_s);
            state.world().setBlock(pos, released);
            state.circuits().noteChange(state.world(), pos, block, released);
        }
    }
}

bool QcBlockScreens::canReach(const QcServerClient &client) const
{
    // A held backpack is always at hand.
    if (client.screen.held) {
        return true;
    }
    if (client.screen.cart == 0) {
        return client.screen.open && QcLineOfSight::isWithinReach(client, *client.screen.open);
    }
    const QcMinecart *cart = m_state.entities().minecarts().find(client.screen.cart);
    return cart && QcLineOfSight::isWithinReach(client, QcPhysics::blockContaining(cart->motion.position));
}
