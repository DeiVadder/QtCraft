// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/geometry/QcBlockPos.h"

#include <QString>
#include <QStringView>

#include <array>

/*! \brief Six axis-aligned block faces.

    The order is part of the content format (face texture arrays). */
enum class QcBlockFace : quint8 {
    /*! +X */
    East,
    /*! -X */
    West,
    /*! +Y */
    Up,
    /*! -Y */
    Down,
    /*! +Z */
    South,
    /*! -Z */
    North
};

/*! The number of faces. */
inline constexpr int qcBlockFaceCount = 6;

/*! All faces in the order of the enum. */
inline constexpr std::array<QcBlockFace, qcBlockFaceCount> qcAllBlockFaces = {
    QcBlockFace::East, QcBlockFace::West, QcBlockFace::Up, QcBlockFace::Down, QcBlockFace::South, QcBlockFace::North};

/*! The four horizontal faces clockwise seen from above, starting in the north: north, east,
    south, west (the role model's order of horizontal directions; decision E-1648). */
inline constexpr std::array<QcBlockFace, 4> qcHorizontalFaces = {QcBlockFace::North, QcBlockFace::East, QcBlockFace::South, QcBlockFace::West};

/*! The direction names of qcHorizontalFaces in the same order: "north", "east", "south" and
    "west", the values of a block's \c {facing} and \c {attach} states. */
inline constexpr std::array<QStringView, 4> qcHorizontalFaceNames = {u"north", u"east", u"south", u"west"};

/*! Returns qcHorizontalFaceNames as strings, made once. */
inline const std::array<QString, 4> &qcHorizontalFaceNameStrings()
{
    static const std::array<QString, 4> names{qcHorizontalFaceNames[0].toString(), qcHorizontalFaceNames[1].toString(),
                                              qcHorizontalFaceNames[2].toString(), qcHorizontalFaceNames[3].toString()};
    return names;
}

/*! \brief The step from a block to its neighbour across one face, in blocks. \qcfields */
struct QcFaceOffset
{
    int dx = 0;
    int dy = 0;
    int dz = 0;
};

/*! Returns the step across \a face: East = +X, Up = +Y, South = +Z. */
constexpr QcFaceOffset qcFaceOffset(QcBlockFace face)
{
    switch (face) {
    case QcBlockFace::East:
        return {1, 0, 0};
    case QcBlockFace::West:
        return {-1, 0, 0};
    case QcBlockFace::Up:
        return {0, 1, 0};
    case QcBlockFace::Down:
        return {0, -1, 0};
    case QcBlockFace::South:
        return {0, 0, 1};
    case QcBlockFace::North:
        return {0, 0, -1};
    }
    return {};
}

/*! Returns the face opposite \a face. */
constexpr QcBlockFace qcOppositeFace(QcBlockFace face)
{
    switch (face) {
    case QcBlockFace::East:
        return QcBlockFace::West;
    case QcBlockFace::West:
        return QcBlockFace::East;
    case QcBlockFace::Up:
        return QcBlockFace::Down;
    case QcBlockFace::Down:
        return QcBlockFace::Up;
    case QcBlockFace::South:
        return QcBlockFace::North;
    case QcBlockFace::North:
        return QcBlockFace::South;
    }
    return face;
}

/*! Returns the block next to \a pos across \a face. */
constexpr QcBlockPos qcNeighbour(QcBlockPos pos, QcBlockFace face)
{
    const QcFaceOffset offset = qcFaceOffset(face);
    return {pos.x + offset.dx, pos.y + offset.dy, pos.z + offset.dz};
}
