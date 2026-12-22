# Visual asset loading (renderer-owned). No dependency on skate3_core or Vulkan.
add_library(skate3_assets STATIC
  src/scoring_vault.cpp
  src/apt.cpp
  src/apt_localization.cpp
  src/apt_renderer.cpp
  src/apt_script.cpp
  src/crossbar_menu.cpp
  src/bc6h.cpp
  src/challenge_map.cpp
  src/mission_entry.cpp
  src/loading_screen.cpp
  src/stats_backend.cpp
  src/bail_damage.cpp
  src/profile_progression.cpp
  src/challenge_db.cpp
  src/retail_frontend_files.cpp
  src/trick_display.cpp
  src/hud_central.cpp
  src/end_challenge.cpp
  src/reward_summary.cpp
  src/hud_timer.cpp
  src/hud_countdown.cpp
  src/hud_spotfound.cpp
  src/hud_leaderboard.cpp
  src/hud_skate.cpp
  src/hud_leaderboard_contest.cpp
  src/hud_abd.cpp
  src/hud_party.cpp
  src/hud_dpo.cpp
  src/welcome_setup.cpp
  src/freeskate_options.cpp
  src/phone_list.cpp
  src/retail_screen.cpp
  src/pause_submenus.cpp
  src/party_play_setup.cpp
  src/trick_analyzer.cpp
  src/cheat_codes.cpp
  src/create_skater.cpp
  src/cas_attrib.cpp
  src/cas_set.cpp
  src/trick_guide.cpp
  src/cas_db.cpp
  src/cas_sources.cpp
  src/cas_part_geometry.cpp
  src/cas_part_material.cpp
  src/local_cas_graphics.cpp
  src/custom_cosmetics.cpp
  src/full_character.cpp
  src/asset_export.cpp
  src/foreign_cosmetics.cpp
  src/face_hair.cpp
  src/griptape.cpp
  src/local_cas_video.cpp
  src/host_graphics.cpp
  src/hud_layout.cpp
  src/hud_style.cpp
  src/font_raster.cpp
  src/custom_fonts.cpp
  src/mod_icons.cpp
  src/exr_dwa.cpp
  src/exr_piz.cpp
  src/ropa.cpp
  src/cas_originals.cpp
  src/memcard_save.cpp
  src/stfs_package.cpp
  src/game_volume.cpp
  src/profile_save.cpp
  src/save_components.cpp
  src/save_cac.cpp
  src/skater_setups.cpp
  src/cfss_import.cpp
  src/save_cac_recipe.cpp
  src/save_indicator.cpp
  src/content_save.cpp
  src/save_hooks.cpp
  src/skater_photo.cpp
  src/native_unlock_save.cpp
  src/native_challenge_status_save.cpp
  src/native_profile_data_save.cpp
  src/native_profile_settings_save.cpp
  src/spawn_skater.cpp
  src/rx2_ui_textures.cpp
  src/ps3_buttons.cpp
  src/zlib_inflate.cpp
  src/bc_encode.cpp
  src/mesh_simplify.cpp
  src/skate_map.cpp
  src/custom_map.cpp
  src/unity_bundle.cpp
  src/unity_crunch.cpp
  src/skaterxl_map.cpp
  src/object_dropper.cpp
  src/park.cpp
  src/park_budget.cpp
  src/park_world_data.cpp
  src/park_validity.cpp
  src/park_models.cpp
  src/park_godhand.cpp
  src/park_snap.cpp
  src/jpeg.cpp
  src/skater_model.cpp
  src/big_archive.cpp
  src/skate2_data.cpp
  src/skate2_world.cpp
  src/skate2_grade.cpp
  src/skate1_data.cpp
  src/skate1_world.cpp
  src/skate1_challenges.cpp
  src/skate_it_world.cpp
  src/attrib_vlt.cpp
  src/xenos_shader.cpp
  src/game_data.cpp
  src/rx2_world.cpp
  src/xenos_texture.cpp
  src/world_texture_stream.cpp
  src/world_cull.cpp
  src/world_district.cpp
  src/world_list.cpp
  src/world_frames.cpp
  src/particles.cpp)
