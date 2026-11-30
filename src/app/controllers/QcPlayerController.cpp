// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcPlayerController.h"
#include "app/inventory/QcSlotCursor.h"

#include "app/models/QcDurationText.h"
#include "app/models/QcItemIconUrls.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/session/QcClientSession.h"
#include "common/gameplay/QcAirSupply.h"
#include "common/gameplay/QcArmour.h"
#include "common/gameplay/QcCrafting.h"

#include <QColor>
#include <QVariantMap>

using namespace Qt::StringLiterals;

QcPlayerController::QcPlayerController(const QcSessionParts &parts, const QcSettingsController &settings, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
    , m_settings(settings)
    , m_inventory(new QcInventoryModel(this))
    , m_creativeItems(new QcCreativeItemModel(this))
    , m_slotCursor(new QcSlotCursor(*m_inventory, *this, this))
    , m_advancementToasts(new QcAdvancementQueue(this))
    , m_heartRow(new QcPointsRow(2, this))
    , m_foodRow(new QcPointsRow(2, this))
    , m_armourRow(new QcPointsRow(2, this))
    , m_airRow(new QcPointsRow(1, this))
{
    // The status rows follow the vitals, the armour worn, the game mode and the content.
    connect(this, &QcPlayerController::healthChanged, this, &QcPlayerController::updateStatusRows);
    connect(this, &QcPlayerController::foodChanged, this, &QcPlayerController::updateStatusRows);
    connect(this, &QcPlayerController::craftingChanged, this, &QcPlayerController::updateStatusRows);
    connect(this, &QcPlayerController::airChanged, this, &QcPlayerController::updateStatusRows);
    connect(this, &QcPlayerController::gameModeChanged, this, &QcPlayerController::updateStatusRows);
    connect(this, &QcPlayerController::contentChanged, this, &QcPlayerController::updateStatusRows);
    updateStatusRows();
    // The craftable recipes carry icon URLs, which change with new icons (decision E-650).
    connect(QcItemIconUrls::instance(), &QcItemIconUrls::generationChanged, this, [this] {
        if (m_parts.session) {
            updateCraftableRecipes();
            emit craftingChanged();
        }
    });
}

bool QcPlayerController::creative() const
{
    return m_parts.session && m_parts.session->gameMode().rules().itemCatalogue;
}

bool QcPlayerController::spectator() const
{
    return m_parts.session && m_parts.session->gameMode().mode() == QcGameMode::Spectator;
}

void QcPlayerController::putCreativeItem(int row, const QString &itemName, int count) const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    const std::optional<QcItemId> item = content ? content->itemId(itemName) : std::nullopt;
    const int slot = row < 0 ? QcMsg::CreativeItem::addSlot : QcInventoryModel::slotOfRow(row);
    const bool inventoryOrArmour = slot == QcMsg::CreativeItem::addSlot || QcInventory::isValidSlot(slot)
                                   || QcMsg::MoveInventoryItem::isEquipmentSlot(slot);
    if (item && count > 0 && inventoryOrArmour) {
        m_parts.session->gameMode().creativeItem(slot, {*item, count, 0});
    }
}

void QcPlayerController::clearSlot(int row) const
{
    const int slot = QcInventoryModel::slotOfRow(row);
    if (m_parts.session && (QcInventory::isValidSlot(slot) || QcMsg::MoveInventoryItem::isEquipmentSlot(slot))) {
        m_parts.session->gameMode().creativeItem(slot, {});
    }
}

double QcPlayerController::health() const
{
    return m_parts.session ? m_parts.session->vitals().health() : 0.0;
}

double QcPlayerController::maxHealth() const
{
    return m_parts.session ? m_parts.session->vitals().maxHealth() : 20.0;
}

bool QcPlayerController::dead() const
{
    return m_parts.session && m_parts.session->isDead();
}

bool QcPlayerController::burning() const
{
    return m_parts.session && m_parts.session->vitals().burning();
}

double QcPlayerController::frost() const
{
    return m_parts.session ? m_parts.session->vitals().frost() : 0.0;
}

void QcPlayerController::updateScoping()
{
    const bool scoping = m_parts.session && m_parts.session->hand().scoping() && m_parts.session->cameraMode() == QcCameraMode::FirstPerson;
    if (scoping != m_scoping) {
        m_scoping = scoping;
        emit scopingChanged();
    }
}

