// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/bosses/QcDragonFlight.h"

#include <QtMath>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numbers>

namespace QcDragonFlight {

namespace {

// The ring of `node`: 0 outer, 1 middle, 2 inner.
int ringOf(int node)
{
    return node < outerNodes ? 0 : node < outerNodes + middleNodes ? 1 : 2;
}

// The first node and the number of nodes of `ring`.
std::pair<int, int> ringNodes(int ring)
{
    static constexpr std::array<std::pair<int, int>, 3> rings{{{0, outerNodes}, {outerNodes, middleNodes}, {outerNodes + middleNodes, 4}}};
    return rings[static_cast<std::size_t>(ring)];
}

// Whether `a` and `b` are neighbours on the same ring.
bool adjacent(int a, int b)
{
    if (ringOf(a) != ringOf(b)) {
        return false;
    }
    const auto [first, count] = ringNodes(ringOf(a));
    const int step = ((a - first) - (b - first) + count) % count;
    return step == 1 || step == count - 1;
}

// The node of `ring` nearest to `point`.
int nearestOn(const QList<QcVec3> &nodes, int ring, const QcVec3 &point)
{
    const auto [first, count] = ringNodes(ring);
    int best = first;
    double bestDistance = std::numeric_limits<double>::max();
    for (int node = first; node < first + count && node < nodes.size(); ++node) {
        const double distance = (nodes[node] - point).length();
        if (distance < bestDistance) {
            best = node;
            bestDistance = distance;
        }
    }
    return best;
}

// The role model's turn rate at a speed of `sideways` metres a tick.
double turnRate(double sideways, Turning turning)
{
    const double f = sideways + 1.0;
    const double g = std::min(f, 40.0);
    return turning == Turning::Landing ? g / f : 0.7 / g / f;
}

// `degrees` wrapped into -180..180.
double wrapped(double degrees)
{
    double d = std::fmod(degrees, 360.0);
    if (d >= 180.0) {
        d -= 360.0;
    }
    if (d < -180.0) {
        d += 360.0;
    }
    return d;
}

} // namespace

QcVec3 facing(double yaw)
{
    const double radians = qDegreesToRadians(yaw);
    return {std::sin(radians), 0.0, -std::cos(radians)};
}

Motion step(const Motion &motion, const QcVec3 &target, double maxRise, Turning turning)
{
    Motion next = motion;
    const QcVec3 to = target - motion.feet;
    const double sideways = std::hypot(to.x, to.z);
    const double slope = sideways > 0.0 ? std::clamp(to.y / sideways, -maxRise, maxRise) : to.y;
    next.velocity.y += slope * 0.01;

    // How well it faces the target decides how much of the push goes forward.
    const QcVec3 towards = to.normalized();
    const QcVec3 ahead = facing(motion.yaw);
    const QcVec3 faced = QcVec3{ahead.x, next.velocity.y, ahead.z}.normalized();
    const double aligned = std::max((faced.dot(towards) + 0.5) / 1.5, 0.0);
    if (std::abs(to.x) > 1e-5 || std::abs(to.z) > 1e-5) {
        const double goal = qRadiansToDegrees(std::atan2(to.x, -to.z));
        const double turn = std::clamp(wrapped(goal - motion.yaw), -maxTurn, maxTurn);
        const double speed = std::hypot(motion.velocity.x, motion.velocity.z);
        next.yawSpeed = motion.yawSpeed * 0.8 + turn * turnRate(speed, turning);
        next.yaw = wrapped(motion.yaw + next.yawSpeed * 0.1);
    }
    const double near = 2.0 / (to.dot(to) + 1.0);
    next.velocity += facing(next.yaw) * (forwardPush * (aligned * near + (1.0 - near)));
    next.feet = motion.feet + next.velocity;

    // Sideways it keeps more of its speed the better it flies where it faced.
    const double drag = 0.8 + 0.15 * (next.velocity.normalized().dot(faced) + 1.0) / 2.0;
    next.velocity = {next.velocity.x * drag, next.velocity.y * riseKeep, next.velocity.z * drag};
    return next;
}

QcVec3 nodeOffset(int node)
{
    // The role model's rings: 2 (-pi + step * i) for the angle, floored positions.
    static constexpr std::array<double, 3> radius{60.0, 40.0, 20.0};
    static constexpr std::array<double, 3> above{5.0, 15.0, 5.0};
    const int ring = ringOf(node);
    const auto [first, count] = ringNodes(ring);
    const double angle = 2.0 * (-std::numbers::pi + std::numbers::pi / count * (node - first));
    const auto r = static_cast<std::size_t>(ring);
    return {std::floor(radius[r] * std::cos(angle)), above[r], std::floor(radius[r] * std::sin(angle))};
}

int closestNode(const QList<QcVec3> &nodes, const QcVec3 &point, int first)
{
    int best = first;
    double bestDistance = std::numeric_limits<double>::max();
    for (int node = first; node < nodes.size(); ++node) {
        const double distance = (nodes[node] - point).length();
        if (distance < bestDistance) {
            best = node;
            bestDistance = distance;
        }
    }
    return best;
}

QList<int> pathBetween(const QList<QcVec3> &nodes, int from, int to)
{
    if (from == to || adjacent(from, to) || to >= nodes.size() || from >= nodes.size()) {
        return {to};
    }
    // Inwards to the inner ring, then out again towards the end.
    QList<int> path;
    const auto add = [&path, from](int node) {
        if (node != from && (path.isEmpty() || path.last() != node)) {
            path.append(node);
        }
    };
    int at = from;
    for (int ring = ringOf(from) + 1; ring <= 2; ++ring) {
        at = nearestOn(nodes, ring, nodes[at]);
        add(at);
    }
    for (int ring = 1; ring > ringOf(to); --ring) {
        add(nearestOn(nodes, ring, nodes[to]));
    }
    add(to);
    return path;
}

} // namespace QcDragonFlight
