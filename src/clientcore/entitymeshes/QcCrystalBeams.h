// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "clientcore/entitymeshes/QcBeamMesher.h"
#include "clientcore/entitymeshes/QcEntityMesh.h"
#include "common/geometry/QcVec3.h"

#include <QHash>
#include <QList>
#include <QRectF>

class QcContentRegistry;
struct QcClientEntity;

/*! \brief The healing beam from a crystal to the shade dragon it heals (decision E-1392), after the
    role model's: the dragon heals from the nearest crystal within its reach
    (QcMobDefinition::crystalReach, measured from its body grown by that much, as the server's
    QcDragonBrain does), and the client draws a beam between them, a tube of eight faces that
    turns and whose texture runs from the crystal to the dragon, dark violet at the dragon and
    bright at the crystal, glowing by itself.

    The client finds the crystal itself from the creatures it sees (QcMobDefinition::healsDragons),
    as the role model's client does; it may pick another crystal than the server for a moment
    when two are about as near. A crystal with a beam target (QcClientEntity::beamTarget, the
    dragon's revival, decision E-1380; the role model's EndCrystal.setBeamTarget) beams to the
    middle of that block the same way. GUI-free. */
namespace QcCrystalBeams {

/*! Faces of the tube around the beam (the role model's eight). */
inline constexpr int sides = 8;
/*! Radius of the tube at the crystal and at its far end, in blocks (the role model widens it from
    0.2 to 0.75 towards its far end; ours is narrower at the crystal, so the beam is less heavy).
    \qcshared */
inline constexpr double crystalRadius = 0.55;
inline constexpr double targetRadius = 0.2;
/*! Height above the dragon's feet where the beam ends (the role model's 2 blocks). */
inline constexpr double dragonHeight = 2.0;
/*! Degrees the tube turns per second and blocks its texture moves along it per second.
    \qcshared */
inline constexpr double turnPerSecond = 60.0;
inline constexpr double scrollPerSecond = 2.0;
/*! Blocks of beam per tile of its texture. */
inline constexpr double segmentLength = 4.0;
/*! Colours at the crystal and at the far end, 0xRRGGBB (our own; the role model draws its beam's
    texture from black at one end to white at the other). \qcshared */
inline constexpr quint32 crystalColour = 0xF2B8FF;
inline constexpr quint32 targetColour = 0x6A1E9C;
/*! The texture of the beam (the beacon's bands). */
inline constexpr auto texture = QcBeamMesher::texture;

/*! \brief One beam: from the middle of the crystal to the dragon or the beam target.
    \qcfields */
struct Beam
{
    QcVec3 crystal;
    QcVec3 target;
    /*! The entity ids of the crystal and of the dragon; 0 for a beam to a block. \qcshared */
    quint32 crystalId = 0;
    quint32 targetId = 0;
};

/*! Returns the beams between the creatures of \a entities in \a content, placed at \a alpha
    between their last two ticks: one from each dragon with a crystal in reach to its nearest,
    and one from each crystal with a beam target to it. */
[[nodiscard]] QList<Beam> find(const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content, double alpha);

/*! Width of the glow around the tube, as a multiple of its radius, and how strongly it adds its
    colour (our own, like the beacon's glow). \qcshared */
inline constexpr double glowWiden = 1.6;
inline constexpr double glowStrength = 0.12;
/*! How strongly the core tube shows its colours (our own: less than full, so the beam does not
    outshine the crystals). */
inline constexpr double coreStrength = 0.7;

/*! Appends to \a mesh the tube of \a beam, turned and scrolled as at \a seconds of the animations'
    time, in the atlas \a tile. */
void appendCore(QcEntityMesh &mesh, const Beam &beam, double seconds, const QRectF &tile);
/*! Appends to \a mesh the faint, wider glow around \a beam, scrolled as at \a seconds, in the
    atlas \a tile; it does not turn. */
void appendGlow(QcEntityMesh &mesh, const Beam &beam, double seconds, const QRectF &tile);

} // namespace QcCrystalBeams
