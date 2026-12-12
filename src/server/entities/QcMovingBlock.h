// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/blocks/QcBlockDefinition.h"
#include "common/geometry/QcBlockPos.h"
#include "server/entities/QcEntity.h"

/*! \brief A block sliding where a piston moved it, as the clients see it (decisions E-337,
    E-364): the world holds the block at \c {to} already; the entity only shows the slide
    (QcMovingBlocks). */
struct QcMovingBlock : QcEntity
{
    /*! The kind of every entity of this type (QcEntity::as). */
    static constexpr QcEntityKind entityKind = QcEntityKind::MovingBlock;

    QcMovingBlock()
        : QcEntity(QcEntityKind::MovingBlock)
    {
    }

    /*! The block that slides. */
    QcBlockId block = qcAirBlockId;
    /*! The cell it slides from and the cell it slides to. \qcshared */
    QcBlockPos from;
    QcBlockPos to;
    /*! The tick the slide began. */
    quint64 start = 0;
};
