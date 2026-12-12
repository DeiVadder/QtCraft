// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcScreenState.h"

#include "app/debug/QcAppLogging.h"
#include "app/session/QcSessionParts.h"
#include "clientcore/session/QcClientSession.h"

#include <algorithm>
#include <array>
#include <utility>

using namespace Qt::StringLiterals;

namespace {

// The command-line names in the order of QcScreenState::Overlay.
constexpr std::array<QStringView, 28> overlayNames{
    u"",
    u"inventory",
    u"creative",
    u"furnace",
    u"chest",
    u"trade",
    u"pause",
    u"settings",
    u"controls",
    u"gamepad",
    u"debug",
    u"texturepacks",
    u"character",
    u"lan",
    u"chat",
    u"sign",
    u"stonecutter",
    u"display",
    u"audio",
    u"interface",
    u"admin",
    u"enchanting",
    u"anvil",
    u"advancements",
    u"brewing",
    u"smithing",
    u"beacon",
    u"grindstone",
};
static_assert(overlayNames.size() == static_cast<std::size_t>(QcScreenState::Overlay::Grindstone) + 1, "a name for every overlay");

} // namespace

QcScreenState::QcScreenState(const QcSessionParts &parts, QObject *parent)
    : QObject(parent)
    , m_parts(parts)
{
    bool valid = false;
    const int keepAliveMs = qEnvironmentVariableIntValue("QTCRAFT_SCREEN_KEEP_ALIVE_MS", &valid);
    if (valid && keepAliveMs >= 0) {
        m_screenKeepAliveMs = keepAliveMs;
    } else if (qEnvironmentVariableIsSet("QTCRAFT_SCREEN_KEEP_ALIVE_MS")) {
        qCWarning(lcGame) << "Ignoring QTCRAFT_SCREEN_KEEP_ALIVE_MS" << qEnvironmentVariable("QTCRAFT_SCREEN_KEEP_ALIVE_MS")
                             << ": expected milliseconds >= 0";
    }
}

QString QcScreenState::overlayName(Overlay overlay)
{
    const auto index = static_cast<std::size_t>(overlay);
    return index < overlayNames.size() ? overlayNames[index].toString() : QString();
}

bool QcScreenState::isMenu(Overlay overlay)
{
    switch (overlay) {
    case Overlay::Pause:
    case Overlay::Settings:
    case Overlay::Display:
    case Overlay::Audio:
    case Overlay::Interface:
    case Overlay::Controls:
    case Overlay::Gamepad:
    case Overlay::Debug:
    case Overlay::TexturePacks:
    case Overlay::Character:
    case Overlay::Lan:
    case Overlay::Admin:
    case Overlay::Advancements:
        return true;
    default:
        return false;
    }
}

bool QcScreenState::isPauseMenu(Overlay overlay)
{
    return isMenu(overlay) && overlay != Overlay::Advancements;
}

bool QcScreenState::isFullScreen(Overlay overlay)
{
    return isSettingsPage(overlay) || overlay == Overlay::Admin || overlay == Overlay::Advancements;
}

bool QcScreenState::isSettingsPage(Overlay overlay)
{
    switch (overlay) {
    case Overlay::Settings:
    case Overlay::Display:
    case Overlay::Audio:
    case Overlay::Interface:
    case Overlay::Controls:
    case Overlay::Gamepad:
    case Overlay::Debug:
    case Overlay::TexturePacks:
        return true;
    // No default: a new overlay must be placed here (-Wswitch).
    case Overlay::None:
    case Overlay::Inventory:
    case Overlay::Creative:
    case Overlay::Furnace:
    case Overlay::Brewing:
    case Overlay::Chest:
    case Overlay::Trade:
    case Overlay::Pause:
    case Overlay::Character:
    case Overlay::Lan:
    case Overlay::Chat:
    case Overlay::Sign:
    case Overlay::Stonecutter:
    case Overlay::Enchanting:
    case Overlay::Anvil:
    case Overlay::Smithing:
    case Overlay::Beacon:
    case Overlay::Grindstone:
    case Overlay::Admin:
    case Overlay::Advancements:
        return false;
    }
    return false;
}

bool QcScreenState::isSlotScreen(Overlay overlay)
{
    switch (overlay) {
    case Overlay::Inventory:
    case Overlay::Creative:
    case Overlay::Furnace:
    case Overlay::Brewing:
    case Overlay::Chest:
    case Overlay::Trade:
    case Overlay::Stonecutter:
    case Overlay::Enchanting:
    case Overlay::Anvil:
    case Overlay::Smithing:
    case Overlay::Beacon:
    case Overlay::Grindstone:
        return true;
    // No default: a new overlay must be placed here (-Wswitch).
    case Overlay::None:
    case Overlay::Pause:
    case Overlay::Settings:
    case Overlay::Display:
    case Overlay::Audio:
    case Overlay::Interface:
    case Overlay::Controls:
    case Overlay::Gamepad:
    case Overlay::Debug:
    case Overlay::TexturePacks:
    case Overlay::Character:
    case Overlay::Lan:
    case Overlay::Chat:
    case Overlay::Sign:
    case Overlay::Admin:
    case Overlay::Advancements:
        return false;
    }
    return false;
}