QVariantList QcPlayerController::effects() const
{
    QVariantList list;
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    if (!content) {
        return list;
    }
    for (const QcStatusEffect &effect : m_parts.session->vitals().effects()) {
        const QcEffectDefinition *definition = content->effect(effect.name);
        // An instant effect lasts a tick: nothing to show.
        if (!definition || definition->instant) {
            continue;
        }
        const QString label = content->translations().translate(definition->translationKey, m_settings.contentLanguage());
        const int seconds = (effect.ticksLeft + 19) / 20;
        const QString named = effect.level > 1 ? u"%1 %2"_s.arg(label, QcStatusEffects::levelName(effect.level)) : label;
        list.append(QVariantMap{{u"name"_s, effect.name},
                                {u"label"_s, label},
                                {u"icon"_s, definition->icon},
                                {u"colour"_s, QColor(static_cast<QRgb>(definition->colour)).name()},
                                {u"seconds"_s, seconds},
                                {u"level"_s, effect.level},
                                {u"levelName"_s, QcStatusEffects::levelName(effect.level)},
                                {u"text"_s, u"%1  %2"_s.arg(named, QcDurationText::minutesSeconds(seconds))}});
    }
    return list;
}

QString QcPlayerController::heartColour() const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    if (!content) {
        return {};
    }
    for (const QcStatusEffect &effect : m_parts.session->vitals().effects()) {
        const QcEffectDefinition *definition = content->effect(effect.name);
        if (definition && definition->tintsHearts) {
            return QColor(static_cast<QRgb>(definition->colour)).name();
        }
    }
    return {};
}

double QcPlayerController::absorption() const
{
    return m_parts.session ? m_parts.session->vitals().absorption() : 0.0;
}

QString QcPlayerController::absorptionColour() const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    if (!content) {
        return {};
    }
    for (const QcStatusEffect &effect : m_parts.session->vitals().effects()) {
        const QcEffectDefinition *definition = content->effect(effect.name);
        if (definition && definition->absorption > 0.0) {
            return QColor(static_cast<QRgb>(definition->colour)).name();
        }
    }
    return {};
}

int QcPlayerController::food() const
{
    return m_parts.session ? m_parts.session->vitals().food() : QcItemDefinition::maxFood;
}

int QcPlayerController::maxFood() const
{
    return m_parts.session ? m_parts.session->vitals().maxFood() : QcItemDefinition::maxFood;
}

int QcPlayerController::experienceLevel() const
{
    return m_parts.session ? m_parts.session->vitals().experienceLevel() : 0;
}

double QcPlayerController::experienceProgress() const
{
    return m_parts.session ? m_parts.session->vitals().experienceProgress() : 0.0;
}

bool QcPlayerController::statusShown() const
{
    return !m_parts.session || !m_parts.session->gameMode().rules().invulnerable;
}

void QcPlayerController::updateStatusRows()
{
    const bool shown = statusShown();
    m_heartRow->setPoints(health(), maxHealth());
    m_heartRow->setShown(shown);
    m_foodRow->setPoints(food(), maxFood());
    m_foodRow->setShown(shown);
    const int points = armour();
    m_armourRow->setPoints(points, maxArmour());
    m_armourRow->setShown(shown && points > 0);

    // The bubbles show under water and while the breath fills again.
    const QcClientSession *session = m_parts.session.get();
    m_airRow->setPoints(session ? session->vitals().airBubbles() : QcAirSupply::bubbles, QcAirSupply::bubbles);
    m_airRow->setShown(shown && session && session->vitals().airShown());
}

QString QcPlayerController::foodIcon() const
{
    // A cooked porkchop, as in the reference.
    const QString item = u"qtcraft:cooked_porkchop"_s;
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    return content && content->itemId(item) ? item : QString();
}

void QcPlayerController::reportRefusal()
{
    // Only the adventure allow-lists refuse today; another refusal says no more than that.
    const bool adventure = m_parts.session && m_parts.session->gameMode().rules().buildByAllowList;
    emit actionRefused(adventure ? tr("Adventure mode: not allowed here") : tr("Not allowed here"));
}

double QcPlayerController::machineBurn() const
{
    return m_parts.session ? m_parts.session->machine().burn() : 0.0;
}

int QcPlayerController::containerSlots() const
{
    return m_parts.session && m_parts.session->machine().isContainer() ? static_cast<int>(m_parts.session->machine().stacks().size()) : 0;
}

int QcPlayerController::containerHeldSlot() const
{
    return m_parts.session && m_parts.session->machine().isContainer() ? m_parts.session->machine().heldSlot() : QcMsg::OpenMachine::noHeldSlot;
}

double QcPlayerController::machineProgress() const
{
    return m_parts.session ? m_parts.session->machine().progress() : 0.0;
}

