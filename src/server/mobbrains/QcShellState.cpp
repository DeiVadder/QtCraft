// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/mobbrains/QcShellState.h"

#include "common/content/mobs/QcShellDefinition.h"

#include <QRandomGenerator>

void QcShellState::peek(const QcShellDefinition &shell, double seconds, QRandomGenerator &random)
{
    if (peekSeconds > 0.0) {
        peekSeconds -= seconds;
        if (peekSeconds <= 0.0) {
            wants = 0.0;
        }
        return;
    }
    wants = 0.0;
    if (random.generateDouble() < shell.peekChance * seconds) {
        wants = shell.peekShare;
        peekSeconds = shell.minPeekSeconds + random.generateDouble() * (shell.maxPeekSeconds - shell.minPeekSeconds);
    }
}
