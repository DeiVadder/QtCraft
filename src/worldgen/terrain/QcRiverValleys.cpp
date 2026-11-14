// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/terrain/QcRiverValleys.h"

#include "worldgen/terrain/QcRiverPieces.h"
#include "worldgen/terrain/QcTerrainMath.h"

#include <cmath>

using QcTerrainMath::smoothstep;

namespace {

// The chain's direction from differences of the chain noise over this many blocks either side:
// the chains are some hundred blocks wide, and a shorter step follows the noise's small octaves.
constexpr double chainStep = 64.0;
// The cosines of the angles between river and chain axis: the full valley up to 30 degrees (the
// normals of both lines then agree to cos 30), none from 60 degrees on.
constexpr double fullAlong = 0.8660254037844386;
constexpr double noneAlong = 0.5;

} // namespace

QcRiverValleys::QcRiverValleys(const QcTerrainClimate &climate, const QcRiverField &rivers, const QcRiverPieces &pieces)
    : m_climate(climate)
    , m_rivers(rivers)
    , m_pieces(pieces)
{
}

double QcRiverValleys::shareAt(int x, int z, QcRiverField::Point warped, const QcTerrainClimate::Point &climate,
                               const QcRiverField::Land &land) const
{
    // Cheap tests first: only in rugged, wet land near a river's middle line.
    if (!enabled() || climate.ruggedness <= 0.0) {
        return 0.0;
    }
    const double strength = QcRiverField::strengthAt(climate);
    if (strength <= 0.0) {
        return 0.0;
    }
    const QcRiverField::Line line = m_rivers.lineNear(x, z, valleyOut);
    const double across = 1.0 - smoothstep(valleyIn, valleyOut, line.distance);
    if (across <= 0.0) {
        return 0.0;
    }

    const double along = alongChain(line, warped);
    if (along <= 0.0) {
        return 0.0;
    }
    return along * across * builtShare(line, strength, land);
}

double QcRiverValleys::alongChain(const QcRiverField::Line &line, QcRiverField::Point warped) const
{
    // The normals of the river (the river noise's gradient) and of the chain (the chain noise's
    // gradient at the terrain-warped point; the climate's second bend frays the chain too much to
    // give its direction) are parallel where the river runs along the chain.
    const double chainX = m_climate.chainNoiseAt(warped.x + chainStep, warped.z) - m_climate.chainNoiseAt(warped.x - chainStep, warped.z);
    const double chainZ = m_climate.chainNoiseAt(warped.x, warped.z + chainStep) - m_climate.chainNoiseAt(warped.x, warped.z - chainStep);
    const double lengths = std::hypot(line.gradX, line.gradZ) * std::hypot(chainX, chainZ);
    if (lengths <= 0.0) {
        return 0.0;
    }
    return smoothstep(noneAlong, fullAlong, std::abs(line.gradX * chainX + line.gradZ * chainZ) / lengths);
}

double QcRiverValleys::builtShare(const QcRiverField::Line &line, double strength, const QcRiverField::Land &land) const
{
    if (!line.reaches) {
        return 0.0;
    }
    QcRiverField::Sample onLine;
    onLine.lineX = line.lineX;
    onLine.lineZ = line.lineZ;
    if (!m_pieces.leadsOn(onLine, land)) {
        return 0.0;
    }
    return strength * m_rivers.ringsLeaveOnLine(line.lineX, line.lineZ);
}
