// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/input/QcGameInput.h"

#include "app/controllers/QcHandbookController.h"
#include "app/controllers/QcScreenState.h"
#include "app/debug/QcAppLogging.h"
#include "app/session/QcSessionParts.h"
#include "app/settings/QcSettingsController.h"
#include "audio/QcAudioEngine.h"
#include "clientcore/camera/QcMouseLook.h"
#include "clientcore/session/QcClientSession.h"
#include "common/content/registry/QcSoundKeys.h"
#include "common/core/QcDowncast.h"

#include <QCoreApplication>
#include <QCursor>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QQuickItem>
#include <QQuickWindow>
#include <QWheelEvent>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace {

// The topmost visible item under the mouse, children in front of their parents and higher z first.
QQuickItem *topmostItemAt(QQuickItem *item, QPointF scenePosition)
{
    if (!item->isVisible() || !item->isEnabled()) {
        return nullptr;
    }

    QList<QQuickItem *> children = item->childItems();
    std::ranges::stable_sort(children, [](const QQuickItem *a, const QQuickItem *b) { return a->z() > b->z(); });
    for (QQuickItem *child : std::as_const(children)) {
        if (QQuickItem *hit = topmostItemAt(child, scenePosition)) {
            return hit;
        }
    }
    return item->contains(item->mapFromScene(scenePosition)) ? item : nullptr;
}

} // namespace

QcGameInput::QcGameInput(Screens screens, const QcSessionParts &parts, QcSettingsController &settings, QcAudioEngine *audio,
                         QObject *parent)
    : QObject(parent)
    , m_screens(screens)
    , m_parts(parts)
    , m_settings(settings)
    , m_audio(audio)
    , m_radial(QcInventory::hotbarSize)
{
    // On the application: shortcut overrides go to the focused item, not to the window.
    if (QCoreApplication *application = QCoreApplication::instance()) {
        application->installEventFilter(this);
    }
    // Connected first, so a change of the screens reaches the input before anything else.
    connect(&m_screens.state, &QcScreenState::interrupted, this, &QcGameInput::clearKeys);
    connect(&m_screens.state, &QcScreenState::mouseFreed, this, &QcGameInput::releaseMouse);
    connect(&m_screens.state, &QcScreenState::worldInputChanged, this, &QcGameInput::syncCapture);
}

QcGameInput::~QcGameInput()
{
    if (qGuiApp) {
        setCursorHidden(false);
    }
    if (QCoreApplication *application = QCoreApplication::instance()) {
        application->removeEventFilter(this);
    }
}

QcMouseCapture::Situation QcGameInput::situation() const
{
    return {worldInput(), m_parts.window && m_parts.window->isActive(), m_backgroundRun, QGuiApplication::mouseButtons()};
}

void QcGameInput::syncCapture()
{
    applyCapture(m_capture.update(situation()));
    if (m_capture.returnedWithoutCapture()) {
        qCInfo(lcInput) << "Mouse capture: back in the world, left free"
                        << (m_backgroundRun ? "(scripted run)" : "(window not active)");
    }
}

void QcGameInput::releaseMouse()
{
    if (m_capture.captured()) {
        m_capture.released();
        applyCapture(QcMouseCapture::Change::Release);
    }
}

void QcGameInput::applyCapture(QcMouseCapture::Change change)
{
    if (change == QcMouseCapture::Change::None) {
        return;
    }

    const bool capture = change == QcMouseCapture::Change::Capture;
    setCursorHidden(capture && m_parts.window != nullptr);
    if (capture && m_parts.window) {
        // With platform deltas the cursor is detached and stays put; elsewhere motion is measured
        // against the window centre.
        if (!QcRelativeMouse::hasPlatformDeltas()) {
            QCursor::setPos(m_parts.window->mapToGlobal(QPoint(m_parts.window->width() / 2, m_parts.window->height() / 2)));
        }
    }
    m_relativeMouse.setCaptured(capture);
    qCInfo(lcInput) << (capture ? "Mouse capture: on" : "Mouse capture: off");
    emit mouseCapturedChanged();
}

