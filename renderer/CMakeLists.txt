# Renderer-owned targets. Dependencies and flags stay scoped to these targets;
# skate3_core's strict floating-point/warning options are inherited unchanged.
find_package(Vulkan 1.3 REQUIRED COMPONENTS glslc)

# CPU-side scene preparation: camera, collision vertex packing, gizmos, PNG.
# No GPU/Vulkan dependency so it can be unit tested headless.
add_library(skate3_render_scene STATIC
  src/camera.cpp
  src/collision_mesh.cpp
  src/gizmos.cpp
  src/png_writer.cpp
  src/render_resolution.cpp
  src/visual_map.cpp
  src/debug_draw.cpp
  src/snapshot.cpp
  src/shadows.cpp
  src/visibility.cpp
  src/host_glow_paint.cpp)
target_include_directories(skate3_render_scene PUBLIC include)
target_link_libraries(skate3_render_scene PUBLIC skate3_core skate3_assets)

set(SKATE3_SHADER_SOURCES
  shaders/collision.vert shaders/collision.frag
  shaders/lines.vert shaders/lines.frag
  shaders/map.vert shaders/depth_only.frag
  shaders/shadow_caster.vert shaders/shadow_quad.vert shaders/shadow_alias.frag shaders/shadow_post.frag
  shaders/ui.vert shaders/ui.frag
  shaders/ribbon.vert shaders/ribbon.frag shaders/ribbon_spline.frag shaders/ribbon_mark.frag shaders/ribbon_spline.vert shaders/particle.frag
  shaders/ribbon_tube.vert shaders/ribbon_tube.frag shaders/neon_path.vert
  shaders/font_label.vert shaders/font_label.frag
  shaders/blur.vert shaders/blur.frag shaders/bloom.frag shaders/paint_emission.frag shaders/present.frag
  shaders/park_mask.frag shaders/park_edge.frag shaders/blur_masked.frag shaders/fisheye.frag shaders/replay_fx.frag
  shaders/park_postfx.frag shaders/park_char_mark.frag shaders/ambient_occlusion.frag shaders/depth_of_field.frag shaders/sun_rays.frag shaders/god_rays.frag shaders/lamp_rays.frag shaders/lamp_volume.frag shaders/lamp_volume.vert shaders/map_depth.frag
  shaders/shadow_caster_alpha.vert shaders/shadow_caster_alpha.frag
  shaders/hom_bones.vert shaders/hom_bones.frag)