int QcPlayerController::craftingSize() const
{
    return m_parts.session ? m_parts.session->inventoryMirror().craftingSize() : 2;
}

QString QcPlayerController::craftingHandbookTarget() const
{
    return craftingSize() == 3 ? u"qtcraft:crafting_table"_s : QString();
}

void QcPlayerController::selectHotbarSlot(int slot) const
{
    if (m_parts.session) {
        m_parts.session->selectHotbarSlot(slot);
    }
}

void QcPlayerController::moveItem(int from, int to, int count) const
{
    const int fromSlot = QcInventoryModel::slotOfRow(from);
    const int toSlot = QcInventoryModel::slotOfRow(to);
    if (m_parts.session && fromSlot >= 0 && toSlot >= 0) {
        m_parts.session->inventoryMirror().moveItem(fromSlot, toSlot, count);
    }
}

void QcPlayerController::quickMove(int row) const
{
    if (!m_parts.session) {
        return;
    }
    if (row == QcInventoryModel::resultRow) {
        m_parts.session->inventoryMirror().quickMoveItem(QcMsg::QuickMoveItem::craftingResultSlot);
    } else if (const int slot = QcInventoryModel::slotOfRow(row); slot >= 0) {
        m_parts.session->inventoryMirror().quickMoveItem(slot);
    }
}

void QcPlayerController::takeCraftingResult() const
{
    if (m_parts.session) {
        m_parts.session->inventoryMirror().takeCraftingResult();
    }
}

void QcPlayerController::craftRecipe(const QString &recipe) const
{
    if (m_parts.session) {
        m_parts.session->inventoryMirror().craftRecipe(recipe);
    }
}

void QcPlayerController::respawn() const
{
    if (m_parts.session) {
        m_parts.session->respawn();
    }
}

void QcPlayerController::closeCredits() const
{
    if (m_parts.session) {
        m_parts.session->closeCredits();
    }
}

bool QcPlayerController::creditsShown() const
{
    return m_parts.session && m_parts.session->creditsShown();
}

void QcPlayerController::sessionChanged()
{
    emit creditsChanged();
}

int QcPlayerController::armour() const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    return content ? QcArmour::points(*content, m_parts.session->inventoryMirror().equipment()) : 0;
}

int QcPlayerController::maxArmour()
{
    return QcArmour::maxEffectivePoints;
}

QStringList QcPlayerController::armourPlaceholders() const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    QStringList names;
    for (const QcEquipmentSlot slot : {QcEquipmentSlot::Head, QcEquipmentSlot::Chest, QcEquipmentSlot::Legs, QcEquipmentSlot::Feet}) {
        const std::optional<QcItemId> item = content ? QcArmour::placeholder(*content, slot) : std::nullopt;
        names.append(item ? content->item(*item).name : QString());
    }
    return names;
}

QString QcPlayerController::armourIcon() const
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    const std::optional<QcItemId> item = content ? QcArmour::pointsIcon(*content) : std::nullopt;
    return item ? content->item(*item).name : QString();
}

void QcPlayerController::useContent()
{
    m_inventory->setContent(m_parts.session->content(), m_settings.contentLanguage());
    m_inventory->setMapScales([this](quint32 id) -> std::optional<int> {
        const QcClientMaps::Map *map = m_parts.session ? m_parts.session->worldMirror().maps().find(id) : nullptr;
        return map ? std::optional<int>(map->data.scale()) : std::nullopt;
    });
    m_creativeItems->setContent(m_parts.session->content(), m_settings.contentLanguage());
    emit contentChanged();
    updateInventory();
}

void QcPlayerController::updateInventory()
{
    const QcClientSession &session = *m_parts.session;
    // The open block's slots: a machine or chest, else the stonecutter's input and output in the
    // machine's rows (decision E-785).
    QList<QcItemStack> block;
    if (session.machine().isOpen()) {
        block = session.machine().stacks();
    } else if (session.stonecutter().isOpen() && session.content()) {
        block = session.stonecutter().slotStacks(*session.content());
    } else if (session.enchanting().isOpen()) {
        block = session.enchanting().slotStacks();
    } else if (session.anvil().isOpen()) {
        block = session.anvil().slotStacks();
    } else if (session.smithing().isOpen()) {
        block = session.smithing().slotStacks();
    } else if (session.beacon().isOpen()) {
        block = session.beacon().slotStacks();
    } else if (session.grindstone().isOpen()) {
        block = session.grindstone().slotStacks();
    }
    m_inventory->setInventory(session.inventory(), session.inventoryMirror().craftingGrid(), session.inventoryMirror().craftingResult(), block,
                              session.inventoryMirror().equipment());
    updateCraftableRecipes();
    emit craftingChanged();
}

