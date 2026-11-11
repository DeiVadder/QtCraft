// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "common/world/QcWorldLabel.h"
#include "worldgen/structures/QcStructurePlacement.h"

#include <optional>

/*! \brief The station a demonstration world's end builds round the arrival platform (decision
    E-1203): the structure \c {end_arrival}, a deck of end stone at the height of the platform with
    an open exit portal and labels, its middle left free for the platform the portal link builds.
    Without the structure in the content there is none. */
class QcEndStation
{
public:
    /*! The structure of the station. */
    static constexpr auto structure = "qtcraft:end_arrival";

    /*! Places the station of \a content round the arrival point \a arrival (the travellers' feet
        above the middle of the platform); the warnings name a missing structure. */
    QcEndStation(const QcContentRegistry &content, QcBlockPos arrival);

    /*! Writes its cells in \a chunk. */
    void build(QcChunk &chunk) const;
    /*! Returns its labels in the chunk \a pos. */
    [[nodiscard]] QList<QcWorldLabel> labelsIn(QcChunkPos pos) const;
    /*! Returns where it stands; none without the structure. */
    [[nodiscard]] const std::optional<QcStructurePlacement> &placement() const { return m_placement; }
    /*! Returns what could not be resolved. */
    [[nodiscard]] const QStringList &warnings() const { return m_warnings; }

private:
    std::optional<QcStructurePlacement> m_placement;
    QStringList m_warnings;
};