void QcGameInput::setCursorHidden(bool hidden)
{
    if (m_cursorHidden == hidden) {
        return;
    }

    // The application's override cursor, not the window's: Qt Quick sets and unsets the window's
    // cursor for the item under the mouse whenever the items there change (a closing screen's slots
    // with their pointing hand), which showed the arrow again over the world (decision E-888).
    m_cursorHidden = hidden;
    if (hidden) {
        QGuiApplication::setOverrideCursor(Qt::BlankCursor);
    } else {
        QGuiApplication::restoreOverrideCursor();
    }
}

QPointF QcGameInput::takeMouseDelta()
{
    return QcRelativeMouse::hasPlatformDeltas() ? m_relativeMouse.takeDelta() : QPointF();
}

void QcGameInput::applyFrame(QPointF mouseDelta, float frameSeconds)
{
    if (m_capture.captured() && !mouseDelta.isNull()) {
        turn(mouseDelta);
    }
    if (m_screens.state.inputEnabled() && m_screens.state.playing()) {
        updateIntentFromKeys(frameSeconds);
    }
}

void QcGameInput::clickIfButton(QPointF scenePosition) const
{
    if (!m_parts.window || !m_audio->isActive()) {
        return;
    }

    for (const QQuickItem *item = topmostItemAt(m_parts.window->contentItem(), scenePosition); item; item = item->parentItem()) {
        // Buttons and the slots of the inventory screens (property clickSound in InventorySlot.qml).
        if (item->inherits("QQuickAbstractButton") || item->property("clickSound").toBool()) {
            m_audio->playUi(QString::fromLatin1(QcSoundKeys::uiClick));
            return;
        }
    }
}

bool QcGameInput::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_parts.window && event->type() == QEvent::MouseButtonRelease && !m_capture.captured()) {
        clickIfButton(qcDowncast<QMouseEvent>(event)->scenePosition());
    }

    // Keys of the game come before shortcuts (of the platform or of items below the world).
    if (event->type() == QEvent::ShortcutOverride && worldInput()) {
        const auto *key = qcDowncast<QKeyEvent>(event);
        if (m_settings.keys()->bindings().actionForPress(key->key(), key->modifiers())) {
            event->accept();
            return true;
        }
    }

    if (watched != m_parts.window || !worldInput()) {
        return QObject::eventFilter(watched, event);
    }
    return filterWorldEvent(event) || QObject::eventFilter(watched, event);
}

bool QcGameInput::filterWorldEvent(QEvent *event)
{
    switch (event->type()) {
    case QEvent::KeyPress:
        handleWorldKey(*qcDowncast<QKeyEvent>(event));
        return true;
    case QEvent::KeyRelease:
        handleKeyRelease(*qcDowncast<QKeyEvent>(event));
        return true;
    case QEvent::MouseButtonPress:
        handleMousePress(*qcDowncast<QMouseEvent>(event));
        return true;
    case QEvent::MouseButtonRelease: {
        const bool captured = m_capture.captured();
        // The release of the click that captured the mouse, or of a button held while a screen
        // closed, does nothing.
        if (m_capture.acceptRelease(qcDowncast<QMouseEvent>(event)->button())) {
            handleMouseButton(qcDowncast<QMouseEvent>(event)->button(), false);
        }
        return captured;
    }
    case QEvent::Wheel:
        return handleWheel(*qcDowncast<QWheelEvent>(event));
    case QEvent::MouseMove:
        return handleMouseMove(*qcDowncast<QMouseEvent>(event));
    default:
        return false;
    }
}