set(SKATE3_SHADER_OUT "${CMAKE_CURRENT_BINARY_DIR}/shaders")
set(SKATE3_PAINT_GLSL "${CMAKE_CURRENT_SOURCE_DIR}/shaders/paint_glow.glsl")
# the frame block and the lamps' light, shared by map.frag and lamp_volume.frag (==== lamp volume ====)
set(SKATE3_FRAME_GLSL "${CMAKE_CURRENT_SOURCE_DIR}/shaders/frame_block.glsl" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/host_lamp_reach.glsl")
set(SKATE3_SHADER_HEADERS)
# Native shader equations (game-derived GLSL that map.frag / shadow_post.frag include; never committed).
# World, shadow and character: the build makes them from your own shaders_final.big (tools/setup/generate_native_shaders.py,
# research/DEV_SETUP.md), so they follow every change to the generators. Without game files an old hand-made copy in the
# ignored src/generated is used when present.
set(_skate3_legacy_generated "${CMAKE_CURRENT_SOURCE_DIR}/../src/generated")
set(SKATE3_NATIVE_CHARACTER_INC "${_skate3_legacy_generated}/character_native.glsl")
if(SKATE3_HAVE_GAME_FILES AND SKATE3_PYTHON)
  set(SKATE3_NATIVE_SHADER_DIR "${SKATE3_GENERATED_DIR}")
  set(SKATE3_NATIVE_WORLD_INC "${SKATE3_NATIVE_SHADER_DIR}/world_native.glsl")
  set(SKATE3_NATIVE_SHADOW_INC "${SKATE3_NATIVE_SHADER_DIR}/shadow_native.glsl")
  set(SKATE3_NATIVE_CHARACTER_INC "${SKATE3_NATIVE_SHADER_DIR}/character_native.glsl")
  set(_skate3_native_tools "${CMAKE_CURRENT_SOURCE_DIR}/../tools")
  # ==== skate 2 programs ==== (research/SHADER_LEAN.md 10) Skate 2's own world programs from its big/render.big, when given
  # (default: the extracted "skate 2 data" folder beside "skate 3 cpp"); none: San Vanelona keeps map.frag's stand-in paths.
  get_filename_component(_skate3_files_parent "${SKATE3_FILES}" DIRECTORY)
  get_filename_component(_skate3_native_build "${_skate3_files_parent}" DIRECTORY)
  set(_skate2_render_default "${_skate3_native_build}/skate 2 data/data/big/render.big")
  if(NOT EXISTS "${_skate2_render_default}")
    set(_skate2_render_default "")
  endif()
  set(SKATE2_RENDER_BIG "${_skate2_render_default}" CACHE FILEPATH "Skate 2's data/big/render.big (its world shader programs); empty: none")
  set(_skate2_render_depends)
  if(SKATE2_RENDER_BIG AND EXISTS "${SKATE2_RENDER_BIG}")
    set(_skate2_render_depends "${SKATE2_RENDER_BIG}")
    set(SKATE3_HAVE_SKATE2_PROGRAMS ON)
  else()
    set(SKATE3_HAVE_SKATE2_PROGRAMS OFF)
  endif()
  # ==== skate 1 programs ==== (research/SHADER_LEAN.md 19) the same for Skate 1's big/render.big (default: "skate 1 data" beside
  # "skate 2 data", a copy of the disc's file); none: San Van keeps map.frag's stand-in paths.
  set(_skate1_render_default "${_skate3_native_build}/skate 1 data/data/big/render.big")
  if(NOT EXISTS "${_skate1_render_default}")
    set(_skate1_render_default "")
  endif()
  set(SKATE1_RENDER_BIG "${_skate1_render_default}" CACHE FILEPATH "Skate 1's data/big/render.big (its world shader programs); empty: none")
  set(_skate1_render_depends)
  if(SKATE1_RENDER_BIG AND EXISTS "${SKATE1_RENDER_BIG}")
    set(_skate1_render_depends "${SKATE1_RENDER_BIG}")
    set(SKATE3_HAVE_SKATE1_PROGRAMS ON)
  else()
    set(SKATE3_HAVE_SKATE1_PROGRAMS OFF)
  endif()
  add_custom_command(
    OUTPUT "${SKATE3_NATIVE_WORLD_INC}" "${SKATE3_NATIVE_SHADER_DIR}/world_native.json"
           "${SKATE3_NATIVE_SHADOW_INC}" "${SKATE3_NATIVE_SHADER_DIR}/shadow_native.json" "${SKATE3_NATIVE_CHARACTER_INC}"
    COMMAND "${SKATE3_PYTHON}" -B "${_skate3_native_tools}/setup/generate_native_shaders.py"
            "${SKATE3_RETAIL_DATA_DIR}" $<TARGET_FILE:skate3_xenos_translate> "${SKATE3_NATIVE_SHADER_DIR}" "${_skate2_render_depends}"
            "${_skate1_render_depends}"
    DEPENDS skate3_xenos_translate "${SKATE3_RETAIL_DATA_DIR}/big/shaders_final.big" ${_skate2_render_depends} ${_skate1_render_depends}
            "${_skate3_native_tools}/setup/generate_native_shaders.py" "${_skate3_native_tools}/shader_math.py" "${_skate3_native_tools}/shader_fold.py"
            "${_skate3_native_tools}/generate_world_shader.py" "${_skate3_native_tools}/generate_shadow_shader.py"
            "${_skate3_native_tools}/../viewer/src/skate1_programs.inc"
            "${_skate3_native_tools}/generate_character_shader.py"
    COMMENT "Making the native world, shadow and character shader equations from your shaders_final.big"
    VERBATIM)
  set(_skate3_native_world ON)
  set(_skate3_native_shadow ON)
  set(_skate3_native_character_from_game ON)
else()
  set(_skate3_native_character_from_game OFF)
  set(SKATE3_NATIVE_SHADER_DIR "${_skate3_legacy_generated}")
  set(SKATE3_NATIVE_WORLD_INC "${SKATE3_NATIVE_SHADER_DIR}/world_native.glsl")
  set(SKATE3_NATIVE_SHADOW_INC "${SKATE3_NATIVE_SHADER_DIR}/shadow_native.glsl")
  set(_skate3_native_world OFF)
  set(_skate3_native_shadow OFF)
  if(EXISTS "${SKATE3_NATIVE_WORLD_INC}")
    set(_skate3_native_world ON)
  endif()
  if(EXISTS "${SKATE3_NATIVE_SHADOW_INC}")
    set(_skate3_native_shadow ON)
  endif()
  if(_skate3_native_world OR _skate3_native_shadow)
    message(WARNING "Using hand-made native world / shadow shaders from src/generated (nothing keeps them current). "
                    "Run SETUP.cmd so the build makes them from your own game files.")
  else()
    message(STATUS "Native world / shadow equations unavailable (no game files): run SETUP.cmd")
  endif()
endif()
set(_skate3_native_character ${_skate3_native_character_from_game}) # made by the build step above
if(NOT _skate3_native_character AND EXISTS "${SKATE3_NATIVE_CHARACTER_INC}")
  set(_skate3_native_character ON)
elseif(NOT _skate3_native_character)
  message(STATUS "Native character equations unavailable: no game files and no src/generated/character_native.glsl (run SETUP.cmd)")
endif()
set(SKATE3_NATIVE_CHARACTER_FLAGS)
set(SKATE3_NATIVE_CHARACTER_DEPENDENCY)
if(_skate3_native_character)
  list(APPEND SKATE3_NATIVE_CHARACTER_FLAGS -DSKATE3_NATIVE_CHARACTER=1)
  list(APPEND SKATE3_NATIVE_CHARACTER_DEPENDENCY "${SKATE3_NATIVE_CHARACTER_INC}")
endif()
if(_skate3_native_shadow)
  list(APPEND SKATE3_NATIVE_CHARACTER_FLAGS -DSKATE3_NATIVE_SHADOW=1)
  list(APPEND SKATE3_NATIVE_CHARACTER_DEPENDENCY "${SKATE3_NATIVE_SHADOW_INC}")
endif()
if(_skate3_native_world)
  list(APPEND SKATE3_NATIVE_CHARACTER_FLAGS -DSKATE3_NATIVE_WORLD=1)
  list(APPEND SKATE3_NATIVE_CHARACTER_DEPENDENCY "${SKATE3_NATIVE_WORLD_INC}")
endif()
# The build's own generated folder first, so a stale src/generated copy of a generated file is never picked up.
set(SKATE3_NATIVE_INCLUDE_FLAGS -I "${SKATE3_NATIVE_SHADER_DIR}" -I "${_skate3_legacy_generated}")
list(APPEND SKATE3_NATIVE_CHARACTER_FLAGS ${SKATE3_NATIVE_INCLUDE_FLAGS})
# ==== sealed shaders ==== (src/sealed_shaders.hpp, research/SHADER_LEAN.md 8) the modules that hold translated game programs are
# compiled to binary SPIR-V and sealed below with the key of your shaders_final.big: the exe never carries them as they are. Only
# where the build makes the programs from the game files (the order is sealed::Module's).
set(_skate3_sealed_names)
if(_skate3_native_character_from_game)
  set(_skate3_sealed_names map_world.frag map_worldplain.frag map_character.frag map_characterplain.frag shadow_post.frag)
endif()
foreach(shader IN LISTS SKATE3_SHADER_SOURCES)
  get_filename_component(name "${shader}" NAME)
  set(out "${SKATE3_SHADER_OUT}/${name}.spv.inc")
  set(_shader_format -mfmt=c)
  if(name IN_LIST _skate3_sealed_names)
    set(out "${SKATE3_SHADER_OUT}/${name}.spv")
    set(_shader_format)
  endif()
  set(_shader_dependencies ${SKATE3_NATIVE_CHARACTER_DEPENDENCY})
  if(name STREQUAL "paint_emission.frag")
    list(APPEND _shader_dependencies "${SKATE3_PAINT_GLSL}")
  endif()
  if(name STREQUAL "lamp_volume.frag")
    list(APPEND _shader_dependencies ${SKATE3_FRAME_GLSL})
  endif()
  add_custom_command(
    OUTPUT "${out}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SKATE3_SHADER_OUT}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -O -Werror ${_shader_format} ${SKATE3_NATIVE_CHARACTER_FLAGS}
            "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" -o "${out}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${shader}" ${_shader_dependencies}
    COMMENT "glslc ${name}"
    VERBATIM)
  if(_shader_format)
    list(APPEND SKATE3_SHADER_HEADERS "${out}")
  endif()
endforeach()
# ==== weather ==== The falling rain / snow and the lightning bolt are not in the exe: they are the Weather pack's (a plain .sce mod,
# research/modding/WEATHER.md "The Weather pack"; user, 2026-12-05: "add this as a sce pack where it stores the resources and shaders so
# that the exe doesnt grow too much"). Compiled to binary SPIR-V in ${CMAKE_BINARY_DIR}/weather_pack/mod/shaders, which
# tools/deck_viewer packs with the sounds into Weather.sce; the renderer makes their pipelines from the pack the game loads.
set(SKATE3_WEATHER_SHADER_DIR "${CMAKE_BINARY_DIR}/weather_pack/mod/shaders")
set(SKATE3_WEATHER_SHADERS)
foreach(name IN ITEMS weather_fall.vert weather_fall.frag weather_bolt.vert weather_bolt.frag weather_splash.vert weather_splash.frag)
  set(out "${SKATE3_WEATHER_SHADER_DIR}/${name}.spv")
  add_custom_command(
    OUTPUT "${out}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SKATE3_WEATHER_SHADER_DIR}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -O -Werror "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}" -o "${out}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${name}" "${CMAKE_CURRENT_SOURCE_DIR}/shaders/weather.glsl"
    COMMENT "glslc ${name} (the Weather pack)"
    VERBATIM)
  list(APPEND SKATE3_WEATHER_SHADERS "${out}")
