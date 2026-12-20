# Headless renderer/asset tests: no GPU, window or Vulkan device required.
add_executable(skate3_rendering_tests rendering_tests.cpp)
target_link_libraries(skate3_rendering_tests PRIVATE skate3_render_scene)
target_compile_definitions(skate3_rendering_tests PRIVATE SKATE3_FREEPLAY_PRIVATE="${SKATE3_REPO_ROOT}/private"
  SKATE3_TEST_DATA="${SKATE3_REPO_ROOT}/tests/data/vertex-modes.rwcmset"
  SKATE3_PRIVATE_UNIVERSITY="${SKATE3_REPO_ROOT}/private/University.s3collision")
add_test(NAME rendering_scene COMMAND skate3_rendering_tests)

# ==== weather ==== render/weather.hpp (research/modding/WEATHER.md): the ramps, the lightning and the thunder's delay; header only.
add_executable(skate3_weather_tests weather_tests.cpp)
target_include_directories(skate3_weather_tests PRIVATE "${SKATE3_REPO_ROOT}/renderer/include")
add_test(NAME weather_system COMMAND skate3_weather_tests)

# ==== baked reflections ==== render/reflection_probes.hpp: the probe picture's mapping, cube lookup and BC1 blocks; header only.
add_executable(skate3_reflection_probe_tests reflection_probe_tests.cpp)
target_include_directories(skate3_reflection_probe_tests PRIVATE "${SKATE3_REPO_ROOT}/renderer/include")
add_test(NAME reflection_probes COMMAND skate3_reflection_probe_tests)

add_executable(skate3_asset_tests native_unlock_save_tests.cpp native_profile_data_save_tests.cpp native_profile_settings_save_tests.cpp inflate_tests.cpp skate_map_tests.cpp big_tests.cpp vlt_tests.cpp
  xenos_shader_tests.cpp rx2_tests.cpp crossbar_tests.cpp world_frame_tests.cpp skate1_world_tests.cpp asset_tests_main.cpp)
# Optional: path to the user's own extracted disc data folder (the one containing big/ and content/).
# Tests that need original game files are skipped when this is empty or missing.
set(SKATE3_GAME_DATA_DIR "" CACHE PATH "Local Skate 3 data folder for optional asset tests")
target_link_libraries(skate3_asset_tests PRIVATE skate3_assets)
target_compile_definitions(skate3_asset_tests PRIVATE
  SKATE3_PRIVATE_NATIVE_UNLOCK_REFERENCE="${SKATE3_REPO_ROOT}/private/finger-research/skate2-sdk-unlocks-reference.chunk"
  SKATE3_PRIVATE_UNIVERSITY_SKATE="${SKATE3_REPO_ROOT}/private/University.skate"
  SKATE3_GAME_DATA_DIR="${SKATE3_GAME_DATA_DIR}"
  # Optional pause-menu inputs: the ignored extracted front end and the user's TU3 memory image.
  SKATE3_RETAIL_UI_DIR="${SKATE3_REPO_ROOT}/work/retail-ui"
  SKATE3_TU3_IMAGE="${SKATE3_TU3_CODE_DIR}/tu3-mapped.bin")
if(MSVC)
  target_compile_options(skate3_asset_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME asset_loading COMMAND skate3_asset_tests)

# ==== skate it world ==== assets/skate_it_world.hpp (research/SKATE_IT_WORLD.md): the GX texture decoders, the Wii collision header and
# the data lookup on synthetic data; with SKATE_IT_DATA set (a decrypted Skate It image or Dolphin extract) every world is read whole too.
add_executable(skate3_skate_it_world_tests skate_it_world_tests.cpp)
target_link_libraries(skate3_skate_it_world_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skate_it_world_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME skate_it_world COMMAND skate3_skate_it_world_tests)

# Xenos texture layout / row flip (world textures, research/WORLD_STREAMING_TEXTURES.md): no game data.
add_executable(skate3_xenos_texture_tests xenos_texture_tests.cpp)
target_link_libraries(skate3_xenos_texture_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_xenos_texture_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME xenos_textures COMMAND skate3_xenos_texture_tests)

if(WIN32 AND EXISTS "${SKATE3_REPO_ROOT}/work/retail-ui/authored/source/screens/challenge/challenge_signup.apt")
  add_executable(skate3_mission_entry_ui_tests mission_entry_tests.cpp)
  target_link_libraries(skate3_mission_entry_ui_tests PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm) # pause_menu_host.hpp: XInput pads, startup_fe_sound.hpp waveOut
  target_compile_definitions(skate3_mission_entry_ui_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN) # pause_menu_host.hpp includes windows.h (viewer headers use std::min / std::max)
  add_test(NAME mission_entry_authored_ui COMMAND skate3_mission_entry_ui_tests)
endif()