void QcGameInput::handleKeyRelease(const QKeyEvent &key)
{
    if (key.isAutoRepeat()) {
        return;
    }

    if (m_settings.keys()->bindings().matches(QcKeyBindings::Action::Mine, key.key())) {
        m_parts.session->setMining(false);
    }
    if (m_settings.keys()->bindings().matches(QcKeyBindings::Action::Use, key.key())) {
        m_parts.session->releaseUse();
    }
    if (m_settings.keys()->bindings().matches(QcKeyBindings::Action::PlayerList, key.key())) {
        setPlayerListHeld(false);
    }
    if (m_settings.keys()->bindings().matches(QcKeyBindings::Action::HotbarRadial, key.key())) {
        closeRadial(true);
    }
    m_keysDown.remove(key.key());
}

void QcGameInput::clearKeys()
{
    // Held buttons whose release this window may never see (focus lost, a screen opened) end here:
    // the mining stops and a held use stops repeating (a drawn launcher lets go).
    if (m_parts.session) {
        m_parts.session->setMining(false);
        m_parts.session->cancelUse();
    }
    m_keysDown.clear();
    m_sprint.reset();
    m_flight.reset();
    setPlayerListHeld(false);
    closeRadial(false);
}

void QcGameInput::setPlayerListHeld(bool held)
{
    if (m_playerListHeld != held) {
        m_playerListHeld = held;
        emit playerListHeldChanged();
    }
}

void QcGameInput::handleMousePress(const QMouseEvent &mouse)
{
    if (!m_capture.captured()) {
        applyCapture(m_capture.clickedIntoWorld(situation(), mouse.button()));
        return;
    }

    handleMouseButton(mouse.button(), true);
}

void QcGameInput::handleMouseButton(Qt::MouseButton button, bool pressed) const
{
    if (button == Qt::LeftButton) {
        // A click on a creature hits it; holding on a block mines.
        if (pressed && m_parts.session->attack()) {
            return;
        }
        m_parts.session->setMining(pressed);
    } else if (button == Qt::RightButton && pressed) {
        m_parts.session->pressUse();
    } else if (button == Qt::RightButton) {
        m_parts.session->releaseUse();
    } else if (button == Qt::MiddleButton && pressed) {
        pickBlock();
    }
}

bool QcGameInput::handleWheel(const QWheelEvent &wheel)
{
    if (!m_capture.captured()) {
        return false;
    }

    const int steps = wheel.angleDelta().y() / 120;
    // A spectator has no hotbar: the wheel sets the flight speed (decision E-730).
    if (steps != 0 && m_parts.session->gameMode().rules().noClip) {
        QcPlayerInput intent = m_parts.session->intent();
        intent.flySpeed = QcClientGameMode::steppedFlySpeed(intent.flySpeed, steps);
        m_parts.session->setIntent(intent);
        emit flySpeedChanged();
    } else if (steps != 0) {
        const int slot = (m_parts.session->inventory().selectedHotbarSlot() - steps) % QcInventory::hotbarSize;
        m_parts.session->selectHotbarSlot(slot < 0 ? slot + QcInventory::hotbarSize : slot);
    }
    return true;
}

double QcGameInput::flySpeed() const
{
    const quint8 speed = m_parts.session ? m_parts.session->intent().flySpeed : QcPlayerInput::normalFlySpeed;
    return static_cast<double>(speed) / static_cast<double>(QcPlayerInput::normalFlySpeed);
}

void QcGameInput::turn(QPointF delta)
{
    if (!m_radial.isOpen()) {
        // Through a spyglass the look turns slower (decision E-1529).
        const double scoped = m_parts.session->hand().scoping() ? QcClientSpyglass::lookFactor : 1.0;
        m_parts.session->setIntent(QcMouseLook::apply(m_parts.session->intent(), delta, m_settings.mouseSensitivity() * scoped, m_settings.invertMouse()));
    } else if (m_radial.move(delta)) {
        emit radialChanged();
    }
}

