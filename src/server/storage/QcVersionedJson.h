// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/core/QcResult.h"

#include <QByteArray>
#include <QJsonObject>
#include <QString>

#include <optional>

/*! Returns the object in \a bytes, the content of the file \a fileName with a \c {version}
    field from 1 to \a newest; an error for broken JSON, no object or another version. */
[[nodiscard]] QcResult<QJsonObject> qcVersionedJson(const QByteArray &bytes, const char *fileName, int newest);

/*! Returns the bytes of the side file \a fileName in the world \a directory; nothing when the file
    does not exist, an error ("<path> cannot be read") when it cannot be opened. */
[[nodiscard]] QcResult<std::optional<QByteArray>> qcSideFileBytes(const QString &directory, const char *fileName);

/*! Returns the side file \a fileName in the world \a directory read by \a fromBytes; an empty
    \c T when the file does not exist, an error when it cannot be opened (qcSideFileBytes) or
    \a fromBytes refuses it. */
template<typename T>
[[nodiscard]] QcResult<T> qcReadSideFile(const QString &directory, const char *fileName, QcResult<T> (*fromBytes)(const QByteArray &))
{
    QcResult<std::optional<QByteArray>> bytes = qcSideFileBytes(directory, fileName);
    if (!bytes) {
        return qcError(bytes.error());
    }
    if (!*bytes) {
        return T{};
    }
    return fromBytes(**bytes);
}
