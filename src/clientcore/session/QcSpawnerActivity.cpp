// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/session/QcSpawnerActivity.h"

#include <algorithm>
#include <cmath>

QcSpawnerActivity::QcSpawnerActivity(quint32 seed)
    : m_random(seed)
{
}

bool QcSpawnerActivity::isActive(QcBlockPos pos, double range, const QcVec3 &player)
{
    const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
    return (player - centre).length() <= range;
}

double QcSpawnerActivity::spinStep(quint32 delay)
{
    return spinDividend / (static_cast<double>(delay) + spinDelayOffset);
}

double QcSpawnerActivity::yawAt(const Spawner &spawner, double alpha)
{
    const double spin = spawner.previousSpin + (spawner.spin - spawner.previousSpin) * std::clamp(alpha, 0.0, 1.0);
    return std::fmod(spin * drawnTurn, 360.0);
}

void QcSpawnerActivity::show(const QcMsg::SpawnerDisplay &display)
{
    if (display.mob < 0) {
        m_spawners.remove(display.pos);
        return;
    }

    const auto it = m_spawners.find(display.pos);
    if (it == m_spawners.end()) {
        // Spawners do not all start at the same turn.
        const double start = static_cast<double>((display.pos.x * 37 + display.pos.z * 11) % 36);
        m_spawners.insert(display.pos, {display.mob, display.delay, display.range, start, start, false});
    } else {
        it->mob = display.mob;
        it->delay = display.delay;
        it->range = display.range;
    }
    puff(display.pos, display.spawned);
}

void QcSpawnerActivity::tick(const std::optional<QcVec3> &player)
{
    setTickCount(tickCount() + 1);
    m_emissions.removeIf([this](const Emission &emission) { return emission.tick + keptTicks <= tickCount(); });

    for (auto it = m_spawners.begin(); it != m_spawners.end(); ++it) {
        Spawner &spawner = it.value();
        spawner.active = player && isActive(it.key(), spawner.range, *player);
        spawner.previousSpin = spawner.spin;
        if (!spawner.active) {
            continue;
        }
        emitInside(it.key());
        if (spawner.delay > 0) {
            --spawner.delay;
        }
        spawner.spin += spinStep(spawner.delay);
        // Both turns wrap together so the frames between them turn on, not back.
        if (spawner.spin >= 360.0) {
            spawner.spin -= 360.0;
            spawner.previousSpin -= 360.0;
        }
    }
}

QList<QcSpawnerActivity::Emission> QcSpawnerActivity::since(quint64 serial) const
{
    if (m_emissions.isEmpty() || m_emissions.constLast().serial < serial) {
        return m_emissions;
    }
    QList<Emission> newer;
    for (const Emission &emission : m_emissions) {
        if (emission.serial > serial) {
            newer.append(emission);
        }
    }
    return newer;
}

void QcSpawnerActivity::removeChunk(QcChunkPos pos)
{
    m_spawners.removeIf([pos](const auto &spawner) { return spawner.key().chunk() == pos; });
}

void QcSpawnerActivity::emitAt(QcParticleKind kind, const QcVec3 &position)
{
    m_emissions.append({++m_serial, tickCount(), kind, position});
}

void QcSpawnerActivity::emitInside(QcBlockPos pos)
{
    // One smoke and one flame at the same random point inside the block, as the role model's
    // spawner gives off each tick.
    const QcVec3 point{pos.x + unit(), pos.y + unit(), pos.z + unit()};
    emitAt(QcParticleKind::Smoke, point);
    emitAt(QcParticleKind::Flame, point);
}

void QcSpawnerActivity::puff(QcBlockPos pos, int creatures)
{
    const QcVec3 centre{pos.x + 0.5, pos.y + 0.5, pos.z + 0.5};
    for (int i = 0; i < creatures * puffParticles; ++i) {
        const QcVec3 point = centre + QcVec3{unit() - 0.5, unit() - 0.5, unit() - 0.5} * (2.0 * puffReach);
        emitAt(QcParticleKind::Smoke, point);
        emitAt(QcParticleKind::Flame, point);
    }
}
