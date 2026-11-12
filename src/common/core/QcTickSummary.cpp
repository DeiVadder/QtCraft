// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/core/QcTickSummary.h"

#include <QStringList>

using namespace Qt::StringLiterals;

QString QcTickSummary::phasePairs() const
{
    QStringList pairs;
    for (int phase = 0; phase < QcTickPhases::count; ++phase) {
        const auto index = static_cast<std::size_t>(phase);
        const QLatin1StringView id(QcTickPhases::ids[index]);
        pairs.append(u"tick_%1_avg_ms=%2"_s.arg(id).arg(phaseAverageMs[index], 0, 'f', 4));
        pairs.append(u"tick_%1_max_ms=%2"_s.arg(id).arg(phaseWorstMs[index], 0, 'f', 3));
    }
    return pairs.join(u' ');
}