void QcGameInput::closeRadial(bool select)
{
    if (!m_radial.isOpen()) {
        return;
    }

    const std::optional<int> slot = m_radial.close();
    if (select && slot && m_parts.session && *slot != m_parts.session->inventory().selectedHotbarSlot()) {
        m_parts.session->selectHotbarSlot(*slot);
    }
    emit radialChanged();
}

bool QcGameInput::handleMouseMove(const QMouseEvent &mouse)
{
    if (!m_capture.captured()) {
        return false;
    }
    // With platform deltas the view turns once per frame in applyFrame().
    if (QcRelativeMouse::hasPlatformDeltas()) {
        return true;
    }

    const QPointF centre(m_parts.window->width() / 2.0, m_parts.window->height() / 2.0);
    const QPointF delta = mouse.position() - centre;
    if (delta.manhattanLength() > 0.0) {
        turn(delta);
        QCursor::setPos(m_parts.window->mapToGlobal(centre.toPoint()));
    }
    return true;
}

bool QcGameInput::worldInput() const
{
    // Overlays (inventory, pause menu, chat), the handbook, the death screen and the credits are QML
    // items that take keyboard and mouse themselves.
    return m_parts.session && m_screens.state.playing() && m_screens.state.inputEnabled() && m_screens.state.overlay() == QcScreenState::Overlay::None
           && !m_screens.handbook.isOpen() && !m_parts.session->isDead() && !m_parts.session->creditsShown();
}

bool QcGameInput::worldFocused() const
{
    return worldInput() && m_parts.window && (m_scriptedPad || m_parts.window->isActive());
}

void QcGameInput::holdAction(QcKeyBindings::Action action, bool held)
{
    const QList<int> keys = m_settings.keys()->bindings().keys(action);
    if (keys.isEmpty()) {
        qCWarning(lcInput) << "Holding a key action without a key:" << QcKeyBindings::id(action);
        return;
    }
    if (held) {
        m_keysDown.insert(keys.constFirst());
    } else {
        m_keysDown.remove(keys.constFirst());
    }
}

bool QcGameInput::keyDown(QcKeyBindings::Action action) const
{
    return std::ranges::any_of(m_settings.keys()->bindings().keys(action), [this](int key) { return m_keysDown.contains(key); });
}

void QcGameInput::handleWorldKey(const QKeyEvent &key)
{
    if (key.isAutoRepeat()) {
        return;
    }
    using A = QcKeyBindings::Action;
    const std::optional<A> action = m_settings.keys()->bindings().actionForPress(key.key(), key.modifiers());
    if (!action) {
        return;
    }

    if (*action >= A::Hotbar1 && *action <= A::Hotbar9) {
        m_parts.session->selectHotbarSlot(static_cast<int>(*action) - static_cast<int>(A::Hotbar1));
        return;
    }
    if (*action == A::HotbarRadial) {
        m_radial.open(m_parts.session->inventory().selectedHotbarSlot());
        emit radialChanged();
        return;
    }
    if (handlePlayerAction(*action, key)) {
        return;
    }
    if (!worldAction(*action, true)) {
        // Movement and look keys count while held (updateIntentFromKeys()).
        m_keysDown.insert(key.key());
    }
}

