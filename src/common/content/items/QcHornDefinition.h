// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

/*! \brief An item that sounds when used (the goat horn, decision E-1506; JSON \c {"horn"}), as
    the role model's goat horn: the use button plays \c {sound} far around the player and the
    horn rests \c {cooldownSeconds} before it sounds again. Only that it is a horn reaches the
    client, which sends its use as QcMsg::ConsumeItem. */
struct QcHornDefinition
{
    /*! The sound (\c {"sound"}); its own range carries it (at most QcSoundDefinition::maxRange). */
    QString sound;
    /*! Seconds before it sounds again (\c {"cooldownSeconds"}, 0 to 60). */
    double cooldownSeconds = 7.0;

    bool operator==(const QcHornDefinition &) const = default;
};
