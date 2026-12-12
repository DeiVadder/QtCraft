// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "common/gameplay/QcGameMode.h"

#include <QObject>
#include <QString>
#include <QtQmlIntegration/qqmlintegration.h>

#include <optional>

struct QcSessionParts;

// What the window shows (decision E-530): the phase (menu, loading, world, error, disconnect),
// its status text, the in-game screen on top of the world and whether the world takes keyboard
// and mouse. Changing the screen closes the session's screens that are no longer shown (crafting,
// machine, trading); the machine, trading and crafting screens of the session and the player's
// death change it here. The input does not know this class's owner: it follows the signals
// (interrupted, mouseFreed, worldInputChanged), which keep the order "forget held keys, close the
// session's screens, overlayChanged, capture the mouse again". Lives in the GUI thread beside
// QcGameController, which owns it and forwards its properties to QML.
class QcScreenState : public QObject
{
    Q_OBJECT
    QML_ANONYMOUS
    // QML names the values with their enum (GameController.Overlay.None, GameController.SubScreen.None):
    // unscoped, the None of several enums would clash.
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    // The sub-screen of the pause menu the overlay names (GameController.screens.subScreen).
    Q_PROPERTY(QcScreenState::SubScreen subScreen READ subScreen NOTIFY overlayChanged FINAL)
    // The page of the settings the overlay opens (GameController.screens.settingsPage).
    Q_PROPERTY(QcScreenState::SettingsPage settingsPage READ settingsPage NOTIFY overlayChanged FINAL)
    // Where closing the open sub-screen leads (GameController.screens.subScreenReturn): None (the
    // world) from the debug options, else the pause menu.
    Q_PROPERTY(QcScreenState::Overlay subScreenReturn READ subScreenReturn NOTIFY overlayChanged FINAL)
    // A camera flight shows behind the main menu or the credits (GameController.screens.sceneryShown,
    // decisions E-1668, E-1669): the world is drawn there and their background lets it through.
    Q_PROPERTY(bool sceneryShown READ sceneryShown NOTIFY sceneryShownChanged FINAL)

public:
    // What the window shows: the main menu, the loading screen, the world, the error screen (a
    // world that could not start or save; statusText says why) or the disconnect screen (the
    // session ended, statusText says why). QML compares against GameController.Phase.Playing etc.
    enum class Phase { Menu, Loading, Playing, Error, Disconnected };
    Q_ENUM(Phase)
    // In-game screen on top of the world (GameController.Overlay in QML): none, the inventory, the
    // creative inventory, an open machine (furnace) or container (chest), a villager's trading
    // screen, the pause menu, the settings (at the general page, the key table, the controller
    // page, the debug options or the texture packs), the character screen, open to LAN, the chat
    // line, the editor of a sign (decision E-766), the stonecutter (decision E-785) or the settings
    // at the display options (decision E-835), the audio page or the interface page (decision E-845),
    // "Manage server" (decision E-863) or the tree of the adventure guide (decision E-924). Settings
    // opens the graphics page, which begins with the display options; Debug opens the advanced page.
    enum class Overlay {
        None,
        Inventory,
        Creative,
        Furnace,
        Chest,
        Trade,
        Pause,
        Settings,
        Controls,
        Gamepad,
        Debug,
        TexturePacks,
        Character,
        Lan,
        Chat,
        Sign,
        Stonecutter,
        Display,
        Audio,
        Interface,
        Admin,
        Enchanting,
        Anvil,
        Advancements,
        Brewing,
        Smithing,
        Beacon,
        Grindstone,
    };
    Q_ENUM(Overlay)
    // How much of the HUD shows behind the screens (GameController.HudShown in QML, decision
    // E-927), from least to most: nothing behind a full-screen screen (the settings, "Manage
    // server", the advancements, the handbook); the status rows (hotbar, experience, hearts, food,
    // armour, time of day, effects) behind a screen over the world (inventories, machines, the
    // pause menu, the character screen, LAN, the sign) and the death screen; everything but the world hint while the
    // chat line is open; everything in the world.
    enum class HudShown { Nothing, StatusRows, AllButHint, All };
    Q_ENUM(HudShown)
    // The screens the pause menu opens over its card (GameController.SubScreen in QML): none, the
    // settings (at any of their pages), the character screen, open to LAN or "Manage server".
    enum class SubScreen { None, Settings, Character, Lan, Admin };
    Q_ENUM(SubScreen)
    // The pages of the settings in the order of their side bar (GameController.SettingsPage in QML,
    // decision E-845): graphics (with the display options), audio, controls (the key table),
    // controller, interface, texture packs, advanced (with the debug options), the benchmark
    // (decision E-1310) and about.
    enum class SettingsPage { Graphics, Audio, Controls, Controller, Interface, TexturePacks, Advanced, Benchmark, About };
    Q_ENUM(SettingsPage)

