// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// The small creatures in the monster spawners of QcEntityFrameBuilder (decisions E-520, E-1451).

#include "app/rendering/QcEntityFrameBuilder.h"

#include "app/session/QcSessionParts.h"
#include "clientcore/effects/QcSpawnerActivity.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcContentRegistry.h"

#include <algorithm>

void QcEntityFrameBuilder::appendSpawners(QcEntityMesh &mesh, const EntityFrame &frame)
{
    // Only spawners this near are drawn: the creature is small, and a world may hold many.
    constexpr double drawDistance = 48.0;
    // The creature fits into this much of the cage.
    constexpr double fit = 0.55;

    const QcClientSession &session = *m_parts.session;
    const QcVec3 viewer = session.playerMotion().position;
    const QHash<QcBlockPos, QcSpawnerActivity::Spawner> &spawners = session.worldMirror().extras().spawners();
    for (auto it = spawners.cbegin(); it != spawners.cend(); ++it) {
        const QcBlockPos pos = it.key();
        const QcVec3 feet{pos.x + 0.5, pos.y + 0.18, pos.z + 0.5};
        const QcCreatureKindId type{it->mob};
        if (!frame.content.mobs().contains(type) || (feet - viewer).length() > drawDistance) {
            continue;
        }
        const QcMobDefinition &kind = frame.content.mobs()[type];
        QcClientEntity shown;
        // An id no entity of the server has (the capes follow entities by id).
        shown.id = 0xff000000u | (static_cast<quint32>(qHash(pos)) & 0x00ffffffu);
        shown.kind = QcEntityKind::Creature;
        shown.creatureType = type;
        shown.position = feet;
        shown.previousPosition = feet;
        // A working spawner turns its creature, the faster the nearer its next cycle; an idle
        // one holds it still (decision E-1451).
        shown.yaw = static_cast<float>(QcSpawnerActivity::yawAt(*it, frame.alpha));
        shown.previousYaw = shown.yaw;
        appendCreature(mesh, shown, frame, std::min(1.0, fit / std::max({kind.height, kind.width, 0.1})));
    }
}
