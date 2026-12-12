// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/effects/QcEffectClock.h"
#include "clientcore/effects/QcInkClouds.h"
#include "clientcore/maps/QcClientMaps.h"
#include "clientcore/session/QcBlockMirror.h"
#include "clientcore/session/QcChunkExtras.h"
#include "clientcore/session/QcClientWorld.h"
#include "clientcore/weather/QcClientAtmosphere.h"
#include "clientcore/weather/QcClientWeather.h"
#include "common/protocol/QcMessages.h"

#include <QHash>
#include <QList>

#include <memory>
#include <optional>
#include <utility>

struct QcClientEntity;

/*! \brief The world as the server sends it (part of QcClientSession, decision E-717): the content,
    the blocks of the loaded chunks with the local player's predicted changes on top (QcBlockMirror,
    decision E-853; QcClientWorld, there from the content on), what the chunks carry besides their
    blocks (QcChunkExtras), the world time, the weather and the dimension the player is in.

    It takes the server's world messages and tells what they changed; the session reports that
    through its signals. */
class QcWorldMirror
{
public:
    /*! What a world message changed. */
    using Change = QcBlockMirror::Change;

    /*! Returns the change \a message made when it is a world message, none for a message of
        another group; \a eye hears the thunder of a lightning strike, \a now is the client's
        tick count. */
    [[nodiscard]] std::optional<Change> handle(const QcMessage &message, const QcVec3 &eye, quint64 now);
    /*! One client tick, the tick count \a now: explosions and clouds of ink fade, the world time
        runs on while the time of day runs, the animations' clock runs on while the server runs. */
    void tick(quint64 now);
    /*! One client tick of the monster spawners with the local player at \a player (decision
        E-1451). */
    void tickSpawners(const std::optional<QcVec3> &player) { m_extras.tickSpawners(player); }

    /*! Shows the \a blocks the local player's action numbered \a sequence is expected to set and
        returns the cells that changed (QcBlockMirror::predict). */
    QList<QcBlockMirror::Changed> predict(quint32 sequence, const QList<QcMsg::BlockUpdate> &blocks) { return m_blocks.predict(sequence, blocks); }
    /*! Returns the blocks with the predictions. */
    const QcBlockMirror &blocks() const { return m_blocks; }

    /*! Returns the blocks of the loaded chunks; null until the content arrived. */
    const QcClientWorld *world() const { return m_blocks.world(); }
    /*! Returns the content the server sent; null until it arrived. */
    const std::shared_ptr<const QcContentRegistry> &content() const { return m_blocks.content(); }
    /*! Returns the seconds of world time, advanced locally between server updates while the time
        of day runs, by timeSpeed() per tick (the server's tick rate or sprint,
        WorldTime::speed). */
    double worldTime() const { return m_worldTime.time; }
    /*! Returns the server's ticks per normal tick (WorldTime::speed): 1 at its normal rate, more in
        a sprint, 0 frozen. */
    double timeSpeed() const { return m_worldTime.speed; }
    /*! Returns the world time a frame shows \a alpha (0..1) of the way to the next tick:
        worldTime() plus that share of the next tick's step, none while the time stands still
        (time of day frozen, server paused, decision E-960), so the sun does not swing back and
        forth with each tick. */
    [[nodiscard]] double timeAt(double alpha) const;
    /*! Returns the seconds the world's animations show at \a alpha (0–1) of the way to the next
        tick (QcEffectClock): running with or without the time of day, standing while the server
        stands. */
    double animationSeconds(double alpha) const { return m_effects.seconds(alpha); }
    /*! Returns the dimension the player is in (decision E-1002): its client's part as the server
        sent it (QcMsg::DimensionChange), the overworld's defaults before. */
    const QcDimensionDefinition &dimension() const { return m_dimension; }
    /*! Returns the weather as shown: strengths, climate, lightning flashes (decision E-395). */
    QcClientWeather &weather() { return m_weather; }
    /*! Returns the weather as shown, read-only. */
    const QcClientWeather &weather() const { return m_weather; }
    /*! Returns the atmosphere of the biome the player stands in, its fog blended (decision
        E-1120). */
    const QcClientAtmosphere &atmosphere() const { return m_atmosphere; }
    /*! Returns the labels (E-222), spinning spawner creatures (E-520), campfire items (E-772),
        sign texts (E-766) and explosions (E-604) of the loaded chunks. */
    const QcChunkExtras &extras() const { return m_extras; }
    /*! Returns the maps the server sent (decision E-802). */
    const QcClientMaps &maps() const { return m_maps; }
    /*! Returns the clouds of ink of struck squids (decision E-974). */
    const QcInkClouds &inkClouds() const { return m_ink; }
    /*! Adds the clouds of ink of the creatures of \a entities that \a moves tell were struck
        (kinds with QcMobDefinition::ink), at the client's tick count \a now; nothing before the
        content. */
    void addInk(const QcMsg::EntityMoves &moves, const QHash<quint32, QcClientEntity> &entities, quint64 now)
    {
        if (content()) {
            m_ink.addStruck(moves, entities, *content(), now);
        }
    }

private:
    // Another dimension: forgets the chunk extras, ink, weather and atmosphere of the old one.
    void enter(const QcDimensionDefinition &dimension);
    // Labels, spawners, explosions, maps, time and weather; false for other messages.
    bool handleSkyMessage(const QcMessage &message, const QcVec3 &eye, quint64 now);

    QcBlockMirror m_blocks;
    QcChunkExtras m_extras;
    QcClientMaps m_maps;
    // The latest world time from the server.
    QcMsg::WorldTime m_worldTime{0.0, 600.0, true, 1.0};
    QcDimensionDefinition m_dimension = QcDimensionDefinition::defaultOverworld();
    QcEffectClock m_effects;
    QcClientWeather m_weather;
    QcClientAtmosphere m_atmosphere;
    QcInkClouds m_ink;
};
