// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "clientcore/screens/QcClientGrindstone.h"

bool QcClientGrindstone::sameState(const QcMsg::GrindstoneState &a, const QcMsg::GrindstoneState &b) const
{
    return a.top == b.top && a.bottom == b.bottom && a.output == b.output;
}

bool QcClientGrindstone::grind()
{
    if (state().output.isEmpty()) {
        return false;
    }
    return sendWhileOpen(QcMsg::GrindItem{state().output});
}
