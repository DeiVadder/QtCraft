// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/controllers/QcGameController.h"

#include "app/controllers/QcChatFeed.h"
#include "app/controllers/QcChatInputHistory.h"
#include "app/controllers/QcGeneratorUpgradeController.h"
#include "app/controllers/QcHudState.h"
#include "app/debug/QcAppLogging.h"
#include "app/hooks/QcBenchmarkRun.h"
#include "app/input/QcGamepadBackend.h"
#include "app/inventory/QcSlotCursor.h"
#include "app/multiplayer/QcPlayerList.h"
#include "app/rendering/QcFramePlan.h"
#include "audio/QcAudioEngine.h"
#include "clientcore/input/QcGamepadSource.h"
#include "clientcore/meshing/QcMeshScheduler.h"
#include "clientcore/music/QcMusicLibrary.h"
#include "clientcore/textures/QcTextureAtlas.h"
#include "common/content/worldgen/QcWorldTypeParser.h"
#include "common/geometry/QcBlockPos.h"
#include "worldgen/generators/QcWorldGenerators.h"
#include "worldgen/generators/QcWorldOptions.h"
#include "worlds/QcLocalServerHost.h"
#include "worlds/QcWorldLibrary.h"

#include <QCoreApplication>
#include <QMetaEnum>
#include <QQuickWindow>

#include <algorithm>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {

// The value of `key` in a new world's setup as a whole number, `missing` without the key; none for
// anything else (a text, a fraction). QML may hand a whole number over as a double.
std::optional<int> wholeNumberOf(const QVariantMap &setup, const QString &key, int missing)
{
    const QVariant given = setup.value(key, missing);
    const bool integer = given.typeId() == QMetaType::Int || given.typeId() == QMetaType::LongLong;
    const bool wholeDouble = given.typeId() == QMetaType::Double && given.toDouble() == std::trunc(given.toDouble());
    return integer || wholeDouble ? std::optional<int>(given.toInt()) : std::nullopt;
}

// The "generatorVersion" of a new world's setup (decision E-922): a whole number the game has; none
// for anything else. Without the key the current version.
std::optional<int> generatorVersionOf(const QVariantMap &setup)
{
    const std::optional<int> version = wholeNumberOf(setup, u"generatorVersion"_s, QcGeneratorVersion::current);
    return version && QcGeneratorVersion::isKnown(*version) ? version : std::nullopt;
}

// The generator of a new world's "worldType" (WorldLibrary.WorldType); none, with a warning, for
// a value that is no world type. Without the key a terrain world.
std::optional<QString> generatorOf(const QVariantMap &setup)
{
    using WorldType = QcWorldLibraryController::WorldType;
    const std::optional<int> value = wholeNumberOf(setup, u"worldType"_s, static_cast<int>(WorldType::Terrain));
    if (!value || !QMetaEnum::fromType<WorldType>().valueToKey(*value)) {
        qCWarning(lcGame) << "createWorld: refused the world type" << setup.value(u"worldType"_s) << "(a WorldLibrary.WorldType is needed)";
        return std::nullopt;
    }
    return QString(QcWorldLibraryController::generatorOf(static_cast<WorldType>(*value)));
}

// The game mode of a new world's "gameMode" (GameMode.Mode); none, with a warning, for a value
// that is no game mode. Without the key survival.
std::optional<QcGameMode> gameModeOf(const QVariantMap &setup)
{
    const std::optional<int> value = wholeNumberOf(setup, u"gameMode"_s, static_cast<int>(QcGameMode::Survival));
    const std::optional<QcGameMode> mode = value && *value >= 0 && *value < QcGameModes::count
                                               ? QcGameModes::fromValue(static_cast<quint8>(*value))
                                               : std::nullopt;
    if (!mode) {
        qCWarning(lcGame) << "createWorld: refused the game mode" << setup.value(u"gameMode"_s) << "(a GameMode.Mode is needed)";
    }
    return mode;
}

} // namespace