bool QcGameInput::worldAction(QcKeyBindings::Action action, bool pressed)
{
    using A = QcKeyBindings::Action;
    if (action == A::PlayerList) {
        setPlayerListHeld(pressed);
        return true;
    }
    if (!pressed || !m_parts.session) {
        return false;
    }

    switch (action) {
    case A::Pause:
        m_screens.state.setOverlay(QcScreenState::Overlay::Pause);
        return true;
    case A::Inventory:
        // Creative mode opens the item catalogue; its tab leads on to crafting and armour. A
        // spectator has no inventory to open (decision E-730).
        if (m_parts.session->gameMode().rules().interacts) {
            m_screens.state.setOverlay(m_parts.session->gameMode().rules().itemCatalogue ? QcScreenState::Overlay::Creative
                                                                                          : QcScreenState::Overlay::Inventory);
        }
        return true;
    case A::Chat:
        m_screens.state.setOverlay(QcScreenState::Overlay::Chat);
        return true;
    case A::Command:
        m_screens.state.openChat(u"/"_s);
        return true;
    case A::Handbook:
        emit handbookRequested();
        return true;
    case A::Advancements:
        m_screens.state.setOverlay(QcScreenState::Overlay::Advancements);
        return true;
    case A::CameraView: {
        // Cycles first person, behind, front; the choice is kept in the settings.
        const QcCameraMode next = QcViewCamera::next(m_parts.session->cameraMode());
        m_settings.setCameraModeValue(next);
        m_parts.session->setCameraMode(next);
        return true;
    }
    case A::DebugOverlay:
        // Off, compact, full (decision E-225).
        m_settings.debug()->cycleLevel();
        return true;
    case A::DebugOptions:
        m_screens.state.setOverlay(QcScreenState::Overlay::Debug);
        return true;
    case A::Labels:
        m_settings.setShowLabels(!m_settings.showLabels());
        return true;
    case A::HideHud:
        emit hudToggleRequested();
        return true;
    case A::Screenshot:
        emit screenshotRequested();
        return true;
    case A::Fullscreen:
        m_settings.display()->toggleFullscreen();
        return true;
    default:
        return false;
    }
}

void QcGameInput::pickBlock() const
{
    const std::optional<QcRaycastHit> &target = m_parts.session->hand().target();
    if (target && !m_parts.session->isDead()) {
        m_parts.session->gameMode().pickBlock(target->block);
    }
}

bool QcGameInput::handlePlayerAction(QcKeyBindings::Action action, const QKeyEvent &key)
{
    using A = QcKeyBindings::Action;
    switch (action) {
    case A::Use:
        m_parts.session->pressUse();
        return true;
    case A::PickBlock:
        pickBlock();
        return true;
    case A::Mine:
        m_parts.session->setMining(true);
        return true;
    case A::Drop:
        // With Ctrl (on a Mac Control) the whole stack.
        m_parts.session->dropItem(key.modifiers().testFlag(QcKeyBindings::stackModifier(m_settings.keys()->bindings().platform())));
        return true;
    case A::Forward:
        m_sprint.forwardPressed(static_cast<qint64>(key.timestamp()));
        m_keysDown.insert(key.key());
        return true;
    case A::Jump:
        if (m_flight.jumpPressed(static_cast<qint64>(key.timestamp()))) {
            m_parts.session->gameMode().toggleFlight();
        }
        m_keysDown.insert(key.key());
        return true;
    default:
        return false;
    }
}

void QcGameInput::updateIntentFromKeys(float frameSeconds)
{
    using A = QcKeyBindings::Action;
    QcPlayerInput intent = m_parts.session->intent();
    intent.forward = static_cast<float>(static_cast<int>(keyDown(A::Forward)) - static_cast<int>(keyDown(A::Back)));
    intent.strafe = static_cast<float>(static_cast<int>(keyDown(A::Right)) - static_cast<int>(keyDown(A::Left)));
    intent.jump = keyDown(A::Jump);
    intent.sneak = keyDown(A::Sneak);
    intent.sprint = m_sprint.update(keyDown(A::Forward), keyDown(A::Sprint), intent.sneak);
    const float look = keyboardLookSpeed * frameSeconds;
    intent.yaw += look * static_cast<float>(static_cast<int>(keyDown(A::LookRight)) - static_cast<int>(keyDown(A::LookLeft)));
    intent.pitch = std::clamp(
        intent.pitch + look * static_cast<float>(static_cast<int>(keyDown(A::LookUp)) - static_cast<int>(keyDown(A::LookDown))),
        -89.9f, 89.9f);
    m_parts.session->setIntent(intent);
}
