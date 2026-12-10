// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/world/QcWorldInfo.h"

#include <QString>
#include <QVariantMap>

#include <optional>

// The setup of a new world as QML, the benchmark and the scenery flight hand it over (a map of
// options, decisions E-917, E-922, E-1335): read into the generator, its version and the game mode,
// and an unsaved world made from it (QcGameController::startSingleplayer, QcSceneryFlight).
namespace QcNewWorldSetup {

// The "generatorVersion" of `setup` (decision E-922): a whole number the game has; none for
// anything else. Without the key the current version.
[[nodiscard]] std::optional<int> generatorVersionOf(const QVariantMap &setup);
// The generator of the "worldType" of `setup` (WorldLibrary.WorldType); none, with a warning, for
// a value that is no world type. Without the key a terrain world.
[[nodiscard]] std::optional<QString> generatorOf(const QVariantMap &setup);
// The game mode of the "gameMode" of `setup` (GameMode.Mode); none, with a warning, for a value
// that is no game mode. Without the key survival.
[[nodiscard]] std::optional<QcGameMode> gameModeOf(const QVariantMap &setup);
// An unsaved world named `worldName` ("New World" when empty) with the seed of `seedText`, made
// from `setup`: "generator" (the generator type, QcWorldGenerators; terrain without it), its
// "options", "gameMode" of the player ("survival", "creative"), "startDimension" (decision E-1110),
// "generatorVersion" (the current one without it) and "dimensionVersions" (dimension name ->
// version, decision E-1335).
[[nodiscard]] QcWorldInfo unsavedWorld(const QString &worldName, const QString &seedText, const QVariantMap &setup);

} // namespace QcNewWorldSetup