QcGameController::QcGameController(QObject *parent)
    : QObject(parent)
    , m_screens(m_parts)
    , m_audio(std::make_unique<QcAudioEngine>())
    , m_library(std::make_unique<QcWorldLibraryController>())
    , m_settings(std::make_unique<QcSettingsController>(m_parts, *m_library, m_audio.get()))
    , m_worldOptions(std::make_unique<QcWorldOptionsController>(*m_library, [this] { return m_settings->contentLanguage(); }))
    , m_worlds(*m_library, *m_settings)
    , m_player(std::make_unique<QcPlayerController>(m_parts, *m_settings))
    , m_trade(std::make_unique<QcTradeController>(m_parts, *m_settings))
    , m_sign(std::make_unique<QcSignController>(m_parts, m_screens))
    , m_workstations(m_parts, *m_settings)
    , m_advancements(std::make_unique<QcAdvancementTreeModel>(m_parts, *m_settings))
    , m_hud(std::make_unique<QcHudState>(m_parts, *m_settings))
    , m_photo(std::make_unique<QcPhotoMode>(*m_settings))
    , m_handbook(std::make_unique<QcHandbookController>(m_parts, *m_settings, *m_library, m_icons))
    , m_input(std::make_unique<QcGameInput>(QcGameInput::Screens{m_screens, *m_handbook}, m_parts, *m_settings, m_audio.get()))
    , m_preview(std::make_unique<QcPreviewSource>(m_parts, *m_library, *m_settings->character(), *m_settings->texturePacks()))
    , m_benchmark(std::make_unique<QcBenchmarkRun>(m_screens, m_parts, *m_input, *m_settings))
    , m_startup(std::make_unique<QcStartupHooks>(QcStartupHooks::Screens{m_screens, *m_handbook, *m_input, m_loading, *m_player->slotCursor(), *m_library->upgrade()}, m_parts, m_benchmark.get()))
    , m_benchmarkUi(std::make_unique<QcBenchmarkController>(QcBenchmarkController::Parts{*m_benchmark, m_flight, *m_startup, *m_settings, *m_library, m_screens, m_parts}))
    , m_multiplayer(std::make_unique<QcMultiplayerController>(m_parts, m_worlds, *m_settings, *m_library))
    , m_admin(std::make_unique<QcAdminController>())
    , m_pause(std::make_unique<QcWorldPause>(m_parts, m_screens, *m_settings))
    , m_graphics(std::make_unique<QcGraphicsGuard>(*m_settings->rendering(), m_screens, *m_pause))
    , m_gamepadUi(m_gamepad, [this] { return !m_input->worldInput(); })
    , m_render(m_parts, *m_settings)
    , m_worldAtlas(m_parts, {*m_settings->texturePacks(), m_icons, *m_preview, m_render, *m_hud->heldMap()})
    , m_wiring(m_parts, {*m_audio, *m_hud, *m_player, *m_trade, m_workstations, *m_advancements, m_screens, *m_startup, m_worldAtlas})
    , m_frame(m_parts, {*m_settings, *m_input, m_gamepad, *m_preview, m_render, *m_hud, *m_benchmark, *m_startup, m_flight}, [this] { return m_screens.playing(); })
{
    connect(m_handbook.get(), &QcHandbookController::opening, this, [this] {
        m_input->clearKeys();
        if (m_parts.session) {
            m_parts.session->setMining(false);
            m_parts.session->cancelUse();
        }
        m_input->releaseMouse();
    });
    // The page of what the crosshair points at, else the page shown last.
    connect(m_input.get(), &QcGameInput::handbookRequested, this, [this] { m_handbook->open(m_hud->targetName()); });
    connectPhotoMode();
    connectFrameLimit();
    // The game's benchmark starts and leaves its worlds (decision E-1314).
    connect(m_benchmarkUi.get(), &QcBenchmarkController::worldRequested, this, &QcGameController::startSingleplayer);
    connect(m_benchmarkUi.get(), &QcBenchmarkController::leaveRequested, this, &QcGameController::leaveGame);
    // A world made with an older generator opens once its question is answered (decision E-1014).
    m_library->upgrade()->setLanguage([this] { return m_settings->contentLanguage(); });
    connect(m_library->upgrade(), &QcGeneratorUpgradeController::playRequested, this, &QcGameController::playWorld);
    // Closing the handbook gives the world its mouse back without a click.
    connect(m_handbook.get(), &QcHandbookController::openChanged, m_input.get(), &QcGameInput::syncCapture);
    m_gamepad.setSettings(m_settings->gamepad());
    // The pad asks for screens as their keys do (decision E-580).
    connect(&m_gamepad, &QcGamepadControls::worldAction, m_input.get(), &QcGameInput::worldAction);
    connect(m_settings.get(), &QcSettingsController::settingsChanged, this, [this] {
        m_gamepad.setSettings(m_settings->gamepad());
        if (m_parts.view) {
            m_parts.view->setAnisotropicSamples(m_settings->textureFilteringSamples());
        }
    });
    connect(m_library.get(), &QcWorldLibraryController::contentReset, this, &QcGameController::onContentReset);
    // Texture packs switched in the settings (decision E-301): the world gets the new atlas, the
    // menu draws its icons and previews again.
    connect(m_settings->texturePacks(), &QcTexturePackController::atlasBuilt, this,
            [this](const std::shared_ptr<const QcTextureAtlas> &atlas, const std::shared_ptr<const QcMaterialAtlas> &materials) {
                m_worldAtlas.apply(atlas, materials);
            });
    connect(m_settings->texturePacks(), &QcTexturePackController::stackChanged, this, [this] {
        if (!m_parts.session) {
            m_icons.invalidate();
            m_preview->useMenu();
        }
    });
    // Players joining and leaving appear in the chat (decision E-259).
    connect(m_multiplayer->players(), &QcPlayerList::announced, m_hud.get(), &QcHudState::addChatLine);
    // Back in the menu, the players and the network game are forgotten.
    connect(&m_screens, &QcScreenState::phaseChanged, this, [this] {
        if (m_screens.phase() == QcScreenState::Phase::Menu) {
            m_multiplayer->forget();
        }
    });
    // Leaving the world (or losing it) forgets the advancements still waiting for their toast.
    connect(&m_screens, &QcScreenState::phaseChanged, this, [this] {
        if (!m_screens.playing()) {
            m_player->advancementToasts()->clear();
        }
    });
    connect(&m_screens, &QcScreenState::phaseChanged, this, &QcGameController::phaseChanged);
    connect(&m_screens, &QcScreenState::statusChanged, this, &QcGameController::statusChanged);
    connect(&m_screens, &QcScreenState::startingChanged, this, &QcGameController::startingChanged);
    connect(&m_screens, &QcScreenState::inputEnabledChanged, this, &QcGameController::inputEnabledChanged);
    connect(&m_screens, &QcScreenState::overlayChanged, this, &QcGameController::overlayChanged);
    connect(&m_screens, &QcScreenState::overlayChanged, this, &QcGameController::updateHudShown);
    connect(m_hud.get(), &QcHudState::shownChanged, this, &QcGameController::hudShownChanged);
    // The chat lines of the HUD all show while the chat line is open and fade while it is closed
    // (decision E-875).
    connect(&m_screens, &QcScreenState::overlayChanged, this, [this] { m_hud->chat()->setOpen(m_screens.overlay() == QcScreenState::Overlay::Chat); });
    // Every screen starts with an empty hand (nothing picked up or carried).
    connect(&m_screens, &QcScreenState::overlayChanged, this, [this] { m_player->slotCursor()->showScreen(m_screens.overlay()); });
    connect(m_handbook.get(), &QcHandbookController::openChanged, this, &QcGameController::updateHudShown);
    connect(m_player.get(), &QcPlayerController::healthChanged, this, &QcGameController::updateHudShown);
    connect(this, &QcGameController::sessionStarted, m_multiplayer.get(), &QcMultiplayerController::sessionStarted);
    connect(this, &QcGameController::sessionStarted, m_admin.get(), &QcAdminController::sessionStarted);
    connect(this, &QcGameController::sessionStarted, m_pause.get(), &QcWorldPause::sessionStarted);
    // Before QML hears joined(): the joined server's world is played.
    connect(m_multiplayer.get(), &QcMultiplayerController::sessionJoined, this, [this] {
        if (std::unique_ptr<QcClientSession> session = m_multiplayer->takeJoinedSession()) {
            startRemoteSession(std::move(session));
        }
    });
    connectLoading();
    connect(&m_wiring, &QcSessionWiring::disconnected, &m_screens, &QcScreenState::sessionDisconnected);
    connect(&m_wiring, &QcSessionWiring::ticked, this, [this] { m_frame.restartTickClock(); });
}

