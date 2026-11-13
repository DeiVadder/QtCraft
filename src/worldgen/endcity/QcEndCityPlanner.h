// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "worldgen/endcity/QcEndCityPiece.h"

#include <QList>

#include <optional>

/*! \brief Grows the pieces of one end city from its first house (decision E-1371), as the role
    model's end city pieces do: the first house of three floors with a tower on its roof, and from
    there, recursively, towers with bridges or a fat tower on top, bridges that climb to further
    houses (or end at the city's one ship), fat towers with bridges from their storeys, up to a
    depth of maxDepth.

    Each group of pieces a step adds is taken only when its first piece that overlaps an earlier
    piece of its step belongs to its parent's group, as in the role model; a group that is not
    taken leaves no piece. Every draw comes from the seed, one after the other, so the same seed
    and start always give the same city. Not thread-safe: one planner per city. */
class QcEndCityPlanner
{
public:
    /*! The pieces of a city in the order they are built (a later piece overwrites an earlier
        one). */
    using Pieces = QList<QcEndCityPiece>;

    /*! The deepest step of the recursion (the role model's 8). */
    static constexpr int maxDepth = 8;

    /*! Builds a planner whose draws follow \a seed. */
    explicit QcEndCityPlanner(quint64 seed);

    /*! Returns the pieces of the city whose first house stands at \a start, turned \a turns
        quarter turns clockwise. */
    [[nodiscard]] Pieces plan(QcBlockPos start, int turns);

private:
    // The four kinds of steps of the role model's generators.
    enum class Step : quint8 { House, Tower, Bridge, FatTower };

    // The pieces `step` makes at `stepDepth` from `parent` (a house at `offset` from it), with their
    // group taken; none when the step fails or overlaps a piece of `existing` it may not.
    [[nodiscard]] std::optional<Pieces> children(Step step, int stepDepth, const QcEndCityPiece &parent, QcBlockPos offset, const Pieces &existing);
    [[nodiscard]] std::optional<Pieces> house(const QcEndCityPiece &parent, QcBlockPos offset);
    [[nodiscard]] std::optional<Pieces> tower(const QcEndCityPiece &parent);
    [[nodiscard]] std::optional<Pieces> bridge(const QcEndCityPiece &parent);
    [[nodiscard]] Pieces fatTower(const QcEndCityPiece &parent);
    // The bridges of a tower or fat tower storey `from`, leaving it at `exits` (turn, offset).
    [[nodiscard]] Pieces bridgesFrom(const QcEndCityPiece &from, const QList<std::pair<int, QcBlockPos>> &exits, const Pieces &existing);
    // A piece of `kind` at `offset` from `parent` (turned as the parent), turned `extraTurns`
    // further, made at the current depth.
    [[nodiscard]] QcEndCityPiece next(const QcEndCityPiece &parent, QcBlockPos offset, QcEndCityPiece::Kind kind, int extraTurns = 0) const;
    // The next draw below `bound`, a coin and a group number.
    [[nodiscard]] int below(int bound);
    [[nodiscard]] bool coin() { return below(2) == 1; }
    [[nodiscard]] qint32 groupNumber();

    // The depth of the step being planned.
    [[nodiscard]] int depth() const { return m_depth; }
    void setDepth(int value) { m_depth = value; }
    // Whether the city has its ship already (only one per city).
    [[nodiscard]] bool shipMade() const { return m_shipMade; }
    void setShipMade(bool made) { m_shipMade = made; }

    quint64 m_seed = 0;
    quint64 m_drawn = 0;
    // The depth of the step being made.
    int m_depth = 0;
    // Whether the city has its ship (at most one, as in the role model).
    bool m_shipMade = false;
};
