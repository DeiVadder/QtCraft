// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/session/QcSessionWiring.h"

#include "app/controllers/QcHudState.h"
#include "app/controllers/QcPlayerController.h"
#include "app/controllers/QcScreenState.h"
#include "app/debug/QcDebugHud.h"
#include "app/hooks/QcStartupHooks.h"
#include "app/inventory/QcTradeController.h"
#include "app/inventory/QcWorkstationControllers.h"
#include "app/models/QcAdvancementTreeModel.h"
#include "app/session/QcSessionParts.h"
#include "app/session/QcWorldAtlas.h"
#include "audio/QcAudioEngine.h"
#include "clientcore/meshing/QcMeshScheduler.h"

namespace {

// The workstation `station` opening or closing shows or closes its screen `overlay`.
template<typename Station>
void connectScreen(const Station *station, QcScreenState &screens, QcScreenState::Overlay overlay)
{
    QObject::connect(station, &Station::opened, &screens, [&screens, overlay] { screens.workstationOpened(overlay); });
    QObject::connect(station, &Station::closed, &screens, [&screens, overlay] { screens.workstationClosed(overlay); });
}

} // namespace

QcSessionWiring::QcSessionWiring(QcSessionParts &parts, const Targets &targets)
    : m_parts(parts)
    , m_targets(targets)
    , m_audio(targets.audio)
{
}

void QcSessionWiring::connectSession()
{
    connectWorld();
    connectPlayer();
}

void QcSessionWiring::connectWorld()
{
    const QcClientSession *session = m_parts.session.get();
    connect(session, &QcClientSession::contentReady, this, &QcSessionWiring::onContentReady);
    connect(session, &QcClientSession::chunkLoaded, this, [this](QcChunkPos pos) { m_parts.meshes->chunkLoaded(*m_parts.session->world(), pos); });
    connect(session, &QcClientSession::chunkUnloaded, m_parts.meshes.get(), &QcMeshScheduler::chunkUnloaded);
    connect(session, &QcClientSession::dimensionChanged, this, &QcSessionWiring::onDimensionChanged);
    connect(session, &QcClientSession::blockChanged, this, [this](QcBlockPos pos, QcBlockId previous) {
        m_parts.meshes->blockChanged(*m_parts.session->world(), pos, previous);
    });
    // The player's own blocks are meshed first (decision E-853).
    connect(session, &QcClientSession::playerBlockChanged, this, [this](QcBlockPos pos, QcBlockId previous) {
        m_parts.meshes->blockChanged(*m_parts.session->world(), pos, previous, QcMeshScheduler::Priority::Player);
    });
    connect(session, &QcClientSession::ticked, this, &QcSessionWiring::ticked);
    // After the tick above: the sounds follow the player of this tick. A world behind the menu is
    // silent and keeps no chat (decision E-1669).
    if (!backdrop()) {
        m_audio.connectSession(*session);
        connect(session, &QcClientSession::chatReceived, &m_targets.hud, &QcHudState::addChatLine);
    }
    // The boss bars follow what the server tells; a new session starts without the old ones.
    connect(&session->bossBars(), &QcClientBossBars::changed, &m_targets.hud, &QcHudState::updateBossBars);
    m_targets.hud.updateBossBars();
    connect(session, &QcClientSession::stateChanged, this, &QcSessionWiring::onSessionState);

    connect(m_parts.meshes.get(), &QcMeshScheduler::meshReady, this, [this](quint64 key, std::shared_ptr<const QcChunkMesh> mesh) {
        m_targets.hud.debug()->meshed(key);
        if (m_parts.view) {
            m_parts.view->submitMesh(key, std::move(mesh));
        }
    });
    connect(m_parts.meshes.get(), &QcMeshScheduler::meshRemoved, this, [this](quint64 key) {
        if (m_parts.view) {
            m_parts.view->removeMesh(key);
        }
    });
}

void QcSessionWiring::onDimensionChanged()
{
    // The meshes and light of the old dimension go with its chunks (decision E-1002); waiting jobs
    // are dropped, the results of running ones are discarded when they arrive.
    m_parts.meshes->clear();
    if (m_parts.view) {
        m_parts.view->clearMeshes();
    }
    emit dimensionChanged();
}