void QcGameController::connectLoading()
{
    // The world shows once its spawn area is meshed (decision E-943); a start that ends otherwise
    // (error, cancel, disconnect) leaves the progress idle.
    connect(&m_wiring, &QcSessionWiring::playing, this, &QcGameController::updateLoading);
    connect(&m_wiring, &QcSessionWiring::dimensionChanged, this, [this] {
        // The dimension the player joined in comes while the world start still loads; a second
        // change during a dimension load starts that load again under the new name.
        const bool travelling = loading()->active() && loading()->kind() == QcLoadingProgress::Kind::Dimension;
        if (!travelling && (loading()->active() || m_screens.phase() != Phase::Playing)) {
            return;
        }
        // Another dimension shows behind the loading screen once its place is meshed (decision E-1002).
        const QcDimensionDefinition &dimension = m_parts.session->worldMirror().dimension();
        const std::shared_ptr<const QcContentRegistry> content = m_parts.session->content();
        const QString name = content ? content->translations().translate(dimension.translationKey, m_settings->contentLanguage()) : dimension.name;
        setOverlay(QcScreenState::Overlay::None);
        loading()->begin(QcLoadingProgress::Kind::Dimension, name);
        setPhase(Phase::Loading);
    });
    connect(loading(), &QcLoadingProgress::ready, this, &QcGameController::onWorldReady);
    connect(&m_screens, &QcScreenState::phaseChanged, this, [this] {
        if (m_screens.phase() != Phase::Loading && m_screens.phase() != Phase::Playing) {
            afterFrame().cancel();
            loading()->reset();
            m_startup->worldStartEnded();
        }
    });

    // Every frame measures the spawn area; a window that draws no frames (minimised, covered)
    // still moves on through the poll, and so does the longest wait.
    m_loadingPoll.setInterval(loadingPollMs);
    connect(&m_loadingPoll, &QTimer::timeout, this, &QcGameController::updateLoading);
    connect(loading(), &QcLoadingProgress::changed, this, [this] {
        if (!loading()->active()) {
            m_loadingPoll.stop();
        } else if (!m_loadingPoll.isActive()) {
            m_loadingPoll.start();
        }
    });
}