QcScreenState::HudShown QcScreenState::hudShown(Overlay overlay, bool handbookOpen, bool dead)
{
    if (handbookOpen || isFullScreen(overlay)) {
        return HudShown::Nothing;
    }
    // Behind the death screen the status rows stay, as in the reference.
    if (dead) {
        return HudShown::StatusRows;
    }
    if (overlay == Overlay::None) {
        return HudShown::All;
    }
    // The chat line leaves the view free; only the world hint would lie under its input line.
    if (overlay == Overlay::Chat) {
        return HudShown::AllButHint;
    }
    return HudShown::StatusRows;
}

QcScreenState::SubScreen QcScreenState::subScreen(Overlay overlay)
{
    if (isSettingsPage(overlay)) {
        return SubScreen::Settings;
    }
    if (overlay == Overlay::Character) {
        return SubScreen::Character;
    }
    if (overlay == Overlay::Lan) {
        return SubScreen::Lan;
    }
    return overlay == Overlay::Admin ? SubScreen::Admin : SubScreen::None;
}

QcScreenState::SettingsPage QcScreenState::settingsPage(Overlay overlay)
{
    // The overlays that open another page than the graphics page.
    static constexpr std::array<std::pair<Overlay, SettingsPage>, 6> pages{{
        {Overlay::Audio, SettingsPage::Audio},
        {Overlay::Controls, SettingsPage::Controls},
        {Overlay::Gamepad, SettingsPage::Controller},
        {Overlay::Interface, SettingsPage::Interface},
        {Overlay::TexturePacks, SettingsPage::TexturePacks},
        {Overlay::Debug, SettingsPage::Advanced},
    }};
    const auto found = std::ranges::find(pages, overlay, &std::pair<Overlay, SettingsPage>::first);
    return found != pages.end() ? found->second : SettingsPage::Graphics;
}

QcScreenState::Overlay QcScreenState::subScreenReturn(Overlay overlay)
{
    if (overlay == Overlay::Debug || subScreen(overlay) == SubScreen::None) {
        return Overlay::None;
    }
    return Overlay::Pause;
}

std::optional<QcScreenState::Overlay> QcScreenState::overlayFromName(QStringView name)
{
    for (std::size_t index = 0; index < overlayNames.size(); ++index) {
        if (overlayNames[index] == name) {
            return static_cast<Overlay>(index);
        }
    }
    return std::nullopt;
}

void QcScreenState::setPhase(Phase phase, const QString &status)
{
    if (m_statusText != status) {
        m_statusText = status;
        emit statusChanged();
    }
    if (m_phase != phase) {
        m_phase = phase;
        // The input is off before the phase is told (interrupted, mouseFreed first).
        setInputEnabled(playing());
        emit phaseChanged();
        emit worldInputChanged();
    }
}

void QcScreenState::setStarting(bool starting)
{
    if (starting == m_starting) {
        return;
    }
    m_starting = starting;
    emit startingChanged();
}

void QcScreenState::setSceneryShown(bool shown)
{
    if (shown == m_sceneryShown) {
        return;
    }
    m_sceneryShown = shown;
    emit sceneryShownChanged();
}

void QcScreenState::setInputEnabled(bool enabled)
{
    if (m_inputEnabled == enabled) {
        return;
    }

    m_inputEnabled = enabled;
    if (!enabled) {
        emit interrupted();
        emit mouseFreed();
    }
    emit inputEnabledChanged();
    emit worldInputChanged();
}

void QcScreenState::setOverlay(Overlay overlay)
{
    if (overlayNames.size() <= static_cast<std::size_t>(overlay)) {
        qCWarning(lcGame) << "Ignoring unknown overlay" << static_cast<int>(overlay);
        return;
    }
    // The same screen again changes nothing (screens set it on every click of their buttons).
    if (m_overlay == overlay) {
        return;
    }

    if (overlay == Overlay::Advancements) {
        m_advancementsReturn = m_overlay == Overlay::Pause ? Overlay::Pause : Overlay::None;
    }
    m_overlay = overlay;
    emit interrupted();
    if (m_overlay != Overlay::Chat) {
        m_chatStart.clear();
    }
    closeSessionScreens();
    emit overlayChanged();
    // Opening a screen frees the mouse; closing the last one captures it again without a click.
    emit worldInputChanged();
}

void QcScreenState::closeAdvancements()
{
    if (m_overlay != Overlay::Advancements) {
        qCWarning(lcGame) << "Ignoring closeAdvancements: the overlay is" << overlayName(m_overlay) << "instead of the advancements";
        return;
    }

    setOverlay(m_advancementsReturn);
}