void QcSessionWiring::connectPlayer()
{
    const QcClientSession *session = m_parts.session.get();
    const QcPlayerController *player = &m_targets.player;
    const QcTradeController *trade = &m_targets.trade;
    connect(session, &QcClientSession::inventoryChanged, player, &QcPlayerController::updateInventory);
    connect(session, &QcClientSession::craftingOpened, &m_targets.screens, &QcScreenState::craftingOpened);
    connect(session, &QcClientSession::foodChanged, player, &QcPlayerController::foodChanged);
    connect(session, &QcClientSession::experienceChanged, player, &QcPlayerController::experienceChanged);
    connect(session, &QcClientSession::airChanged, player, &QcPlayerController::airChanged);
    connect(session, &QcClientSession::frostChanged, player, &QcPlayerController::frostChanged);
    connect(session, &QcClientSession::ticked, player, &QcPlayerController::updateScoping);
    connect(session, &QcClientSession::gameModeChanged, player, &QcPlayerController::gameModeChanged);
    connect(session, &QcClientSession::actionRefused, player, &QcPlayerController::reportRefusal);
    connect(session, &QcClientSession::creditsChanged, player, &QcPlayerController::creditsChanged);
    connect(session, &QcClientSession::creditsChanged, this, [this, session] { m_targets.screens.creditsChanged(session->creditsShown()); });
    m_targets.player.sessionChanged();
    connect(session, &QcClientSession::advancementReached, &m_targets.player, &QcPlayerController::announceAdvancement);
    connect(session, &QcClientSession::advancementsChanged, &m_targets.advancements, &QcAdvancementTreeModel::update);
    connect(session, &QcClientSession::gameModeChanged, this, [this, session] { m_targets.screens.gameModeChanged(session->gameMode().rules()); });
    connect(session, &QcClientSession::machineOpened, this, &QcSessionWiring::onMachineOpened);
    connect(session, &QcClientSession::machineChanged, player, &QcPlayerController::updateMachine);
    connect(session, &QcClientSession::machineClosed, this, &QcSessionWiring::onMachineClosed);
    connect(&session->trading(), &QcClientTrading::opened, this, &QcSessionWiring::onTradeOpened);
    connect(&session->trading(), &QcClientTrading::changed, trade, &QcTradeController::update);
    connect(&session->trading(), &QcClientTrading::closed, this, &QcSessionWiring::onTradeClosed);
    connect(session, &QcClientSession::inventoryChanged, trade, &QcTradeController::update);
    connect(&session->signEditor(), &QcClientSignEditor::opened, &m_targets.screens, &QcScreenState::signOpened);
    connectStonecutter();
    connectEnchanting();
    connectAnvil();
    connectSmithing();
    connectGrindstone();
    connectBeacon();
    // On death the screens close before the health properties notify QML.
    connect(session, &QcClientSession::healthChanged, this, [this] { m_targets.screens.healthChanged(m_parts.session->isDead()); });
    connect(session, &QcClientSession::healthChanged, player, &QcPlayerController::healthChanged);
}

void QcSessionWiring::connectStonecutter()
{
    const QcClientSession *session = m_parts.session.get();
    const QcStonecutterController *stonecutter = m_targets.workstations.stonecutter();
    connectScreen(&session->stonecutter(), m_targets.screens, QcScreenState::Overlay::Stonecutter);
    connect(&session->stonecutter(), &QcClientStonecutter::opened, stonecutter, &QcStonecutterController::update);
    connect(&session->stonecutter(), &QcClientStonecutter::closed, stonecutter, &QcStonecutterController::update);
    connect(&session->stonecutter(), &QcClientStonecutter::changed, stonecutter, &QcStonecutterController::update);
    // The input and output slots live in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(&session->stonecutter(), &QcClientStonecutter::opened, player, &QcPlayerController::updateInventory);
    connect(&session->stonecutter(), &QcClientStonecutter::changed, player, &QcPlayerController::updateInventory);
    connect(&session->stonecutter(), &QcClientStonecutter::closed, player, &QcPlayerController::updateInventory);
}

void QcSessionWiring::connectAnvil()
{
    const QcClientSession *session = m_parts.session.get();
    const QcClientAnvil *anvil = &session->anvil();
    const QcAnvilController *controller = m_targets.workstations.anvil();
    connectScreen(anvil, m_targets.screens, QcScreenState::Overlay::Anvil);
    connect(anvil, &QcClientAnvil::opened, controller, &QcAnvilController::update);
    connect(anvil, &QcClientAnvil::closed, controller, &QcAnvilController::update);
    connect(anvil, &QcClientAnvil::changed, controller, &QcAnvilController::update);
    connect(session, &QcClientSession::experienceChanged, controller, &QcAnvilController::update);
    // The left, right and output slots live in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(anvil, &QcClientAnvil::opened, player, &QcPlayerController::updateInventory);
    connect(anvil, &QcClientAnvil::changed, player, &QcPlayerController::updateInventory);
    connect(anvil, &QcClientAnvil::closed, player, &QcPlayerController::updateInventory);
    // `--overlay anvil` fills the left and right slots from the hotbar like a furnace.
    connect(anvil, &QcClientAnvil::opened, &m_targets.startup, &QcStartupHooks::machineOpened);
}

void QcSessionWiring::connectSmithing()
{
    const QcClientSmithing *smithing = &m_parts.session->smithing();
    const QcSmithingController *controller = m_targets.workstations.smithing();
    connectScreen(smithing, m_targets.screens, QcScreenState::Overlay::Smithing);
    connect(smithing, &QcClientSmithing::opened, controller, &QcSmithingController::update);
    connect(smithing, &QcClientSmithing::closed, controller, &QcSmithingController::update);
    connect(smithing, &QcClientSmithing::changed, controller, &QcSmithingController::update);
    // The template, base, addition and output slots live in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(smithing, &QcClientSmithing::opened, player, &QcPlayerController::updateInventory);
    connect(smithing, &QcClientSmithing::changed, player, &QcPlayerController::updateInventory);
    connect(smithing, &QcClientSmithing::closed, player, &QcPlayerController::updateInventory);
    // `--overlay smithing` fills the three slots from the hotbar.
    connect(smithing, &QcClientSmithing::opened, &m_targets.startup, &QcStartupHooks::machineOpened);
}