# ==== challenge map panel ==== the location photo (retail db.big + big/fedynamic.big, found like the CAS: assets::find_cas_game_file)
# and TU3's text layout in the details panel.
if(WIN32 AND EXISTS "${SKATE3_REPO_ROOT}/work/retail-ui/authored/source/screens/map/challengemap.apt")
  add_executable(skate3_challenge_map_panel_tests challenge_map_panel_tests.cpp)
  target_link_libraries(skate3_challenge_map_panel_tests PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm) # pause_menu_host.hpp: XInput pads, startup_fe_sound.hpp waveOut
  target_compile_definitions(skate3_challenge_map_panel_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  add_test(NAME challenge_map_panel COMMAND skate3_challenge_map_panel_tests)
endif()

if(WIN32 AND TARGET skate3_missions AND EXISTS "${SKATE3_REPO_ROOT}/private/missions/University.s3mission")
  add_executable(skate3_mission_map_catalog_tests mission_map_catalog_tests.cpp)
  target_link_libraries(skate3_mission_map_catalog_tests PRIVATE skate3_missions skate3_assets skate3_debug_viewer)
  target_compile_definitions(skate3_mission_map_catalog_tests PRIVATE SKATE3_MISSION_BUNDLE="${SKATE3_REPO_ROOT}/private/missions/University.s3mission")
  add_test(NAME mission_map_catalog COMMAND skate3_mission_map_catalog_tests)
endif()

if(WIN32 AND EXISTS "${SKATE3_REPO_ROOT}/work/retail-ui/authored/source/screens/hud2/trickdisplay2.apt")
  add_executable(skate3_trick_display_ui_tests trick_display_tests.cpp)
  target_link_libraries(skate3_trick_display_ui_tests PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm) # pause_menu_host.hpp: XInput pads, startup_fe_sound.hpp waveOut
  target_compile_definitions(skate3_trick_display_ui_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN) # pause_menu_host.hpp includes windows.h (viewer headers use std::min / std::max)
  add_test(NAME trick_display_authored_ui COMMAND skate3_trick_display_ui_tests)
endif()

if(WIN32 AND EXISTS "${SKATE3_REPO_ROOT}/work/retail-ui/authored/source/screens/main/freeskate_options.apt")
  add_executable(skate3_freeskate_options_ui_tests freeskate_options_tests.cpp)
  target_link_libraries(skate3_freeskate_options_ui_tests PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm) # pause_menu_host.hpp: XInput pads, startup_fe_sound.hpp waveOut
  target_compile_definitions(skate3_freeskate_options_ui_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN) # pause_menu_host.hpp includes windows.h (viewer headers use std::min / std::max)
  add_test(NAME freeskate_options_authored_ui COMMAND skate3_freeskate_options_ui_tests)
endif()

if(WIN32 AND EXISTS "${SKATE3_REPO_ROOT}/work/retail-ui/authored/source/screens/bootflow/welcomescreen.apt")
  add_executable(skate3_welcome_setup_tests welcome_setup_tests.cpp)
  target_link_libraries(skate3_welcome_setup_tests PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm) # pause_menu_host.hpp: XInput pads, startup_fe_sound.hpp waveOut
  target_compile_definitions(skate3_welcome_setup_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN) # pause_menu_host.hpp includes windows.h (viewer headers use std::min / std::max)
  add_test(NAME welcome_setup_authored_ui COMMAND skate3_welcome_setup_tests)
endif()

add_executable(skate3_aems_iir2_tests aems_iir2_tests.cpp)
target_compile_features(skate3_aems_iir2_tests PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(skate3_aems_iir2_tests PRIVATE /fp:strict)
endif()
add_test(NAME aems_iir2_runtime COMMAND skate3_aems_iir2_tests)

add_executable(skate3_aems_voice_tests aems_voice_tests.cpp)
target_compile_features(skate3_aems_voice_tests PRIVATE cxx_std_20)
target_compile_definitions(skate3_aems_voice_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(skate3_aems_voice_tests PRIVATE skate3_assets winmm)
add_test(NAME aems_voice_runtime COMMAND skate3_aems_voice_tests)

# Explicit owned-data probe: arguments are audiofiles.big and decoded flip WAV directory.
add_executable(skate3_aems_bank_probe aems_bank_probe.cpp)
target_compile_features(skate3_aems_bank_probe PRIVATE cxx_std_20)
target_compile_definitions(skate3_aems_bank_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(skate3_aems_bank_probe PRIVATE skate3_assets winmm)

# Explicit owned-data probe for the Foley_Cloth trick-end class and PCM route.
add_executable(skate3_aems_cloth_bank_probe aems_cloth_bank_probe.cpp)
target_compile_features(skate3_aems_cloth_bank_probe PRIVATE cxx_std_20)
target_compile_definitions(skate3_aems_cloth_bank_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(skate3_aems_cloth_bank_probe PRIVATE skate3_assets winmm)

# Explicit owned-data probe for the full playercharacter_footstep AEMS class.
add_executable(skate3_aems_footstep_bank_probe aems_footstep_bank_probe.cpp)
target_compile_features(skate3_aems_footstep_bank_probe PRIVATE cxx_std_20)
target_compile_definitions(skate3_aems_footstep_bank_probe PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
target_link_libraries(skate3_aems_footstep_bank_probe PRIVATE skate3_assets winmm)

add_executable(skate3_world_ambience_tests world_ambience_tests.cpp)
target_compile_features(skate3_world_ambience_tests PRIVATE cxx_std_20)
if(MSVC)
  target_compile_options(skate3_world_ambience_tests PRIVATE /fp:strict)
endif()
add_test(NAME world_ambience_state COMMAND skate3_world_ambience_tests)

add_executable(skate3_audio_region_tests audio_region_tests.cpp)
target_compile_features(skate3_audio_region_tests PRIVATE cxx_std_20)
target_link_libraries(skate3_audio_region_tests PRIVATE skate3_assets)
add_test(NAME audio_region_lookup COMMAND skate3_audio_region_tests)

add_executable(skate3_ambience_pcm_tests ambience_pcm_tests.cpp)
target_compile_features(skate3_ambience_pcm_tests PRIVATE cxx_std_20)
target_link_libraries(skate3_ambience_pcm_tests PRIVATE skate3_assets)
add_test(NAME ambience_pcm_runtime COMMAND skate3_ambience_pcm_tests)

# HOST mod (local drop-in build): HUD colour picker check. Needs the game data, so it is run by hand with the drop-in
# sandbox as the working directory (not a ctest).
if(WIN32)
  add_executable(skate3_hud_colour_check hud_colour_check.cpp)
  target_link_libraries(skate3_hud_colour_check PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm)
  target_compile_definitions(skate3_hud_colour_check PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(skate3_hud_colour_check PRIVATE /bigobj) # one large test file: past the object format's 65,279 sections
endif()
if(WIN32)
  add_executable(skate3_hud_colour_dump hud_colour_dump.cpp)
  target_link_libraries(skate3_hud_colour_dump PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm)
  target_compile_definitions(skate3_hud_colour_dump PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  target_compile_options(skate3_hud_colour_dump PRIVATE /bigobj) # one large test file: past the object format's 65,279 sections
endif()
if(WIN32)
  # HOST mod: Video Settings' lighting / sky rows, the HDRI decoders (.hdr, .exr with PIZ) and the sky's light. Needs no game
  # data, window or GPU; from the drop-in sandbox it also prints reference numbers for the skies found there.
  add_executable(skate3_host_graphics_check host_graphics_check.cpp)
  target_link_libraries(skate3_host_graphics_check PRIVATE skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm)
  target_compile_definitions(skate3_host_graphics_check PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  add_test(NAME host_graphics_sky_files COMMAND skate3_host_graphics_check)
endif()
if(WIN32 AND SKATE3_BUILD_DECK_VIEWER) # skate3_modding is built with the deck viewer
  # HOST: the built-in Community Edition mods (modding/) against the real front end, with no window or GPU. It reads the front
  # end from the prepared game files (db.big, the mapped TU3 image), so it is a ctest only where those exist.
  add_executable(skate3_mods_check mods_check.cpp)
  target_link_libraries(skate3_mods_check PRIVATE skate3_modding skate3_assets skate3_debug_viewer skate3_replay_editor Xinput winmm)
  target_compile_definitions(skate3_mods_check PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  if(MSVC)
    target_compile_options(skate3_mods_check PRIVATE /bigobj) # one large test file: past the object format's 65,279 sections
  endif()
  if(SKATE3_HAVE_GAME_FILES)
    # Graphics Overhaul's shipped looks next to the exe (as the deck viewer's copy; the check loads one)
    add_custom_command(TARGET skate3_mods_check POST_BUILD
      COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_LIST_DIR}/../../modding/data/graphics-overhaul"
              "$<TARGET_FILE_DIR:skate3_mods_check>/mods/graphics-overhaul/looks")
    add_test(NAME mods_builtin COMMAND skate3_mods_check)
  endif()
endif()
# RenderWare Audio Core and the EA middleware on it: a C++ port of Wispp's skate2-audio (research/AUDIO_CORE_PORT.md).
# Each test runs its port-side checks without data; the retail-data checks take the game files as arguments.
foreach(rwac_test plugins1 plugins2 splicer nicotine aems global_effects sampledata)
  add_executable(skate3_rwac_${rwac_test}_tests ../../viewer/src/rwac/tests/${rwac_test}_tests.cpp)
  target_compile_features(skate3_rwac_${rwac_test}_tests PRIVATE cxx_std_20)
  target_include_directories(skate3_rwac_${rwac_test}_tests PRIVATE ../../viewer/src)
  target_compile_definitions(skate3_rwac_${rwac_test}_tests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
  if(MSVC)
    target_compile_options(skate3_rwac_${rwac_test}_tests PRIVATE /fp:strict /bigobj)
  endif()
  target_link_libraries(skate3_rwac_${rwac_test}_tests PRIVATE skate3_assets)
  add_test(NAME rwac_${rwac_test} COMMAND skate3_rwac_${rwac_test}_tests)
endforeach()
