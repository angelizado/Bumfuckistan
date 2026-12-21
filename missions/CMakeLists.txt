# The original Lua 5.1 language is embedded. TU3's Lua (5.1.4, version string 0x8216EB28) is built with a 4-byte float
# lua_Number: every retail chunk in db.big has the header 1B 4C 75 61 51 00 01 04 04 04 04 00 (little endian, int 4,
# size_t 4, Instruction 4, lua_Number 4, not integral). The port's Lua is built the same way so that the game's own
# state-graph / progression bytecode and its objective sources compute in float as retail does (research/CAREER_STORY.md).
# The unmodified sources stay in private/third-party; a copy with only luaconf.h's number type changed is made in the
# build tree at configure time (quote includes resolve next to the including file, so an include path cannot override it).
enable_language(C)
set(SKATE3_LUA51_SOURCE "${CMAKE_CURRENT_LIST_DIR}/../third_party/lua-5.1.5/src" CACHE PATH "Lua 5.1.5 source (third_party/lua-5.1.5, MIT, unmodified from lua.org lua-5.1.5.tar.gz)")
if(NOT EXISTS "${SKATE3_LUA51_SOURCE}/lua.h")
  message(FATAL_ERROR "Lua 5.1.5 source not found at ${SKATE3_LUA51_SOURCE} (third_party/lua-5.1.5 is in git)")
endif()
set(SKATE3_LUA51_FLOAT_DIR "${CMAKE_CURRENT_BINARY_DIR}/lua51-float")
file(GLOB LUA51_ORIGINALS CONFIGURE_DEPENDS "${SKATE3_LUA51_SOURCE}/*.c" "${SKATE3_LUA51_SOURCE}/*.h")
foreach(original IN LISTS LUA51_ORIGINALS)
  get_filename_component(name "${original}" NAME)
  if(name STREQUAL "luaconf.h")
    file(READ "${original}" conf)
    string(REPLACE "#define LUA_NUMBER_DOUBLE" "/* skate3: lua_Number is float, as in TU3 */" conf "${conf}")
    string(REPLACE "#define LUA_NUMBER\tdouble" "#define LUA_NUMBER\tfloat" conf "${conf}")
    string(REPLACE "#define LUA_NUMBER_SCAN\t\t\"%lf\"" "#define LUA_NUMBER_SCAN\t\t\"%f\"" conf "${conf}")
    string(REPLACE "#define lua_str2number(s,p)\tstrtod((s), (p))" "#define lua_str2number(s,p)\t((float)strtod((s), (p)))" conf "${conf}")
    string(REPLACE "#define luai_nummod(a,b)\t((a) - floor((a)/(b))*(b))" "#define luai_nummod(a,b)\t((a) - (float)floor((a)/(b))*(b))" conf "${conf}")
    string(REPLACE "#define luai_numpow(a,b)\t(pow(a,b))" "#define luai_numpow(a,b)\t((float)pow(a,b))" conf "${conf}")
    string(FIND "${conf}" "#define LUA_NUMBER\tfloat" patched)
    string(FIND "${conf}" "#define LUA_NUMBER_DOUBLE" still_double)
    if(patched EQUAL -1 OR NOT still_double EQUAL -1)
      message(FATAL_ERROR "Could not switch luaconf.h to a float lua_Number (unexpected Lua source layout)")
    endif()
    set(existing "")
    if(EXISTS "${SKATE3_LUA51_FLOAT_DIR}/luaconf.h")
      file(READ "${SKATE3_LUA51_FLOAT_DIR}/luaconf.h" existing)
    endif()
    if(NOT existing STREQUAL conf) # keep the timestamp when nothing changed
      file(WRITE "${SKATE3_LUA51_FLOAT_DIR}/luaconf.h" "${conf}")
    endif()
  else()
    configure_file("${original}" "${SKATE3_LUA51_FLOAT_DIR}/${name}" COPYONLY)
  endif()
endforeach()
file(GLOB LUA51_SOURCES CONFIGURE_DEPENDS "${SKATE3_LUA51_SOURCE}/*.c")
list(FILTER LUA51_SOURCES EXCLUDE REGEX "/(lua|luac|print)\\.c$")
list(TRANSFORM LUA51_SOURCES REPLACE "^.*/([^/]+)$" "${SKATE3_LUA51_FLOAT_DIR}/\\1")
add_library(skate3_lua51 STATIC ${LUA51_SOURCES})
target_include_directories(skate3_lua51 PUBLIC "${SKATE3_LUA51_FLOAT_DIR}")
if(MSVC)
  target_compile_definitions(skate3_lua51 PRIVATE _CRT_SECURE_NO_WARNINGS)
  # float lua_Number: the stock sources convert between double literals / int and lua_Number
  target_compile_options(skate3_lua51 PRIVATE /wd4244 /wd4305)
