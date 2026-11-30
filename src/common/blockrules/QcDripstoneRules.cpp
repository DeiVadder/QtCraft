// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/blockrules/QcDripstoneRules.h"

#include "common/content/registry/QcContentRegistry.h"

#include <array>

using namespace Qt::StringLiterals;

namespace {

const QString directionProperty = u"tip_direction"_s;
const QString thicknessProperty = u"thickness"_s;

constexpr std::array<QcDripstoneRules::Thickness, 5> thicknesses = {
    QcDripstoneRules::Thickness::Tip, QcDripstoneRules::Thickness::TipMerge, QcDripstoneRules::Thickness::Frustum,
    QcDripstoneRules::Thickness::Middle, QcDripstoneRules::Thickness::Base};

QcBlockFace reversed(QcBlockFace towards)
{
    return towards == QcBlockFace::Up ? QcBlockFace::Down : QcBlockFace::Up;
}

// Whether the block at `pos` is pointed dripstone pointing to `towards`.
bool spikeTowards(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace towards)
{
    const std::optional<QcBlockId> block = world.blockAt(pos);
    return block && QcDripstoneRules::direction(world.content(), *block) == towards;
}

} // namespace

namespace QcDripstoneRules {

QString thicknessName(Thickness thickness)
{
    switch (thickness) {
    case Thickness::Tip:
        return u"tip"_s;
    case Thickness::TipMerge:
        return u"tip_merge"_s;
    case Thickness::Frustum:
        return u"frustum"_s;
    case Thickness::Middle:
        return u"middle"_s;
    case Thickness::Base:
        break;
    }
    return u"base"_s;
}

bool isSpike(const QcContentRegistry &content, QcBlockId id)
{
    return content.isValidBlock(id) && content.block(id).dripstone.isSpike();
}

std::optional<QcBlockFace> direction(const QcContentRegistry &content, QcBlockId id)
{
    if (!isSpike(content, id)) {
        return std::nullopt;
    }
    return content.property(id, directionProperty) == u"down"_s ? QcBlockFace::Down : QcBlockFace::Up;
}

std::optional<Thickness> thickness(const QcContentRegistry &content, QcBlockId id)
{
    if (!isSpike(content, id)) {
        return std::nullopt;
    }
    const QString value = content.property(id, thicknessProperty);
    for (const Thickness candidate : thicknesses) {
        if (thicknessName(candidate) == value) {
            return candidate;
        }
    }
    return Thickness::Tip;
}

QcBlockId spikeState(const QcContentRegistry &content, QcBlockId spike, QcBlockFace towards, Thickness thickness)
{
    const QcBlockId pointed = content.withProperty(spike, directionProperty, towards == QcBlockFace::Down ? u"down"_s : u"up"_s);
    return content.withProperty(pointed, thicknessProperty, thicknessName(thickness));
}

bool isTip(const QcContentRegistry &content, QcBlockId id, QcBlockFace towards, bool merged)
{
    const std::optional<Thickness> kind = thickness(content, id);
    return direction(content, id) == towards && (kind == Thickness::Tip || (merged && kind == Thickness::TipMerge));
}

Thickness thicknessAt(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace towards, bool merge)
{
    const QcContentRegistry &content = world.content();
    const std::optional<QcBlockId> next = world.blockAt(qcNeighbour(pos, towards));
    if (next && direction(content, *next) == reversed(towards)) {
        // A tip pointing back at this one: merged when either of them merges.
        return !merge && thickness(content, *next) != Thickness::TipMerge ? Thickness::Tip : Thickness::TipMerge;
    }
    if (!next || direction(content, *next) != towards) {
        return Thickness::Tip;
    }
    const std::optional<Thickness> following = thickness(content, *next);
    if (following == Thickness::Tip || following == Thickness::TipMerge) {
        return Thickness::Frustum;
    }
    return spikeTowards(world, qcNeighbour(pos, reversed(towards)), towards) ? Thickness::Middle : Thickness::Base;
}

bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockFace towards)
{
    const QcBlockPos behind = qcNeighbour(pos, reversed(towards));
    const std::optional<QcBlockId> block = world.blockAt(behind);
    if (!block) {
        return true;
    }
    const QcContentRegistry &content = world.content();
    const bool solidFace = content.isValidBlock(*block) && content.block(*block).solid
                           && content.state(*block).fullFace[static_cast<std::size_t>(towards)];
    return solidFace || direction(content, *block) == towards;
}

bool isHeld(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    const std::optional<QcBlockFace> towards = direction(world.content(), id);
    return !towards || isHeld(world, pos, *towards);
}

QcBlockId connectedState(const QcBlockAccess &world, QcBlockPos pos, QcBlockId id)
{
    const QcContentRegistry &content = world.content();
    const std::optional<QcBlockFace> towards = direction(content, id);
    if (!towards || !world.blockAt(qcNeighbour(pos, *towards)) || !world.blockAt(qcNeighbour(pos, reversed(*towards)))) {
        return id;
    }
    const bool merged = thickness(content, id) == Thickness::TipMerge;
    return spikeState(content, id, *towards, thicknessAt(world, pos, *towards, merged));
}

std::optional<QcPlacedBlock> placement(const QcBlockAccess &world, QcBlockId spike, QcBlockPos target, float pitch)
{
    // Looking up it hangs from the ceiling, looking down it stands on the floor; where that way
    // has no hold, the other way round (getStateForPlacement of the role model).
    const QcBlockFace preferred = pitch > 0.0F ? QcBlockFace::Down : QcBlockFace::Up;
    std::optional<QcBlockFace> towards;
    if (isHeld(world, target, preferred)) {
        towards = preferred;
    } else if (isHeld(world, target, reversed(preferred))) {
        towards = reversed(preferred);
    }
    if (!towards) {
        return std::nullopt;
    }
    return QcPlacedBlock{target, spikeState(world.content(), spike, *towards, thicknessAt(world, target, *towards, true))};
}

} // namespace QcDripstoneRules