void QcGameController::updateHudShown()
{
    m_hud->setHudShown(QcScreenState::hudShown(m_screens.overlay(), m_handbook->isOpen(), m_player->dead()));
}

QcGameController::~QcGameController()
{
    // The application-wide input filter reads the other parts; it stops before any of them dies.
    if (QCoreApplication *application = QCoreApplication::instance()) {
        application->removeEventFilter(m_input.get());
    }

    if (const QcStatus saved = stopSession(); !saved) {
        qCWarning(lcGame) << "Saving the world failed:" << saved.error();
    }
}

void QcGameController::setView(QcWorldView *view)
{
    if (m_parts.view == view) {
        return;
    }

    m_parts.view = view;
    // The render options and the still state (decision E-963).
    m_graphics->setView(view);
    if (m_parts.view) {
        if (m_parts.view->window()) {
            attachWindow(m_parts.view->window());
        }
        connect(m_parts.view, &QQuickItem::windowChanged, this, &QcGameController::attachWindow);
        m_parts.view->setAnisotropicSamples(m_settings->textureFilteringSamples());
        connect(m_parts.view, &QcWorldView::meshesLost, this, [this] {
            if (m_parts.meshes) {
                m_parts.meshes->remeshAll();
            }
        });
        // The renderer keeps no copy of the material maps it uploaded (decision E-912).
        connect(m_parts.view, &QcWorldView::materialsLost, m_settings->texturePacks(), &QcTexturePackController::rebuildMaterials);
    }
    emit viewChanged();
}

