// SPDX-FileCopyrightText: 2026 the QtCraft authors
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/startup/QcAppOptions.h"

#include "clientcore/settings/QcDebugOptions.h"
#include "common/gameplay/QcGameMode.h"
#include "worldgen/generators/QcWorldGenerators.h"

#include <QCommandLineParser>
#include <QGuiApplication>

using namespace Qt::StringLiterals;

namespace {

QList<QCommandLineOption> commandLineOptions()
{
    return {
        {u"play"_s, u"Start a single-player world immediately."_s},
        {u"world-type"_s, u"World type for --play: terrain (default), flat, void or showcase (implies --play)."_s, u"type"_s},
        {u"flat-layers"_s, u"Layers of a flat world for --play, bottom up, e.g. 'bedrock,59*stone,3*dirt,grass_block' (with --world-type flat)."_s,
         u"layers"_s},
        {u"game-mode"_s, u"Game mode for --play: survival (default), creative or adventure."_s, u"mode"_s, u"survival"_s},
        {u"start-dimension"_s, u"Dimension the world of --play starts in, e.g. 'qtcraft:nether' (default: the overworld)."_s, u"name"_s},
        {u"showcase"_s, u"Start an unsaved showcase world immediately: every block, creature and item on show (same as --world-type showcase)."_s},
        // NOLINT(qc-duplicate): rows of the option table, alike in shape only
        {u"flight"_s, u"Fly a camera flight of the content ('overworld_tour') in the unsaved world its track names (implies --play); --camera behind follows the own figure."_s,
         u"track"_s},
        {u"flight-at"_s, u"With --flight: hold at this moment of the track, in seconds (pictures at fixed times)."_s, u"seconds"_s},
        {u"benchmark"_s, u"Run the game's benchmark on a camera flight of the content ('overworld_tour'): measure the frames, save the result in <data>/benchmarks and quit; the own figure is seen from behind, --camera first flies in its eyes."_s,
         u"track"_s},
        {u"benchmark-seconds"_s, u"With --benchmark: stop after this many seconds instead of at the track's end."_s, u"seconds"_s},
        {u"benchmark-result"_s, u"With --benchmark: also write the result as JSON to this file."_s, u"file"_s},
        {u"world"_s, u"World name for --play."_s, u"name"_s, u"Test World"_s},
        {u"seed"_s, u"World seed for --play."_s, u"seed"_s, u"0"_s},
        {u"look"_s, u"Initial view direction 'yaw,pitch' in degrees."_s, u"yaw,pitch"_s},
        {u"camera"_s, u"View mode: first, behind, front or side (test hook, not saved)."_s, u"mode"_s},
        {u"pose"_s, u"Freeze the player's pose: walk (walk:<metres> also freezes every creature at that point of its walk), swing (swing:<0..1> for a moment of the swing), swim, jump, sneak, death, hurt:<0..1>[:<degrees>] (a moment of a hurt from that side of the view), pulse:<0..1> (the tentacles of pulsing swimmers held that far open) draw:<0..1> (a launcher drawn with that power) or glide (glide:<degrees> at that glide pitch, default -10; lying with worn wings spread; test hook)."_s, u"pose"_s},
        {u"spawn"_s, u"Spawn above the block column 'x,z' (test hook)."_s, u"x,z"_s},
        {u"chat"_s, u"Chat line or /command sent once the world is loaded (repeatable); '@<ms> <text>' sends it that many milliseconds later."_s,
         u"text"_s},
        {u"overlay"_s, u"Screen opened once the world is loaded: inventory, pause, settings, controls, debug (the debug options), character, lan (open to LAN), players (the player list as if its key were held), chat, handbook, furnace (uses the block in view and fills it from hotbar slots 1 and 2), brewing (the same, and its bottles from slots 3 to 5) or chest (uses the block in view and moves the hotbar into it); message:<text> shows the message screen with that text, as after a world that could not start (test hook for screenshots, with and without --play). loading:<stage>[,<kind>[,<arrived>,<meshed>,<needed>]] shows the loading screen in that state (stage content, world, joining, chunks or meshes; kind newworld, savedworld or network), '@<ms> starting' the start screen (screenshots). Without --play: multiplayer opens the main menu's multiplayer page (with --join the join runs there and a refusal stays on screen). Repeatable: '@<ms> <screen>' switches that many milliseconds later ('@<ms> ' closes the screen and the handbook, '@<ms> pick:<row>' picks up a stack in the open slot screen, '@<ms> hover:<x>,<y>' moves the pointer there, e.g. for a tooltip, '@<ms> open:<objectName>' opens that combo box's list, popup, dialog or menu page, '@<ms> text:<objectName>=<text>' types into a field, '@<ms> click:<objectName>' clicks that button, '@<ms> focus:<objectName>' gives that control the focus, '@<ms> fly' starts flying in creative mode)."_s,
         u"name"_s},
        {u"handbook"_s, u"Open the handbook at an entry ('block:qtcraft:stone', 'zombie') or with a search, once the world is loaded (at once without --play)."_s,
         u"entry"_s},
        {u"view-distance"_s, u"View distance in chunks for this run, 2 to 64 (decision E-1320; not stored)."_s, u"chunks"_s},
        {u"language"_s, u"UI language, e.g. 'de'."_s, u"locale"_s},
        {u"mods-dir"_s, u"Directory with mods (default: the game's mods directory)."_s, u"dir"_s},
        {u"no-mods"_s, u"Load only the base game."_s},
        {u"no-audio"_s, u"Do not open an audio device; the game is silent."_s},
        {u"screen"_s, u"Open the window on this screen: 'builtin' (the computer's own display), an index or a name (also QTCRAFT_SCREEN)."_s,
         u"screen"_s},
        {u"background"_s, u"Scripted run: never take the focus or capture the mouse (also QTCRAFT_BACKGROUND=1)."_s},
        {u"stats"_s, u"Log the debug data as a JSON line 'STATS {...}' every this many milliseconds while a world runs (also QTCRAFT_STATS)."_s,
         u"ms"_s},
        {u"debug-display"_s, u"Debug display level: off, compact or full (like the debug key; kept in the settings)."_s, u"level"_s},
        {u"debug-show"_s, u"Debug visualisations to switch on, comma-separated: chunkBorders, hitboxes, lightValues, mobGoals, remeshFlash (kept in the settings)."_s,
         u"list"_s},
        {u"preview"_s, u"Fix what the character previews show (test hook), comma-separated: animation=stand|walk|mine, side=front|back, turn=<degrees>, zoom=<0..1>, gaze=<x>:<y>, time=<seconds>."_s,
         u"settings"_s},
        {u"join"_s, u"Join the network game at 'host[:port]' at once ([v6]:port for IPv6)."_s, u"address"_s},
        {u"player-name"_s, u"Player name for --join."_s, u"name"_s, u"Player"_s},
        {u"password"_s, u"Server password for --join (also QTCRAFT_SERVER_PASSWORD)."_s, u"password"_s},
        {u"host-lan"_s, u"With --play: open the world to network players on this port once it runs (0: any free port)."_s, u"port"_s},
    };
}

// --world-type names a known type, --flat-layers comes with --world-type flat. Whether the layers
// themselves are valid is known once the content is loaded (QcGameController::worldRefused).
QString worldTypeError(const QcAppOptions &options, bool flatLayersGiven)
{
    if (!options.worldType.isEmpty() && !QcWorldGenerators::isKnown(options.worldType)) {
        return u"Unknown world type '%1' (%2)"_s.arg(options.worldType, QcWorldGenerators::types().join(u", "_s));
    }
    if (flatLayersGiven && options.worldType != QLatin1StringView(QcWorldGenerators::flat)) {
        return u"--flat-layers needs --world-type flat"_s;
    }
    return {};
}

// --debug-display names a level, --debug-show only known visualisations.
QString debugOptionsError(const QcAppOptions &options)
{
    if (options.debugDisplay && !QcDebugOptions::levelFromName(*options.debugDisplay)) {
        return u"Unknown debug display level '%1' (off, compact, full)"_s.arg(*options.debugDisplay);
    }
    const QStringList visuals = options.debugShow.value_or(QString()).split(u',', Qt::SkipEmptyParts);
    for (const QString &visual : visuals) {
        if (!QcDebugOptions::visualFromId(visual.trimmed())) {
            return u"Unknown debug visualisation '%1'"_s.arg(visual.trimmed());
        }
    }
    return {};
}

// The first error of the options that need no parser any more; empty when they fit together.
QString optionsError(const QcAppOptions &options, bool flatLayersSet)
{
    if (const QString error = worldTypeError(options, flatLayersSet); !error.isEmpty()) {
        return error;
    }
    if (!QcGameModes::parse(options.gameMode)) {
        return u"Unknown game mode '%1' (survival, creative, adventure or spectator)"_s.arg(options.gameMode);
    }
    if (const QString error = debugOptionsError(options); !error.isEmpty()) {
        return error;
    }
    if (options.flightAt && !options.flight) {
        return u"--flight-at needs --flight"_s;
    }
    if ((options.benchmarkSeconds || !options.benchmarkResult.isEmpty()) && !options.benchmark) {
        return u"--benchmark-seconds and --benchmark-result need --benchmark"_s;
    }
    if (options.benchmark && options.play) {
        return u"--benchmark starts the world of its track; leave out --play, --flight and --world-type"_s;
    }
    return {};
}

} // namespace

