// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/dimensions/QcGatewayLinks.h"

#include "server/core/QcServerLogging.h"
#include "server/storage/QcVersionedJson.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <cmath>

using namespace Qt::StringLiterals;

namespace {

QJsonArray cellJson(QcBlockPos cell)
{
    return {cell.x, cell.y, cell.z};
}

// The cell in `value`, three whole numbers; none for anything else.
std::optional<QcBlockPos> cellOf(const QJsonValue &value)
{
    const QJsonArray array = value.toArray();
    if (!value.isArray() || array.size() != 3) {
        return std::nullopt;
    }
    for (const QJsonValue &entry : array) {
        if (!entry.isDouble() || entry.toDouble() != std::floor(entry.toDouble()) || std::abs(entry.toDouble()) > 3.0e7) {
            return std::nullopt;
        }
    }
    return QcBlockPos{array[0].toInt(), array[1].toInt(), array[2].toInt()};
}

} // namespace

std::optional<QcBlockPos> QcGatewayLinks::exitOf(QcBlockPos gateway) const
{
    const auto found = links().constFind(gateway);
    return found != links().constEnd() ? std::optional(*found) : std::nullopt;
}

void QcGatewayLinks::link(QcBlockPos gateway, QcBlockPos exit)
{
    // The same link again is no change to save.
    if (exitOf(gateway) == exit) {
        return;
    }
    // More would make a file the next start refuses.
    if (!m_links.contains(gateway) && m_links.size() >= maxLinks) {
        qCWarning(lcServer) << "No link from the end gateway at" << gateway.x << gateway.y << gateway.z << ": already" << maxLinks << "known";
        return;
    }
    m_links.insert(gateway, exit);
    changed();
}

void QcGatewayLinks::restore(const QHash<QcBlockPos, QcBlockPos> &read)
{
    // What was read is no change to save.
    m_links = read;
}

QByteArray QcGatewayLinks::bytes() const
{
    QJsonArray entries;
    for (auto link = links().cbegin(); link != links().cend(); ++link) {
        entries.append(QJsonObject{{u"gateway"_s, cellJson(link.key())}, {u"exit"_s, cellJson(link.value())}});
    }
    const QJsonObject json{{u"version"_s, fileVersion}, {u"links"_s, entries}};
    return QJsonDocument(json).toJson(QJsonDocument::Compact);
}

QcResult<QHash<QcBlockPos, QcBlockPos>> QcGatewayLinks::fromBytes(const QByteArray &bytes)
{
    const QcResult<QJsonObject> read = qcVersionedJson(bytes, fileName, fileVersion);
    if (!read) {
        return std::unexpected(read.error());
    }
    const QJsonObject &json = *read;
    const QJsonArray entries = json.value(u"links"_s).toArray();
    if (!json.value(u"links"_s).isArray() || entries.size() > maxLinks) {
        return qcError(u"%1 is damaged: no list of at most %2 links"_s.arg(QString::fromLatin1(fileName)).arg(maxLinks));
    }
    QHash<QcBlockPos, QcBlockPos> links;
    for (const QJsonValue &entry : entries) {
        const std::optional<QcBlockPos> gateway = cellOf(entry.toObject().value(u"gateway"_s));
        const std::optional<QcBlockPos> exit = cellOf(entry.toObject().value(u"exit"_s));
        if (!gateway || !exit) {
            return qcError(u"%1 is damaged: a link without two cells"_s.arg(QString::fromLatin1(fileName)));
        }
        links.insert(*gateway, *exit);
    }
    return links;
}

QcResult<QHash<QcBlockPos, QcBlockPos>> QcGatewayLinks::read(const QString &directory)
{
    QFile file(QDir(directory).filePath(QString::fromLatin1(fileName)));
    if (!file.exists()) {
        return QHash<QcBlockPos, QcBlockPos>{};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return qcError(u"%1 cannot be read"_s.arg(file.fileName()));
    }
    return fromBytes(file.readAll());
}