void QcGameController::attachWindow(QQuickWindow *window)
{
    if (m_parts.window == window) {
        return;
    }

    if (m_parts.window) {
        disconnect(m_parts.window, nullptr, this, nullptr);
    }
    m_parts.window = window;
    m_gamepadUi.setWindow(window);
    m_graphics->setWindow(window);
    afterFrame().setWindow(window);
    if (m_parts.window) {
        connect(m_parts.window, &QQuickWindow::afterAnimating, this, [this] {
            m_frame.onFrame();
            updateLoading();
        });
        connect(m_parts.window, &QWindow::activeChanged, this, [this] {
            updateForeground();
            if (!m_parts.window->isActive()) {
                m_input->clearKeys();
                m_input->releaseMouse();
                // A minimised window draws no frames: the pad lets go now, and SDL's presses in the
                // background are not queued for the window's return.
                m_gamepad.suspend(m_parts.session.get());
            }
            m_gamepad.setWindowActive(m_parts.window->isActive());
            m_pause->setWindowActive(m_parts.window->isActive());
        });
    }
}

void QcGameController::connectFrameLimit()
{
    connect(&m_screens, &QcScreenState::phaseChanged, this, &QcGameController::updateForeground);
    connect(&m_screens, &QcScreenState::overlayChanged, this, &QcGameController::updateForeground);
    const QcDisplaySettings *display = m_settings->display();
    connect(display, &QcDisplaySettings::activeFrameLimitChanged, this, [this, display] { m_preview->setFrameLimit(display->activeFrameLimit()); });
}

void QcGameController::updateForeground()
{
    const bool active = m_parts.window && m_parts.window->isActive();
    m_settings->display()->setForeground(active && m_screens.playing() && !QcScreenState::isMenu(m_screens.overlay()));
}

void QcGameController::startAudio(bool enabled)
{
    m_audio->start(enabled);
    m_settings->audio()->apply();
    // The music of the base game and the mods (decision E-1136), from the menus on.
    m_settings->audio()->setMusicLibrary(std::make_shared<const QcMusicLibrary>(QcMusicLibrary::load(m_library->musicPackDirectories())));
    m_audio->music().director().setSituation(QcMusicDirector::menu());
    // Without an output (audio off or no device) the music's timer stays off.
    m_audio->setMusicEnabled(m_audio->isActive());
    if (m_audio->isActive() && !m_parts.session) {
        // Menu clicks come from the content as well; the base game and mods are loaded once here.
        m_library->content();
        m_audio->setContent(m_library->loadedContent());
    }
}

void QcGameController::startGamepads(bool enabled)
{
    if (enabled && !m_gamepadSource) {
        m_gamepadSource = QcGamepadBackend::create();
        m_gamepad.setSource(m_gamepadSource.get());
        m_gamepadUi.setSource(m_gamepadSource.get());
        m_settings->gamepadOptions()->setSource(m_gamepadSource.get());
    }
}

void QcGameController::useScriptedGamepad(QcGamepadSource *source)
{
    m_gamepad.setSource(source);
    m_gamepadUi.setSource(source);
    m_settings->gamepadOptions()->setSource(source);
    m_gamepadUi.setIgnoreWindowFocus(true);
    m_input->setScriptedPad(true);
}

void QcGameController::setLanguage(const QString &language)
{
    m_settings->setContentLanguage(language);
    if (m_parts.session) {
        m_parts.session->setContentLanguage(language);
    }
    // Item and recipe names come from the content's translations.
    if (m_parts.session && m_parts.session->content()) {
        m_player->useContent();
    }
    m_settings->character()->refreshLists();
    // Key and action names are translated.
    m_settings->keys()->retranslate();
    m_settings->gamepadOptions()->retranslate();
    m_settings->audio()->retranslate();
    m_handbook->refreshIfOpen();
    m_worldOptions->retranslate();
}

void QcGameController::startSingleplayer(const QString &worldName, const QString &seedText, const QVariantMap &setup)
{
    QcWorldInfo world;
    world.name = worldName.trimmed().isEmpty() ? tr("New World") : worldName.trimmed();
    world.seed = QcWorldLibrary::seedFromText(seedText);
    world.generator = setup.value(u"generator"_s, u"terrain"_s).toString();
    world.generatorOptions = setup.value(u"options"_s).toString().trimmed();
    world.defaultGameMode = QcGameModes::parse(setup.value(u"gameMode"_s).toString()).value_or(QcGameMode::Survival);
    world.startDimension = setup.value(u"startDimension"_s).toString();
    // A camera flight names the frozen version of its world (decisions E-1295, E-1335), for
    // another dimension than the overworld in "dimensionVersions".
    world.generatorVersion = generatorVersionOf(setup).value_or(QcGeneratorVersion::current);
    const QVariantMap dimensions = setup.value(u"dimensionVersions"_s).toMap();
    for (auto it = dimensions.cbegin(); it != dimensions.cend(); ++it) {
        world.dimensionGeneratorVersions.insert(it.key(), it.value().toInt());
    }
    startWorld({}, world, QcLoadingProgress::Kind::NewWorld);
}

