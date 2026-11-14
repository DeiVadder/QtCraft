// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/entitymeshes/QcCrystalBeams.h"

#include "clientcore/session/QcClientEntity.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/physics/QcPhysics.h"

#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace {

QcVec3 shownAt(const QcClientEntity &entity, double alpha)
{
    return entity.previousPosition + (entity.position - entity.previousPosition) * alpha;
}

// The middle of the crystal `crystal` at `alpha`, where its beams start.
QcVec3 middleOf(const QcClientEntity &crystal, const QcContentRegistry &content, double alpha)
{
    return shownAt(crystal, alpha) + QcVec3{0.0, crystal.creature(content)->height * 0.5, 0.0};
}

// The nearest crystal among `entities` inside `around`, from `dragon`; none for none.
const QcClientEntity *nearestCrystal(const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content, const QcAabb &around,
                                     const QcVec3 &dragon)
{
    const QcClientEntity *nearest = nullptr;
    double best = std::numeric_limits<double>::max();
    for (const QcClientEntity &other : entities) {
        const QcMobDefinition *kind = other.creature(content);
        const QcVec3 &at = other.position;
        const bool inside = at.x >= around.min.x && at.x <= around.max.x && at.y >= around.min.y && at.y <= around.max.y && at.z >= around.min.z
                            && at.z <= around.max.z;
        if (kind && kind->healsDragons && other.deathTicks < 0 && inside && (at - dragon).length() < best) {
            best = (at - dragon).length();
            nearest = &other;
        }
    }
    return nearest;
}

QcVec3 cross(const QcVec3 &a, const QcVec3 &b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// A unit vector at right angles to `along`, and the third at right angles to both.
std::pair<QcVec3, QcVec3> acrossOf(const QcVec3 &along)
{
    const QcVec3 helper = std::abs(along.y) < 0.9 ? QcVec3{0.0, 1.0, 0.0} : QcVec3{1.0, 0.0, 0.0};
    const QcVec3 first = cross(along, helper).normalized();
    return {first, cross(along, first).normalized()};
}

std::array<quint8, 4> tintOf(quint32 colour, double strength)
{
    const auto channel = [strength](quint32 value) { return static_cast<quint8>(std::lround(static_cast<double>(value & 0xFF) * strength)); };
    return {channel(colour >> 16), channel(colour >> 8), channel(colour), 255};
}

// How a tube is drawn: its turn, the texture's offset, its radius, the share of its colours and
// its tile in the atlas.
struct TubeLook
{
    double angle = 0.0;
    double phase = 0.0;
    double widen = 1.0;
    double strength = 1.0;
    QRectF tile;
};

// A piece of the beam from `from` to `to` (shares of its length from the crystal), showing the
// part `uFrom` to `uTo` (0 to 1) of its texture tile along it.
struct Piece
{
    double from = 0.0;
    double to = 1.0;
    double uFrom = 0.0;
    double uTo = 1.0;
};

// The pieces of a beam of `length` blocks, each a whole tile long but the first and the last,
// moved along by `phase` blocks.
QList<Piece> piecesOf(double length, double phase)
{
    constexpr double tileLength = QcCrystalBeams::segmentLength;
    QList<Piece> pieces;
    const auto first = static_cast<qint64>(std::floor(-phase / tileLength));
    const auto end = static_cast<qint64>(std::ceil((length - phase) / tileLength));
    for (qint64 step = first; step < end; ++step) {
        const double start = phase + static_cast<double>(step) * tileLength;
        const double low = std::max(start, 0.0);
        const double high = std::min(start + tileLength, length);
        if (high > low) {
            pieces.append({low / length, high / length, (low - start) / tileLength, (high - start) / tileLength});
        }
    }
    return pieces;
}

// The point of the tube's rim at its edge `edge` (0 to sides, around it), `share` of its length
// from the crystal.
QcVec3 rimAt(const QcCrystalBeams::Beam &beam, const TubeLook &look, int edge, double share)
{
    const QcVec3 along = beam.target - beam.crystal;
    const auto [first, second] = acrossOf(along.normalized());
    const double angle = look.angle + 2.0 * std::numbers::pi * edge / QcCrystalBeams::sides;
    const double radius = QcCrystalBeams::crystalRadius + (QcCrystalBeams::targetRadius - QcCrystalBeams::crystalRadius) * share;
    return beam.crystal + along * share + (first * std::cos(angle) + second * std::sin(angle)) * (radius * look.widen);
}

// The colour `share` of the way from the crystal to the far end, at `strength`.
std::array<quint8, 4> tintAt(double share, double strength)
{
    const auto channel = [share](int shift) {
        const double crystal = (QcCrystalBeams::crystalColour >> shift) & 0xFF;
        const double target = (QcCrystalBeams::targetColour >> shift) & 0xFF;
        return static_cast<quint32>(std::lround(crystal + (target - crystal) * share));
    };
    return tintOf(channel(16) << 16 | channel(8) << 8 | channel(0), strength);
}

// The face `face` of the tube (0 to sides, around it) along `piece`.
void addFace(QcEntityMesh &mesh, const QcCrystalBeams::Beam &beam, const TubeLook &look, const Piece &piece, int face)
{
    const std::array<double, 4> shares{piece.from, piece.from, piece.to, piece.to};
    const std::array<QcVec3, 4> corners{rimAt(beam, look, face + 1, piece.from), rimAt(beam, look, face, piece.from),
                                        rimAt(beam, look, face, piece.to), rimAt(beam, look, face + 1, piece.to)};
    std::array<QcEntityVertex, 4> quad;
    for (std::size_t corner = 0; corner < quad.size(); ++corner) {
        QcEntityVertex vertex = mesh.vertexAt(corners[corner]);
        // The texture's bands run along the beam: u along it, v around.
        vertex.u = static_cast<float>(look.tile.left() + (corner < 2 ? piece.uFrom : piece.uTo) * look.tile.width());
        vertex.v = static_cast<float>(corner == 0 || corner == 3 ? look.tile.top() : look.tile.bottom());
        vertex.skyLight = 0.0f;
        vertex.blockLight = QcEntityVertex::emissiveLight;
        vertex.tint = tintAt(shares[corner], look.strength);
        quad[corner] = vertex;
    }
    mesh.addQuad(quad, true);
}

void appendTube(QcEntityMesh &mesh, const QcCrystalBeams::Beam &beam, const TubeLook &look)
{
    const double length = (beam.target - beam.crystal).length();
    if (length < 0.01) {
        return;
    }
    const QList<Piece> pieces = piecesOf(length, look.phase);
    for (const Piece &piece : pieces) {
        for (int face = 0; face < QcCrystalBeams::sides; ++face) {
            addFace(mesh, beam, look, piece, face);
        }
    }
}

double phaseAt(double seconds)
{
    return std::fmod(seconds * QcCrystalBeams::scrollPerSecond, QcCrystalBeams::segmentLength);
}

} // namespace