QcAppOptions QcAppOptions::parse(const QGuiApplication &app)
{
    QCommandLineParser parser;
    parser.setApplicationDescription(u"QtCraft voxel sandbox"_s);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions(commandLineOptions());
    const QcDiagnosticsOptions diagnosticsOptions;
    parser.addOptions(diagnosticsOptions.all());
    parser.process(app);

    const auto optional = [&parser](const QString &name) { return parser.isSet(name) ? std::optional(parser.value(name)) : std::nullopt; };
    QcAppOptions options;
    options.worldType = parser.isSet(u"showcase"_s) ? u"showcase"_s : parser.value(u"world-type"_s);
    options.flatLayers = parser.value(u"flat-layers"_s);
    options.gameMode = parser.value(u"game-mode"_s);
    options.startDimension = parser.value(u"start-dimension"_s);
    options.flight = optional(u"flight"_s);
    options.flightAt = optional(u"flight-at"_s);
    options.benchmark = optional(u"benchmark"_s);
    options.benchmarkSeconds = optional(u"benchmark-seconds"_s);
    options.benchmarkResult = parser.value(u"benchmark-result"_s);
    options.play = parser.isSet(u"play"_s) || !options.worldType.isEmpty() || options.flight.has_value();
    options.world = parser.value(u"world"_s);
    options.seed = parser.value(u"seed"_s);
    options.camera = optional(u"camera"_s);
    options.pose = parser.value(u"pose"_s);
    options.look = optional(u"look"_s);
    options.spawn = optional(u"spawn"_s);
    options.chat = parser.values(u"chat"_s);
    options.overlays = parser.values(u"overlay"_s);
    options.handbook = optional(u"handbook"_s);
    options.viewDistance = optional(u"view-distance"_s);
    options.language = parser.value(u"language"_s);
    options.modsDirectory = parser.value(u"mods-dir"_s);
    options.noMods = parser.isSet(u"no-mods"_s);
    options.noAudio = parser.isSet(u"no-audio"_s);
    options.screen = parser.isSet(u"screen"_s) ? parser.value(u"screen"_s) : qEnvironmentVariable("QTCRAFT_SCREEN");
    options.background = parser.isSet(u"background"_s) || qEnvironmentVariable("QTCRAFT_BACKGROUND") == u"1"_s;
    options.stats = parser.value(u"stats"_s);
    options.debugDisplay = optional(u"debug-display"_s);
    options.debugShow = optional(u"debug-show"_s);
    options.join = optional(u"join"_s);
    options.playerName = parser.value(u"player-name"_s);
    options.password = parser.isSet(u"password"_s) ? parser.value(u"password"_s) : qEnvironmentVariable("QTCRAFT_SERVER_PASSWORD");
    if (parser.isSet(u"host-lan"_s)) {
        options.hostLan = parser.value(u"host-lan"_s).toInt();
    }
    options.error = optionsError(options, parser.isSet(u"flat-layers"_s));
    if (QcResult<QcDiagnosticsSetup> diagnostics = diagnosticsOptions.read(parser); !diagnostics) {
        options.error = options.error.isEmpty() ? diagnostics.error() : options.error;
    } else {
        options.diagnostics = std::move(*diagnostics);
    }
    if (const QcResult<QcPreviewHook> preview = QcPreviewHook::parse(parser.value(u"preview"_s)); !preview) {
        options.error = options.error.isEmpty() ? preview.error() : options.error;
    } else {
        options.preview = *preview;
    }
    return options;
}

QString QcAppOptions::offscreenRunError() const
{
    if (qEnvironmentVariableIntValue("QTCRAFT_BENCHMARK") > 0) {
        return u"Benchmarks measure the real window and do not run offscreen (set QTCRAFT_OFFSCREEN=0, decision E-229)"_s;
    }
    // The game's benchmark ends the run itself (tests and pictures of its pages, decision E-1314).
    if (qEnvironmentVariableIsEmpty("QTCRAFT_SCREENSHOT") && !benchmark) {
        return u"An offscreen run needs QTCRAFT_SCREENSHOT: without a window nothing would end it"_s;
    }
    return {};
}
