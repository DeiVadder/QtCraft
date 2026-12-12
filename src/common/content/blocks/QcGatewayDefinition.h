// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

#include <optional>

struct QcJsonFieldReader;

/*! \brief An end gateway (a block's \c {"gateway"}, decision E-1381; the role model's end
    gateway): whoever enters it goes to its far end, which it finds or makes the first time; a
    gateway it makes there stands in a \c {frame} of that block, and where it finds no land it
    makes a small island of the block \c {island}. Server side only. \qcfields */
struct QcGatewayDefinition
{
    QString frame;
    QString island;
    bool operator==(const QcGatewayDefinition &) const = default;

    /*! Returns the gateway in the object \c {"gateway"} of the block \a reader reads, with names of
        the pack \a packNamespace; none without one. Both names are needed. */
    [[nodiscard]] static std::optional<QcGatewayDefinition> parse(QcJsonFieldReader &reader, const QString &packNamespace);
};
