// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "worldgen/endcity/QcEndCityTemplates.h"

using namespace Qt::StringLiterals;

QcEndCityTemplates::QcEndCityTemplates(std::shared_ptr<const QcContentRegistry> content)
    : m_content(std::move(content))
{
    for (std::size_t index = 0; index < QcEndCityPiece::infos.size(); ++index) {
        const auto kind = static_cast<QcEndCityPiece::Kind>(index);
        if (!load(kind) && kind != QcEndCityPiece::Kind::Ship) {
            m_complete = false;
        }
    }
    if (!complete()) {
        warn(u"End cities are left out"_s);
    }
}

bool QcEndCityTemplates::load(QcEndCityPiece::Kind kind)
{
    const QcEndCityPiece::Info &info = QcEndCityPiece::infoOf(kind);
    const QString name = u"qtcraft:"_s + QString::fromLatin1(info.name);
    const QcStructureDefinition *definition = content().worldgen().structure(name);
    if (definition == nullptr) {
        if (kind != QcEndCityPiece::Kind::Ship) {
            warn(u"The end city piece %1 is missing"_s.arg(name));
        }
        return false;
    }
    QcStructure::Loaded loaded = QcStructure::fromDefinition(*definition, content());
    warn(QcStructure::warningsOf(loaded));
    if (!loaded) {
        return false;
    }
    if (loaded->sizeX() != info.sizeX || loaded->sizeY() != info.sizeY || loaded->sizeZ() != info.sizeZ) {
        warn(u"The end city piece %1 is %2 × %3 × %4 blocks instead of %5 × %6 × %7"_s.arg(name)
                              .arg(loaded->sizeX())
                              .arg(loaded->sizeY())
                              .arg(loaded->sizeZ())
                              .arg(info.sizeX)
                              .arg(info.sizeY)
                              .arg(info.sizeZ));
        return false;
    }
    m_templates.at(static_cast<std::size_t>(kind)) = std::make_shared<const QcStructure>(std::move(*loaded));
    return true;
}

std::optional<QcStructurePlacement> QcEndCityTemplates::placementOf(const QcEndCityPiece &piece) const
{
    const std::shared_ptr<const QcStructure> &structure = m_templates.at(static_cast<std::size_t>(piece.kind));
    if (!structure) {
        return std::nullopt;
    }
    return QcStructurePlacement(structure, piece.box().low, piece.turns, content());
}
