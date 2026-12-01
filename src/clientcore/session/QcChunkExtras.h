// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/session/QcExplosionEffects.h"
#include "clientcore/session/QcSpawnerActivity.h"
#include "common/core/QcBlockPos.h"
#include "common/protocol/QcBeaconMessages.h"
#include "common/protocol/QcSignMessages.h"
#include "common/protocol/QcWorldMessages.h"
#include "common/world/QcWorldLabel.h"

#include <QHash>
#include <QList>

#include <algorithm>
#include <optional>

/*! \brief What the server sends about the loaded chunks besides their blocks: the labels floating
    in them (decision E-222), the creature kinds spinning in their monster spawners (decision
    E-520), the items lying on their campfires (decision E-772) and the beams of their beacons
    (decision E-1143).

    All go with their chunk's ChunkUnload; the spawners, campfires and beams also with a new
    ChunkData of their chunk (the server sends them right after its blocks, so a chunk sent
    again, e.g. after /regenerate, keeps only those it still has). The text on signs (decision
    E-766) comes and goes the same way. The explosions near the player (decision E-604) stay as
    puffs of flash and smoke until they are over. */
class QcChunkExtras
{
public:
    /*! Returns the labels floating in each loaded chunk that has any. */
    const QHash<QcChunkPos, QList<QcWorldLabel>> &labels() const { return m_labels; }
    /*! Returns a number that changes whenever a chunk's labels arrived or left. */
    quint64 labelGeneration() const { return m_labelGeneration; }
    /*! Returns the kind (content index), delay and turn shown in each spawner of the loaded
        chunks. */
    const QHash<QcBlockPos, QcSpawnerActivity::Spawner> &spawners() const { return m_spawners.spawners(); }
    /*! Returns the spawners with the particles they gave off (decision E-1452). */
    const QcSpawnerActivity &spawnerActivity() const { return m_spawners; }

    /*! Takes the \a labels of one chunk (replacing those it had). */
    void setLabels(const QcMsg::ChunkLabels &labels)
    {
        m_labels.insert(labels.pos, labels.labels);
        ++m_labelGeneration;
    }
    /*! Shows the creature kind and delay of the spawner \a display names, or none when its kind
        is negative (QcSpawnerActivity::show). */
    void setSpawner(const QcMsg::SpawnerDisplay &display) { m_spawners.show(display); }
    /*! One client tick of the spawners with the local player at \a player. */
    void tickSpawners(const std::optional<QcVec3> &player) { m_spawners.tick(player); }
    /*! Returns the lines and colour on each sign with text or a colour of the loaded chunks. */
    const QHash<QcBlockPos, QcSignText::Text> &signs() const { return m_signs; }
    /*! Returns a number that changes whenever a sign's text or colour arrived or left. */
    quint64 signGeneration() const { return m_signGeneration; }
    /*! Takes the text and colour of a sign from \a message; a blank sign is forgotten. */
    void setSign(const QcMsg::SignText &message)
    {
        const QcSignText::Text text{message.lines, message.color, message.glowing};
        if (QcSignText::isBlank(text)) {
            m_signGeneration += m_signs.remove(message.pos) ? 1 : 0;
            return;
        }
        m_signs.insert(message.pos, text);
        ++m_signGeneration;
    }
    /*! Returns the items (content ids, 0 for an empty slot) on each campfire of the loaded
        chunks that holds any. */
    const QHash<QcBlockPos, QList<quint32>> &campfires() const { return m_campfires; }
    /*! Takes the items on a campfire, \a display; one with only empty slots is forgotten. */
    void setCampfire(const QcMsg::CampfireDisplay &display)
    {
        if (std::ranges::all_of(display.items, [](quint32 item) { return item == 0; })) {
            m_campfires.remove(display.pos);
        } else {
            m_campfires.insert(display.pos, display.items);
        }
    }
    /*! Returns the beam sections of each beacon of the loaded chunks that shines. */
    const QHash<QcBlockPos, QList<QcBeamSection>> &beams() const { return m_beams; }
    /*! Takes the beam of a beacon, \a beam; one without sections is forgotten. */
    void setBeam(const QcMsg::BeaconBeam &beam)
    {
        if (beam.sections.isEmpty()) {
            m_beams.remove(beam.pos);
        } else {
            m_beams.insert(beam.pos, beam.sections);
        }
    }
    /*! Returns the explosions near the player, as puffs of flash and smoke. */
    const QcExplosionEffects &explosions() const { return m_explosions; }
    /*! Adds the puffs of \a explosion, which happened at client \a tick. */
    void addExplosion(const QcMsg::Explosion &explosion, quint64 tick) { m_explosions.add(explosion, tick); }
    /*! Forgets the puffs that are over at client \a tick. */
    void pruneExplosions(quint64 tick) { m_explosions.prune(tick); }
    /*! A chunk's ChunkData arrived at \a pos: forgets its spawners, campfires, beams and signs (the
        server sends them again right after). */
    void chunkArrived(QcChunkPos pos)
    {
        removeBlockDisplays(pos);
        removeSigns(pos);
    }
    /*! The chunk at \a pos left: forgets its labels, spawners, campfires, beams and signs. */
    void removeChunk(QcChunkPos pos)
    {
        m_labelGeneration += m_labels.remove(pos) ? 1 : 0;
        removeBlockDisplays(pos);
        removeSigns(pos);
    }

private:
    void removeBlockDisplays(QcChunkPos pos)
    {
        m_spawners.removeChunk(pos);
        m_campfires.removeIf([pos](const auto &campfire) { return campfire.key().chunk() == pos; });
        m_beams.removeIf([pos](const auto &beam) { return beam.key().chunk() == pos; });
    }
    void removeSigns(QcChunkPos pos)
    {
        m_signGeneration += m_signs.removeIf([pos](const auto &sign) { return sign.key().chunk() == pos; }) > 0 ? 1 : 0;
    }

    QHash<QcChunkPos, QList<QcWorldLabel>> m_labels;
    quint64 m_labelGeneration = 0;
    QcSpawnerActivity m_spawners; // NOLINT(qc-member-access): an object changed through its own methods
    QHash<QcBlockPos, QcSignText::Text> m_signs;
    quint64 m_signGeneration = 0;
    QHash<QcBlockPos, QList<quint32>> m_campfires;
    QHash<QcBlockPos, QList<QcBeamSection>> m_beams;
    QcExplosionEffects m_explosions;
};
