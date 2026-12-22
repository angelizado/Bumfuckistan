# Standalone build for the diagnostic map/collision viewer.
#
#   cmake -S viewer -B build-viewer -G "Visual Studio 18 2026" -A x64
#   cmake --build build-viewer --config Release --parallel
#
# skate3_core is consumed as a target. When this directory is built on its own,
# the parent project is added once to provide it; when the root project later
# adds this directory, skate3_core already exists and is not added again.
cmake_minimum_required(VERSION 3.24)
project(skate3_viewer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(SKATE3_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
include_directories("${SKATE3_REPO_ROOT}/platform/include") # skate3::io long paths (research/LONG_PATHS.md)
if(NOT TARGET skate3_core)
  add_subdirectory("${SKATE3_REPO_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/skate3_core")
endif()

add_subdirectory("${SKATE3_REPO_ROOT}/assets" "${CMAKE_CURRENT_BINARY_DIR}/assets")
add_subdirectory("${SKATE3_REPO_ROOT}/renderer" "${CMAKE_CURRENT_BINARY_DIR}/renderer")

# Embeddable diagnostic viewer for physics/gameplay testing (window, debug camera,
# map + collision, debug draw, body snapshots). Hosts link this and own the loop.
# ==== custom maps ==== (research/CUSTOM_MAPS.md) the exporter Blender runs is built into the exe: its lines as a C++ source.
set(SKATE3_MAP_EXPORTER "${CMAKE_CURRENT_LIST_DIR}/../tools/blender/skate3_map_tools/export_map.py")
set(SKATE3_MAP_EXPORTER_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/custom_map_exporter.cpp")
add_custom_command(
  OUTPUT "${SKATE3_MAP_EXPORTER_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DINPUT=${SKATE3_MAP_EXPORTER}" "-DOUTPUT=${SKATE3_MAP_EXPORTER_SOURCE}" -DNAMESPACE=skate3::viewer::data
          -DSYMBOL=custom_map_exporter -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_text.cmake"
  DEPENDS "${SKATE3_MAP_EXPORTER}" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_text.cmake"
  COMMENT "export_map.py -> custom_map_exporter.cpp"
  VERBATIM)
# ==== blend export ==== (research/DEMO_BLEND_EXPORT.md) the script Blender runs on a demo's exported folder, built into the exe too.
set(SKATE3_DEMO_ASSEMBLER "${CMAKE_CURRENT_LIST_DIR}/../tools/blender/demo_blend/assemble_demo.py")
set(SKATE3_DEMO_ASSEMBLER_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/demo_blend_assembler.cpp")
add_custom_command(
  OUTPUT "${SKATE3_DEMO_ASSEMBLER_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DINPUT=${SKATE3_DEMO_ASSEMBLER}" "-DOUTPUT=${SKATE3_DEMO_ASSEMBLER_SOURCE}" -DNAMESPACE=skate3::viewer::data
          -DSYMBOL=demo_blend_assembler -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_text.cmake"
  DEPENDS "${SKATE3_DEMO_ASSEMBLER}" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_text.cmake"
  COMMENT "assemble_demo.py -> demo_blend_assembler.cpp"
  VERBATIM)
add_library(skate3_debug_viewer STATIC src/debug_viewer.cpp src/retail_shadows.cpp src/retail_world.cpp src/character_scene_lighting.cpp src/win32_window.cpp
            src/custom_map_world.cpp src/map_pack.cpp "${SKATE3_MAP_EXPORTER_SOURCE}" src/blend_export.cpp "${SKATE3_DEMO_ASSEMBLER_SOURCE}")
# ==== map packs ==== (src/map_pack.cpp) sealed with Windows' own crypto and compressed with its own compression
if(WIN32)
  target_link_libraries(skate3_debug_viewer PUBLIC bcrypt Cabinet)
endif()
# ==== map packs ==== an export built by hand, packed with a test key and read back; changed packs refused; the BC encoder.
add_executable(skate3_map_pack_tests tests/map_pack_tests.cpp)
target_link_libraries(skate3_map_pack_tests PRIVATE skate3_debug_viewer)
add_test(NAME map_pack_tests COMMAND skate3_map_pack_tests)
# ==== blend export ==== the PC2 and mesh files round trip, the camera's axes in Blender's
add_executable(skate3_blend_export_tests tests/blend_export_tests.cpp)
target_link_libraries(skate3_blend_export_tests PRIVATE skate3_debug_viewer)
add_test(NAME blend_export_tests COMMAND skate3_blend_export_tests)
add_executable(skate3_character_scene_lighting_tests tests/character_scene_lighting_tests.cpp)
target_link_libraries(skate3_character_scene_lighting_tests PRIVATE skate3_debug_viewer)
if(SKATE3_GAME_DATA_DIR AND EXISTS "${SKATE3_GAME_DATA_DIR}/big/db.big")
  add_test(NAME cas_scene_lighting_owned COMMAND skate3_character_scene_lighting_tests "${SKATE3_GAME_DATA_DIR}/big")
endif()
target_include_directories(skate3_debug_viewer PUBLIC include PRIVATE src)
target_link_libraries(skate3_debug_viewer PUBLIC skate3_renderer)
target_compile_definitions(skate3_debug_viewer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
  target_compile_options(skate3_debug_viewer PRIVATE /bigobj) # debug_viewer.cpp exceeds the default section limit
endif()
# ==== xex reader ==== pause_menu_host.hpp maps your own default.xex + TU3 itself when its host hands it no image (xex/,
# research/XEX_READER.md). A standalone viewer build without the root project has no reader and needs --exe-image.
if(TARGET skate3_xex)
  target_link_libraries(skate3_debug_viewer PUBLIC skate3_xex)
  target_compile_definitions(skate3_debug_viewer PUBLIC SKATE3_HAS_XEX_READER=1)
endif()

# Console subsystem on purpose: load/pick diagnostics are printed to stdout.
add_executable(skate3_viewer src/main.cpp)
target_link_libraries(skate3_viewer PRIVATE skate3_debug_viewer)
target_compile_definitions(skate3_viewer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

# XInput-controlled kinematic playtest host. Uses ray support, not the retail solver.
add_executable(skate3_physics_debug_demo examples/physics_debug_demo.cpp)
target_link_libraries(skate3_physics_debug_demo PRIVATE skate3_debug_viewer)
target_compile_definitions(skate3_physics_debug_demo PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)

include(CTest)
if(BUILD_TESTING)
  add_subdirectory("${SKATE3_REPO_ROOT}/tests/rendering" "${CMAKE_CURRENT_BINARY_DIR}/tests_rendering")
endif()

# Original startup and new-career presentation host; stop at the friend-owned editor/gameplay handoff.
add_executable(skate3_startup_viewer src/startup_preview.cpp)
target_include_directories(skate3_startup_viewer PRIVATE src)
target_link_libraries(skate3_startup_viewer PRIVATE skate3_debug_viewer Xinput winmm)
target_compile_definitions(skate3_startup_viewer PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
if(MSVC)
  target_compile_options(skate3_startup_viewer PRIVATE /W4 /WX /permissive-)
endif()