    explicit QcScreenState(const QcSessionParts &parts, QObject *parent = nullptr);

    // The name of an overlay on the command line (--overlay): "" for none, else "inventory",
    // "creative", "furnace", "chest", "trade", "pause", "settings", "controls", "gamepad", "debug",
    // "texturepacks", "character", "lan", "chat", "sign", "stonecutter", "display", "audio",
    // "interface", "admin", "enchanting", "anvil", "advancements", "brewing", "smithing",
    // "beacon" or "grindstone".
    static QString overlayName(Overlay overlay);
    // The pause menu and the screens it opens (settings, character, LAN, manage server) and the
    // advancements (decision E-924): the world waits behind them, and the window draws at the
    // background frame rate (decision E-835).
    static bool isMenu(Overlay overlay);
    // The pause menu and the screens it opens (settings, character, LAN, manage server): one
    // PauseMenu shows them all (GameController.pauseMenuOpen); the menus of isMenu() without the
    // advancements.
    static bool isPauseMenu(Overlay overlay);
    // The full-screen screens (decision E-927): the settings at any page, "Manage server" and the
    // advancements cover the world and the HUD completely, as the handbook does.
    static bool isFullScreen(Overlay overlay);
    // The pages of the settings (Settings, Display, Audio, Interface, Controls, Gamepad, Debug,
    // TexturePacks): one SettingsScreen shows them, each at its page.
    static bool isSettingsPage(Overlay overlay);
    // The screens with item slots (inventory, creative, furnace, chest, trade, stonecutter,
    // enchanting, anvil, smithing, beacon): the pad picks up and puts down there (decision E-583).
    static bool isSlotScreen(Overlay overlay);
    // How much of the HUD shows with `overlay` open, the handbook open or not and the player dead
    // (the death screen) or not (decision E-927).
    static HudShown hudShown(Overlay overlay, bool handbookOpen, bool dead);
    // The sub-screen of the pause menu that shows `overlay`; None for any other overlay.
    static SubScreen subScreen(Overlay overlay);
    // The page of the settings `overlay` opens: the settings and the display options the graphics
    // page (it begins with them), the debug options the advanced page; Graphics for an overlay that
    // is no page of the settings.
    static SettingsPage settingsPage(Overlay overlay);
    // Where closing the sub-screen that shows `overlay` leads: the debug options open from the world
    // (debug options key) and return there (None), the other sub-screens to the pause menu; None for
    // an overlay that is no sub-screen.
    static Overlay subScreenReturn(Overlay overlay);
    [[nodiscard]] static std::optional<Overlay> overlayFromName(QStringView name);

