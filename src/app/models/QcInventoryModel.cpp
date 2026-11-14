// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/models/QcInventoryModel.h"

#include "app/models/QcEnchantmentTexts.h"
#include "app/models/QcItemIconUrls.h"

#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcGlintRule.h"
#include "common/maps/QcMapData.h"
#include "common/protocol/QcMessages.h"

#include <algorithm>

using namespace Qt::StringLiterals;

QcInventoryModel::QcInventoryModel(QObject *parent)
    : QAbstractListModel(parent)
{
    // New icons come with new URLs (decision E-650).
    connect(QcItemIconUrls::instance(), &QcItemIconUrls::generationChanged, this, [this] {
        if (rowCount() > 0) {
            emit dataChanged(index(0), index(rowCount() - 1), {IconRole});
        }
    });
}

int QcInventoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : rowCountTotal;
}

QcItemStack QcInventoryModel::stackAt(int row) const
{
    if (row < gridFirstRow) {
        return m_inventory.slot(row);
    }
    if (row < resultRow) {
        return m_craftingGrid.value(row - gridFirstRow);
    }
    if (row >= equipmentFirstRow) {
        return m_equipment.stacks[static_cast<std::size_t>(row - equipmentFirstRow)];
    }
    if (row >= machineFirstRow) {
        return m_machine.value(row - machineFirstRow);
    }
    return m_craftingResult;
}

QVariant QcInventoryModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() >= rowCountTotal) {
        return {};
    }

    const QcItemStack stack = stackAt(index.row());
    const bool empty = stack.isEmpty() || !m_content || !m_content->isValidItem(stack.item);
    if (role == EmptyRole) {
        return empty;
    }
    if (role == CurseLinesRole) {
        return empty ? QVariantList() : tooltipCurseLines(*m_content, stack);
    }
    if (role == GlintRole) {
        // An enchanted stack and an item that always glints shimmer (decisions E-1270, E-1273).
        return !empty && QcGlintRule::shows(*m_content, stack);
    }
    if (empty) {
        return role == CountRole ? QVariant(0) : QVariant(QString());
    }
    if (role == CustomNameRole) {
        // A name given at the anvil (decision E-866), shown in italics.
        return stack.name();
    }

    const QcItemDefinition &item = m_content->item(stack.item);
    switch (role) {
    case ItemNameRole:
        return item.name;
    case LabelRole:
        return stack.name().isEmpty() ? m_content->translations().translate(item.translationKey, m_language) : stack.name();
    case CountRole:
        return stack.count;
    case IconRole:
        return QcItemIconUrls::url(item.name);
    case DurabilityRole:
        return item.durability > 0 ? 1.0 - static_cast<double>(stack.damage) / item.durability : -1.0;
    case TooltipRole: {
        // A custom name stands in for the item's name on the first line (decision E-866).
        const QString title = stack.name().isEmpty() ? m_content->translations().translate(item.translationKey, m_language) : stack.name();
        return fullTooltipOf(*m_content, stack, title, m_language, mapScaleOf(item, stack));
    }
    default:
        return {};
    }
}

QHash<int, QByteArray> QcInventoryModel::roleNames() const
{
    return {{ItemNameRole, "itemName"}, {LabelRole, "label"},           {CountRole, "count"},
            {IconRole, "icon"},         {DurabilityRole, "durability"}, {EmptyRole, "empty"},
            {TooltipRole, "tooltip"},   {CustomNameRole, "customName"}, {CurseLinesRole, "curseLines"},
            {GlintRole, "glint"}};
}

void QcInventoryModel::setContent(std::shared_ptr<const QcContentRegistry> content, QString language)
{
    beginResetModel();
    // Another world's content: its first inventory is not announced.
    if (content != m_content) {
        m_inventoryShown = false;
    }
    m_content = std::move(content);
    m_language = std::move(language);
    endResetModel();
    emit selectedLabelChanged();
}

int QcInventoryModel::slotOfRow(int row)
{
    if (row >= equipmentFirstRow && row < rowCountTotal) {
        return QcMsg::MoveInventoryItem::equipmentSlot + (row - equipmentFirstRow);
    }
    if (row >= machineFirstRow && row < equipmentFirstRow) {
        return QcMsg::MoveInventoryItem::machineInputSlot + (row - machineFirstRow);
    }
    return row >= 0 && row < resultRow ? row : -1;
}

