// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockFace.h"
#include "common/geometry/QcBlockPos.h"

#include <QHash>
#include <QList>

#include <functional>
#include <optional>

/*! \brief How a chorus plant grows (decision E-1360), as in the role model: one random tick of a
    flower (growFlower(), \c {ChorusFlowerBlock.randomTick}) and a whole plant as the world
    generator grows it (growPlant(), \c {ChorusFlowerBlock.generatePlant}), the same rules for the
    server and the generator.

    The sketch reads the world through a Look and keeps what it grows on top of it, so each step
    sees the cells the steps before it changed, as the role model's world does. What it grew is in
    grown(), one entry per cell in the order the cells were first changed; the caller turns them
    into blocks. Random numbers come from a Draw, so the server's random ticks and the generator's
    seeded plants share the rules. */
class QcChorusSketch
{
public:
    /*! \brief What a cell holds for a chorus plant. */
    enum class Cell : quint8 {
        /*! Air: room to grow. */
        Empty,
        /*! A stem of the plant. */
        Stem,
        /*! A flower of the plant. */
        Flower,
        /*! The ground the plant grows on (end stone). */
        Ground,
        /*! Anything else, also a cell of a chunk that is not loaded. */
        Other,
    };

    /*! \brief A cell the sketch changed: a stem, or a flower of \c {age} (0 to
        QcChorusDefinition::deadAge). \qcfields */
    struct Grown
    {
        QcBlockPos pos;
        Cell cell = Cell::Stem;
        int age = 0;
    };

    /*! Reads the cell at a position of the world. */
    using Look = std::function<Cell(QcBlockPos pos)>;
    /*! Draws a whole number from 0 to below \a bound (at least 1). */
    using Draw = std::function<int(int bound)>;

    /*! The oldest age of a flower: it grows no more. */
    static constexpr int deadAge = 5;
    /*! How far the generator's plants reach from their first stem: less than this many blocks
        along x and z (the role model's 8). */
    static constexpr int generatedSpread = 8;

    /*! Starts a sketch on the world that \a look reads. */
    explicit QcChorusSketch(Look look);

    /*! Returns what the cell at \a pos holds now, with what the sketch grew. */
    [[nodiscard]] Cell at(QcBlockPos pos) const;
    /*! Returns the cells the sketch changed. */
    [[nodiscard]] const QList<Grown> &grown() const { return m_grown; }

    /*! Runs one random tick of the flower of \a age at \a flower, drawing from \a draw: it grows
        up, branches out to the sides or dies (age deadAge). Nothing happens while the cell
        above is not empty or above the world, or when the flower is dead already. */
    void growFlower(QcBlockPos flower, int age, const Draw &draw);
    /*! Grows a whole plant with its first stem at \a origin, drawing from \a draw: columns of one
        to four stems (one more at the bottom), up to four storeys of branches, a dead flower at
        each end that grows no further, nothing farther than \a spread from \a origin. */
    void growPlant(QcBlockPos origin, const Draw &draw, int spread = generatedSpread);

private:
    // Sets the cell at `pos`; a flower of `age`.
    void place(QcBlockPos pos, Cell cell, int age = 0);
    // Whether the four cells beside `pos` are empty, but for the one across `except`.
    [[nodiscard]] bool emptyAround(QcBlockPos pos, std::optional<QcBlockFace> except = std::nullopt) const;
    // The stems right below a flower that stands on its plant: how many (one to five) and whether
    // the ground lies right under them.
    struct StemRun
    {
        int height = 0;
        bool rooted = false;
    };
    [[nodiscard]] StemRun stemBelow(QcBlockPos flower) const;
    // Whether the flower at `flower` grows up: on the ground, in the air, or on a stem short enough.
    [[nodiscard]] bool growsUp(QcBlockPos flower, StemRun stems, const Draw &draw) const;
    // One branch of a generated plant from `branch`, its `storey` counted from the first.
    void growBranch(QcBlockPos branch, const Draw &draw, QcBlockPos origin, int spread, int storey);

    Look m_look;
    QList<Grown> m_grown; // NOLINT(qc-member-access): changed only in place(), read through at() and grown()
    // Index into m_grown by cell.
    QHash<QcBlockPos, qsizetype> m_index; // NOLINT(qc-member-access): kept in step with m_grown in place(), read in at()
};
