// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/session/QcNewWorldSetup.h"

#include "app/controllers/QcWorldLibraryController.h"
#include "app/debug/QcAppLogging.h"
#include "worlds/QcWorldLibrary.h"

#include <QCoreApplication>
#include <QMetaEnum>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The value of `key` in a new world's setup as a whole number, `missing` without the key; none for
// anything else (a text, a fraction). QML may hand a whole number over as a double.
std::optional<int> wholeNumberOf(const QVariantMap &setup, const QString &key, int missing)
{
    const QVariant given = setup.value(key, missing);
    const bool integer = given.typeId() == QMetaType::Int || given.typeId() == QMetaType::LongLong;
    const bool wholeDouble = given.typeId() == QMetaType::Double && given.toDouble() == std::trunc(given.toDouble());
    return integer || wholeDouble ? std::optional<int>(given.toInt()) : std::nullopt;
}

} // namespace

namespace QcNewWorldSetup {

std::optional<int> generatorVersionOf(const QVariantMap &setup)
{
    const std::optional<int> version = wholeNumberOf(setup, u"generatorVersion"_s, QcGeneratorVersion::current);
    return version && QcGeneratorVersion::isKnown(*version) ? version : std::nullopt;
}

std::optional<QString> generatorOf(const QVariantMap &setup)
{
    using WorldType = QcWorldLibraryController::WorldType;
    const std::optional<int> value = wholeNumberOf(setup, u"worldType"_s, static_cast<int>(WorldType::Terrain));
    if (!value || !QMetaEnum::fromType<WorldType>().valueToKey(*value)) {
        qCWarning(lcGame) << "createWorld: refused the world type" << setup.value(u"worldType"_s) << "(a WorldLibrary.WorldType is needed)";
        return std::nullopt;
    }
    return QString(QcWorldLibraryController::generatorOf(static_cast<WorldType>(*value)));
}

std::optional<QcGameMode> gameModeOf(const QVariantMap &setup)
{
    const std::optional<int> value = wholeNumberOf(setup, u"gameMode"_s, static_cast<int>(QcGameMode::Survival));
    const std::optional<QcGameMode> mode = value && *value >= 0 && *value < QcGameModes::count
                                               ? QcGameModes::fromValue(static_cast<quint8>(*value))
                                               : std::nullopt;
    if (!mode) {
        qCWarning(lcGame) << "createWorld: refused the game mode" << setup.value(u"gameMode"_s) << "(a GameMode.Mode is needed)";
    }
    return mode;
}

QcWorldInfo unsavedWorld(const QString &worldName, const QString &seedText, const QVariantMap &setup)
{
    QcWorldInfo world;
    world.name = worldName.trimmed().isEmpty() ? QCoreApplication::translate("QcGameController", "New World") : worldName.trimmed();
    world.seed = QcWorldLibrary::seedFromText(seedText);
    world.generator = setup.value(u"generator"_s, u"terrain"_s).toString();
    world.generatorOptions = setup.value(u"options"_s).toString().trimmed();
    world.defaultGameMode = QcGameModes::parse(setup.value(u"gameMode"_s).toString()).value_or(QcGameMode::Survival);
    world.startDimension = setup.value(u"startDimension"_s).toString();
    // A camera flight names the frozen version of its world (decisions E-1295, E-1335), for
    // another dimension than the overworld in "dimensionVersions".
    world.generatorVersion = generatorVersionOf(setup).value_or(QcGeneratorVersion::current);
    const QVariantMap dimensions = setup.value(u"dimensionVersions"_s).toMap();
    for (auto it = dimensions.cbegin(); it != dimensions.cend(); ++it) {
        world.dimensionGeneratorVersions.insert(it.key(), it.value().toInt());
    }
    return world;
}

} // namespace QcNewWorldSetup
