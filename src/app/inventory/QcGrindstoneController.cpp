// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/inventory/QcGrindstoneController.h"

#include "app/debug/QcAppLogging.h"
#include "app/session/QcSessionParts.h"
#include "clientcore/session/QcClientSession.h"

QcGrindstoneController::QcGrindstoneController(const QcSessionParts &parts, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
{
}

bool QcGrindstoneController::isOpen() const
{
    return m_parts.session && m_parts.session->grindstone().isOpen();
}

void QcGrindstoneController::grind() const
{
    if (!isOpen() || !hasOutput()) {
        qCWarning(lcGame) << "Grindstone: nothing to take (open" << isOpen() << "output" << hasOutput() << ")";
        return;
    }
    m_parts.session->grindstone().grind();
}

void QcGrindstoneController::update()
{
    setHasOutput(isOpen() && !m_parts.session->grindstone().state().output.isEmpty());
    emit changed();
}
