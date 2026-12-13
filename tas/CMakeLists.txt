# ==== TAS ==== The TAS tools (Community Edition mod; docs/TAS.md, research/TAS.md).
#   skate3_tas            the lock (seal.cpp: AES-256-GCM through Windows' bcrypt), the in-memory DLL loader, the key search and the
#                         session over the core (core_loader.cpp), the graph editor's screen (tas_screen.cpp), and the sealed core
#                         built into the game (generated/tas_sealed_core.cpp from sealed/tas_core.sealed)
#   skate3_tas_tool       keygen / seal / check / id (never prints a key)
# The core itself (the movie, its edits, the .s3tas file, the per-tick decision) is NOT in this repository: only its sealed file is
# (sealed/tas_core.sealed). With -DSKATE3_TAS_PRIVATE_DIR=<folder> (its source and the key, kept outside the repository) the core is
# built from there, sealed with that folder's key and sealed/tas_core.sealed refreshed (the same DLL seals to the same bytes).
set(SKATE3_TAS_PRIVATE_DIR "" CACHE PATH "The TAS core's private folder (its source and key; never in the repository). Empty: the committed sealed core is used.")

add_executable(skate3_tas_tool tools/tas_tool.cpp src/seal.cpp)
target_include_directories(skate3_tas_tool PRIVATE include)
target_compile_features(skate3_tas_tool PRIVATE cxx_std_20)
target_link_libraries(skate3_tas_tool PRIVATE bcrypt)

set(SKATE3_TAS_ABI_INCLUDE "${CMAKE_CURRENT_SOURCE_DIR}/include" CACHE INTERNAL "core_abi.h for the private core")
set(_tas_sealed_committed "${CMAKE_CURRENT_SOURCE_DIR}/sealed/tas_core.sealed")
set(_tas_embed_dir "${CMAKE_CURRENT_BINARY_DIR}/sealed")
set(_tas_embedded "${CMAKE_CURRENT_BINARY_DIR}/generated/tas_sealed_core.cpp")
set(_tas_have_private OFF)
if(SKATE3_TAS_PRIVATE_DIR AND EXISTS "${SKATE3_TAS_PRIVATE_DIR}/core/CMakeLists.txt" AND EXISTS "${SKATE3_TAS_PRIVATE_DIR}/tas.key")
  set(_tas_have_private ON)
endif()

if(_tas_have_private)
  message(STATUS "TAS: the core is built from the private folder and sealed (sealed/tas_core.sealed is refreshed)")
  add_subdirectory("${SKATE3_TAS_PRIVATE_DIR}/core" "${CMAKE_CURRENT_BINARY_DIR}/private-core")
  add_custom_command(
    OUTPUT "${_tas_embed_dir}/tas_core.sealed"
    COMMAND skate3_tas_tool seal "${SKATE3_TAS_PRIVATE_DIR}/tas.key" "$<TARGET_FILE:skate3_tas_core>" "${_tas_embed_dir}/tas_core.sealed"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_tas_embed_dir}/tas_core.sealed" "${_tas_sealed_committed}"
    DEPENDS skate3_tas_core skate3_tas_tool "${SKATE3_TAS_PRIVATE_DIR}/tas.key"
    COMMENT "TAS core -> sealed/tas_core.sealed"
    VERBATIM)
  set(_tas_sealed_input "${_tas_embed_dir}/tas_core.sealed")
elseif(EXISTS "${_tas_sealed_committed}")
  file(MAKE_DIRECTORY "${_tas_embed_dir}")
  add_custom_command(
    OUTPUT "${_tas_embed_dir}/tas_core.sealed"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_tas_sealed_committed}" "${_tas_embed_dir}/tas_core.sealed"
    DEPENDS "${_tas_sealed_committed}"
    VERBATIM)
  set(_tas_sealed_input "${_tas_embed_dir}/tas_core.sealed")
else()
  set(_tas_sealed_input "")
