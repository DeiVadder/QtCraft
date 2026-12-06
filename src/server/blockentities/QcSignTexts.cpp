// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "server/blockentities/QcSignTexts.h"

#include <utility>

QcSignTexts::QcSignTexts(const QcContentRegistry &content)
{
    const auto count = static_cast<std::size_t>(content.stateCount());
    m_sign.resize(count);
    for (std::size_t id = 0; id < count; ++id) {
        m_sign[id] = content.block(static_cast<QcBlockId>(id)).sign;
    }
}

void QcSignTexts::noteBlock(QcBlockPos pos, QcBlockId after)
{
    if (!isSign(after)) {
        remove(pos);
    }
}

void QcSignTexts::forgetChunk(QcChunkPos pos)
{
    m_entries.forgetChunk(pos);
}

QList<QcSignTexts::Entry> QcSignTexts::savedOf(QcChunkPos pos) const
{
    const QList<QcBlockPos> positions = m_entries.savedPositionsIn(pos);
    QList<Entry> entries;
    entries.reserve(positions.size());
    for (const QcBlockPos &at : positions) {
        const QcSignText::Text text = m_entries.value(at);
        entries.append({at, text.lines, text.color, text.glowing});
    }
    return entries;
}

QList<QcSignTexts::Entry> QcSignTexts::takeChunk(QcChunkPos pos)
{
    QList<Entry> entries = savedOf(pos);
    forgetChunk(pos);
    return entries;
}

void QcSignTexts::restore(const QList<Entry> &entries, const QcChunk &chunk)
{
    for (const Entry &entry : entries) {
        if (entry.pos.chunk() != chunk.pos()) {
            continue;
        }
        const QcBlockId block = chunk.block(entry.pos.localX(), entry.pos.y, entry.pos.localZ());
        if (isSign(block)) {
            const QcSignDefinition &sign = m_sign[static_cast<std::size_t>(block)];
            const QString color = QcSignText::colorOfDye(entry.color).value_or(QString());
            put(entry.pos, {QcSignText::cleaned(entry.lines, sign.lines, sign.lineLength), color, entry.glowing});
        }
    }
}

void QcSignTexts::set(QcBlockPos pos, const Lines &lines)
{
    put(pos, {lines, colorAt(pos), glowingAt(pos)});
}

void QcSignTexts::setColor(QcBlockPos pos, const QString &color)
{
    const Lines *lines = at(pos);
    put(pos, {lines ? *lines : Lines{}, color, glowingAt(pos)});
}

void QcSignTexts::setGlowing(QcBlockPos pos, bool glowing)
{
    const Lines *lines = at(pos);
    put(pos, {lines ? *lines : Lines{}, colorAt(pos), glowing});
}

void QcSignTexts::put(QcBlockPos pos, const QcSignText::Text &text)
{
    if (QcSignText::isBlank(text)) {
        remove(pos);
        return;
    }

    const QcSignText::Text *old = m_entries.find(pos);
    if (old && *old == text) {
        return;
    }
    m_entries.insert(pos, text);
    m_changes.append(pos);
}

const QcSignTexts::Lines *QcSignTexts::at(QcBlockPos pos) const
{
    const QcSignText::Text *text = m_entries.find(pos);
    return text ? &text->lines : nullptr;
}

QString QcSignTexts::colorAt(QcBlockPos pos) const
{
    const QcSignText::Text *text = m_entries.find(pos);
    return text ? text->color : QString();
}

bool QcSignTexts::glowingAt(QcBlockPos pos) const
{
    const QcSignText::Text *text = m_entries.find(pos);
    return text && text->glowing;
}

QList<QcBlockPos> QcSignTexts::takeChanges()
{
    return qcSortedUnique(std::exchange(m_changes, {}));
}

void QcSignTexts::clear()
{
    m_entries.clear();
    m_changes.clear();
}

void QcSignTexts::remove(QcBlockPos pos)
{
    if (m_entries.remove(pos)) {
        m_changes.append(pos);
    }
}
