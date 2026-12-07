// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcWorldConstants.h"

#include <QTypeInfo>
#include <QtGlobal>

#include <compare>

/*! \brief Horizontal position of a chunk column, in chunks. */
struct QcChunkPos
{
    /*! East (+) and west (-), in chunks. */
    int x = 0;
    /*! South (+) and north (-), in chunks. */
    int z = 0;

    auto operator<=>(const QcChunkPos &) const = default;

    /*! Returns the x of the chunk's west-most column: \c {x * QcWorld::chunkSize}. */
    constexpr int blockX() const { return x * QcWorld::chunkSize; }
    /*! Returns the z of the chunk's north-most row: \c {z * QcWorld::chunkSize}. */
    constexpr int blockZ() const { return z * QcWorld::chunkSize; }

    /*! Returns whether the chunk lies within the technical bound of the world
        (QcWorld::maxHorizontalChunk, decision E-883); the server loads, generates and saves no
        chunk beyond it. */
    constexpr bool isInsideWorld() const
    {
        return x >= -QcWorld::maxHorizontalChunk && x <= QcWorld::maxHorizontalChunk && z >= -QcWorld::maxHorizontalChunk
               && z <= QcWorld::maxHorizontalChunk;
    }
};

Q_DECLARE_TYPEINFO(QcChunkPos, Q_PRIMITIVE_TYPE);

/*! Returns the hash of \a pos for QHash, mixed with \a seed. */
size_t qHash(QcChunkPos pos, size_t seed = 0) noexcept;

/*! Returns the Chebyshev distance between \a a and \a b in chunks, used for view-distance rings. */
int qcChunkDistance(QcChunkPos a, QcChunkPos b);
