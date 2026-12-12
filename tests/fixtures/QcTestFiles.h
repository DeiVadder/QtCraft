// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <QTest>

#include <source_location>

namespace QcTestFiles {

// Copies every file below `from` to the same place below `to`, making the folders; false when a
// folder cannot be made or a file cannot be copied (also when it exists already).
[[nodiscard]] inline bool copyDirectory(const QString &from, const QString &to)
{
    QDirIterator it(from, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString source = it.next();
        const QString target = QDir(to).filePath(QDir(from).relativeFilePath(source));
        if (!QDir().mkpath(QFileInfo(target).path()) || !QFile::copy(source, target)) {
            return false;
        }
    }
    return true;
}

// Writes `bytes` to the file `path`, its folder made first. A folder or file that cannot be made
// or a short write fails the running test case with the path (decision E-1635); the case goes on,
// like after QcTestUtil::failCase, so that helpers returning a value can write files too.
inline void writeFile(const QString &path, const QByteArray &bytes, std::source_location where = std::source_location::current())
{
    QFile file(path);
    const bool written = QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    if (!written) {
        QTest::qFail(qPrintable(QStringLiteral("Cannot write %1").arg(path)), where.file_name(), static_cast<int>(where.line()));
    }
}

// Writes `json` as indented JSON to the file `path`, as writeFile().
inline void writeJson(const QString &path, const QJsonObject &json, std::source_location where = std::source_location::current())
{
    writeFile(path, QJsonDocument(json).toJson(), where);
}

// The bytes of the file `path`; empty when it cannot be read.
inline QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// The text of the UTF-8 file `path`; empty when it cannot be read.
inline QString readText(const QString &path)
{
    return QString::fromUtf8(readFile(path));
}

// The JSON object in the file `path`; empty when it cannot be read or holds no object.
inline QJsonObject readJson(const QString &path)
{
    return QJsonDocument::fromJson(readFile(path)).object();
}

} // namespace QcTestFiles
