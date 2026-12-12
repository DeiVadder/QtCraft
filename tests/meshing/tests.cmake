# SPDX-FileCopyrightText: 2026 the QtCraft authors
# SPDX-License-Identifier: GPL-3.0-or-later

# Meshing of chunks and entities, figures.
# Included by tests/CMakeLists.txt (decision E-417): paths are relative to tests/, and the test
# properties at the end of that file (labels, costs, required files) apply to these tests.

# When the HUD names the selected item over the hotbar (decision E-885).
qc_add_test(test_held_item_name SOURCES meshing/test_held_item_name.cpp LIBRARIES qc_app_core)
qc_add_test(test_mesher SOURCES meshing/test_mesher.cpp fixtures/QcMesherFixture.h LIBRARIES qc_clientcore)
# Single upright planes of shapes and the crops' "#" (decision E-1430).
qc_add_test(test_mesher_planes SOURCES meshing/test_mesher_planes.cpp LIBRARIES qc_base_content qc_clientcore)
# Faces where translucent blocks meet translucent water (decisions E-868, E-959).
qc_add_test(test_mesher_shores SOURCES meshing/test_mesher_shores.cpp fixtures/QcMesherFixture.h LIBRARIES qc_clientcore)
# The corner heights of a liquid's surface (decision E-885).
qc_add_test(test_liquid_surface SOURCES meshing/test_liquid_surface.cpp LIBRARIES qc_clientcore)
qc_add_test(test_packed_mesh SOURCES meshing/test_packed_mesh.cpp LIBRARIES qc_clientcore)
qc_add_test(test_mesh_scheduler SOURCES meshing/test_mesh_scheduler.cpp LIBRARIES qc_clientcore)
# The pure parts of the realistic water (decision E-906): eye under water, wrapped time and camera, Water block.
qc_add_test(test_water_look SOURCES meshing/test_water_look.cpp LIBRARIES qc_clientcore)
qc_add_test(test_armour_mesh SOURCES meshing/test_armour_mesh.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_entity_culling SOURCES meshing/test_entity_culling.cpp LIBRARIES qc_clientcore)
qc_add_test(test_bow_pose SOURCES meshing/test_bow_pose.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_bow_stages SOURCES meshing/test_bow_stages.cpp LIBRARIES qc_base_content qc_clientcore)
# The thin flames along a burning projectile (decision E-1475).
qc_add_test(test_projectile_flames SOURCES meshing/test_projectile_flames.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_forced_pose SOURCES meshing/test_forced_pose.cpp LIBRARIES qc_app_core)
qc_add_test(test_hand_swing SOURCES meshing/test_hand_swing.cpp LIBRARIES qc_clientcore)
qc_add_test(test_held_item SOURCES meshing/test_held_item.cpp LIBRARIES qc_base_content qc_clientcore)
# Dropped items on the ground: one solid turning item (decision E-991).
qc_add_test(test_dropped_item SOURCES meshing/test_dropped_item.cpp LIBRARIES qc_base_content qc_clientcore)
# The glint of enchanted items (decision E-1270): which stacks shimmer and the meshes' glint indices.
qc_add_test(test_glint SOURCES meshing/test_glint.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_sprite_resolution SOURCES meshing/test_sprite_resolution.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_hold_content SOURCES meshing/test_hold_content.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_boat_look SOURCES meshing/test_boat_look.cpp LIBRARIES qc_clientcore)
qc_add_test(test_cape SOURCES meshing/test_cape.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_cape_swing SOURCES meshing/test_cape_swing.cpp LIBRARIES qc_clientcore)
# The glide pose of camera flights and elytra (decision E-1297).
qc_add_test(test_glide_pose SOURCES meshing/test_glide_pose.cpp LIBRARIES qc_clientcore)
# The walk and the eyes of creatures built from boxes (decision E-888).
qc_add_test(test_box_legs SOURCES meshing/test_box_legs.cpp LIBRARIES qc_base_content qc_clientcore)
# Joints of box models: the shade dragon's wings, jaw and glowing eyes (decision E-1237).
qc_add_test(test_joint_pose SOURCES meshing/test_joint_pose.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_squid_looks SOURCES meshing/test_squid_looks.cpp LIBRARIES qc_base_content qc_clientcore)
qc_add_test(test_mesher_shapes SOURCES meshing/test_mesher_shapes.cpp fixtures/QcWorldMesh.h LIBRARIES qc_clientcore)
# Piston heads and diode tops of the base content (decision E-874).
qc_add_test(test_mesher_signal_shapes SOURCES meshing/test_mesher_signal_shapes.cpp fixtures/QcWorldMesh.h LIBRARIES qc_base_content qc_clientcore)
# The faces of the End's portals in their own lists with their rims (decisions E-1545, E-1546).
qc_add_test(test_mesher_portals SOURCES meshing/test_mesher_portals.cpp fixtures/QcWorldMesh.h LIBRARIES qc_base_content qc_clientcore)
# Headless measurement of the section meshes (stage 33.2); QTCRAFT_MESH_MEASURE=full for the recorded sizes.
qc_add_test(test_mesh_measure SOURCES meshing/test_mesh_measure.cpp LIBRARIES qc_base_content qc_worldgen qc_clientcore TIMEOUT 300)
# Headless measurement of the mesh of many dropped items (decision E-991); QTCRAFT_DROP_MEASURE=full for the recorded sizes.
qc_add_test(test_drop_measure SOURCES meshing/test_drop_measure.cpp LIBRARIES qc_base_content qc_clientcore)
# The beam of a beacon: core, glow, segments, faces looking out (decision E-1143).
qc_add_test(test_beam_mesher SOURCES meshing/test_beam_mesher.cpp LIBRARIES qc_clientcore)
