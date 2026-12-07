// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/core/QcServerClient.h"
#include "server/gameplay/QcServerInventory.h"

/*! \brief How the workstation screens (QcServerWorkstations) close: each keeps its open state in
    a member of QcPlayerScreen, named by \c member, and gives its slots back on closing. */
namespace QcWorkstationScreen {

/*! Ends the screen \a member of \a client, if open: its slots go back to the player
    (QcServerInventory::returnScreenInputs of \a inventory); a client still connected is sent
    \c CloseMessage when \a notify is set, then its inventory. */
template<auto member, typename CloseMessage>
void close(QcServerInventory &inventory, QcServerClient &client, bool notify)
{
    if (!(client.screen.*member)) {
        return;
    }
    inventory.returnScreenInputs(client);
    (client.screen.*member).reset();
    if (client.state == QcServerClient::State::Closed) {
        return;
    }
    if (notify) {
        client.connection->send(CloseMessage{});
    }
    inventory.send(client);
}

/*! Closes the screen \a member of every playing client of \a clients for whom \a canStayOpen
    (called with the client) is false, by \a close (called with the client and \c true), in the
    order of \a clients. */
template<auto member>
void closeUnreachable(const auto &clients, const auto &canStayOpen, const auto &close)
{
    for (const auto &client : clients) {
        if (client->state == QcServerClient::State::Playing && client->screen.*member && !canStayOpen(*client)) {
            close(*client, true);
        }
    }
}

} // namespace QcWorkstationScreen
