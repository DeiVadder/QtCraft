// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/gameplay/QcGameMode.h"
#include "common/geometry/QcVec3.h"
#include "server/commands/QcCommandRegistry.h"
#include "server/commands/QcStandCommands.h"

#include <QString>

#include <functional>
#include <optional>

class QcPlayerHealth;
class QcServerGameModes;
class QcServerInventory;
class QcServerBoats;
class QcServerMinecarts;
class QcServerStands;
struct QcMobDefinition;
struct QcServerClient;
struct QcWorldInfo;
class QcServerState;

/*! \brief Commands that bend the rules for operators (decision E-243): items, creatures, health
    and food, armour, stands, minecarts and boats, time, game rules, the game mode and finding
    biomes. */
class QcCheatCommands
{
public:
    /*! How far /locatebiome searches around the player (blocks). */
    static constexpr int biomeSearchRadius = 4096;

    /*! \brief The parts of the server the commands act on, and how to set the time of day (in
        seconds). \qcfields */
    struct Parts
    {
        QcServerInventory &inventory;
        QcPlayerHealth &health;
        QcServerStands &stands;
        QcServerGameModes &gameModes;
        QcServerMinecarts &minecarts;
        QcServerBoats &boats;
        std::function<void(double seconds)> setWorldTime;
    };

    QcCheatCommands(QcServerState &state, Parts parts);

    /*! Adds the commands of this group (see the class) to \a registry. */
    void addTo(QcCommandRegistry &registry);

private:
    void addItemCommands(QcCommandRegistry &registry);
    void addPlayerCommands(QcCommandRegistry &registry);
    void addWorldCommands(QcCommandRegistry &registry);

    void give(const QcCommandContext &context);
    void spawnItem(const QcCommandContext &context);
    void summon(const QcCommandContext &context);
    // /summon of `count` vehicles of an item that `places(definition)` accepts in a row in front of
    // the player, `spacing` metres apart; `summon(name, at, yaw)` makes one and tells the player
    // when it cannot. False when the name is no such item.
    template<typename Places, typename Summon>
    bool summonRow(const QcCommandContext &context, Places places, double spacing, Summon summon);
    // /summon of a cart item (minecart, chest_minecart, hopper_minecart); false for other names.
    bool summonCarts(const QcCommandContext &context);
    // /summon of a boat item (decision E-920): boats in a row in front of the player; false when the
    // name is no boat item.
    bool summonBoats(const QcCommandContext &context);
    // Where a creature summoned for `wanted` appears.
    QcVec3 summonPlace(const QcServerClient &player, const QcMobDefinition &definition, const QcVec3 &wanted) const;
    void kill(const QcCommandContext &context);
    void feed(const QcCommandContext &context);
    void heal(const QcCommandContext &context);
    void time(const QcCommandContext &context) const;
    void gamerule(const QcCommandContext &context);
    // A game rule that is a number from 0 to `highest`.
    void numberRule(const QcCommandContext &context, int highest, int QcWorldInfo::*rule);
    void gamemode(const QcCommandContext &context);
    void setGamemode(const QcCommandContext &context, QcServerClient &target, QcGameMode mode);
    void defaultGamemode(const QcCommandContext &context);
    void locateBiome(const QcCommandContext &context);
    // The biomes /locatebiome takes, the base game's without "qtcraft:" (decision E-911).
    QStringList biomeNames() const;
    // Offset along z of the first column of `name` on the line at `dx` of the square ring `radius`.
    [[nodiscard]] std::optional<int> findBiomeAlong(QcBlockPos feet, int radius, int dx, const QString &name) const;

    QcServerState &m_state;
    Parts m_parts;
    QcStandCommands m_standCommands;
};
