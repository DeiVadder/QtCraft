// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"
#include "common/geometry/QcBlockPos.h"

#include <QByteArray>
#include <QHash>
#include <QString>

#include <optional>

/*! \brief Where the end gateways of a dimension lead (decision E-1381; the role model's exit
    portal of an end gateway's block entity): each known gateway cell with the cell of the
    gateway at its far end, kept in gateways.json in the directory of the dimension.

    A gateway learns its far end the first time someone enters it (QcServerGateways), and the far
    end leads back to it. Lives in the server's thread with its QcServerDimension. */
class QcGatewayLinks
{
public:
    /*! The file name in the directory of the dimension. */
    static constexpr auto fileName = "gateways.json";
    /*! The version of gateways.json this version writes; a newer one is refused. */
    static constexpr int fileVersion = 1;
    /*! The most links a file may hold (the twenty gateways and their far ends, with room for
        those of a game master). */
    static constexpr int maxLinks = 4096;

    /*! Returns the far end of the gateway at \a gateway; none while it does not know one. */
    [[nodiscard]] std::optional<QcBlockPos> exitOf(QcBlockPos gateway) const;
    /*! Returns whether a gateway without a link could get one with its far end: the file
        holds at most maxLinks. */
    [[nodiscard]] bool hasRoom() const { return links().size() + 2 <= maxLinks; }
    /*! Notes \a exit as the far end of the gateway at \a gateway; refused (with a warning) when
        maxLinks are known. */
    void link(QcBlockPos gateway, QcBlockPos exit);
    /*! Returns every link, by gateway cell. */
    [[nodiscard]] const QHash<QcBlockPos, QcBlockPos> &links() const { return m_links; }
    /*! Returns how often the links changed since the start, for whether to save them. */
    [[nodiscard]] quint64 changes() const { return m_changes; }

    /*! Replaces the links with \a read (a dimension that opens); no change to save. */
    void restore(const QHash<QcBlockPos, QcBlockPos> &read);
    /*! Returns the contents of gateways.json. */
    [[nodiscard]] QByteArray bytes() const;
    /*! Returns the links in the gateways.json \a bytes; an error for a file that is no JSON
        object of this kind. */
    [[nodiscard]] static QcResult<QHash<QcBlockPos, QcBlockPos>> fromBytes(const QByteArray &bytes);
    /*! Returns the links in the gateways.json in \a directory; none without error when there is
        none. */
    [[nodiscard]] static QcResult<QHash<QcBlockPos, QcBlockPos>> read(const QString &directory);

private:
    void changed() { ++m_changes; }

    QHash<QcBlockPos, QcBlockPos> m_links; // NOLINT(qc-member-access): written only by link() and restore(), its two setters
    quint64 m_changes = 0;
};