namespace QcCrystalBeams {

QList<Beam> find(const QHash<quint32, QcClientEntity> &entities, const QcContentRegistry &content, double alpha)
{
    QList<Beam> beams;
    for (const QcClientEntity &dragon : entities) {
        const QcMobDefinition *kind = dragon.creature(content);
        if (!kind || kind->crystalReach <= 0.0 || dragon.deathTicks >= 0) {
            continue;
        }
        // The role model's box: the body grown by the reach on every side.
        const double reach = kind->crystalReach;
        const QcAabb body = QcPhysics::boxAt(dragon.position, kind->width, kind->height);
        const QcAabb around{body.min - QcVec3{reach, reach, reach}, body.max + QcVec3{reach, reach, reach}};
        const QcClientEntity *crystal = nearestCrystal(entities, content, around, dragon.position);
        if (!crystal) {
            continue;
        }
        beams.append({middleOf(*crystal, content, alpha), shownAt(dragon, alpha) + QcVec3{0.0, dragonHeight, 0.0}, crystal->id, dragon.id});
    }
    for (const QcClientEntity &crystal : entities) {
        const QcMobDefinition *kind = crystal.creature(content);
        if (kind && crystal.beamTarget && crystal.deathTicks < 0) {
            const QcBlockPos &to = *crystal.beamTarget;
            beams.append({middleOf(crystal, content, alpha), {to.x + 0.5, to.y + 0.5, to.z + 0.5}, crystal.id, 0});
        }
    }
    return beams;
}

void appendCore(QcEntityMesh &mesh, const Beam &beam, double seconds, const QRectF &tile)
{
    appendTube(mesh, beam, {seconds * turnPerSecond * std::numbers::pi / 180.0, phaseAt(seconds), 1.0, coreStrength, tile});
}

void appendGlow(QcEntityMesh &mesh, const Beam &beam, double seconds, const QRectF &tile)
{
    appendTube(mesh, beam, {0.0, phaseAt(seconds), glowWiden, glowStrength, tile});
}

} // namespace QcCrystalBeams
