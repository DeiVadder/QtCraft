// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/protocol/QcMessages.h"

#include <QHash>
#include <QSet>

#include <functional>
#include <optional>

// What a raw protocol client (QcRawClient) recorded about the world: the entities with their spawns,
// moves and deaths, the chunks and their labels, the time of day, the weather and the debug data.
struct QcRawWorldRecord
{
    // Entities, labels and the world time.
    void receivedWorld(const QcMessage &message)
    {
        const bool aboutEntities = std::holds_alternative<QcMsg::EntitySpawn>(message) || std::holds_alternative<QcMsg::EntityMoves>(message)
                                   || std::holds_alternative<QcMsg::EntityRemove>(message);
        if (onEntityMessage && aboutEntities) {
            onEntityMessage(message);
        }
        if (const auto *spawn = std::get_if<QcMsg::EntitySpawn>(&message)) {
            entities.insert(spawn->id, spawn->kind);
            if (spawn->kind == QcEntityKind::Item) {
                items.insert(spawn->id, spawn->item);
            }
            spawns.insert(spawn->id, *spawn);
        } else if (const auto *removed = std::get_if<QcMsg::EntityRemove>(&message)) {
            entities.remove(removed->id);
            items.remove(removed->id);
            if (removed->died) {
                died.insert(removed->id);
            }
        } else if (const auto *debug = std::get_if<QcMsg::ServerDebug>(&message)) {
            debugMessages.append(*debug);
        } else if (const auto *chunk = std::get_if<QcMsg::ChunkData>(&message)) {
            chunks.append(chunk->chunk->pos());
        } else if (const auto *unload = std::get_if<QcMsg::ChunkUnload>(&message)) {
            unloaded.append(unload->pos);
        } else if (const auto *dimension = std::get_if<QcMsg::DimensionChange>(&message)) {
            dimensions.append(dimension->dimension.name);
        } else if (const auto *shown = std::get_if<QcMsg::Credits>(&message)) {
            ++(shown->show ? credits : quietCredits);
        } else if (const auto *labels = std::get_if<QcMsg::ChunkLabels>(&message)) {
            chunkLabels.insert(labels->pos, labels->labels);
        } else if (const auto *time = std::get_if<QcMsg::WorldTime>(&message)) {
            ++timeMessages;
            worldTime = time->time;
            timeRunning = time->running;
            timeSpeed = time->speed;
        } else if (const auto *pause = std::get_if<QcMsg::ServerPause>(&message)) {
            pauses.append(pause->paused);
        } else if (const auto *weatherState = std::get_if<QcMsg::Weather>(&message)) {
            ++weatherMessages;
            weather = *weatherState;
        } else if (const auto *ack = std::get_if<QcMsg::BlockAck>(&message)) {
            blockAcks.append({ack->sequence, items.size()});
        } else {
            receivedEvents(message);
        }
    }

    // Atmosphere, lightning, boss bars, spawner displays and entity moves.
    void receivedEvents(const QcMessage &message)
    {
        if (const auto *atmosphere = std::get_if<QcMsg::Atmosphere>(&message)) {
            atmospheres.append(*atmosphere);
        } else if (const auto *strike = std::get_if<QcMsg::Lightning>(&message)) {
            lightning.append(strike->position);
        } else if (const auto *bar = std::get_if<QcMsg::BossBar>(&message)) {
            bossBars.append(*bar);
        } else if (const auto *spawner = std::get_if<QcMsg::SpawnerDisplay>(&message)) {
            spawnerDisplays.append(*spawner);
        } else if (const auto *moves = std::get_if<QcMsg::EntityMoves>(&message)) {
            receivedMoves(*moves);
        }
    }

    // Flags, held items, hurts and strikes of the moved entities.
    void receivedMoves(const QcMsg::EntityMoves &moves)
    {
        ++entityMoveMessages;
        for (const QcMsg::EntityMove &move : moves.moves) {
            flags[move.id] |= move.flags;
            held[move.id] = move.held;
            heldGlints[move.id] = move.heldGlints;
            if (move.hurt) {
                hurt.insert(move.id);
            }
            if (move.struck) {
                struck.insert(move.id);
            }
        }
    }

    // Called with every spawn, move and removal of an entity, in the order received (comparison runs).
    std::function<void(const QcMessage &)> onEntityMessage;
    // The WorldTime and EntityMoves messages received.
    int timeMessages = 0;
    int entityMoveMessages = 0;
    // Positions of the chunks received, in order.
    QList<QcChunkPos> chunks;
    // The chunks the client was told to forget.
    QList<QcChunkPos> unloaded;
    // The dimensions the server put the player in (decision E-1002), oldest first.
    QStringList dimensions;
    // How often the server showed the credits, and how often it sent them not to be shown
    // (decision E-1265).
    int credits = 0;
    int quietCredits = 0;
    // The camera flight of the latest PlayerState (decision E-1296; QcRawClient records it).
    QcMsg::FlightStatus flight;
    // The boss bar messages (decision E-1127), oldest first.
    QList<QcMsg::BossBar> bossBars;
    // The spawner displays (decisions E-520, E-1451), oldest first.
    QList<QcMsg::SpawnerDisplay> spawnerDisplays;
    // The kind of each entity the client knows.
    QHash<quint32, QcEntityKind> entities;
    // Item entities the client was told about, with their latest stack.
    QHash<quint32, QcItemStack> items;
    // Each BlockAck with the number of item entities known when it arrived (decision E-853).
    struct Ack
    {
        quint32 sequence = 0;
        qsizetype itemsKnown = 0;
    };
    QList<Ack> blockAcks;
    // Latest spawn message per entity, entities reported dead, and all move flags seen per entity.
    QHash<quint32, QcMsg::EntitySpawn> spawns;
    QSet<quint32> died;
    QHash<quint32, quint16> flags;
    // The latest held item per entity and whether it glints (decision E-1275).
    QHash<quint32, QcItemId> held;
    QHash<quint32, bool> heldGlints;
    // Entities reported hurt in any move.
    QSet<quint32> hurt;
    // Entities a move said were struck by a blow (EntityMove::struck, decision E-974).
    QSet<quint32> struck;
    // Labels per chunk and the last world time.
    QHash<QcChunkPos, QList<QcWorldLabel>> chunkLabels;
    double worldTime = -1.0;
    // The latest weather, how many Weather messages came and where lightning struck (decision E-395).
    std::optional<QcMsg::Weather> weather;
    int weatherMessages = 0;
    QList<QcVec3> lightning;
    // The atmospheres of the biomes the player stood in, oldest first (decision E-1120).
    QList<QcMsg::Atmosphere> atmospheres;
    bool timeRunning = true;
    // Server ticks per client tick for the time of day (decision E-249).
    double timeSpeed = 1.0;
    // Every ServerPause received, in order (decision E-877).
    QList<bool> pauses;
    // Debug data received after a DebugSubscribe, oldest first.
    QList<QcMsg::ServerDebug> debugMessages;
};
