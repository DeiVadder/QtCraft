// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/machines/QcServerGrindstone.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcGrindstone.h"
#include "server/core/QcServerLogging.h"
#include "server/core/QcServerSounds.h"
#include "server/core/QcServerState.h"
#include "server/gameplay/QcLineOfSight.h"
#include "server/gameplay/QcServerInventory.h"
#include "server/items/QcServerExperience.h"
#include "server/machines/QcBlockScreens.h"

namespace {

// The rasp of the wheel when an item is ground (decision E-1244).
constexpr QLatin1StringView useSound("block.grindstone.use");

} // namespace

QcServerGrindstone::QcServerGrindstone(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcBlockScreens &screens)
    : m_state(state)
    , m_sounds(sounds)
    , m_inventory(inventory)
    , m_screens(screens)
{
    // One screen at a time: a block's, cart's or villager's screen opening closes the grindstone.
    m_screens.setWorkstationCloser(QcWorkstation::Grindstone, [this](QcServerClient &client) { close(client, true); });
}

bool QcServerGrindstone::isGrindstone(const QcServerState &state, QcBlockPos pos)
{
    const std::optional<QcBlockId> block = state.world().blockAt(pos);
    return block && state.content().isValidBlock(*block) && state.content().block(*block).opensGrindstone;
}

bool QcServerGrindstone::open(QcServerClient &client, QcBlockPos pos)
{
    if (!isGrindstone(m_state, pos)) {
        return false;
    }

    const bool same = client.screen.grindstone && client.screen.grindstone->pos == pos;
    m_screens.close(client, true);
    m_screens.endTrade(client);
    m_screens.closeWorkstationsExcept(client, QcWorkstation::Grindstone);
    if (!same) {
        m_inventory.returnScreenInputs(client);
        client.screen.grindstone = QcServerClient::Grindstone{pos, {}};
    }
    client.connection->send(QcMsg::OpenGrindstone{pos});
    m_inventory.send(client);
    return true;
}

void QcServerGrindstone::close(QcServerClient &client, bool notify)
{
    if (!client.screen.grindstone) {
        return;
    }
    m_inventory.returnScreenInputs(client);
    client.screen.grindstone.reset();
    if (client.state == QcServerClient::State::Closed) {
        return;
    }
    if (notify) {
        client.connection->send(QcMsg::CloseGrindstone{});
    }
    m_inventory.send(client);
}

bool QcServerGrindstone::canStayOpen(const QcServerClient &client) const
{
    return client.screen.grindstone && !client.dead && client.rules().interacts && isGrindstone(m_state, client.screen.grindstone->pos)
           && QcLineOfSight::isWithinReach(client, client.screen.grindstone->pos);
}

void QcServerGrindstone::update()
{
    for (const auto &client : m_state.clients()) {
        if (client->state == QcServerClient::State::Playing && client->screen.grindstone && !canStayOpen(*client)) {
            close(*client, true);
        }
    }
}

QcMsg::GrindstoneState QcServerGrindstone::stateOf(const QcServerState &state, const QcServerClient &client)
{
    QcMsg::GrindstoneState message;
    if (!client.screen.grindstone) {
        return message;
    }
    const QcGrindstone::Inputs &inputs = client.screen.grindstone->inputs;
    message.top = inputs[static_cast<std::size_t>(QcGrindstone::Slot::Top)];
    message.bottom = inputs[static_cast<std::size_t>(QcGrindstone::Slot::Bottom)];
    message.output = QcGrindstone::output(state.content(), inputs);
    return message;
}

void QcServerGrindstone::grind(QcServerClient &client, const QcMsg::GrindItem &request)
{
    if (!client.screen.grindstone || !canStayOpen(client)) {
        qCDebug(lcServer) << "Grindstone: grinding by" << client.name << "refused, no grindstone open or in reach";
        close(client, true);
        return;
    }

    // Only the output the client saw counts.
    QcGrindstone::Inputs &inputs = client.screen.grindstone->inputs;
    const QcItemStack output = QcGrindstone::output(m_state.content(), inputs);
    if (output.isEmpty() || !(output == request.output)) {
        qCDebug(lcServer) << "Grindstone: grinding by" << client.name << "refused: output" << !output.isEmpty() << "same output"
                          << (output == request.output);
        m_inventory.send(client);
        return;
    }

    // The output goes into the top slot and the bottom one empties; the enchantments that went
    // give their experience as orbs at the grindstone.
    const int experience = QcGrindstone::experienceOf(m_state.content(), inputs);
    inputs = {output, QcItemStack()};
    const QcBlockPos at = client.screen.grindstone->pos;
    const QcVec3 middle{at.x + 0.5, at.y + 0.5, at.z + 0.5};
    const int points = QcGrindstone::experienceDrop(experience, m_state.random().generateDouble());
    if (points > 0) {
        QcServerExperience::drop(m_state, points, middle);
    }

    m_sounds.play(QString(useSound), middle);
    m_inventory.send(client);
}
