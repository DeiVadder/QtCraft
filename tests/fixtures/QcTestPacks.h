// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/content/registry/QcBaseContent.h"
#include "common/content/registry/QcContentPackLoader.h"
#include "common/content/registry/QcContentRegistry.h"
#include "fixtures/QcTestFiles.h"

#include <QDir>
#include <QList>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <memory>
#include <utility>

// Content packs (mods) written by a test and loaded after the base content.
namespace QcTestPacks {

// Writes the pack `id` below `root`: its pack.json (version 1.0.0) and `files` (path relative to
// the pack -> content). Returns the pack's folder.
inline QString writePack(const QString &root, const QString &id, const QList<std::pair<QString, QByteArray>> &files)
{
    const QString directory = QDir(root).filePath(id);
    QcTestFiles::writeFile(QDir(directory).filePath(QStringLiteral("pack.json")), QStringLiteral(R"({"id": "%1", "version": "1.0.0"})").arg(id).toUtf8());
    for (const auto &[path, content] : files) {
        QcTestFiles::writeFile(QDir(directory).filePath(path), content);
    }
    return directory;
}

// The content of the base pack and the packs a test loaded, with every warning of loading and
// finishing.
struct Loaded
{
    std::shared_ptr<QcContentRegistry> content;
    QStringList warnings;
};

// The base content with the pack folders `packs` loaded after it and the content finished; a pack
// that does not load adds its error to the warnings. Without the base content, an empty content.
inline Loaded load(const QStringList &packs)
{
    Loaded loaded{std::make_shared<QcContentRegistry>(), {}};
    const QcResult<QcLoadedPack> base = QcBaseContent::loadInto(*loaded.content);
    if (!base) {
        return loaded;
    }
    loaded.warnings = base->warnings;
    for (const QString &pack : packs) {
        const QcResult<QcLoadedPack> read = QcContentPackLoader::load(pack, *loaded.content);
        loaded.warnings += read ? read->warnings : QStringList{read.error()};
    }
    loaded.warnings += loaded.content->finish();
    return loaded;
}

// Whether one of `warnings` contains `text`.
inline bool anyContains(const QStringList &warnings, const QString &text)
{
    return std::ranges::any_of(warnings, [&text](const QString &warning) { return warning.contains(text); });
}

} // namespace QcTestPacks
