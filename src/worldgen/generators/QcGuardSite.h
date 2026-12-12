// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/structures/QcStructureDefinition.h"
#include "common/geometry/QcBlockBox.h"
#include "common/geometry/QcBlockPos.h"
#include "worldgen/structures/QcStructurePlacement.h"
#include "worldgen/terrain/QcNoise.h"

#include <QList>

#include <algorithm>

/*! \brief A zone of a placed structure whose guardians come back by themselves (decision E-591):
    the desert temple's cellar and its sand golem.

    The world generator names the zones near a place (QcWorldGenerator::structureSitesNear) from
    its plans alone, so they need no saving; the server keeps their cooldowns while it runs
    (QcGuardians). */
struct QcGuardSite
{
    /*! The same for the same zone in every session: from its corner and its creature's name. */
    quint64 id = 0;
    /*! The zone in world cells, both corners inside. */
    QcBlockBox box;
    /*! The structure's rule with \c {from} and \c {to} as written (local). */
    QcStructureDefinition::Guardian rule;

    /*! Returns whether \a pos lies in the zone. */
    bool contains(QcBlockPos pos) const { return box.contains(pos); }

    /*! Returns the guardian zones of \a placement, a placed copy of a structure. */
    static QList<QcGuardSite> of(const QcStructurePlacement &placement)
    {
        QList<QcGuardSite> sites;
        for (const QcStructureDefinition::Guardian &rule : placement.structure().guardians) {
            const QcBlockPos a = placement.toWorld(rule.from);
            const QcBlockPos b = placement.toWorld(rule.to);
            QcGuardSite site;
            site.box.low = {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)};
            site.box.high = {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)};
            site.id = qcMixSeed(qcMixSeed(qcMixSeed(qcNameSalt(rule.mob), static_cast<quint32>(site.box.low.x)),
                static_cast<quint32>(site.box.low.y)), static_cast<quint32>(site.box.low.z));
            site.rule = rule;
            sites.append(site);
        }
        return sites;
    }
};
