// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/villages/QcTradeDefinitions.h"
#include "server/villages/QcVillager.h"

#include <QDataStream>

#include <optional>

/*! \brief A villager's record as the villager component of its creature's entry (decisions
    E-411, E-414, E-420): its village, home, workstation, profession, level, experience, look,
    the crops it brought in (version 1), then the uses and demand of its offers and its last
    restock (version 2), then when it last slept (version 3, decision E-470), then its offer
    generation (version 4, decision E-1469). */
namespace QcVillagerCodec {

/*! The current version of the villager component. */
inline constexpr quint16 version = 4;

/*! Writes the fields of \a villager of the current version to \a stream. */
void write(QDataStream &stream, const QcVillagerRecord &villager);
/*! Returns the fields of version \a fileVersion (up to the current one) read from \a stream,
    defaults for those it lacks; std::nullopt for damaged data (a stream error, numbers out of
    range, a place outside the world). */
[[nodiscard]] std::optional<QcVillagerRecord> read(QDataStream &stream, quint16 fileVersion);

} // namespace QcVillagerCodec
