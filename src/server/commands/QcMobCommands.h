// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "server/commands/QcCommandRegistry.h"

struct QcCreature;
struct QcServerClient;
class QcServerState;

/*! \brief /mob (decision E-510), for operators: changes a creature the player names by \c {nearest}
    (the nearest within targetRange), \c {looking} (the one in the player's view) or its entity id.

    `noai <on|off>` takes its mind away or gives it back (QcCreature::noAi); a creature without a
    mind is kept with the world (QcMobManager::keep) so it stays as it was left, and stays kept
    when its mind comes back. A creature's kind (\c {shade_dragon}) names the nearest one of it
    at any distance. `kill` kills it with a blow of the player, without loot; a shade dragon dies
    as in its fight (decision E-1262). */
class QcMobCommands
{
public:
    /*! How far \c {nearest} and \c {looking} reach (metres). */
    static constexpr double targetRange = 16.0;

    explicit QcMobCommands(QcServerState &state);

    /*! Adds the commands of this group (see the class) to \a registry. */
    void addTo(QcCommandRegistry &registry);
    /*! Takes the mind of \a mob in \a state away (\a noAi true) or gives it back; one without a
        mind is kept with the world. */
    static void setNoAi(QcServerState &state, QcCreature &mob, bool noAi);

private:
    void mob(const QcCommandContext &context);
    void kill(const QcCommandContext &context, const QcCreature &creature);
    QcCreature *target(const QcServerClient &client, const QString &word) const;
    QcCreature *inView(const QcServerClient &client) const;

    QcServerState &m_state;
};
