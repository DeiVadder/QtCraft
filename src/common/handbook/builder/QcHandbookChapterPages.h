// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/handbook/QcHandbookEntry.h"

#include <QList>

struct QcHandbookContext;

/*! \brief Handbook chapters about playing (category "playing"), in content order: their sections
    with rule and key placeholders filled, the tables they name (decision E-1476) and links to
    related content. */
namespace QcHandbookChapterPages {

/*! Returns the pages, built with the shared parts of \a context. */
QList<QcHandbookEntry> build(const QcHandbookContext &context);

} // namespace QcHandbookChapterPages