void QcPlayerController::updateCraftableRecipes()
{
    // Recipes the inventory can make right now, for the recipe list next to the grid.
    m_craftableRecipes.clear();
    const QcClientSession &session = *m_parts.session;
    const auto content = session.content();
    if (!content) {
        return;
    }

    for (const QcRecipeDefinition &recipe : content->recipes()) {
        if (QcCrafting::gridSizeNeeded(recipe) > session.inventoryMirror().craftingSize()) {
            continue;
        }
        const int possible = QcCrafting::timesCraftable(*content, session.inventory(), recipe, 64);
        const std::optional<QcItemId> result = content->itemId(recipe.resultItem);
        if (possible <= 0 || !result) {
            continue;
        }

        const QcItemDefinition &definition = content->item(*result);
        m_craftableRecipes.append(QVariantMap{{u"recipe"_s, recipe.name},
                                              {u"label"_s, content->translations().translate(definition.translationKey, m_settings.contentLanguage())},
                                              {u"icon"_s, QcItemIconUrls::url(definition.name)},
                                              {u"count"_s, recipe.resultCount},
                                              {u"possible"_s, possible}});
    }
}

void QcPlayerController::nameOpenMachine()
{
    const QcClientSession &session = *m_parts.session;
    const auto content = session.content();
    const std::optional<QcBlockPos> pos = session.machine().pos();
    if (const int held = session.machine().heldSlot(); held >= 0) {
        // A backpack opened from the hand: named after its item, its rows as long as its block's
        // (decision E-833).
        const QcItemStack &stack = session.inventory().slot(held);
        const bool known = content->isValidItem(stack.item);
        const std::optional<QcBlockId> block = known ? content->blockId(content->item(stack.item).placesBlock) : std::nullopt;
        setMachineLabel(known ? content->translations().translate(content->item(stack.item).translationKey, m_settings.contentLanguage()) : QString());
        // A backpack named at the anvil shows its name (decision E-866).
        if (!stack.name().isEmpty()) {
            setMachineLabel(stack.name());
        }
        setContainerColumns(block ? content->block(*block).containerColumns : 9);
        setMachineBlock({});
        return;
    }
    if (session.machine().entity() != 0) {
        // A container cart: named after its item, its rows as long as those of the block it carries.
        const QcClientEntity cart = session.entities().value(session.machine().entity());
        const std::optional<QcBlockId> carried = cart.cartBlock(*content);
        setMachineLabel(content->isValidItem(cart.item.item) ? content->translations().translate(content->item(cart.item.item).translationKey, m_settings.contentLanguage()) : QString());
        setContainerColumns(carried ? content->block(*carried).containerColumns : 9);
        setMachineBlock({});
        return;
    }
    const std::optional<QcBlockId> block = pos && session.world() ? session.world()->blockAt(*pos) : std::nullopt;
    setMachineLabel(block ? content->translations().translate(content->block(*block).translationKey, m_settings.contentLanguage()) : QString());
    setMachineBlock(block ? content->block(*block).name : QString());
    // A chest or furnace placed from a named item shows the name (decision E-873).
    if (!session.machine().name().isEmpty()) {
        setMachineLabel(session.machine().name());
    }
    setContainerColumns(block ? content->block(*block).containerColumns : 9);
}

void QcPlayerController::updateMachine()
{
    updateInventory();
    emit machineChanged();
}

void QcPlayerController::announceAdvancement(const QString &advancement)
{
    const auto content = m_parts.session ? m_parts.session->content() : nullptr;
    const QcAdvancementDefinition *definition = content ? content->advancements().find(advancement) : nullptr;
    if (!definition) {
        return;
    }

    const QString language = m_settings.contentLanguage();
    QString heading = tr("Advancement made!");
    if (definition->frame == QcAdvancementFrame::Goal) {
        heading = tr("Goal reached!");
    } else if (definition->frame == QcAdvancementFrame::Challenge) {
        heading = tr("Challenge complete!");
    }
    m_advancementToasts->add(QVariantMap{{u"name"_s, advancement},
                                         {u"title"_s, content->translations().translate(definition->titleKey, language)},
                                         {u"description"_s, content->translations().translate(definition->descriptionKey, language)},
                                         {u"icon"_s, QcItemIconUrls::url(definition->icon)},
                                         {u"heading"_s, heading},
                                         {u"special"_s, definition->frame != QcAdvancementFrame::Task}});
}