endif()
add_library(skate3_missions STATIC src/catalog.cpp src/objective_runtime.cpp src/entry.cpp src/map_filter.cpp src/progression.cpp src/career_progress_save.cpp
  src/challenge_runtime.cpp src/challenge_data.cpp src/challenge_natives.cpp src/lua_chunk.cpp src/state_graph.cpp
  src/skate2_challenge.cpp) # ==== online ==== Skate 2 template challenges for Skate 3 games
target_include_directories(skate3_missions PUBLIC include)
target_link_libraries(skate3_missions PRIVATE skate3_lua51 skate3_assets)
target_compile_features(skate3_missions PUBLIC cxx_std_20)
add_executable(skate3_mission_lab ../tools/mission_lab/main.cpp)
# Party Play: TU3's challenge stategraphs run from the retail db.big (research/PARTY_PLAY.md)
add_executable(skate3_challenge_lab ../tools/challenge_lab/main.cpp)
target_link_libraries(skate3_challenge_lab PRIVATE skate3_missions skate3_assets skate3_online) # (online: the 1-Up carry's codec, --one-up-join)
target_link_libraries(skate3_mission_lab PRIVATE skate3_missions)
if(BUILD_TESTING)
  add_executable(skate3_mission_tests tests/runtime_tests.cpp)
  target_link_libraries(skate3_mission_tests PRIVATE skate3_missions)
  add_test(NAME mission_objective_runtime COMMAND skate3_mission_tests)
  add_executable(skate3_mission_entry_tests tests/entry_tests.cpp)
  target_link_libraries(skate3_mission_entry_tests PRIVATE skate3_missions)
  add_test(NAME mission_entry_lifecycle COMMAND skate3_mission_entry_tests)
  add_executable(skate3_mission_career_save_tests tests/career_progress_save_tests.cpp)
  target_link_libraries(skate3_mission_career_save_tests PRIVATE skate3_missions)
  add_test(NAME mission_career_progress_save COMMAND skate3_mission_career_save_tests)
  # Party Play (research/PARTY_PLAY.md): each event's TU3 stategraph played headless to its winner, 3 players, from the
  # retail db.big (skipped without the game data).
  set(_party_db "${SKATE3_GAME_DATA_DIR}/big/db.big")
  if(NOT SKATE3_GAME_DATA_DIR OR NOT EXISTS "${_party_db}")
    get_filename_component(_party_db "${CMAKE_SOURCE_DIR}/../skate 3 data/game/data/big/db.big" ABSOLUTE)
  endif()
  if(EXISTS "${_party_db}")
    foreach(_party_challenge skate_dwtn_01 ots_univ_01_ol hom_univ_01 1up_univ_01)
      add_test(NAME party_play_${_party_challenge} COMMAND skate3_challenge_lab "${_party_db}" ${_party_challenge} --party 3 --auto --frames 120000)
      set_tests_properties(party_play_${_party_challenge} PROPERTIES PASS_REGULAR_EXPRESSION "FINISHED at frame" FAIL_REGULAR_EXPRESSION "\\] ERROR|\\] MISSING")
    endforeach()
    # ==== manuals connect ==== the challenge's rule for manuals from its global data (TU3 8256C840): a plain Spot Battle sets
    # it off (Library Exit), a Session Spot sets none (Megapark), a 1-Up sets it on
    add_test(NAME manuals_rule_ots_univ_04_ol COMMAND skate3_challenge_lab "${_party_db}" ots_univ_04_ol --manuals)
    set_tests_properties(manuals_rule_ots_univ_04_ol PROPERTIES PASS_REGULAR_EXPRESSION "MANUALS off")
    add_test(NAME manuals_rule_ots_univ_10_ol COMMAND skate3_challenge_lab "${_party_db}" ots_univ_10_ol --manuals)
    set_tests_properties(manuals_rule_ots_univ_10_ol PROPERTIES PASS_REGULAR_EXPRESSION "MANUALS not set")
    add_test(NAME manuals_rule_1up_univ_02 COMMAND skate3_challenge_lab "${_party_db}" 1up_univ_02 --manuals)
    set_tests_properties(manuals_rule_1up_univ_02 PROPERTIES PASS_REGULAR_EXPRESSION "MANUALS on")
    # ==== online ==== every placed challenge of the four graphs as a network game (the Online natives answer for one, game
    # mode OnlineChallenge, the sync points released): each runs to its end with two players. With them the online Death Races
    # (race_shared, research/ONLINE_HOM_DEATHRACE.md), every racer riding the gates to the finish.
    add_test(NAME online_challenges_lab COMMAND skate3_challenge_lab "${_party_db}" x --party-all 2 --online --game-mode 5)
    set_tests_properties(online_challenges_lab PROPERTIES PASS_REGULAR_EXPRESSION "PARTY_ALL [0-9]+ challenges, 0 not finished")
    # ==== Death Race ==== an online race of eight (the server's most; TU3's online start scenes stop at six racers, the script takes the sixth's)
    add_test(NAME online_death_race_eight COMMAND skate3_challenge_lab "${_party_db}" race_univ_02 --party 8 --online --game-mode 5 --auto --frames 120000)
    # passes on the script's result rows (player, place, race points, time ...) with the eighth racer placed eighth, all eight on the
    # board, and the ten gates and the finish marked with their ribbons; each racer lands a line on the way (sequencecomplete)
    set_tests_properties(online_death_race_eight PROPERTIES PASS_REGULAR_EXPRESSION "online complete .*\\{7, 8, 0, .* board 8 gates 11" FAIL_REGULAR_EXPRESSION "\\] ERROR|\\] MISSING|NOT FINISHED")
    # ==== Hall of Meat ==== TU3's online battle (type 33): each turn's bail scores, and the result rows carry those points
    add_test(NAME online_hall_of_meat COMMAND skate3_challenge_lab "${_party_db}" hom_univ_01 --party 2 --online --game-mode 5 --auto --frames 60000)
    set_tests_properties(online_hall_of_meat PROPERTIES PASS_REGULAR_EXPRESSION "online complete \\{\\{0, 1, 5000, .*\\{1, 2, 3500, " FAIL_REGULAR_EXPRESSION "\\] ERROR|\\] MISSING|NOT FINISHED")
    # ==== Better Party Play ==== the mod's changes on the retail graphs, headless (tools/deck_viewer/party_play_tweaks_tests.cpp:
    # the 3-2-1 removed or kept, the round reset and its spawn hold, 1-Up's turn reload, the rounds). Built by hand until
    # 2026-12-07 (skate 3 cpp build/better-party-play/*.cmd).
    add_executable(skate3_party_tweaks_tests ../tools/deck_viewer/party_play_tweaks_tests.cpp)
    target_link_libraries(skate3_party_tweaks_tests PRIVATE skate3_missions skate3_assets)
    add_test(NAME party_play_tweaks COMMAND skate3_party_tweaks_tests "${_party_db}")
    set_tests_properties(party_play_tweaks PROPERTIES PASS_REGULAR_EXPRESSION "ALL PASSED" FAIL_REGULAR_EXPRESSION "FAIL ")
    # ==== online 1-Up turn ==== an online 1-Up's graph (the Rust port's end_run correction and Round Lock over Skate 3's own
    # graph) and the HUD calls an online round takes its turn player and that player's fresh facts from
    add_test(NAME online_one_up_turn COMMAND skate3_challenge_lab "${_party_db}" 1up_univ_01 --party 3 --one-up-online --frames 120000)
    set_tests_properties(online_one_up_turn PROPERTIES PASS_REGULAR_EXPRESSION "ONE_UP_ONLINE OK" FAIL_REGULAR_EXPRESSION "ONE_UP_ONLINE FAIL")
    # ==== online 0.3.7 1-Up join ==== a 1-Up joined in play, headless: the run that holds and hands its state over, the state
    # through the wire's codec for a table with the joiner, the 1-Up loaded again standing as carried and played to its end
    add_test(NAME online_one_up_join COMMAND skate3_challenge_lab "${_party_db}" 1up_univ_01 --one-up-join --frames 120000)
    set_tests_properties(online_one_up_join PROPERTIES PASS_REGULAR_EXPRESSION "ONE_UP_JOIN OK" FAIL_REGULAR_EXPRESSION "ONE_UP_JOIN FAIL")
    # ==== QOL: the last run's two seconds ==== a Spot Battle's last run gets the 2 s after its timer too (Party Play and online),
    # TU3's rule with [dev] last_run_window = off (research/PARTY_PLAY.md section 29)
    add_test(NAME spot_battle_last_run_window COMMAND skate3_challenge_lab "${_party_db}" ots_univ_01_ol --last-run-window --party 2 --frames 120000)
    set_tests_properties(spot_battle_last_run_window PROPERTIES PASS_REGULAR_EXPRESSION "LAST_RUN_WINDOW OK" FAIL_REGULAR_EXPRESSION "LAST_RUN_WINDOW FAIL")
    # ==== online ==== the Skate 2 template challenge of each offered Skate 3 game, built from both installs, every handler loads
    get_filename_component(_s2_db "${CMAKE_SOURCE_DIR}/../skate 2 data/data/db/db.big" ABSOLUTE)
    if(EXISTS "${_s2_db}")
      add_test(NAME online_skate2_grafts COMMAND skate3_challenge_lab "${_party_db}" x --skate2 "${_s2_db}" --skate2-all)
      set_tests_properties(online_skate2_grafts PROPERTIES PASS_REGULAR_EXPRESSION "SKATE2_ALL [0-9]+ games, 0 failed")
    endif()
  endif()
endif()

if(MSVC)
  target_compile_options(skate3_missions PRIVATE /W4 /WX /permissive-)
endif()
