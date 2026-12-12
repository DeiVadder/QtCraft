// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDataStream>
#include <QList>
#include <QString>

#include <optional>

/*! \brief A bee resting in a nest or hive (decisions E-1281, E-1283): what is left of the creature
    while it is inside, and how long it has been in there.

    The reference keeps the whole creature; this keeps what a bee needs when it comes out again:
    whether it brings pollen (a bee with pollen raises the honey level when it leaves), its health,
    how long a young one still needs to grow up and the name a name tag gave it. \qcfields */
struct QcHiveBee
{
    bool pollen = false;
    double health = 10.0;
    double growUp = 0.0;
    int ticksInHive = 0;
    int minTicks = 600;
    QString name = {};

    bool operator==(const QcHiveBee &) const = default;
};

/*! \brief What a nest or hive holds besides its block state (decision E-1283): its honey level
    and the bees inside. An item taken with silk touch carries it (QcItemData::hive); placed
    again, the block gets the level and the bees back. \qcfields */
struct QcHiveData
{
    /*! The highest honey level (the block's \c {honey_level}). \qcshared */
    static constexpr int maxHoney = 5;
    /*! The most bees one hive holds, of every kind of hive; the block data may allow fewer
        (QcBlockDefinition::hiveBees). */
    static constexpr int maxBees = 8;

    int honeyLevel = 0;
    QList<QcHiveBee> bees;

    /*! Returns whether it holds no honey and no bee: an item without it is the same. */
    bool isEmpty() const { return honeyLevel == 0 && bees.isEmpty(); }
    /*! Returns whether it keeps the limits every reader checks: a honey level of 0 to maxHoney,
        at most maxBees bees, each with a name of at most \a maxName characters. */
    bool fitsLimits(qsizetype maxName) const;
    /*! Writes it to \a stream, on the wire and in saves: the honey level (quint8), the number of
        bees (quint8), then of each bee its pollen (bool), health and growing time (double), ticks
        inside and least ticks (qint32) and name. */
    void write(QDataStream &stream) const;
    /*! Returns what write() wrote to \a stream; none when it breaks the limits (fitsLimits() with
        \a maxName). */
    [[nodiscard]] static std::optional<QcHiveData> read(QDataStream &stream, qsizetype maxName);
    bool operator==(const QcHiveData &) const = default;
};
