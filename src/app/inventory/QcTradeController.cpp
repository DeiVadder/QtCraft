// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/inventory/QcTradeController.h"

#include "app/models/QcEnchantmentTexts.h"
#include "app/models/QcInventoryModel.h"
#include "app/models/QcItemIconUrls.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcContentRegistry.h"
#include "common/gameplay/QcGlintRule.h"

#include <algorithm>

using namespace Qt::StringLiterals;

QcTradeController::QcTradeController(const QcSessionParts &parts, const QcSettingsController &settings, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
    , m_settings(settings)
{
    // The offers carry icon URLs, which change with new icons (decision E-650).
    connect(QcItemIconUrls::instance(), &QcItemIconUrls::generationChanged, this, [this] {
        if (m_parts.session) {
            update();
        }
    });
}

bool QcTradeController::isOpen() const
{
    return m_parts.session && m_parts.session->trading().isOpen();
}

QString QcTradeController::profession() const
{
    if (!isOpen() || !m_parts.session->content()) {
        return {};
    }
    return m_parts.session->content()->translations().translate(m_parts.session->trading().state().profession, m_settings.contentLanguage());
}

int QcTradeController::level() const
{
    return isOpen() ? m_parts.session->trading().state().level : 0;
}

QString QcTradeController::levelName() const
{
    return isOpen() ? nameOfLevel(level()) : QString();
}

QString QcTradeController::nameOfLevel(int level)
{
    switch (level) {
    case 1:
        return tr("Novice");
    case 2:
        return tr("Apprentice");
    case 3:
        return tr("Journeyman");
    case 4:
        return tr("Expert");
    default:
        return tr("Master");
    }
}

double QcTradeController::levelProgress() const
{
    if (!isOpen()) {
        return 0.0;
    }
    const QcMsg::TradeState &state = m_parts.session->trading().state();
    if (state.levelEnd <= state.levelStart) {
        return 1.0;
    }
    return std::clamp(static_cast<double>(state.experience - state.levelStart) / static_cast<double>(state.levelEnd - state.levelStart), 0.0, 1.0);
}

void QcTradeController::select(int index)
{
    if (setSelected(index)) {
        emit changed();
    }
}

bool QcTradeController::setSelected(int index)
{
    const int clamped = std::clamp(index, 0, std::max(0, static_cast<int>(offers().size()) - 1));
    if (clamped == selected()) {
        return false;
    }
    m_selected = clamped;
    return true;
}

void QcTradeController::trade(int index, bool repeat) const
{
    if (isOpen()) {
        m_parts.session->trading().trade(index, repeat);
    }
}

QVariantMap QcTradeController::stackMap(const QcItemStack &stack) const
{
    const std::shared_ptr<const QcContentRegistry> content = m_parts.session->content();
    if (!content || !content->isValidItem(stack.item)) {
        return {{u"icon"_s, QString()}, {u"count"_s, 0}, {u"label"_s, QString()}, {u"tooltip"_s, QString()}, {u"enchantments"_s, QString()},
                {u"curseLines"_s, QVariantList()}, {u"glint"_s, false}};
    }
    const QcItemDefinition &item = content->item(stack.item);
    const QString language = m_settings.contentLanguage();
    const QString label = content->translations().translate(item.translationKey, language);
    // An enchanted book shows what it stores, in the row and in the tooltip (decision E-1465).
    return {{u"icon"_s, QcItemIconUrls::url(item.name)},
            {u"count"_s, stack.count},
            {u"label"_s, label},
            {u"tooltip"_s, QcInventoryModel::fullTooltipOf(*content, stack, label, language)},
            {u"enchantments"_s, QcEnchantmentTexts::linesOf(*content, stack, language).join(u", "_s)},
            {u"curseLines"_s, QcInventoryModel::tooltipCurseLines(*content, stack)},
            {u"glint"_s, QcGlintRule::shows(*content, stack)}};
}

void QcTradeController::update()
{
    QVariantList offers;
    if (isOpen()) {
        const QcClientTrading &trading = m_parts.session->trading();
        const QList<QcItemStack> &inventory = m_parts.session->inventory().allSlots();
        for (qsizetype i = 0; i < trading.state().offers.size(); ++i) {
            const QcMsg::TradeOffer &offer = trading.state().offers[i];
            QVariantList costs;
            for (const QcItemStack &cost : offer.costs) {
                costs.append(stackMap(cost));
            }
            offers.append(QVariantMap{{u"costs"_s, costs},
                                      {u"result"_s, stackMap(offer.result)},
                                      {u"uses"_s, offer.uses},
                                      {u"maxUses"_s, offer.maxUses},
                                      {u"soldOut"_s, offer.uses >= offer.maxUses},
                                      {u"affordable"_s, trading.affordable(static_cast<int>(i), inventory)}});
        }
    }
    m_offers = std::move(offers);
    setSelected(selected());
    emit changed();
}

void QcTradeController::reset()
{
    setSelected(0);
    update();
}