endforeach()
add_custom_target(skate3_weather_shaders DEPENDS ${SKATE3_WEATHER_SHADERS})
set_property(GLOBAL PROPERTY SKATE3_WEATHER_SHADERS ${SKATE3_WEATHER_SHADERS})
# Map shader variants (docs/rendering/WORLD_MATERIALS.md "Map shader variants"): map.frag is built twice, `world` with only the
# translated world programs (the district, merged skate.Park objects, dropper props) and `character` with only the character programs
# (skater, board, living-world actors, hair); map_world.vert is map.vert without the character fog output for the world pipelines.
# Each map pipeline compiles the variant its draws need: one shader with both program sets made a cold driver compile take minutes.
set(SKATE3_MAP_world_FLAGS -DSKATE3_MAP_SPLIT=1)
set(SKATE3_MAP_world_DEPENDENCY)
if(_skate3_native_world)
  list(APPEND SKATE3_MAP_world_FLAGS -DSKATE3_NATIVE_WORLD=1 ${SKATE3_NATIVE_INCLUDE_FLAGS})
  list(APPEND SKATE3_MAP_world_DEPENDENCY "${SKATE3_NATIVE_WORLD_INC}")
endif()
set(SKATE3_MAP_character_FLAGS -DSKATE3_MAP_SPLIT=1)
set(SKATE3_MAP_character_DEPENDENCY)
if(_skate3_native_character)
  list(APPEND SKATE3_MAP_character_FLAGS -DSKATE3_NATIVE_CHARACTER=1 ${SKATE3_NATIVE_INCLUDE_FLAGS})
  list(APPEND SKATE3_MAP_character_DEPENDENCY "${SKATE3_NATIVE_CHARACTER_INC}")
