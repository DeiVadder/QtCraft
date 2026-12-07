// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "headless/QcHandbookExport.h"

#include "clientcore/icons/QcItemIconSet.h"
#include "clientcore/icons/QcWebHandbookAssets.h"
#include "clientcore/meshing/QcBlockRenderTable.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/registry/QcBaseContent.h"
#include "common/gameplay/QcKeyBindings.h"
#include "common/handbook/builder/QcHandbookBuilder.h"
#include "common/handbook/QcHandbookMarkdown.h"
#include "common/handbook/QcHandbookWeb.h"
#include "worlds/QcHandbookRules.h"

#include <QSet>

#include <algorithm>
#include <print>

using namespace Qt::StringLiterals;

namespace {

using QcHeadlessOptions::printError;

// The loaded content with --mods-dir, else the base game alone.
std::shared_ptr<const QcContentRegistry> documented(const QCommandLineParser &parser, const QcHeadlessOptions::Options &options,
                                                    const std::shared_ptr<const QcContentRegistry> &content)
{
    if (parser.isSet(options.mods)) {
        return content;
    }
    QcResult<QcBaseContent::Loaded> base = QcBaseContent::load();
    if (!base) {
        printError(u"Cannot load the base game: "_s + base.error());
        return nullptr;
    }
    return base->registry;
}

QcHandbook build(const QcContentRegistry &content, const QString &language)
{
    QcHandbook book = QcHandbookBuilder::build(content, language, QcHandbookRules::values(content),
                                               QcKeyBindings::defaults(QcKeyBindings::Platform::Other).placeholderKeys());
    for (const QString &problem : book.problems()) {
        printError(u"handbook problem (%1): %2"_s.arg(language, problem));
    }
    return book;
}

// The languages of the content, English first.
QStringList languages(const QcContentRegistry &content)
{
    QStringList list = content.translations().languages();
    list.removeAll(u"en"_s);
    std::ranges::sort(list);
    list.prepend(u"en"_s);
    return list;
}

// The ids of the entries of the content categories (blocks, items, tools, ...) without an icon.
QStringList entriesWithoutIcon(const QcHandbook &book)
{
    static const QSet<QString> withIcons{u"blocks"_s, u"parts"_s, u"liquids"_s, u"items"_s, u"tools"_s, u"food"_s};
    QStringList names;
    for (const QcHandbookEntry &entry : book.entries()) {
        if (entry.icon.isEmpty() && withIcons.contains(entry.category)) {
            names.append(entry.id);
        }
    }
    return names;
}

} // namespace

namespace QcHandbookExport {

int markdown(const QCommandLineParser &parser, const QcHeadlessOptions::Options &options, const std::shared_ptr<const QcContentRegistry> &content)
{
    const std::shared_ptr<const QcContentRegistry> exported = documented(parser, options, content);
    if (!exported) {
        return 1;
    }

    const QcHandbook book = build(*exported, parser.value(options.language));
    const QcStatus written = QcHandbookMarkdown::write(book, parser.value(options.handbook));
    if (!written) {
        printError(written.error());
        return 1;
    }
    std::println("{} entries in {} files", book.entries().size(), QcHandbookMarkdown::files(book).size());
    return 0;
}

int web(const QCommandLineParser &parser, const QcHeadlessOptions::Options &options, const std::shared_ptr<const QcContentRegistry> &content)
{
    const std::shared_ptr<const QcContentRegistry> exported = documented(parser, options, content);
    if (!exported) {
        return 1;
    }

    const QStringList ids = languages(*exported);
    QList<QcHandbookMarkdown::File> files{QcHandbookWeb::languages(ids), QcWebHandbookAssets::theme()};
    QSet<QString> shown;
    qsizetype entries = 0;
    QStringList withoutIcon;
    for (const QString &language : ids) {
        const QcHandbook book = build(*exported, language);
        // An entry's icon does not depend on the language, so one language shows them all.
        if (language == ids.constFirst()) {
            withoutIcon = entriesWithoutIcon(book);
        }
        files.append(QcHandbookWeb::data(book));
        const QStringList icons = QcHandbookWeb::icons(book);
        shown.unite(QSet<QString>(icons.begin(), icons.end()));
        entries += book.entries().size();
    }

    const QcTextureAtlas atlas = QcTextureAtlas::build(*exported);
    const QcBlockRenderTable table(*exported, atlas);
    const QHash<QString, QImage> icons = QcItemIconSet::draw(*exported, atlas, &table, QcWebHandbookAssets::iconSize);
    bool complete = true;
    for (const QString &name : std::as_const(shown)) {
        if (!icons.contains(name)) {
            printError(u"handbook problem: no icon for %1"_s.arg(name));
            complete = false;
        }
    }
    files.append(QcWebHandbookAssets::iconSheet(icons));
    // Entries without an icon of their own show none in the lists (HB-5 of docs/Menue-Pruefung.md):
    // named here so they get one, without failing the export.
    for (const QString &name : std::as_const(withoutIcon)) {
        printError(u"handbook problem: the entry %1 has no icon"_s.arg(name));
    }

    const QcStatus written = QcHandbookWeb::write(files, parser.value(options.handbookWeb));
    if (!written) {
        printError(written.error());
        return 1;
    }
    std::println("{} languages, {} entries, {} icons in {} files", ids.size(), entries, icons.size(), files.size());
    return complete ? 0 : 1;
}

} // namespace QcHandbookExport
