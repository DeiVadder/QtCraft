// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcContentRegistry.h"
#include "common/core/QcResult.h"
#include "common/world/QcGeneratorVersion.h"
#include "worldgen/generators/QcWorldGenerator.h"

#include <QString>
#include <QStringList>

#include <memory>

struct QcDimensionDefinition;

/*! \brief The world types a world can be created with; world.json names the type and its options
    (decisions E-221, E-223).

    Worlds without a type are terrain worlds. */
namespace QcWorldGenerators {

/*! The name of the terrain world type. */
inline constexpr auto terrain = "terrain";
/*! The name of the flat world type (QcFlatGenerator). */
inline constexpr auto flat = "flat";
/*! The name of the void world type (QcVoidGenerator). */
inline constexpr auto empty = "void";
/*! The name of the showcase world type (QcShowcaseGenerator). */
inline constexpr auto showcase = "showcase";

/*! The name of the nether's generator (QcNetherGenerator): a dimension can use it, a world cannot
    be created as it. */
inline constexpr auto nether = "nether";
/*! The name of the end's generator (QcEndGenerator, decision E-1180): a dimension can use it, a
    world cannot be created as it. */
inline constexpr auto end = "end";
/*! The name of the prepared benchmark worlds' type (QcBenchmarkGenerator, decision E-1331): its
    options name the world (QcBenchmarkWorlds); a camera flight's world, not a type of the menu. */
inline constexpr auto benchmark = "benchmark";
/*! The option of a demonstration world's nether and end: it builds the arrival station (decisions
    E-1034, E-1203). */
inline constexpr auto netherStation = "station";

/*! Returns the names of the world types in the order of the menu. */
QStringList types();
/*! Returns whether \a type names a world type. */
bool isKnown(const QString &type);
/*! Returns the generator versions of the type \a type (decisions E-979, E-1033): the types of
    worlds belong to the overworld's series (QcGeneratorVersion::overworld), the generators of the
    nether and of the end bring their own. */
[[nodiscard]] QcGeneratorVersion::Series versionSeries(const QString &type);
/*! The longest options a world can store (world.json). */
inline constexpr qsizetype maxOptionsLength = 4096;

/*! Returns whether \a options suit the world type \a type (an error also for an unknown type),
    with the blocks of \a content: the layer preset of a flat world, the platform of a
    void world (QcVoidGenerator::parseOptions; empty: the defaults), the name of a prepared
    benchmark world (QcBenchmarkWorlds); the other types take no options. The length limit
    applies to the text as given. */
[[nodiscard]] QcStatus checkOptions(const QString &type, const QString &options, const QcContentRegistry &content);
/*! Returns the options a new world of \a type stores for \a options: checked, with the current
    defaults of \a content filled in (the flat preset, the void platform), so that later changes
    of those defaults by mods or updates do not change existing worlds. The flat preset names
    base-game blocks without their namespace (QcWorldTypeParser::shortPreset). */
[[nodiscard]] QcResult<QString> optionsToStore(const QString &type, const QString &options, const QcContentRegistry &content);
/*! Returns a generator of \a type for \a content, \a seed and \a options that generates as world
    generator version \a version does (decision E-922, QcGeneratorVersion; a world passes its
    own, QcWorldInfo::generatorVersion); nullptr for unknown types and versions. Only the terrain
    generator uses \a seed. The showcase always generates with the current code, whatever
    the version. What the generator could not resolve is in its warnings(). */
std::unique_ptr<QcWorldGenerator> create(const QString &type, std::shared_ptr<const QcContentRegistry> content, qint64 seed, const QString &options,
                                         int version);
/*! Returns the generator version a new world stores for \a dimension, which is not the overworld:
    the current one of the series of its generator. */
[[nodiscard]] int versionForNewWorld(const QcDimensionDefinition &dimension);
/*! Returns the generator of \a dimension, which is not the overworld, in a world of \a seed and
    \a content: create() with the dimension's type and options as \a version. The nether of a
    \a demonstration world (a showcase) also builds the arrival of its portal (decision E-1034).
    The server opens dimensions with it and the map preview shows them with it (decision E-1077). */
[[nodiscard]] std::unique_ptr<QcWorldGenerator> createDimension(const QcDimensionDefinition &dimension, std::shared_ptr<const QcContentRegistry> content,
                                                                qint64 seed, int version, bool demonstration = false);

} // namespace QcWorldGenerators