endif()
# The *plain variants: the same map.frag without the subgroup-vote skip of unused stand-in inputs (research/PERFORMANCE.md), for a
# device whose fragment stage has no subgroup vote.
set(SKATE3_MAP_worldplain_FLAGS ${SKATE3_MAP_world_FLAGS} -DSKATE3_NO_SUBGROUP_VOTE=1)
set(SKATE3_MAP_worldplain_DEPENDENCY ${SKATE3_MAP_world_DEPENDENCY})
set(SKATE3_MAP_characterplain_FLAGS ${SKATE3_MAP_character_FLAGS} -DSKATE3_NO_SUBGROUP_VOTE=1)
set(SKATE3_MAP_characterplain_DEPENDENCY ${SKATE3_MAP_character_DEPENDENCY})
# ==== performance mode ==== map_worldinvariant.vert: map_world.vert with an invariant position, for Performance Mode's world pipelines
# and its depth pre-pass (vk_renderer.cpp compile_map_pipelines)
set(SKATE3_MAP_worldinvariant_FLAGS ${SKATE3_MAP_world_FLAGS} -DSKATE3_INVARIANT_POSITION=1)
set(SKATE3_MAP_worldinvariant_DEPENDENCY ${SKATE3_MAP_world_DEPENDENCY})
foreach(variant_shader IN ITEMS world:map.frag character:map.frag world:map.vert worldinvariant:map.vert worldplain:map.frag characterplain:map.frag)
  string(REPLACE ":" ";" variant_shader "${variant_shader}")
  list(GET variant_shader 0 variant)
  list(GET variant_shader 1 shader)
  string(REPLACE "map." "map_${variant}." name "${shader}")
  set(out "${SKATE3_SHADER_OUT}/${name}.spv.inc")
  set(_shader_format -mfmt=c)
  if(name IN_LIST _skate3_sealed_names) # ==== sealed shaders ====
    set(out "${SKATE3_SHADER_OUT}/${name}.spv")
    set(_shader_format)
  endif()
  add_custom_command(
    OUTPUT "${out}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${SKATE3_SHADER_OUT}"
    COMMAND Vulkan::glslc --target-env=vulkan1.3 -O -Werror ${_shader_format} ${SKATE3_MAP_${variant}_FLAGS}
            "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}" -o "${out}"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/shaders/${shader}" ${SKATE3_MAP_${variant}_DEPENDENCY}
            "${SKATE3_PAINT_GLSL}" ${SKATE3_FRAME_GLSL}
    COMMENT "glslc ${shader} (${variant} variant)"
    VERBATIM)
  if(_shader_format)
    list(APPEND SKATE3_SHADER_HEADERS "${out}")
  endif()
