// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"
#include "common/protocol/QcMessages.h"

class QcBlockScreens;
class QcServerInventory;
class QcServerSounds;
struct QcServerClient;
class QcServerState;

/*! \brief The grindstone's screen in the server (decision E-1244), as in the reference game:
    using a grindstone opens it; the player puts an item or two into its top and bottom slots
    (machineInputSlot and machineFuelSlot) and takes the output (QcGrindstone::output).

    Taking it puts the output into the top slot and empties the bottom one; the enchantments that
    went give their experience as orbs at the grindstone (QcGrindstone::experienceDrop). It costs
    nothing and the grindstone never wears. The screen closes when the grindstone is gone, out
    of reach, the player died or became a spectator; the slots then go back. */
class QcServerGrindstone
{
public:
    QcServerGrindstone(QcServerState &state, QcServerSounds &sounds, QcServerInventory &inventory, QcBlockScreens &screens);
    /*! The closer registered with QcBlockScreens refers to this object. */
    QcServerGrindstone(const QcServerGrindstone &) = delete;
    QcServerGrindstone &operator=(const QcServerGrindstone &) = delete;
    ~QcServerGrindstone() = default;

    /*! Opens the screen of the grindstone at \a pos for \a client. Returns \c false when it is no
        grindstone. Any other screen closes; the same grindstone again keeps its slots. */
    bool open(QcServerClient &client, QcBlockPos pos);
    /*! Takes the output for \a client when it is still the output of \a request the client saw. */
    void grind(QcServerClient &client, const QcMsg::GrindItem &request);
    /*! Gives the slots back to \a client and forgets the screen; \a notify tells the client (the
        server closed it). */
    void close(QcServerClient &client, bool notify);
    /*! Once per tick: closes the screens that may not stay open. */
    void update();

    /*! Returns the state message for the grindstone \a client has open in \a state;
        QcServerInventory::send sends it with every inventory state while it is open. */
    [[nodiscard]] static QcMsg::GrindstoneState stateOf(const QcServerState &state, const QcServerClient &client);

private:
    // Whether the player's grindstone still stands within reach and the player lives and acts.
    bool canStayOpen(const QcServerClient &client) const;
    // Whether the block at `pos` is a grindstone.
    static bool isGrindstone(const QcServerState &state, QcBlockPos pos);

    QcServerState &m_state;
    QcServerSounds &m_sounds;
    QcServerInventory &m_inventory;
    QcBlockScreens &m_screens;
};