void QcGameController::createWorld(const QString &worldName, const QString &seedText, const QVariantMap &setup)
{
    QcWorldLibrary::NewWorld world;
    world.keepInventory = setup.value(u"keepInventory"_s, true).toBool();
    const std::optional<QString> generator = generatorOf(setup);
    const std::optional<QcGameMode> gameMode = gameModeOf(setup);
    if (!generator || !gameMode) {
        setPhase(Phase::Error, tr("Cannot create the world: unknown world type or game mode"));
        return;
    }
    world.generator = *generator;
    world.gameMode = *gameMode;
    // The menu offers no choice while the game has a single generator version (decision E-922).
    const std::optional<int> version = generatorVersionOf(setup);
    if (!version) {
        qCWarning(lcGame) << "createWorld: refused the world generator version" << setup.value(u"generatorVersion"_s)
                          << "(a whole number the game has is needed)";
        setPhase(Phase::Error, tr("Cannot create the world: the game has no world generator version %1").arg(setup.value(u"generatorVersion"_s).toString()));
        return;
    }
    world.generatorVersion = *version;
    // Any world type, as --play, server.json and the control interface; the server falls back to
    // the overworld for a dimension the content does not offer for a start (decision E-1110).
    world.startDimension = setup.value(u"startDimension"_s).toString();

    // Wrong layers of a flat world are refused before anything is created; the world keeps the
    // defaults of its type as they are now.
    const QcResult<QString> stored =
        QcWorldGenerators::optionsToStore(world.generator, setup.value(u"layers"_s).toString().trimmed(), m_library->content());
    if (!stored) {
        setPhase(Phase::Error, tr("Cannot create the world: %1").arg(stored.error()));
        return;
    }

    // Every option is stored, the defaults as they are now included (decision E-917).
    const QJsonObject given = world.generator == QLatin1StringView(QcWorldGenerators::terrain)
                                  ? QJsonObject::fromVariantMap(setup.value(u"worldOptions"_s).toMap())
                                  : QJsonObject{};
    const QcResult<QJsonObject> worldOptions = QcWorldOptions::valuesToStore(world.generator, given, m_library->content());
    if (!worldOptions) {
        setPhase(Phase::Error, tr("Cannot create the world: %1").arg(worldOptions.error()));
        return;
    }

    const QcWorldLibrary library(QcWorldLibrary::defaultRoot());
    const QString name = worldName.trimmed().isEmpty() ? tr("New World") : worldName.trimmed();
    world.options = *stored;
    world.worldOptions = *worldOptions;
    const QcResult<QcWorldLibrary::Entry> entry = library.create(name, QcWorldLibrary::seedFromText(seedText), world);
    if (!entry) {
        setPhase(Phase::Error, tr("Cannot create the world: %1").arg(entry.error()));
        return;
    }

    m_library->refreshWorlds();
    startWorld(entry->directory, entry->info, QcLoadingProgress::Kind::NewWorld);
}

QString QcGameController::defaultFlatLayers()
{
    return QcWorldTypeParser::shortPreset(m_library->content().worldgen().flatWorld().preset);
}

void QcGameController::playWorld(const QString &folder)
{
    const QcWorldLibrary library(QcWorldLibrary::defaultRoot());
    const QList<QcWorldLibrary::Entry> entries = library.list();
    const auto it = std::ranges::find(entries, folder, &QcWorldLibrary::Entry::folder);
    if (it == entries.end() || !it->error.isEmpty()) {
        setPhase(Phase::Error, it == entries.end() ? tr("World not found") : tr("Cannot load the world: %1").arg(it->error));
        return;
    }
    // Made with an older world generator: the player chooses first (decision E-1014).
    if (m_library->upgrade()->offer(folder, it->directory, it->info)) {
        return;
    }

    startWorld(it->directory, it->info, QcLoadingProgress::Kind::SavedWorld);
}

void QcGameController::saveWorld() const
{
    sendChat(u"/save"_s);
}