target_include_directories(skate3_assets PUBLIC include ../renderer/include)
# ==== button prompts ==== the PS3 release's button pictures (art/ps3_buttons/buttons.rps3, the stock file from the PS3
# game's fedynamic.big, unchanged) are built into the game as a C++ source, so a PlayStation pad shows them without a PS3
# copy of the game (user, 2026-11-28). ps3_buttons_file() behind built_in_ps3_buttons() (ps3_buttons.cpp).
set(SKATE3_PS3_BUTTONS_DIR "${CMAKE_CURRENT_LIST_DIR}/art/ps3_buttons")
set(SKATE3_PS3_BUTTONS_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/ps3_buttons_art.cpp")
add_custom_command(
  OUTPUT "${SKATE3_PS3_BUTTONS_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DDIR=${SKATE3_PS3_BUTTONS_DIR}" "-DGLOB=*.rps3" "-DOUTPUT=${SKATE3_PS3_BUTTONS_SOURCE}"
          -DNAMESPACE=skate3::assets -DFUNCTION=ps3_buttons_file -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  DEPENDS "${SKATE3_PS3_BUTTONS_DIR}/buttons.rps3" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  COMMENT "PS3 button pictures -> ps3_buttons_art.cpp"
  VERBATIM)
target_sources(skate3_assets PRIVATE "${SKATE3_PS3_BUTTONS_SOURCE}")
# ==== Game Settings > Mods > Other ==== the page's card (art/other_panel/other_panel.png, the user's own art, 2026-11-30) built into the
# game the same way (other_panel_file() in other_panel_art.hpp).
set(SKATE3_OTHER_PANEL_DIR "${CMAKE_CURRENT_LIST_DIR}/art/other_panel")
set(SKATE3_OTHER_PANEL_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/other_panel_art.cpp")
add_custom_command(
  OUTPUT "${SKATE3_OTHER_PANEL_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DDIR=${SKATE3_OTHER_PANEL_DIR}" "-DGLOB=*.png" "-DOUTPUT=${SKATE3_OTHER_PANEL_SOURCE}"
          -DNAMESPACE=skate3::assets -DFUNCTION=other_panel_file -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  DEPENDS "${SKATE3_OTHER_PANEL_DIR}/other_panel.png" "${SKATE3_OTHER_PANEL_DIR}/edit_skaters_card.png" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  COMMENT "Other page card -> other_panel_art.cpp"
  VERBATIM)
target_sources(skate3_assets PRIVATE "${SKATE3_OTHER_PANEL_SOURCE}")
# ==== cigarette smoke ==== the Community Edition's effect art (art/fx/*.png: the cigarette prop's smoke flipbook, Unity Labs' CC0
# CandleSmoke01; credits in art/fx/README.md), built into the game the same way (fx_art_file() in fx_art.hpp).
set(SKATE3_FX_ART_DIR "${CMAKE_CURRENT_LIST_DIR}/art/fx")
set(SKATE3_FX_ART_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/fx_art.cpp")
add_custom_command(
  OUTPUT "${SKATE3_FX_ART_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DDIR=${SKATE3_FX_ART_DIR}" "-DGLOB=*.png" "-DOUTPUT=${SKATE3_FX_ART_SOURCE}"
          -DNAMESPACE=skate3::assets -DFUNCTION=fx_art_file -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  DEPENDS "${SKATE3_FX_ART_DIR}/cigarette_smoke.png" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  COMMENT "Effect art -> fx_art.cpp"
  VERBATIM)
target_sources(skate3_assets PRIVATE "${SKATE3_FX_ART_SOURCE}")
# The worlds' art (art/world/*.png: the Community Edition billboard, wide and tall), built in the same way (world_art_file() in world_art.hpp).
set(SKATE3_WORLD_ART_DIR "${CMAKE_CURRENT_LIST_DIR}/art/world")
set(SKATE3_WORLD_ART_SOURCE "${CMAKE_CURRENT_BINARY_DIR}/generated/world_art.cpp")
add_custom_command(
  OUTPUT "${SKATE3_WORLD_ART_SOURCE}"
  COMMAND "${CMAKE_COMMAND}" "-DDIR=${SKATE3_WORLD_ART_DIR}" "-DGLOB=*.png" "-DOUTPUT=${SKATE3_WORLD_ART_SOURCE}"
          -DNAMESPACE=skate3::assets -DFUNCTION=world_art_file -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  DEPENDS "${SKATE3_WORLD_ART_DIR}/ce_billboard_wide.png" "${SKATE3_WORLD_ART_DIR}/ce_billboard_tall.png" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
  COMMENT "World art -> world_art.cpp"
  VERBATIM)
target_sources(skate3_assets PRIVATE "${SKATE3_WORLD_ART_SOURCE}")
# Unity's crunch transcoder (third_party/crunch, zlib licence): Skater XL maps' Crunched textures (src/unity_crunch.cpp only)
set_source_files_properties(src/unity_crunch.cpp PROPERTIES INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/../third_party/crunch")
# The Replay Editor's take (replay/take: keys, channels, the ICE camera): the trick guide reads the retail game's takes into it.
if(NOT TARGET skate3_replay_take)
  include("${CMAKE_CURRENT_LIST_DIR}/../replay/take/take.cmake")
endif()
target_link_libraries(skate3_assets PUBLIC skate3_replay_take)
if(WIN32)
  target_link_libraries(skate3_assets PRIVATE windowscodecs ole32 mfplat mfreadwrite mfuuid dwrite gdi32) # (dwrite: ==== Custom Font ==== font_raster.cpp; gdi32: ==== mods list ==== mod_icons.cpp)
endif()
target_compile_features(skate3_assets PUBLIC cxx_std_20)
if(MSVC)
  target_compile_options(skate3_assets PRIVATE /W4 /WX /permissive-)
else()
  target_compile_options(skate3_assets PRIVATE -Wall -Wextra -Wpedantic -Werror)
endif()

# ==== Skater XL maps ==== (research/SKATERXL_MAPS.md) reads Skater XL map bundles the way the game does and prints what it found.
add_executable(skate3_skaterxl_inspect tools/skaterxl_inspect.cpp)
target_link_libraries(skate3_skaterxl_inspect PRIVATE skate3_assets skate3_core) # skate3_core: --bake (the custom maps' collision bake)
if(MSVC)
  target_compile_options(skate3_skaterxl_inspect PRIVATE /W4 /WX /permissive-)
endif()

# Read-only inventory of materials/shaders/decals in a .skate package.
add_executable(skate3_skate_inspect tools/skate_inspect.cpp)
target_link_libraries(skate3_skate_inspect PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skate_inspect PRIVATE /W4 /WX /permissive-)
endif()

# Read-only inventory of the original shaders and material -> shader binding.
add_executable(skate3_shader_inspect tools/shader_inspect.cpp)
target_link_libraries(skate3_shader_inspect PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_shader_inspect PRIVATE /W4 /WX /permissive-)
endif()

# Read-only inventory of a district's world RX2s (cells, meshes, vertex declarations, material params).
add_executable(skate3_rx2_inspect tools/rx2_inspect.cpp)
target_link_libraries(skate3_rx2_inspect PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_rx2_inspect PRIVATE /W4 /WX /permissive-)
endif()

# Read-only check of a challenge asset group (content/missions.big) through the district loader (geometry, collision, rails).
add_executable(skate3_mission_hull_check tools/mission_hull_check.cpp)
target_link_libraries(skate3_mission_hull_check PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_mission_hull_check PRIVATE /W4 /WX /permissive-)
endif()

# Read-only inventory of extracted character-creator RX2 arenas.
add_executable(skate3_cas_inspect tools/cas_inspect.cpp)
# ==== saves ==== read-only: the saved skaters (part ids per slot) of profile folders
add_executable(skate3_cac_dump tools/cac_dump.cpp)
target_link_libraries(skate3_cac_dump PRIVATE skate3_assets)
target_link_libraries(skate3_cas_inspect PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_cas_inspect PRIVATE /W4 /WX /permissive-)
endif()

# Extract one named asset from an owned EA BIG archive for local development.
# ==== skater setups ==== a profile's skaters and the setups folder from the command line (research/SKATER_SETUPS.md)
add_executable(skate3_skater_setup_tool tools/skater_setup_tool.cpp)
target_link_libraries(skate3_skater_setup_tool PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skater_setup_tool PRIVATE /W4 /WX /permissive-)
endif()

add_executable(skate3_big_extract tools/big_extract.cpp)
target_link_libraries(skate3_big_extract PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_big_extract PRIVATE /W4 /WX /permissive-)
endif()

# Read-only search of decoded BIG entries for a string (research diagnostic).
add_executable(skate3_big_grep tools/big_grep.cpp)
target_link_libraries(skate3_big_grep PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_big_grep PRIVATE /W4 /WX /permissive-)
endif()

# Read-only investigation: list Skate 2 marquee.big entries and dump recipe file formats.
add_executable(skate3_skate2_marquee_dump tools/skate2_marquee_dump.cpp)
target_link_libraries(skate3_skate2_marquee_dump PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skate2_marquee_dump PRIVATE /W4 /WX /permissive-)
endif()

# Read-only investigation: list Skate 1 BIG archives and search for character/skater/recipe data.
add_executable(skate3_skate1_dump tools/skate1_dump.cpp)
target_link_libraries(skate3_skate1_dump PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skate1_dump PRIVATE /W4 /WX /permissive-)
endif()

# Read-only investigation: dump Skate 1 marquee.big entries and recipe formats.
add_executable(skate3_skate1_marquee tools/skate1_marquee.cpp)
target_link_libraries(skate3_skate1_marquee PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skate1_marquee PRIVATE /W4 /WX /permissive-)
endif()

add_executable(skate3_attrib_class_layout tools/attrib_class_layout.cpp)
target_link_libraries(skate3_attrib_class_layout PRIVATE skate3_assets)

add_executable(skate3_rx2_texture_dump tools/rx2_texture_dump.cpp)
target_link_libraries(skate3_rx2_texture_dump PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_rx2_texture_dump PRIVATE /W4 /WX /permissive-)
endif()

# Original world textures (Pres + Tex streams): Xenos layout / mip checks, optionally against a converted .skate.
add_executable(skate3_xenos_textures tools/xenos_textures.cpp)
target_link_libraries(skate3_xenos_textures PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_xenos_textures PRIVATE /W4 /WX /permissive-)
endif()

# Converted district package vs the retail world stream (the native district loader's verifier).
add_executable(skate3_district_check tools/district_check.cpp)
target_link_libraries(skate3_district_check PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_district_check PRIVATE /W4 /WX /permissive-)
endif()

# HOST mod (custom skies): a sky file decoded by the game's reader, averaged to a small grid (to check the reader against another
# program's decode of the same file).
add_executable(skate3_sky_dump tools/sky_dump.cpp)
target_link_libraries(skate3_sky_dump PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_sky_dump PRIVATE /W4 /WX /permissive-)
endif()

add_executable(skate3_world_frames tools/world_frames.cpp)
target_link_libraries(skate3_world_frames PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_world_frames PRIVATE /W4 /WX /permissive-)
endif()

# ==== Create-A-Skater ==== parts read from createacharacter.big (cas_parts.hpp): geometry / morphs and materials / banks,
# checked against the old Python pipeline's outputs when the owned game data and those outputs are present.
set(_cas_game_data "${SKATE3_GAME_DATA_DIR}") # skate 3 files/prepared/game/data (cmake/Skate3GameFiles.cmake)
foreach(cas_test cas_geometry_tests cas_material_tests)
  add_executable(skate3_${cas_test} tests/${cas_test}.cpp)
  target_link_libraries(skate3_${cas_test} PRIVATE skate3_assets)
  if(MSVC)
    target_compile_options(skate3_${cas_test} PRIVATE /W4 /WX /permissive-)
  endif()
  if(_cas_game_data)
    add_test(NAME ${cas_test} COMMAND skate3_${cas_test} "${_cas_game_data}" "${CMAKE_SOURCE_DIR}")
  endif()
endforeach()
# ==== cloth / hair ==== TU3 ROPA (skate3/assets/ropa.hpp): every retail r2b, the db.big tuning, the CAS / marquee cloth parts and a
# simulated shirt; the synthetic checks run without game data.
add_executable(skate3_ropa_tests tests/ropa_tests.cpp)
target_link_libraries(skate3_ropa_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_ropa_tests PRIVATE /W4 /WX /permissive-)
endif()
if(_cas_game_data)
  add_test(NAME ropa_tests COMMAND skate3_ropa_tests "${_cas_game_data}")
else()
  add_test(NAME ropa_tests COMMAND skate3_ropa_tests)
endif()
# ==== Create-A-Skater ==== the screen's attribute collections (db.big) and the character-creator set (miscload.big) read at run time,
# compared with the converted files they replace (private/menu/cas/attrib.txt, private/cas/CreateSkater.skate) when present.
add_executable(skate3_cas_retail_tests tests/cas_retail_tests.cpp)
target_link_libraries(skate3_cas_retail_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_cas_retail_tests PRIVATE /W4 /WX /permissive-)
endif()
if(_cas_game_data)
  add_test(NAME cas_retail_tests COMMAND skate3_cas_retail_tests "${_cas_game_data}" "${CMAKE_SOURCE_DIR}")
endif()
# ==== trick guide ==== the stage, the ViewScene camera tracks and the clip entries from the user's game data (research/TRICK_GUIDE.md)
add_executable(skate3_trick_guide_tests tests/trick_guide_tests.cpp)
target_link_libraries(skate3_trick_guide_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_trick_guide_tests PRIVATE /W4 /WX /permissive-)
endif()
if(_cas_game_data)
  add_test(NAME trick_guide_tests COMMAND skate3_trick_guide_tests "${_cas_game_data}")
endif()
# ==== Create-A-Skater / DLC ==== the DLC packs' part data (cas_sources.hpp) and the code-gated unlock policy; the packs as Xenia
# installs them (SKATE3_DLC_DIR, else the user's Xenia extraction beside the workspace)
set(SKATE3_DLC_DIR "" CACHE PATH "Folder of the Skate 3 DLC packs' .big files (Xenia content layout) for the CAS DLC test")
set(_cas_dlc_dir "${SKATE3_DLC_DIR}") # skate 3 files/prepared/dlc (cmake/Skate3GameFiles.cmake)
add_executable(skate3_cas_dlc_tests tests/cas_dlc_tests.cpp)
target_link_libraries(skate3_cas_dlc_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_cas_dlc_tests PRIVATE /W4 /WX /permissive-)
endif()
if(_cas_game_data AND _cas_dlc_dir)
  add_test(NAME cas_dlc_tests COMMAND skate3_cas_dlc_tests "${_cas_game_data}" "${_cas_dlc_dir}" "${CMAKE_SOURCE_DIR}")
endif()

# ==== Custom Cosmetics ==== (custom_cosmetics.hpp, docs/MODDING.md) the modder's tool (aliases, model list, paint-over templates,
# pack check) and the check: info.json parsing always; with the game data every alias resolves and test packs become Edit Skater
# parts whose texture and thumbnail load (written to a temporary folder, removed after).
add_executable(skate3_cosmetics_tool tools/cosmetics_tool.cpp)
target_link_libraries(skate3_cosmetics_tool PRIVATE skate3_assets)
add_executable(skate3_custom_cosmetics_tests tests/custom_cosmetics_tests.cpp)
target_link_libraries(skate3_custom_cosmetics_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_cosmetics_tool PRIVATE /W4 /WX /permissive-)
  target_compile_options(skate3_custom_cosmetics_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME custom_cosmetics COMMAND skate3_custom_cosmetics_tests "${_cas_game_data}" "${_cas_dlc_dir}")
# ==== full characters ==== (full_character.hpp) ids, the pack entry, the build, the retarget and the bundle chunk, on synthetic data
add_executable(skate3_full_character_tests tests/full_character_tests.cpp)
target_link_libraries(skate3_full_character_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_full_character_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME full_character COMMAND skate3_full_character_tests)

# ==== foreign cosmetics ==== (foreign_cosmetics.hpp) Skate 2's / Skate 1's Edit Skater items: the filter's source set, the merge and the
# part rows on synthetic databases always; with the game data and the player's Skate 2 / Skate 1 (SKATE2_DATA / SKATE1_DATA, found
# as the worlds find them) every part file and texture is checked in their archives and a sample is decoded.
add_executable(skate3_foreign_cosmetics_tests tests/foreign_cosmetics_tests.cpp)
target_link_libraries(skate3_foreign_cosmetics_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_foreign_cosmetics_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME foreign_cosmetics COMMAND skate3_foreign_cosmetics_tests "${_cas_game_data}")

# ==== Custom Font ==== font files drawn into atlases (font_raster.hpp): Windows' own Arial as .ttf and wrapped as a .woff, a .ttc,
# a file that is not a font, the extensions taken
add_executable(skate3_font_raster_tests tests/font_raster_tests.cpp)
target_link_libraries(skate3_font_raster_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_font_raster_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME font_raster COMMAND skate3_font_raster_tests)
set_tests_properties(font_raster PROPERTIES PASS_REGULAR_EXPRESSION "ALL PASSED" FAIL_REGULAR_EXPRESSION "FAIL ")

# ==== griptape ==== the grip's colour and picture (griptape.hpp); the deck's own checks with the game data
add_executable(skate3_griptape_tests tests/griptape_tests.cpp)
target_link_libraries(skate3_griptape_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_griptape_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME griptape COMMAND skate3_griptape_tests "${_cas_game_data}")

# ==== skater photo ==== TU3's Edit Skaters card photo (skater_photo.hpp, research/CAS_SKATER_PHOTO.md): crop / resize / TeamData
# slot / camera checks always; the skater_photo records from the user's db.big and the backgrounds from fedynamic.big when present.
add_executable(skate3_skater_photo_tests tests/skater_photo_tests.cpp)
target_link_libraries(skate3_skater_photo_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skater_photo_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME skater_photo_tests COMMAND skate3_skater_photo_tests "${_cas_game_data}")

# ==== trick analyzer ==== Learn > On Screen Help > Trick Analyzer (trick_analyzer.hpp, research/TRICK_ANALYZER.md): the trail
# sampler, quad list and match slots always; the trail colour from the user's db.big when present.
add_executable(skate3_trick_analyzer_tests tests/trick_analyzer_tests.cpp)
target_link_libraries(skate3_trick_analyzer_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_trick_analyzer_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME trick_analyzer_tests COMMAND skate3_trick_analyzer_tests "${_cas_game_data}")

# ==== loading tips ==== the loading screen's one-module-per-load choice (TU3 sub_82608598) always; the Coach Frank / hint texts
# from the user's db.big when present (research/BUGFIX_NOV20.md section 8).
add_executable(skate3_loading_tips_tests tests/loading_tips_tests.cpp)
target_link_libraries(skate3_loading_tips_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_loading_tips_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME loading_tips_tests COMMAND skate3_loading_tips_tests "${_cas_game_data}")

# ==== Skater XL maps ==== the Unity bundle reader's block codecs (LZ4, LZMA). No game data or map needed.
add_executable(skate3_unity_bundle_tests tests/unity_bundle_tests.cpp)
target_link_libraries(skate3_unity_bundle_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_unity_bundle_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME unity_bundle_tests COMMAND skate3_unity_bundle_tests)

# ==== custom maps ==== how a custom map's materials reach the renderer (transparency: glass with an image, unseen helpers). No game
# data needed.
add_executable(skate3_custom_map_material_tests tests/custom_map_material_tests.cpp)
target_link_libraries(skate3_custom_map_material_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_custom_map_material_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME custom_map_material_tests COMMAND skate3_custom_map_material_tests)

# ==== saves ==== SKATER.P round trips over the user's real saves (skipped when the folders are absent).
add_executable(skate3_memcard_save_tests tests/memcard_save_tests.cpp)
target_link_libraries(skate3_memcard_save_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_memcard_save_tests PRIVATE /W4 /WX /permissive-)
endif()
# Your own save files to check against (Xbox / PS3 memory-card saves): local/saves (git-ignored, research/DEV_SETUP.md).
set(_save_samples "${CMAKE_SOURCE_DIR}/local/saves")
set(_save_sample_args)
foreach(_dir IN LISTS _save_samples)
  if(EXISTS "${_dir}")
    get_filename_component(_abs "${_dir}" ABSOLUTE)
    list(APPEND _save_sample_args "${_abs}")
  endif()
endforeach()
# the recipe rebuild check: the cumulative DLC cas_db (every part the samples use) when present, else the base game's
set(_cas_db_dlc "${CMAKE_SOURCE_DIR}/local/saves/cas_db_xfd1ca62f_015.xml") # optional: the DLC recipe database, exported by hand
set(_cas_db_base "${CMAKE_SOURCE_DIR}/private/customisation/source/data/content/recipe/createacharacter/cas_db_xfd1ca62f_000.xml")
if(EXISTS "${_cas_db_dlc}")
  get_filename_component(_cas_db "${_cas_db_dlc}" ABSOLUTE)
  list(PREPEND _save_sample_args --cas-db "${_cas_db}")
elseif(EXISTS "${_cas_db_base}")
  list(PREPEND _save_sample_args --cas-db "${_cas_db_base}")
endif()
if(EXISTS "${CMAKE_SOURCE_DIR}/private/menu/cas/parts.txt")
  list(PREPEND _save_sample_args --cas "${CMAKE_SOURCE_DIR}/private/menu/cas") # the Record mapping check (tools/cas/cas_export.py)
endif()
if(_cas_game_data AND EXISTS "${_cas_game_data}/big/db.big")
  list(PREPEND _save_sample_args --db-big "${_cas_game_data}/big/db.big") # the CasSession check's Attrib collections (cas_attrib.cpp)
endif()
if(_save_sample_args)
  add_test(NAME memcard_save_tests COMMAND skate3_memcard_save_tests ${_save_sample_args})
endif()

# ==== iso playtest ==== disc images and STFS packages read in place through skate3::io (game_volume.hpp): synthetic images
# always; with your own files (SETUP.cmd) the ISO and DLC packages are checked against SETUP's extraction of them.
add_executable(skate3_game_volume_tests tests/game_volume_tests.cpp)
target_link_libraries(skate3_game_volume_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_game_volume_tests PRIVATE /W4 /WX /permissive-)
endif()
set(_game_volume_args)
if(SKATE3_HAVE_GAME_FILES)
  file(GLOB _game_volume_iso LIST_DIRECTORIES false "${SKATE3_FILES}/ISO/*.iso")
  list(LENGTH _game_volume_iso _game_volume_iso_count)
  if(_game_volume_iso_count EQUAL 1)
    set(_game_volume_args "${_game_volume_iso}" "${SKATE3_PREPARED}/game" "${SKATE3_FILES}/DLC" "${SKATE3_PREPARED}/dlc")
  endif()
endif()
add_test(NAME game_volume COMMAND skate3_game_volume_tests ${_game_volume_args})

# ==== cheat codes ==== the TU3 cheat table 0x83025F00 / compare 0x82656080 / handler 0x82656198 (cheat_codes.hpp); no data needed.
add_executable(skate3_cheat_codes_tests tests/cheat_codes_tests.cpp)
target_link_libraries(skate3_cheat_codes_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_cheat_codes_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME cheat_codes_tests COMMAND skate3_cheat_codes_tests)

# ==== skater setups ==== saved looks of the player's skater (skater_setups.hpp): files made in the test, no data needed.
add_executable(skate3_skater_setups_tests tests/skater_setups_tests.cpp)
target_link_libraries(skate3_skater_setups_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_skater_setups_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME skater_setups_tests COMMAND skate3_skater_setups_tests)

# ==== button prompts ==== the PS3 texture arena reader (ps3_buttons.hpp) on arenas made in the test: no data needed. With
# SKATE3_PS3_FILES set (the folder of a PS3 copy of the game) it also reads that copy's 66 controller glyphs.
add_executable(skate3_ps3_buttons_tests tests/ps3_buttons_tests.cpp)
target_link_libraries(skate3_ps3_buttons_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_ps3_buttons_tests PRIVATE /W4 /WX /permissive-)
endif()
if(DEFINED ENV{SKATE3_PS3_FILES} AND EXISTS "$ENV{SKATE3_PS3_FILES}")
  add_test(NAME ps3_buttons_tests COMMAND skate3_ps3_buttons_tests "$ENV{SKATE3_PS3_FILES}")
else()
  add_test(NAME ps3_buttons_tests COMMAND skate3_ps3_buttons_tests)
endif()

# ==== text entry ==== the editor behind every typed entry (text_edit.hpp: caret, selection, clipboard); no data needed.
add_executable(skate3_text_edit_tests tests/text_edit_tests.cpp)
target_link_libraries(skate3_text_edit_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_text_edit_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME text_edit_tests COMMAND skate3_text_edit_tests)

# ==== saves ==== the baseline JPEG codec (jpeg.hpp): synthetic round trips always; then the save samples' thumbnails and park
# screenshots (the same folder list; it skips the --cas-db / --cas options and the real-save part when no folder is present).
add_executable(skate3_jpeg_tests tests/jpeg_tests.cpp)
target_link_libraries(skate3_jpeg_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_jpeg_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME jpeg_tests COMMAND skate3_jpeg_tests ${_save_sample_args})

# ==== skate.Park editor ==== the GodHand (park_godhand.hpp, TU3 0x8288BAF0): behaviour tests always; the tuning load from the
# user's db.big (SKATE3_GAME_DATA_DIR, else the data folder beside the workspace) when present.
add_executable(skate3_park_godhand_tests tests/park_godhand_tests.cpp)
target_link_libraries(skate3_park_godhand_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_godhand_tests PRIVATE /W4 /WX /permissive-)
endif()
set(_godhand_db "")
if(_cas_game_data AND EXISTS "${_cas_game_data}/big/db.big")
  set(_godhand_db "${_cas_game_data}/big/db.big")
endif()
add_test(NAME park_godhand_tests COMMAND skate3_park_godhand_tests ${_godhand_db})

# ==== skate.Park editor ==== Duplicate: LB (UI action 29) + A clones in FE states 53 and 55 (no game data)
add_executable(skate3_park_editor_input_tests tests/park_editor_input_tests.cpp)
target_link_libraries(skate3_park_editor_input_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_editor_input_tests PRIVATE /W4 /WX /permissive-)
endif()
add_test(NAME park_editor_input_tests COMMAND skate3_park_editor_input_tests)

# ==== skate.Park editor ==== snapping (park_snap.hpp, TU3 SnappingBatch 0x8286F2E0): synthetic matcher tests always; the pieces'
# snap points from content/parkassets.big (SKATE3_GAME_DATA_DIR, else the data folder beside the workspace) when present.
add_executable(skate3_park_snap_tests tests/park_snap_tests.cpp)
target_link_libraries(skate3_park_snap_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_snap_tests PRIVATE /W4 /WX /permissive-)
endif()
set(_park_snap_data "")
if(_cas_game_data AND EXISTS "${_cas_game_data}/content/parkassets.big")
  set(_park_snap_data "${_cas_game_data}")
endif()
add_test(NAME park_snap_tests COMMAND skate3_park_snap_tests ${_park_snap_data})

# ==== skate.Park ==== park piece / object models read straight from the game data (park_models.hpp), compared with the converted
# maps they replace (private/parks/objects, tools/park/convert_park_objects.py) when both are present; the DLC packs as for
# cas_dlc_tests (else assets::find_dlc_bigs()).
add_executable(skate3_park_models_tests tests/park_models_tests.cpp)
target_link_libraries(skate3_park_models_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_models_tests PRIVATE /W4 /WX /permissive-)
endif()
if(_cas_game_data AND EXISTS "${_cas_game_data}/content/parkassets.big" AND EXISTS "${CMAKE_SOURCE_DIR}/private/parks/objects/index.txt")
  set(_park_models_args "${_cas_game_data}" "${CMAKE_SOURCE_DIR}/private/parks/objects")
  if(_cas_dlc_dir)
    list(APPEND _park_models_args "${_cas_dlc_dir}")
  endif()
  add_test(NAME park_models_tests COMMAND skate3_park_models_tests ${_park_models_args})
endif()

# ==== skate.Park editor ==== placement validity (park_validity.hpp, TU3 provider tests 0x8287CF00 / 0x82883180 / 0x82879838):
# synthetic geometry always; real pieces from parkassets.big (decoded with skate3_core's decode_rwcmset) when the data is present.
if(TARGET skate3_core)
  add_executable(skate3_park_validity_tests tests/park_validity_tests.cpp)
  target_link_libraries(skate3_park_validity_tests PRIVATE skate3_assets skate3_core)
  if(MSVC)
    target_compile_options(skate3_park_validity_tests PRIVATE /W4 /WX /permissive-)
  endif()
  set(_park_validity_data "")
  if(_cas_game_data AND EXISTS "${_cas_game_data}/content/parkassets.big")
    set(_park_validity_data "${_cas_game_data}")
  endif()
  add_test(NAME park_validity_tests COMMAND skate3_park_validity_tests ${_park_validity_data})
endif()

# ==== skate.Park editor ==== park volumes + Save Park screenshot viewports read from the game data at run time (park_world_data.hpp,
# TU3 0x825C79E0 / 0x82885B30 / 0x82516598): synthetic hash / XML / camera-choice tests always; the four base parks from db.big +
# content/missions.big (SKATE3_GAME_DATA_DIR, else the data folder beside the workspace) and the DLC parks (the packs as for
# cas_dlc_tests, else assets::find_dlc_bigs()) when present, cross-checked with private/mission-data when that export exists.
add_executable(skate3_park_world_data_tests tests/park_world_data_tests.cpp)
target_link_libraries(skate3_park_world_data_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_world_data_tests PRIVATE /W4 /WX /permissive-)
endif()
set(_park_world_data "-")
if(_cas_game_data AND EXISTS "${_cas_game_data}/content/missions.big")
  set(_park_world_data "${_cas_game_data}")
endif()
set(_park_world_args "${_park_world_data}" "${CMAKE_SOURCE_DIR}")
if(_cas_dlc_dir)
  list(APPEND _park_world_args "${_cas_dlc_dir}")
endif()
add_test(NAME park_world_data_tests COMMAND skate3_park_world_data_tests ${_park_world_args})

# ==== skate.Park editor ==== the Feng Shui budget (park_budget.hpp, TU3 0x8288F1B8 / 0x8288EF58): synthetic word / bar / CanPlace
# tests always; the recipe .toc cost tables and recipe asset lists from content/parkassets.big + the DLC packs and the per-world
# memory limits from db.big (+ the packs' vaults) when the game data is present (SKATE3_GAME_DATA_DIR, else the data folder beside
# the workspace; the packs as for cas_dlc_tests, else assets::find_dlc_bigs()).
add_executable(skate3_park_budget_tests tests/park_budget_tests.cpp)
target_link_libraries(skate3_park_budget_tests PRIVATE skate3_assets)
if(MSVC)
  target_compile_options(skate3_park_budget_tests PRIVATE /W4 /WX /permissive-)
endif()
set(_park_budget_data "-")
if(_cas_game_data AND EXISTS "${_cas_game_data}/content/parkassets.big")
  set(_park_budget_data "${_cas_game_data}")
endif()
set(_park_budget_args "${_park_budget_data}")
if(_cas_dlc_dir)
  list(APPEND _park_budget_args "${_cas_dlc_dir}")
endif()
add_test(NAME park_budget_tests COMMAND skate3_park_budget_tests ${_park_budget_args})
