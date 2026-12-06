// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/gameplay/QcLineOfSight.h"

#include "common/physics/QcGlideFlight.h"
#include "common/physics/QcPhysics.h"
#include "common/physics/QcRaycast.h"
#include "server/core/QcServerClient.h"
#include "server/gameplay/QcServerCombat.h"

#include <algorithm>
#include <QList>

#include <array>

namespace {

// The world with the cell of the eye read as air: a player whose eye is inside a visible box (sugar
// cane, a torch) still sees out of it, the ray would otherwise stop at distance 0.
class WithoutEyeCell : public QcBlockAccess
{
public:
    WithoutEyeCell(const QcBlockAccess &world, QcBlockPos eyeCell)
        : m_world(world)
        , m_eyeCell(eyeCell)
    {
    }

    std::optional<QcBlockId> blockAt(QcBlockPos pos) const override
    {
        return pos == m_eyeCell ? std::optional<QcBlockId>(qcAirBlockId) : m_world.blockAt(pos);
    }
    const QcContentRegistry &content() const override { return m_world.content(); }

private:
    const QcBlockAccess &m_world;
    QcBlockPos m_eyeCell;
};


bool reachesPoint(const QcBlockAccess &world, const QcVec3 &eye, const QcVec3 &point, std::optional<QcBlockPos> target)
{
    const QcVec3 delta = point - eye;
    const double distance = delta.length();
    if (distance < 1e-6) {
        return true;
    }

    const std::optional<QcRaycastHit> hit = QcRaycast::cast(world, eye, delta * (1.0 / distance), distance);
    return !hit || (target && hit->block == *target);
}

} // namespace

namespace QcLineOfSight {

bool reaches(const QcBlockAccess &fullWorld, const QcVec3 &eye, const QcAabb &box, std::optional<QcBlockPos> target)
{
    // The eye's own cell does not hide anything, unless it is the target itself.
    const QcBlockPos eyeCell = QcPhysics::blockContaining(eye);
    const WithoutEyeCell withoutEyeCell(fullWorld, eyeCell);
    const QcBlockAccess &world = target && *target == eyeCell ? fullWorld : withoutEyeCell;

    const QcVec3 centre = (box.min + box.max) * 0.5;
    if (reachesPoint(world, eye, centre, target)) {
        return true;
    }

    // Corners and face centres as fractions of the box.
    constexpr double low = 0.1;
    constexpr double high = 0.9;
    constexpr std::array<QcVec3, 14> samples{{
        {low, low, low}, {high, low, low}, {low, high, low}, {high, high, low},
        {low, low, high}, {high, low, high}, {low, high, high}, {high, high, high},
        {0.5, 0.5, low}, {0.5, 0.5, high}, {0.5, low, 0.5}, {0.5, high, 0.5}, {low, 0.5, 0.5}, {high, 0.5, 0.5},
    }};

    const QcVec3 size = box.max - box.min;
    for (const QcVec3 &fraction : samples) {
        const QcVec3 point = box.min + QcVec3{size.x * fraction.x, size.y * fraction.y, size.z * fraction.z};
        if (reachesPoint(world, eye, point, target)) {
            return true;
        }
    }
    return false;
}

bool seesPoint(const QcBlockAccess &world, const QcVec3 &eye, const QcVec3 &point)
{
    const WithoutEyeCell withoutEyeCell(world, QcPhysics::blockContaining(eye));
    return reachesPoint(withoutEyeCell, eye, point, std::nullopt);
}

QcAabb blockBox(QcBlockPos pos)
{
    const QcVec3 corner{static_cast<double>(pos.x), static_cast<double>(pos.y), static_cast<double>(pos.z)};
    return {corner, corner + QcVec3{1.0, 1.0, 1.0}};
}

namespace {

// The heights of the eyes the client may have aimed from: standing, and crouching while the player
// sneaks or sneaked on the input before, so an aim taken just as he started or stopped sneaking
// still holds (decision E-961).
QList<double> eyeHeightsOf(const QcServerClient &player)
{
    if (player.sneaking || player.sneakedBefore) {
        return {QcPhysics::playerEyeHeight, QcPhysics::sneakEyeHeight};
    }
    return {QcPhysics::playerEyeHeight};
}

bool seenFromEyes(const QcBlockAccess &world, const QcServerClient &player, const QcAabb &box, std::optional<QcBlockPos> target)
{
    const QList<double> heights = eyeHeightsOf(player);
    for (const double height : heights) {
        const QcVec3 eyeOffset{0.0, height, 0.0};
        if (reaches(world, player.motion.position + eyeOffset, box, target)) {
            return true;
        }
        if (player.previousPosition && reaches(world, *player.previousPosition + eyeOffset, box, target)) {
            return true;
        }
    }
    return false;
}

} // namespace

double eyeHeight(const QcServerClient &player)
{
    // A glider's eyes lie with his body (decision E-1345), as on the client.
    if (player.motion.gliding) {
        return QcGlideFlight::eyeHeight;
    }
    return QcPhysics::eyeHeight(player.sneaking && !player.motion.flying);
}

QcVec3 eyeOf(const QcServerClient &player)
{
    return player.motion.position + QcVec3{0.0, eyeHeight(player), 0.0};
}

bool isWithinReach(const QcServerClient &player, QcBlockPos pos)
{
    return std::ranges::any_of(eyeHeightsOf(player), [&](double height) { return QcRaycast::isWithinReach(player.motion.position + QcVec3{0.0, height, 0.0}, pos); });
}

bool canSee(const QcBlockAccess &world, const QcServerClient &player, QcBlockPos pos)
{
    return seenFromEyes(world, player, blockBox(pos), pos);
}

bool canSee(const QcBlockAccess &world, const QcServerClient &player, const QcAabb &body)
{
    return seenFromEyes(world, player, body, std::nullopt);
}

bool canTouch(const QcBlockAccess &world, const QcServerClient &player, const QcVec3 &eye, const QcAabb &body)
{
    const QcVec3 centre = (body.min + body.max) * 0.5;
    return !player.dead && (centre - eye).length() <= QcServerCombat::attackReach + 1.0 && canSee(world, player, body);
}

} // namespace QcLineOfSight