void QcGameController::sendChat(const QString &text) const
{
    // Arrow up in the chat line brings it back (decision E-970), client commands too.
    m_hud->chat()->inputs()->remember(text);
    // A client command (decision E-875): empties the chat lines of the HUD, the server never sees it.
    if (text.trimmed().compare(QcChatFeed::clearCommand, Qt::CaseInsensitive) == 0) {
        m_hud->chat()->clear();
        return;
    }
    if (m_parts.session) {
        m_parts.session->sendChat(text);
    }
}

void QcGameController::startWorld(const QString &directory, const QcWorldInfo &world, QcLoadingProgress::Kind kind)
{
    if (const QcStatus saved = stopSession(); !saved) {
        qCWarning(lcGame) << "Saving the previous world failed:" << saved.error();
    }
    m_worldDirectory = directory;
    // The world plays with its own content; the menu's options load theirs again with the next form.
    m_worldOptions->release();
    setOverlay(QcScreenState::Overlay::None);
    loading()->begin(kind);
    m_startup->worldStarting();
    setPhase(Phase::Loading);
    afterFrame().run([this, world] { loadContent(world); });
}

void QcGameController::loadContent(const QcWorldInfo &world)
{
    const QcResult<std::shared_ptr<const QcContentRegistry>> content = m_worlds.loadContent();
    if (!content) {
        setPhase(Phase::Error, content.error());
        return;
    }

    loading()->advance(QcLoadingProgress::Stage::World);
    afterFrame().run([this, world, content = *content] { openWorld(content, world); });
}

void QcGameController::openWorld(const std::shared_ptr<const QcContentRegistry> &content, const QcWorldInfo &world)
{
    if (!startServer(content, world)) {
        return;
    }

    m_parts.session = std::make_unique<QcClientSession>(m_parts.server->connectClient(), u"Player"_s);
    m_parts.session->setAppearance(m_settings->character()->appearance());
    beginSession();
    m_parts.session->start();
    loading()->advance(QcLoadingProgress::Stage::Joining);
    emit sessionStarted(m_parts.session.get());
}

void QcGameController::startRemoteSession(std::unique_ptr<QcClientSession> session)
{
    if (const QcStatus saved = stopSession(); !saved) {
        qCWarning(lcGame) << "Saving the previous world failed:" << saved.error();
    }
    // A network game: the server keeps the world, nothing is saved here.
    m_worldDirectory.clear();
    setOverlay(QcScreenState::Overlay::None);

    m_parts.session = std::move(session);
    beginSession();
    loading()->begin(QcLoadingProgress::Kind::Network);
    m_startup->worldStarting();
    setPhase(Phase::Loading);
    emit sessionStarted(m_parts.session.get());
}

void QcGameController::updateLoading()
{
    if (!loading()->active() || !m_parts.session || !m_parts.meshes || !m_parts.session->world()) {
        return;
    }

    const QcVec3 &feet = m_parts.session->playerMotion().position;
    const QcChunkPos centre = QcBlockPos{static_cast<int>(std::floor(feet.x)), 0, static_cast<int>(std::floor(feet.z))}.chunk();
    const bool playing = m_parts.session->state() == QcClientSession::State::Playing;
    const int radius = QcLoadingProgress::spawnRadiusFor(m_parts.session->welcome().viewDistance);
    loading()->observe(QcLoadingProgress::measure(*m_parts.session->world(), *m_parts.meshes, centre, radius), playing);
}

void QcGameController::finishStartup()
{
    m_screens.setStarting(false);
}

void QcGameController::onWorldReady()
{
    setPhase(Phase::Playing);
    // The test hooks plan their steps once per world start, not again after a dimension.
    if (loading()->kind() != QcLoadingProgress::Kind::Dimension) {
        m_startup->worldPlaying();
        m_flight.worldPlaying(*m_parts.session);
    }
}

