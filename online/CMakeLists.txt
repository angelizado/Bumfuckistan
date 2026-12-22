# Online play: the client of the Skate 2 Rust port's dedicated servers (research/ONLINE.md). No game code here: the
# connection's encryption, the transport, the protocol's messages, the replay-frame codec and the threaded client.
add_library(skate3_online STATIC src/crypto.cpp src/range.cpp src/frames.cpp src/protocol.cpp src/transport.cpp src/client.cpp src/facts.cpp
  src/remote_look.cpp src/ce_items.cpp src/hardware.cpp src/demo_owner.cpp)
target_include_directories(skate3_online PUBLIC include)
if(WIN32)
  target_link_libraries(skate3_online PUBLIC ws2_32 bcrypt advapi32)
endif()
if(MSVC)
  target_compile_options(skate3_online PRIVATE /W4 /WX /permissive-)
endif()

# ==== demo owner ==== the moderators' reader of a demo's owner line (tools/demo_id.cpp): never shipped; its key, demo-id.key,
# lives beside the exe and never in the repo.
add_executable(skate3_demo_id tools/demo_id.cpp)
target_link_libraries(skate3_demo_id PRIVATE skate3_online)
if(MSVC)
  target_compile_options(skate3_demo_id PRIVATE /W4 /WX /permissive-)
endif()

# The release this build plays with. A Skate 2 Rust port server takes only clients that hold its release's build
# secret (SHA-256 of the release key and the release's version, apps/build_secret.rs there). The key never ships and
# is never committed: it is read at build time from the ignored local/online/release-secret.txt (your own files live in
# local\, research/DEV_SETUP.md; private/online is still read when local/online has no key), and only the secret derived
# from it goes into the executable (as the Rust game's own executable carries it). Without the file the build still
# works; its secret is all zero and no release server takes it. release-server.txt beside it names the default server
# ("host:port"). -DSKATE3_ONLINE_KEY_DIR=<folder> points at a key kept anywhere else.
# Raise _online_release_default with each Rust port release: its servers turn older builds away. A build folder made before
# a raise keeps its cached version, so a cached value nobody chose (the previous default) follows the new one; a version
# given with -DSKATE3_ONLINE_RELEASE_VERSION stays.
set(_online_release_default "0.3.8")
if(DEFINED CACHE{SKATE3_ONLINE_RELEASE_VERSION})
  if(DEFINED CACHE{SKATE3_ONLINE_RELEASE_DEFAULT_SEEN})
    set(_online_release_old "${SKATE3_ONLINE_RELEASE_DEFAULT_SEEN}")
  else()
    set(_online_release_old "0.3.5") # the default before this rule
  endif()
  if(SKATE3_ONLINE_RELEASE_VERSION STREQUAL _online_release_old AND NOT _online_release_old STREQUAL _online_release_default)
    message(STATUS "online: release ${_online_release_old} -> ${_online_release_default} (the new default)")
    set(SKATE3_ONLINE_RELEASE_VERSION "${_online_release_default}" CACHE STRING "The Skate 2 Rust port release whose servers online play joins" FORCE)
  endif()
endif()
set(SKATE3_ONLINE_RELEASE_VERSION "${_online_release_default}" CACHE STRING "The Skate 2 Rust port release whose servers online play joins")
set(SKATE3_ONLINE_RELEASE_DEFAULT_SEEN "${_online_release_default}" CACHE INTERNAL "The default release version this build folder last saw")
set(SKATE3_ONLINE_GAME_VERSION "skate2-pc/0.1.0/net2" CACHE STRING "The build string players are matched on (the Rust game's GAME_VERSION)")
set(_online_key_default "${CMAKE_SOURCE_DIR}/local/online")
if(NOT EXISTS "${_online_key_default}/release-secret.txt" AND EXISTS "${CMAKE_SOURCE_DIR}/private/online/release-secret.txt")
  set(_online_key_default "${CMAKE_SOURCE_DIR}/private/online")
endif()
set(SKATE3_ONLINE_KEY_DIR "${_online_key_default}" CACHE PATH "Folder of release-secret.txt and release-server.txt")
add_executable(skate3_online_release_gen tools/release_gen.cpp src/crypto.cpp)
target_include_directories(skate3_online_release_gen PRIVATE include)
if(WIN32)
  target_link_libraries(skate3_online_release_gen PRIVATE bcrypt)
endif()
set(_online_release_inc "${CMAKE_CURRENT_BINARY_DIR}/generated/online_release.inc")
set(_online_release_inputs "")
foreach(_online_key_file IN ITEMS release-secret.txt release-server.txt)
  if(EXISTS "${SKATE3_ONLINE_KEY_DIR}/${_online_key_file}")
    list(APPEND _online_release_inputs "${SKATE3_ONLINE_KEY_DIR}/${_online_key_file}")
  endif()
endforeach()
add_custom_command(OUTPUT "${_online_release_inc}"
  COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
  COMMAND skate3_online_release_gen "${SKATE3_ONLINE_KEY_DIR}" "${SKATE3_ONLINE_RELEASE_VERSION}" "${SKATE3_ONLINE_GAME_VERSION}" "${_online_release_inc}"
  DEPENDS skate3_online_release_gen ${_online_release_inputs}
  VERBATIM)
add_library(skate3_online_release STATIC src/release.cpp "${_online_release_inc}")
target_include_directories(skate3_online_release PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(skate3_online_release PUBLIC skate3_online)

# skate3_online_probe: signs in to a server from the command line, lists its lobbies, joins a free skate and prints
# what it hears (the interoperability check against the Rust server; research/ONLINE.md).
add_executable(skate3_online_probe tools/online_probe.cpp)
target_link_libraries(skate3_online_probe PRIVATE skate3_online_release)
if(MSVC)
  target_compile_options(skate3_online_release PRIVATE /W4 /WX /permissive-)
  target_compile_options(skate3_online_probe PRIVATE /W4 /WX /permissive-)
endif()

if(BUILD_TESTING)
  # The primitives against their RFCs' test vectors, the codecs' round trips and two endpoints over a lossy link.
  add_executable(skate3_online_net_tests tests/online_net_tests.cpp)
  target_link_libraries(skate3_online_net_tests PRIVATE skate3_online)
  if(MSVC)
    target_compile_options(skate3_online_net_tests PRIVATE /W4 /WX /permissive-)
  endif()
  # The folder: characters real Skate 2 games sent (ignored research/private/online-looks); the test skips it when absent.
  add_test(NAME online_net COMMAND skate3_online_net_tests "${CMAKE_SOURCE_DIR}/research/private/online-looks")
endif()

# Read-only investigation: dump a Skate 1 marquee recipe's components, per-part mesh descriptor counts and material
# channels (diagnostic for the Free Play Skate 1 skaters; needs skate3_assets, added via the viewer before online).
if(TARGET skate3_assets)
  add_executable(skate3_skate1_probe tools/skate1_probe.cpp)
  target_link_libraries(skate3_skate1_probe PRIVATE skate3_online skate3_assets)
  if(MSVC)
    target_compile_options(skate3_skate1_probe PRIVATE /W4 /WX /permissive-)
  endif()
endif()