void QcInventoryModel::setInventory(const QcInventory &inventory, const QList<QcItemStack> &craftingGrid,
                                    const QcItemStack &craftingResult, const QList<QcItemStack> &machine, const QcEquipment &equipment)
{
    const int previousSelection = m_inventory.selectedHotbarSlot();
    const QcItemStack previousHeld = m_inventory.slot(previousSelection);
    m_inventory = inventory;
    m_craftingGrid = craftingGrid.size() == 9 ? craftingGrid : QList<QcItemStack>(9);
    m_craftingResult = craftingResult;
    m_machine = machine.mid(0, QcMsg::MachineState::maxSlots);
    m_equipment = equipment;
    emit dataChanged(index(0), index(rowCountTotal - 1));
    if (previousSelection != m_inventory.selectedHotbarSlot()) {
        emit selectedSlotChanged();
    }
    if (previousSelection != m_inventory.selectedHotbarSlot() || !sameItem(previousHeld, m_inventory.slot(m_inventory.selectedHotbarSlot()))) {
        emit selectedLabelChanged();
        if (m_inventoryShown) {
            emit selectedItemAnnounced();
        }
    }
    m_inventoryShown = true;
}

bool QcInventoryModel::sameItem(const QcItemStack &a, const QcItemStack &b)
{
    if (a.isEmpty() || b.isEmpty()) {
        return a.isEmpty() == b.isEmpty();
    }
    return a.item == b.item && a.name() == b.name();
}

QString QcInventoryModel::selectedLabel() const
{
    return data(index(m_inventory.selectedHotbarSlot()), LabelRole).toString();
}

std::optional<int> QcInventoryModel::mapScaleOf(const QcItemDefinition &item, const QcItemStack &stack) const
{
    if (item.map != QcMapItem::Filled || !m_mapScale) {
        return std::nullopt;
    }
    return m_mapScale(stack.mapId());
}

QString QcInventoryModel::fullTooltipOf(const QcContentRegistry &content, const QcItemStack &stack, const QString &title, const QString &language,
                                        std::optional<int> mapScale)
{
    QStringList lines = tooltipOf(content, stack, title, mapScale).split(u'\n');
    // Enchantments right below the name, as in the reference (decision E-864).
    const QStringList enchantments = QcEnchantmentTexts::linesOf(content, stack, language);
    for (qsizetype i = 0; i < enchantments.size(); ++i) {
        lines.insert(1 + i, enchantments[i]);
    }
    lines.append(contentsLines(content, stack, language));
    return lines.join(u'\n');
}

QVariantList QcInventoryModel::tooltipCurseLines(const QcContentRegistry &content, const QcItemStack &stack)
{
    QVariantList lines;
    const QList<int> curses = QcEnchantmentTexts::curseLinesOf(content, stack);
    for (const int curse : curses) {
        lines.append(1 + curse);
    }
    return lines;
}

QStringList QcInventoryModel::contentsLines(const QcContentRegistry &content, const QcItemStack &stack, const QString &language)
{
    QStringList lines;
    int more = 0;
    for (const QcItemStack &inside : stack.contents()) {
        if (inside.isEmpty()) {
            continue;
        }
        if (lines.size() >= maxContentLines || !content.isValidItem(inside.item)) {
            more += 1;
            continue;
        }
        const QString name = content.translations().translate(content.item(inside.item).translationKey, language);
        lines.append(inside.count > 1 ? tr("%1 × %2").arg(name).arg(inside.count) : name);
    }
    if (more > 0) {
        lines.append(tr("and %n more", nullptr, more));
    }
    return lines;
}

QString QcInventoryModel::tooltipOf(const QcContentRegistry &content, const QcItemStack &stack, const QString &label, std::optional<int> mapScale)
{
    if (stack.isEmpty() || !content.isValidItem(stack.item)) {
        return label;
    }

    const QcItemDefinition &item = content.item(stack.item);
    QStringList lines{label};
    if (item.armour) {
        lines.append(tr("Armour: +%1").arg(item.armour->points));
    }
    // A filled map carries its map id as item data (decisions E-798, E-823).
    if (item.map == QcMapItem::Filled) {
        lines.append(tr("Map #%1").arg(stack.mapId()));
        if (mapScale) {
            lines.append(tr("Scale 1:%1").arg(1 << std::clamp(*mapScale, 0, QcMapData::maxScale)));
        }
    }
    if (item.durability > 0) {
        lines.append(tr("Durability: %1 / %2").arg(item.durability - stack.damage).arg(item.durability));
    }
    return lines.join(u'\n');
}
