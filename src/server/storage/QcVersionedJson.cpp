// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/storage/QcVersionedJson.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QString>

using namespace Qt::StringLiterals;

QcResult<QJsonObject> qcVersionedJson(const QByteArray &bytes, const char *fileName, int newest)
{
    QJsonParseError error;
    const QJsonDocument document = QJsonDocument::fromJson(bytes, &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        return qcError(u"%1 is damaged: %2"_s.arg(QString::fromLatin1(fileName), error.errorString()));
    }
    QJsonObject json = document.object();
    const int version = json.value(u"version"_s).toInt(0);
    if (version < 1 || version > newest) {
        return qcError(u"%1 has version %2, this version reads up to %3"_s.arg(QString::fromLatin1(fileName)).arg(version).arg(newest));
    }
    return json;
}

QcResult<std::optional<QByteArray>> qcSideFileBytes(const QString &directory, const char *fileName)
{
    QFile file(QDir(directory).filePath(QString::fromLatin1(fileName)));
    if (!file.exists()) {
        return std::optional<QByteArray>();
    }
    if (!file.open(QIODevice::ReadOnly)) {
        return qcError(u"%1 cannot be read"_s.arg(file.fileName()));
    }
    return std::optional<QByteArray>(file.readAll());
}
