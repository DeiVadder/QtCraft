// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcGeneratorVersion.h"
#include "worldgen/vegetation/QcTreeShape.h"

#include <optional>

class QcChunk;

/*! \brief Bee nests on trees (decision E-1282), as the role model's beehive decorator: a nest
    hangs on the trunk just below the lowest leaves, on its south, east or west side, facing
    south, where the tree leaves the cell and the one in front of it free. The world generator
    hangs them on the trees of the biomes that ask for them (QcBiomeDefinition::beeNests), growing
    saplings next to flowers on theirs (QcPlantManager). */
namespace QcTreeNests {

/*! The chance that a tree grown from a sapling with a flower near it gets a nest (the role
    model's \c {bees_005} trees). */
inline constexpr double saplingChance = 0.05;

/*! The first world generator version whose trees get nests (decision E-922). */
inline constexpr int firstVersion = QcGeneratorVersion::deepWorld;

/*! Returns whether the tree of the feature with \a featureSeed on \a base gets its nest, with the
    biome's \a chance; the roll is the tree's own, apart from the rolls of its shape. */
[[nodiscard]] bool chosen(double chance, quint64 featureSeed, QcBlockPos base);

/*! Returns the cell of the nest of the tree with \a params that QcTreeShape::build() builds on
    \a base with \a random and \a seed; none for a tree without a nest block
    (QcTreeShape::Params::nest) or without a free side. */
[[nodiscard]] std::optional<QcBlockPos> spot(const QcTreeShape::Params &params, QcBlockPos base, double random, quint64 seed);

/*! Hangs the nest of the tree with \a params, \a base, \a random and \a seed (spot()) into
    \a chunk when its cell lies in the chunk and is air; returns whether it did. */
bool placeInChunk(QcChunk &chunk, const QcTreeShape::Params &params, QcBlockPos base, double random, quint64 seed);

} // namespace QcTreeNests
