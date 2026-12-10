// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "app/debug/QcDebugSettings.h"
#include "app/display/QcDisplaySettings.h"
#include "app/input/QcKeyControlsForeign.h"
#include "app/models/QcUiScaling.h"
#include "app/settings/QcAudioSettings.h"
#include "app/settings/QcCharacterSettings.h"
#include "app/settings/QcDiagnosticsSettings.h"
#include "app/settings/QcGamepadOptions.h"
#include "app/settings/QcRenderSettings.h"
#include "app/settings/QcSceneOverrides.h"
#include "app/settings/QcTexturePackController.h"
#include "clientcore/camera/QcCamera.h"
#include "clientcore/settings/QcGameSettings.h"

#include <QObject>
#include <QString>
#include <QTimer>
#include <QtQmlIntegration/qqmlintegration.h>

#include <optional>

class QcAudioEngine;
class QcWorldLibraryController;
struct QcSessionParts;

// The player's settings (GameController.settings), stored in a file below the data root
// (QTCRAFT_DATA_DIR in tests): view distance, field of view and its effects, mouse, labels, language, UI scale, camera mode
// and keys, with the volumes, the character's look and the debug display as their own objects. The accessors
// are the QML properties of this one responsibility. A change is stored saveDelayMs after the last one
// (a slider writes once when it rests); the session ending, the game quitting and the controller's end
// store a waiting change at once, so no screen has to store anything.
class QcSettingsController : public QObject
{
    Q_OBJECT
    // GameSettings in QML, for its enumerations (GameSettings.CameraMode.Behind).
    QML_NAMED_ELEMENT(GameSettings)
    QML_UNCREATABLE("Provided by GameController.settings")
    Q_PROPERTY(int viewDistance READ viewDistance WRITE setViewDistance NOTIFY viewDistanceChanged FINAL)
    // The range of the view distance slider (decision E-1320): from the shortest to the longest
    // usual one, or to the extreme one with extremeViewDistance; beyond longestUsualViewDistance
    // the screen warns about memory and graphics load.
    Q_PROPERTY(int minViewDistance READ minViewDistance CONSTANT FINAL)
    Q_PROPERTY(int longestUsualViewDistance READ longestUsualViewDistance CONSTANT FINAL)
    Q_PROPERTY(int extremeMaxViewDistance READ extremeMaxViewDistance CONSTANT FINAL)
    Q_PROPERTY(int maxViewDistance READ maxViewDistance NOTIFY viewDistanceLimitChanged FINAL)
    Q_PROPERTY(bool extremeViewDistance READ extremeViewDistance WRITE setExtremeViewDistance NOTIFY viewDistanceLimitChanged FINAL)
    Q_PROPERTY(double fieldOfView READ fieldOfView WRITE setFieldOfView NOTIFY settingsChanged FINAL)
    // Share (0..1) of the field-of-view widening while sprinting (decision E-280).
    Q_PROPERTY(double fovEffects READ fovEffects WRITE setFovEffects NOTIFY settingsChanged FINAL)
    Q_PROPERTY(double mouseSensitivity READ mouseSensitivity WRITE setMouseSensitivity NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool invertMouse READ invertMouse WRITE setInvertMouse NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool showLabels READ showLabels WRITE setShowLabels NOTIFY settingsChanged FINAL)
    // Photo mode: hiding the HUD hides the hand as well (decision E-692).
    Q_PROPERTY(bool photoHidesHand READ photoHidesHand WRITE setPhotoHidesHand NOTIFY settingsChanged FINAL)
    // A world hosted in the game pauses when the window loses the focus (decision E-877).
    Q_PROPERTY(bool pauseOnFocusLoss READ pauseOnFocusLoss WRITE setPauseOnFocusLoss NOTIFY settingsChanged FINAL)
    // A camera flight shows behind the main menu (decision E-1669).
    Q_PROPERTY(bool menuFlight READ menuFlight WRITE setMenuFlight NOTIFY settingsChanged FINAL)
    // Explosions near the player shake the camera (decision E-879).
    Q_PROPERTY(bool cameraShake READ cameraShake WRITE setCameraShake NOTIFY settingsChanged FINAL)
    // "" follows the system language; otherwise a locale name such as "de".
    Q_PROPERTY(QString language READ language WRITE requestLanguage NOTIFY settingsChanged FINAL)
    // The language the UI shows now ("en", "de"), also after a switch at runtime.
    Q_PROPERTY(QString contentLanguage READ contentLanguage NOTIFY contentLanguageChanged FINAL)
    // Where the on-screen keyboard puts y and z: the keyboard of the UI language (QWERTZ in German).
    Q_PROPERTY(QcSettingsController::KeyboardLayout keyboardLayout READ keyboardLayout NOTIFY contentLanguageChanged FINAL)
    // GameSettings.CameraMode.FirstPerson, Behind, Front or Side.
    Q_PROPERTY(QcSettingsController::CameraMode cameraMode READ cameraMode WRITE setCameraMode NOTIFY settingsChanged FINAL)
    // Size of the HUD and the screens (decision E-725): UiScaling.Step.Percent75 … Percent200, relative to the window (E-875).
    Q_PROPERTY(QcUiScaling::Step uiScale READ uiScale WRITE setUiScale NOTIFY settingsChanged FINAL)
    // GameSettings.TextureFiltering.Off, X2, X4 or X8 (decision E-721).
    Q_PROPERTY(QcSettingsController::TextureFiltering textureFiltering READ textureFiltering WRITE setTextureFiltering NOTIFY
                   settingsChanged FINAL)
    // Classic or realistic render mode, its quality and exposure (decision E-899).
    Q_PROPERTY(QcRenderSettings *rendering READ rendering CONSTANT FINAL)
    // The player's keys.
    Q_PROPERTY(QcKeyControls *keys READ keys CONSTANT FINAL)
    Q_PROPERTY(QcAudioSettings *audio READ audio CONSTANT FINAL)
    // Window mode, screen, VSync and frame rate limits (decision E-835).
    Q_PROPERTY(QcDisplaySettings *display READ display CONSTANT FINAL)
    // The log file, crash reports and diagnostics bundles (decision E-834).
    Q_PROPERTY(QcDiagnosticsSettings *diagnostics READ diagnostics CONSTANT FINAL)
    Q_PROPERTY(QcCharacterSettings *character READ character CONSTANT FINAL)
    // Debug display level and visualisations (decision E-225).
    Q_PROPERTY(QcDebugSettings *debug READ debug CONSTANT FINAL)
    // Texture packs and their order (decision E-297).
    Q_PROPERTY(QcTexturePackController *texturePacks READ texturePacks CONSTANT FINAL)
    // The gamepad page: profiles, buttons, the radial menu alone (decisions E-610, E-611, E-614).
    Q_PROPERTY(QcGamepadOptions *gamepad READ gamepadOptions CONSTANT FINAL)

public:
    // QcCameraMode for QML, in its order.
    enum class CameraMode { FirstPerson, Behind, Front, Side };
    Q_ENUM(CameraMode)
    // Most samples along a slanted footprint (decision E-721); the value is the sample count.
    enum class TextureFiltering { Off = 1, X2 = 2, X4 = 4, X8 = 8 };
    Q_ENUM(TextureFiltering)
    // The letters of a keyboard, by where y and z sit.
    enum class KeyboardLayout { Qwerty, Qwertz };
    Q_ENUM(KeyboardLayout)