void QcSessionWiring::connectGrindstone()
{
    const QcClientGrindstone *grindstone = &m_parts.session->grindstone();
    const QcGrindstoneController *controller = m_targets.workstations.grindstone();
    connectScreen(grindstone, m_targets.screens, QcScreenState::Overlay::Grindstone);
    connect(grindstone, &QcClientGrindstone::opened, controller, &QcGrindstoneController::update);
    connect(grindstone, &QcClientGrindstone::closed, controller, &QcGrindstoneController::update);
    connect(grindstone, &QcClientGrindstone::changed, controller, &QcGrindstoneController::update);
    // The top, bottom and output slots live in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(grindstone, &QcClientGrindstone::opened, player, &QcPlayerController::updateInventory);
    connect(grindstone, &QcClientGrindstone::changed, player, &QcPlayerController::updateInventory);
    connect(grindstone, &QcClientGrindstone::closed, player, &QcPlayerController::updateInventory);
    // `--overlay grindstone` fills the two slots from the hotbar.
    connect(grindstone, &QcClientGrindstone::opened, &m_targets.startup, &QcStartupHooks::machineOpened);
}

void QcSessionWiring::connectBeacon()
{
    const QcClientBeacon *beacon = &m_parts.session->beacon();
    const QcBeaconController *controller = m_targets.workstations.beacon();
    connectScreen(beacon, m_targets.screens, QcScreenState::Overlay::Beacon);
    connect(beacon, &QcClientBeacon::opened, controller, &QcBeaconController::opened);
    connect(beacon, &QcClientBeacon::closed, controller, &QcBeaconController::update);
    connect(beacon, &QcClientBeacon::changed, controller, &QcBeaconController::update);
    // The payment slot lives in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(beacon, &QcClientBeacon::opened, player, &QcPlayerController::updateInventory);
    connect(beacon, &QcClientBeacon::changed, player, &QcPlayerController::updateInventory);
    connect(beacon, &QcClientBeacon::closed, player, &QcPlayerController::updateInventory);
    // `--overlay beacon` puts the first hotbar slot into the payment slot.
    connect(beacon, &QcClientBeacon::opened, &m_targets.startup, &QcStartupHooks::machineOpened);
}

void QcSessionWiring::connectEnchanting()
{
    const QcClientSession *session = m_parts.session.get();
    const QcClientEnchanting *table = &session->enchanting();
    const QcEnchantingController *enchanting = m_targets.workstations.enchanting();
    connectScreen(table, m_targets.screens, QcScreenState::Overlay::Enchanting);
    connect(table, &QcClientEnchanting::opened, enchanting, &QcEnchantingController::update);
    connect(table, &QcClientEnchanting::closed, enchanting, &QcEnchantingController::update);
    connect(table, &QcClientEnchanting::changed, enchanting, &QcEnchantingController::update);
    connect(session, &QcClientSession::experienceChanged, enchanting, &QcEnchantingController::update);
    // The item and lapis slots live in the inventory model's machine rows.
    const QcPlayerController *player = &m_targets.player;
    connect(table, &QcClientEnchanting::opened, player, &QcPlayerController::updateInventory);
    connect(table, &QcClientEnchanting::changed, player, &QcPlayerController::updateInventory);
    connect(table, &QcClientEnchanting::closed, player, &QcPlayerController::updateInventory);
    // `--overlay enchanting` fills the item and lapis slots from the hotbar like a furnace.
    connect(table, &QcClientEnchanting::opened, &m_targets.startup, &QcStartupHooks::machineOpened);
}

void QcSessionWiring::onSessionState(QcClientSession::State state)
{
    if (state == QcClientSession::State::Playing) {
        emit playing();
    } else if (state == QcClientSession::State::Disconnected) {
        emit disconnected(m_parts.session->disconnectReason());
    }
}

void QcSessionWiring::onContentReady()
{
    m_targets.atlas.enterWorld(backdrop());
    m_targets.player.useContent();
    m_targets.audio.setContent(m_parts.session->content());
}

void QcSessionWiring::onMachineOpened()
{
    m_targets.player.nameOpenMachine();
    m_targets.screens.machineOpened(m_parts.session->machine().isContainer(), m_parts.session->machine().isBrewing());
    m_targets.player.updateMachine();
    m_targets.startup.machineOpened();
}

void QcSessionWiring::onMachineClosed()
{
    m_targets.screens.machineClosed();
    m_targets.player.updateMachine();
}

void QcSessionWiring::onTradeOpened()
{
    m_targets.trade.reset();
    m_targets.screens.tradeOpened();
    m_targets.startup.tradeOpened();
}

void QcSessionWiring::onTradeClosed()
{
    m_targets.screens.tradeClosed();
    m_targets.trade.update();
}
