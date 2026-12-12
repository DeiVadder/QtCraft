// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "common/gameplay/QcHiveBees.h"

#include <algorithm>

bool QcHiveData::fitsLimits(qsizetype maxName) const
{
    const auto fits = [maxName](const QcHiveBee &bee) { return bee.name.size() <= maxName && bee.health > 0.0 && bee.growUp >= 0.0; };
    return honeyLevel >= 0 && honeyLevel <= maxHoney && bees.size() <= maxBees && std::ranges::all_of(bees, fits);
}

void QcHiveData::write(QDataStream &stream) const
{
    stream << static_cast<quint8>(honeyLevel) << static_cast<quint8>(bees.size());
    for (const QcHiveBee &bee : bees) {
        stream << bee.pollen << bee.health << bee.growUp << static_cast<qint32>(bee.ticksInHive) << static_cast<qint32>(bee.minTicks) << bee.name;
    }
}

std::optional<QcHiveData> QcHiveData::read(QDataStream &stream, qsizetype maxName)
{
    quint8 level = 0;
    quint8 count = 0;
    stream >> level >> count;
    if (count > maxBees) {
        return std::nullopt;
    }
    QcHiveData hive;
    hive.honeyLevel = level;
    for (quint8 i = 0; i < count && stream.status() == QDataStream::Ok; ++i) {
        QcHiveBee bee;
        qint32 inside = 0;
        qint32 least = 0;
        stream >> bee.pollen >> bee.health >> bee.growUp >> inside >> least >> bee.name;
        bee.ticksInHive = inside;
        bee.minTicks = least;
        hive.bees.append(bee);
    }
    if (stream.status() != QDataStream::Ok || !hive.fitsLimits(maxName)) {
        return std::nullopt;
    }
    return hive;
}
