// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/generators/QcBiomeMap.h"

#include <optional>

class QcContentRegistry;
class QcEndGenerator;

/*! \brief The map of the end for the map preview of a new world (decision E-1185): a view from
    above on the islands, each cell of an island in the colour of its biome with the relief of its
    top, the void between them empty.

    The cells of islands are QcBiomeMap cells of land at the height of their top, with the index of
    their biome in the content; the others are of QcBiomeMap::Water::Void without biome. */
namespace QcEndMap {

/*! The height the painter takes as the base of the relief: the top of the main island's coast. */
inline constexpr int reliefBase = 56;

/*! Returns the map of \a area with the rock of each cell's north-west column as \a generator
    builds it, its biome as the index in \a content; none when \a cancelled said so first. */
[[nodiscard]] std::optional<QcBiomeMap> sample(const QcEndGenerator &generator, const QcContentRegistry &content, QcBiomeMap::Area area,
                                               const QcBiomeMap::Cancelled &cancelled = {});

} // namespace QcEndMap