    QcSettingsController(const QcSessionParts &parts, const QcWorldLibraryController &library, QcAudioEngine *audio,
                         QObject *parent = nullptr);
    ~QcSettingsController() override;
    Q_DISABLE_COPY_MOVE(QcSettingsController)

    // How long after the last change the settings are stored.
    static constexpr int saveDelayMs = 300;

    static QString settingsPath();
    // Language stored in the settings ("" = system).
    static QString storedLanguage();
    void loadSettings();
    // Stores the settings now.
    void saveSettings();
    // A change waits for its save (saveDelayMs after the last change).
    bool savePending() const { return m_saveTimer.isActive(); }
    // Stores a change that waits for its save now (the session ends, the game quits).
    void flushPendingSave();
    // The camera mode and debug display set since the load are the run's scene options (command
    // line): used, but the stored values are written in their place until the player changes each.
    void keepSceneOptionsUnsaved();
    // View distance from the command line: used now, but not written to the settings. It may be
    // extreme without the setting (a measurement on a strong computer).
    void overrideViewDistance(int chunks);
    // Camera mode of a benchmark run (decision E-1314): used now, not written to the settings.
    void overrideCameraMode(QcCameraMode mode);

    int viewDistance() const { return m_viewDistance; }
    // Clamped to minViewDistance..maxViewDistance.
    void setViewDistance(int chunks);
    int minViewDistance() const { return QcGameSettings::minViewDistance; }
    int longestUsualViewDistance() const { return QcGameSettings::maxViewDistance; }
    int extremeMaxViewDistance() const { return QcGameSettings::extremeMaxViewDistance; }
    int maxViewDistance() const { return QcViewDistance::longestFor(extremeViewDistance()); }
    bool extremeViewDistance() const { return m_extremeViewDistance; }
    // Switched off, a longer view distance comes back to the longest usual one.
    void setExtremeViewDistance(bool extreme);
    double fieldOfView() const { return m_fieldOfView; }
    void setFieldOfView(double degrees);
    double fovEffects() const { return m_fovEffects; }
    void setFovEffects(double share);
    double mouseSensitivity() const { return m_mouseSensitivity; }
    void setMouseSensitivity(double sensitivity);
    bool invertMouse() const { return m_invertMouse; }
    void setInvertMouse(bool invert);
    // Profiles, buttons and the radial menu alone of the gamepads (decisions E-541, E-610, E-611).
    const QcGamepadSettings &gamepad() const { return m_gamepad->settings(); }
    QcGamepadOptions *gamepadOptions() const { return m_gamepad; }
    // Labels floating in the world (decision E-222); the label key switches them.
    bool showLabels() const { return m_showLabels; }
    void setShowLabels(bool show);
    bool photoHidesHand() const { return m_photoHidesHand; }
    void setPhotoHidesHand(bool hides);
    bool pauseOnFocusLoss() const { return m_pauseOnFocusLoss; }
    void setPauseOnFocusLoss(bool pause);
    bool menuFlight() const { return m_menuFlight; }
    void setMenuFlight(bool shown);
    bool cameraShake() const { return m_cameraShake; }
    void setCameraShake(bool shake);
    QString language() const { return m_languageSetting; }
    // Stores the choice and asks the application to switch the UI language now.
    void requestLanguage(const QString &requested);
    // First person, behind, front or side; the camera view key cycles through them.
    CameraMode cameraMode() const { return static_cast<CameraMode>(m_cameraMode); }
    void setCameraMode(CameraMode mode);
    QcCameraMode cameraModeValue() const { return m_cameraMode; }
    void setCameraModeValue(QcCameraMode mode);
    QcUiScaling::Step uiScale() const { return QcUiScaling::fromValue(m_uiScale); }
    void setUiScale(QcUiScaling::Step step);
    TextureFiltering textureFiltering() const { return m_textureFiltering; }
    void setTextureFiltering(TextureFiltering filtering);
    // Samples of the choice, for the renderer (1: plain mip mapping).
    int textureFilteringSamples() const { return static_cast<int>(m_textureFiltering); }
    QcRenderSettings *rendering() const { return m_rendering; }
    QcKeyControls *keys() const { return m_keyControls; }
    QcAudioSettings *audio() const { return m_audio; }
    QcDisplaySettings *display() const { return m_display; }
    QcDiagnosticsSettings *diagnostics() const { return m_diagnostics; }
    QcCharacterSettings *character() const { return m_character; }
    QcDebugSettings *debug() const { return m_debug; }
    QcTexturePackController *texturePacks() const { return m_texturePacks; }