endforeach()
# ==== sealed shaders ==== the lock is the TAS lock's (tas/src/seal.cpp: AES-256-GCM through bcrypt), built here too so the renderer
# does not need the tas folder's targets; skate3_shader_seal checks every sealed file it writes.
set(_skate3_sealed_sources)
if(_skate3_sealed_names)
  add_library(skate3_shader_lock STATIC "${CMAKE_CURRENT_SOURCE_DIR}/../tas/src/seal.cpp")
  target_include_directories(skate3_shader_lock PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/../tas/include")
  target_compile_features(skate3_shader_lock PUBLIC cxx_std_20)
  target_link_libraries(skate3_shader_lock PUBLIC bcrypt)
  add_executable(skate3_shader_seal tools/shader_seal.cpp)
  target_include_directories(skate3_shader_seal PRIVATE src)
  target_link_libraries(skate3_shader_seal PRIVATE skate3_shader_lock)
  set(_skate3_sealed_spv)
  foreach(name IN LISTS _skate3_sealed_names)
    list(APPEND _skate3_sealed_spv "${SKATE3_SHADER_OUT}/${name}.spv")
  endforeach()
  add_custom_command(
    OUTPUT "${SKATE3_SHADER_OUT}/sealed_shaders.inc"
    COMMAND skate3_shader_seal "${SKATE3_RETAIL_DATA_DIR}/big/shaders_final.big" "${SKATE3_SHADER_OUT}/sealed_shaders.inc" ${_skate3_sealed_spv}
    DEPENDS skate3_shader_seal ${_skate3_sealed_spv} "${SKATE3_RETAIL_DATA_DIR}/big/shaders_final.big"
    COMMENT "Sealing the translated shaders with the key of your shaders_final.big"
    VERBATIM)
  list(APPEND SKATE3_SHADER_HEADERS "${SKATE3_SHADER_OUT}/sealed_shaders.inc")
  set(_skate3_sealed_sources src/sealed_shaders.cpp)
endif()
add_custom_target(skate3_renderer_shaders DEPENDS ${SKATE3_SHADER_HEADERS})

add_library(skate3_renderer STATIC src/vk_renderer.cpp ${_skate3_sealed_sources})
if(_skate3_sealed_names)
  target_compile_definitions(skate3_renderer PRIVATE SKATE3_SEALED_SHADERS=1)
  target_link_libraries(skate3_renderer PUBLIC skate3_shader_lock)
else()
  target_compile_definitions(skate3_renderer PRIVATE SKATE3_SEALED_SHADERS=0)
endif()
if(_skate3_native_character)
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_CHARACTER=1)
else()
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_CHARACTER=0)
endif()
if(_skate3_native_shadow)
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_SHADOW=1)
else()
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_SHADOW=0)
endif()
if(_skate3_native_world)
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_WORLD=1)
  if(SKATE3_HAVE_SKATE2_PROGRAMS)
    target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_SKATE2_PROGRAMS=1) # ==== skate 2 programs ====
  endif()
  if(SKATE3_HAVE_SKATE1_PROGRAMS)
    target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_SKATE1_PROGRAMS=1) # ==== skate 1 programs ====
  endif()
