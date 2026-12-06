# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Client session: tick, prediction, reconciliation, interpolation, light, weather, maps, the session's sound.
# Included by tests/CMakeLists.txt (decision E-417): paths are relative to tests/, and the test
# properties at the end of that file (labels, costs, required files) apply to these tests.

# Maps on the client (decisions E-801, E-802): the cache, the colours from the atlas, the image.
qc_add_test(test_client_maps SOURCES session/test_client_maps.cpp fixtures/QcTestImages.h LIBRARIES qc_clientcore)
# The threads between Kjuts and their children (decision E-839).
qc_add_test(test_kjut_threads SOURCES session/test_kjut_threads.cpp LIBRARIES qc_base_content qc_clientcore)
# The animations' clock (decision E-962): smoke and runes run without the daylight cycle, stand
# while the server stands and do not depend on the frame rate.
qc_add_test(test_world_effects SOURCES session/test_world_effects.cpp LIBRARIES qc_clientcore)
qc_add_test(test_weather_client SOURCES session/test_weather_client.cpp fixtures/QcTestWorld.h LIBRARIES qc_clientcore)
# Rain and snow keep up with fast flight (stage 102.6, decision E-1445).
qc_add_test(test_precipitation_flight SOURCES session/test_precipitation_flight.cpp fixtures/QcTestWorld.h LIBRARIES qc_clientcore)
# The prediction of the local player on its own (decision E-530): reconciliation, pending inputs, riding.
# The client session's tick thread (decision E-560): pacer and core on a fake clock, long frames of
# the session's thread (real time), order of commands, ending sessions, the fallback without a thread.
qc_add_test(test_session_tick SOURCES session/test_session_tick.cpp fixtures/QcRecordingTransport.h LIBRARIES qc_server qc_worlds qc_clientcore)
# The session on its tick thread against a server: wish to fly after landing, server stop and kick,
# death and respawn, riding, the same walk as with the timer in the session's thread.
qc_add_test(test_session_thread SOURCES session/test_session_thread.cpp fixtures/QcRecordingTransport.h fixtures/QcTestTls.h LIBRARIES qc_server qc_worlds qc_clientcore)
qc_add_test(test_prediction SOURCES session/test_prediction.cpp fixtures/QcTestWorld.h LIBRARIES qc_clientcore)
# Hit feedback on the client (decision E-971): the flash with the shown knockback, the tilt of the view.
qc_add_test(test_hit_feedback_client SOURCES session/test_hit_feedback_client.cpp LIBRARIES qc_clientcore)
qc_add_test(test_push_bodies SOURCES session/test_push_bodies.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_debug_report SOURCES session/test_debug_report.cpp fixtures/QcTestWorld.h LIBRARIES qc_clientcore)
qc_add_test(test_reconciliation SOURCES session/test_reconciliation.cpp fixtures/QcTestWorld.h LIBRARIES qc_clientcore)
qc_add_test(test_interpolation SOURCES session/test_interpolation.cpp fixtures/QcLatencyTransport.h LIBRARIES qc_server qc_worlds qc_clientcore)
# The client side of dimensions (decisions E-1002 to E-1004): the message, the world forgotten on a
# move, sky and dials of a dimension, players in different dimensions.
qc_add_test(test_dimension_client SOURCES session/test_dimension_client.cpp fixtures/QcTestUtil.h LIBRARIES qc_base_content qc_server qc_worlds qc_clientcore TIMEOUT 180)
qc_add_test(test_block_mirror SOURCES session/test_block_mirror.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_block_prediction SOURCES session/test_block_prediction.cpp fixtures/QcPredictionFixture.h fixtures/QcSessionMeshes.h
    LIBRARIES qc_server qc_worlds qc_clientcore TIMEOUT 150)
# A left click into the air swings for everyone; holding adds no swings (decisions E-1449, E-1450).
qc_add_test(test_air_swing SOURCES session/test_air_swing.cpp fixtures/QcPredictionFixture.h LIBRARIES qc_server qc_worlds qc_clientcore TIMEOUT 120)
qc_add_test(test_block_prediction_measure SOURCES session/test_block_prediction_measure.cpp fixtures/QcPredictionFixture.h fixtures/QcSessionMeshes.h
    LIBRARIES qc_server qc_worlds qc_clientcore)
qc_add_test(test_moving_lights SOURCES session/test_moving_lights.cpp LIBRARIES qc_base_content qc_clientcore)
# The atmosphere of the biome on the client (decisions E-1120 to E-1123): fog blend, particles, ambience, music.
qc_add_test(test_atmosphere_client SOURCES session/test_atmosphere_client.cpp fixtures/QcTestWorld.h LIBRARIES qc_base_content qc_clientcore)
# The End's music, ambience, healing beam, trails and sounds from motion (decisions E-1390 to E-1395).
qc_add_test(test_end_atmosphere SOURCES session/test_end_atmosphere.cpp fixtures/QcTestWorld.h LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_block_light_engine SOURCES session/test_block_light_engine.cpp LIBRARIES qc_clientcore TIMEOUT 500)
# The session's sounds reach the audio engine each tick (QcSessionAudio, part of QcSessionWiring).
qc_add_test(test_session_audio SOURCES session/test_session_audio.cpp LIBRARIES qc_server qc_app_core qc_worlds)
# Field of view while sprinting and the sprint latch (decision E-280).
qc_add_test(test_sprint_feel SOURCES session/test_sprint_feel.cpp LIBRARIES qc_clientcore)
qc_add_test(test_world_pause SOURCES session/test_world_pause.cpp fixtures/QcServerTestFixture.h fixtures/QcRawClient.h LIBRARIES qc_app_core qc_worlds qc_server TIMEOUT 150)
