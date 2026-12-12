// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcAdvancementDefinition.h"

#include <QString>

/*! \brief A game event as the server's gameplay reports it to the adventure guide (decision E-923,
    QcServerAdvancements::trigger): the kind of event and the content names it involves (empty where
    the event has none).

    Inventory and location criteria are checked by the guide itself. */
struct QcAdvancementEvent
{
    /*! The kind of event. */
    QcAdvancementTrigger trigger = QcAdvancementTrigger::Impossible;
    /*! The item crafted, smelted, used, bought, enchanted or bartered. */
    QString item = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The block broken, placed or used an item on. */
    QString block = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The creature kind (mob name). */
    QString entity = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! "minecart" or "boat". */
    QString vehicle = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The status effect received. */
    QString effect = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The dimension arrived in (decision E-1161). */
    QString dimension = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The projectile that killed the creature (decision E-1162); empty for any other blow. */
    QString projectile = {}; // NOLINT(readability-redundant-member-init): designated initializers may leave it out
    /*! The experience level reached, or the level of the beacon (decision E-1144). */
    int level = 0;
    /*! The distance across (blocks, height left out) from the player to the creature killed
        (decision E-1477). */
    double distance = 0.0;
};
