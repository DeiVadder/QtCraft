# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Camera flights (stage 97): tracks, spline and path, the server's pilot, the client's playback.
# Included by tests/CMakeLists.txt (decision E-417): paths are relative to tests/, and the test
# properties at the end of that file (labels, costs, required files) apply to these tests.

qc_add_test(test_flight_playback SOURCES flight/test_flight_playback.cpp LIBRARIES qc_clientcore)
qc_add_test(test_flight_server SOURCES flight/test_flight_server.cpp fixtures/QcServerTestFixture.h fixtures/QcRawClient.h LIBRARIES qc_server TIMEOUT 180)
qc_add_test(test_flight_track SOURCES flight/test_flight_track.cpp LIBRARIES qc_common qc_base_content)
qc_add_test(test_flight_view SOURCES flight/test_flight_view.cpp LIBRARIES qc_server qc_app_core qc_worlds qc_base_content TIMEOUT 120)
