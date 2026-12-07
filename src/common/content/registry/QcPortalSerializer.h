// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/dimensions/QcPortalDefinition.h"
#include "common/core/QcResult.h"

#include <QDataStream>
#include <QList>

class QcContentRegistry;

/*! \brief The portals in the content sync (QcContentSerializer, decision E-1201): what the
    client's hand needs to tell an insert from a throw (names, dimensions, frame and portal
    block, insert, trigger); shape, link, waits and sounds stay on the server.

    Reading checks the bounds of names and the trigger. */
namespace QcPortalSerializer {

/*! Writes \a portals to \a stream. */
void write(QDataStream &stream, const QList<QcPortalDefinition> &portals);
/*! Reads the portals from \a stream and adds them to \a registry. Returns an error for a
    corrupt or implausible table. */
[[nodiscard]] QcStatus read(QDataStream &stream, QcContentRegistry &registry);

} // namespace QcPortalSerializer
