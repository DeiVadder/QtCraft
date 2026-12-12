# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Camera flights (stage 97): tracks, spline and path, the server's pilot, the client's playback.
# Included by tests/CMakeLists.txt (decision E-417): paths are relative to tests/, and the test
# properties at the end of that file (labels, costs, required files) apply to these tests.

# The game's benchmark on a track (decisions E-1311 to E-1313): statistics, results, comparison.
# What a benchmark run holds and gives back, the page's switch "Measure uncapped" (E-1315).
# How a cancelled run gives the settings back and forgets its flight (E-1314).
qc_add_test(test_benchmark_cancel SOURCES flight/test_benchmark_cancel.cpp LIBRARIES qc_app_qml qc_worlds qc_base_content)
qc_add_test(test_benchmark_overrides SOURCES flight/test_benchmark_overrides.cpp LIBRARIES qc_app_qml qc_worlds qc_base_content)
qc_add_test(test_benchmark_result SOURCES flight/test_benchmark_result.cpp LIBRARIES qc_app_core)
# The prepared benchmark worlds and the base content's tracks through open air (E-1331 to E-1335).
qc_add_test(test_benchmark_tracks SOURCES flight/test_benchmark_tracks.cpp LIBRARIES qc_clientcore qc_worldgen qc_base_content TIMEOUT 300)
qc_add_test(test_benchmark_worlds SOURCES flight/test_benchmark_worlds.cpp fixtures/QcServerTestFixture.h fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 300)
qc_add_test(test_flight_playback SOURCES flight/test_flight_playback.cpp LIBRARIES qc_clientcore)
qc_add_test(test_flight_server SOURCES flight/test_flight_server.cpp fixtures/QcServerTestFixture.h fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 180)
qc_add_test(test_flight_track SOURCES flight/test_flight_track.cpp LIBRARIES qc_common qc_base_content)
qc_add_test(test_flight_view SOURCES flight/test_flight_view.cpp LIBRARIES qc_server qc_app_core qc_worlds qc_base_content TIMEOUT 120)
# The scenery flights behind the main menu and the credits (E-1666 to E-1669): track format, choice
# of the track, when the menu's flight runs or pauses, its setting, the run's view and rounds.
qc_add_test(test_scenery_flight SOURCES flight/test_scenery_flight.cpp LIBRARIES qc_app_core qc_base_content)
# The world behind the main menu in the game: it starts without the audio's content and leaves the
# menu's previews their atlas, also when the texture packs change (E-1669).
qc_add_test(test_scenery_menu SOURCES flight/test_scenery_menu.cpp LIBRARIES qc_app_qml qc_worlds qc_base_content TIMEOUT 180)