endif()

if(_tas_sealed_input)
  add_custom_command(
    OUTPUT "${_tas_embedded}"
    COMMAND "${CMAKE_COMMAND}" "-DDIR=${_tas_embed_dir}" "-DGLOB=*.sealed" "-DOUTPUT=${_tas_embedded}"
            -DNAMESPACE=skate3::tas -DFUNCTION=embedded_sealed_core -P "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
    DEPENDS "${_tas_sealed_input}" "${CMAKE_CURRENT_LIST_DIR}/../cmake/embed_files.cmake"
    COMMENT "sealed TAS core -> tas_sealed_core.cpp"
    VERBATIM)
else()
  # no sealed core in this checkout: the game says the TAS is not available
  file(WRITE "${_tas_embedded}" "#include <span>\n#include <string_view>\nnamespace skate3::tas {\nstd::span<const unsigned char> embedded_sealed_core(std::string_view) { return {}; }\n}\n")
endif()

add_library(skate3_tas STATIC src/seal.cpp src/memory_module.cpp src/core_loader.cpp "${_tas_embedded}")
target_include_directories(skate3_tas PUBLIC include)
target_compile_features(skate3_tas PUBLIC cxx_std_20)
target_link_libraries(skate3_tas PUBLIC bcrypt)
if(MSVC)
  target_compile_options(skate3_tas PRIVATE /W4 /WX /permissive-)
endif()

if(TARGET skate3_replay_studio AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/tas_screen.cpp")
  # the graph editor: drawn with the Advanced Editor's kit (replay/studio ui.hpp) in the front end's font
  add_library(skate3_tas_screen STATIC src/tas_screen.cpp)
  target_link_libraries(skate3_tas_screen PUBLIC skate3_tas skate3_replay_studio)
  if(MSVC)
    target_compile_options(skate3_tas_screen PRIVATE /W4 /WX /permissive-)
  endif()
endif()

if(BUILD_TESTING)
  # the lock: seal / open round trip, another key, a changed byte, the key file; a test DLL (tests/test_core.cpp, built like the
  # core) sealed with a throwaway key, opened and mapped from memory, its API called (its heap and static initializers)
  add_library(skate3_tas_test_core SHARED tests/test_core.cpp)
  target_include_directories(skate3_tas_test_core PRIVATE include)
  set_property(TARGET skate3_tas_test_core PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
  if(MSVC)
    target_compile_options(skate3_tas_test_core PRIVATE /Zc:threadSafeInit- /EHs-c- /wd4577)
    target_compile_definitions(skate3_tas_test_core PRIVATE _HAS_EXCEPTIONS=0)
    target_link_options(skate3_tas_test_core PRIVATE /Brepro /INCREMENTAL:NO)
  endif()
  add_executable(skate3_tas_lock_tests tests/lock_tests.cpp)
  target_link_libraries(skate3_tas_lock_tests PRIVATE skate3_tas)
  add_dependencies(skate3_tas_lock_tests skate3_tas_test_core)
  add_test(NAME tas_lock_tests COMMAND skate3_tas_lock_tests "$<TARGET_FILE:skate3_tas_test_core>")
  add_executable(skate3_tas_input_clip_tests tests/input_clip_tests.cpp) # the saved-inputs file (input_clip.hpp)
  target_link_libraries(skate3_tas_input_clip_tests PRIVATE skate3_tas)
  add_test(NAME tas_input_clip COMMAND skate3_tas_input_clip_tests)
  if(_tas_have_private AND TARGET skate3_tas_core)
    # the real core opened from the sealed file with the private key (only where the private folder is)
    add_test(NAME tas_sealed_core_opens COMMAND skate3_tas_lock_tests "$<TARGET_FILE:skate3_tas_test_core>" "${SKATE3_TAS_PRIVATE_DIR}/tas.key" "${_tas_embed_dir}/tas_core.sealed")
  endif()
endif()