void QcGameController::beginSession()
{
    m_parts.session->setCameraMode(m_settings->cameraModeValue());
    m_parts.session->setContentLanguage(m_settings->contentLanguage());
    m_parts.meshes = std::make_unique<QcMeshScheduler>();
    // The meshes carry the light of their cells only for a frame plan that reads it.
    m_parts.meshes->setSectionLight(QcFramePlan::selected().sectionLight);
    m_parts.session->setIntent(m_startup->initialIntent());
    m_render.setForcedPose(m_startup->forcedPose());
    m_render.forgetParticles();
    m_hud->debug()->syncSubscription();
    m_wiring.connectSession();
    if (m_parts.view) {
        m_parts.view->clearMeshes();
        const int viewDistance = m_settings->viewDistance();
        m_parts.view->setFogDistance(static_cast<float>(viewDistance * QcWorld::chunkSize));
    }
    m_frame.startTickClock();
}

bool QcGameController::startServer(const std::shared_ptr<const QcContentRegistry> &content, const QcWorldInfo &world)
{
    std::expected<std::unique_ptr<QcLocalServerHost>, QcWorldStarter::Refusal> server =
        m_worlds.startServer(content, world, m_worldDirectory, m_startup->spawnColumn());
    if (!server) {
        const QcWorldStarter::Refusal &refusal = server.error();
        setPhase(Phase::Error, refusal.status);
        if (refusal.refusedOptions) {
            emit worldRefused(*refusal.refusedOptions);
        }
        return false;
    }

    m_parts.server = std::move(*server);
    return true;
}

void QcGameController::connectPhotoMode()
{
    connect(m_input.get(), &QcGameInput::hudToggleRequested, m_photo.get(), &QcPhotoMode::toggleHud);
    // A camera flight shows the world without the HUD (decision E-1296) and is what a benchmark
    // of a track measures (decision E-1311).
    m_flight.setShowingChanged([this](bool showing) {
        m_photo->holdHudHidden(showing);
        m_benchmark->flightShown(showing);
    });
    // The notice and the log say where it went or why it failed.
    connect(m_input.get(), &QcGameInput::screenshotRequested, this, [this] { std::ignore = m_photo->takeScreenshot(); });
    connect(m_photo.get(), &QcPhotoMode::handHiddenChanged, this, [this] { m_render.setPhotoMode(m_photo->hudHidden(), m_photo->handHidden()); });
    connect(&m_screens, &QcScreenState::phaseChanged, m_photo.get(), [this] {
        if (!m_screens.playing()) {
            m_photo->showHud();
        }
    });
}

void QcGameController::onContentReset()
{
    if (!m_parts.session) {
        m_icons.invalidate();
        m_preview->useMenu();
    }
    m_settings->character()->refreshLists();
}

QcStatus QcGameController::stopSession()
{
    QcStatus saved;
    // A draft of the look left open by a screen destroyed with the session is dropped, and a
    // change of the settings still waiting for its save is stored with the session's end.
    m_settings->character()->endDraft();
    m_settings->flushPendingSave();
    // A start that has not reached its next step stops here.
    afterFrame().cancel();
    m_input->releaseMouse();
    m_audio->stopWorldSounds();
    m_audio->music().director().setSituation(QcMusicDirector::menu());
    if (m_parts.meshes) {
        m_parts.meshes->waitForJobs();
        m_parts.meshes.reset();
    }
    if (m_parts.session) {
        m_parts.session->disconnectFromServer();
        m_parts.session.reset();
        m_player->sessionChanged();
    }
    if (m_parts.server) {
        saved = m_parts.server->shutdown();
        m_parts.server.reset();
    }
    if (m_parts.view) {
        m_parts.view->clearMeshes();
        m_parts.view->setAtlas({});
    }
    m_hud->debug()->clearWorld();
    m_preview->useMenu();
    m_worldAtlas.leaveWorld();

    // Back in the menu: the menu's own content instead of the last world's sounds.
    if (m_audio->isActive() && m_library->loadedContent()) {
        m_audio->setContent(m_library->loadedContent());
    }
    m_input->clearKeys();
    m_gamepad.reset();
    return saved;
}

void QcGameController::leaveGame()
{
    if (const QcStatus saved = stopSession(); !saved) {
        setPhase(Phase::Error, tr("The world could not be saved: %1").arg(saved.error()));
        return;
    }
    setPhase(Phase::Menu);
}

void QcGameController::startStatsLog(int intervalMs)
{
    m_frame.startStatsLog(intervalMs);
}

void QcGameController::startHealthLog(int seconds)
{
    m_frame.startHealthLog(seconds);
}