else()
  target_compile_definitions(skate3_renderer PUBLIC SKATE3_HAS_NATIVE_WORLD=0)
endif()
add_dependencies(skate3_renderer skate3_renderer_shaders)
target_include_directories(skate3_renderer PRIVATE "${SKATE3_SHADER_OUT}")
target_link_libraries(skate3_renderer PUBLIC skate3_render_scene Vulkan::Vulkan)
target_compile_definitions(skate3_renderer PRIVATE VK_USE_PLATFORM_WIN32_KHR WIN32_LEAN_AND_MEAN NOMINMAX)

# Vendored ReXGlue/Xenia Xenos -> SPIR-V shader translator (BSD-3) and the offline
# translation tool for the user's own shaders_final.big. Output never goes in the repo.
add_subdirectory(third_party/rexglue_shader)
add_executable(skate3_xenos_translate tools/xenos_translate.cpp)
target_link_libraries(skate3_xenos_translate PRIVATE skate3_assets skate3_xenos_translator)
get_filename_component(SKATE3_TRANSLATE_REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
target_compile_definitions(skate3_xenos_translate PRIVATE
  SKATE3_REPO_ROOT="${SKATE3_TRANSLATE_REPO_ROOT}")
if(MSVC)
  target_compile_options(skate3_xenos_translate PRIVATE /W4 /permissive- /utf-8)
endif()
