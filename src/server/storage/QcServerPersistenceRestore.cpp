// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

// What QcServerPersistence restores of a dimension beside its chunks: its villages, the portals it
// knows and its dragon fight; a damaged file of them is kept aside with a warning.

#include "server/storage/QcServerPersistence.h"

#include "server/bosses/QcServerDragonFight.h"
#include "server/core/QcServerState.h"
#include "server/storage/QcSaveFile.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

using namespace Qt::StringLiterals;

std::optional<quint64> QcServerPersistence::restoreVillages(const QcWorldStorage &storage)
{
    QcVillages &villages = m_state.world().villages();
    const QcVillages::Limits &limits = villages.limits();
    // A plan never leaves its region, and a village grows (decision E-490) at most to limits.extent.
    const int extent = std::max(m_state.content().villageCatalog().settings().spacing, limits.extent);
    const QcVillage::ReadLimits read{extent, limits.beds, limits.workstations};
    const QcResult<QList<QcVillage>> stored = storage.readVillages(read);
    if (stored) {
        villages.restore(*stored);
        return villages.changes();
    }

    // The villages follow from the generator's plans again as their chunks load; what only the file
    // knew (claims, population) starts over. The next save writes a new file.
    villages.restore({});
    const QString path = QDir(storage.directory()).filePath(QString::fromLatin1(QcWorldStorage::villagesFileName));
    const QString copy = QcSaveFile::keepAside(path);
    if (copy.isEmpty()) {
        noteWarnings({u"%1; the villages start anew from the world generator, and the file could not be kept aside: the next save replaces it"_s.arg(
            stored.error())});
        return std::nullopt;
    }
    QFile::remove(path);
    noteWarnings({u"%1; the villages start anew from the world generator, the damaged file was kept as %2"_s.arg(stored.error(),
                                                                                                               QFileInfo(copy).fileName())});
    return std::nullopt;
}

void QcServerPersistence::restoreGateways(const QString &directory)
{
    const QcResult<QHash<QcBlockPos, QcBlockPos>> gateways = QcGatewayLinks::read(directory);
    if (gateways) {
        m_state.current().gateways().restore(*gateways);
        return;
    }
    // The end gateways find or make their far ends again as they are used (decision E-1381); the
    // file is kept aside, so that the next save does not replace links unnoticed.
    const QString copy = QcSaveFile::keepAside(QDir(directory).filePath(QString::fromLatin1(QcGatewayLinks::fileName)));
    if (copy.isEmpty()) {
        noteWarnings({u"%1; the end gateways of the dimension find their far ends again as they are used, and the file could not be kept aside: the next save replaces it"_s.arg(
            gateways.error())});
        return;
    }
    noteWarnings({u"%1; the end gateways of the dimension find their far ends again as they are used, the damaged file was kept as %2"_s.arg(
        gateways.error(), QFileInfo(copy).fileName())});
}

void QcServerPersistence::restorePortals(const QString &directory)
{
    restoreGateways(directory);
    const QcResult<QList<QcPortalIndex::Entry>> stored = QcPortalIndex::read(directory);
    if (stored) {
        m_state.current().portals().restore(*stored);
        return;
    }
    // Portals light again and are found again as they are used; the next save writes a new file.
    noteWarnings({u"%1; the portals of the dimension are found again as they are used"_s.arg(stored.error())});
}

void QcServerPersistence::restoreFight(const QString &directory)
{
    const QcResult<QcDragonFight::State> stored = QcDragonFight::read(directory);
    if (stored) {
        m_state.current().fight().restore(*stored);
        return;
    }
    // The file is kept aside, so that a fight that began does not begin again unnoticed.
    const QString path = QDir(directory).filePath(QString::fromLatin1(QcDragonFight::fileName));
    const QString copy = QcSaveFile::keepAside(path);
    // Like the role model's state scanning: begun, and won when the exit portal stands open; the
    // fight finds its dragon again among the creatures (QcServerDragonFight::track).
    const bool open = QcServerDragonFight::portalOpen(m_state);
    m_state.current().fight().restore({.begun = true, .everBeaten = open, .beaten = open, .dragon = 0});
    const QString outcome = open ? u"won"_s : u"not won"_s;
    if (copy.isEmpty()) {
        noteWarnings({u"%1; the dragon fight counts as begun and %2, and the file could not be kept aside: the next save replaces it"_s.arg(
            stored.error(), outcome)});
        return;
    }
    noteWarnings({u"%1; the dragon fight counts as begun and %2, the damaged file was kept as %3"_s.arg(stored.error(), outcome, QFileInfo(copy).fileName())});
}
