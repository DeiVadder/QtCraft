// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcMultifaceRules.h"

#include "common/blockrules/QcBlockRules.h"
#include "common/content/registry/QcContentRegistry.h"

#include <QRandomGenerator>

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace QcMultifaceRules {

namespace {

// Whether `a` and `b` lie on the same axis.
[[nodiscard]] bool sameAxis(QcBlockFace a, QcBlockFace b)
{
    return a == b || qcOppositeFace(a) == b;
}

// `id` (a block of faces) covering exactly `face`.
[[nodiscard]] QcBlockId onlyFace(const QcContentRegistry &content, QcBlockId id, QcBlockFace face)
{
    QcBlockId state = id;
    for (const QcBlockFace side : qcAllBlockFaces) {
        state = content.withProperty(state, QcBlockRules::faceName(side), side == face ? u"true"_s : u"false"_s);
    }
    return state;
}

// The block of faces `block` grown into `cell` on its side `face`: into air as a new block, into
// the same block that does not cover the side yet; std::nullopt when the cell or its neighbour
// does not take it.
[[nodiscard]] std::optional<QcPlacedBlock> grown(const QcBlockAccess &world, QcBlockId block, QcBlockPos cell, QcBlockFace face)
{
    const QcContentRegistry &content = world.content();
    const std::optional<QcBlockId> there = world.blockAt(cell);
    if (!there || !content.isValidBlock(*there) || !world.blockAt(qcNeighbour(cell, face)) || !holds(world, cell, face)) {
        return std::nullopt;
    }
    if (*there == qcAirBlockId) {
        return QcPlacedBlock{cell, onlyFace(content, block, face)};
    }
    if (content.isSameBlock(*there, block) && !covers(world, *there, face)) {
        return QcPlacedBlock{cell, content.withProperty(*there, QcBlockRules::faceName(face), u"true"_s)};
    }
    return std::nullopt;
}

// The side `face` of the block of faces `block` at `pos` grown one step towards `direction`: in
// the same cell, in the same plane, around the outer corner (the role model's order); std::nullopt
// when none of the three takes it.
[[nodiscard]] std::optional<QcPlacedBlock> grownTowards(const QcBlockAccess &world, QcBlockId block, QcBlockPos pos, QcBlockFace face, QcBlockFace direction)
{
    const QcBlockPos beside = qcNeighbour(pos, direction);
    const std::array<std::pair<QcBlockPos, QcBlockFace>, 3> candidates{
        {{pos, direction}, {beside, face}, {qcNeighbour(beside, face), qcOppositeFace(direction)}}};
    for (const auto &[cell, side] : candidates) {
        if (const std::optional<QcPlacedBlock> grew = grown(world, block, cell, side)) {
            return grew;
        }
    }
    return std::nullopt;
}

} // namespace

bool isMultiface(const QcBlockAccess &world, QcBlockId id)
{
    const QcContentRegistry &content = world.content();
    return content.isValidBlock(id) && content.block(id).support == QcBlockSupport::Faces;
}

bool covers(const QcBlockAccess &world, QcBlockId id, QcBlockFace face)
{
    return isMultiface(world, id) && world.content().property(id, QcBlockRules::faceName(face)) == u"true"_s;
}

bool holds(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace face)
{
    const std::optional<QcBlockId> holder = world.blockAt(qcNeighbour(pos, face));
    if (!holder) {
        return true;
    }
    const QcContentRegistry &content = world.content();
    const auto towards = static_cast<std::size_t>(qcOppositeFace(face));
    return content.isValidBlock(*holder) && content.block(*holder).solid && content.state(*holder).fullFace[towards];
}

std::optional<QcPlacedBlock> placed(const QcBlockAccess &world, QcBlockId block, QcBlockPos clicked, QcBlockFace face)
{
    // The new side lies on the clicked face: towards the clicked block from the cell in front.
    const QcBlockPos cell = qcNeighbour(clicked, face);
    const QcBlockFace side = qcOppositeFace(face);
    const std::optional<QcBlockId> there = world.blockAt(cell);
    const QcContentRegistry &content = world.content();
    const bool replaceable = there && content.isValidBlock(*there) && content.block(*there).replaceable && !content.block(*there).liquid
                             && !content.isSameBlock(*there, block);
    if (replaceable && world.blockAt(clicked) && holds(world, cell, side)) {
        return QcPlacedBlock{cell, onlyFace(content, block, side)};
    }
    return grown(world, block, cell, side);
}

bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    return std::ranges::any_of(qcAllBlockFaces, [&](QcBlockFace face) { return covers(world, id, face) && holds(world, pos, face); });
}

QcBlockId heldState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    QcBlockId state = id;
    for (const QcBlockFace face : qcAllBlockFaces) {
        if (covers(world, id, face) && !holds(world, pos, face)) {
            state = world.content().withProperty(state, QcBlockRules::faceName(face), u"false"_s);
        }
    }
    return state;
}

std::array<QcBlockFace, qcBlockFaceCount> shuffledFaces(QRandomGenerator &random)
{
    // Fisher-Yates by hand: std::shuffle draws differently in each standard library.
    std::array<QcBlockFace, qcBlockFaceCount> faces = qcAllBlockFaces;
    for (std::size_t i = faces.size() - 1; i > 0; --i) {
        std::swap(faces[i], faces[random.bounded(static_cast<quint32>(i + 1))]);
    }
    return faces;
}

std::optional<QcPlacedBlock> spread(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id, quint64 random)
{
    QRandomGenerator draws(static_cast<quint32>(random ^ (random >> 32U)));
    for (const QcBlockFace face : shuffledFaces(draws)) {
        if (!covers(world, id, face)) {
            continue;
        }

        for (const QcBlockFace direction : shuffledFaces(draws)) {
            if (sameAxis(direction, face)) {
                continue;
            }
            if (const std::optional<QcPlacedBlock> grew = grownTowards(world, id, pos, face, direction)) {
                return grew;
            }
        }
    }
    return std::nullopt;
}

} // namespace QcMultifaceRules