void QcScreenState::closeSubScreen(SubScreen closed)
{
    const int value = static_cast<int>(closed);
    if (value <= static_cast<int>(SubScreen::None) || value > static_cast<int>(SubScreen::Admin)) {
        qCWarning(lcGame) << "Ignoring closeSubScreen" << value << ": not a sub-screen of the pause menu";
        return;
    }
    // The overlay moved on already and closed the sub-screen: it decides where the menu is.
    if (subScreen() != closed) {
        return;
    }

    setOverlay(subScreenReturn());
}

void QcScreenState::closeSessionScreens() const
{
    if (!m_parts.session) {
        return;
    }

    m_parts.session->setMining(false);
    // A screen opening or closing lets a drawn bow go without a shot.
    m_parts.session->cancelUse();
    // Leaving the inventory hands back the grid contents (and closes a crafting table); leaving
    // the furnace or chest screen closes the block.
    if (m_overlay != Overlay::Inventory) {
        m_parts.session->inventoryMirror().closeCrafting();
    }
    if (m_overlay != Overlay::Furnace && m_overlay != Overlay::Brewing && m_overlay != Overlay::Chest) {
        m_parts.session->closeMachine();
    }
    if (m_overlay != Overlay::Trade) {
        m_parts.session->trading().close();
    }
    if (m_overlay != Overlay::Stonecutter) {
        m_parts.session->stonecutter().close();
    }
    if (m_overlay != Overlay::Enchanting) {
        m_parts.session->enchanting().close();
    }
    if (m_overlay != Overlay::Anvil) {
        m_parts.session->anvil().close();
    }
    if (m_overlay != Overlay::Smithing) {
        m_parts.session->smithing().close();
    }
    if (m_overlay != Overlay::Beacon) {
        m_parts.session->beacon().close();
    }
    if (m_overlay != Overlay::Grindstone) {
        m_parts.session->grindstone().close();
    }
    // A sign editor closed another way (another screen) sends the lines as typed so far
    // (QcSignController::edit; the server cleans them). On death the typed text is lost: the
    // server refuses edits from dead players and sends the sign's text back.
    QcClientSignEditor &sign = m_parts.session->signEditor();
    if (m_overlay != Overlay::Sign && sign.isOpen()) {
        sign.write(sign.lines());
    }
}

void QcScreenState::openChat(const QString &start)
{
    m_chatStart = start;
    setOverlay(Overlay::Chat);
}

void QcScreenState::craftingOpened()
{
    setOverlay(Overlay::Inventory);
}

void QcScreenState::gameModeChanged(QcGameModes::Rules rules)
{
    // A spectator uses no screen of items (decision E-730): it closes, which tells the server.
    if (isSlotScreen(m_overlay) && !rules.interacts) {
        setOverlay(Overlay::None);
        return;
    }

    // An operator changed the mode while the creative inventory was open: the usual one instead.
    if (m_overlay == Overlay::Creative && !rules.itemCatalogue) {
        setOverlay(Overlay::Inventory);
    }
}

void QcScreenState::machineOpened(bool container, bool brewing)
{
    setOverlay(container ? Overlay::Chest : brewing ? Overlay::Brewing : Overlay::Furnace);
}

void QcScreenState::machineClosed()
{
    if (m_overlay == Overlay::Furnace || m_overlay == Overlay::Brewing || m_overlay == Overlay::Chest) {
        setOverlay(Overlay::None);
    }
}

void QcScreenState::tradeOpened()
{
    setOverlay(Overlay::Trade);
}

void QcScreenState::tradeClosed()
{
    if (m_overlay == Overlay::Trade) {
        setOverlay(Overlay::None);
    }
}

void QcScreenState::signOpened()
{
    setOverlay(Overlay::Sign);
}

void QcScreenState::workstationOpened(Overlay overlay)
{
    setOverlay(overlay);
}

void QcScreenState::workstationClosed(Overlay overlay)
{
    if (m_overlay == overlay) {
        setOverlay(Overlay::None);
    }
}

void QcScreenState::healthChanged(bool dead)
{
    if (!dead) {
        // Respawned: back into the world with the mouse captured.
        emit worldInputChanged();
        return;
    }

    setOverlay(Overlay::None);
    emit mouseFreed();
    // Releases on the death screen go to QML; forget held keys so nothing sticks after respawn.
    emit interrupted();
    if (m_parts.session) {
        m_parts.session->setMining(false);
        m_parts.session->cancelUse();
    }
}

void QcScreenState::creditsChanged(bool shown)
{
    if (!shown && m_parts.session && m_parts.session->isDead()) {
        return;
    }
    healthChanged(shown);
}

void QcScreenState::sessionDisconnected(const QString &reason)
{
    if (m_phase != Phase::Menu) {
        // The disconnect screen shows the reason and leads back to the menu.
        emit mouseFreed();
        setPhase(Phase::Disconnected, reason);
    }
}