    // Language used for content names (block and item labels).
    QString contentLanguage() const { return m_contentLanguage; }
    void setContentLanguage(const QString &language);
    KeyboardLayout keyboardLayout() const { return keyboardLayoutOf(contentLanguage()); }
    // The keyboard of the UI language `language` ("de": QWERTZ; every other: QWERTY).
    [[nodiscard]] static KeyboardLayout keyboardLayoutOf(const QString &language);

signals:
    void settingsChanged();
    void viewDistanceChanged();
    void viewDistanceLimitChanged();
    void contentLanguageChanged();
    // The application installs the translator for `language` ("" = system) and retranslates.
    void languageChangeRequested(const QString &language);

private:
    // The values to store, as they are now.
    QcGameSettings currentSettings() const;
    // A change: stored saveDelayMs after the last one.
    void scheduleSave() { m_saveTimer.start(); }
    // Stores the settings when they differ from the stored ones.
    void saveIfChanged();
    // Sets the view distance clamped to the range with or without the extreme ones.
    void changeViewDistance(int chunks, bool extreme);
    // Sets one of the plain settings (a number already clamped, a switch) and tells QML when it
    // changed: the one place that writes them.
    template<typename T>
    void setValue(T QcSettingsController::*setting, T value)
    {
        if (this->*setting != value) {
            this->*setting = value;
            emit settingsChanged();
        }
    }

    const QcSessionParts &m_parts;
    QcKeyControls *m_keyControls = nullptr;
    QcAudioSettings *m_audio = nullptr;
    QcDisplaySettings *m_display = nullptr;
    QcDiagnosticsSettings *m_diagnostics = nullptr;
    QcCharacterSettings *m_character = nullptr;
    QcDebugSettings *m_debug = nullptr;
    QcTexturePackController *m_texturePacks = nullptr;
    QcGamepadOptions *m_gamepad = nullptr;
    QcRenderSettings *m_rendering = nullptr;
    int m_viewDistance = QcGameSettings::defaultViewDistance;
    bool m_extremeViewDistance = false;
    double m_fieldOfView = QcCamera::defaultFieldOfView;
    double m_fovEffects = QcGameSettings::defaultFovEffects;
    double m_mouseSensitivity = QcGameSettings::defaultMouseSensitivity;
    bool m_invertMouse = false;
    bool m_showLabels = true;
    bool m_photoHidesHand = true;
    bool m_pauseOnFocusLoss = false;
    bool m_menuFlight = true;
    bool m_cameraShake = true;
    QString m_languageSetting;
    QcCameraMode m_cameraMode = QcCameraMode::FirstPerson;
    QcUiScale::Step m_uiScale = QcUiScale::defaultStep;
    TextureFiltering m_textureFiltering = static_cast<TextureFiltering>(QcGameSettings::defaultTextureFiltering);
    QString m_contentLanguage = QStringLiteral("en");
    QcGameSettings m_storedSettings;
    // The scene options of the command line, not stored until the player changes them.
    // NOLINT(qc-member-access): the object itself; its hold and release calls are its own accessors.
    QcSceneOverrides m_sceneOverrides;
    // NOLINT(qc-member-access): the timer object itself; savePending() reads it, start and stop are its own calls.
    QTimer m_saveTimer;
};