    Phase phase() const { return m_phase; }
    bool playing() const { return m_phase == Phase::Playing; }
    QString statusText() const { return m_statusText; }
    // A new phase also enables the world's input in the world and disables it elsewhere.
    void setPhase(Phase phase, const QString &status = {});
    // The program is still starting: the start screen covers the menu (decision E-943).
    bool starting() const { return m_starting; }
    void setStarting(bool starting);
    bool sceneryShown() const { return m_sceneryShown; }
    void setSceneryShown(bool shown);
    // Input reaches the world (set with the phase; a benchmark or a test may set it on its own).
    bool inputEnabled() const { return m_inputEnabled; }
    void setInputEnabled(bool enabled);
    // In-game screen on top of the world.
    Overlay overlay() const { return m_overlay; }
    void setOverlay(Overlay overlay);
    // Closes the advancements: back to the pause menu when they opened from it, else to the world.
    // Refused with a warning while another overlay is open.
    void closeAdvancements();
    SubScreen subScreen() const { return subScreen(overlay()); }
    SettingsPage settingsPage() const { return settingsPage(overlay()); }
    Overlay subScreenReturn() const { return subScreenReturn(overlay()); }
    // The sub-screen `closed` of the pause menu closed itself (its back entry, Esc, the pad's B):
    // the overlay goes where subScreenReturn() leads. Nothing happens when the overlay names another
    // screen already (the sub-screen closed because the overlay changed). None and values outside
    // the enumeration are refused with a warning.
    Q_INVOKABLE void closeSubScreen(QcScreenState::SubScreen closed);
    // How long a closed screen stays loaded (LazyScreen in QML, decision E-691): 60 s, or
    // QTCRAFT_SCREEN_KEEP_ALIVE_MS (tests and measurements unload at once with 0).
    int screenKeepAliveMs() const { return m_screenKeepAliveMs; }
    // QTCRAFT_UI_STATS=1: LazyScreen logs how long each screen took to make (decision E-690).
    bool logScreenCreation() const { return m_logScreenCreation; }
    // Text the chat line starts with when it opens ("/" for the command key).
    QString chatStart() const { return m_chatStart; }
    // Opens the chat line with `start` already typed.
    void openChat(const QString &start);

    // The session opened a crafting table: the inventory screen shows its grid.
    void craftingOpened();
    // The session's game mode changed to one with these `rules`: an open creative inventory becomes
    // the usual one without the catalogue, and a spectator's screens of items close.
    void gameModeChanged(QcGameModes::Rules rules);
    // The session opened a machine: the chest screen for a container, the brewing screen for a
    // stand, else the furnace screen.
    void machineOpened(bool container, bool brewing);
    // The session closed the machine (or the server did): its screen closes.
    void machineClosed();
    void tradeOpened();
    void tradeClosed();
    // The server opened the editor of a sign.
    void signOpened();
    // The server opened the workstation screen `overlay` (stonecutter, enchanting table E-864,
    // anvil E-866, smithing table E-1115, beacon E-1142): it replaces the screen shown.
    void workstationOpened(Overlay overlay);
    // The server closed the workstation screen `overlay`: it closes if it is still shown.
    void workstationClosed(Overlay overlay);
    // The player died (screens close, held keys and buttons are forgotten, the mouse is freed for
    // the death screen) or respawned (the world takes the mouse back).
    void healthChanged(bool dead);
    // The credits began or ended (decision E-1265): like a death and a respawn for the screens,
    // but credits that end while the player is dead leave the mouse to the death screen.
    void creditsChanged(bool shown);
    // The session ended with `reason` (translated, E-094): the disconnect screen, unless the menu
    // is shown already.
    void sessionDisconnected(const QString &reason);

signals:
    void phaseChanged();
    void statusChanged();
    void startingChanged();
    void sceneryShownChanged();
    void inputEnabledChanged();
    void overlayChanged();
    // Held keys and the latches built on them are to be forgotten (sent before anything else of a
    // change that takes the world's input away).
    void interrupted();
    // The mouse is to be freed now (input disabled, death, disconnect).
    void mouseFreed();
    // Whether the world takes the input may have changed: the mouse capture follows (sent last).
    void worldInputChanged();

private:
    // Stops mining and a drawn bow and closes the session's screens that `m_overlay` no longer shows.
    void closeSessionScreens() const;

    const QcSessionParts &m_parts;
    Phase m_phase = Phase::Menu;
    QString m_statusText;
    bool m_starting = true;
    bool m_sceneryShown = false;
    bool m_inputEnabled = false;
    Overlay m_overlay = Overlay::None;
    // Where closeAdvancements() leads: set each time the advancements open.
    Overlay m_advancementsReturn = Overlay::None;
    int m_screenKeepAliveMs = 60000;
    bool m_logScreenCreation = qEnvironmentVariableIntValue("QTCRAFT_UI_STATS") == 1;
    QString m_chatStart;
};
