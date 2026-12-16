LOCATION PHOTOS FOR EVERY TELEPORT (2026-12-16, branch `location-photos` from CE main 88a18cf5, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "generate a photo for every teleport location on skate 1/2/3 and it's dlcs if it
  doesn't have one", "dont do the parks", "do it at skate 3s res", then took the photos in a photo-mode test build: "ok photos done,
  pack them in"). Details: research/CHALLENGE_MAP_PANEL.md section 6.
- Skate 2 rows (New San Van and its DLC worlds) show Skate 2's own photos where it has one.
- The 60 rows with no photo in any game (23 Skate 1, 35 Skate 2 DLC, 2 Danny Way; not skate.Park, custom or Skater XL rows) show
  the user's photos: assets/art/location_photos, 512 x 256 JPEGs packed as RCDATA LP_<name>. The exe grows by 1.81 MB.
- More later: the photo mode lists only rows with no photo (SKATE3_LOCATION_PHOTOS + SKATE3_LOCATION_PHOTOS_MANUAL=1, the test
  folder's Location Photos.bat), then tools/render_location_photos.py --from-renders <folder>.
- Checked: build clean; ctest 258 / 258; hidden runs: the Cathedral (Skate 1) and Poolside Kill (Community Center) panels show the
  photos; photo mode with --physical-skater: no skater, overhaul off, the row's name at the top left.
- State: not merged; not pushed.

SKATE 3 DLC GAMES ONLINE; TU3'S MANUAL BOXES (2026-12-16, branch `online-dlc-maps` from CE main dcf3e53a, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "skate 3 dlc maps are not on online and the map park this that has a manual
  zone isnt there so idk if any other maps with manual zones have it set the same"). Details: research/ONLINE.md "Skate 3 DLC games
  online; manual boxes online", research/PARTY_PLAY.md section 35.
- DLC maps: the online list kept only the three districts' games. Now a pack's online game (Spot Battle, 1-Up, S.K.A.T.E., Hall of
  Meat) is listed when this install has its world's map: 15 here (Maloof 2010 NYC 3, The Art Gallery 6, After Dark 3, Danny Way's
  Mega Compound 3; Danny Way's park has no map here), on the map stem its free skate places use, keys as the base game's.
- Manual zones: CE never ran TU3's manual boxes (ManualWalkConnectInSpotVolumes). sm::ChallengeDatabase::manual_boxes; Party Play,
  online and the career host now let manuals keep the combo going inside them (Park This / Splitter / Concrete Playground: their
  scoring boundary; Planter Madness / Grinds of Destiny: the spot box; the career's Own the Spots at indu_01..05 too). Rock Blocks
  kept as the user's two rows (Revert / Manual), no box.
- Checked: build clean, ctest 258/258 (party_play_tweaks: the boxes; online_places_retail: a DLC Spot Battle row with the packs);
  hidden Party Play of Splitter (enter / leave the box per player); two hidden clients on the local 0.3.8 server at The Art Gallery
  (ots_artg_01_ol: travel, game 1, same seed, four turns on the same ticks) and at Splitter (each client's box lines on its turn).
  NOT checked: a real pad holding a manual across a box's edge; a career Own the Spot in game; the Versus rows on screen.
- State: merged into CE main as c3d44d6e (user: "yes"; main ctest 259 / 259); not pushed.

PARTY PLAY CHANGE SETTINGS FIX (2026-12-16, branch `pp-change-settings` from CE main ec4a3870, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; a player's report: "Complete a game of party play, go to settings, hit play. Better party
  play doesn't work and now play as a pro skater"). Change Settings reloads the district and opens the setup page at load, before
  the first frame told the new menu Better Party Play is on: the page dropped The Legend and 1 player, and kept those picks for
  the launch. Fix: main.cpp sets the switch before the load's --menu-screen (as PB Leaderboard). Built; not run (user playtests). Merged into CE main (user: "Merge it"); not pushed.

ONLINE 0.3.8 / PROTOCOL 20 (2026-12-16, branch `online-038` from CE main ec4a3870, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-038;
  user: Wispp's server update needs a new release so people keep playing online). Details: research/ONLINE.md "Protocol 20".
- PROTOCOL_VERSION 19 -> 20; Hello carries the machine's hardware IDs (online/src/hardware.cpp, a port of the Rust port's
  hardware.rs for Windows: HMAC-SHA-256 digests of MachineGuid and SMBIOS system UUID / serial / board serial, the Rust key, so
  the same IDs as the Rust game). A 0.3.8 server refuses a sign-in without them.
- Release version left at 0.3.7: Wispp's 0d9c701 still has Cargo.toml 0.3.7 (the secret's version). Check the v0.3.8 tag when
  it is released; if Cargo.toml says 0.3.8, raise _online_release_default in online/CMakeLists.txt before the release build.
- Checks: ctest 258 / 258 (online_net_tests: digests vs Python hmac, the Rust SMBIOS / placeholder cases, this PC's 2 IDs pass the
  server's flaw check, Hello bytes). RUN: local skate2-server from 0d9c701 with the release key: the new probe signs in ("signed in
  as ProbeNew ... 2 hardware IDs"); main's protocol-19 probe is refused (code 1). Not run: a game (hidden or real) online on it.
- State: merged into CE main (fast-forward to 7e061d4f; main ctest 259 / 259), not pushed; release playtest on hold for the user's
  additions (2026-12-16). A protocol-20 build cannot join the CURRENT official server (19) until
  Wispp updates it, so release it when the server switches.

GITHUB MAIN 426b88fc MERGED (2026-12-16, CE main 128ae54a; user: "Pull them in"): Drifty's No Board Magnetism (Mods > Other) and
  Trick Packs (tricks .sce) + Impossibles converter. HANDOFF conflict only, both sides kept. Main-checkout ctest 259 / 259. GitHub
  release v.0.3.1 = build 280748 (the user, 2026-12-15): the next Discord notes start from 280748. Not in a playtest; not pushed.

PLAYTEST 280748 (2026-12-15, CE main 9d49bad4; asked by bug shi on the user's word "merge into main then tell main to rebuild
  playtest"): adds skate2-hud-popups (b9bf781e, CE New Mods, user: "Merge it") and manual-maps-online (9d49bad4, Rock Blocks
  (Manual) online; Planter Madness / Grinds of Destiny (Manual) removed) to 433026. Main-checkout ctest 259 / 259 at 9d49bad4 (the
  first compile of the removal); make_test_folder build 280748 (launcher pytest 276 passed); .sig valid (both exes match);
  hidden smoke exit 0, SHUTDOWN clean presented=600, validation_messages=0. Discord notes build-dist\discord-280748.md (since
  844859 = v.0.3.0); 433026's notes / .sig removed from build-dist (copies in the shared notes folder). Not pushed.

MANUAL MAPS ONLINE (2026-12-15, branch `manual-maps-online` from CE main d8293bf8, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip;
  user: "if you add a challenge to party play add it to online bro"). Details: research/ONLINE.md "The (Manual) Spot Battles online".
- Rock Blocks (Manual) is an online game (CE-only key "skate3-native/ots_indu_02_ol~manual"), listed on the Online Challenge Map
  beside Rock Blocks, which reads "(Revert)" (same key as before). The round runs the game with manuals on.
- REMOVED (user: "only do rock blocks the planter madness and grinds of destiny dont need adding remove those from the game"):
  Planter Madness / Grinds of Destiny (Manual), in Party Play and online (kManualVariants = Rock Blocks only); their rows are
  plain again. Not rerun after the removal (user: "dont text" = don't test).
- Test aids for the user's art (research/BUGFIX_NOV30.md): SKATE3_DUMP_UI_TEXTURES also on Edit Skaters; SKATE3_HIDE_UI_TEXTURES.
  Sent the user the Edit Skaters card without stars / lighter bar (side-session notes edit-skaters-card-bg-4k.png); waiting for
  their edit (then it goes in game like other_panel.png).
- Checks: two hidden games on a local server (Manual round: listed, joined, manuals keep, demo / PB name; plain: Revert, manuals do
  not keep); map shots of the rows (with all three then). ctest 258 / 258 before the removal.
- State: merged into CE main on the user's word ("merge into main then tell main to rebuild playtest"); not pushed.

PLAYTEST 433026 (2026-12-15, CE main e8c182e7; user: "pulldown driiftys changes and then rebuild the playtest, remove the old
  discord notes and sig and make some new ones"):
- Merged for it: origin/main ca95fb96 (Drifty: Skate 2 places online, a turn ends after the turn player's bail). Conflicts:
  HANDOFF (both sides kept) and online_challenge.hpp local_frame (CE's RunTimerCut + Drifty's scoreless_frame). Still NOT
  merged: shader-rewrite (HELD).
- Checks: main-checkout ctest 259 / 259; make_test_folder build 433026 (launcher pytest 276 passed); .sig valid (both exes
  match); hidden smoke exit 0, SHUTDOWN clean presented=600, validation_messages=0. Discord notes build-dist\discord-433026.md
  (since 844859 = v.0.3.0); 880260's notes and .sig removed from build-dist (copies in the shared notes folder). Not pushed.

PLAYTEST 880260 (2026-12-15, CE main 3dbc1cae; user: "make sure everythings in main par the performance shi and rebuild playtest"):
- Merged for it: manual-map-spots (ff 4168ab49), pop-capture (01d7199d: Go To Marker return one tick later + pop recorder tools),
  origin/main adf5d71c (3dbc1cae: No Invisible Walls, Online Free Roam, LB + B spectating, Sun / God Rays Lighting page). HANDOFF
  conflicts only, both sides kept. NOT merged: shader-rewrite (HELD). pop-hunt / render-pass-dump stay out (research / kept).
- Checks: main-checkout ctest 259 / 259; make_test_folder build 880260 (launcher pytest 276 passed); .sig valid (both exes
  match); hidden smoke exit 0, SHUTDOWN clean, validation_messages=0. Discord notes build-dist\discord-880260.md (since 844859 =
  v.0.3.0). Not pushed (GitHub main adf5d71c).

MANUAL MAP SPOTS (2026-12-15, branch `manual-map-spots` from CE main 36868e4b, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user:
  "check what maps are revert maps that spawn the players in the spawning box and make it a "manual map""). Details:
  research/PARTY_PLAY.md section 34.
- Scan: six revert Spot Battles spawn player 1 inside a manual box (Planter Madness, Grinds of Destiny, Rock Blocks: the spot box;
  Park This, Splitter, Concrete Playground: another box, which the per-turn reset does not touch: INFERRED no red-manual quirk).
- Party Play rows "Planter Madness (Manual)" and "Grinds of Destiny (Manual)" added like Rock Blocks (Manual); their plain rows are
  titled "... (Revert)". challenge_lab --spatial prints the manual boxes too.
- Checks: hidden two-player games on DownTown / Industrial (both Manual rows full games, both Revert rows short); ctest 258 / 258.
- State: MERGED into CE main (fast-forward to 4168ab49) on the user's word ("make sure everythings in main par the performance shi and rebuild playtest", CE main session, 2026-12-15). In playtest 880260. Not pushed.
HOST OPTIONS ANYWHERE + COPY LOBBY CODE (2026-12-15, branch `host-options-anywhere` from CE main 9371383a, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "Make it so when you click lobby code in host options copy it to clipboard, also make it
  so host options is always available even in a challenge"). Details: research/ONLINE.md "Lobby codes and the session list".
- Host Actions' lobby code line: A copies it to the clipboard, the line reads "- Copied" while the menu is up. The host's in-round
  Multiplayer column has Host Actions (Make Session Public / Private + the code) above the quit rows.
- Checks: two hidden games on a local server, mid-round: copy (clipboard held the code), privacy change heard by both. ctest 258 / 258.
- State: MERGED into CE main 86e630e5 on the user's word ("put it in main", bug shi session, 2026-12-15; fast-forward from 9371383a;
  main-checkout ctest 259 / 259). Not pushed; not in playtest 844859.
SKATE 2 HUD BIG-TRICK POPUPS (2026-12-15, branch `skate2-hud-popups` from CE main d8293bf8, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods;
  user: "the skate 2 ui, when it has like the tricks in a sequence it just says undefined"). Details: research/modding/HUD_STYLE.md
  "Big-trick popups".
- Skate 2's trickdisplay2 writes its popup text itself from 9 facts an entry; it was given Skate 3's [on, text] pairs and had no
  word natives, so "Tricks in Sequence 5" / "Manual Distance" / "Over: Pedestrian" read "undefined". score_feed publishes
  context_tricks_skate2; TrickDisplayScreen answers the enums, GetLocalizedFormatString, GetLocaleText and a '#'-led distance.
- Checks: mods_builtin with SKATE2_DATA (the movie writes "Tricks in Sequence 5 | Over: Pedestrian"); hidden Skate 2 HUD run with a
  long manual: "Manual Distance 58.9 ft". ctest 258 / 258.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-15; fast-forward). Not pushed; not in a playtest.
SAVED SKATERS IN THE LAUNCHER (2026-12-15, branch `saved-skaters` from CE main d66f67ef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods;
  user: "make it so you can see swap/saved skaters in the launcher and export and import those saved skaters, if exported pack has
  custom shi pack the sce file into it too so the cosmetics transport"). Details: research/SKATER_SETUPS.md "The launcher's Saved
  Skaters page".
- Launcher page Saved Skaters (sidebar, every player): the profile's Swap Skater setups with their card photos; Export… writes a
  .sceskater (the setup + an .sce of each cosmetics pack of an item the skater wears); Import… installs / enables the packs and adds
  the setup as the next setup_NNN. Remove… (user: "Allow the user to remove a skater in the launcher too") asks, then sends the file
  to the Recycle Bin (where there is none, a second yes deletes it); its packs stay installed. Game side: --setup-packs (main.cpp) + skater_setup_custom_ids (skater_setups.cpp, tested).
- Checks: skater_setups_tests; launcher pytest 274 passed, 1 failed (test_cosmetic_builder fit-the-window: fails on CE main too, not
  this branch); end to end on test folder "Skate 3 Community Edition - Saved Skaters" (the user's data, untouched: a scratch launcher
  copy and profile) incl. the imported skater in Swap Skater wearing the transported pack. Not run: full ctest (at merge).
- State: MERGED into CE main with quick-change on the user's word ("Looks good merge into main", 2026-12-15): saved-skaters +
  quick-change + CE main afc66ea8 merged as a6044bf7 (+ this note); ctest 258 / 258; launcher pytest 275 passed (+ the fit-the-window
  failure CE main has too); Quick Change smoke-run on the merged build. Fast-forward. Not pushed; playtest not rebuilt.
QUICK CHANGE (2026-12-15, branch `quick-change` from CE main d66f67ef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "a quick
  change thing in the edit skater menu, where It pulls up like a overlay it only allows U to change your style stance posture trucks
  and wheels and gestures, no like clothing items", then with a photo of the team box: "Remove this box and shift the skater boxes up
  to make room").
- Edit Skaters menu: a last row "Quick Change" (after Swap Skater; TeamManagementScreen::quick_change). A opens Game Settings' own
  list as an overlay over the screen (PauseMenuHost::open_quick_change: host screen core:skater/quick, open_on + push_overlay, the
  Edit Skater Filter popup's pattern); B closes it. Rows = Edit Skater's riding rows in retail order and steps: Gesture Up / Right /
  Left / Down (Skate Style's 49..52), Stance, Style, Posture, then Trucks and Wheels sliders (tenths). No clothing.
- Each change saves the record as Finish does (CasSession::save_record: record.txt + SKATER.P slot 0, no save icon) and bumps
  quick_change_revision(); main.cpp applies it on the next tick as at spawn (truck, wheel hardness, set_customisation, gestures; the
  posture through its Play Begin latch) for the player's own skater only, and updates skater_setup so the next demo header has it.
  A demo history that crosses a change is tainted ("the riding set-up changed (Quick Change)"); not recorded as a mid-run change.
- Edit Skaters layout: the team header (mContent.mHeader: logo box + team name) hidden, mPlayerCards up 40 (81 -> 41) so four rows
  clear the button bar (fit_edit_menu). Y New Team Logo is gone too (user: "Remove the Y team logo"): Y does nothing, the bar's Y
  item (buttonHelp.mButton3 / mText3) is hidden. X New Team Name stays.
- PauseFrontEnd::render draws a pushed overlay last (screens_ sorts by name: GameSettings drew under MyCareerTeam).
- Checks (test folder "Skate 3 Community Edition - Quick Change", build 504143, now 819587, the user's data, scratch profile): every row stepped,
  saved, applied after the menu closed (QUICK_CHANGE applied, CAS_RECORD posture 2, history tainted); a second run spawned with the
  saved values; a stance changed live gives the same pose as a skater spawned in it. Shots: scratchpad quick\shots-q1, dev3.
  Not run: ctest (at merge), a change mid-trick, Party Play / online (the own-skater rule keeps a party pro unchanged).
- State: MERGED into CE main with saved-skaters (see SAVED SKATERS above) on the user's word ("Looks good merge into main", 2026-12-15): saved-skaters +
  quick-change + CE main afc66ea8 merged as a6044bf7 (+ this note); ctest 258 / 258; launcher pytest 275 passed (+ the fit-the-window
  failure CE main has too); Quick Change smoke-run on the merged build. Fast-forward. Not pushed; playtest not rebuilt.
MERGE-DEC15 MERGED: the three entries below (render-hud, edit-skater-online, rock-blocks-manual) are in CE main b8680190 on the
  user's word ("Merge all to main" in the Edit Skater session, 2026-12-15; fast-forward to merge-dec15; main-checkout ctest
  259 / 259). Not pushed; not in playtest 844859.

RENDER VIDEO: NO FPS COUNTER / NOW-PLAYING CARD; THE REPLAYED TIMER NO LONGER SEE-THROUGH (2026-12-15, branch `render-hud` from CE
  main d66f67ef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "dont show fps or media player in demo rendering", "timer is
  partially transparent in demo rendering or replay editor"). Details: research/DEMO_FILES.md, the section of that name.
- `PauseMenuHost::rendering_video` (set for a demo render) skips the FPS counter and the now-playing card (chyron).
- demo_hud.hpp `timer()`: `set_text(nullopt)` only when the timer shows text; before, every applied frame hid it and re-ran its
  intro (the faint first frame). Affects the Replay Editor's HUD row and online demos (a Party Play demo's timer is live).
- Checks: renders with fps_counter on (CE main: "242 FPS", here none); an online demo (local server) rendered by both exes: the
  white timer see-through on CE main, solid here. The card not seen in a test. Worktree ctest 258 / 258.

ONLINE: A LOBBY MOVE OR A ROUND'S LOAD PULLS THE PLAYER OUT OF EDIT SKATER (2026-12-15, branch `edit-skater-online` from CE main
  d66f67ef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "when someone's in edit skater and the map switches it bugs the
  whole lobby out, make it so if the lobby is gonna switch maps or start the challenge it pulls the client out of edit skater").
  Details: research/ONLINE.md "Pulled out of Edit Skater".
- Edit Skater up + the session's move or a round to load: Edit Skater's Finish without its question (CreateSkaterScreen::finish_now:
  saved, built, back into play, no crossbar). Session::configure keeps the move / loading round over the return from the set, so the
  world travels or loads the round then. The set's other screens (Free Play picker, Call / Swap Skater) are unchanged.
- Checks (local server, two hidden games): host moves to Rock Blocks -> client pulled out, both in the ots_indu_02_ol lobby;
  host starts The Kink -> client pulled out, round played by both (results 2 rows). Worktree ctest 258 / 258. Test aid:
  SKATE3_ONLINE_TEST_START=<seconds>.
- State: committed on the branch, NOT merged (needs the user's word). Not pushed. Separate from `rock-blocks-manual`.

ROCK BLOCKS (MANUAL) + WHY TU3'S ROCK BLOCKS IS A MANUAL MAP FOR THE RED PLAYER ONLY (2026-12-15, branch `rock-blocks-manual` from CE
  main d66f67ef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "rock blocks now player 1 it's a manual map ... player 2 it's
  revert map ... look at tu3 code", "It's whoever is "red" player", "add another version of rock blocks that's the opposite").
  Details: research/PARTY_PLAY.md section 33.
- TU3: cSequenceConnectorManager. Rock Blocks is a revert map (SetManualAndWalkAsConnector false) with its spot box listed in
  ManualWalkConnectInSpotVolumes: inside the box manuals connect, per player, by a count of boxes entered. Player 1 starts on the
  marker inside the box; the Spot Battle script's per-turn ResetTriggerVolumeState can lose that player's exit, leaving the count
  at 1 (manuals everywhere). The lost exit itself is INFERRED, not traced.
- CE: Party Play gets a second Spot Battle row "Rock Blocks (Manual)" (party_play_host.hpp kManualVariants, name
  "ots_indu_02_ol~manual"): Rock Blocks with manuals keeping the combo for every player, own title / PB key. Rock Blocks stays a
  revert map for everyone, its row now titled "Rock Blocks (Revert)". Not online (online keeps "Rock Blocks").
- Checks: hidden two-player Party Play game of the variant (six turns, leaderboard, clean); worktree ctest 258 / 258.
- State: committed on the branch, NOT merged (needs the user's word). Not pushed.

PLAYTEST 844859 (2026-12-14, user: "pulldown driftys changes then make playtest"): Drifty's GitHub main d111b180 (Sun Rays, God
  Rays, AGENTS.md) merged into CE main as bef5290a (HANDOFF conflict only, both sides kept); main-checkout ctest 259 / 259. Rebuilt
  in place from bef5290a: .sig verified; launcher pytest 271; smoke clean (University, 0 validation messages). Discord notes
  build-dist\discord-844859.md, changes since 245557 (V0.2.9, released 2026-12-14). NOT pushed: GitHub main is d111b180.

SMOKEY'S CHALLENGES END AT THE TIMER, NO 2 S (2026-12-14, branch `pack-timer-cut` from CE main 592c9d85, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "the custom smokey challenges make em so they, cut off when the timer finishes like skate 2
  challenges no extra 2 seconds"). Details: research/PARTY_PLAY.md section 29 "Challenge packs".
- Every challenge-pack game (`cc_`, Party Play and online, Spot Battle graph) ends each run at once where TU3 would start its 2.0 s
  window: missions skate2_challenge.cpp kTu3CutAtTimerSource over timerexpired + sequencecomplete, `cut_at_timer` on
  spot_battle_last_run_graph / spot_battle_online_graph; party_play_host.hpp and online_challenge.hpp pass it for `cc_` names.
  Retail and custom-map games keep the last-run window QOL.
- Checks: ctest spot_battle_last_run_window (now also the cut graphs: 60 x6), the same lab check on the Session Spot ots_dwtn_10_ol
  (1201 x6), hidden Party Play cc_s3cv_megapark (six turns of 1321 frames = 22 s, leaderboard reached). Not run: online with two games.
- State: MERGED into CE main 2901c14d on the user's word ("Yes, merge it" in the Edit Skater session, 2026-12-14; fast-forward;
  main-checkout ctest 259 / 259). Not pushed; playtest not rebuilt.

CFSS IMPORTER: A PAINTED FACE NO LONGER FAILS THE WHOLE IMPORT (2026-12-14, branch `cfss-face` from CE main e05fb881, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user, with Dru's BalenciAdidasxCD.cfss: "why dont this work bro").
- The package's 7 textures: shirt, cargo pants, shoes, deck, a painted face (head_mesh's diffuse 0x2c7f3818001714c8), and the
  pants' and shoes' normal maps. The importer made a pack item on head_mesh; apply_custom_cosmetics never takes a head (Rostral) as
  an item, so the self-check threw "the game does not take the pack's item on 0x9461df2eb3d482dc" and nothing was imported.
- Now a texture only heads use is skipped ("is a face: custom faces cannot be imported yet"); the not-diffuse skip says normal maps
  are not imported. Checked with the file (dev exe, scratch profile): "imported 4 item(s) from 7 texture(s) ... wearing 4 of them".
- Not done: custom faces (a head item would need apply_packs to take Rostral items; the PS3 swap replaced the face texture of the
  head variant the skater wears). Not run in the game: the setup's look in Swap Skater.
- State: MERGED into CE main 818a6d05 on the user's word ("ye merge it" in the Edit Skater session, 2026-12-14; fast-forward;
  main-checkout ctest 259 / 259). Not pushed; playtest not rebuilt.

PLAYTEST 245557 (2026-12-14, user: "rebuild playtest"): rebuilt in place from CE main 5d86e663 (ctest 259 / 259 at f7e526fc; .sig
  verified; launcher pytest 271; smoke clean, University). Discord notes build-dist\discord-245557.md, changes since 875419 (v.0.2.7,
  released 2026-12-13). NOT pushed: GitHub main is still 1bc7ae2d.

EDIT SKATER: THE OTHER GENDER'S SKATER NO LONGER LOST; TWO SAVED-SKATER (SWAP SKATER) FIXES (2026-12-14, branch `gender-closet-2` from
  CE main e9009df5, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user, from testers: "it still fully resets your skater if you
  haven't been on the other gender for awhile and saved skaters still seems a bit buggy but I can't really explain it").
  Details: research/CREATE_A_SKATER.md "Still lost three ways".
- The closet (the other gender's outfit, 2026-12-10 entry below) was still lost three ways, read from the code: Swap Skater dropped
  it on purpose; Customize Teammate emptied the in-memory closet and the player's next Finish removed the file; and the file was
  beside record_path, which in a player's install is gamedata\cache\files (the working folder), not their save.
- Now: closet-male.txt / closet-female.txt are beside the profile save (an older build's file is read once and moved);
  CasSession::load_closet fills an empty entry (ensure_loaded, back at slot 0, before a swap, before a gender switch); save_closet
  never removes the other gender's file; swap_in keeps the closet and a swapped-in skater of the other gender stores the one worn.
- Saved skaters (a read-only review listed nine candidates; these two were checked in the code and fixed):
  a setup wearing an item of a cosmetics pack that is off or gone previewed and swapped in with that slot bare
  (default_unloaded_foreign only knew other games' items: now the slot's default, a pack wear style its own-shape variant); and a
  swap whose model build failed wrote custom.profile.txt first, so every later start played the OLD model as the new skater
  (launch_player_skater trusts that text): the text is written only after the build.
- Seen, not fixed (same review, not verified further): a setup without a card photo (CFSS imports, older setups) leaves the last
  skater's photo on the card, and a setup saved then copies it; Finish after swapping in a setup with an item of a game that is
  not set up writes the default part into the save; setups do not keep morph zones 19 / 20 or a hex eyebrow / facial hair
  colour; a setup name with non-ASCII letters is mangled on "Save Current Skater Here".
- Checks: memcard_save_tests by hand with `--cas <skate 3 cpp>\private\menu\cas --cas-db <cas_db xml>` (ctest's run passes neither,
  so the session part does not run there): "closet: kept through an emptied closet, a swap, and swaps between genders",
  "setups: an unloaded pack item's slot takes the default part". ctest 258 / 258. A hidden Edit Skater run switched male ->
  female -> male (no Finish). NOT run in the game: Swap Skater, Finish, Customize Teammate.
- State: MERGED into CE main f7e526fc on the user's word ("Yes, merge it" in the Edit Skater session, 2026-12-14; fast-forward;
  main-checkout ctest 259 / 259). Not pushed; playtest not rebuilt; skate 3 cpp port undecided. Test folder
  `.TESTING BUILDS\Skate 3 Community Edition - Gender and Saved Skaters` (build 497342, the user's
  game data). The 2026-12-10 closet fix went into skate 3 cpp too: this one is not ported.
PERFORMANCE MODE: EDIT SKATER'S COLOURS ON THE PLAIN PATH, THE CHEAP WAY (2026-12-14, branch `perf-char-colours` from CE main 0a484e0e,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-perf-colours; the 2026-12-09 "Seen, not fixed" line; user: "bugs that left unchased go for
  it", then "Cheap, cause +27 is mad").
- Cause: Performance Mode's plain path drew characters from the mesh's material texture (the default part's) with no dye: the user's
  light skin came out dark brown. The dyes (i_modulateColor1/2), masks, stamps and tattoos are applied only in the programs.
- Fix (map.frag, generate_character_shader.py s3_native_dye_register): a plain character pixel takes its part's own diffuse
  (bank role 0; the material's alpha kept for hair's cut) x sqrt(its program's i_modulateColor1) x the whole-item tint (word 14).
  shortcut in the code: no masks / stamps / tattoos / hair highlight. The programs path (exact) cost +0.27 ms: refused by the user.
- Checked: ctest 258 / 258 (fresh tree; main 259); test_generate_character_shader 6 / 6 (new dispatch test). Hidden 1440p University
  spawn, the user's skater, old / new exe by turns: skin in the user's tone, close to normal mode but flatter (scratchpad
  perfcol\perf_dye_compare.jpg); the skater span 40-53 -> 46-53 us. research/PERFORMANCE.md 9.
- State: MERGED into CE main 01a3fe38 on the user's word ("Merge it", 2026-12-14; fast-forward; main-checkout ctest 259 / 259). Not
  pushed; playtest not rebuilt. Test folder `.TESTING BUILDS\Skate 3 Community Edition - Perf Mode Colours` (build 374561, the
  user's game data copied in).

LAUNCHER: IMPORT SEVERAL .SCE FILES; DROP THEM ON THE WINDOW WITH AN OVERLAY (2026-12-14, branch `multi-sce-import` from CE main
  b3989fe4, worktree ..\.CLAUDE WORKSPACES\skate3-ce-multi-sce; user: "make it so multi sce file import works and that i can drag into
  the window when on mods folder, it shows like overlay when dragging in showing drop files here to install").
- Import SCE takes many files (getOpenFileNames). Installs run one at a time through a queue (main_window.py _install_mods /
  _install_next: they share the mods folder and the profile); files dropped while one installs join it; the button counts what is
  left; a failed file says its name and the rest go on; No on "Replace installed mod" skips that file. Dropping .sce / .zip / mod
  folders anywhere on the window (as before) now shows a "Drop files here to install" overlay (QLabel #dropOverlay, dashed accent).
- Checked: launcher pytest 268 / 268 (two new in test_mods_ui.py: picker with two files + cancel; a drop of three packages and a
  .txt shows the overlay, hides it on drop, installs all three). Not seen by eye: the overlay's look.
- State: MERGED into CE main 58806154 on the user's word ("Merge it", 2026-12-14; fast-forward, CE main cdec73c0 merged into the
  branch first, HANDOFF both kept). Launcher pytest 271 / 271 on main. Not pushed; playtest not rebuilt. Test folder
  `.TESTING BUILDS\Skate 3 Community Edition - Multi SCE Import` (game = playtest 875419's exe, the branch's launcher, the user's data).
CFSS IMPORTER (2026-12-14, branch `cfss-importer` from CE main b3989fe4, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "launcher
  mod this time, have a new tab call it cfss importer ... reads all the textures in this, make them into custom cosmetics, and then make
  swap skater that is the skater in the save file with the same name as the cfss file"; "always do player 1"; "some are dxt 1").
- A .cfss (the user's old RPCS3 skater package) is a zip: config.json, skater.png, ALIAS_SKATER/SKATER.P (PS3 profile save),
  CHARACTER_TEXTURES/0x<id>.psg (PS3 RW4 textures named by the Create-A-Skater texture id they replace).
- Launcher: CFSS Importer tab for every player (gui/cfss_importer_page.py, backend/cfss.py): unzips (size cap, zipfile's path cleaning),
  runs `skate 3.exe --hidden --import-cfss FOLDER NAME PACK_OUT --export-report FILE`, adds config.json's desc to the pack, installs
  and enables it (_install_built_pack). Test: launcher/tests/test_cfss.py.
- Game: assets/cfss_import.cpp. Textures via decode_rps3_textures (DXT1/3/5, linear A8R8G8B8; swizzled ARGB not read); each on the
  items whose LOD 0 variant has it as the diffuse map, the one player 1 wears (else the first listed); pack id cfss_<name>, item key
  0x<texture>_0x<model>. Player 1 (CAC slot 0, as read by ProfileSave: PS3 saves read as they are) -> setup <name> in
  <profile>\Skater Setups (same name replaced), worn parts + their tints / graphics switched to the items' materials
  (custom_cosmetic_material_id, now shared with apply_custom_cosmetics). A worn shop variant matches through its AlternateMaterialName
  partner (the variant the game draws): the user's deck is black1 (0x000044e1...) drawn as black_dirty1 (0x000044e2...), whose
  texture the cfss replaces. Self-check: the written pack is run through the game's own reader + apply_custom_cosmetics and every
  setup material must resolve.
- Checked with the user's SKATE.cfss (dev exe, scratch profile / cosmetics): "2 item(s) from 2 texture(s) in pack cfss_skate; Swap
  Skater 'SKATE' (setup_001) wearing 2 of them" (skateboard_stampable, sweater_pullover_male); a second import replaced setup_001.
  Both PNGs match the retail templates' layouts. Hidden Swap Skater run: pack loaded, setup previewed (yellow sweater, circle logo on
  the front, as the cfss's skater.png) and swapped in. --cosmetic-preview: the deck item draws blue (the cfss graphic; retail black).
  User (on the first preview): "your missing the board". That preview was before the AlternateMaterialName match (the setup still
  wore the retail black_dirty deck); the set's preview already puts a setup's own board banks on the held board
  (rebuild_live_upload). After the fix the preview holds the cfss deck (preview-only run, no swap; notes
  cfss-swap-skater-preview-board.png). No code change for it.
  Launcher pytest 269. NOT checked: the launcher tab clicked by hand with a built launcher.exe, the deck on the swapped skater in
  the world, --cosmetic-thumbnail (drew nothing for both items in the dev run).
- Side effect of the swap check: a dev run's swap writes private/cas/custom.* and record.txt, and this worktree's private/ is the CE
  checkout's (junction): those now hold the SKATE skater. custom.* rebuild from the untouched dev profile on the next dev start;
  record.txt's overlay only adds stacked rings / necklaces and matching colours, so the dev skater loads as its save; the old
  record.txt's own extras are lost. Test swaps in a test folder, not a dev run.
- State: MERGED into CE main on the user's word ("merge it", 2026-12-14): ctest 258/258 (-E world_query_candidate; long_paths_runtime_opens caught a plain recursive_directory_iterator, now skate3::io), launcher pytest 269. Not pushed.

DEC14 FIXES: SKATE 2 ROUND NEVER ENDS; RANDOM MAP "SOMEWHERE THIS GAME DOES NOT HAVE"; BACKPACK CRASH (2026-12-14, branch
  `dec14-fixes` from CE main 0b0bd296, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user on playtest 875419).
- Skate 2 round never finishes ("sometimes at the end of your skate 2 round, your round just doesnt finish"): 060c0abf's timer cut
  (run_timer_ran_out) read hud.timer, which StartTimer sets and nothing clears, so once a run's timer was removed every later
  unpinned stretch of that game counted as "past the timer". Online, local_frame then sent the held standing frame (no vote, no
  teleport-finished: standing_frame clears both) and the round waited for them. Now party_play::RunTimerCut: a cut only after the
  timer was seen running in this stretch; reset on pin / unpin, on the round's teleport of the local skater and on each load
  (online_challenge.hpp, party_play_host.hpp; the struct is in party_play_tweaks.hpp, checked in party_play_tweaks_tests). Checked:
  two hidden clients through the local keyed 0.3.7 server played Skate 2's Statue Spot Battle to its results and into the next
  round, the cut on at each timer's end and off at the pin. Not seen: a stuck round's log (none at hand), the old build side by side.
- Random map (user: "moved to a map where you dont have it but the user does have it seems to be limited to skate 2"): the user's own
  log has Select Random picking cc_s2cv_battery_bowl (Challenge Packs, at Skate 2 DLC Community Center); a pack / custom map game's
  key holds the pack, so a player without that pack gets "The host moved the game somewhere this game does not have" while having
  the map (the tester's log: no packs). Now the host's Move to Challenge random leaves out Challenge Packs and Custom Maps games
  while others are in the session (main.cpp online:random:); the joiner's line names packs / custom maps / DLC and logs the key.
- Cigarette smoke in the replay editor ("the smoke effect on cigarette doesn't follow the player in replay editor"): the card was
  placed only in the gameplay frame and the 30 Hz particle step, neither of which runs in the editor, so it stayed where the game
  left it. main.cpp cigarette_smoke::show now also runs after the replay editor's and the TAS view's pose. Checked: a hidden run with
  the user's skater opened the editor and scrubbed without errors; the camera (behind the head) never showed the smoke, so the
  card's place in the editor was not seen. Test folder refreshed: build 864310.
- Backpack crash ("when selecting backpack, it crashed a guys game"): NOT reproduced. Hidden Edit Skater runs wore Mike's backpack
  on male, female, Skate 2 body, Skate 1 body, with the CE props pack and the wired earbuds: no crash. foreign_cosmetics_tests now
  fits the backpack on every top / undershirt / arm (241): no crash, no part with indices past its points. Needs that player's
  last_run.log taken right after the crash (the next start overwrites it) and their skater's setup.
- State: MERGED into CE main on the user's word ("merge em both", 2026-12-14; fast-forward to 9c798244, then weather-tick's merge
  f78dc294 on top). Full ctest 259 / 259 on f78dc294. Not pushed; not in playtest 875419.

PLAYTEST 875419 (2026-12-13, user: "it works merge it all into main then rebuild playtest", relayed by the Edit Skater session and
  checked in its transcript): rebuilt in place from CE main 3b559593 (main-checkout ctest 259/259; .sig verified; smoke clean).
  Discord notes build-dist\discord-875419.md, changes since 645622 (v.0.2.5). NOT pushed: GitHub main is still 1bc7ae2d.

SKATE 2 DLC: SCHOOL AND PARKADE SPOT BATTLES HAD NO SCORING BOUNDARIES (2026-12-13, branch `skate2-dlc-volumes` from CE main d44d0441,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "did we ever fix the skate 2 dlcs maps not having scoring boundaries" / "some work
  its the school ones that dont").
- Cause: those battles keep their volumes (boundary, scoring boundary, spot) in the DLC world's own Sim stream (pack vault
  "DLC_School|f_1x_21_ots_sch_front_DLC_scoringboundary|0x0008017003e38706"; no mission folder of theirs in skate1_classic_xbox2.big,
  unlike Community Center's f_1x_41..45_ots_comm); the spatial index read mission folders only, so no trigger ever fired.
- Fix: skate2_party_play.hpp spatial() (Party Play and online Skate 2 rounds) also reads each DLC world's Sim trigger volumes
  (not San Vanelona's: big, and its games all have mission folders). Party Play logs "Skate 2 volumes: N of M found" and each missing one.
- Checked (hidden Party Play via --party-play, which does not travel): 31 volumes from DLC world streams; School Front, Parkade Roof,
  Community Center Pool: 2 of 2 found; School S.K.A.T.E. 3 of 3 (no arena outline item). NOT RUN: a School battle played by hand.
- Also on this branch (user: "Yes, add it"): a tester's log (build 645622) ended "Vulkan: vkCreateInstance failed (VkResult -3)", the
  message box's only text. vk_renderer.cpp now throws a plain message there (driver from NVIDIA / AMD / Intel, close overlays, no
  Remote Desktop / VM, no pre-Vulkan cards). Checked: a hidden run with VK_DRIVER_FILES pointing nowhere printed it (VkResult -9).
  ALL_BUILD + ctest -E world_query_candidate 258/258.
- State: MERGED into CE main 9e6e2c8d on the user's word after testing ("it works merge it all into main then rebuild playtest",
  2026-12-13). Not pushed.

WATER SHADER OFF: THE SEA WHITE AFTER A MAP SWITCH; CLOTH AND PROPS AFTER A JUMP (2026-12-13, branch `cloth-jump` from CE
  main c50ba699, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user on playtest 744847, through the main session: "see is still white on
  this build" (Port Carverton waterfront, sunset sky); and, with a picture of long spikes off the skater in a Fun Track demo: "when
  loading a demo it sometimes does this with all physics items, seems to happen more when loading a demo from another map").
- Sea (user, test folder build 751171: "nope still doing it, it happens when you switch the water off, then switch map and switch
  back"): main.cpp set options.retail_water (the water PCA tables) inside the once-a-session TU3 image block; `options` is made per
  run, so after a map switch the path was empty, has_water false, every ocean_defaultPS / still-water material unsupported and drawn
  as the white stand-in (the overhaul's ocean painted over it while Water Shader was on). Now set on every run. (A first try made
  the water programs read the live cube with Water Shader off: wrong cause, reverted; they read their own cubes as before.)
- Cloth (assets/src/ropa.cpp SkaterCloth::apply): a reset snapped the particles to the LAST STEP's drivers, and a body that jumped
  (a demo shown elsewhere, a scrub, a teleport) left those at the old place, so the next steps pulled every free particle from there
  (rope parts: earbud wires, chains, hold only their neighbours' averaged offset). Now a driver more than 2 m + 0.5 m per stepped tick
  from the last step makes it a reset onto the drivers where the body is now. ropa_tests: a 100 m jump (both clock paths) keeps the
  shirt within 3 cm (the shirt is tethered, it held before too: the test is a guard, not a reproduction).
- Props (main.cpp dropper_live): move_in_place / the fade path wrote a moved prop over the last upload's ranges by prop index without
  checking that upload was for this map and this many props (Load Demo travels to another map without a full reload): now
  uploaded_map + the prop count must match, else a full upload.
- Not reproduced: hidden runs (Load Demo of the Fun Track demo from San Van, world_dmos on, the user's skater with its 3 cloth parts,
  SKATE3_ROPA_TRACE; then leaving the editor) never stretched (cloth worst 7 cm; the cloth does not step while the editor is open).
  The travel case did not open the editor in the hidden test layout ("this is not its map"). Build: ctest 258/258 (before the sea
  line); not checked by hand. No hidden runs after the user's report (they were playing).
- State: MERGED into CE main d44d0441 on the user's word after testing build 962237 ("works now merge it", 2026-12-13); CE main
  merged into the branch first (7e29f027), ctest 258/258. Not pushed.

SPRAY, SPLASHES, TRACKS AND PRINTS IN THE REPLAY EDITOR (2026-12-14, branch `weather-tick` fast-forwarded to CE main 0b0bd296,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather-tick; user: "The water/snow effects off the wheels and feet don't show up in
  replay editor"). Details: research/modding/WEATHER.md "The board and feet too".
- The editor gave the weather the held game's board and feet. Now main.cpp keeps each history tick's wheels and feet
  (render::WeatherReplayInputs, stamped like the recording, as many ticks as it keeps) and the editor feeds the tick on screen's
  (EditorHost::shown_at) to WeatherSystem::board / feet; the editor's weather step is the playhead's move (paused: the spray holds).
- Not for a loaded demo's track (nothing kept for it). The drops themselves are random, not per tick.
- Checked: ctest weather_system (new: replay inputs blend / gaps / nearer flags / re-run / cap; paused spray holds). Hidden rain 10
  University, two pushes, Instant Replay LT back / RT forward / paused, SKATE3_WEATHER_SPRAY=1: the replayed wheels every editor
  frame, up to ~260 drops playing forward, drops unchanged over 293 paused frames; validation 0. Not looked at by eye.
- State: MERGED into CE main f78dc294 on the user's word ("merge em both", 2026-12-14; merge commit on top of dec14-fixes).
  Full ctest 259 / 259 on the merge. Not pushed; not in playtest 875419.

LIGHTNING IN REPLAYS: THE STRIKES FOLLOW THE TICK ON SCREEN TOO (2026-12-13, branch `weather-tick` fast-forwarded to CE main
  c50ba699, worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather-tick; user: "the random like thunderbolts in the sky dont show up in
  replays"). Details: research/modding/WEATHER.md "The clock is the tick on screen".
- The strikes came from the weather's own random numbers on the frame's seconds, so a replay never showed them. Now
  WeatherSystem::clock (main.cpp: the same weather_time the shaders get) picks them: each 3 s slot of the clock holds a strike or
  none, and everything about it comes from the slot's number (splitmix64), so the same tick shows the same flash and bolt live and
  in the editor, paused or scrubbed. Thunder plays only while the clock runs forward (not paused / scrubbed / rewound).
- Checked: ctest weather_system (new: a replay played back to front gives the same flash / bolt at every tick, paused on a bolt it
  stays lit, no thunder backwards, the 20-minute wrap). No hidden run (the user was playing). Not checked by eye in the editor.
- State: MERGED into CE main 58d00ad7 on the user's word ("Yes, merge it", 2026-12-13; fast-forward of weather-tick). Full ctest
  259 / 259 on the merged tree. Not pushed; not in playtest 744847.

NO OBJECT DROPPER IN PARTY PLAY (2026-12-13, branch `pp-no-dropper` from CE main 1bc7ae2d, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip;
  user: "object dropper shouldnt be allowed in party play, idk why its on").
- Online games already had none (main.cpp, 2026-11-17): the quick menu's Object Dropper row hidden, LB + B refused, an open one
  closed, a waiting flow-122 entry dropped. Party Play rounds now take the same path: main.cpp dropper_banned() = an online game
  or party->running().
- Checked: hidden Party Play ots_univ_01_ol with --dropper-open-at 400: "DROPPER not available in an online game or Party Play";
  free skate on University with the same hook still opens it (WORLD_SPAWNER PushState(55)). Not checked by hand.
- State: MERGED into CE main 92d1fe80 on the user's word ("merge into main after main sessions done with playtest this can go in
  the next build", 2026-12-13), after playtest 744847. Not pushed; not in a playtest yet.
IMPOSSIBLES TRICK PACK: TRICK PACKS (`tricks` .sce) AND THE USER'S RIPPED IMPOSSIBLES (2026-12-16, branch `claude/impossible-mod-02dab5`
  from main 459d1324; user: "can u find my impossible animations i ripped", "port the trick into the game", "all of the imposibles /
  i want it to be a s3ce mod / sce"). Details: research/TRICK_MOD.md; docs/MODDING.md "Trick packs".
- New mod type `tricks` and built-in mod Trick Packs (`trick_packs`, on by default; off online). A pack adds flick tricks whose clips
  are twins of a stock trick's ("IMPO_B_KICKFLIP_IN_G"); its patterns are matched only while its modifier is held (every circle is a
  stock pop shuvit first), published as a stock flick so mirroring / nollie / holds / dark catch / underflip work.
- `tools/trick_mod`: the dingo (skate. 2024) clip reader, the retarget onto Skate 3's rig (136 clips: impossible, front foot,
  nollie, nollie back foot; 17 kickflip-family slots x low/high) and make_pack.py. The rip and the built .sce are NOT committed.
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (anim_input_unit "trick packs", mods_builtin); launcher tests/test_tricks.py + test_challenges.py 20 passed; the .sce
  inspects and installs through backend Services (no warnings). Hidden University runs (LB held): each of the four fires from its
  circle, wraps and lands with its name ("Front Foot Impossible", "Nollie Back Foot Impossible"); held = "Double Impossible"; no
  pack, or the pack without LB: the same circle is retail's Pop Shuvit and a kickflip is a Kickflip.
- Not checked: by hand with a pad, triples / dark catch / underflip / switch and fakie in a run, the uflip end pose, goofy.
- Open: late impossibles, from-grind impossibles and the rip's mid height not converted; HUD names English only; no flick pictures.
- Hidden runs with --record: G:\Skate 3 recomp\tmp_impossibles_runs (deleted after).

NO BOARD MAGNETISM TOGGLE (MODS > OTHER) (2026-12-15, branch `no-board-magnetism` from main ca95fb96, worktree
  .claude/worktrees/no-board-magnetism; user: "can u make a togleable mod in other to stop all magnitisation to jumping on your board").
  Details: research/MOUNT_STANCE.md "No Board Magnetism".
- The magnet is RETAIL: LandingOnDeckManager::assist 82D78D30 bends an on-foot jump onto the deck (up to 3.5 m/s change) -> 503.
  No HOST assist is active. Y (board retrieval) and the in-air Y hand-back are presses, kept.
- `no_board_magnetism` / `--no-board-magnetism`, off by default; off online and in a played demo. On: `finish_air` passes the
  existing `require_deck_intercept`: the catch only when the jump's own arc comes down within 0.5 m of the deck. Off = retail.
- Checked: build/game Release (clean, no warnings); ctest -E world_query_candidate 257/257 (offboard_deck_catch, playtest_config_exposure);
  hidden University A/B: jump 0.54 m beside the board, off = 503 and riding, on = lands on foot, Y gets on; 0.46 m caught both ways.
- Not checked: by hand, the menu row in a run, the launcher's tests (no pytest), running jumps at speed.
- Hidden runs with --record write ~3 GB each: put them on G:, not the C: temp folder (filled C: once).
- State: committed on the branch; not merged, not pushed, no test folder.

SKATE 2 PLACES ONLINE: A TURN NEVER ENDED AFTER A BAIL (NO TIMER, "INFINITE TIME") (2026-12-15, branch `claude/s2-turn-stall-0139cc`
  from main adf5d71c; user: "the game can get stalled at the end of a players run and not switch to the next player", "Happened on a
  few skate 2 maps not just one"). Details: research/ONLINE.md "Skate 2 places: the turn that never ended".
- Cause (every Skate 2 place's Own the Spot, not one map): Skate 2's own `challenge_running` `wipeout` handler removes the run
  timer at the turn player's bail and the turn ends at its `wipeoutover`. The Dec 13 timer cut (060c0abf) read the removed timer
  as "ran out" and from then sent `standing_frame` of the bail's first frame, which clears `hom_bail_completed`: no game of the
  round (Skate 2 port players too) ever got `wipeoutover`.
- Fix: the cut sends the live facts minus scoring (`net::scoreless_frame`, online/facts.cpp; online_challenge.hpp local_frame).
  No extra script timeout: these rounds are shared with Skate 2 port players, who would not run it (split round); the 4 s
  bail limit already ends every bail, and its end now reaches everyone.
- Checked: build/game Release (clean), ctest -E world_query_candidate 257/257; online_net_tests: the stall case (held facts never
  end the bail), the cut's bail end and teleport reach the other games, a cut line still scores nothing.
- RUN live (two hidden clients, local 0.3.7 skate2-server built with a throwaway key, --online-start 10, SKATE3_ONLINE_TEST_BAIL=1500
  on both = a bail in turn 1): BEFORE the fix, f_1a_01_ots_pj01_books stalled: "run timer ran out" at the bail, then no state change
  until the bailing game quit (the other game's turn ended at round tick 23505, by playerdisconnected). AFTER, f_1a_01_ots_pj01_books
  and f_1a_02_ots_wf01_artstructure_ol: the bailed turn ends at @1770, then 6 turns, 3 rounds, "Challenge Complete!" (the second
  map went on into its next game), both games on the same ticks.
- build/game's SKATE3_ONLINE_KEY_DIR is back to local/online (reconfigured; deck_viewer not rebuilt since: rebuild before using it).
- Not checked: a real pad, a Skate 2 port player in the round, S.K.A.T.E. / Hall of Meat on Skate 2 places, the official server.
- The user's last_run.log had no such stall (a Skate 3 spot on Skate 2's script, quit 1 s after a bail).
- State: on GitHub main ca95fb96 (Drifty); merged into CE main as e8c182e7 (user: "pulldown driiftys changes and then rebuild the
  playtest", 2026-12-15): local_frame keeps CE's RunTimerCut (one run's cut, updated every frame) with net::scoreless_frame.
  In playtest 433026.

ONLINE FREE ROAM TOGGLE: NO PLAY AREA IN ONLINE FREE SKATE (2026-12-14, branch `online-free-roam` on top of `spectate-lb-b`,
  same worktree; user: "can u get rid of the online bounds on the skate 3 map so u can go anywhere in said district").
  Details: research/ONLINE.md "Online Free Roam".
- Mods > Other "Online Free Roam" (`online_free_roam`, `--online-free-roam`), default off. Free skate only; Skate Out of Bounds
  and No Invisible Walls then work online there too. Rounds as before (held only until the round has placed the skater).
- Checked: build/game Release; ctest -E world_query_candidate 258/258; hidden clients on a local server (details in the note).
  build/game's key folder is back to local/online.
- Not checked: a real pad, Downtown online, custom / DLC / Skate 2 places, the official server.
- State: committed on the branch; not merged, not pushed, no test folder.

ONLINE SPECTATING: LB + B WATCHES THE NEXT PLAYER (2026-12-14, branch `spectate-lb-b` from main c4a0d994, worktree
  .CLAUDE WORKSPACES/skate3-ce-gfx2; user: "online to spectate it should be lb and b to scroll though and spectate people").
  Details: research/ONLINE.md "LB + B spectating".
- Online free skate (not in a round): LB + B starts spectating, again = next player (id order, wraps); B stops. The combo's B is
  hidden from the game until let go. Offline LB + B unchanged (object dropper).
- Checked: build/game Release; ctest -E world_query_candidate 258/258; three hidden clients on a local server with a
  throwaway key; offline scripted LB + B still opens the dropper. build/game's key folder is back to its default (local/online).
- Not checked: a real pad, a round, an online park, the official server.
- State: committed on the branch; not merged, not pushed, no test folder.

NO INVISIBLE WALLS TOGGLE (MODS > OTHER): DOWNTOWN'S UNDRAWN MAP-EDGE SLABS (2026-12-14, branch `no-invisible-walls` from main
  d111b180, worktree .CLAUDE WORKSPACES/skate3-ce-gfx2; user: "can u get rid of the invisible walls in the map they suck", "Map edges").
- Cause: 100 closed boxes in DownTown's static collision (2182 triangles, 3.4 m thick, 29 to 53 m high) with packed surface 0x300
  (physics 6 = out of bounds, no sound material) and nothing drawn on them, ringing the map; every one crosses open ground. A bail
  against one is a material-6 contact, so State69 teleports the skater back. Retail data, not a port bug.
- Only Downtown has them of the ten disc maps. University and Industrial: no steep undrawn collision over ~1.6 m from something drawn
  (but University's 403 m2 slope at -517..-411, -1172..-1163); their edges are out-of-bounds ground = Skate Out of Bounds. DLC not checked.
- Fix: `invisible_wall_triangles` (collision.hpp): a connected piece of 0x300 whose sides outweigh its top and bottom. A floor never
  counts (Industrial's 9.8 km2 under the map, the Industrial skate park's flat roof box). `invisible_walls_off`, set each tick,
  leaves them out of CollisionWorld's queries and the off-board BoardWorld's. `no_invisible_walls`, `--no-invisible-walls`, off by
  default; off in an online game and a played round, as Skate Out of Bounds. Not recorded in a demo (nor is that one).
- Past the walls (6212 sampled spots): ground at about the same height nearly everywhere; 38% of it is out-of-bounds ground that
  still teleports back unless Skate Out of Bounds is on; under 3% has no ground (the fall's normal respawn).
- Checked (build/game Release, clean build): ctest -E world_query_candidate 258/258 (new cases in collision_contracts and
  board_world_split); hidden Downtown runs, off / on: pushing from -263.8,-94.4 facing -Z stops at z -107.3 / rides on to -131.9;
  walking at -347.5,-2 facing +Z hits the wall, bails and is teleported / walks on to z 21. Menu page seen in a hidden run.
- Not checked: by hand, an online game or a round with it on, the launcher's tests (no pytest on this PC; only a title was added).
- The two hud_colour test targets got /bigobj (they sat at the object format's section limit).
- State: committed on the branch; not merged, not pushed, no test folder.

GRAPHICS OVERHAUL: GOD RAYS (2026-12-14, branch `claude/festive-payne-b078ae` on top of `sun-rays`; user: "i also want like godrays
  peaking through like trees or something", "make the rays change with the atmospheric colour", "push to main when done"). Details and
  costs: research/modding/ATMOSPHERE.md "God Rays".
- Lighting page (was Sky & Fog; user 2026-12-14, Sun Rays' rows too): God Rays (Off by default), God Ray Strength 1..10 (5). Shafts in the air past trees and buildings, also with the sun off
  the screen: a half-size march through a sun shadow map of its own (retail shadow passes untouched); the colour follows the atmosphere.
- Checks: build/game Release; ctest -E world_query_candidate 257/257; hidden University shots with the user's sky and fog; off = no pass,
  picture within the run-to-run noise of the parent build; on 0.51..0.62 ms at 1440p on the 3070.
- Not checked: by hand or in motion (the shadow map's redraw as the camera crosses an 8 m cell), the retail sky, a night sky, MSAA on,
  the replay editor (offscreen renders have no rays, as Sun Rays). Map casters only: no skater, props or Christmas trees. Faint where
  the sky is overcast and away from the sun.
- State: merged into CE main and pushed 2026-12-14 (user: "push to main when done"), with Sun Rays. No test folder.

GRAPHICS OVERHAUL: SUN RAYS (2026-12-14, branch `sun-rays` from local main 491e7fb0, worktree .CLAUDE WORKSPACES/skate3-ce-gfx2; user:
  "only sun rays get to it dont push anything yet", then "make the rays change with the atmospheric colour"). Details:
  research/modding/ATMOSPHERE.md "Sun Rays".
- Sky & Fog: Sun Rays (Off by default), Ray Strength 1..10 (5); saved in storage.txt and, as optional keys, in presets. Screen-space
  shafts from the sun while it is in or near the picture; the colour is the sky's own there x Sun Temperature x Fog Colour.
- Shares the Depth of Field's half-size targets and passes (record_half_post). About 0.3 ms at 1440p on the 3070 (noisy clocks); off: no pass.
- Checks: build/game Release; ctest -E world_query_candidate 257/257 (then only Ray Strength's scale went 5 -> 7); hidden University shots with
  the user's sky, five tints, the retail sky, MSAA 4x + DOF (0 validation messages). Not checked: by hand, in motion, a clear-sun HDRI,
  a night sky, the weather's fade, the replay editor. Faint through a dense tree under the retail sky.
- State: merged and pushed with God Rays 2026-12-14 (user: "push to main when done"), no test folder. God rays (shafts with the sun off screen) are a separate branch on top of
  it, `claude/festive-payne-b078ae` (entry above).

DEC13-FIXES MERGED: the six entries below (DLC level-2 tables, Water Shader off sea, stretched limbs log, Skate 2 timer cut, grip,
  dark landing) are all in CE main 328026a6.
- State: MERGED into CE main 328026a6 (the whole dec13-fixes branch, with CE main 873c2eeb merged into it first: build OK,
  ctest -E world_query_candidate 258/258) on the user's word ("merge this into main first then tell main session to push and
  rebuild playtest", 2026-12-13). PUSHED: GitHub main ea347967..1bc7ae2d (93 commits, fast-forward; main-checkout ctest
  259/259; push checks clean), so every "Not pushed" line below is history. Playtest 744847 rebuilt in place from 1bc7ae2d
  (.sig verified, smoke clean); Discord notes build-dist\discord-744847.md, changes since 645622 (v.0.2.5).

DLC: DANNY WAY'S HAWAIIAN DREAM DID NOT LOAD FOR SOME PLAYERS (FRAGMENTED PACKAGES); THE STFS READER'S LEVEL-2 HASH TABLES
  (2026-12-13, branch `dec13-fixes`; user: "danny ways hawiann dream just isnt showing up for some people at all, like it says
  linked 9 dlcs but then doesnt actually load them", with Drifty's last_run.log from playtest 645622).
- The log: all 9 packages mounted, but dway_park_00000000.big's last files read as garbage ("DLC strings ... APT language: wrong
  chunk id", every challenge_local_data .vlt "VLT: invalid chunk length at 0"): 51 worlds, 1440 CAS models (53 / 1443 here).
- Cause: assets/src/game_volume.cpp next_block took the level-1 hash table as the top in every package over 0x70E4 blocks (the
  top is a level-2 table there), so every link from block 0x70E4 on read another entry. A contiguous file never walks the links
  (the user's own packages: every file contiguous), a fragmented one does (his copy of Hawaiian Dream, 29,797 blocks).
  Measured on the user's packages (scratch stfs_chain.py): wrong links from block 28,900 on: Hawaiian Dream 376, After Dark
  13,633, San Van Party Pack 25,840; the level-2 walk: 0 in every file.
- Fix: the level-2 table's entry picks the level-1 table and its copy, that one's entry the level-0 table's copy; copies only
  for two-block tables. Also "Time is Money"'s CON layout (separation bit set, two table copies): its live top table is copy 1
  (copy 0 has no links), now picked by the first entry's in-use bit (Volume::top_copy). Test hook SKATE3_STFS_FOLLOW_CHAINS=1 reads
  every package file through its chain.
- Checked: game_volume ctest (real ISO + 9 DLC vs SETUP's extraction) passes; with SKATE3_STFS_FOLLOW_CHAINS=1 all 9 packages
  match byte for byte (only the synthetic contiguous-file case fails then, by design); the test folder started with the hook: 9
  packs, 1443 models, 53 worlds, 0 VLT errors. Not checked: Drifty's own package file. skate 3 cpp has the same reader (not changed).

WATER SHADER OFF: SAN VANELONA'S SEA DREW WHITE IN PLACES (2026-12-13, branch `dec13-fixes`; user: "turning the water shader off
  completely sometimes make the water just go white", "The sea").
- Cause: two of the Skate 2 world's ocean_defaultPS materials (42776, 42777, the open sea) have no lightmap texture, so
  retail_world.cpp counted them unsupported and left them to the stand-in path (NATIVE_OCEAN "2 unsupported"). With the
  overhaul's water on, host_ocean_colour paints every sea surface and hid it; Water Shader off showed the bare stand-in (pale
  white flat sheets, "sometimes" = where those parts of the sea are in view).
- Fix: the lightmap is not required (no texture reads texture 0, white = fully lit); both now run the translated ocean program
  (NATIVE_OCEAN 85, 0 unsupported). An unsupported ocean material now logs which input it lacks.
- Checked: San Vanelona from 700 m with Water Shader off: the patch (91,100,113) pale before, (36,41,45) dark water after
  (Water Shader on: (31,40,49)); an angled view shows the open sea as dark water. Port Carverton's seas never had it (Industrial
  harbour, University horizon: same look as Live Reflections off). Not checked by hand.

STRETCHED LIMBS (OPEN, seen once): A LOG LINE FOR THE NEXT TIME (2026-12-13, branch `dec13-fixes`; user, with a picture of the left
  hand drawn as long spikes during a boneless: "this keeps happening idk what causes it, it happened in here" (demo "Friend boneless
  line (real game input)"), "its not just fingers can happen with legs and everything", "ive only seen this happen once, but it moved
  the player so i think its game side not render").
- Looked: the demo's recorded track (all 5076 ticks, 2499 frames) and every demo in My version\gamedata\demos: no skater joint
  past 4 m from the hips and no scaled joint outside .3 .. 2 (the shoulder helpers shrink to ~.45 normally): the tick poses were
  whole. A hidden re-run of the demo (test folder) never stretched; it differs from the recording from tick 1264 (after a
  No-Comply takeoff at 1228). The render thread joins before the skater is skinned (no overlap). Retail finger blends cannot reach
  it (weights decode to 0..1). Not found.
- Added: viewer/src/debug_viewer.cpp SKIN_STRETCH: when the drawn skater spans over 4 m (skinned, and after the ROPA cloth) and when
  it comes back, with the farthest vertex's material: which stage did it (skinning vs cloth) and the frame. Ask for last_run.log
  when it happens again. SKATE3_SKIN_STRETCH_M sets the limit (checked: 1 m fires on frame 1 with a normal 2.27 m skater). The friend's
  demo skater has no cloth (its .ropa is an empty 28-byte header), so cloth is not it there. User: seen both live and in the demo.
- Tick 1264 was OUR bug: the dark-landing fix (below) compared lab.ticks() with the last dark tick, but lab.ticks() starts again
  at every teleport, so after a marker return ordinary run-outs were taken for dark ones (the log said "dark at tick 279" at tick
  219) and a FS 180 Late Kickflip run-out that TU3 / the recording turns into WipeoutGround stumbled instead. Now a counter of
  ticks since dark (main.cpp dark_age). With it the test build verifies the demo bit for bit (all 5076 ticks); the user's own
  My version exe (12-12 14:55) also re-runs it past 1264, so that build made the recording.
- On that verified re-run (7 ragdoll bails): SKIN_STRETCH's new bone check (a joint more than 1.5 x its bind distance + 15 cm from
  its parent, named) never fired after frame 1 (the first pose); SKATE3_VERIFY_BOARD_UPLOAD=1 found no GPU upload mismatch. So the
  simulation and the vertex upload are clean for that run; left: what differs in the user's own game (profile / cheats / settings).

SKATE 2 CHALLENGES: POINTS STOP AT THE END OF THE RUN TIMER (2026-12-13, branch `dec13-fixes` = `grip-dec13` + this; user: "some
  skate 2 map challenges get the extra 2 seconds, just make skate 2 challenges cut the points off at the end of the timer").
- Why some had it: Party Play's Skate 2 games run TU3's Spot Battle graph (2 s EndRunTimerID window after the run timer, in which a
  line still scores; CE gives the last run it too, PARTY_PLAY.md section 29); online Skate 2 map games run Skate 2's own scripts
  (their end_turn wait, not traced).
- Now (HOST): once the HUD's run timer (HUD2.StartTimer's) has run out or been taken away while the skater is free, a Skate 2 game
  scores nothing more: Party Play drops the score events and the line (party_play_host.hpp run_timer_ran_out, gameplay); online the
  local skater's facts are held standing as for a finished run (online_challenge.hpp local_frame, skate2_own_ = load_skate2_own).
  The wait after the timer is kept, so the pace and every other game of an online round are unchanged. Logs: "PARTY_PLAY the run's
  timer ran out ..." / "ONLINE_CHALLENGE the local skater's run timer ran out ...".
- Checked: test folder build 286447, hidden Party Play skate2_f_1a_01_ots_pj01_books on SanVanelona with scripted ollies: the cut at
  tick 1541 (the timer), end_turn at 1662 (121 ticks, as before). Not checked: online (two games), a landing inside the window
  (the scripted ollies bailed).

GRIP: A GIF GRIP PLAYS FROM THE GAME'S START; UNLIMITED FREES A CUSTOM LOGO ON THE GRIP (2026-12-13, branch `grip-dec13` from
  `dark-landing` d8623a10, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "after loading into a game after setting your griptape
  to a gif it doesnt actually start updating, until youve actually gone into edit skater and back out"; "when doing unlimited on a
  board griptape graphic you can do unlimited" [= could not]).
- GIF grip: the saved skater's maps name the painted video (cas-painted:grip-<hash>), but only a build registered its painter
  (CasLiveSkater::grip_map), and a skater played from its cache is not built. Now each cache hit (the player's saved skater, a demo's,
  a called teammate, a skater setup) registers just the grip's painter when its grip moves (main.cpp cached_skater_moving_grip,
  CasLiveSkater::register_moving_grip). Checked: test folder, user's profile copy, --saved-skater: "CAS_SAVE playing the saved skater"
  with no build, then "CAS_GRAPHIC video playing cas-painted:grip-6046ab0e62588d44".
- Unlimited: the grip kept its picture to the deck (size .02 .. 60, the middle on the deck) in Adjust Graphic and again on every read.
  With Unlimited on (Custom Logos' Y) a custom logo's grip placement takes .001 .. 1000 and its middle within 1000 half deck widths
  (griptape.cpp checked_grip_placement(p, unlimited)); records are read with the wide limits so it stays. griptape test updated.
  Not checked by hand in Edit Skater.
- State: MERGED into CE main 328026a6 (see the top). Test folder `.TESTING BUILDS\Skate 3 Community Edition -
  Dec 12 Fixes` (build 409192).

A DARK CATCH LANDED WITHOUT A FLICK-OUT OFTEN BAILED FULLY; NOW IT STUMBLES (A RUN-OUT) AS RETAIL DOES (2026-12-12, branch
  `dark-landing` from CE main c1030a48, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "if you dont flip out a darkcatch
  before landing alot of the time it just bails you even at low speed, it should like make you stumble normally").
- Found (hidden runs, University Easy, script: push, kickflip flick, B held from 2 ticks after the flick = Kickflip.DarkCatchHalf ->
  InAirDark -> OnGroundDark): the landing is a run-out (request 2 alone, IsRunout 1, SS_RUNOUT_GROUND). Its BipedStartAngle is
  always 1.625 rad, so BipedGround Enter's turn (angle_172) is 1.63 rad for a STRAIGHT dark landing, past the pi/2 of the
  BipedGround post check (82D32AA0: request 31 -> WipeoutGround): it survives only on the first tick's 0.9 decay; a landing turned
  the other way (a 360: 2.97) became a full ragdoll wipeout the next tick. No TU3 recording of a dark landing exists to check.
- Now (HOST): a run-out entered within 3 ticks of the board being dark (AnimOut IsDark, Processed2484 bit 21) is not made a
  wipeout by that turn (nor the backward-motion request 32 after it); airborne, steep ground and the body over still are
  (offboard_controller.hpp PostInput::dark_runout, main.cpp dark_seen_tick / biped_dark_runout, log line DARK_LANDING). The
  WIPEOUT log line also prints the run-out inputs (count, 2468 bit 5, flip bit, up.y); OFFBOARD enter prints "turn left".
- Checked: straight / 90 / 180 / 360 / slow 180 dark landings: all run out and stand (the 360 was a ragdoll before);
  offboard_controller_vs_rust + wipeout ctests pass. Not checked: flick-out landings (not touched), by hand.
- State: MERGED into CE main 328026a6 (see the top). Test folder `.TESTING BUILDS\Skate 3 Community Edition - Dec 12 Fixes` (build 718232).

LOAD DEMO OF ANOTHER MAP: A TRAVEL THERE AND ITS RECORDED FRAMES, NOT A FULL RELOAD AND A RE-RUN (2026-12-13, branch `load-demo-travel` from
  CE main 9290dace, worktree ..\.CLAUDE WORKSPACES\skate3-ce-load-demo; user: Load Demo "restarts the whole game ... just teleport the player
  to the map then load the demo"). Details: research/DEMO_FILES.md "Load Demo of another map", docs/DEMOS.md.
- Was: a demo of another map ended the run, re-entered run_viewer with --demo-play (no window / menu carried), re-ran the whole map run
  before the clip unseen, then the editor; leaving it loaded the player's game again. Now (track in the file): "Go there and watch it?",
  a plain map travel (custom map: park travel; header start_world), the player's own skater; on arrival the editor opens on the track
  (g_demo_open_on_arrival, PauseMenuHost::loading_fade). Leaving the editor: skating on that map. No track: re-run as before. PB watch too.
- demo_recorded_map shared by demo_launch and the travel (same rules). Test hook SKATE3_TEST_LOAD_DEMO_YES=1.
- Checked (build\playtest, /m:8 BelowNormal, clean): hidden dev-style run University -> Load Demo SanVanelona-20261206-102827 -> TRAVEL
  kind=travel -> editor on its 1710 recorded frames in San Vanelona (picture) -> left. -demo-verify, main's exe (skate3-ce-tas build,
  682ccae5 code) vs this one, same result each: Friend boneless line (13 marker returns) VERIFIED 5076 both; SanVanelona-20261206-102827
  differs at 1439 both (hash 2715a9bc6dcd2d28; build 525332 file); Zerm broken differs at 0 both (its skater not built in the dev run).
  ctest not run (main.cpp + one header line). Not checked: a custom map's demo, the PB list's watch, a real pad.
- State: MERGED into CE main ca2cc199 on the user's word ("Yes, merge it", 2026-12-13; main ca9cf73e merged into the branch first, rebuilt,
  the travel run and Friend boneless line VERIFIED 5076 again). Not pushed; playtest not rebuilt. Worktree + branch kept. Test folder `.TESTING BUILDS\Skate 3 Community Edition - Load Demo
  Travel` (build 511323, the user's game data, updates off); its exe -demo-verify Friend boneless line: VERIFIED 5076.
WEATHER IN REPLAYS: THE DROPS, RIPPLES AND CLOUDS FOLLOW THE TICK ON SCREEN (2026-12-13, branch `weather-tick` from CE main 9290dace,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather-tick; user: "make the weather save in replays ... just store the weather tick").
  Details: research/modding/WEATHER.md "The clock is the tick on screen".
- Every weather shader moves by HostWeatherFrame::time. It ran on the frame's real seconds, so a paused / slowed / scrubbed replay's
  rain kept falling. Now it is the history tick on screen / 60 (main.cpp after the editor's frame, render::set_host_weather_time):
  live, the last two ticks blended by alpha; the Replay / Advanced Editor, its playhead (Recorder::tick_at, EditorHost::shown_at);
  a TAS run's viewed tick. Every recorded frame already has its tick (Sample::tick, also in a demo's track): nothing new is saved.
  The game held (pause menu) holds the rain too, as TU3's presentation clock. WeatherSystem no longer keeps a clock of its own.
- Not tied to the tick: lightning timing, wheel / foot spray, the snow / wet build-up; the weather kind is the one set now.
- Checked: build\game skate3_deck_viewer; ctest weather_system + replay_recorder_tests (new tick_at checks). Hidden rain 10 University,
  the Replay Editor opened paused: two pictures a second apart differ 0 px (CE main's exe: 27.8 % of the top differs), LT rewind moves
  it, paused again 0 px; validation 0. Full ctest not run (headers only add / drop a line; they compiled into the game). Not checked by
  eye: a live tick vs the editor at the same tick (same formula, unit-tested).
- State: MERGED into CE main 0f7cebd2 on the user's word ("Yes, merge it", 2026-12-13; fast-forward of weather-tick). Full ctest
  259 / 259 on the merged tree. Not pushed; playtest not rebuilt.

TAS TOOLS: RIGHT-CLICK MENU WITH KEYS, NAMED MARKERS, SAVED INPUTS, RE-RUN OF THE WHOLE TAKE, CONTROLLER CAM, CTRL+SHIFT+X, AND THE BAR
  LOST OVER PARTY PLAY'S MENUS (2026-12-13, branch `tas-more` from CE main b0ef91b2, worktree ..\.CLAUDE WORKSPACES\skate3-ce-tas; user's
  list + their file University-TAS-20261213-025131.s3tas, 1up_univ_04 solo). Details: research/TAS.md "2026-12-13", docs/TAS.md.
- Party Play: a TAS run's screen ran only while no menu was up (`screen_runs` had `!menu_up`), and a held game never called the core's
  frame: an event's end screens (1-Up's throwdown results / Rematch-Exit) or a pause menu hid the bar, F7 did nothing, no restart could
  happen. Now the bar and editor run over menus, the core's frame runs while held (a restart works, a seek runs its ticks; play does not).
  Checked hidden with SKATE3_TEST_TAS_PAUSE=300 (a pause menu over the run): F7, a ruler view, Re-run (restart under the menu) all worked.
  The user's file alone (to 2019 + recorded on through round 2) never put a menu up: the end screens are INFERRED as their case.
- Core ABI 2 / core 1.1.0 (private\tas\core, backup core.before-2026-12-13): marker_set / marker_get (file lines `marker <tick> <name>`,
  in undo, moved by INSERT / DELETE), S3TAS_ACT_RERUN with a tick (always from 0). tas/sealed/tas_core.sealed resealed.
- Screen: TasScreen::Cmd table (keys, toolbar, right-click menu: groups in columns, each item's key beside it, greyed when not usable);
  M / [ / ] markers (ruler flags, scrub snaps to them, rename / delete from the menu); Ctrl+K / Ctrl+L saved inputs
  (input_clip.hpp, <tas-runs>\inputs\*.s3tasclip, ctest tas_input_clip; Put in = INSERT, Over = PASTE); Ctrl+Shift+X cut + close the
  gap, Ctrl+Shift+V paste as new ticks; Re-run = the whole take, then the old playhead shown (Pending::kShowTick); Ctrl+G / bar "Pad" =
  the Replay Editor's controller cam fed the shown tick's row (tas_host State::controller_cam keeps it across restarts; above the editor
  while it covers the game: PauseMenuHost::set_controller_bottom; redrawn after host_only clears the HUD).
- Checked: build\game skate3_deck_viewer, ctest -R ^tas_ 4/4; hidden runs on a copy of the user's file (markers, saved inputs, ripple
  cut + undo, insert + undo, the menu's "Add a marker at tick 1498", Ctrl+S file has the marker lines, Re-run -> viewing 1498, pad kept).
  Full ctest NOT run (main.cpp, pause_menu_host.hpp one line, tas/). Not checked: a real mouse / keyboard, the pop-out window.
- State: MERGED into CE main 682ccae5 on the user's word ("Merge into main", 2026-12-13; fast-forward of tas-more). Not pushed;
  playtest not rebuilt. Worktree + branch kept for more TAS work. Test folder: `.TESTING BUILDS\Skate 3 Community Edition - TAS More` (build
  148209, the user's game data incl. their TAS Tools mod, updates off). Its own exe hidden: the core opened with the folder's
  tas.s3taskey, the user's take replayed 2019 / 2019 ticks with no desync, F7 / Ctrl+G / right-click / M worked.

F10 "SAVE YOUR LAST RUN" SAVED THE WRONG ROUND OF A SOLO PARTY PLAY: A ROUND GOING ON BEAT THE ONE THAT ENDED, LB + UP ATTEMPTS
  JOINED INTO ONE RUN, THE RUN STOPPED AT THE BUZZER (2026-12-13, branch `f10-last-run` from CE main c1030a48, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-f10-last-run; user: shxsta.s3demo "bugged out"). Details: research/DEMO_FILES.md "F10 saved the wrong round".
- The demo is sound (the user's Validate and a hidden -demo-verify: all 184297 ticks); its clip is the round after the 80,688 one
  (F10 38 s into it). A port of ChallengeRun fed with the file's notes reproduces that range and shows F10 in the 19 s before would
  have saved 29.5 minutes (each LB + Up's 0.6 s pin under the 5 s respawn rejoin); the run also ended at the buzzer, before the line
  going at the buzzer banked the 80,688.
- Now: F10's last run = the last one that ENDED (a round going on only while none has); LB + Up / Restart Challenge drop the attempt
  going on (ChallengeRun::restart, unless its time ran out); after the timer the run lasts while a line is going (after_timer,
  score_feed in_sequence) and a timed-out run is never rejoined. docs/DEMOS.md F10 paragraph.
- The user's run: `Native build\Fixed demos\shxsta - Megapark 80,688 run.s3demo` (clip 177461..181636), VERIFIED on 645622, ends on 80,688.
- Checked: challenge_run_tests (build\playtest, ctest -R) passes; the same test on main's header + the old timer rule: 10 checks fail
  (both shxsta ones); fix build 546689 verifies shxsta bit for bit; live hidden solo Megapark Party Play (no input, a copy of the
  test folder): rounds 374..4275 / 4826..8727 / 9278.. (65 s each, ended at the buzzer), F10 32.5 s into round 3 saved 4826..8727.
  Full ctest not run (main.cpp + one header). Not checked live: LB + Up, a line going at the buzzer (unit tests only).
- State: MERGED into CE main 7c5c9978 on the user's word ("merge that shi", 2026-12-13). Not pushed; playtest not rebuilt. Test folder `.TESTING BUILDS\Skate 3 Community Edition - F10 Last Run`
  (build 546689, the user's game data copied in, updates off).
POP RECORDER FOR OTHER PLAYERS: THE TU3 TRACE MOD RECORDS THE PAD AS THE GAME READ IT, EVERY FRAME, THE CAMERA, AND KEEPS FULL
  DETAIL AROUND "THAT WAS THE POP" MARKS (2026-12-12, branch `pop-capture` from CE main c1030a48, worktree ..\.CLAUDE
  WORKSPACES\skate3-ce-pop-capture; task from the CE main session: playtesters say pops are wrong, a friend records real ones).
- tools/recomp_trace_mod: build check (refuses any recomp build but Skate3Recomp-Windows 2026-06-14, message box + STATUS.txt),
  XamInputGetState / VdSwap hooked through skate3.exe's import table (pad of any controller driver; .frames.tsv per rendered frame),
  the rumble answer under TU3_TRACE_NO_PAD, camera watches / blocks (CameraMan = 830CFD94 * +A4 * +110 * +0 *, capture hook
  CameraMan::Update 82DFEC90 = phase 10), difficulty, HUD trick name, marks (hold BACK + D-pad; F7 / F8 / F9; marks.tsv),
  blocks_mode=marked (memory chunks, written by the worker thread around marks), one folder per game start, split / size caps,
  settings.toml copy, %USERPROFILE% in written paths. make_package.py builds the package (privacy scan of the DLL). README.md
  "Pop capture". Camera chain evidence: shared notes pop-capture.md (capstone listings, no IDA copy left).
- Checked: build-recomp-mod Release, no warnings; tu3_trace_selftest all + marked, tu3_blocks.py verify 0 bad (63000 / 29400
  captures); two hidden real-game runs on the stand-in M:\S3T\recomp-popcap (user data M:\S3T\ud-popcap): the Nate pop line of
  2026-11-22 matches that recording tick for tick to line tick 404, then within 1.6 cm (same states); camera 1.7-2.0 m behind the
  deck looking at it, shots bl_chase / bl_manual / low_ollie / bl_air in step; pad chords marked, game saw no BACK / D-pad.
  The last DLL (beeps silenced in unattended runs) was not run in the game again (one-line change).
- Package: `Native build\Skate 3 pop recorder (friend package)` (+ Skate3-pop-recorder.zip).
- State: MERGED into CE main as 01d7199d on the user's word ("make sure everythings in main par the performance shi and rebuild playtest", CE main session, 2026-12-15); in playtest 880260. Not pushed. Test folder `.TESTING BUILDS\Skate 3 Community Edition - Marker Return` (build 932763, the user's gamedata copied in, updates off).
- Phase 2 (2026-12-13), the friend's first recording (old Nov 22 mod; skate 3 cpp\research\private\tu3\pop-recordings-20261212):
  13 tries of one line from an off-board session marker (return, LT drop, run, X jump, Y speed-glitch mount, boneless, pop).
  FOUND: CE's Go To Marker return reached Teleporting 702 one tick early (TU3: 14 ticks after LB + D-pad up, 13 of 13; CE 13),
  so the whole attempt ran a tick early and an LT drop 10 ticks after the return was taken (TU3 ignores it): no speed glitch,
  boneless 38 vs 62 air ticks. FIX: main.cpp `marker_step` sets the reply one physics tick after the hold fires
  (`send_marker_teleport`, TU3's TeleportToPosition message hop; `--host-marker-teleport-now` = old). research/SESSION_MARKER.md
  "Return latency". tools/recomp_trace_mod/pop_compare.py: first parting tick / field and every pop, real vs CE (CE pad-record
  rows are one tick behind TU3's: --ce-lag 1).
- Checked (worktree build\game Release, cmake --preset game, /m:8): the marked attempt now matches state for state on the same
  ticks through the boneless (63 vs 62 air ticks, rise 0.79 vs 0.77 m; first parting 2.1 cm at 4767, running with the board);
  its landing bails in CE and lands in TU3 (TU3 bails 7 of its 13 boneless landings of this line). The 3867 attempt: states
  identical through the boneless, the speed glitch lower (take-off 7.63 vs 9.04 m/s). A new demo with a marker place + return
  verifies (541 ticks bit for bit); old demos keep their recorded teleport ticks (playback ignores the live marker). ctest not
  rerun (main.cpp only). Open: the ~2 cm drift running off board with the board in hand, before the speed-glitch mount.

THE GAME FAST-FORWARDED WHEN A SLOW PC'S FRAME RATE ROSE: THE TICK LOOP OWED THE TIME PAST ITS 8 TICKS A FRAME; NOW DROPPED
  (2026-12-12, branch `game-clock` from CE main c0f0a72a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user, with a tester's
  clip at 8-20 fps then 165: "the game sped up as his fps went up"). Details: research/ONLINE_SPEED.md "no backlog".
- Cause: main.cpp's tick loops stop at 8 ticks a frame but kept the rest in the accumulator; slow frames built seconds of backlog,
  paid back 8 ticks a frame once the frame rate rose (several times real speed, also for the other players watching him).
- Now: after the tick loops the accumulator keeps at most one tick; "GAME_CLOCK behind real time: N s dropped" in the log (at
  most every 10 s). Under ~7.5 fps the game still runs slower than real time; never faster.
- Checked: SKATE3_TEST_LAG=180 (~5 fps): ~3.3 s dropped every 10 s (owed before). Not run online; ctest not rerun (main.cpp only).
- State: MERGED into CE main d780a9f5 on the user's word ("Merge it", 2026-12-12). Not pushed; playtest not rebuilt. In the test
  folder `.TESTING BUILDS\Skate 3 Community Edition - Dec 12 Fixes` (build 800645).

USER'S LIST 2026-12-12: DELETE PBS, GRIP GIF HELD STILL WHILE MOVED, LOOSER BOARD GRAPHIC LIMITS, SKATE 2 DLC ON THE CHALLENGE MAP,
  SKATE 3 DLC LISTED PER WORLD ONLINE, SKATE 2 FREE SKATING AFTER YOUR RUN, A SHORT LOADING SCREEN WHEN LEAVING ONLINE (branch
  `ce-bugs-dec12` from CE main 60cfc48a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip). Shared notes: ce-bugs-dec12.md.
- PBs: X / Delete on the PB page asks, then deletes the run (runs view) or every run of the session (sessions view); an auto-saved
  demos\PBs demo nothing else uses goes too. pb_book.hpp remove_run / remove_session (key cleared, indices stable), pb_overlay.hpp
  Action::remove. research/modding/PB_LEADERBOARD.md.
- Grip GIF fps: each Adjust Graphic step on a moving grip rebuilt the board and started a new player (moving-grip's rule). Now held
  still while the sticks move it and 0.6 s after (FeState::grip_still -> Request::grip_still -> in-place repaint). Board graphics:
  the deck's fit test uses the border box shrunk to a quarter (hangs off 3/8, grows 4x), smallest 40. research/CREATE_A_SKATER.md.
- Challenge Map: each Skate 2 DLC world an entry after New San Van (free skate + challenge spots; "36 teleports in 5 entries", tab
  screenshot looked at). Online Challenge Map: no "Skate 3 DLC" list, each DLC world a list of its own (title / order from the
  Challenge Map). research/SKATE2_WORLD.md 7, research/ONLINE.md.
- Online: a Skate 2 round's skater pinned again after its run skates freely and the round hears it stand (finished_free, standing
  facts); leaving a session shows 0.5 s of the loading screen's black + wheel (user: NOT for the changelog). research/ONLINE.md.
  Neither run in a two-game online round.
- Are You Nuts (user: online): the Spot Battle graph's sync point names the attempt locator, which has ONE spawn point in Skate
  1's data, so slot 1+ took the -5 m Z fallback off the ledge and fell at every turn's sync (two hidden games on a local 0.3.7
  server built with the release key: B "sync point 1: local skater to ... spawn 1 (1272.51, -6.80, 567.56)", STATE 100 -> 200 x7).
  online_challenge.hpp resume_sync sends a Skate 1 battle's sync to its waiting locator (8 spawn points). research/ONLINE.md.
- Select Random (both maps) remembers its Off choices between sessions: local/select-random.txt. A Spot Battle list's Skate 2
  games are headed "<world> Session Spots" and count as Session Spots in the popups (listing only). research/ONLINE.md.
- Skipped (user: "Skip it"): Fantasy Factory yellow pole (user: free skating). Not in DLC_Rob_Fantasy_Plaza's world (the yard of the user's shot
  looked at from five angles), not restored from the user's profile (a copy: 0 props), no sign-up indicators there, Skate 2 set
  props only in rounds, jam hull has collision.
- Checked: build\game ALL_BUILD clean, ctest -E world_query_candidate 257/257 (online_places: per-world DLC lists); pb_book_tests
  delete checks; in the test folder (SKATE3_TEST_PB sessions / x / a on a copy of the user's PB file, restored after): "Delete all 3
  runs of The Ditch?", then 1 session left and its 3 demos\PBs demos deleted (screenshots looked at); a clean start with mods on.
- State: MERGED into CE main f4d7b249 on the user's word ("looks good merge", 2026-12-12, after testing the test folder). Not pushed;
  playtest not rebuilt. Test folder `.TESTING BUILDS\Skate 3 Community Edition - Dec 12 Fixes` (build 176067: + Are You Nuts,
  Select Random memory, Skate 2 Session Spots; the user's game data, updates off; clean start checked).

CHAIN AND EARBUD WIRES WENT BUBBLY WHEN WIGGLED: A ROPE'S TUBE POINTS EACH HELD BEHIND THEIR OWN DRIVER PLANE; ROPES NOW MOVE BY
  CROSS-SECTION (2026-12-12, branch `rope-cloth` from CE main 0f1f605a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user:
  "why do the chains go like bubbly when same with the headphones, its when i wiggle it"). Details: research/CLOTH_HAIR.md "Ropes".
- Items: CE Props' wallet chain and wired earbuds ("rope": true, attach_custom_cosmetic_cloth: every point of the thin tube its own
  particle). TU3's driver solve pushes a particle out of the half-space behind its driver's plane; on a tube that plane faces out from
  the wire's own axis, so a swing held the trailing side while the leading side moved and the tube swelled. MEASURED (custom_cosmetics
  test, a 2 mm wire of 17 rings x 8 shaken 3 cm at 3 Hz): rings 16.5 mm off round.
- Now: ropa::EffectData::rope (set for ropes): no half-space push; after the solve Effect::smooth_rope gives each free particle its
  driver plus the offsets of the points around it (averaged per 5 mm cube, kRopeCell, read back trilinearly at the rest place): 0.14 mm
  off round, the end still swings 24 mm. TU3's own effects unchanged. Cloth sidecar S3ROPA04 (host effects carry flags); an S3ROPA03
  is no longer current, so a cached skater with pack cloth rebuilds once. Dev switch SKATE3_ROPA_NO_ROPE=1 = the old rule.
- Checked: custom_cosmetics + ropa_tests (S3ROPA04 round trip with the rope flag, S3ROPA03 not current); the user tested the test folder
  `.TESTING BUILDS\Skate 3 Community Edition - Rope Cloth` (build 360184, their game data): "ye looks good with the rope shi".
- Not changed: ce_props.sce (the fix is the game's; Distributable mods' copy is the current pack).
- State: MERGED into CE main on the user's word ("merge whatever you did", 2026-12-12). Not pushed; playtest not rebuilt.

SKATE 3 DLC FREE SKATES ONLINE: THE DLC WORLDS' FREE SKATE PLACES ARE ON THE ONLINE CHALLENGE MAP (2026-12-12, branch `dlc-free-skate`
  from CE main 0f1f605a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "freeskate locations for skate 3 dlc location dont
  show up in online freeskate"). Details: research/ONLINE.md "Skate 3 DLC free skates".
- Cause: the online free skate places were a fixed list (the three districts, Skate School, San Vanelona, San Van) plus Skate 2's DLC
  worlds and custom maps; TU3's own DLC places (type 22 `freeskate_dlc_*` / `freeskate_afterdark_*` in db.big and the packs' vaults)
  were never listed, and their play areas are in the packs, not miscload.big.
- Now: main.cpp reads them from the challenge bank (db.big + packs) and keeps those whose world map is installed (12 here: Maloof Money
  Cup, Maloof 2010 NYC, Black Box Park, The Art Gallery, Zen Plaza Full / Empty, After Dark, Back Lot Park Full / Empty, Downtown Night
  Park Full / Empty, Danny Way's Hawaiian Dream; not freeskate_dlc_dannyway: no map of its world); online_play.hpp
  set_skate3_dlc_free_skates (a district per map, own keys: Community Edition only), world_of / free_skate_title know them; travel
  enters the place's world variant (Session::heading_place -> MapTravelRequest::world); online_bounds_load falls back to the packs'
  data/boundary; the Freeskate tab has a "Skate 3 DLC" list (mission_host.hpp OnlineMap::skate3_dlc_free); the Sessions tab names
  the world.
- Checked: ctest -E world_query_candidate 257/257 (online_places: DLC places' districts / keys / world / title, the list's rows); two hidden
  clients on the local server (scratchpad dlc_free_duo.ps1, both from University via the map's row): freeskate_dlc_dwmc (travel,
  game 1 type 8, slots 0 / 1, play area of 8 points from the dway_park pack) and freeskate_dlc_zenplaza_empty (both "as
  dist_zenplazapark_empty", ZenPlaza_Empty.park, no play area).
- Not done: Full <-> Empty switch while already on that park's map (no reload: the loaded variant stays); `freeskate_park_*`
  (skate.Park worlds) not offered; rows not looked at on screen.
- State: MERGED into CE main on the user's word ("merge all into main and build playtest", 2026-12-12). Not pushed.

GRIPTAPE GIFS / VIDEOS PLAY (A PAINTED VIDEO: EACH FRAME PAINTED OVER THE DECK'S MAP); THE DECK'S BOTTOM GRAPHIC ALREADY PLAYED
  (2026-12-12, branch `moving-grip` from CE main 4654ab47, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "the clothing gifs like
  tshirts move, however on your board both the bottom at the griptape still dont move when its a gif/video"). Details:
  research/CREATE_A_SKATER.md "Moving pictures on the griptape".
- Found (hidden runs, Customizable Board, a 4-frame test GIF): the deck's bottom graphic (a stamp, i_decal) played in Edit Skater,
  after Finish and on a fresh start; the grip showed its picture's first frame (painted into the deck map once).
- Now: assets::CasVideoPainter registered by name ("cas-painted:grip-<FNV of the look>"); LocalCasVideo(painter) paints each frame on
  its worker; the renderer plays painted names; grip_map registers one for a moving grip picture; the material maps keep the name, so
  the grip plays in the world too; a moving grip change rebuilds (no in-place still patch).
- Checked: ctest -E world_query_candidate 257/257 (griptape: 5 new checks); hidden runs: grip frames change in Edit Skater, "video
  playing cas-painted:grip-..." after Finish and on a fresh start.
- Not checked: by hand (test build made for the user); an MP4 on the grip; online.
- State: committed on the branch, NOT merged; test folder `.TESTING BUILDS\Skate 3 Community Edition - Moving Grip`.

CHAT INVISIBLE WITH THE SKATE 2 HUD (HUD STYLE): SKATE 2'S EVENT LOG MOVIE NEVER KEPT ITS LINES; NOW INITIALISED AS SKATE 2'S FRONT END DOES
  (2026-12-12, branch `classic-hud-chat` from CE main a0fc2820, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "when person switches
  there hud to skate 1/2 ui on they cant see chat"). Details: research/modding/HUD_STYLE.md "Skate 2" (event log / chat).
- Cause (MEASURED, local 0.3.7 server, hidden online free skate, the game's chat test): with HUD Style Skate 2 the event log's five
  labels stayed empty (only the movie's faint backing showed); Skate 3 and Skate 1 (which keeps Skate 3's event log) showed the line.
  Skate 2's hud_online_eventlog2 constructor (InitAction 0x1ea4) does not call Initialise (Skate 3's does): Skate 2's ScreenManager
  does it after OnLoaded, the port never did, so Refresh had no mLogEntries.
- Now: HudEventLogScreen calls Initialise, then Refresh, when the controller has no mLogEntries after construction (Skate 3's movie
  unchanged). Test aid: HudEventLogScreen::describe() (each line's text / shown); the online chat test line prints it.
- Checked: ctest -E world_query_candidate 257/257; mods_builtin with SKATE2_DATA + SKATE1_DATA: a chat line shown with each game's HUD
  (new checks); hidden online chat test with Skate 2's HUD: "[TestChat]: hello from the chat test" drawn in Skate 2's style (screenshot).
- Not checked: by hand; other players' lines / join notices with Skate 2's HUD (same lines, same path).
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-12; CE main bba02f31 merged into the branch first: ctest
  -E world_query_candidate on the merge). Not pushed; playtest not rebuilt.

SELECT RANDOM ON THE ONLINE CHALLENGE MAP (2026-12-12, branch `online-random` from CE main a0fc2820, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "the random shi should also be online challenge map too"). research/ONLINE.md
  "Select Random on the Online Challenge Map".
- Each Versus type's list opens with Select Random after Quick Match ("online:random:<type>", mission_host.hpp populate_online_map;
  out of a session, or the session's host's; not the other players'). A opens the Party Play popup's twin over the map (core:online/
  random, PauseMenuHost::open_online_random; both popups now built by register_random_screen): the row details' choices as action rows
  (Join Public Game / Create Private Game out of a session, Move to Challenge for the host), the kinds / games On / Off rows of the type's
  places in every game (MissionHost::online_random_places_, whatever the Game filter lists), the count. An action = that choice on a
  random matching row ("online:<name>" + option: main.cpp plays it as the row's pick). Choices kept apart from Party Play's.
- Hidden runs, local 0.3.7 server (scratchpad pb\online_random_run.ps1, menu-input online_map / tab_next): Spot Battle popup 208 (Skate
  3 / 2 / 1 / Challenge Packs), Session Spots off -> 94 (Smokey's 97 + TU3's 17), Join Public Game picked a Skate 2 spot, joined it as
  host and travelled to New San Van; B closes the popup. With --online-join (host of the free skate): Move to Challenge, each pick moved
  the session (New San Van, AGPark pack park, Rob Fantasy Plaza). Party Play popup re-run after the shared builder: 218 -> 194, setup
  page. Not run: a real pad, a second player following the move, custom maps' rows (none in the test config).
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-12): ctest -E world_query_candidate 257/257 on bfa34fd7 (CE main
  a0fc2820 was the base: nothing to merge in). Not pushed.

ROAD CAMERA OFF BY DEFAULT, config.ini road_camera ONLY (2026-12-12, branch `road-cam-option` from CE main a0fc2820, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-road-cam; user: "can we remove road cam like when your going really fast down a road and it like
  tilts the camera and shi turn it off by default and expose it as a option only in the config ini").
- What it is: TU3's Low camera graph OnBoard "Road" state (SkaterIsOnRoad, the RAIN road triangles): bl_road blends bl_chase into
  bl_road_fast from 8 to 15 m/s, the low side-on road_fast shot (1.46 m) whose lean leaves road_fast_left / _right roll the view -7 / +7
  deg. Not the speed wobble or the speed shake. research/CAMERA.md "Road camera".
- Off (the default, and an old config.ini without the key): main.cpp camera_tick's on_road is false, so roads get the Ground states
  like anywhere else. `road_camera = on` brings TU3's road camera back. playtest_config.hpp key (default_text after fov_percent, load,
  test); no Mods > Other / Video Settings row; the launcher's Settings > Game makes a switch of every key, so game_settings_panel.py
  HIDDEN_KEYS has road_camera (launcher test test_config_only_keys_have_no_switch). Camera only: the sim and demos are unchanged.
- Hidden check (DownTown's steepest RAIN road, 3 pushes then lean left / right at 15-17 m/s, --camera-trace 1; notes folder
  ce-road-cam\rc_run.ps1): no key / off = 0 of 480 ticks on Road, max |roll| 0.14 deg; on = 418 Road ticks, roll -4.63 / +2.94 deg,
  camera lines identical to CE main a0fc2820's; deck path identical in all three. Still pair: notes folder ce-road-cam-on-off-tick333.jpg.
- State: on the branch, NOT merged (the CE main session merges on the user's word). Not pushed.

DRIFTY'S GITHUB MAIN MERGED INTO CE MAIN (2026-12-12, CE main session; user: "make sure it pulldown driiftys work", "as long as it
  has all branch work in main to rebuild playtest"). GitHub main 1fa80df5..ea347967 (tag v.0.2.3): Pencil Stache Goatee, Online Replay
  Editor (Mods > Other), Graphics Overhaul Depth of Field page + fog look settings, Scoring Boxes take the HUD colour.
- Conflicts: HANDOFF (both kept); playtest_config (online_replay_editor kept, living_world / classic_* stay read-and-ignored);
  pause_menu_host Back (PB input guard kept, Drifty's refusal trace kept).
- The online Replay Editor was built twice (CE main 5ef26fda, GitHub c951cd1e). Kept: GitHub's toggle, Back, held-still resend and
  close_replay_editor on a round load; CE's ONLINE_FREESKATE-only rule (crossbar row and Back: the CE user, "it shouldn't exist anywhere
  else online but in a freeskate") and the SKATE3_CROSSBAR_ROWS test aid. Dropped: CE's EditorHost::request_exit (the duplicate exit).
  research/REPLAY_EDITOR.md section 8.

PARTY PLAY SELECT RANDOM; FIRST PERSON BHOP ONLINE AS A T-POSE (2026-12-11, branch `party-random` from CE main 509d4138, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "on spot battle and all other gamemodes have a "select random" have it pop up with a
  selection menu where it lets you select like session spot or spot battle, game thing like skate 1/2/3/custom", then "make the bhop mod
  work online just render the player like tposing while bhopping", "make the tpose hide the board").
- Select Random (a8e64eb7): each type's list on the Party Play map opens with Select Random under Versus Options (pause_menu_host.hpp
  fill_party_map, "party:random:<event>"). A opens a popup over the map (PauseFrontEnd::push_map_popup: the map stays drawn under it; Game
  Settings' host screen core:party/random, the CAS Filter's pattern): Pick Random, On / Off rows for the kinds (a Spot Battle list's Spot
  Battles / Session Spots) and the games that list has (Skate 3, Skate 2, Skate 1, Custom Maps, Challenge Packs; the last one on stays on),
  and how many challenges they leave. Pick Random = A on a random matching row (the setup page opens; its B comes back to that row); B
  closes the popup. Choices kept for the process. Hidden run (scratchpad pb\party_random_run.ps1, screen=PartyPlay): 218 Spot Battles,
  Session Spots off -> 194, a Skate 1 spot picked, the setup page on it; B closes the popup; Hall of Meat's popup (Skate 3 / Skate 2,
  40) picked hom_dwtn_01 and B on the setup page came back to its row. The popup's title is "Select Random" (the type's name in it ran
  past its edge). Not run: a real pad, a custom map's / a pack's rows (none in the test config).
- Bhop online: plugins may take the player in an online free skate (main.cpp `allowed`: not in an online challenge's round). While one
  has him, the frames sent are online_play::tpose_wire (RIG_TPOSE with the upper arms and forearms turned level and out) at the plugin's
  focus facing its view, board speed 0, the board at scale 0; to_puppet marks such a board hidden and main.cpp draws neither it nor its
  floor shade (a board sent 1 km down lost the watcher the whole skater). First frame each way = teleport. The plugin is unchanged (no
  new signature). Test online_play_pose (level arms, arms out, board hidden). Two hidden games on the local 0.3.7 server (scratchpad
  pb\bhop_online_run.ps1, --online-join / --online-pick, --fixed-camera on the watcher): T-posing, no board, at the spot; with the
  plugin's test bot hopping the watcher draws him moving 5.4 m/s, hips bobbing. A game older than this draws the board under him.
- State: MERGED into CE main on the user's word ("merge that shi and tell main", 2026-12-11; "keep going" 2026-12-12): ctest
  -E world_query_candidate 257/257 on ec2b9835 (CE main 509d4138 was the base: nothing to merge in), then the popup title. Not pushed.

FOLIAGE: THE EARLY ALPHA TEST AND THE ALPHA-TESTED DEPTH PRE-PASS (TREES, BUSHES, FENCES)
  (2026-12-11, branch `perf-pass` (level with CE main 8d7db05c before this), worktree ..\.CLAUDE WORKSPACES\skate3-ce-skate1-perf;
  user: "somehow weve gotta get the tree alpha rendering better cause its like halfing some players frame times from like 600 facing away to
  300 facing trees", "the worst cases are on the skate 1/2 maps as they have alot of foliage"). Details: research/PERFORMANCE.md
  section 17.
- Trees are alpha-tested (not blended); a leaf card's see-through part and the leaves behind the front one ran the whole lighting
  before the alpha test dropped them (~19 % of the frame at Skate 1's park, foliage ~28 %).
- Now: (1) map.frag runs the same alpha test early and drops whole 2 x 2 quads (exact; ~3 %); (2) the world depth pre-pass
  (map_depth.frag) also writes the kept depth of the alpha-tested materials it can test exactly (Skate 1 / 2 stand-in albedo; Skate 3's
  tree / animated tree / alphatest programs: SkateMaterial::native_diffuse_alpha), and the world pass draws those clusters last with
  depth EQUAL, no depth write, its own alpha test off (push mode.y bit 31). Dynamic depth state on the world opaque and lean pipelines.
  Off in Performance Mode and skate.Park sessions.
- A/B switches: SKATE3_EARLY_ALPHA=0 / ab, SKATE3_ALPHA_PREPASS=0 / ab. Diagnostic: SKATE3_ALPHA_CENSUS=1.
- Measured (paired in-process windows, the user's settings, 1440p; the user's game shared the GPU): Skate 1 park 281 -> 348 fps
  (-17 %), University under the trees 173 -> 201 (-14 %), Skate 2 spawn -5 %, DownTown spawn even (0.994 paired, 321 -> 323 fps)
  after the trim (user: "just make it in main"): the renderer marks the pre-pass's cut-out runs (push mode.y bit 31) instead of
  map_depth.frag reading three bank words a fragment to decide (before it: DownTown +1.6 % quiet, +7 % with the user's game running).
- Checked: ctest -E world_query_candidate 256/256 (hud_colour tools: the known C1128), skate3_rendering_tests (new: split_alpha
  ranges, which clusters get alpha_prepass); tick-paced stills on the variant set, pre-pass on vs off,
  both capped at 90 fps: Skate 1 park, University trees, DownTown 0 px; Skate 2 spawn 2 px (a cut-out tying in depth now wins).
- Not tried: AMD / Intel (no shader libraries: the map_dynamic_depth path), MSAA on, Normal physics, a hand-played look, Skate 2's
  forests at ground level (a spawned skater keeps falling there).
- State: MERGED into CE main on the user's word ("Commit and merge", 2026-12-11; rebased onto aab8eb07 first). Not pushed;
  playtest not rebuilt.

EDIT SKATER ITEM SWITCHES: ONE ~40 MS FRAME EACH, NOW THE SKATER'S PART OF THE UPLOAD ALONE, ONLY CHANGED TEXTURES UPLOADED, THE MAPS
  MOVED NOT COPIED (2026-12-11, branch `edit-skater-switch-frame` from CE main e6ccdaa2, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip;
  user: "switching items in edit skater in the current playtest, it like drops the fps by like 100"). Details: research/CREATE_A_SKATER.md
  "Item switch frame".
- Cause (MEASURED, hidden runs, the user's profile + config.ini copy, 2560x1440): each switch was ONE 33-58 ms frame
  (DebugViewer::replace_character rebuilt and uploaded the whole set ~25 ms + copied ~60 MB of material maps ~10 ms); no lasting drop.
  The FPS counter averages 0.5 s, so that frame reads as up to ~100 fps lower.
- Now (HOST): keep_live_room also with live_character (Edit Skater, Free Play picker / Swap Skater, Party Play): update_visual_model
  instead of the whole upload; texture serials by exact pixel match against the last upload's kept textures (live_model_textures;
  the old per-swap generation re-uploaded every skater texture); slots patch_character_maps recoloured never matched;
  assets::take_material_maps moves the maps (online still copies); replaced textures freed on a worker. A/B: SKATE3_LIVE_UPLOAD=full.
- Measured, same heavy outside GPU load, back to back: replace_character old route 25-53 ms (avg 42), new 17-34 (avg 27); a switch
  uploads 3-33 textures, keeps 83-119; prepare 10 -> 0.1 ms. Swap Skater previews 22-36 ms; Party Play turns 50-78 ms (was ~0.6 s).
  Log line: LIVE_SWAP replace_character.
- Checked: ctest -E world_query_candidate 256/256 (rendering_tests: take_material_maps); screenshots: Edit Skater hats same as the old
  route, Swap Skater's 3 setups and Party Play's 2 pros in their own clothes / decks; validation 0, clean shutdowns.
- Not checked: by hand in the game; a recolour followed by a switch; online joins (same code: their player textures now kept).
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-11; CE main a9270e9e merged into the branch first: ctest
  -E world_query_candidate on the merge). Not pushed; playtest not rebuilt.

PB LEADERBOARD: EVERY SCORE OF A PARTY PLAY / ONLINE SESSION, BEST FIRST, WITH THE RUNS' DEMOS, IN A SEE-THROUGH OVERLAY (2026-12-11,
  branch `pb-leaderboard` from CE main 1fa80df5, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "want a PB leaderboard ... a
  list of all the scores youve got on that session ... transparent overaly that pops up when you press tab ... saves a demo run ... show
  the demo file and allow you to click it to view the run ... PBs in the party play menu and online ... custom icon ... lock the player
  controls ... d-pad and analog stick ... colored outline like the mods page ... b or esc to exit"). Details: research/modding/PB_LEADERBOARD.md.
- Now: built-in mod `pb-leaderboard` (config pb_leaderboard, on; builtin_mods.cpp PbLeaderboard, modding/pb_leaderboard.hpp). The book
  (viewer/examples/pb_book.hpp, local\mod-data\pb-leaderboard\pbs.txt): a session = mode|challenge|map, a run = the script's running
  state to its end state (main.cpp pb_frame): 1-Up vars.RunBestScore, Session Spot the DPO bar's A, plain Spot Battle vars.TopSequence,
  else the board's rise; online races their final result (pb_online_final). Demos: save_clip notes its ticks (g_pb_scene_demos), a run
  60 % inside a clip gets it, Rename Demo follows. The overlay (viewer/examples/pb_overlay.hpp: CeListKit = render_mod_list's drawing,
  PbOverlay runs / sessions views): Tab, the PBs crossbar row (ce_pbs_icon.hpp trophy; "#Party Play" above Exit Party Play, online
  Multiplayer under the Player List), the Party Play map's PBs type (All Sessions + the party sessions), the mod page's Open PB
  Leaderboard. While open the pad is its (main.cpp pb_pad: the frame's readers get a neutral pad); A on a run with a demo opens it in the
  Replay Editor over the game (this map's, with recorded frames) or loads it after a question (not online).
- Checked: ctest -E world_query_candidate 258/258 (new pb_book_units; crossbar_tests: the PBs row's places; mods_check: fourteen
  built-in mods; long_paths_runtime_opens caught plain std::ifstream / ofstream / exists, fixed to skate3::io). Launcher pytest 263
  passed. Hidden Party Play runs (scratchpad pb\pb_run.ps1, --script-live push-and-flick pad, SKATE3_PB_TRACE / SKATE3_TEST_PB):
  Berm Turn 22 then 125 (DPO), 1up_univ_01 313 then 746 (RunBestScore), Wrong Hole 11 then 22 (TopSequence); an F10 at a turn's end
  linked its demo; the pause row and the map list open the overlay; A on a linked run opened the Replay Editor on its 964 frames.
- Not run: an online game, Hall of Meat (the board's rise), a real pad's lock, the mouse, the Mods page row in a run.
- Then (user: "Why are buttons so large", "shrink em on most of the mod shi"): the host-drawn button hints at the game's own size
  (its map / pause hints: ~21-unit buttons beside ~21-unit words): 22 / 19 on the Mods list and the settings-grid pages (was 30 / 22),
  20 / 17 on the PB overlay; keycaps and the lamp editor's glyphs were already that size. 455471ac; ctest 258/258; shots checked.
- Then (user: "a compare against ghost would be sick, and maybe a setting to auto demo a pb would be cool"): the mod page's PB Ghost
  and Auto Save PB Demos (storage keys ghost / auto_demo, both on). A new PB with no demo saves its own run as "<game> PB <score>.s3demo"
  (pb_record -> pb_after_frame -> save_clip). The PB ghost (tools/deck_viewer/pb_ghost.hpp): Party Play scenes keep a skater + board
  extra actor pair (own bundles, "<folder>/./<name>", so its see-through look is its alone); the best run with a demo that began within
  10 m of where the player's run began (R lines now keep the run's ticks in its demo and its start) plays from its demo's track at the
  same tick into the run, opacity 0.5 (TU3's ghost), "PB <score>" over it. Hidden 1-Up runs (scratchpad pb\pb_ghost_run.ps1,
  --script-realtime keeps demo history on): the same inputs gave the ghost and the skater the very same board positions all run; a
  round at another spot hid it (293 m); new PBs saved their demos.
- Then (user: "the demos literally pack the skater recipe in just use that, also with the auto demo put them in a subfolder in the demos
  thing, and in the load demo have it click that folder then have the list be that"): the ghost wears its demo's skater (the header
  profile built as online builds a created skater, swapped with ActorSwap::keep_look so it stays see-through; ghost scenes keep
  live_actor_looks); auto PB demos go to demos\PBs; Load Demo shows subfolders as rows (EditorModel::open_demo_folder, "Back to all
  demos"). Video: notes folder ce-new-mods\pb_ghost_video.mp4.
- Then (user: "do the PBS ghosts show up online btw, ovs only for U ... where is the toggle to turn on and off auto demo pbs, make this
  entire like pb system a togglable mod in the mods section, it should be inbuilt"): the ghost online too (a scene with online puppet
  slots keeps its pair; the watch starts it on this game's own turns, player >= 0; drawn here only). It already was a built-in mod with
  both switches on its in-game page; the LAUNCHER had no card for it because it lists the game's mods from config.ini [mods] lines and
  the user's config.ini is older than the mod (no pb_leaderboard, custom_font, custom_challenges, movable_hud lines; copy_my_gamedata
  copies it over make_playtest's add_missing_keys). Now the launcher adds missing [mods] lines at its start from the default config.ini it
  carries (bundled_game.add_missing_mods, GameSettings.add_missing; valued by the game's own local\mods.txt switch, else the default), and
  its PB Leaderboard card has PB Ghost / Auto Save PB Demos (main_window MOD_PAGE_SWITCHES -> gamedata\cache\files\local\mod-data\
  pb-leaderboard\storage.txt). Also: an online game's final result of 0 points is no longer a score (it had auto-saved "PB 0").
  Checked: launcher pytest 265; hidden online Own the Spot alone on the local 0.3.7 server (scratchpad pb\pb_online_run.ps1,
  --online-start-alone; a 1-Up needs two players): "PB_GHOST slots from actor 14" after 7 puppets, the ghost shown on each turn from
  the spot (0.0006 m apart), the demo's skater swapped in 53 ms. mods_builtin fails now and then under parallel ctest: its
  %TEMP%\skate3_mods_check folder is shared with other worktrees' ctest runs (passes alone).
- Then (user, the PB Leaderboard page at 1600x900: "you made it so you literally cant see it on the screen", "that still really
  fucking wide bro"): the settings panel is as wide as its widest row and the page's notes ran to 183 characters, so the panel ran past
  both sides (title and switches off screen). The notes are six short rows now (<= 56 characters, the other pages' size), and
  OptionsScreen::render_list fits a mod page that is too wide as it already fitted a too-tall one (one scale, centred). Hidden run
  (scratchpad pb\mods_page_run.ps1, --menu-input screen=Mods, 9 downs, select): the page is the Mods list's width. 5eb3157e.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-11): CE main 1cdd2141 merged into the branch (75b1b40f, ctest
  -E world_query_candidate 257/257), main fast-forwarded. Not pushed; playtest not rebuilt. New Mods test folder build 162538 (the
  user's own game data copied in; its launcher.exe added the four missing [mods] lines to that copy's config.ini at its first start)
  is from before the page fix.

OLD SHADER CACHES ARE DELETED AT START-UP (2026-12-11, CE main session, committed on main; user: "the vulkan files in
  ...\local\cache are they the only shader caches" -> "Yes, do it"). Details: docs/rendering/WORLD_MATERIALS.md "Old caches".
- Was: one vulkan-map-*.cache per shader build / driver / device, never deleted, plus .<pid>.tmp saves cut off by a close; the
  user's My version local/cache was 3.7 GB with 69 MB in use.
- Now: the first cache load of a run (vk_renderer.cpp remove_stale_map_caches) keeps the current file and the most recently used
  other one if used within 7 days, keeps .tmp younger than an hour, deletes every other vulkan-map-* file (shader_cache_files.hpp,
  rendering_tests test_stale_shader_caches). The loaded cache's time is set to now (its last use).
- State: on CE main, not pushed; playtest not rebuilt.

ONLINE: SKATE 3'S DOWNTOWN NORTHWEST HAS A KEY OF ITS OWN (SAN VANELONA HAS A freeskate_downtown_west TOO) (2026-12-11, CE main
  session, committed on main; user: "Yes, fix it"). Details: research/ONLINE.md last section.
- Was: both places used the retail key, so with the player's Skate 2 world a Skate 3 Downtown player and a San Vanelona player could
  share one game on different maps; the main checkout's online_places / online_places_retail failed "a key of its own" (worktrees
  pass: no ..\skate 2 data, San Vanelona not listed).
- Now: online_play.hpp shares_san_vanelona_name -> free_skate_key "skate3-native/freeskate_downtown_west" for the Skate 3 place;
  San Vanelona keeps the Skate 2 port's key; every other place unchanged. Older CE builds meet new builds' San Vanelona players there.
- State: on CE main, not pushed; playtest not rebuilt.

PERFORMANCE PASS: THE WORLD SHADER'S UNUSED CODE OUT OF ITS REGISTERS (SURFACE DETAIL ON RETAIL MAPS, A LEAN WORLD PIPELINE WITHOUT
  WATER / SKY / GLASS, THE SUBGROUP'S LAMPS), THE SKY'S SHADER SETTLE
  (2026-12-11, branch `perf-pass` from CE main 9b010e2f, worktree ..\.CLAUDE WORKSPACES\skate3-ce-skate1-perf; user: "research
  optimization techniques and try to get our game running better"). Details: research/PERFORMANCE.md section 16.
- Now (all exact, the picture unchanged): (1) a map with no Surface Detail material compiles OFF_DETAIL out (map_host_detail; world
  168 -> 128 registers, skater 247 -> 168); (2) variants carry mp_world_lean (map.frag S3_CLASS_NO_WATER | NO_SKY | NO_GLASS, a third
  fragment library), drawn for the clusters without DrawCluster::full_class (split_class ranges, same order); (3) the variant mask is
  not settled while a custom sky decodes (render::host_sky_pending): no cold set compiled for the sky-less mask after an update;
  (4) map.frag host_lamp_mask ORs the lamp masks over the subgroup (frame flags.z), which made the driver's code faster.
- A/B switches: SKATE3_MAP_CENSUS=0, SKATE3_LEAN_WORLD=0, SKATE3_LAMP_UNION=0. Diagnostics: SKATE3_FORCE_OFF=<hex>,
  SKATE3_MAP_FRAGMENTS=2, SKATE3_LAMP_STATS=1. fragment_subgroup_vote() now also needs subgroup arithmetic (else the *plain shaders).
- Measured (user's settings, 1440p, RTX 4070 Ti SUPER): DownTown 340 -> 385-390 fps; University 232 -> 252 (after 1-3 -> after 4).
- Tried and dropped: an alpha-tested depth pre-pass (University 234 -> 211: its overdraw is leaf cards' transparent parts).
- Checked: ctest -E world_query_candidate 256/256 (hud_colour_dump / _check do not build with this worktree's /Zi: C1128, untouched),
  skate3_rendering_tests incl. new split_class checks; tick-paced stills new vs old paths 0 px (DownTown, Industrial, University spawns;
  DownTown high view 6 px <= 2 levels = its run-to-run noise).
- Not tried: Normal physics / other weathers / Performance Mode / MSAA on with these changes; AMD / Intel GPUs (the speed of (4) is
  NVIDIA's code generation); a hand-played look.
- State: MERGED into CE main on the user's word ("Merge into CE main", 2026-12-11; rebased onto 45430afd first: ctest 256/256,
  DownTown 390 fps). Not pushed; playtest not rebuilt.

REPLAY EDITOR IN ONLINE FREE SKATE (TU3'S ONLINE_FREESKATE CREATE TAB); STILL NOWHERE ELSE ONLINE (2026-12-11, branch
  `replay-editor-freeplay` from CE main 45430afd, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "Replay editor doesn't exiat in
  freeplay, it shouldn't exist anywhere else online but in a freeskate U can go on replay editor"). Details: research/REPLAY_EDITOR.md 8.
- Now: CrossbarMenuModel::online_row_enabled turns ReplayEditor on in ONLINE_FREESKATE (TU3's table has it there; ONLINE_CHALLENGE has
  no Create tab); Back during play stays refused online (TU3). A round loading while the editor is open leaves it
  (EditorHost::request_exit). Offline Free Play: TU3's FreePlay table has Create > ReplayEditor and the port shows it (unchanged).
- Test aid: SKATE3_CROSSBAR_ROWS=1 logs every mode's table once (CROSSBAR_TABLE) and the rows of each crossbar opened (CROSSBAR_ROWS).
- Checked: ctest -E world_query_candidate 256/256; local 0.3.7 server, --online-join: the Create tab with ReplayEditor, pause / right / A opens it, clean shutdown.
- Not checked: the round-loading exit, the editor's quit online by hand, offline Free Play by hand (hidden Free Play arrivals freeze).
- State: MERGED into CE main on the user's word ("merge that into main", 2026-12-11, CE main session) on top of the perf-pass merge
  8d7db05c (no code overlap: the branch is menu / replay code, perf-pass is renderer code). Not pushed; playtest not rebuilt.

SWAP SKATER / EDIT SKATER: THE SKATER BUILDER'S CACHES HAVE A MEMORY LIMIT (2026-12-11, branch `swap-skater-items` from CE main 6446b366,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "the swap skater thing if you save too many alot of items just stop working it
  seems to happen more with the items that are like skate 1/2 MQ", "items just not showing up at all, it was a friend he had like 20",
  "Just fix what U think is the issue"). Details: research/SKATER_SETUPS.md "Memory: many saved skaters".
- Not reproduced here (no log from the friend). Cause found in the code: CasLiveSkater kept every decoded texture and every built part
  material (one per item + colour / stamp / tattoo placement, each with its full maps; Skate 1 / 2 / marquee / pack maps as RGBA; a
  tattooed part 64 MB) for the whole process.
- Now: after each build (the only one running) the entries no build since its start used are dropped, least recently used first, down
  to SKATE3_CAS_CACHE_MB (default 512, 0 = no limit); part shapes stay. SKATE3_CAS_CACHE_LOG=1 logs the size; drops log CAS_CACHE.
  Also: SKATER_PICKER says why a preview cannot swap in place (DebugViewer::replace_refusal).
- Checked: ctest 255/256 (mods_builtin failed a HUD Colours / Realistic Mod saved-value check while another session's game ran
  from the skate1-perf worktree on the same local\mod-data; alone it passed); 20 saved skaters (the user's 4 + 16 made with skate3_skater_setup_tool) previewed in place on a scratch
  copy of the user's profile / packs / config: no limit 145 MB of caches; 64 MB limit drops after nearly every build and the 64 model
  files both runs built are byte for byte the same.
- Not checked: the friend's PC; a long Edit Skater session by hand.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-11). Not pushed; playtest not rebuilt.

THE LIVING WORLD IS REMOVED: NO PEDS, TRAFFIC OR AI SKATERS IN THE OPEN WORLD (SKATE 3'S AND SKATE 1 & 2'S); NO PEDS / CARS PAGE, NO
  LIVING WORLD ROW, NO living_world KEY (2026-12-11, branch `remove-classic-peds` from CE main 9b010e2f, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "the Peds thing we added a few days ago just remove it, people don't want it even as a
  option", then "remove skate 3s living world too and remove the option in other too"). Details: research/LIVING_WORLD.md (top note,
  and "Classic worlds" (REMOVED)).
- Skate 3's living world (second commit): config.ini living_world is read and ignored and taken out of a player's file with its comment
  (retired_top_keys), not in the default file (make_playtest.py's template check now looks for exposure_ev); no Mods > Other row, no
  session value. The system stays for Call Skater / a challenge's leader / NPC lines (lw_called_only) and the developer flags
  (--living-world, --lw-*; a demo recorded with it on replays with it). Free Play's X Settings (traffic / pedestrians / AI skaters)
  is the retail menu and stays; its sliders have nothing to act on.
- Gone: the classic-peds work (c2dea8c8 / 4b9d0397) and the Peds / Cars page (59d275d6): living_world_data.cpp's Skate 2 / Skate 1
  builders and the two palette headers, main.cpp's classic livingworld.big / g_classic_* / lw_classic_only / lw_world_name, the Skate 1
  ped / car material names (debug_viewer.cpp), ModManager::set_other_pages, the mods_check Peds / Cars block (first commit; Living World
  was a row of Mods > Other again, then went in the second).
- config.ini: classic_pedestrians / classic_traffic are read and ignored, and remove_retired_keys (was remove_retired_mod_keys) takes
  them and their comment out of a player's file before the first heading (the launcher would list them as switches).
- Kept: the multi-mesh part reader (cas_part_geometry mesh_index / cas_part_mesh_count, marquee_skater.hpp).
- Checked: ctest -E world_query_candidate 256/256 (mods_builtin without the Peds / Cars block; playtest_config_exposure: the retired top
  keys and their comment leave a file, the same names under a heading stay). Hidden runs, living_world = on and a config.ini with
  classic_pedestrians / classic_traffic: "removed classic_pedestrians, classic_traffic" and the file keeps the rest; San Vanelona and
  San Van (skate1_data = the Skate 1 ISO) census 0 keys, 0 pedestrians / 0 vehicles at ticks 1 / 301 / 601; University (Skate 3) 14-15
  pedestrians and 2 AI skaters as before.
- Checked (second commit): ctest 256/256 (playtest_config_exposure: no living_world in the default file; living_world /
  classic_pedestrians / classic_traffic and their comments leave a file). University with an old config.ini (living_world = on):
  "removed living_world, classic_pedestrians, classic_traffic", "living world off", 0 pedestrians / vehicles / AI skaters at ticks
  1 / 301 / 601 (the system still binds its called-skater slots: 0 pedestrian / 0 vehicle slots, as with it off before).
- Not checked by a person: the Mods > Other grid without the row; Call Skater / a leader after the change (their path is untouched).
- State: MERGED into CE main on the user's word ("Yes merge that into main", 2026-12-11). Not pushed; playtest not rebuilt.

ONLINE PHYSICS: TU3'S NETWORK-GAME PHYSICS IN ONLINE GAMES AND PARTY PLAY, A TOGGLE IN MODS > OTHER; ANTI-ALIASING MOVED TO VIDEO
  SETTINGS; SLOW MOTION REMOVED
  (2026-12-11, branch `online-physics` from CE main 1fa80df5, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "do 1,2,3,4"
  of the online physics notes, "add these under a toggle in the other section", "while you there move anti aliasing into video
  settings", then "just completely remove the slow motion thing from the game, also the online physics should be a toggle so
  players in party play can turn it on too"). Details: research/ONLINE_PHYSICS.md.
- Now: DeckLab::set_online (main.cpp before every lab.tick: Online Physics on and in an online game or a running Party Play party;
  the party's waiting players' own labs follow it; a played demo: its online_physics note) runs 25 solver passes (82763E00), no skater self-collision (825910D0), the online group table (827679B4: no
  4-4, 5-5, 5-6, 5-7) and at most 80 ground contacts (827642D8; a full buffer drops the rest, no throw), the prop pool too
  (dmo_physics.hpp). Mods > Other > Online Physics (config.ini online_physics, on by default; --online-physics 0|1). Offline nothing
  changes; old demos have no note and play offline physics. No peds/traffic online was NOT done. In Party Play with it on, the
  live skater passes through the waiting players (no knock-over).
- Slow motion: removed from the code (camera SlowMotionController, sim_rate.hpp + its test, main.cpp's clock factor); it had been
  switched off since 2026-11-29 (research/PARTY_PLAY.md section 18).
- Anti-Aliasing left Mods > Other for Game Settings > Video Settings (after Resolution Scale, OptionsScreen::set_anti_aliasing,
  value "(next map)" until a map is built with it).
- Checked: ctest -E world_query_candidate 257/257 (skater_shared_solve_stock: the online table differs only in its four pairs, 25
  passes; mods_builtin: Video Settings lists Anti-Aliasing after Resolution Scale, right picks 8x, "8x (next map)"); a clip_long
  demo recorded on the old build verifies bit for bit on this one; local 0.3.7 server: ONLINE_PHYSICS on at tick 9, a forced
  mid-turn bail ragdolls and ends clean (max 45 ground rows: the 80 cap not reached); an online demo verifies with its note.
- Checked (Party Play + slow motion): ctest 256/256 (sim_rate removed); clip_long from 2cc86cf3 verifies bit for bit; a one-player
  Party Play Spot Battle at The Kink: ONLINE_PHYSICS on as the party starts, a 2861-tick demo verifies bit for bit, on and off.
- Not tried: arms / head through the loose board on screen, bails into stairs, two players (online, or a 2+ player party).
- State: MERGED into CE main. Not pushed; playtest not rebuilt (the CE main session rebuilds it).

SCORING BOXES TAKE THE HUD COLOUR (2026-12-11, branch `hud-scoring-boxes` from GitHub main 2f2d3ac5, worktree
  .claude/worktrees/hud-scoring-boxes; asked through the CE main session, user: "can u make it so the scoring boxes change colour with
  the hud"). Details: research/PARTY_PLAY.md 31 "The HUD's colour".
- Better Party Play's Scoring Boxes outline = HUD Colours' glow colour, else its text colour; Retail / mod off = the old cyan. Read
  every frame (live); Party Play and online use the same draw. Outline only, alpha as before.
- Checks: build/game Release; ctest -E world_query_candidate 256/256; hidden Party Play runs at The Kink with Red, Lime and Retail
  (red / lime / cyan outlines). Not run: an online round (same code line), changing the colour mid-round by pad.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - HUD Scoring Boxes`, build 121105 (no launcher.exe; config, profile,
  input_configs and weather copied from F:\downloads\New folder (9)\gamedata).
- State: merged into CE main and pushed 2026-12-11 (user: "just push").

GRAPHICS OVERHAUL: DEPTH OF FIELD AND MORE FOG SETTINGS (2026-12-11, branch `gfx-dof-fog` from CE main 0b56db24, worktree
  .CLAUDE WORKSPACES/skate3-ce-gfx2; asked through the CE main session, user: "could u add dof settings and make more fog settings for
  like darker fog"). Details and costs: research/modding/ATMOSPHERE.md "Fog look and Depth of Field".
- Sky & Fog: Fog Style (Default / Dark / Night Mist / Smog / Thick, Custom), Fog Density, Fog Start, Fog Brightness, Fog Colour; saved in
  presets (optional keys). Default = the fog exactly as before (0 px different from main in 4 scenes).
- New Depth of Field page (main page after Water): Off by default; Focus Skater (follows the player, replay camera too) or Distance,
  Blur Strength, Sharp Range, Blur In Front. Half-size separable pass after the AO: +0.15..0.21 ms at 1440p on the 3070. Fog styles cost
  nothing measurable.
- Checks: build/game Release clean; ctest -E world_query_candidate 257/257 (mods_check: the new rows, Dark style, DOF on / off; the
  overhaul's section list gained Depth of Field); hidden GPU runs and screenshots (scratchpad). Not checked: a real play session with
  DOF in a replay, MSAA on with DOF (resolve path shared with the AO).
- State: merged into CE main and pushed 2026-12-11 (GitHub main 8f527506, after the user said "Push it"). Test folder `.TESTING BUILDS\Skate 3 Community
  Edition - DOF Fog` (build 120904).

REPLAY EDITOR IN FREE PLAY AND ONLINE FREE ROAM (2026-12-11, branch `freeplay-replay` from CE main 1fa80df5, worktree
  .claude/worktrees/freeplay-replay; asked through the CE main session, user: "online freeplay"). Details: research/REPLAY_EDITOR.md
  section 1 "Free Play and online".
- Offline Free Play: already worked (row + Back, play / scrub / edit, quit back to Free Play with no reload, recording restarts).
- Online: Mods > Other "Online Replay Editor" (config.ini online_replay_editor, default on): Back and Create > Replay Editor in the
  lobby / free skate, never during a round (loading or running); a round loading closes the editor; while it is open the session
  resends the last sample (online_play.hpp set_held_still) so the others keep seeing the skater.
- Checks: build/game Release clean, ctest -E world_query_candidate 257/257 (playtest_config with the new key); hidden offline Free
  Play run (row, RB, RT, A, quit, Back, quit, pause); two hidden clients on a local 0.3.7 skate2-server (throwaway key in the
  scratchpad, not the release key): A opened / left the editor twice in ONLINE_FREESKATE, B traced TestA every 2 s with no gap,
  no kick. Not checked: a round loading while the editor is open, the toggle Off in game, a real pad, the official server.
- State: merged into CE main 2026-12-11 and pushed (GitHub main). Test folder `.TESTING BUILDS\Skate 3 Community Edition - Online
  Replay Editor` (build 761204, playtest preset from the branch; the user's config / profile / input_configs / weather copied).
- Seen on the way: a hidden run of a PACKAGED exe (this folder and the older Lamp Fix folder alike) records 0 replay frames, so Back
  is refused there; the dev exe (retail University.skate) records. Real play in the user's builds records (their log: 7320 frames).

PENCIL STACHE GOATEE: A NEW FACIAL HAIR STYLE FROM THE USER'S REFERENCE PHOTO (2026-12-11, branch `pencil-goatee` from CE main 1fa80df5,
  worktree .claude/worktrees/pencil-goatee; user: "make this beard" with a photo, then "stash needs to be a little thicker" and "the bottom
  chin looks wrong way too square"). Details: research/CREATE_A_SKATER.md "Eyebrow colour and more facial hair" (Pencil Stache Goatee).
- Now: face_hair.cpp kStyles has a 25th style, `new_pencil_goatee` "Pencil Stache Goatee" (after Friendly Chops), cut from Skate 3's full
  beard like the other new ones (cut_style): a pencil moustache along the top lip thinning and dipping at the corners, a small soul patch
  under the lower lip with a gap, and a rounded band along the chin's lower curve (thickest in the middle, rising at the sides) with a
  little under the chin. Cheeks, jaw sides, neck clean. Takes the Facial Hair colour row like the other styles. The reference photo is in
  private/reference/ (gitignored, never committed).
- No thumbnail: the Facial Hair row is a text selector (option 67, "< Style >"); no facial hair style has a picture, so none was made.
- Map rows learned in game: the chin's front is rows ~295..335 of the head map, below ~345 is under the chin (a block at 324..366 only
  showed as a strip).
- Checked: ctest -E world_query_candidate 256/256; skate3_foreign_cosmetics_tests with the game data PASSED (the style covers 5131 texels
  on a light and a dark man; SKATE3_FACE_HAIR_SHEET looked at). Hidden Edit Skater runs (set private/cas/CreateSkater.skate from the
  playtest source, --scene-picker --cas, Body Mods > Facial Hair > 18 x right): the row reads "Pencil Stache Goatee", the face close up
  matches the photo; Face Mods > Chin Length moved: the beard stays on the chin.
- Seen, not this change: a square patch of different shading right of the nose on every new style (also on Chin Strip / Van Dyke).
- Not checked: online with two games (a FaceHair_new_pencil_goatee tint line, like the other styles), a real pad.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Pencil Goatee`, build 121101 (no launcher.exe; config, profile,
  input_configs and weather copied from the user's). State: MERGED into main (8ca3c5b3) and pushed.

SMOKEY'S CHALLENGES ONLINE: THE PACKS' SESSION SPOTS ARE ONLINE GAMES BETWEEN CE PLAYERS WITH THE SAME PACK (2026-12-10, branch
  `smokey-online` from CE main 2aea8528 + e9f9cb8c, worktree ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "the smokey challenges,
  make em work online"). Details: research/modding/CUSTOM_CHALLENGES.md "Online", research/ONLINE.md "Challenge packs online".
- Now: main.cpp lists every installed pack's games with the online challenges (online_play.hpp ChallengeInfo::pack, `cc_<id>`), key
  this port's own: the id + challenge_packs_online.hpp `online_rules` (TimeLimit / CumulativeScoring, `/pack=<id>@<version>`, the
  challenge's type, world, start, waiting spot, area), so only Community Edition players with the same pack meet. Map: the world's map
  stem (WorldDirectory, as the Party Play row travels); a world with no map here leaves its games out; the Skate 3 DLC parks are
  `online_play::pack_worlds()` (world_of, the Sessions tab's place name). The round host runs them as Party Play does (load_custom with
  challenge_packs::custom_of), arrival at the start (slots 1.2 m apart).
- The Online Challenge Map (mission_host.hpp OnlineMap::packs): in their type's Versus list under their pack group's header, after the
  custom maps, sorted; the Game filter by their world (Skate 2 and its DLC worlds under Skate 2). While the Custom Challenges mod is off
  the map, the Sessions tab and Quick Match leave them out (they stay registered: the mod switches in the game). Also: a Skate 2 DLC
  world's session in the Sessions tab is named by its world ("Community Center (Skate 2)"), not "Industrial".
- Checked: ctest -E world_query_candidate 257/257 (online_places: a pack world's travel; online_places_retail: the packs' rows under
  their groups, sorted, the Game filter's Skate 2 lists only Skate 2 pack games). Two hidden clients on the local 0.3.7 server
  (scratchpad pack_duo.ps1: --online-challenge cc_s3c_library_entrance, --mods off --mod custom-challenges=on, --online-turn-trick
  with a --script-input / --script-realtime pad): "ONLINE 97 challenge pack games" on both; host and joiner arrive at the start
  (231.52, 99.46, -438.26) and the next slot; "runs on the retail game ots_dwtn_02_ol with TimeLimit 20, CumulativeScoring true";
  turns pass A -> B -> A -> B, A's line 1,765 ("Spot Owned!"), B's 1,666, the same board on both games; a round 1 turn ran its 20 s
  past its line; round 2's turns ended at a bail (the retail Session Spot rule).
- Not run: the map's rows on screen, the mod switched off in a run, a pack game in a DLC park or a Skate 2 world online.
- State: MERGED into CE main. Not pushed; playtest not rebuilt (the CE main session rebuilds it).

SMOKEY'S CHALLENGES ARE SESSION SPOTS (PACK 1.2.0): A TURN NO LONGER ENDS WITH ITS FIRST LINE (2026-12-10, branch `smokeys-sessions`
  from CE main 2aea8528, worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "it only runs for 3 seconds before like
  blackscreening and going to the next round it only started doing this with switching em to spot battle", then "make em all session
  spots"). Details: research/modding/CUSTOM_CHALLENGES.md "Session Spots".
- Cause: as Spot Battles (1.1.0) they ran on Wrong Hole's record (ots_dwtn_02_ol: CumulativeScoring false, NumSequencesToEndTurn 1), so
  the turn ended 2 s after its first line. TU3's Session Spots have the same NumSequencesToEndTurn 1 (Megapark ots_univ_10_ol, 11, 12,
  indu_06; dwtn_05 10) with CumulativeScoring true: the turn runs its TimeLimit and its lines add up.
- Now: the pack format's `session_spot` (challenge_packs.hpp type_of = 53, `Challenge::session`); challenge_packs_party.hpp custom_of puts
  CumulativeScoring = true over the template (as a custom map's session_spot box). import_comp_menu.py writes session_spot for all 97
  (pack 1.2.0, info.json text); the launcher's type list (backend/challenges.py TYPES) has it; docs/MODDING.md, README.
- Checked: ctest -E world_query_candidate 257/257 (challenge_packs: session_spot = 53 + session, the pack's 97 Session Spots); launcher
  tests/test_challenges.py 8/8. Hidden Party Play runs (cc_s3c_berm_turn, Berm Turn, 20 s, --party-flag press_a=0, a two-ollie pad
  script): "runs on the retail game ots_dwtn_02_ol with TimeLimit 20, CumulativeScoring true", "scoring: Session Spot"; turn from tick
  340, a 299-point line at 511 and an ollie at 865, end_turn at 1614 (the 20 s and the drop). The same pack as spot_battle: end_turn at
  632, 2 s after the first line (the user's bug).
- Online: the online-sync session lists the packs on the Online Challenge Map (its commit a7e91d71 needs this one).
- State: MERGED into CE main. Not pushed; playtest rebuilt after the online part.

SKATE 1 MAP RAN UP TO ~100 FPS BELOW SKATE 2: THE FAR CITY IS SKATE 1'S OWN PROXY WORLD NOW (2026-12-10, branch `skate1-perf` from CE
  main 44ae83de, worktree ..\.CLAUDE WORKSPACES\skate3-ce-skate1-perf; user: "The skate 1 map performance is like really bad ... the
  same spot in skate 2 ... skate 1 is like nearly 100 fps lower", and "this is not going into this playtest so keep branch seperate till
  next playtest"). Details: research/SKATE1_WORLD.md 5c "Far city".
- Cause: every 200 m cell outside the stream tile's 5 x 5 block drew its far (low) copy, so the render thread culled / recorded the whole
  city (Library street: 65k blocks, 786k triangles, cull 3.0 + record 3.3 ms, 269 fps; Skate 2 there 406). Retail draws
  DIST_ProxyWorld.rx2 (4k triangles) beyond the block instead (diffusezclip.psh proxyClipXZ = tile centre +- 500 m, UpdateProxyMap).
- Now: world_district.cpp reads DIST_ProxyWorld + its 7 textures (DIST_ProxyHulls stream; visit_skate1_world takes a stem), cuts it on
  the 200 m grid (skate1_world split_skate1_by_cell), one asset per cell "c<x>_<z>_proxy"; debug_viewer Skate1Lod draws a piece while
  its cell is outside the block and draws nothing of the stream there. A / B: SKATE3_SKATE1_PROXY=0 = the old rule.
- Measured: Library street 269 -> 631 fps, Library high 451 -> 671, over the city 470 -> 584, Urban Res top 141 -> 561, School 127 -> 183,
  X Games 210 -> 242, Cathedral 587 -> 607 (Skate 2 at the shared spots 406 / 491 / 399). Same picture at street level; from high up the
  far city is the proxy's terrain and buildings (was black gaps at the edges).
- Also: SKATE3_LIST_LOCATIONS=1 (every Skate 1 / 2 Locations row's place), skate3_district_check --skate1-textures.
- Checks: skate3_asset_tests 1680 (new: a stream by stem, the grid cut keeps the area, cells by floor); ctest -E world_query_candidate 256/256 (the 257th, the HUD colour
  check, did not build in this worktree: C1128 /bigobj under its /Zi symbols configure; its files are untouched); hidden runs
  (proxy on / off) at 7 spots, a teleport trip (the tile switches, exit 0). Seen, not from this change (same with
  SKATE3_SKATE1_PROXY=0): SKATE3_TEST_TELEPORT drops every other Skate 1 location teleport in one run.
- Not done: the hulls (DIST_ProxyHulls models, retail's stand-in while a block cell streams in); a hand-played look; Normal / Hardcore.
- State: MERGED into CE main on the user's word ("are you nearly done, cause if so well put ts in main", 2026-12-10; first they said
  to keep it apart until the next playtest). Not pushed; playtest not rebuilt.

SKATE 1 CHALLENGE TITLES: "THE WALRUS" -> "The Walrus" (2026-12-10, branch `skate1-titles` from CE main 36d52132, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "change all skate 1 challenges to not have the Skate 1 - at the start ... remove the
  allcaps thing ... THE WALRUS becomes The Walrus").
- skate1_party_play.hpp `title()` (the banner and the leaderboard's heading, Party Play and online) = `map_title()`: no "Skate 1 - ",
  the capitals in Title Case (the 25 names: "Are You Nuts?", "No Man's Land", "30 Stair Rail" ...), as the map rows already were.
- Checks: hidden Party Play run (skate1_mp_spotbattle_oldtown_warehouststeps): leaderboard "The Walrus / Session Spot";
  ctest -E world_query_candidate 257/257.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-10). Not pushed; playtest not rebuilt.

CUSTOM PICTURES NO LONGER SMEAR ACROSS CLOTHES AT SHALLOW ANGLES OR SMALL SIZES (2026-12-10, branch `picture-edges` from CE main
  f2cf355e, worktree ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "on shallow veiwing angles clothing item custom images get
  fucked up", "also if you make it really small it does this too" (a cross over the whole shirt back)).
- Cause: map.frag clamps a stamped part's decal coordinate half a texel inside the sheet, so outside the stamp the sheet's edge
  texels repeat (the retail clamped decal sampler; retail sheets are clear there at every mip). A player's picture is clear only in
  its 2-texel mip 0 border; the renderer's blitted mips average that into the picture's edge colours, and a minified fetch (a
  grazing angle, a small stamp) smeared them: streaks down the shirt's sides, a band / cross through a small picture.
- Fix (map.frag, HOST): for a player's picture (bank word 13) the i_decal fetch is clear outside the stamp's 0..1 square
  (s3_host_stamp_outside / s3_stamp_texel in s3_decal_grad / _lod; the word 13 ink pass skips it there), as
  assets::cas_tattoo_chart already samples the other tattoos. Retail sheets fetch as before. research/CREATE_A_SKATER.md "Render".
- Checks: ctest -E world_query_candidate 257/257. Hidden two-client runs on the local 0.3.7 server (B watching A, an opaque
  picture with a green frame on the stampable tee OuterTorso 801095192c838106, back placement): before, a tiny picture (scale 15)
  threw a green band round the whole torso and a big one (scale 2.2) a green line down the torso's side; after, both gone, the
  picture itself unchanged. Notes: side-session-notes ce-picture-edges.md.
- State: MERGED into CE main on the user's word ("eh its fine it works merge into main", 2026-12-10). Not pushed; playtest not
  rebuilt. (Also asked then: GIFs / AV1s showing a still frame; not reproduced with test files, the user said to leave it.)
BETTER PARTY PLAY'S SCORING BOXES IN ONLINE ROUNDS TOO (2026-12-10, branch `online-scoring-boxes` from CE main 44ae83de, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "driftys scoring areas, are meant to show up in online, they dont"). Details:
  research/PARTY_PLAY.md 31 "Online too".
- Drifty's Scoring Boxes (2037183e) drew only in Party Play. online_challenge.hpp `spot_boxes()` (SpotVolumes; Skate 2 graph rounds
  LocalSpotVolumes too) + main.cpp's online indicator draw, on the same Better Party Play switch; "anywhere" pack boxes not outlined.
- Checks: hidden runs on the local 0.3.7 server: The Kink (ots_univ_01_ol) outline on screen, none with the switch off; Swiss Cheese
  Moon (Skate 2 graph) 1 box. ctest -E world_query_candidate 257/257.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-10). Not pushed; playtest not rebuilt.

SMOKEY'S CHALLENGES CLEAN-UP: NO ROUNDS, NO SKATE IT MAPS, NO SKATE 2 OFFICIAL SPOTS, THE SESSIONS AS SPOT BATTLES (2026-12-10, branch `smokeys-cleanup` from CE
  main f2cf355e, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "all the round loading ones can go like hawaii round 1/2/3/4/5 ...
  all the 1 round 1ups needs changing into normal spot battles ... and all the ones that are like rio ... that are skate it maps we
  dont have in ours"). Details: research/modding/CUSTOM_CHALLENGES.md "The clean-up".
- tools/comp_sessions/import_comp_menu.py: the Round Loader's 61 rounds and the Skate It pages (Rio Riot Street / Mega) left out; the
  116 sessions are `spot_battle` with "area": "anywhere"; titles and ids lose "1-Up", groups "... Spots"; pack 1.1.0. Then (user: "all
  skate 2 official spots including vert can go they are in our build now") the Skate 2 Official / Official Vert pages too: 97 left.
- Format: optional "area" (challenge_packs.hpp): "anywhere" (kAnywhere, 20 x 10 x 20 km half box) or [x, y, z] half sizes; without it
  the 16 x 12 x 16 m box. A Spot Battle's line must touch the box (SpotVolumes) and the box is its out of bounds: hidden run, Car Park,
  push then kickflip: no score with the 16 m box, "Spot Owned!" with "anywhere".
- Checks: ctest -E world_query_candidate 257/257 (challenge_packs: 97 Spot Battles, area anywhere, no round / Skate It / Skate 2
  Official / "1-Up" title); launcher test_challenges 8 passed; hidden Party Play (DownTown.skate, cc_s3c_car_park, 2 players): 3 rounds, each turn
  ends 2 s after its line (retail NumSequencesToEndTurn 1), Challenge Complete, results.
- State: MERGED into CE main on the user's word ("rebuild the mod and merge into main", 2026-12-10); the rebuilt Smokeys
  Challenges.sce (1.1.0) copied to build-dist\Distributable mods (over the 1.0.0 one). Not pushed; playtest not rebuilt.

BEARD COLOUR OF ITS OWN; A HAIR COLOUR LEAVES BROWS AND BEARD ALONE (2026-12-10, branch `face-colours` from CE main f2cf355e, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "the eyebrow and beard thing are meant to be seperate from the hair in color they
  currently are not"). How it works: research/CREATE_A_SKATER.md "Eyebrow colour and more facial hair" (Beard colour, Hair colour leaves
  them alone).
- Facial Hair: colour row (option 132) + Colour sliders + Colour Code on Skate 3's heads (men); record colour slot 26; `tint FaceBeard`
  for one of the game's beards (FaceHairBuilder: clean shaven twin under it, its hair drawn again), a new style takes the colour as before.
- CasSession::keep_face_colours before Edit Skater sets the hair colour: brows / beard that follow the hair keep the old hair colour.
- Checks: skate3_foreign_cosmetics_tests: every bearded Skate 3 man's head (336, browless ones aside) has its clean shaven twin; the
  seven game beards in a colour on a light and a dark man (SKATE3_FACE_HAIR_SHEET looked at: no black beard left under); a session:
  new hair colour leaves brows + beard in the old one, FaceBrow / FaceBeard lines, record keeps slot 26. online_net_tests: FaceBeard
  passes checked_profile_text. Hidden Edit Skater runs (`--scene-picker --cas --physical-skater --character
  local/cache/skaters/default.s3skater`; Body Mods is the first row, Facial Hair has no B, A leaves it): the Colour row + sliders +
  code show, a green preset turns the Billy Goat green, pink hair leaves the goatee and brows brown. Seen: a beard switched to the
  decal path is a little warmer than the painted one (Drifty's PROVISIONAL kShine).
- State: MERGED into CE main on the user's word ("Commit and merge", 2026-12-10). Not pushed; playtest not rebuilt.

PEDS / CARS: SKATE 1 / 2 MAPS RUN THEIR OWN PEDS AND TRAFFIC WITH THE LIVING WORLD OFF; MODS > OTHER > PEDS / CARS (2026-12-10, branch
  `peds-cars-menu` from CE main 42332862, worktree ..\.CLAUDE WORKSPACES\skate3-ce-mods-ui; user: "i went on my game yesterday and it
  just wasnt there", "add this to other section in mods called peds/cars clicked pulls up a submenu to toggle them on and off").
- Cause: the user's config.ini has living_world = off, which held every population back, the classic maps' own too (their last run's
  log: living world off, 0 pedestrians, 0 vehicles).
- main.cpp `lw_classic_only`: a Skate 2 / Skate 1 map starts the living world with the living world off (no AI skaters then:
  policy.ambient_ai 0); its Skate 1 & 2 switches apply at once (the sliders). Logged "LIVING_WORLD classic map with the living world off".
- Mods > Other > Peds / Cars (ModManager::set_other_pages: a page an Other row opens): Living World (moved from Other), Skate 1 & 2
  Pedestrians, Skate 1 & 2 Traffic; the Video Settings rows (OptionsScreen::set_classic_population) are gone. Keys unchanged.
- Checks: ctest -E world_query_candidate 257/257 (mods_check: Other > Peds / Cars opens its page, a toggle switches, Video Settings has
  no such rows); hidden runs: San Van with living_world = off: 15 peds, 6-10 cars, 0 AI skaters; the Other page and the Peds / Cars page.
- State: MERGED into CE main on the user's word ("Merge it", 2026-12-10). Not pushed; playtest not rebuilt. REMOVED 2026-12-11 (the
  user: "people don't want it even as a option"; see SKATE 1 & 2 PEDS AND TRAFFIC REMOVED above).

COLOURED GRIPTAPE KEEPS THE TAPE'S SCRATCHES (2026-12-10, branch `grip-fixes` from CE main b0a65b1a, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; user: "colored griptape has no scratches and going to a different boards that aren't the
  customizable one makes the griptape go back to being whatever default preset you chose"). Details: research/CREATE_A_SKATER.md
  "Griptape colour and graphic" (The tape's own shading).
- Scratches: paint_griptape (assets/src/griptape.cpp) replaced the deck's grip with the colour times a made-up grain, so the deck's own
  grain and worn patches went. The colour (and a picture on the grip) now takes the tape's own shading against its median
  (tape_median / on_tape): darker scales down, lighter goes towards white. griptape_tests: "a coloured grip keeps the tape's scuffs
  (pale) and dirt (dark)"; the deck maps sheet (SKATE3_GRIP_SHEET) shows the scuffs round the trucks through a red grip; a red grip's
  average between the trucks 204,25,25 -> 194,27,27.
- Board switch: NOT REPRODUCED. Hidden Edit Skater runs (this build): a preset grip colour on the Customizable Board, then Dyrdek
  Relentless worn (Edit Deck > Accept), Griptape reopened: the grip still red; the other order (brand deck first, then presets) paints
  each preset. Waiting on the user's steps (a slider / typed colour, a picture, or in the game after Finish).
- Checks: ctest -E world_query_candidate 256/256 (build/game Release). State: committed on `grip-fixes` and MERGED into CE main on
  the user's word ("merge it and I'll test when I get home", 2026-12-10). Not pushed. The board switch waits for the user's test.

CUSTOM PICTURES BETWEEN PLAYERS; GIF AND AV1 ON EVERY CUSTOM PICTURE (2026-12-10, branch `online-sync`, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "add support for GIFs and mp4s including av1 on all custom like logos tattoos n
  all that, and secondly the clients aren't streaming the custom images just the custom textures attempt to do this without
  modifyibg wispps server"). Details: research/ONLINE.md "Custom pictures between players".
- Online (no server change: the Rust port 0.3.7's custom items extension carries them as ordinary S3CI items): a look's stamp_png
  pictures (Custom Logos on clothes, hats, tattoos) go as items slot CustomPicture, key 0xCE63.. from the line (online_items.hpp
  worn_pictures / make_picture_item / picture_frames); a moving one as up to 6 pages of frames. checked_profile_text keeps valid
  stamp_png lines; the receiver draws them as net-png:<hash>.png/.gif from memory (assets::set_streamed_cas_graphic) via
  online_pictures_text, never a file the look names; the look key gains #pictures. Deck and grip pictures too: a puppet now rides
  the player's own board (CasLiveSkater::board_for_puppet + marquee_board_model, swapped onto its board instance; the stock board
  again for a look without one).
- GIF: Custom Logos takes .gif (WIC GifReader with frame disposal and delays, assets/local_cas_video.cpp), played like an MP4.
  AV1 MP4s decode through Media Foundation with Windows' AV1 Video Extension; without it the drop message names the codec
  (local_cas_graphic_problem). Tattoos and the grip no longer refuse moving pictures (the grip and a zone's extra tattoos show
  the first frame). Custom Logos 1.1.0.
- Checks: two hidden clients on the local 0.3.7 server (pictures_e2e.ps1): a PNG, a GIF (48 frames) and an AV1 MP4 (72 frames)
  sent, received, checked, drawn; B's screenshots show A's GIF arm tattoo moving, A's own board with the GIF under the deck and the
  MP4's first frame on the grip; a second run from the cache. ctest
  -E world_query_candidate 256/256. NOT RUN: a GIF / MP4 dropped and worn by hand, the public server, an older build alongside.
- State: committed on `online-sync` and MERGED into CE main on the user's word ("Yup merge", 2026-12-10). Not pushed.

SKATE 2 DLC FROM THE LAUNCHER'S PACKAGES (gamedata\skate2\DLC) (2026-12-10, branch `online-sync`, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "So the skate 2 dlcs challenges still don't show up in party play/online
  bro"). Details: research/SKATE2_WORLD.md section 7.
- Cause (the user's My version last_run.log: "0 in 0 DLC worlds, 0 DLC vaults"): skate2_data is the Skate 2 disc image (its data
  is read inside it, no dlc folder beside it) and the launcher keeps the player's packs in gamedata\skate2\DLC as Xbox 360 STFS
  packages named by hash (no .big files): skate2_dlc_packs read only an extracted <data>/../dlc.
- Fix: main.cpp sets SKATE2_DLC = <--config's folder>\skate2\DLC; assets skate2_dlc_packs looks there first, mounts each package
  (game_volume mount_container, as Skate 3's DLC) and lists the .big files inside, then the extracted folders as before.
- Checks: hidden runs with the user's layout (the ISO + copies of the user's 6 packages beside a scratch config.ini): "36 in 5 DLC
  worlds, 3 DLC vaults", "25 in its DLC worlds, 5 DLC worlds with free skates" (0 before); Community Center loads from its
  package (picture). ctest -E world_query_candidate.
- State: committed on `online-sync` and MERGED into CE main on the user's word ("Yup merge", 2026-12-10). Not pushed.

EDIT SKATER: THE OTHER GENDER'S OUTFIT IS KEPT BETWEEN RUNS (2026-12-10, branch `ce-bugs-dec09` at CE main 9c75fbba; user:
  "switching genders now just sometimes resets the skater completely"). Details: research/CREATE_A_SKATER.md "Closet kept between runs".
- Within a run the switch was right (hidden run: a cap came back after male -> female -> male). TU3 keeps the closet in the save; the
  port kept it in memory only (and Swap Skater cleared it), so the first switch of a run gave a new default skater of that gender.
- CasSession::save_closet (on save_record) writes the other gender's outfit beside record_path (closet-male.txt / closet-female.txt,
  Record text format); ensure_loaded reads it back (CAS_CLOSET line); swap_in removes it. Player slot only.
- Checks: ctest 257/257; scratch playtest layout M:\S3T\pts-game: run 1 male -> female + red cap -> male -> Finish (closet-female.txt
  written), run 2 (new process) male -> female = the capped female.
- State: MERGED into CE main on the user's word ("Ye merge into main also put TS in cpp", 2026-12-10); ported to skate 3 cpp the
  same day. Not pushed.

SCORING: STATIONARY TAKE-OFF READS THE DAMPED COM VELOCITY (2026-12-10, branch `ce-bugs-dec09` at CE main 380c1258; user:
  "theres a bug with points calculations ... the issue is with low speed where normally a person would get full points, however in
  ours there not", with a demo). Details: research/SCORING_1TO1.md "Stationary take-off".
- Under 4 m/s across up at take-off an air scores x0.2 (AirCollector::Enter 82DA8078; hippy jumps 82DABE98). TU3 reads SystemReckoning's
  damped COM velocity (CentreOfMassFilter 82DE56B0: 0.75 old + 0.25 raw); score_feed fed the raw one (~0.5 m/s lower at the pop).
  Now graph_skater publishes out.damped_com_velocity (the existing filter port) and score_feed uses it; SKATE3_SCORE_RAW_COM=1 = old.
- Checks: the demo replays bit-exact (scratch playtest layout M:\S3T\pts-game); 38 of its 264 take-offs no longer cut, 8 newly cut.
  Real game (recomp + trace mod, AirCollector flag +2390 watched): 6 kickflips at a raw 3.64-3.74 / damped ~4.0-4.1 m/s = full points
  (old port x0.2, new port full); at damped ~3.3-3.6 = x0.2 in both. score_feed_tests "stationary take-off".
- State: MERGED into CE main on the user's word ("Yes fix in cpp too", 2026-12-10); ported to skate 3 cpp the same day. Not pushed.

SHADER SAFETY: LIBRARIES ON NVIDIA ONLY, A CRASH GUARD (2026-12-10, branch `ce-bugs-dec09` at CE main 42332862; a tester: "new
  version insta crashes and my graphics driver gives crash report now", exit 0xC0000005; user: "it did touch the renderer you changed
  shader compilation"). Details: research/PERFORMANCE.md "Shader safety".
- vk_renderer.cpp: VK_EXT_graphics_pipeline_library only on NVIDIA unless SKATE3_PIPELINE_LIBRARIES=1; a per-process guard file in
  local/cache while the device is made / map pipelines compile; a later start that finds one from a dead process writes
  local/cache/shader-safe-mode.txt (this GPU + driver): no libraries, half the threads at start-up, one for variants.
- No log from the tester yet (GPU / driver unknown).
- Checks: ctest 257/257; hidden DownTown start (safe mode off, libraries on, a close mid-compile left no guard); after a planted
  dead-process guard: safe mode on, libraries off, 14 of 28 workers.
- State: MERGED into CE main on the user's word ("Yes, merge + rebuild", then "no rebuild mb", 2026-12-10). Not pushed; playtest
  not rebuilt.

DEMOS: RENAME DEMO AFTER A SAVE (2026-12-09, branch `ce-bugs-dec09` at CE main 3d222ace; user: "after a demo is saved allow the user
  popup the text input thing to type where it has the default text that a demo gets set too and allow the user to change it ...
  Saving Run.... saved run (wait like half a second so they read saved run) then text input come up with a title saying "Rename Demo"").
- main.cpp: a save the game named itself (F9 / F10 into the demos folder; not --demo-record's file) sets demo_rename_file when it
  is on disk; 0.5 s later (steady clock, waiting out menus / other typed entries) PauseMenuHost::open_demo_name opens "Rename Demo:
  <name>" over the running game (a TextEntryPopup like the online chat: keyboard only, Enter renames, Esc keeps). History::clean_name
  (history.hpp) trims and refuses empty / \ / : * ? " < > | / device names; an existing name is refused; a notice says the outcome.
- Checks: ctest demo_file_tests (clean_name); hidden Party Play 1-Up with F10 at frame 700: "your last run" saved, the box opened with
  its name, typed name + enter_code renamed University-...-run.s3demo to "Kickflip Line One.s3demo", "Demo renamed" notice
  (screens in the CE notes). NOT RUN: real F9 presses by hand, Esc by hand.
- State: MERGED into CE main on the user's word ("merge into main the tell main to rebuild playtest", 2026-12-09). Not pushed.

MOVABLE HUD: 16:9 HUD AREA (2026-12-09, branch `ce-bugs-dec09` at CE main 599d1522; user: "the widescreen fix breaks with the ui
  placement where its supposed to be 16:9 which it is when it loads in firstly its fine however when going into a challenge n shi, can
  we make it so the area for rendering UI elements can be forced to 16:9 in the hud location UI"). Details: research/modding/MOVABLE_HUD.md
  "16:9 HUD Area".
- Cause: HUD movies read the widescreen fix's Screen_EdgeOffset when built / shown; the first HUD is laid out for the configured
  window (default 1600x900 = 16:9, offset 0), a window that then changes shape (maximised ~2560x1369: -28; ultrawide) gives HUD
  shown later (a challenge's) the new offset, further out.
- Movable HUD page row "16:9 HUD Area" (on by default, storage area_16_9): assets::set_apt_hud_16_9 -> apt_hud_edge_offset() takes
  the menus' rule (0 wider than 16:9; TU3's offset below). hud_area(): FPS counter / controller cam keep to the 16:9 frame's
  corners; Edit Layout snaps and keeps elements in it and dims the sides. PauseMenuHost::update_hud_edge rebuilds the HUD screens when
  the switch changes the offset.
- Checks: ctest rendering_scene + mods_builtin (page row, saved, 21:9 area / FPS counter / controller cam, HUD rebuilt at -181 and
  0, 4:3, mod off); hidden 21:9 Party Play 1-Up on / off: on, the leaderboard and Set a Score line up in the 16:9 frame; off, the
  leaderboard is 181 units out at the edge and Set a Score is not (the mismatch). NOT RUN: a real maximised / resized window by hand.
- State: MERGED into CE main on the user's word ("Yes, merge it", 2026-12-09). Not pushed.

LAUNCHER: SUPPORT US BUTTON (2026-12-09, branch `support-us` from CE main a91eb236, the CE main session; user: "on the launch page
  in the bottom right add a orange button that says support us and has a link here https://ko-fi.com/skate3community").
- ui/main.ui homeFooterLayout + supportButton under Recent activity (generated/mainui.py rebuilt with pyuic), main.qss orange
  like Play, gui/main_window.py SUPPORT_URL opened with QDesktopServices. Test: tests/test_support_button.py.
- Checks: launcher pytest 255/255 (CE main launcher venv), an off-screen picture of the launch page. Not run: launcher.exe build.

LAUNCHER: THE .CEA PATCH RUNTIME REMOVED (2026-12-09, branch `remove-patch-runtime` from CE main 59c49cd5, the CE main session;
  user: "do we even need scepatchruntime now", then "remove the SCEPatchRuntime ye and the related code for it").
- Gone: launcher/native/patch_runtime (SCEPatchRuntime.dll source), build_native.bat, assets/runtime (SCEPatchRuntime.dll +
  the XInput1_4.dll proxy that loaded it), backend/patch_format.py, the "patch" mod type (a patch package is now refused:
  "no longer supported"), examples/example_patch_mod and examples/extended pp, tests/test_patch_runtime.py (its two
  child-process tests moved to tests/test_child_process.py), the README "Native memory patches" section.
- They only ever applied .cea memory patches to the old recomp exe; a Community Edition build never staged them. The recomp
  exe is still accepted and started, with no mods. A recomp folder an older launcher prepared keeps its XInput1_4.dll +
  Mods\SCE (the launcher no longer touches them). The TU3 trace mod uses the recomp's own XInput1_4.dll: unaffected.
- RuntimePreparation lost patch_mods / patch_files / proxy_installed / not_applied; launch_snapshot capabilities lost
  memory-patch-cea-v1. Also no more rebuilt SCEPatchRuntime.dll showing as modified in worktrees.
- Also (user: "your missing the removed mods that we got rid off in the launcher they still show up"): the Mods page no longer
  makes BUILT IN cards for the [mods] switches the game does not list: clean_replays (unlisted 2026-12-08), regular_board_catch
  and skater_trail (taken out; an older config.ini has them until the game's next start). gui/main_window.py
  UNLISTED_BUILTIN_MODS; tests/test_mods_ui.py CONFIG carries two of them.
- HUD Options (user: "Group them"): HUD Colours, HUD Style and Movable HUD are one BUILT IN card, as in the game. The card has
  an arrow, not a switch (mod_cards ROLE_GROUP); its details hold a switch per mod (main_window HUD_OPTIONS_ID /
  HUD_OPTIONS_MODS, _show_hud_options; each switch writes its own [mods] key). Test: test_hud_options_is_one_card_with_a_switch_for_each.
- Checks: launcher pytest 254/254 (CE main launcher venv), an off-screen picture of the HUD Options details; py_compile of the changed GUI / backend modules. Not run: a
  launcher.exe build (build.bat onefile) or a launch by hand.

FIRST PUSH AFTER A MARKER RETURN WHILE ROLLING WAS UP TO 0.3 M/S FASTER (2026-12-09, branch `push-creep` from CE main 72f9264a,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-push-creep; user: "look why the push was faster thats weird and concerning").
  Details: research/SESSION_MARKER.md "Return while rolling".
- Cause: teleport_player_state (main.cpp) entered Ground (set_state -> ground_enter: the speed model's target_speed =
  entry_target_speed of the deck velocity) BEFORE drop / drop_at reset the board, so the target kept the speed from before the
  teleport. TU3 resets the board first (TeleportReset 82C05F50, then SetPhysicsState 100), so its seed is 0. UpdateSpeedModel 82C04F68
  clamps the target to speed + 0.3 (Friction_MaxSpeedChange) and drove the parked board toward it: a 4-tick jitter at rest and, in
  PushStart, a roll at min(pre-return speed, 0.3 m/s). Fix: teleport_player_state sets target_speed = 0.
- Checks (playtest preset build of this branch, scratch playtest layouts): Back Lot rolling return (6.6 / 7.7 m/s) in the real game
  (recomp TU3Trace, marker poke) vs the port: before the fix the port jittered +-0.12 m/s and rolled 0.303 m/s through PushStart;
  after it the port matches the real game tick for tick (0.000 at rest, push 4.897 vs 4.896). The user's demo
  (Industrial-20261209-072139.s3demo, 27 returns): unfixed build of this source VERIFIED bit for bit (= build 619025); fixed build:
  first push after the clip's return 4.895 (real 4.896, before 5.21), after two pushes 7.64 (real 7.63, before 7.79); it now differs
  from the recording from tick 659 (its first return made while rolling, tick 597), as any physics change does.
- No ctest target compiles tools/deck_viewer/main.cpp (ctest not run). NOT RUN: Normal / Hardcore, a bail's automatic respawn
  (same path, same fix), online / mission / challenge teleports (same function).
- State: committed on branch `push-creep` (user's OK 2026-12-09); the CE main session merges it into CE main.

1-UP TIME LIMITS: A STALLED PLAYER, AN UNANSWERED HOLD (2026-12-09, branch `ce-bugs-dec09` at CE main b28c3e97; user: "when a
  player joins a 1up it stalls the lobby on a black screen", then "Yes, add it" to a time limit). Details: research/ONLINE.md
  "1-Up time limits".
- online_challenge.hpp: a 1-Up round that runs no tick for 15 s while one pacing player's facts are missing drops that player at
  that tick (as a leave; each game decides it, no note in the facts; notice "<name> stopped responding: the 1-Up goes on without
  them"); a 1-Up held for a joiner that the server has not loaded again 600 round ticks later sets its run up (pc_one_up_unhold in
  skate2_challenge.cpp kOneUpJoinSource); a 1-Up state that cannot be encoded no longer holds with nothing sent. No host kick (the
  0.3.7 server would bar the player's address from the game).
- Checks: ctest online_one_up_join (the unhold: setup_run -> countdown); two hidden games + a probe joiner that never sends facts:
  both dropped it at tick 0 after 15 s and the 1-Up played on in step (before: 80 s held until the probe quit).
- NOT RUN: the hold limit in a real round; a real joiner stopping mid-fade. The user's own stall was never reproduced (same-map
  joiners with Round Lock 1 / 2 worked); Spot Battles have no such limit.
- State: MERGED into CE main on the user's word ("Yes, merge it", 2026-12-09). Not pushed.

RESOLUTION + RESOLUTION SCALE; WORLD SHADER SPLIT MEASURED (2026-12-09, branch `ce-bugs-dec09` after CE main c115f404;
  user: "add the option in the video settings for allowing both resolution picking between normal reses, and also add a resoultion
  scale thats between 50% to 200%", "could u Split the world uber-shader up and record the frame rate difference").
- Video Settings > Resolution (Native + 720..2160-line sizes at the window's shape) and Resolution Scale (50..200 %): config.ini
  resolution / resolution_scale, --resolution / --resolution-scale; RenderResolution::scale + ui_at_output (the HUD drawn at the
  window's size after the scale). 1440p DownTown: 50 % ~730 fps, 100 % ~400, 200 % ~182. Also fixed: performance_mode = off was
  written at every start to a config.ini without fov_percent. Tests: rendering_tests (scale), playtest_config_tests, mods_check (rows).
- Split: measured, not built: the programs do not set the register count (128 in the frame variant even with no program); leaving
  unused programs out saved 0.3-2.5 %. ~650 us of the 1050 us world pass is the shared code around the programs: cost its blocks
  next. research/PERFORMANCE.md section 14; the measuring tooling removed (user: "get rid of the split stuff").
- State: MERGED into CE main on the user's "Ye commit those changes" (2026-12-09), not pushed. ctest -E world_query_candidate
  256/256; 50 / 75 / 200 % and 1280x720 checked in hidden runs.

SKATE 2 DLC WORLDS AND CHALLENGES IN PARTY PLAY AND ONLINE (2026-12-09, branch `online-sync` from CE main 57724b8f, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "btw the skate 2 dlc maps and challenges dont show up in party play or online").
  Details: research/SKATE2_WORLD.md section 7.
- The user's Skate 2 packs (<Skate 2 data>/../dlc, BIGF): Community Center, Oliver Elementary, The Parkade, Rob Dyrdek's Fantasy
  Plaza, Maloof Money Cup load as maps (assets skate2_dlc_worlds; debug_viewer DistrictStream::skate2_dlc: no hulls / proxy, own
  start); Skate2Database reads the pack vaults; skate2_online_places finds their locations (DLC Sim.loc, pack global locators,
  Place::world); online: map = the world, free skates as districts with All of ..., travel and arrival; map rows / parts a DLC world;
  Party Play rows, map parts, spatial index, challenge sets from the packs; the packs' English strings.
- Checks: hidden runs: Community Center and Maloof load (pictures); 36 DLC places, 25 online DLC challenges + 5 free skate worlds;
  Party Play "Poolside Kill" runs on Community Center; online game created from University travelled there and arrived at its
  locator; both maps list the DLC parts (screenshots). ctest -E world_query_candidate 255/255.
- NOT RUN: a two-player online DLC round, against the Rust port, by hand. NOT DONE: DLC worlds' own sky / lighting, Maloof's
  start (geometric), jams / best tricks.
- State: committed on `online-sync` and MERGED into CE main on the user's word ("Merge it", 2026-12-09, after CE main c115f404
  was merged into the branch). Not pushed.

ONLINE: WHOLE-MAP FREE SKATES ("ALL OF INDUSTRIAL", "ALL OF NEW SAN VAN" ...) (2026-12-09, branch `online-sync` from CE main 57724b8f,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "can you add a option as well in the freeskates to allow full
  maps/districts eg like skate 2 is a full map you can skate around all of it online same with like industrial district"). Details:
  research/ONLINE.md "Whole-map free skates".
- online_play.hpp District::whole (University, Downtown, Industrial, San Vanelona, San Van): visited by each_location, this port's
  own key, no play area, arrival at the map's first location (whole_anchor); mission_host.hpp: an "All of ..." row first in each
  district's / New San Van's / San Van's list; main.cpp: OnlineMap::whole, the arrival through whole_anchor.
- Checks: hidden run: All of University listed; All of Industrial created from University, travelled, arrived at the Docks, no play
  area; ctest online_places_tests, -E world_query_candidate 255/255. NOT RUN: a second player, the San Van / New San Van ones.
- Also found (not done): Skate 2's DLC is on this PC (skate 2 data\dlc: Classic pack = Community Center / School / Parkade, Dyrdek's
  Fantasy Plaza, Maloof Money Cup, + unlock-only packs) but CE reads none of it (Skate2Database opens db.big only; the places
  catalog keeps BAM_Sim.loc locations only; the Skate 2 world loader knows SanVanelona only). The Rust port's crates/skate2-core
  /src/dlc/dlc.rs loads the DLC vaults and locators; DLC games use the normal Skate 2 keys and net types.
- State: committed on `online-sync` and MERGED into CE main on the user's word ("Merge it", 2026-12-09, after CE main c115f404
  was merged into the branch). Not pushed.

PERFORMANCE MODE HAIR: ONE ALPHA-TESTED PASS (2026-12-09, branch `ce-bugs-dec09` after CE main 9c786500; user:
  "performance mode can we change the hair to render with a harsh threshold alpha measure the frame time added by making the hair
  look slightly better so i can evaluate if its worth it").
- vk_renderer.cpp hair_passes: in Performance Mode one pass on the core pipeline with pc.mode.w 3; map.frag cuts at alpha 0.5,
  opaque. SKATE3_PERFORMANCE_HAIR=0 old / ab by turns (GPU_PASSES tags the window). Cost: none (-27 us game camera, -6 us
  close-up on the skater span; frame -6 / -4 us). The grey fringe is gone. research/PERFORMANCE.md section 9 "Hair".
- Seen, not fixed: Performance Mode's simple shader drops Edit Skater's colours (hair / skin tint).
- State: MERGED into CE main on the user's "Keep and merge" (2026-12-09), not pushed.

CE BUGS 2026-12-09: GENDER SWITCH KEEPS THE BOARD, REMOTE WHEELS ROLL + FLOOR SHADE, EDIT SKATER TURNS EVERYWHERE, PRESET COLOURS DON'T
  STICK, NO SKY AFTER EDIT SKATER, SHADER COMPILES ON EVERY THREAD + SHADER LIBRARIES, NOW-PLAYING CARD'S STRAY TEXT (branch `ce-bugs-dec09` from CE main 9ea20aff, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "switching
  genderes resets trucks and wheels / other clients wheels dont roll in online / in edit skater ... sometimes in ours you cant [rotate] /
  the preset colors gets stuck ... 3 at a time / spawning in the sky after exiting edit skater").
- Gender: create_skater.cpp keep_board after the switch (board parts, colours 11/16/17/24/25, board graphic, truck / wheel feel).
  research/CREATE_A_SKATER.md "Edit Skater fixes of 2026-12-09".
- Rotation: CreateSkaterScreen::analog turns before the slider / mouse / rebuild returns.
- Presets: colour_index matches a hex to its own preset first, nearest on clamped colours; the first press from no swatch lands on it.
- Remote wheels: tools/deck_viewer/board_wheel_spin.hpp (+ tests; the skinned retail board's wheel joints by name),
  DebugViewer::extra_actor_body_bounds, main.cpp's online board palette. research/ONLINE.md "The other players' wheels roll".
- Remote floor shade (user: "other players online dont get AO on there on the floor"): map.frag / vk_renderer.cpp host_other_decks
  (up to 8 boards' deck occlusion), DebugViewer::set_other_decks, main.cpp hands the drawn puppets' boards over.
- Performance (user: "something in yesterdays playtest EATS performance my guess is the ram fix"): the playtest's first session after
  the update drew the base set for minutes (its variant on 1 thread: 211 s). vk_renderer.cpp map_variant_workers and the start-up
  compile: every hardware thread the free memory holds (user: "make shader compilation use as much as the CPU threads as available";
  cold set 44 s with 15 workers, was 73-80 s with 6; warm 0.17 s). Measured: base set -12 % (default settings) / -3.5 % (the user's); GPU-bound, the world opaque pass
  61 % of 2.6 ms; Performance Mode's set compiles in 6 s and runs 2.8x. Scope for shipping precompiled shaders: pipeline caches only
  work on the same GPU + driver; recommended instead: boot on the small set and compile the full one behind it, then split the world
  uber-shader per TU3 program. research/PERFORMANCE.md section 13.
- Shader libraries (user: "could we pack some prequisites into the exe to make the compilation faster too" -> "Yes, build it"):
  vk_renderer.cpp VK_EXT_graphics_pipeline_library: the two map fragment shaders compile once a set as libraries, the 12 pipelines link
  them (depth write / compare dynamic: bind_map_pipeline; libraries freed with their last pipeline: destroy_map_pipeline); cache file
  `-lib`; SKATE3_PIPELINE_LIBRARIES=0 = old path. 2 driver compiles a set instead of 12; same wall time on this 28-thread PC (variant
  47.5 s), fewer threads / less memory gain most; cached variant 0.05 s (was 0.7 s); fps 488/490/491 (on/off/on); still frame 0 px
  differ; validation clean for it. research/PERFORMANCE.md "Shader libraries".
- Sky: main.cpp take_cas_enter grounds the return spot when Edit Skater opens. research/SPAWN_FIXES.md "Edit Skater return, again".
- Now-playing card (user: "media is broken", a screenshot with the card moved up): the long-line measuring fields (43e241a9) sit
  just under the card and showed the last artist / album once the Movable HUD raised it. hud_central.cpp fix_up_string empties and
  hides them after measuring. research/SOUND_PROGRESS.md (now-playing popup).
- Checks (hidden): Trucks Tight + red wheels kept across a switch to female; tank top presets red .. black all 10; mid-fall entry
  grounded 79.02 -> 74.15; online (local 0.3.7 server, two hidden clients) the remote wheels roll and shade the floor;
  ctest -E world_query_candidate 256/256. NOT run: rotation with a pad, the
  Finish way back (writes the shared private/cas files).
- WARNING: a hidden run on 2026-12-09 pressed Finish by accident: the CE clone's private/cas/record.txt (git-ignored, the dev
  runs' Edit Skater mirror) was overwritten with a test skater (red wheels, Tight trucks); older copies of private/cas from
  2026-11-30 are in the bug-fix session's scratch (cas.bak); the user was asked.
- State: MERGED into CE main on the user's "Commit and merge" (2026-12-09), not pushed. Left uncommitted in the worktree (not this
  branch's): assets/tests/foreign_cosmetics_tests.cpp diagnostics (SKATE3_MESH_OBJ_DIR / SKATE3_TOP_STYLES) and a rebuilt
  launcher/assets/runtime/SCEPatchRuntime.dll (2026-12-02).

WEATHER: CHEAPER RAIN, SNOW AND CLOUDY (2026-12-09, branch `after-rain-dry` with CE main 2347759e merged in, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-after-rain; user: "can you now try and optimise all these especially the rain cause it's super
  expensive"). Details and the measuring method: research/modding/WEATHER.md "Cost".
- University spawn 1440p MSAA 4, each weather on its own map variant: Rain 10 +1.27 -> +1.04 ms over Clear (2.37 ms), Snow 10
  +0.89 -> +0.83, Cloudy 10 +0.37 -> +0.31. The same picture (the rain variant pixel-identical to the base set; 0.04 % single pixels in
  the reflections against CE main: the march's rounding).
- map.frag OFF_WEATHER_WET / OFF_WEATHER_SNOW variant bits (vk_renderer.cpp map_frame_off): the wet ground and the lying snow compile
  out when they cannot run (the most of the gain). The reflections' history is a pair per frame slot, the multisampled depth resolved
  straight into it (no depth copy). Exact skips: puddle field off level ground, the reflection set-up under the 0.03 cut, the cloud
  fallback on a hit, far ripple cells, the march past 45 m; linear clip stepping.
- `SKATE3_WEATHER_AB` cannot show a variant's gain (it flips the mask every window: the base set draws both). Use one run per weather
  past its variant's compile (`MAP_VARIANT using off=X ... frame mask X`), uncapped. New SKATE3_WEATHER_PARTS bits 32..8192.
- Checks: below (ctest, weather_system, hidden runs: validation 0). Not tried: other maps, Storm / After Rain variants' timings (same
  bits), a weaker GPU.

WEATHER: THE WHEELS, TRUCKS AND SHOES ARE BURIED IN DEEP SNOW'S LAYER (2026-12-09, branch `after-rain-dry` at CE main 8a986ca5,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-after-rain; user: "cause of the POM on the floor for snow in low cam the wheels dont get
  occluded by the fake depth and look off is that something you can fix?"). Details: research/modding/WEATHER.md "Buried in the layer".
- The layer is parallax on the ground (the depth buffer holds the real ground), so characters drew whole over it. Not world depth
  writes (a second 2.7 MB world module with depth replacing, ~45 s cold compile, no early depth test in snow): the character pixels
  test themselves. map.frag (map_character.frag / characterplain only): `host_snow_buries` discards a pixel the layer's surface lies
  in front of along the eye ray, recomputing the ground pixel's layer with the ground's own functions (`host_snow_cover`,
  `host_snow_layer`, `host_snow_march`: the ground's snow code now calls them too, same numbers).
- The ground: render/weather.hpp WeatherSystem::find_ground -> HostWeatherFrame::ground (plane through the board's down wheels a
  wheel radius below the centres; HostWeatherWheels::radius from the board profile in main.cpp; kept in the air / while walking near
  it; round the board or feet within 2 m) -> ShadowUniform host_snow_ground / host_snow_reach. `SKATE3_WEATHER_PARTS=16` leaves it out.
- Checks: ctest -E world_query_candidate 251/251; weather_system (the plane on a slope, any wheel order, three wheels, a manual's height, kept in the air, a wall gives none,
  walking keeps / drops it, cleared when the snow melts); hidden runs at University spawn, Snow 10, the low cam, standing and rolling
  (scripted pushes), A / B with SKATE3_WEATHER_PARTS=16, validation 0 (sheet: CE main session notes, ce-snow-burial.jpg).
- Not tried: walking in deep snow (the shoes' burial uses the kept plane), other people / cars (buried only within 2 m of the player
  on the same ground), Skate 1 / 2 worlds, a hand-played look.

ONLINE CHALLENGE MAP: A GAME FILTER, CUSTOM MAPS IN THEIR TYPES' LISTS, A WHOLE-MAP FREE SKATE A CUSTOM MAP (2026-12-09, branch
  `online-sync` from CE main 9ea20aff, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "allow on the online challenge
  map/spot battle to do filter by game like eg filter by like skate 1 skate 2 skate 3 or custom maps, also dont have a seperate tab
  for custom maps just put whatever challenge in its catagory and when a custom map is made make a freeskate for it that is the
  entire map"). Details: research/ONLINE.md "Custom maps on the Online Challenge Map; the Game filter", PARTY_PLAY.md section 32.
- mission_host.hpp populate_online_map: no Custom Maps tab (a map's boxes under its title in their type's Versus list, "<map>
  Session Spots"); Freeskate Locations > Custom Maps (a whole-map free skate a map); "Game: <name>" rows in Freeskate Options and
  each type's Versus Options (online_game_filter: All / Skate 1 / Skate 2 / Skate 3 / Custom Maps, only the games it has).
- custom_free_skate.hpp + online_play.hpp: set_custom_free_skates (each a District of one location; key "skate3-native/" + name +
  "/map=<gameplay hash>"), each_location visits them, Session::refresh_locations; main.cpp: built with the custom boxes, arrival at
  the map's default spawn (slots: skate1_free_spawn), "online:filter" refills the map in place; challenge_map.cpp relist honours
  open_child (+ top_selected). pause_menu_host.hpp fill_party_map: the same for the Party Play map ("party:filter").
- Checks: hidden runs (local 0.3.7 server, map_filter_run.ps1): filter on both tabs and inside lists, the cursor kept; ExamplePlaza:
  5 boxes in their lists, its free skate created ("type 8"), arrival at its spawn, no play area, lobby "Freeskate / Example Plaza";
  Party Play map 181 / 26 / 63 / 87 / 5 by game. ctest online_places_tests (custom places), -E world_query_candidate 255/255.
- NOT RUN: a second player in a custom map's free skate, travelling to it from another map, by hand on a pad.
- State: committed on `online-sync` (637f2957) and MERGED into CE main on the user's word ("Merge it", 2026-12-09, after CE main
  57724b8f was merged into the branch). Not pushed.

SKATE 1 + SKATE 2 PEDS AND TRAFFIC ON THEIR OWN MAPS (2026-12-07, branch `classic-peds` from CE main f85bcbb4, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "pull all skate 1 and 2 peds and traffic and make them work, wispp has the peds
  working in skate 2 and the skate 1 code exists too make all this togglable normal settings page idk which section to put it in you
  pick"). Details: research/LIVING_WORLD.md "Classic worlds".
- living_world_data.cpp builds the census / roads / navmesh / AI paths of the Skate 2 (SanVanelona) and Skate 1 (SanVanelonaSkate1)
  maps from their own data: palette regions -> census keys (skate2_world_palette.hpp from Wispp's port, skate1_world_palette.hpp
  generated from the Skate 1 source), their vaults, model GROUPS (an entity's Model is a parent, its loadable leaves are the recipes:
  Wispp's RecipeMan), Skate 2's NavMesh2 from its Pres stream (101 tiles / 133,326 cells, the count Wispp found), Skate 1's grid
  navmesh (pegasus tNavMeshData, 231 tiles) and its per-kind census entries (Pedestrians / Vehicles).
- main.cpp: those maps' people and cars are built from that game's own content/livingworld.big (private/cas/marquee/skate2|skate1);
  marquee_skater.hpp + cas_part_geometry: a part of two meshes (Skate 1's car bodies) is read mesh by mesh.
- Game Settings > Video Settings > "Skate 1 & 2 Pedestrians" / "Skate 1 & 2 Traffic" (after Performance Mode; config.ini
  classic_pedestrians / classic_traffic, unset = on). Not Difficulty Settings: Play Mode swallows up / down there (retail).
- Checks: hidden runs: San Vanelona 17 peds + 6-7 cars by a road, San Van 15-17 peds + 10 cars, toggles off -> none; mods_check PASS;
  Skate 3 maps' living-world files byte-identical (skate3_living_world_data_check OK); ctest -E world_query_candidate 246/246.
- FIXED 2026-12-09 (user: "do the skate 2/1 peds things"; CE main 9ea20aff merged in first): Skate 1's red / blue peds and blue-painted
  cars. Its colourised types are pedNormalSpecMapClothMaterialClass / vehicleMaterialClass (Skate 1's pedcharacterspec.psh /
  vehiclematerial.psh: green < 0.035 -> R * red + B * blue, RECOVERED); they matched a native character program that drew the raw
  masks, so a colourised living-world material is now always drawn by map.frag's stand-in path (Skate 2 / 3: no such material had a
  native program, unchanged), and the census writes Skate 1's colours squared (cache key skate1 2). Diagnostic SKATE3_ACTOR_LOOK_TRACE=1.
  Details: research/LIVING_WORLD.md Skate 1 "Colours". Open: Skate 1's AI paths / AI skaters left out; cars only appear on roads 80-100 m from you (the census rule), so a spawn far from
  a road has none until you move; not played by a person.
- State: MERGED into CE main on the user's "Merge it" (2026-12-09), not pushed. The hold (2026-12-07) is lifted: the red / blue
  peds are fixed (4b9d0397).

MODS LIST UI OVERHAUL: CARDS WITH THE LAUNCHER'S ICONS, AN ICON GRID ON Y, THE MOUSE (2026-12-08, branch `mods-list-ui` from CE main
  67be33d0, worktree ..\.CLAUDE WORKSPACES\skate3-ce-mods-ui; user: "right time to make a ui overhaul for the mods list, so this as the bg",
  "this is how its gonna look 1 way, also have just a icon list with a simular design language keep mods at the tops, clicking them
  should open the settings pages like it does atm use the icons from the launcher for the ones here", "dont copy it indetically this
  is based of the games rendering of other things so follow that closer than following my exact image"). Notes: session notes
  ce-mods-ui.md (+ screenshots mods-list-*.jpg).
- The user's background is the Other page's card (other_panel.png) with its middle cut out: drawn from that texture (two ends, three
  bands), no new art. Game Settings > Mods is now host-drawn (HostSettingsScreen::mod_list, OptionsScreen::mod_list / mod_list_input,
  PauseMenuHost::render_mod_list): list = one card per entry (icon, name, short description from ModInfo::summary, "Off" / "Paused"
  beside the name), Y = icon grid (5 columns: all 13 entries in 3 rows, the highlighted entry's line in Edit Skater's description box).
  Highlight: the game's lit item text 70BBFF + a soft halo, a thin frame with breaks and an unbroken glow (glow swatch). Greyed Weather
  is passed by the cursor. A opens the page as before (B lands on the same card). Cues: core_nav_up / _down / _left / _right,
  FE_SOUND_CORE_A_BUTTON, core_tab on Y. HUD Colours: text / glow swatches as the retail lists (checked Red / Cyan).
- Icons: assets/mod_icons (launcher/gui/mod_cards.py's tile: Segoe UI Black initials via GDI, orange for the game's mods; a thumb.png
  when HostSettingRow::card.icon_file names one). Installed .sce packs are not entries of the in-game list (no settings pages).
- Mouse (main.cpp -> PauseMenuHost::mods_mouse): hover highlights, click opens, wheel scrolls, the A / Y / B hints and the scroll
  arrows click. Test actions `wheel=N` (new) and `mouse=x/y/down`. config.ini `mods_view = list | icons` (saved on Y).
- Checks: ctest mods_builtin (new block: cards, Off, Y grid moves, greyed Weather passed, A / B, icon tiles and a thumb); hidden runs
  1920x1080 + 2560x1440 (pad walk, page + back, HUD Colours Red / Cyan, mouse hover / wheel / click).
- Then (user, 2026-12-08: "remove clean replays - remove doesnt need to exist, dont change any code just stop showing it", "merge hud color
  and movable hud into 1 with a submenu to go between the mod called HUD options", "remove reg board catch all together", "remove skater
  trail no one uses it", "make the internal of the cards a inner shadow like edit skater has its cards for items ... add noise to any
  texture you make"): Clean Replays runs but is not listed; HUD Options (one card, its page opens HUD Colours / Movable HUD, ids and keys
  unchanged); Regular Board Catch and the Skater Trail taken out (mods, HostSkaterTrail, main.cpp trail, finish_air's flag; offboard_air's
  require_deck_intercept field stays for offboard_air_vs_rust), playtest_config::remove_retired_mod_keys drops their [mods] lines from an
  older config.ini at start; cards = Edit Skater's recessed item cards (inner shadow, more under the top edge) + the UI grain texture
  (mod_grain_texture, wrapped, a texel a pixel); icons get grain + an inner shadow. The launcher still shows Clean Replays and the two HUD
  mods as cards of their own (its list is config.ini [mods]).
- Grain: 720p (a texel a UI unit, the bilinear UI sampler scales it), 15 % opacity (user: "render the noise at 720p then bilinear up",
  "reduce the opacity too to like 15%").
- State: merged into CE main on the user's word ("looks perfect just merge ts in main", 2026-12-08), not pushed. CE main's Christmas mod
  gets its card (C tile, its config comment as the line). Test folder `.TESTING BUILDS\Skate 3 Community Edition - Mods List`.

GRAPHICS OVERHAUL: STREET LAMPS NO LONGER SHADED IN DAYLIGHT (2026-12-09, branch `gfx-plus` from main 4d186435, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-gfx (.deps / local are junctions: rmdir them, never a recursive delete); user: "i got some tokens to burn
  how can we improve the graphics overhaul while keeping performance good"; offered a ranked list, the user picked only the lamp fix).
  Details: research/PERFORMANCE.md section 15.
- Measured first (hidden, 2560x1440, THIS PC = RTX 3070, University spawn, the user's own overhaul storage (heavy fog, Dynamic Lighting,
  citrus_orchard sky at Sky Brightness -1), no AA, base pipeline set): GPU 3.0 ms overhaul off -> 6.6-6.9 on. Street lamps 2.6 ms,
  Dynamic Lighting 0.7-1.0, Live Reflections 0.4-0.6, heavy fog 0.35-0.6, shadows 0.2-0.45, Subsurface Skin ~0; MSAA 4x +0.5.
- Cause: vk_renderer.cpp sent Auto lamps while sky median x scale <= 0.1751; every custom sky at Sky Brightness -1 sits at exactly 0.175
  (automatic 0.35 halved), where map.frag host_lamp_strength() is exactly 0: every lamp shaded on every pixel, 0 px of change.
- Fix: `night_lit` = the shader's level clamp(median x scale / 0.35, 0.02, 1) < 0.5 - 1e-6 (smoothstep rounds to exactly 1 above ~0.49996).
- Checked: paused 1440p screenshots old (shxsta build) vs new: 0 px in University day / dusk (-2) / night (-4) / lamps On and DownTown
  day / night. Interleaved A/B: University 6.06-6.61 -> 3.89-4.02 ms GPU, DownTown 3.0-3.4 -> 2.7-3.2. ctest -E world_query_candidate
  254/254 (build/game Release of the branch). Not tried by hand.
- State: merged into local main (d7da8739); NOT pushed (push needs the user's word). Test folder: `.TESTING BUILDS\Skate 3 Community
  Edition - Lamp Fix` (build 120903; the user's config.ini, profile, input_configs, weather and graphics-overhaul mod-data copied in;
  hidden smoke run of its skate 3.exe: overhaul loaded, exit 0).
- Offered, NOT picked (costs estimated, nothing built): FXAA (~0.15 ms; the user runs MSAA off), SSAO on retail maps (the Skater XL
  pass, ~0.3-0.5 ms), sharpening + colour presets (~0.1 ms), sun rays, night lamp cost (~2.3 ms still), softer shadows.

SCHIZO SHXSTA: THE SHXSTA CHEAT RANDOMISES BOARD FLIPS AND SHOWS A LABEL OVER THE HEAD (2026-12-09, branch `shxsta-schizo` from main
  fce2d337, worktree ..\.CLAUDE WORKSPACES\skate3-ce-shxsta (.deps / local are junctions: rmdir them, never a recursive delete); user:
  "change the shxsta cheat code to randomise the flip rotations and put a big label over the player character's head saying schizo
  shxsta", then "just push the cheat to main"). Details: research/CHEAT_CODES.md shxsta row.
- Flips: `anim::input::random_flip_trick` (gesture_mapping.cpp) swaps a selected board flip for a random one of the ten (nollie ones
  among themselves); `ActionHost::host_random_flip` (set per tick by `GraphSkater::set_random_flips`) applies it in
  CreateTrickIntentFromGesture's begin unless there is an authored override, DarkCatch or Underflip. main.cpp control_tick gates it:
  cheat on, not a demo playback, not connected / in an online game. Log `CHEAT shxsta flip A -> B`. The 6'8" pass is kept.
- Label: `park_editor::append_overhead_label` (park_editor_host.hpp; append_label's glyph loop split out, stock labels unchanged),
  "SCHIZO SHXSTA" pink over a shadow, 0.6 m over the drawn Head, through set_park_labels (merged with online name tags).
- `--cheat CODE` test switch (entered once per process). Unit tests: input_unit_tests (random_flip_trick), cheat_codes_tests (popup text).
- NOT checked: a hidden run with the cheat (label screenshot, flip log), the full ctest run, play by hand; no test folder made. Pushed
  on the user's word once the build compiled.

OBJECT DROPPER DOES NOT PAUSE TIME: THE SKATE.PARK EDITOR TICKS THE GAME TOO (2026-12-09, branch `dropper-time` from main f62972c2,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-dropper-time (.deps / local are junctions to the main checkout's: rmdir them, never a
  recursive delete); user: "make it so object dropper dont pause time"). Details: research/OBJECT_DROPPER.md "Update (2026-12-09".
- Found: the open-world dropper (LB + B outside a park, FE 55) already ticked since 2026-12-04 (University: every frame 1..300 advanced,
  entry and leave included). The skate.Park editor (LB + B in a park, FE 53) held the game: tick stuck from entry to leave, only props
  stepped, world sound off, the per-tick audio and challenge work stopped. No time-of-day clock exists in the port.
- Fix (main.cpp): `held` leaves out FE 53 as FE 55 (TU3 runs SimUpdate1 under both, RECOVERED). HOST: 53's skater is kept (TU3
  destroys him), pinned (set_pinned: ForceBrake; pads already neutral) and not drawn; the leave respawns him as before. Props step
  with the ticks; challenge objectives step on the tick (the editor's own step only while held); world DMO census skips in the editor.
- Checked (build/game Release of the branch): ctest -E world_query_candidate 254/254; StartPark editor ticks (366 -> 626 in it),
  catalogue / pick / raise / place twice (`PARK_EDITOR placed 1 item(s)` x2), leave respawns, skater stays in state 100 throughout;
  University FE 55 unchanged (299 / 299 frames tick). NOT tried by hand.
- Open (HOST): the kept skater still collides while unspawned (a piece placed on his spot, a prop dropped on him); his sounds play
  from his spot.
- State: merged into main 2026-12-09 with Skate Out of Bounds, pushed. Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Dropper Time`.

SKATE OUT OF BOUNDS TOGGLE (MODS > OTHER) (2026-12-09, branch `skate-oob` from main f62972c2, main checkout; user: "a skate out of
  bounds toggle for walking and skating on teleport and death grass ... in the other mod page", "under v1 bounce pop").
- surfaces.hpp `SpecialSurfaceFrame::skate_out_of_bounds`: ProcessOutput's special-surface writer ignores surface 6 (out of bounds ->
  State69 teleport) and 9 (grass -> State65 bail) on the board, on foot, in plants and the ragdoll's material-6 contact. Water (12) still bails.
- main.cpp: Other row "Skate Out of Bounds" (grid slot under 1.0 Bounce Pop), config.ini `skate_out_of_bounds`, `--skate-out-of-bounds`,
  launcher title. Off in an online game and a played round (online boundary untouched; > 300 air-frame teleport untouched).
- Checked: ctest 255 / 255 (new surfaces_rust_tests case), hidden University run with the switch (SKATE_OUT_OF_BOUNDS line, no errors).
  Not checked: riding onto grass / an out-of-bounds floor in a live game (needs the user).
- State: merged into main and pushed 2026-12-09.

BACK FOOT NO LONGER FLOATS ON BANKS (DRAWING ONLY) (2026-12-08, branch `foot-float` from GitHub main 9e728902, worktree
  .claude/worktrees/foot-float; user: "the back foot on the board will float slightly when the board is at a slight angle", then "Yes, fix
  it"). Details: research/FOOT_FLOAT.md.
- Cause: the deck tips with a bank before the body does, the downhill leg is a little short, and TU3's foot solve (82BF1480) is all or
  nothing, so the foot hovers. TU3's code read so far does the same (INFERRED: no recording), so this is a deliberate departure.
- Fix: `planted_feet_for_drawing` (foot_ik.hpp) lowers the DRAWN body by what the leg lacks; main.cpp `drawn_feet` feeds only
  `build_character_pose`. Riding states 100..102 only. Physics and demos unchanged; replays and the online pose show the drawn feet.
- At the user's spot: back foot 47 mm over the deck -> on it; front foot unchanged.
- Checked: full Release build (build/game, CL=-bigobj), ctest 251 / 251, the user's 20 min demo bit for bit, regular stance, default
  skater / settings, poses between ticks. Not checked: live play in a window, online.
- Added: FOOT_GAP / FOOT_DRAWN lines under --foot-ik-trace.
- State: merged into main 2026-12-08; not in a packaged testing build yet.

CHRISTMAS DECORATIONS: TREES, HANGING LIGHTS AND CHRISTMAS.SCE (2026-12-05, branch `christmas-mod` from CE main
  8b389d06, worktree ..\.CLAUDE WORKSPACES\skate3-ce-christmas; asked through the CE main session: "a Christmas mod ... two placement
  modes like Drifty's light editor ... save out to a file ... pack those placements into the mod file"). Details: research/modding/CHRISTMAS.md.
- New built-in mod `christmas` (config.ini `christmas = on`, default on) + a plain `.sce` pack type `christmas` (Christmas.sce, CMake target
  skate3_christmas_pack: mod/models/christmas_tree.glb + mod/textures/bulb_card.png + mod/placements.txt). Placements format + catenary:
  modding/include/skate3/modding/christmas.hpp. (The Decoration Editor it was placed with is removed since 2026-12-07.) Game side: tools/deck_viewer/christmas_pack.hpp (static .glb reader, materials shell merged at world load,
  geometry), VulkanRenderer::upload_decorations (own buffer after the dynamic props; each tree / wire frustum-culled per frame, trees
  cast only into the near shadow tiles they touch, with a lighter copy; SKATE3_DECOR_TRACE=1), bulbs as additive camera-facing cards
  (pack 1.1.0; the 1.0.0 neon-tube glows cost ~2 ms CPU per 113 bulbs: the user's 144 -> 70 fps).
- Launcher: backend/christmas.py + mod_validator / runtime / launcher / main_window; tests/test_christmas.py. Playtest layout passes
  --christmas-dir gamedata\christmas.
- Since pack 1.2.0 the tree is generated (tools/christmas/make_tree_glb.py: 398 triangles, 34 fairy-light markers drawn as bulb cards):
  no third-party asset left (1.0 / 1.1 had the user's download with no licence file).
- Since pack 1.3.0 (user: "use skate 3s existing ways of building trees in the map and its textures with the alphas") the tree is
  built like University's retail pines: a bark trunk + crossed alpha-tested sprig cards over their texture 0x00007dc803e3870a, read at
  run time from University's Tex cell (assets::read_high_texture, cached per process, so every district has it); the glb tree is the
  fallback. The decorations in view draw nearest first (64-tree forest: 3.1 -> 1.3 ms of drawing at 1440p).
- 2026-12-07 (user: "pack ts into the mod remove the editor and this just be a toggle for on and off"): pack 1.4.0 ships the placer's
  file as mod/placements.txt (196 trees, 374 strings, 2349 pins in University / DownTown / Industrial / SkateSchool); the mod (1.1.0) is
  on / off only and reads only the pack's placements. The Decoration Editor (christmas_editor.hpp), its own file, ModGlowLine /
  glow_lines and the developer-mode hooks are removed (in history: b6e7be24). Cost with them, in-process A/B at 1440p: +0.3 ms at the
  University spawn, +0.5 ms at its densest spot.
- RUN: hidden runs in University / DownTown / Industrial with the pack's placements (see the CE main notes ce-christmas.md);
  ctest -E world_query_candidate; launcher tests/test_christmas.py + test_weather.py. Test folder `.TESTING BUILDS\Skate 3 Community
  Edition - Christmas` refreshed with --skip-launcher-build, pack installed; `build-dist\Distributable mods\Christmas.sce` = the pack.
- State: merged into CE main on the user's "Merge christmas-mod" (2026-12-08, with main 3d624b58: kept beside plugin mods, Movable HUD and Custom Font; 13 built-in mods). Not pushed. Playtest not rebuilt.

PARTY PLAY SKATE 2 SPOTS: THEIR OWN MARKERS (FUN TRACK'S SMALL CHEVRONS, NOT ALL BIG ARROWS) (2026-12-08, branch `pp-skate2-markers`
  from CE main 994d178e, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user, with Party Play and online screenshots of Fun
  Track: "its the small arrow, somehow in party play its not using it"). Details: research/PARTY_PLAY.md section 24.
- Cause: skate2_party_play.hpp SpotData gave every Skate 2 marker item the TU3 base game's first marker bytes (Rosalita Park's big
  arrow, ribbon_indicator b094183c726deb4e, spline 54 points): Fun Track's 8 markers (visualindicator1 + its chevrons) all drew
  as big arrows. Online keeps Skate 2's own items (skate2_challenge.cpp graft): the chevrons are d6c61bc5bc0f285a (38-point ground
  spline, flags 2).
- Fix: Skate 2's own 80-byte items are kept; the TU3 look only fills an item without its bytes.
- Checks: hidden Party Play Fun Track: styles d6c61bc5bc0f285a + b094183c726deb4e (as the online log), 8 drawn; before only
  b094183c726deb4e. Not seen on screen (the start camera faces away). ctest -E world_query_candidate 252/252.
- State: not committed; asking the user to commit and merge into CE main.

FIRST PERSON BHOP: A FUN MOD AS A PLUGIN (.SCE WITH ITS OWN CODE), HALF-LIFE 2 / PORTAL AND CS:GO BUNNY HOPPING (2026-12-08, branch
  `first-person-bhop` from CE main 67be33d0, worktree ..\.CLAUDE WORKSPACES\skate3-ce-bhop; user: "make fun mod where when enabled it puts
  the player in first person and gives you both portal1/hl2 style bhopping and csgo style bhopping ... make it a sce mod file so it doesnt
  show up for me people if they dont got the sce file dont gotta be encrypted", "pack as much code into the sce ... so were not wasting
  compile time on fun code"). Details: research/modding/PLUGINS.md, research/modding/FIRST_PERSON_BHOP.md, docs/MODDING.md.
- New pack type `plugin`: mod/plugin.dll (x64, C ABI modding/include/skate3/modding/plugin_abi.h) + mod/plugin.dll.sig (Ed25519 by the
  release key: tools/sign_plugin.py; the launcher installs / copies only signed ones, launcher/backend/plugins.py + plugin_signing.py,
  SCE_ALLOW_UNSIGNED_PLUGINS=1 for a developer). Launcher copies enabled ones to gamedata\plugins; playtest layout passes --plugins-dir.
- Game: tools/deck_viewer/plugin_host.* (load, sweep through the world's collision, mouse capture), ModManager::add_pack_mod (listed only
  while the pack is there; rows = the plugin's), main.cpp hooks (plugin frame after the held gate; possess = skater pads neutral + pinned,
  not drawn (DebugViewer player_hidden now zero-scales his board; joint poses empty), plugin view / stream focus; place = location
  teleport on foot, only in free roam), PauseMenuHost::set_plugin_overlay (speedometer line, crosshair). --mod takes a plugin's id.
- The mod: plugins/bhop (source_movement.hpp = Source SDK 2013 gamemovement port, bhop_plugin.cpp = settings / input / bot),
  <build>/Bhop.sce (182 KB, signed in this checkout), mod/styles/hl2.cfg + csgo.cfg (Source cvar names). Off by default; page: Movement,
  Auto Hop, Air Accelerate, Mouse / Stick Sensitivity, Field of View, Speedometer, Crosshair.
- Checks: ctest -E world_query_candidate 252/252 (bhop_movement new, mods_builtin with the plugin checks); launcher test_plugins 11 +
  the suite; hidden runs (SKATE3_PLUGIN_TEST bots) at University: CS:GO strafing 250 -> 859 u/s in 14 s, HL2 back hopping 285 -> 3144 u/s
  in 7.9 s; skater / board / shadow not drawn. Video: session notes ce-bhop-first-person.mp4.
- Not checked: real keyboard / mouse / pad input and the mouse capture (hidden runs have none); a map travel while possessed.
- State: MERGED into CE main (user, 2026-12-08: "put Bhop.sce in the distributable mods and merge the code you made into main"; not
  pushed); Bhop.sce 1.0.2 (signed) copied to build-dist\Distributable mods. Branch / worktree kept.
- TEST FOLDER (user: "Make test folder"): `.TESTING BUILDS\Skate 3 Community Edition - Bhop` (tools/make_test_folder.py from the worktree,
  build 105317 = 8dd03575, config.ini from the New Mods folder; launcher/assets/runtime/SCEPatchRuntime.dll restored after). Bhop.sce
  installed + enabled in its launcher (profile default), synced to gamedata\plugins (signature accepted). Smoke: the folder's skate 3.exe
  hidden with --mod first-person-bhop=on + the CS:GO bot: plugin from gamedata\plugins, first person, 5 location teleports. (The
  playtest exe takes no map / `retail` arguments: passing them ended it at once with 0xC0000409, no log.) In game: Game Settings > Mods >
  First Person Bhop > Enabled (off by default).
- 1.0.1 (user: "allow mouse sense up to 15", "feel like i should be about half as tall"): Mouse Sensitivity 0.5 .. 15 (the old
  picks keep their places), new row Player Height 40 / 50 / 60 / 75 / 100 % of Source's player, 50 % by default (eye 0.81 m; speeds,
  jumps and the step up unchanged). Test folder's launcher has 1.0.1 installed and synced (19:50).
- 1.0.2 (user: "autobunnyhopping is still not proper on portal 1 as stopping after a abh you can AFH by holding s, and do csgo style
  shi", "copy the bhop settings for csgo bhop servers too"): Movement = Half-Life 2 / CS:GO / Portal. Portal: HL2's jump code, no-suit
  150 u/s, sv_airaccelerate 3 (INFERRED, so holding S after an ABH keeps accelerating, as SourceRuns describes); CS:GO's own
  sv_airaccelerate 150 (bhop server). ctest bhop_movement: Portal ABH->hold-S AFH 3508 u/s, HL2 the same 285. Test folder: 1.0.2 synced.

LAUNCHER: THE COSMETIC BUILDER NO LONGER CLOSES THE LAUNCHER; ANY UNEXPECTED ERROR IS LOGGED AND SHOWN (2026-12-08, branch
  `builder-crash` from CE main 44898ec4, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "cosmetic builder, when making
  1 cosmetic, then installing and immediately making a new one, when selecting the model the launcher always crashes for certain
  people, it doesnt crash for me"). Details: launcher/README.md "Errors".
- Cause: each change in the builder (a pick in the Model box) runs cb.check, which copies the pack's images into a %TEMP% scratch
  folder and removes it; run_check caught only LauncherError, and PyQt 5.15 ends the process (qFatal, nothing logged) on any other
  error leaving a slot. Shown here: a scratch file held open (as an antivirus scanning the fresh copy does) makes the old check
  raise PermissionError [WinError 32]; the builder page as the launcher runs it then dies at the pick (exit 127, no message). Not
  reproduced without that (offscreen, both layouts, popup / wheel picks, 78 models): the testers' exact error is not known.
- Fix: backend/cosmetic_builder.py check / export_sce TemporaryDirectory(ignore_cleanup_errors=True); gui/cosmetic_builder_page.py
  run_check says any other error on the check line ("The check could not run: ..."), install makes its scratch inside the try and
  reports any error, the Edit Skater picture's copy is guarded; gui/error_report.py (main.py): sys.excepthook / threading.excepthook
  log to launcher.log and show "Something went wrong" (launcher keeps running), faulthandler into data/logs/crash.log.
- Checks: launcher pytest 238 passed, 1 failed = test_the_builder_fits_the_window_at_full_size (fails on CE main too: the editor
  column's minimum width at 1600x950, not this change); new tests: held scratch file, a check that cannot run, the error report.
  Held-file pick: old page dies, new page carries on; a timer's ZeroDivisionError with the hook: shown, launcher still running.
- State: committed c713573f, merged into CE main 1e546e04 (user: "Commit and merge"), not pushed. If a tester still crashes: their data\logs\launcher.log
  and crash.log say where.

PARTY PLAY 1-UP: "PRESS A TO START" NOW WORKS (THE HOST'S OWN READY SCREEN BEFORE EACH RUN) (2026-12-08, branch `press-a-1up` from
  CE main 67be33d0, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "the press a to start toggle doesnt work in 1 up my
  guy fix that shi"). Details: research/PARTY_PLAY.md section 30.
- Cause: TU3's 1up graph never calls FrontEnd.OpenPressADialog (challenge lab trace: 0 calls; Spot Battle 6), so the switch had
  nothing to switch: On and Off both played 1-Up with no ready screen.
- Fix (Better Party Play only): party_play_host.hpp ready_1up / ready_held: with the switch On the host asks for the ready screen at
  each 1-Up countdown (player on show, Better Party Play's round count), holds the graph until A, keeps the hudcomplete; main.cpp
  sets it from the "press_a" flag, holds the countdown HUD / central message while it is up, demo header party_ready_1up (older
  party demos play with --party-flag ready_1up=0).
- Checks: hidden 1up_univ_01 2 players On (7 runs, 7 screens, held until A), Off (unchanged), solo On, 3-2-1 On (counts after A);
  ctest -E world_query_candidate 251/251.
- State: committed 9cac7d9f, merged into CE main 44898ec4 (user: "Commit and merge"), not pushed.

WEATHER: AFTER RAIN IS A CLEAR SKY OVER DRIED GROUND WITH PUDDLES LEFT, ITS OWN WETNESS SLIDER (2026-12-08, branch `after-rain-dry` from CE
  main 67be33d0, worktree ..\.CLAUDE WORKSPACES\skate3-ce-after-rain; user: "the after rain is too much rain, have no clouds with the after
  rain and have intermittant puddles, not like it is now like it should basically be fully dried up, actually add a slider of 'wetness'
  when after rain is selected"). Details: research/modding/WEATHER.md "After Rain".
- render/weather.hpp: After Rain is not `covered` (no clouds, the map's own sky); its film of water dries (wet -> 0, 90 s after rain) and
  HostWeatherFrame::puddles = the Wetness (in 20 s, out 2 min) -> ShadowUniform host_weather_extra.w. HostWeatherFrame::watery() gates
  the SSR copies, the drops pipeline and OFF_WEATHER (vk_renderer.cpp).
- map.frag: puddles where the puddle field (the rain's own: wx_fbm 0.16 / m + 0.25 wx_noise 1.3 / m) passes 0.75 + 0.2 (1 - Wetness)^1.5
  on flat open ground: 1.6 / 4.4 / 8.9 / 20 % at Wetness 1 / 3 / 5 / 10; a damp edge round each (flat ground only), still water.
  WeatherSystem::puddle_field / puddle_threshold / puddle_at are the same numbers on the CPU: the wheels' spray and the foot splashes only
  in a puddle (wheels: flat from the plane through three of them).
- Settings: HostGraphics / HostLighting::Weather `wetness` (0.1..1, 0.3 default); the Weather mod (1.1.0) row Weather Intensity reads
  **Wetness** while After Rain shows (storage `wetness`, 3); `--weather after_rain,N` sets the Wetness. Menu: HostSettingRow::title_now /
  shown_title(); OptionsScreen notes the titles the movie was given (note_title) and retitle() writes a changed one into the drawn title
  fields in place after a change or a Random Weather refresh (the movie's state 50 keeps titles; a state 1 redraw puts the cursor on
  row 0, seen in a trace). A mods screen that draws rows itself must use shown_title() (the grid does).
- Checks: ctest -E world_query_candidate 251/251; weather_system (coverage, ramps, spray / foot splashes only in puddles, none on a slope); mods_builtin (the row reads
  Wetness under After Rain, Right steps it 3 -> 4 and saves, the cursor stays, back to Cloudy reads Weather Intensity); hidden runs at
  University spawn and a high fixed camera, Wetness 3 and 10, validation 0 (sheet in the CE main session notes, ce-after-rain-wetness.jpg).
- Not tried: the look in motion by hand, Skate 1 / 2 worlds and custom maps (same shader path as the rain's puddles), the spray in a
  puddle in a real ride (unit-tested only).

RAM: THE 10 GB WAS THE MAP SHADER'S DRIVER COMPILES AND THE CHALLENGE VAULTS' SCHEMA COPIES (2026-12-08, branch `ram-usage` from CE main
  5dc7969d, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "ram usage is high asf like 10gb if thats needed then explain
  why otherwise get that shi down"). Details: research/PERFORMANCE.md section 12.
- Causes: (1) frame feature variants compiled a whole map.frag set (~1 GB a compile in the driver, 1-3 minutes) for every new mask on
  two threads, 8 sets kept: the user's session climbed 5.2 -> 9.7 -> 12.1 GB; (2) the first start after map.frag changes compiles the
  base set on 14 workers: 11.0 GB; (3) ChallengeDb re-parsed skaterschema + its names for every challenge vault: ~640 MB.
- Fixes: vk_renderer.cpp select_map_variant (a kept subset set covers a new mask, its own compile after 1800 frames, 4 sets, 1 thread,
  remembered masks ahead cache-only via pipelineCreationCacheControl); compile_map_pipelines workers by free memory (~1 GB each, 3 GB
  spare); attrib_vlt AttribSchema shared, NameTable base; challenge_db parses the schema once.
- Diagnostics: SKATE3_ALLOC_REPORT_MB (tools/deck_viewer/alloc_report.cpp; names need LINK=/DEBUG:FULL); LOADING cpu / gpu lines with
  private_mb.
- Checks: ctest -E world_query_candidate 251/251; hidden runs before / after: University 80 s mean / max 5.70 / 6.90 -> 3.61 / 3.73 GB; six
  University <-> Industrial trips 5.66 / 7.43 -> 4.07 / 4.73 GB; Skate 1 7.17 / 8.75 -> 5.77 / 6.37 GB; loading screen 1.73 -> 0.99 GB.
- Kept (needed, explained in PERFORMANCE.md 12): reload district, anim warm, streamed Tex copies, Glow Painter triangles, collision.
- State: committed 3242ca7d, merged into CE main 67be33d0 (user: "Commit to main"), not pushed.

SKATE 2 TRUCKER CAPS: OPTION 3 (45 RIGHT) NO LONGER STRETCHED (2026-12-08, branch `skate2-hat-45right` from CE main e0965371, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "option 3 on some hats broken", "Hair or head pokes through", "its male option 3
  black hat"). Details: research/CREATE_A_SKATER.md "Skate 2's trucker at Option 3".
- Cause: Skate 2's trucker_cap_45right_male (Option 3 of all eleven Skate 2 truckers) is skinned to Skate 2's 53-joint head rig
  (HeadEnd, Face, eye / brow / hair joints); every other Skate 2 cap hangs on Head alone. On Skate 3's head the cap was pulled out of shape.
- Fix: assets::hat_rigid_on_head (foreign_cosmetics), called for Skate 2 Hat parts in cas_live_skater.hpp: every point on Head.
- Tools: foreign_cosmetics_tests SKATE3_HAT_STYLES=1 (each hat's Style options in Edit Skater's order) / SKATE3_HAT_MESHES=names.
- Checks: picture tool before / after on the trucker's five styles (only Option 3 changed); Edit Skater with the user's skater turned
  round on Skate 3's trucker (fine); foreign_cosmetics synthetic check; ctest -E world_query_candidate 250/250.
- State: committed dbcb405a, merged into CE main 5dc7969d, not pushed.

FULL CHARACTERS: A WHOLE SKATER FROM A GLB, ITS OWN SKELETON, BODY MODS > CHARACTERS, STREAMED ONLINE (2026-12-08, branch
  `full-characters` from CE main 29228afb, worktree ..\.CLAUDE WORKSPACES\skate3-ce-custom-cosmetics; user: "add support for full
  character swaps ... pick full characters that load from a glb file including allowing the person to change the skeleton, add the
  skeleton into the blender cosmentic plugin"; "for stream, limit it to a set amount of verts if its too many just load default skater,
  and allow a toggle in other that turns off custom mesh rendering"). Details: research/FULL_CHARACTERS.md.
- assets: full_character.hpp/.cpp (registry, build_full_character, retarget_full_character_poses), custom_cosmetics.cpp ("character"
  entries, read_full_character_glb, thumbnails, build stamp), SkaterModel::Skin rest / driven (bundle chunk S3RST01), create_skater.cpp
  (Body Mods > Characters, menu 40, option 131; Record::character; rows hidden under a character say so).
- viewer: DebugViewer set_character_joint_poses / _named / set_extra_actor_poses retarget; replace_character carries the rest set.
- host: CasLiveSkater builds the character (reference = the default skater of its gender; the board's maps from the record);
  online_items.hpp make_character_items / assemble_character (S3CI v1 items, no server change; 50,000 points, 20 parts);
  main.cpp glue, Mods > Other > Custom Meshes (config.ini online_custom_meshes), test aid --character-online-test ID.
- launcher: cosmetics.py accepts character entries. Blender kit: character.py, Full Character panel (New / Check / Fix / Export).
- Checks: ctest -E world_query_candidate 249/249 (full_character new); launcher test_cosmetics 55; kit tests_headless 0 failed in Blender
  4.2 and 5.2; --character-online-test on both test characters (9 items, 2.2 MB, rebuilt identical); hidden runs: a 1.2x male with a
  tail rides University feet on the board; Edit Skater's Characters grid (None + two), a pick rebuilding the set's skater, deck intact.
- build_cosmetic_kit.ps1 now builds data/skaters.blend with the OLDEST Blender from 4.2 (a 5.2-saved file did not open in 4.2); the
  rebuilt kit zip is in build-distlender plugins.
- Not done / known: two games trading a character through a 0.3.7 server (offline round trip only); a resized character's Edit Skater
  hand misses the held board (the board stays at the game's hand); Custom Meshes applies to looks received after it is switched.
- State: committed on `full-characters` (user: "Commit and merge"); merged into CE main by the CE main session.

CUSTOM CHALLENGES + SMOKEY'S CHALLENGES PACK (2026-12-09, branch `new-mods` after CE main 22e4687c, the CE New Mods session; user: "smokey made a
  mod where custom session mods were a thing in this menu ... add them as a optional mod thats packed a sce file, build the logic for
  custom challenges into the game as i think well make it possible for a user to make a custom challenge ingame ... make a test build").
  Details: research/modding/CUSTOM_CHALLENGES.md, docs/MODDING.md "Custom Challenges" / "Challenge packs".
- Source: `Native build\comp menu fixed maybe\S3Native` (Smokey + Wispp's comp menu, C# memory trainer). Its 1-Up Replacer / Round
  Loader wrote a district, turn time, start locator and three spawns (forward row + position) over Joey Brezinski's 1-Up.
  tools/comp_sessions/import_comp_menu.py turns them into assets/mods/smokeys-challenges/mod/challenges.json (179 1-Ups).
- Game: challenge packs (type "challenges", tools/deck_viewer/challenge_packs.hpp + _party.hpp) run as Host::Custom games (the
  custom maps' path) in Party Play; rows under each pack's group on the Party Play map (Kind::pack); --challenges-dir (playtest:
  gamedata\challenges); built-in mod `custom-challenges` (config custom_challenges, on). Build: Smokeys Challenges.sce + challenges\ beside
  the exe. Launcher: backend/challenges.py (check + sync), tests/test_challenges.py.
- Checks: ctest challenge_packs, mods_builtin (13 mods); launcher 261 tests; hidden Party Play runs of Mini-Mega Redux (New San Van),
  Car Park (Downtown garage), Community (Skate 2 Community Center DLC).
- Not done: the in-game editor (the format is ready for it); online play of pack games; the picked row's travel was not driven
  through the Party Play menu in a hidden run (the runs start on the session's map with --party-play).

HUD STYLE MOD (2026-12-09, branch `new-mods` after CE main b28c3e97, the CE New Mods session; user: "insode hud mods add a section to
  switch between skate 3/2/1 uis, keep the pause menu skate 3 just the HUD"). Details: research/modding/HUD_STYLE.md, docs/MODDING.md
  "HUD Style".
- Builtin mod `hud-style` (config key hud_style, on; Skate 3 = no change), one of HUD Options' rows: HUD = Skate 3 / Skate 2 / Skate 1
  (storage `game`). assets/hud_style (request, availability). PauseMenuHost: HUD screens built in build_hud_screens() (moved out of
  build()), rebuilt by update_hud_style() from foreign_fe_movie() = the player's Skate 2 / Skate 1 data/fe/screens.big (sources
  "[Skate 2] data/fe/..."), each element falling back to Skate 3's; replaced screens kept in retired_hud_.
- Skate 2: same hud2 movies and controllers; trick display + both leaderboards + dpo answer Skate 2's natives. Skate 1: the trick
  display (hudComponents/trickdisplay; TrickDisplayScreen skate1 mode: Show / UpdateDisplay / UpdateStance / ActivateTrickScoring at
  a sequence's end) and the timer (hudComponents/timerhud; HudTimerScreen skate1 mode). The APT reader now knows const kind 4
  (register): Skate 1's compiler pushes registers through the table.
- Checks: mods_builtin (HUD Style block: Skate 2 / Skate 1 when their data is there), hidden runs (notes ce-new-mods\hs_shot.ps1).
- Not done / known: Skate 1's other HUD parts (centre messages, leaderboard: drawn by Skate 1's hudbase) stay Skate 3's;
  Skate 1's film strip uses a clip-depth mask the renderer does not do; no Skate 1 bail animation (the published state has no bail).
- Checks run: ctest -E world_query_candidate 256/256; mods_check with SKATE1_DATA (Skate 2 and Skate 1 blocks pass); hidden runs:
  free skate tricks and Party Play 1-Up / S.K.A.T.E. with each HUD; video in the CE notes folder ce-new-mods\hud_style_video.mp4.
- State: d01706f6 on `new-mods`, MERGED into CE main dabba6ce (ff after merging CE main 9c9c9759 in; the user's "Merge it",
  2026-12-09; ctest 256/256; not pushed). Back to retail: HUD = Skate 3 (or the mod off).

CUSTOM FONT MOD (2026-12-08, branch `new-mods` after b388574e, the CE New Mods session; user: "new mod allow the user to swap in any
  font and font size they want, the font should bable to load from any font type eh ttf otf or any other common standards"; answers:
  every text, a fonts folder + drop on the game window, a separate title font, separate HUD and menu sizes).
  Details: research/modding/CUSTOM_FONT.md, docs/MODDING.md "Custom Font".
- assets/font_raster (DirectWrite: ttf / otf / ttc / otc / woff / woff2 -> 1024 atlas + blurred copy), assets/custom_fonts (request,
  published HUD / menu sets, fonts dir), PauseMenuHost::update_custom_fonts (3 fixed texture slots, capitals matched to Futura's),
  AptInstance::font custom first, builtin mod `custom-font` (config key custom_font, on), --fonts-dir (playtest gamedata\fonts).
- Checks: ctest font_raster, mods_builtin (Custom Font block); hidden-run screenshots.
- Then (user: "change the images that just text to being based on fonts like the fakie/switch stuff and the x2/x3"): the HUD's
  pictures of words in the body font: trick display x2 / x3 and SWITCH / FAKIE, the 3-2-1-Go! countdown, the leaderboard's SKATE /
  1UP strips (apt_renderer emit picture_word; table in research/modding/CUSTOM_FONT.md). Test aid SKATE3_TEST_MULTIPLIER.
- State: 2918b727 + 0db69105 on `new-mods`, MERGED into CE main (ff, on the user's "Merge it now", 2026-12-08; not pushed).
  Back to retail: Body Font Game Font, Title Font Same as Body, both sizes 100 % (or the mod off).

EVERY SPOT BATTLE RUN GETS ITS 2 S, THE LAST ONE TOO (QOL, 2026-12-07, branch `new-mods` after CE main 94ce3020, the CE New Mods session;
  user: "theres a thing at the end of a online challenge in the comp community its gets called challenge and it makes it so the user
  doesnt the extra 2 seconds you normally get, can you remove that so every round gets 2s extra", "this is a QOL mod so just rewrite
  the code and have a dev config.ini thing to turn it off but dont expose to user"). Details: research/PARTY_PLAY.md section 29.
- TU3's Spot Battle graph skips the 2.0 s end window on the challenge's last run; kTu3LastRunWindowSource (missions) gives it the
  window too (online: spot_battle_online_graph; Party Play: spot_battle_last_run_graph for type 53). main.cpp's real-time end clock
  watches its timer as well. Off: config.ini [dev] last_run_window = off (not in the shipped config).
- Checks: ctest spot_battle_last_run_window; hidden Party Play and two-game online runs (every run's end 121 ticks in 2.0 s, the
  last included, games in step).
- State: b388574e on `new-mods`, MERGED into CE main with Custom Font (the user: "Both", 2026-12-08; not pushed).

MUSIC DISPLAY: LONG LINES END IN "...", AND THE CARD AND THE MEDIA QUICK MENU TAKE HUD COLOURS (2026-12-08, branch `chyron-ellipsis`
  from CE main 8a4725fb, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "the music display, can we make the text not extend
  out the edge instead do the ...", "also make the music player recolor too properly", "the music player i mean the media overlay").
  Details: research/SOUND_PROGRESS.md (now-playing popup), research/BUGFIX_NOV30.md (theme movies).
- assets/src/hud_central.cpp: the chyron class's FixUpString / FixUpSmallString (RECOVERED from main/chyron.apt's ActionScript),
  done by the host: lines cut with "..." until the hidden measuring field fits the line's width.
- assets/src/apt_renderer.cpp kThemeMovies: + main/chyron (navy panel, light-blue rim) and hud2/hudphonelist (the LB quick menu with
  the Media Controls rows): blue art takes the glow swatch; album cover, EA logo and button glyphs keep their colours.
- tools/deck_viewer/main.cpp: test aid `--menu-input nowplaying=TITLE;ARTIST;ALBUM`.
- Checks: mods_builtin (long lines stay inside the card); hud_colour_check (the card's art takes the glow; retail unchanged); hidden
  captures with a long title and with HUD Colours (text Yellow / glow Red, the fake SMTC session for the Media Controls popup and rows);
  ctest -E world_query_candidate 248/248.
- State: not committed; asking the user to commit and merge into CE main.

LAUNCHER AUTO-UPDATER FROM GITHUB RELEASES, SIGNED (2026-12-08, branch `launcher-updater` from CE main 35adf9f9, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-updater; user, 2026-12-07: "checks for updates on launch and then asks the user to download the new
  version it should update both the launcher and the skate 3 exe", "make auto updating disablable and all test builds have that off",
  "keep the last build for rollback", "sign playtest builds", "lets have a new key ... as a txt file so i can send it drifty").
- launcher/backend/updater.py: releases from api.github.com (drafts / prereleases ignored, newest by publish time), the folder's exes
  matched to a release by SHA-256 (build ids are random), Update / Later / Skip, download + check, rename-and-swap of the running
  launcher.exe, relaunch with `--after-update PID` (main.py waits for the pid), previous build kept for Roll back. Details:
  launcher/README.md "Updates".
- Signing: launcher/backend/ed25519.py (RFC 8032, pure Python) + release_signing.py (RELEASE_PUBLIC_KEY 58a61a7a...). The private key
  is the user's text file local\release-signing\sce-release-signing-key.txt (git-ignored, never printed). tools/sign_release.py
  writes sce-release-<build>.sig beside a folder. tools/make_test_folder.py signs every folder it makes when the key is there, and
  turns the folder's Automatic updates off (docs/TEST_FOLDER.md step 5).
- UI: gui/update_dialog.py; Settings > Launch > Launcher: Automatic updates, Updates (Check now + status), Roll back.
- Checks: launcher pytest 231 passed (test_release_signing 8, test_updater 9, test_update_dialog 3). End to end with the built
  onefile launcher.exe: a fake GitHub on 127.0.0.1 (settings updates.api_url), signed with the real key, Update clicked through UI
  Automation: the old launcher quit (exit 0), launcher.exe + skate 3.exe = the signed new ones, stamp build 222222, previous\ kept,
  config / save / mods unchanged, the new launcher said "updated: build 222222".
- Found: the launcher ended with 0xC0000005 after QApplication.quit (all work done); the update restart now ends with os._exit(0)
  after the normal close. The tray's Exit (QApplication.quit) probably has the same exit crash: not looked into.
- Not done: a real GitHub release with a .sig (the next published playtest is the first); Roll back through the GUI (unit-tested only).
- Video of the update (local fake GitHub): session notes ce-launcher-update.mp4.
- State: in CE main since 8a4725fb (user: "Commit it", "merge into main").
- 2026-12-09 follow-up (user: "the link for skate 3.exe should also search for skate.3.exe in the root folder as github changes that",
  and an "Update failed ... not signed" box: v.0.2.0 = build 619025 went up without build-dist\sce-release-619025.sig, which matches
  its exes): the launcher renames GitHub's skate.3.exe to skate 3.exe at start, or puts it over an older skate 3.exe when newer and a
  playtest exe (game_folder.py take_github_game_name); a release without a .sig is "unsigned" and not offered. Pytest 260 on main.

BETTER PARTY PLAY: SCORING BOXES ON / OFF (2026-12-07/08, branch `party-scoring-boxes` from GitHub main 84f0c238, worktree
  .claude/worktrees/party-scoring-boxes; user: "i want the actual retail scoring boxes to be visable on all the spot battles and 1upx",
  "just like the courner outline"). Details: research/PARTY_PLAY.md section 31.
- On: a Spot Battle's own SpotVolumes drawn in the world as cyan outlines (tools/deck_viewer/scoring_boxes.hpp). Off by default, on the
  mod's page only (user: "i want it in the mod settings"; works in play). Display only: scoring unchanged. Local Party Play only.
- 1-Ups draw nothing: none of them has a scoring area (their tricks count anywhere).
- An earlier "lines count anywhere" rule on this branch was removed at the user's word; do not bring it back.
- skate3_mods_check is built with /bigobj (its one test file passed the object format's section limit).
- Checks: mods_builtin; hidden runs with pictures: The Kink, Rosalita Park, Grinds of Destiny (box shown), a 1-Up (none), the mod page On / Off by pad
  and kept after a restart; ctest -E world_query_candidate 250/250. Not run: Skate 1 / Skate 2 spots, DLC spots, switching it mid-battle.
- State: committed on `party-scoring-boxes` and pushed to GitHub main on the user's word (2026-12-08).

ONLINE: THE MARKER SETS ITSELF IN THE LOBBY (2026-12-08, branch `online-marker-fix` from GitHub main 84f0c238, worktree
  .claude/worktrees/online-marker-fix; user: "markers don t set when joining a lobby or no after a challenge (they shouldnt set while in
  a actual challenge) fix", then "Yes, automatically"). Details: research/ONLINE.md "The marker sets itself in the lobby".
- session_marker.hpp LobbyMark + main.cpp lobby_mark: the marker is set at each online arrival and once a round is over for the player.
  Never during a challenge; offline, Party Play and career code paths unchanged. Test: session_marker_lobby.
- Checked: build/game Release, ctest -E world_query_candidate 251/251 (built with env CL=/bigobj: tests/rendering/mods_check.cpp fails with
  C1128 on this PC's compiler at 84f0c238; party-scoring-boxes and epic-khayyam-1402ff carry the CMake fix uncommitted).
- Two hidden games, local protocol 19 server, throwaway key, ots_univ_01_ol (Spot Battle): set by itself at the join (host, joiner), after
  a finished round, a host-ended one, Leave Challenge, and after a move to Downtown; returned to after the join, the leave and the
  move. Set and use by pad refused in the round. Offline free skate by hand works, no automatic marker; Party Play still refuses it.
- Host gone mid-round: the guest plays on as host; a scripted press queued during the paused results screen set the marker as the lobby
  came back, so the automatic one was not seen there (same online_round_over). Not run: the other game types, San Vanelona / San Van,
  a career challenge, the official server, a real pad.
- State: committed on `online-marker-fix` and pushed to GitHub main on the user's word (2026-12-08). Only the player's own build matters (no network change).

ONLINE: LOBBY CODES, SESSION LIST (2026-12-08, branch `claude/epic-khayyam-1402ff` on GitHub main 84f0c238, worktree
  .claude/worktrees/epic-khayyam-1402ff, merged into main 2026-12-08; user: "show me the session list and pw lobbys", then "Yes, finish those").
  Details: research/ONLINE.md "Lobby codes and the session list".
- Host Actions shows the host's lobby code; the Online Challenge Map's Sessions tab has Join By Code (keyboard or pad, over the map);
  sessions name their players; the open map's Sessions tab fills again when the server's list comes in.
- Dropped at the user's word: End Challenge for every type, Enter Challenge, the Spot Battle end without Infinite Rounds.
- tests/rendering: skate3_mods_check needs /bigobj now.
- Checked: build/game Release (one job), ctest -E world_query_candidate 250/250.
- Before the code entry moved over the map: two hidden games on a local 0.3.7 server shared a private free skate by its code.
- Not checked in a game: the code entry over the map, its D-pad digits, the Sessions tab filling again; the official server; a Skate 2 peer.

ONLINE: SKATE SCHOOL AND SKATE 1'S SAN VAN AS FREE SKATE LOCATIONS (2026-12-07, branch `online-skate-school` from CE main 795401bc,
  worktree .claude/worktrees/online-skate-school; user: "there is no skate school location in online", "also add the skate 1
  freeskate locations aswell"). Details: research/ONLINE.md "Skate School and San Van free skates".
- Online Challenge Map > Freeskate Locations: Skate School (one row) and San Van (22 spots, with the player's Skate 1). Keys of this
  port's own: only Community Edition players with this build meet there; no server change.
- The two-player runs were before the merge of GitHub main 35adf9f9 (protocol 19), on a local protocol 17 server.
- Checked: skate3_online_places_tests with the game data and Skate 1; hidden two-player runs on a local protocol 17 server (two players
  see each other at Skate School; the host moves the session on to San Van and Downtown).
  Two players arrived at all 22 San Van spots without a bail, then at Skate School, and both left with Quit Session.
- San Van's player slots take free ground around the locator (skate1_free_spawn): a fixed step put player 2 in Zen's wall and on Joel's bench.
- ctest -E world_query_candidate 250/250 after the merge of GitHub main 35adf9f9.

CLOTH WIGGLE ON THE GAME TICK (2026-12-07, branch `playerlist-fix`, CE main session; user: "wiggle on clothing is frame rate dependent,
  tie it to tickrate").
- ROPA stepped once per 1/30 s (kPresentationStep, TU3's 30 Hz presentation INFERRED) with a late frame's whole time in one step; drawn
  frames between steps carried the particles rigidly with the body, so the look changed with the frame rate. Now assets/ropa.hpp
  kClothStep = 1/60 s: SkaterCloth::apply gathers the time and runs one Effect::update(1/60) per tick passed (more than
  kClothMaxSteps 6 = a reset, the 0.1 s rule as before). research/CLOTH_HAIR.md says so.
- RUN: ropa_tests: 300 fps takes 120 steps in 2 s; 1.5 s of travel at 30 / 60 / 300 fps takes the same steps and ends with the same
  cloth (91 / 91 / 91 steps; 300 fps ends identical to 60 fps, 30 fps within 0.07 cm, each tick of a frame stepping with drivers
  blended from the last step's to the frame's); build + ctest -E world_query_candidate.
- State: committed on `playerlist-fix`.

PLAYER LIST: NO OVERLAP AFTER KICK / MAKE HOST / SPECTATE (2026-12-07, branch `playerlist-fix` from CE main bf8b24fd, CE main session in
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "after kicking someone the player list is still bugged", a picture of the
  list with the player names drawn over Kick / Make Host / Spectate).
- Cause: an action picked in the list's sub-menu closes the pause menu with the friends movie still in its sub-menu (GoToSubMenu sent,
  no GoToRootMenu); the next open sent only InitList, so the root rows drew over the sub-menu's.
- Fix: assets PlayerListScreen::movie_sub_ (set with GoToSubMenu, cleared with GoToRootMenu); on_open sends GoToRootMenu first when it
  is set; the refresh after a join / leave also checks it.
- RUN: local keyed 0.3.7 server, two hidden clients: Player List > Test B > Kick > No, then the list again: before, "Test B" over "Kick"
  with Make Host / Spectate showing; after, the one row "Test B" (scratchpad playerlist\before|after\5_reopened.png).
- State: committed on `playerlist-fix`.

MOVABLE HUD: THE MUSIC DISPLAY MOVES TOO (2026-12-07, branch `movable-music` from CE main bf8b24fd, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "erm you missed the music display for movability"). Details:
  research/modding/MOVABLE_HUD.md.
- assets/hud_layout: a 16th element, Music Display (`music_display`): the now-playing card (main/chyron, a new song or a Media
  Controls track), matched by its movie path like the other retail HUD movies; box 82, 523, 382 x 128 (its resting card drawn
  headless), on the left edge. Saved layouts without it keep it at its retail place.
- pause_menu_host.hpp: test hook `now_playing_frame_for_test` (one frame of the card alone).
- Checks: mods_builtin (the card is what the editor sees, moved 150 right / 300 up it is drawn there at its size, it still hides
  on its own); ctest -E world_query_candidate 247/247.
- State: not committed; asking the user to commit and merge into CE main.

THE HELD BOARD'S TRUCKS NO LONGER LEAN IN EDIT SKATER (2026-12-07, branch `cas-truck-tilt` from CE main 050d7bc9, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "truck falls to the side in edit skater it shouldnt"). Details:
  research/CREATE_A_SKATER.md "The held board's trucks".
- The skater sets draw the held board from a physics snapshot taken at the set's load; trucks were leaned by its unsettled wheels.
  board_skin_poses at_rest + DebugViewer::set_board_at_rest(true) in the sets: the trucks as built. Riding is unchanged.
- Checks: before / after Edit Skater captures (Loose trucks); rendering_tests; ctest -E world_query_candidate 247/247.
- State: committed on `cas-truck-tilt` (89e4f176) and merged into CE main on the user's "Commit to main" (not pushed).

ONLINE 1-UP: THE SCORE BAR SHOWS THE SCORE TO BEAT AT EACH RUN (2026-12-07, branch `online-sync` from CE main 0dd338f0, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "its not changing the score to beat thing on the hud after switching rounds", "person A
  hits 30,252 ... player b ... it should say 0/30,252 at the start"). Details: research/ONLINE.md "The 1-Up's score to beat".
- CAUSE: the online HUD holds the bar's second number (B, the round's best) while the bar is up (the user's 2026-11-17 Session Spot
  rule) and let it catch up only when the bar hid. A 1-Up keeps the bar up for the whole round (setup_run shows it again at every run
  with DPOSetParams(0, best); end_round hides it), so every run after the round's first kept "0 / 0 pts".
- FIX: ChallengeHud::Dpo::show_serial counts HUD2.Show(group, 15, true) (challenge_natives.cpp); main.cpp's hold lasts one showing.
  A Session Spot's run still holds its best; Party Play never held B.
- Checks: ctest online_one_up_turn now also needs every run to show the bar again with B = vars.RoundBestScore ("to beat 0 5000
  5000" each round, 3 players); ctest -E world_query_candidate 247/247. Hidden two-game 1-Ups on the local 0.3.7 server: no line scored (the kickflip aid lands none at 1up_univ_02's
  start, with no controller or a virtual pad; 1up_univ_01 is not played online), so the bar read "0 / 0 pts" all game:
  the in-game bar with a real score to beat is NOT seen yet.
- State: committed on `online-sync` (29979f26) and MERGED into CE main on the user's word ("Merge it", 2026-12-07, after CE main
  050d7bc9 was merged into the branch). Not pushed.

RENDERED CLIPS LOAD THE WORLD'S DETAIL AROUND THE CAMERA (2026-12-07, branch `render-lod-camera` from CE main 0dd338f0, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user, with a clip: "rendering a clip doesnt do the lods based on the camera position in
  renders instead of player positiopn"). Details: research/DEMO_FILES.md "A render's world detail follows its camera".
- tools/deck_viewer/main.cpp: the render process's editor camera (Render Video's take, the Advanced Editor's camera keys) is the stream
  focus with the skater's hips (set_replay_stream_focus, as the Replay Editor does), so the detailed cells and textures load where
  the camera is, not only around the skater.
- Checks: a take 350 m from the skater rendered with the old and the new build (old: low-detail foreground; new: full detail);
  ctest -E world_query_candidate 247/247.
- State: committed on `render-lod-camera` (b64105bd) and merged into CE main on the user's "Commit to main" (not pushed).

ONLINE KICK WORKS AGAIN: THE PLAYER LIST'S KICK CONFIRMATION IS NO / YES (2026-12-07, branch `kick-fix` from CE main, CE main session in
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "kicking people dont work bro").
- Cause: the host's Kick (Player List, after TU3's confirmation ID_MESSENGER_KICK_CONFIRM) opened a park popup with Yes / No opening on No
  (option 1, the last row). The popup's highlight never moved off No (up did nothing, by menu input or the pad), so A always answered
  No and Session::kick was never called. The server's kick was fine (local 0.3.7 server: KICK_PLAYER removes the player, Kicked to
  him, his address barred from the game).
- Fix: main.cpp shows No / Yes opening on No (the form of Quit Session / End / Leave Challenge's confirmations, whose down-to-Yes
  works); Yes (option 1) kicks. Why a last-row default does not move was not traced (assets ChoicePopup / sk8popup's picker).
- RUN: local keyed 0.3.7 server, two hidden clients, a test hook picking Kick on the other player, pad Down then A: the popup shows
  Yes highlighted, "ONLINE the host kicks Test B", the server "host kicked Test B", Test B "You were kicked from the game". The hooks
  (SKATE3_ONLINE_TEST_KICK / _KICK_MENU, padbtn=UP / DOWN) stay on branch kick-check, not merged.
- State: committed on `kick-fix`.

A CONTROLLER LOST ON A BAD CONNECTION COMES BACK WITHOUT A REPLUG (2026-12-07, branch `controller-reconnect` from CE main 47e7c77c,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "some users are reporting that sometimes if a controller has a partially
  bad connection the controller gets lost and the player has to unplug and then replug the controller to fix the issue"; not
  reproducible on the user's PC). Details: research/RPCS3_PAD_HANDLERS.md section 6.
- src/input/pad_manager.cpp: a DS4 / DualSense seen streaming that goes silent 2.5 s (a read the half-dropped link left waiting, which
  never ended nor failed: the pad kept its frozen last state) is closed and opened again at the next 2 s scan; a pad found again at
  its old device path keeps its number and place; config mode: a player set to "XInput Pad #N" takes a free connected XInput pad when
  #N is gone (it came back under another number) and goes back to #N when it returns. PAD lines for XInput connect / disconnect.
- Checks: pad_input_tests (reconnect_tests), ctest -E world_query_candidate 247/247; a hidden game run reads its pad as before. Not checked with a real pad (none on this PC).
- State: committed on `controller-reconnect` (01b596cc) and merged into CE main on the user's "Commit to main" (not pushed).

(Lifted) `classic-peds` was held (user, 2026-12-07: "mark that as a none merge even if merge all is said until thats
  resolved") until Skate 1's red / blue peds were fixed: fixed 2026-12-09 (4b9d0397) and merged into CE main on the user's "Merge it".

SWAP SKATER HOVER CRASH (DEVICE LOST) FIXED (2026-12-07, branch `swap-hover-crash` from CE main 94ce3020, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "hovering over a saved skater in swap skater after saving another crashes the
  game", build 641405: "Vulkan: vkQueueSubmit(upload) failed (VkResult -4)"; the user suspected the join-freeze change). Details:
  research/PERFORMANCE.md 4.6.
- Cause: DebugViewer::load_character_swap joined the render thread, and it runs on the pickers' worker threads (the Swap Skater /
  Free Play / Call Skater preview read, Party Play's, an online player's look). The worker took the draw in flight from the host;
  the host's next frame then ran (and queued its draw) while the render thread still drew, RenderWorker then reported idle with
  that draw still to run, and replace_character's upload ran beside a draw: device lost. Old since the render thread (786d1120,
  2026-11-19), not the join-freeze change; it needs a host faster than the draw (uncapped / vsync on / a visible window).
- Fix (viewer/src/debug_viewer.cpp): no join in load_character_swap; join_render ignores a call off the thread that launches the
  draws (logs RENDER_THREAD ... ignored); the worker stays busy while a job is queued. HOST diagnostic SKATE3_RENDER_THREAD_DELAY_MS.
- Checks: reproduced on the old code (the worker took the in-flight draw on every hover; uncapped + 20 ms draws: vkWaitForFences
  VkResult -4, exit 1); fixed: two stress runs of 24 hovers clean (no stolen join, no overlap), save-then-hover runs clean;
  ctest -E world_query_candidate 247/247; a DownTown run clean.
- State: committed on `swap-hover-crash` (ee377f46) and merged into CE main 8565b62d on the user's "Commit to main" (not pushed).
  `classic-peds` (Skate 1 / 2 peds) is saved on its
  own branch, c2dea8c8, not merged.

ONLINE NAME COLOUR BOXES (2026-12-07, branch `new-mods` after CE main 308f7fde, the CE New Mods session; user: "online name color box
  changer", then from the photo "only the colour box" + "only on my screen", "allow a transparent color btw", "when clicking it in the menu
  open a submenu where it shows the actual screen with a full set of from player 1-8 as we support 8 player lobbys and then allow you to
  change each one"). Details: docs/MODDING.md HUD Colours row.
- HUD Colours > Online Name Colour Boxes: a page of Player 1-8 colour rows (Retail, Transparent, the swatches, A = hex), storage box1..8.
- AptHudPalette::name_boxes[8] (by slot); HudLeaderboardScreen::render: online (not Party Play) each row's player_<position>.tintBox gets
  its slot's colour through AptPlayer::colour_overrides (RGB replaced, alpha x: Transparent = not drawn; apt_renderer emit).
- PauseMenuHost: while that page is open, the leaderboard (online lobby data, Player 1-8, 130 %) is drawn left of the menu
  (update_name_box_preview / render_name_box_preview; OptionsScreen::host_screen_key).
- Checks: mods_builtin (the page, the preview shown / hidden, picks per slot, off / on), hud_colour_check (green / transparent / retail
  rows online, Party Play unchanged), the hex entry on a Player row (8b874d74; user: "allow you to click them and it lets you put hex
  in too"); hidden run screenshots (ce-new-mods notes online_name_colour_boxes.png, _hex.png).
- State: committed on `new-mods` (f604d463, 8b874d74) and merged into CE main on the user's "Merge it now" (not pushed).

CAMERAMAN IS BACK: GAME SETTINGS > CAMERAMAN DRAWS THE FISHEYE LENS IN PLAY (2026-12-07, branch `cameraman` from cpp main 38df3c5e,
  worktree ..\.CLAUDE WORKSPACES\skate3-cameraman; user: "pls add the camera man mode back into the game like the fisheye lens ect").
- The Cameraman row (GameSettings::cameraman, ProfileBackEnd +0xA5) was stored and saved but nothing read it. TU3 readers (IDA,
  every xref of dword_8306707C; research\private\tu3\symbols\cameraman\): (1) PostFX 0x827F4D28 picks post-effect set 4414 while it is
  on: bits 0x20 / 0x1000 make the final pass 827EE180 draw postfx_basictex_fisheyePS in play (RECOVERED); (2) 0x82801990, every
  frame from the RenderMan frame 0x827FF7D0, sets RenderMan+0x34788 (the "nis" render mode: DMO / entity technique 0x1E7BA14D and
  an extra off-screen pass, 827C1188 / 827823D8 / 82784298) when it is on and the world is not a park (+0x34786), gated by
  RenderMan+0x34787 whose writer was not found (RECOVERED reads, purpose INFERRED); the options menu and save only otherwise. No
  camera, shake or audio reader.
- Ported: (1). DebugViewer::set_cameraman (viewer/src/debug_viewer.cpp) adds the fisheye final pass of the Party Play intro's lens
  (postfx/main's warp, the vignette_gradient edge, tint (0, 1, 0, 0)) to every frame but a skater photo, also over the Replay
  Editor's / zombie look; main.cpp sets it from the menu's GameSettings every frame; `--cameraman on|off` presets the row for runs.
  NOT ported: 4414's full uber and DOF / motion blur passes (no switch in the port's post chain) and (2) the "nis" render mode.
- RUN: build + ctest -E world_query_candidate; hidden University starts `--cameraman off` / `on`: "CAMERAMAN fisheye lens on", the
  barrel-warped frame with the dark round edge (scratchpad cameraman\cpp\cameraman-on.png); off unchanged.
- State: ported from skate 3 cpp's `cameraman` commit (user: "quick fix for skate cpp that then gets merged back into ours"); merged
  into CE main by the CE main session. Not pushed.

THE END OF A RUN LASTS TWO REAL SECONDS WITH ONLINE SPEED ON; RETAIL CHECK: THE TIMERS COUNT TICKS (2026-12-07, branch `online-sync`
  from CE main d5e56b37, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "can you check retail ... is it tied to tickrate or
  not as ive been told its too fast, theres something called host drops", then "Yes, do it" to holding the clock for the end window).
  Details: research/PARTY_PLAY.md section 28 (and 27), research/ONLINE_SPEED.md.
- RETAIL (RECOVERED + MEASURED): a challenge timer is whole ticks ((int)(seconds * 60), one off per Simulation::SimUpdate2: timer
  manager 82D57960 / 82D57B20 / 82D57C98 / 82D57DE0, through 825523E0 and 82BD0E98), so the Spot Battle's two seconds after the run
  timer are 120 ticks: 2.0 s alone (the user's solo clips: 2.00 to 2.07 s to the fade), about 1.94 s at retail's 62 Hz with other
  players (four online clips: a displayed second = 29.0 frames of 30 = 0.967 s). Nothing host-only was found in the scripts or the
  timer code; the network's latency in frames is stored at Simulation + 0x94 and no reader of it was found. What "host drops" is
  in retail: NOT FOUND. Wispp's port has nothing by that name.
- CHANGED (HOST): while the end timer of the local player's own run counts (vars.EndRunTimerID), the game clock is 60 Hz in place of
  Online Speed's 61.5: main.cpp run_end_clock at the accumulator and the pad's per-tick read; online only on this game's own turn
  (online_challenge::Host::local_turn). Same ticks, so nothing changes for the other games of a round. A/B SKATE3_RUN_END_TICKS=1.
  The game logs "RUN_END the run's end: N ticks in S s (...)".
- RUN: Party Play hidden (ce-online-sync-tools/pp_runend.ps1): Online Speed on 121 ticks in 2.017 s (old: 1.967 s; Online Speed off:
  2.017 s). Two hidden games online: ots_univ_01_ol (TU3's graph) and ots_univ_10_ol (Skate 2's script): 121 ticks in 2.017 s on
  the player whose run ends, nothing on the one watching, state lines the same, SHUTDOWN clean. ctest -E world_query_candidate 247/247.
- NOT RUN: by hand on a pad. NOT CHANGED: the turn timer itself still runs 2.5% fast with Online Speed on (a 20 s run is 19.5 s),
  as retail's does online; a 1-Up has no end window.
- State: committed on `online-sync` (d65f1b93) and MERGED into CE main with the 1-Up join port below on the user's word
  ("Merge both", 2026-12-07, after CE main 308f7fde was merged into the branch). Not pushed.

ONLINE 1-UP: A PLAYER WHO JOINS A 1-UP IN PLAY IS TAKEN IN (THE RUST PORT'S 0.3.7) (2026-12-07, branch `online-sync` from CE main
  d5e56b37, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "round select seems to be broken if you have come from a
  different session too", then "Yes, port it" to the offer of this port; whether this is what he saw is NOT confirmed). Details:
  research/ONLINE.md "Joining a 1-Up in play".
- WHAT WAS MISSING: the 0.3.7 server tells a 1-Up's players that a member waits to join (ChallengeJoining), a player's game holds at
  the next setup_run and sends the 1-Up's state (Carry, version 2), and the server loads the 1-Up again for everyone with it. This
  game answered only for a Spot Battle: among CE players the joiner waited for the 1-Up's end, and after a Rust port player's carry
  this game started the 1-Up at round 1 while that player's went on from the carried round.
- PORTED: online/ OneUpCarry + encode_one_up_carry / decode_one_up_carry; missions/src/skate2_challenge.cpp kOneUpJoinSource (the Rust
  ONE_UP_JOIN_SOURCE verbatim, pc_one_up_capture, pc_one_up_table, wrappers of setup_run / nis_overview / setup_round) through
  sm::one_up_online_graph; tools/deck_viewer/online_one_up_carry.hpp (script table <-> carry); online_challenge::Host (one_up_join_,
  Online.OneUpHold / OneUpCarry natives, the restore at begin). The session's joining / carry path was the Spot Battle's already.
- NEW CHECKS: ctest online_net (the Rust port's three carry tests and one carry's bytes), ctest online_one_up_join
  (skate3_challenge_lab <db.big> 1up_univ_01 --one-up-join: three players, the fifth run's setup_run hands the state over and holds,
  the state through the codec for a table of four, the 1-Up loaded again stands as carried and plays to its end with the joiner).
- RUN: build clean; ctest -E world_query_candidate 247/247. Headless join: ONE_UP_JOIN OK (held in setup_run after 4 runs, 103 bytes,
  the 1-Up loaded again: nis_overview -> setup_challenge -> setup_round -> setup_run, letters 0 1 1 1, the round 2 3 4 1, leader 1 on
  5000, finishes, the joiner takes 2 of 7 runs). Real round with TWO hidden games and skate3_online_probe (new --load) as the joining
  member on a local 0.3.7 server (notes folder ce-online-sync-tools/onejoin.ps1): the server "a player waits to join challenge ...",
  "loading, the challenge before it with 1 more, 3 in all"; a game "the 1-Up holds at start 1 for a player joining it (64 bytes)";
  both "the 1-Up goes on from start 1, 3 players in it, 3 in the round, 1 joined", then in step tick for tick; SHUTDOWN clean.
- NOT RUN: a third real game as the joiner (the joiner's side ran only headless; the user's limit is two hidden games), a Rust port
  game as a player or the joiner, the public server.
- TRAP: every online 1-Up graph has the join wrappers now, so whatever runs sm::one_up_online_graph must provide Online.OneUpHold /
  OneUpCarry / HasCarry / TakeCarry (and RoundLock).
- STILL MISSING vs 0.3.7: a host's End Challenge of a Spot Battle that is not under Infinite Rounds.
- State: committed on `online-sync` (f185f769) and MERGED into CE main on the user's word ("Merge both", 2026-12-07, after CE
  main 308f7fde was merged into the branch). Not pushed.

MOVABLE HUD (2026-12-07, branch `new-mods` from CE main 61d90636, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods, the CE New Mods
  session; user: "movable ui elements / you should have a everthing that shows up when a normal gameplay so score could display trick
  anylyser basically anything thats on screen when in normal gameplay in any gamemode / ask me with photos"). Details:
  research/modding/MOVABLE_HUD.md, docs/MODDING.md "Movable HUD".
- New built-in mod `movable-hud` (config `movable_hud`, on; Retail = no change): Layout (Retail, Minimal, Streamer, Custom 1-3), Edit
  Layout (holds the game; LB / RB pick, stick / D-pad / mouse move, LT / RT size, Y reset, X snap, A save, B cancel), Snap to Edges,
  Reset Layout. 15 elements, picked by the user from a photo board (trick display as one block; not the crests, photo viewfinder or Spot
  Battle banner; objective card, distance meter, now playing "isnt in comumity edition").
- assets/hud_layout.hpp/.cpp (elements, layout, place_hud_vertices: an element's drawn vertices moved in UI space); AptPlayer::render
  maps HUD movies by path (AptPlayer::hud_layout off for the demo recording marker); pause_menu_host.hpp: FPS counter, save icon,
  controller cam, the editor overlay; main.cpp: hold, pad, menu, mouse / keys for the editor.
- Checks: ctest mods_builtin (Movable HUD block), ctest -E world_query_candidate 246/246; hidden-run screenshots of the editor and a
  moved layout; a video (SKATE3_CAPTURE_VIDEO hidden runs: research/modding/MOVABLE_HUD.md "Video"), which found the editor's tiny
  trick-display box (fixed: 880fc683, measured elements keep their retail box).
- State: committed on `new-mods` (d861eab5, 880fc683) and merged into CE main on the user's "Merge it now" (not pushed). New Mods test
  folder (.TESTING BUILDS\Skate 3 Community Edition - New Mods) has it.

DEERMAN BALACLAVA: A PROP, NO MORE CRASH (2026-12-07, branch `deer-mask` from CE main 61d90636, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater;
  user: "deer man of the dark woods hair crashes/softlocks the game i suspect its cause its actually a mask so move it to props and fix
  its crashing"). Details: research/CREATE_A_SKATER.md "the Deerman's balaclava".
- Cause: the balaclava (the Deerman's marquee "Hair") has no TEXCOORD_1, which the Hair read demands: the skater build failed.
- foreign_cosmetics.cpp: a marquee Hair *balac* / *mask* -> Equipment (Props) with MarqueeHead; cas_live_skater.hpp: foreign parts read
  without the hair UV2 demand, the mask rebinds rigidly on the Head joint and fits from Skate 3's head; create_skater: Part::head_mask ->
  no hair while worn.
- Checks: foreign_cosmetics_tests (the balaclava is a prop; all 35 marquee haircuts have UV2), ctest -E world_query_candidate 246/246; hidden runs in a throwaway
  folder: the mask on the skater as on the Deerman, an old Hair-line record builds; Edit Skater's Props list: picked with A, worn, no hang.
- Its Props picture: rendered into assets/art/marquee_cas_icons (it had none: the grid showed its texture); named "Deerman Balaclava".
- State: committed on `deer-mask` and merged into CE main on the user's "Commit to main" (not pushed).

GESTURES DURING THE 3-2-1 (2026-12-07, branch `gesture-waiting` from CE main d5e56b37, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater;
  user: "cannot gesture while waiting to start online and PP", "i mean when its doing the 3 2 1"). Details: research/PARTY_PLAY.md
  "Gestures while held".
- main.cpp control_tick: the Party Play / online hold keeps the D-pad (TU3's ForceBrake lets a gesture start in play); not in a
  cutscene or while the pause menu / end options take the D-pad.
- Checks: hidden runs (virtual DS4, D-pad Up pulses): Party Play 3-2-1 + ready screen, solo online round start (local 0.3.7 server);
  ctest -E world_query_candidate 246/246.
- State: committed on `gesture-waiting` and merged into CE main on the user's "Commit to main" (not pushed).

ONLINE 1-UP: A LAGGING PLAYER NO LONGER HOLDS YOUR TURN; PARTY PLAY'S 3-2-1 AFTER A RESET (2026-12-07, branch `online-sync` from CE main
  5ecc19c3, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "when playing online, other peoples games lagging make its so you
  just cant start your round, it will freeze and then either lose you time or just not start. seems to only be 1 up round selection only",
  then a tester's two: the 3-2-1 shows GO! at once after restarting a Spot Battle or 1-Up in Party Play; a Spot Battle's final two seconds
  feel short). Details: research/ONLINE.md "The 1-Up's turn player", research/PARTY_PLAY.md section 27.
- CAUSE (1-Up): this port's 1-Up still paced as the Skate 2 Rust port did up to 0.3.4: the 1up graph never passes AI.RepositionAI's
  setCamera, so no turn player was ever named and EVERY player paced every tick. A lagging player held everyone's round, and what the
  turn player's game had sent while pinned ran off against its countdown / run timer. The Rust port fixed that in 0.3.5 and this port
  never took it (so a 1-Up with a Rust port player could not stay in step either).
- PORTED (the Rust port's rules, 1-Up on TU3's graph only: online_challenge::Host::own_turn_rules): HUD2.LeaderboardSetTurn names the
  turn player; that call, HUD2.StartCountdown and HUD2.StartTimer start the turn player's facts afresh (a new stint, what it sent ahead
  dropped); every AI.RepositionAI of a 1-Up counts; the Rust port's end_run correction (a failed run's "out for this round" message
  and two of its three seconds left out: sm::one_up_online_graph, which replaces one_up_round_lock_graph); the run timer HUD shows
  the round's time less this game's lead (Host::display_lead). ChallengeGame::hud_turn_named / hud_clock_started are the new hooks
  (missions/). online_play.hpp: a GameChange to the same challenge keeps the Round Lock (as the server and the Rust client).
- PARTY PLAY (HOST): Better Party Play's round reset expired the 3-2-1's timer even with "3-2-1 Countdown" on, so GO! came at once
  after every reset. tweaks::fast_forward_keep keeps the countdown's timer when the 3-2-1 is kept.
- FINAL TWO SECONDS: measured, not changed. The user's four retail Own the Spot clips: timer gone -> fade 2.00 / 2.03 / 2.07 / 2.03 s,
  the fade 29 frames, lines after the timer still score. Here the same graph gives 121 updates: 2.02 s at 60 Hz, 1.97 s with Online
  Speed on (61.5 Hz; retail with another player in the session ran 62 Hz = 1.94 s). Online in a 1-Up it WAS shorter than that, by as
  much as the round ran behind (above); in a Spot Battle the HUD timer now accounts for any such lead.
- NEW TEST AIDS: SKATE3_TEST_LAG=<frame ms>[:<every s>:<hitch ms>] (a lagging game), SKATE3_ONLINE_1UP_OLD_PACING=1 (the 1-Up as before,
  both games), skate3_challenge_lab ... --one-up-online; ctest online_one_up_turn and party_play_tweaks (party_play_tweaks_tests was
  built by hand before; it is in missions/CMakeLists.txt now).
- RUN: build clean; ctest -E world_query_candidate 246/246 (new: online_one_up_turn, party_play_tweaks). Two hidden games on a local
  0.3.7 skate2-server (notes folder ce-online-sync-tools\oneup.ps1 / oneup_report.py), 1up_univ_02: no lag = one player paces a
  run, "facts start afresh, 0 sent ahead" at each countdown and run, runs 1171 frames, the two games' state lines the same tick for
  tick. The other game hitching 1.5 s every 4 s: OLD pacing = this game's facts up to 104 ticks (1.7 s) ahead of the round in each
  run; NEW = runs 1172 / 1171 frames, nothing ahead. A Spot Battle under the same lag was fine before and after. Party Play hidden
  (--party-flag countdown=1, L1 + D-pad Up every 900 frames): each reset's countdown 188 frames, "playing again after 192 updates"
  (the headless test: 1 update without the fix's keep). Every game SHUTDOWN clean, 0 validation messages.
- NOT RUN: a Rust port game as the other player (no tick-for-tick run against it since 2026-11-15), three players in a real round,
  the public server, the fixes by hand on a pad.
- NOT DONE: "round select seems to be broken if you have come from a different session" is not pinned down (asked the user). The
  likeliest cause is 0.3.7's 1-Up join in play, which this game does not take part in (ONLINE.md "Still missing against a 0.3.7 game").
  A host's End Challenge of a Spot Battle without Infinite Rounds (0.3.7) is not taken either.
- Every CE player needs this build to play a 1-Up together (old and new pace different players).
- State: committed on `online-sync` (a35ce381) and MERGED into CE main on the user's word ("Merge it", 2026-12-07; CE main 9d478d3f
  with render-end merged into the branch first, built and tested there); not pushed. The test folder `.TESTING BUILDS\Skate 3
  Community Edition - Online Sync` is still build 593772 (without the join freeze fix and without this).

RENDER VIDEO NO LONGER ENDS STUCK (2026-12-06 evening, branch `render-end` from CE main c6727c75, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-demo-playback; user: "there still a bug where it get stuck at the end of rendering", a solo Party
  Play Naval Assault demo from build-dist\My version, build 693381). Details: research/DEMO_FILES.md "Render Video stuck at the end".
- Cause (reproduced with the user's own exe copied into a scratch playtest layout, Replay Editor -> Load Demo -> Render Video by the
  test hooks, the editor's pad by rpad=): the copy renders it all and exits 0; the game then shows "Video saved ... A Continue" over
  the Render Video settings, which were to close as the render started (one B on their page only went back a page). With them up the
  editor gets no pad: A did nothing, only B got out.
- Fix: PauseFrontEnd::pop_overlay; close_render_settings pops the settings overlay. With the fixed exe A closes the message and the
  editor is as it was. Also: leaving the editor with its HUD row On no longer leaves the replay's last trick on the live trick display.
- Checked: build clean, ctest 244/244.
- LOAD DEMO OF ANOTHER SKATER (user: "Do this task here", the broken skater seen in that repro: pink shards). Not Party Play: a
  recorded frame keeps the skater's joint matrices in the recording game's joint table and the editor put them on this game's skater
  by index. Now by name (DebugViewer::set_character_joint_poses_named; the case aside, NECK / Neck; a joint the recording lacks rides
  on an ancestor, a root helper such as LeftUpLegHlp on LeftUpLeg, else the hips). New demos carry their table (`set skater_joints`);
  older ones get it from the demo's skater built from the header's profile (as a playback builds it). Checked by pictures: the user's
  demo in a default-skater game (end, middle, start of the clip clean), a new default-skater demo on the user's skater (clean); ctest
  244/244. research/DEMO_FILES.md "Load Demo drew another skater as pink shards".
- Test folder `.TESTING BUILDS\Skate 3 Community Edition - Demo Playback` recreated (the folder was removed ~19:30) = build 301660
  (both fixes). State: merged into CE main on the user's "do it now" (2026-12-07, after CE main 5ecc19c3 was merged into the branch). Not pushed.

EDIT SKATER: A ON THE CIGARETTE'S SMOKE ROW CONFIRMS (2026-12-06, branch `smoke-a-confirm` from CE main 16f278b2, CE main session in
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "clicking on cigereete to change the style doesnt allow you to confirm it, so
  it just softlocked you in that menu, make it so pressing a confirms it, and doesnt change the option").
- assets/src/create_skater.cpp CreateSkaterScreen::select: the Smoke row (option 125) no longer switches on A; A falls through to the
  m_wear_styles accept (the Props list, as a multi-select slot, or Slappys), as A on Style does. Left / right still switch Smoke
  (step_value case 125). research/CREATE_A_SKATER.md says so.
- RUN: build + ctest 244/244 in the worktree. NOT run: the row clicked through in a hidden Edit Skater session (A on 125 now reaches the
  same accept as A on Style: kOptions[125].sub is -1, nothing between returns).
- State: committed on `smoke-a-confirm`.

ONLINE PROTOCOL 19 (THE SKATE 2 RUST PORT'S 0.3.7): THE 0.3.7 BUILD COULD NOT SIGN IN (2026-12-06, branch `protocol-19` from CE main
  f2724548, CE main session in worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; the user's 0.3.7 playtest build 693381: "Your game
  doesn't match the server's version").
- Wispp's v0.3.7 (tag, workspace version 0.3.7) raised skate2-net PROTOCOL_VERSION 17 -> 19 and changed the wire: LobbyInfo carries its
  members' nicknames (varint count <= players, strings <= MAX_NAME), ServerMessage 32 LobbyCode { u32 } to the host after GameJoined /
  HostChanged, ClientMessage 26 EnterChallenge and 27 JoinByCode { u32 }, play_now REFUSED 5 / TOO_MANY_TRIES 6 / BUSY 7 (Join By
  Code), leave KICKED_FOR_ITEMS 12. Our client sent 17, so the server refused it (refuse VERSION); the build secret was already right
  (our 0.3.7 build id baa9205a = the 0.3.7 server's).
- Ported: transport.hpp PROTOCOL_VERSION 19; protocol.hpp / .cpp (LobbyInfo::names, Kind::LobbyCode + lobby_code, client_message::
  enter_challenge / join_by_code, lobby_code::valid, the new codes); online_play.hpp keeps the lobby code (lobby_code_, logged) and
  names the items kick. online_net_tests protocol_19 (names decoded, more names than players refused, LobbyCode, 26 / 27 bytes).
- NOT ported (0.3.7 features with no UI here yet): showing the lobby code, Join By Code, the pause menu's Enter Challenge, the browser's
  Players popup (names are decoded), a 1-Up's carry for a player joining it in play (0.3.7 sends ChallengeJoining for a 1-Up too; this
  game answers only a Spot Battle's, so a joiner waits for the 1-Up's end unless a Rust participant carries it), the host's End
  Challenge of any challenge type (the server sends ChallengeEnded then GameReset(LobbySkate); this game takes both as before).
- RUN: ctest 244/244 in the worktree. A local 0.3.7 server built from the tag with the release key (%TEMP%\s2srv037, never the live
  server; the worktree build pointed at skate 3 cpp\private\online with -DSKATE3_ONLINE_KEY_DIR, no key copied): Test A and Test B
  (hidden, scratch profiles) signed in, "custom items: this server carries them", A made the free skate and was told lobby code
  491145, B listed 1 game, joined it in slot 1 and took A's look; the server's log matches. Not tried: the live server, a Rust 0.3.7
  game as a peer.
- State: committed on `protocol-19`, not merged.

CIGARETTE SMOKE: HALF SIZE, A SMOKE ROW IN EDIT SKATER (2026-12-06, branch `smoke-option` from CE main c6727c75, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "the smoke is too much need to be half as big also can we make it so the smoke
  being on a option in edit skater"). Details: research/CREATE_A_SKATER.md "the cigarette's smoke".
- main.cpp cigarette_smoke: the card 10 x 25 cm (was 20 x 50), drawn only while the skater's record says Smoke On.
- create_skater: Record::smoke (record.txt `smoke 0` when off; skater setups' host text keeps it), Edit Clothing option 125 "Smoke"
  for the Props cigarette (cac::is_smoking_prop).
- Checks: ctest -E world_query_candidate 244/244 (cas_dlc_tests: a setup's Smoke Off); hidden runs: card with the default, none with
  smoke 0. Not run: the Edit Clothing row in a hidden Edit Skater session.
- State: committed on `smoke-option` and merged into CE main on the user's "merge into main" (not pushed).

GRIPTAPE COLOUR AND GRAPHIC IN EDIT SKATER (2026-12-07, branch `claude/griptape-picker-577354` from c6727c75, worktree
  .claude/worktrees/griptape-picker-577354, merged into main 2026-12-07 on the user's word; user: "a colour picker exclusively for the griptape and also a graphics picker",
  then "i just want the same stuff from the clothing graphics dropper including drop in pngs").
- Merchandise > Skateboards > Griptape: colour presets (the first is the deck's own grip), Hue / Saturation / Brightness, Colour Code, Add
  Graphic (the clothes' Brand / Team / Custom Logos lists, then Graphic Adjust), Remove Graphic. How it works: research/CREATE_A_SKATER.md
  "Griptape colour and graphic". New files: assets griptape.hpp / griptape.cpp / tests/griptape_tests.cpp.
- Custom Logos is now asked for each time Graphic Categories opens (it was only read when Edit Skater opened); this holds for clothes too.
- Checked: ctest 245 / 245 (Release, without world_query_candidate). Hidden game pictures: colour, a brand and a team logo, a dropped PNG,
  move / size / turn / reset, remove, Skate 3 / 2 / 1 / marquee decks, a blue deck's underside unchanged, saved and shown in University after a
  restart. A deck map is painted in 1.5 ms.
- Blue and purple grips drew teal / plum: map.frag's neutral-tape blue limit (matte_grip) read the stock board's texture (m.x), not the deck map
  drawn. It now reads the bank's diffuse map (`tape`). Checked with facial hair merged in: ctest 245 / 245 and pictures; after them only the
  limit's margin went from 0.02 to 0.06, to keep the stock grip's grey.
- Not checked: online with two games, a pack deck (PBR or not), a real controller, skater setups, replays.

EYEBROW COLOUR PICKER AND 24 MORE FACIAL HAIR STYLES (2026-12-07, branch `facial-hair` from CE main c6727c75, merged into main 2026-12-07 on the user's word; user:
  "make it so eyebrows have there own colour picker for and make more extensive facial hair types port the ones from skate 1 and 2 and
  also add goatees"). How it works: research/CREATE_A_SKATER.md "Eyebrow colour and more facial hair".
- Brow menu: hair presets + Colour sliders for the brows alone (colour slot 22; nothing picked = retail). Facial Hair row: after the
  game's eight, 7 new goatees, a chin strap, two chops, Skate 2's seven and Skate 1's seven (slot 23 holds the style id).
- Code: assets/face_hair.hpp/.cpp (new), create_skater.cpp "==== face hair ====", cas_part_material.cpp (the face program's i_decal), cas_live_skater.hpp.
- Limits: the Skate 3 body only; styles for men; beards follow the hair colour.
- Checked: skate3_foreign_cosmetics_tests in sheet mode (build/game Release, both old games from their ISOs): all 24 styles on a light
  and a dark man, a brow colour on men and women, looked at as pictures.
- In the game (hidden Edit Skater runs, build/game Release): brow colours on a dark man, a light and a dark woman; Anchor Goatee and Skate 1
  Soul Patch on a dark man; the brows and the beard are back after save + restart; the Brow menu's nine rows fit.
- ctest -E world_query_candidate 243/243 (build/game Release; the face hair case in online_net_tests had raw line breaks, fixed).
- Not checked: online with two games (no online release key on this PC).
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Eyebrows`, build 120701 (this tree; no launcher.exe; config and save copied from the user's).

ONLINE RELEASE 0.3.7 ON ITEM-STREAMING (2026-12-06, branch `item-streaming`, CE main session; user: "in item-streaming make the
  version number 3.7 too").
- online/CMakeLists.txt `_online_release_default` 0.3.6 -> 0.3.7 (release.hpp's note and research/ONLINE.md with it): this branch's
  build secret is the 0.3.7 release's, so it joins only a 0.3.7 Rust port server (the release with the item extension) and a 0.3.6
  server turns it away. An existing build folder whose cached SKATE3_ONLINE_RELEASE_VERSION was the old default (0.3.6) follows to
  0.3.7 by itself. Main stays 0.3.6 until this branch is merged.
- Unchanged: PROTOCOL_VERSION 17 (transport.hpp) and SKATE3_ONLINE_GAME_VERSION; if Wispp's 0.3.7 raises the protocol number, raise
  it here too. The "0.3.6" notes on the extended-rounds code say when that came and stay.

ITEM-STREAMING BROUGHT UP TO CE MAIN, READY TO MERGE CLEANLY (2026-12-06, branch `item-streaming`, CE main session in worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "remerge main item-streaming into its branch after youve done cosmetic-kit so that
  its a clean merge for item streaming into main if we do it").
- item-streaming fast-forwarded to CE main eed34c71 (which holds the 2026-12-05 merge 5f1a3f6c AND its revert 68ec13a2), then this
  commit reverts 68ec13a2: the branch is today's main plus custom items between online players (online/ce_items, online_items.hpp,
  the custom_cosmetics / cas_live_skater / client / online_play / main.cpp parts, MODDING.md rows, research/ONLINE.md "Custom items
  between players" after the online-sync sections). Only HANDOFF.md (main's kept) and ONLINE.md (both sections kept) conflicted.
- To put it in main: `git merge item-streaming` from main (a fast-forward while main has not moved; otherwise an ordinary merge).
  Do not revert 68ec13a2 on main as well: this branch already carries that.
- Still held: merge only on the user's word once the server change is live on Wispp's server; a blanket "merge all" leaves it out.
- RUN: build + ctest on this tree (see the commit's checks in the CE main session's notes); NOT re-run: the online item tests
  against a local server with the Rust extension (items_e2e.ps1), so a live check with two games is still owed before the merge.

COSMETIC KIT: A BLENDER ADD-ON TO MAKE CUSTOM COSMETICS (2026-12-06, branch `cosmetic-kit` from CE main db077d37, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-custom-cosmetics; user: "build a system for these, so anyone can make em ... spawn the female male
  models from the plugin so they just need the plugin ... have a export button in there to make the model and cosmetic"; told that the
  skaters are EA's: "just have it in the blender plugin"). docs/COSMETIC_KIT.md.
- tools/blender/skate3_cosmetic_tools (add-on, Blender 4.2+): Spawn Female / Male (data/skaters.blend inside the zip: TU3's default
  skaters, 103 bones, 7 parts each), Make Item (category -> the game model it stands on, For female / male / both, modelled on,
  weights automatic / my own with added bones folded to the game bone above, physics cloth / rope, over clothes, piercing place),
  Export Pack (.sce: per gender glb, the other fitted by surface offset, textures from the Principled BSDF, Workbench pictures).
- Game: --default-skater-profile male|female OUT.txt (SavedRecipeFallbackFemale.bin beside the male one). tools/blender/
  build_cosmetic_kit.ps1 packages it (the skaters from the user's game files into the zip; data/ is ignored, never committed).
- Checked: tests_headless.py (both skaters, 4 items, 6 entries, an added bone folded to Head, a loose bone refused); the game's tool
  reads the pack (6 items in Edit Skater: WristItem, Hat, Piercings, Equipment); the game drew each item on its skater (hidden
  --cosmetic-preview, the Custom Cosmetics test folder's exe): the wristband on the left wrist; the zip installs and spawns in a
  scratch Blender profile. Deliverables: Custom textures\cosmetic kit\skate3_cosmetic_tools.zip and female_skater.blend.
- State: committed on `cosmetic-kit` a8456154; merged into CE main 2026-12-06 by the CE main session (user: "cosmetic-kit needs to be
  in"), not pushed.

HUD COLOURS: ONLINE / REPLAY / HALL OF MEAT ART + HEX CODES (2026-12-06, branch `ui-recolor` from CE main b9195e02, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "some ui elements missing from recolor, mostly the online shi, replay editor ...
  also the hall of meat screen ... allow the user to pick the hex code if they click it instead of picking presets").
  Details: research/BUGFIX_NOV30.md "HUD Colours: the online / Party Play / Hall of Meat HUD and the replay editor; hex codes".
- apt_renderer.cpp `PaletteLayer::theme` / `kThemeMovies`: the party / online HUD movies, the bail score and the replay editor swap their
  blue artwork to the glow swatch (blue-only, no `always`); text keeps the text rule; tintBox / mEffects / host pictures untouched.
- builtin_mods.cpp HudColours: A on a colour row types a hex code (storage text/glow 0 + text_hex/glow_hex); pause_submenus.cpp lets a
  typed row with `change` step left / right.
- Checks: skate3_hud_colour_check PASS, ctest -E world_query_candidate 244/244 (mods_builtin has the hex entry);
  hidden runs with White text / Red glow: replay editor chips / bar / playhead, Party Play Fun Track leaderboard + Score box, free skate
  Hall of Meat card all red. Before/after sheet: local/ui-recolor-shots/hud-colours-before-after.png (worktree, ignored).
  Bug-fix test folder refreshed with this build (make_test_folder.py --skip-game-build, build 156370)
- State: committed on `ui-recolor` and merged into CE main on the user's "Commit to main" (not pushed).

THE ONLINE JOIN FREEZE: ANOTHER PLAYER'S SKATER NO LONGER RE-UPLOADS THE MAP (2026-12-06, branch `online-sync` from CE main 88b77770,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "when joining a game or someone else join while your playing the game
  essentially freezes for a sec"). Details: research/ONLINE.md "The join freeze"; research/PERFORMANCE.md 11.
- Cause (MEASURED): the swap of a finished skater (DebugViewer::replace_extra_actors -> rebuild_live_upload) rebuilt and uploaded the
  whole scene on the game thread: University 531 / 547 ms a swap (2.7 M map vertices, 4292 textures, cull data).
- Fix (HOST): the skater model's part alone is replaced in place: render::build_visual_model (the model's lists / materials, shared
  append_skater), VulkanRenderer::update_visual_model (the lists into room kept after the uploaded index lists, the materials over
  the old ones, textures kept by serial so only the new skater's are uploaded, the still vertices only when a frame draws without
  the stream), DebugViewer keep_live_room / live_upload_base / live_texture_serials (only options.live_actor_looks = online play).
  The whole upload stays as the fallback (a model that does not fit) and for every other scene (Edit Skater, Free Play, Party
  Play); SKATE3_LIVE_UPLOAD=full forces it. Diagnostics: LIVE_UPLOAD log lines, --frame-timing (FRAME_SLOW).
- Also fixed: replace_extra_actors did not wait for the render thread's draw in flight (replace_character does).
- A trap (research/ONLINE.md): the board's and the character's textures must be named by their pixels, not their position
  (attach_material_maps appends; the load's list is not a rebuild's). Naming them by position lost the GPU four frames later.
- RUN (two hidden games, local skate2-server, the joiner as a pro; notes folder duo.ps1 / joinseq.ps1): the swap 463 / 450 ms ->
  35 / 42 ms (the frame 477 / 464 -> 46 / 53 ms), two joins in a row, both skaters drawn as the old route draws them, every game
  SHUTDOWN clean with 0 validation messages; ctest 244/244 (rendering_tests test_visual_model_update is new).
- Left: the swap still rebuilds the whole model on the game thread (~20 ms in University: the living world's actors) and uploads
  the new skater's ~50 textures in that frame (~10 ms). Also run with every built-in mod on (38 / 44 ms, clean). Not run: three
  games at once, the real server, the user's own PC and settings.
- State: MERGED into CE main on the user's word (2026-12-06: "Merge it"; online-sync 4517b248 + this line), not pushed. The test
  folder .TESTING BUILDS\Skate 3 Community Edition - Online Sync is still the older build 593772 (it does not have this fix).

ONLINE REVERT MAPS ARE COMMUNITY EDITION ONLY (2026-12-06, branch `online-revert-maps` on top of `demo-playback`, same worktree;
  user: Wispp keeps Library Exit and the maps like it manual maps in the Skate 2 port, "force it to be revert map and mark it as a
  different map code or whatever so the skate 2 client cant see and so only skate 3 to skate 3 can see it"). Details:
  research/ONLINE.md "Revert maps stay Community Edition only".
- A Spot Battle whose Skate 3 record turns manuals off (a "revert map": the trick banks at its landing even into a manual) is no
  longer swapped for the game shared with the Skate 2 port (retail key, Skate 2's script, manuals always on). It stays this port's
  own game: key "skate3-native/<name>" (the Skate 2 port does not list it), TU3's graph with the record's rule. 15 spots (ots_dwtn
  01-04, 06; ots_indu 01-05; ots_univ 01-05); shared games 58 -> 43; Session Spots / DLC spots / S.K.A.T.E. / Hall of Meat stay shared.
- RUN (hidden, local skate2-server): online Library Exit runs TU3's graph, its demo has score_rules 0 0 (was 1 0 on Skate 2's
  script), turns end at the first landed trick, VERIFIED 7322; Megapark (Session Spot) still runs Skate 2's script (1 0); ctest
  244/244. Not tried: two Community Edition players meeting in a revert map; a Skate 2 client's list (it cannot know the key).
- Later the same day (user: "remerge from main as online and party play have the like black screen drops where after the 3 2 1 it
  gives about 2 seconds before finishing"): CE main b9195e02 merged (through demo-playback). Main has no change to a turn's end:
  the "blackscreen drop" (2.0 s after the turn's time, then a 0.5 s fade) is TU3's spot_battle script, already in Party Play (60
  frames of end_turn) and now in the revert maps online (TU3's graph). The shared Skate 3 spots on Skate 2's script run the Skate
  2 Rust port's own Skate 3 rule for it (script_fixes.rs SKATE3_SOURCE, in missions/src/skate2_challenge.cpp verbatim: the 2 s
  EndRunTimerID before end_turn, then FadeOut 0.5 s), as Wispp's 0.3.6 does; Skate 2's own San Vanelona places have none. The user
  then: "keep the blackscreen only for skate 3": nothing changed. Online demos now keep the black (demo-playback cf9d1e3b).
- Online rounds on TU3's graph had Hall of Meat's bail visuals on in every game: the first revert-map render showed a Hall of Meat
  score on a bail. Now only in a Hall of Meat, as Party Play (92a1f2f0); re-run: none shown, VERIFIED 7321.
- State: merged into CE main on the user's "merge it all into main" (2026-12-06: online-revert-maps 070d959f, after demo-playback
  6d5186bb). Not pushed. Test folder `.TESTING BUILDS\Skate 3 Community Edition - Demo Playback` = build 469734 (the same tree).

DEMOS KEEP WHAT THEY WERE RECORDED IN (PARTY PLAY / ONLINE, THE SPOT, REVERT MAP / SESSION SPOT) AND THEIR HUD; REPLAY EDITOR "HUD:
  ON / OFF" (2026-12-06, branch `demo-playback`, same worktree; user: "the demos need to keep track of if they are recorded in a
  PP/online and maps type like revert maps or session" (revert map = the comp players' word for a spot like Library Exit: the trick
  banks at its landing even into a manual), "make sure its got the ui ... where it shows the cumulative score", "add in the options
  menu to toggle UI on/off in replay playback"). Details: research/DEMO_FILES.md "What a run was in, and its HUD"; docs/DEMOS.md.
- Round events score_rules (the score feed's manuals / multiplier rules: a playback uses the file's) and spot (party / online /
  career, challenge, kind, title, revert); header `set recorded_in` / `set spot` at save; Load Demo's list: "... - Online: Library
  Exit (Spot Battle, revert map)", "- Party Play: Megapark (Session Spot)".
- The HUD a demo keeps: tools/deck_viewer/demo_hud.hpp (hud_* notes once a frame from the HUD movies, getters added in assets; the
  trick display as hud_trick records per tick). A played / rendered online demo shows its round's HUD from the file (Party Play
  re-runs its own); the Replay Editor's new menu row "HUD: On / Off" (default On) draws the HUD as it was at the tick on screen
  (a demo's notes or this run's own); a demo playing with it Off draws none.
- RUN (hidden, local skate2-server for online): online Session Spot Megapark VERIFIED 7322, its render shows "Score 1,252 / 424",
  the board, timer, "Round 3" and the 3-2-1; its editor (HUD On) "0 / 1,252" + board, (Off) none; the editor's trick display fed
  from the file ("Varial Kickflip"); Party Play Session Spot VERIFIED 7322; online Library Exit VERIFIED 7322; plain free skate
  VERIFIED 2521; the user's repaired run VERIFIED 3360; ctest 244/244 (+ a clip HUD-note pruning check in demo_file_tests).
- FOUND, not changed: online Spot Battles run on Skate 2's script, which keeps manuals connecting: online Library Exit is not a
  revert map in play (score_rules 1 0; Party Play's is 0 0). Its label still says revert map (the spot's own rule).
- Later the same day: CE main b9195e02 merged in (fd05a56f; HANDOFF both entries kept); the round's black (a turn end's
  "blackscreen drop", the loading fader) is in the tape too (hud_fade, cf9d1e3b): an online demo's render goes black at a turn's
  end as the run did. Merged build: ctest 244/244, the user's repaired run and the Party Play Session Spot demo verify.
- Test folder refreshed: build 494352 = 0301799a; gamedata\demos also has University-online-session-spot-megapark.s3demo (a
  local-server online Session Spot run with its HUD); its skate 3.exe -demo-verify: VERIFIED 7322 and the repaired run 3360. The
  user's own 13:59 online run there (build 379583, no HUD notes) VERIFIED 38463 on this build.
- State: merged into CE main on the user's "merge it all into main" (2026-12-06: demo-playback 6d5186bb, online-revert-maps 070d959f). Not pushed.

ONLINE RUNS PLAY BACK: A ROUND'S HOLD, TELEPORTS, LIMIT, SET AND PLAY AREA ARE IN THE DEMO; RENDER PROGRESS ENDS (2026-12-06, branch
  `demo-playback` from CE main db077d37, worktree ..\.CLAUDE WORKSPACES\skate3-ce-demo-playback; user: "playback of runs failed this
  clip is not cheated and yet failed anyway", "when rendering it gets stuck on the last 2-5 seconds", "the desync seems to happen
  wayyy more in party play/online"). Details: research/DEMO_FILES.md "Round events: online runs re-run".
- Cause: the user's clip was an F10 last run of an online Spot Battle (Skate 2's Funpark, Infinite Rounds). Render Video / Validate
  re-run a demo, and the round's hold of the skater (ForceBrake + neutral pad, 990..1260), its teleport's tick (asked inside a tick,
  noted a tick early) were not in the file: the re-run differed from tick 990 (the video: bails into fences). No sim change since
  the recording (the same build; the user's 10:28 free-skate clip verifies on this branch).
- Fix: round events in demo files (replay::demo::Note, "e <tick> <kind> <value>": hold, bail_limit, round_set, bounds, online),
  recorded per tick and applied at the same places in a playback; a teleport asked during a recorded tick is noted on the next
  tick. Online runs are no longer tainted "an online game". Party Play still is (other players / shapes / turns not in demos).
- Render: with online speed on a video frame is 2.05 ticks, the progress counted 2.0 (stopped at 97.6%): render_expected / 1.025.
- RUN (hidden, scratch profiles, the user's config / cosmetics copied, never their folder): the user's run with its three round
  events (test aid SKATE3_DEMO_TEST_NOTES, then a repaired copy): VERIFIED 3360/3360 (before: differs from 990). Local-server
  online recordings (one client, --online-start-alone, Infinite Rounds, a scripted pad, --demo-record): University ots_univ_01_ol
  VERIFIED 14522 ticks (before the "online" event: differed at 4003, a street bin an online game hides), San Vanelona
  f_1a_28_ots_svm05_funpark_ol VERIFIED 14522 ticks. Plain clip_long recording VERIFIED 2521. Render of the user's run: 1355 of
  1354 expected frames (before 1355 of 1388).
- PARTY PLAY (same day, user: "Do this task here"): a party's run re-runs the party, as a TAS run does. Header party_* set-up
  (+ Better Party Play's countdown / press_a, pinned with the new --party-flag KEY=0|1), demo_launch starts it; the party's frame
  events (party_start, party_ready, party_skip_nis, party_reset, party_restart_challenge, party_end_challenge, party_choice) are
  noted and a playback stops at each; the waiting players step after every tick (party_ghosts_step) instead of once a drawn
  frame (the multi-player desync); no file teleports while a party runs. Party Play is no longer tainted. RUN: 2-player Spot
  Battle 7321 and Infinite Rounds 14522 ticks, Hall of Meat 7322: no difference; a fresh Hall of Meat VERIFIED 7321/7321;
  main's exe on the same Spot Battle differs at 609; render of the Hall of Meat run shows the party (Go!, timer, leaderboard,
  turn hand-over); ctest 244/244. Not run: a waiting player knocked over, the end-screen / pause-row / LB+Up events.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Demo Playback`, build 379583 = 91b3f164 (config.ini from the bug fixes
  folder + skate1_data, the user's cosmetics packs copied in; gamedata\demos: the user's run repaired with its three round
  events and a 2-player Party Play Hall of Meat run; its `skate 3.exe -demo-verify` exits 0 on both, VERIFIED 3360 / 7321).
- State: merged into CE main on the user's "merge it all into main" (2026-12-06: demo-playback 6d5186bb, online-revert-maps 070d959f). Not pushed.

ONLINE: OTHER PLAYERS MOVE ON THIS GAME'S FRAME CLOCK, THE FRAMES CARRY THE TICK'S CAMERA (2026-12-05, branch `online-sync` from CE main
  7b3e6254, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-sync; user: "fix online audio client to client and the player character still
  looks unsmooth"). Details: research/ONLINE.md "Other players' motion: one clock, the tick's camera".
- Motion, three faults, none visible at the 30 fps of hidden runs: (1) the playout read steady_clock inside Session::update(), after the
  frame's ticks, while this game's skater and camera are drawn on the frame clock: Session::frame_time(frame_seconds) + playout_ticks();
  (2) the frames carried the DRAWN camera (alpha) labelled as the tick's: now camera_current; (3) the spectate camera was the frame
  before's: set again where the watched skater is posed. A/B switches: SKATE3_ONLINE_WALL_CLOCK / _DRAWN_CAMERA / _LATE_CAMERA = 1.
- RUN (two hidden clients, local skate2-server, watcher uncapped at 144 / 300 fps, SKATE3_ONLINE_FRAME_LOG=1 with the new ONLINE_SENT /
  ONLINE_DRAW lines): a frame's step of the moment shown against the frame's length: 144 fps RMS 1.85 ms (26.7% of a frame) -> 0.019 ms;
  300 fps 1.06 ms (31.9%) -> 0.010 ms. Spectating (test aid SKATE3_ONLINE_TEST_SPECTATE=1): camera-to-skater distance change a frame RMS
  19.3 mm, flipping direction in 69.7% of frames -> 3.95 mm, 1.1% (the rider's own game: 4.0 mm). ctest -E world_query_candidate 244/244.
- Build note: a worktree needs -DSKATE3_ONLINE_KEY_DIR=<skate 3 cpp>/private/online at configure (as the clone's cache has), or a local
  release server refuses it ("does not match the server's version").
- Sound (research/ONLINE.md "Other players' sound: the rest of Contacts, Class_rolling, Class_Seams"): the heard skater ran 4 of
  Contacts' 10 routines and had no Class_rolling / Class_Seams, and this game's record left their fields empty. Now the record carries
  the feet (toe in the deck box, toe velocity), the hands, the deck's knock and the bail impacts (3-tick maximum), and the heard skater
  runs update_body / _hands / _deck / _foot_taps / _foot_scuffs, a second AemsRollingAudio (obj(1,0,1)) and a second AemsSeamsAudio
  (obj(1,4,1)). update_hands read the local Contacts object (fixed).
- RUN (rider + spectating watcher, both to WAV from a copy of the user's sound save): the watcher against the rider's own capture,
  median -5.2 dB (from -21.8 to +6.0 a second, 7 of 28 s within 3 dB) -> -0.5 dB (-4.3 to +3.3, 31 of 35 s); foot catches 0 -> 39 of 39,
  scrapes 0 -> 102 of 111, hand grabs 8 of 8, deck knocks 7 of 7, bail impacts 9 of 11. Nobody has listened yet.
- Left: the distance mix of a skater not being watched is TU3's (thin past 5 m, gone near 10 m); one other skater heard at a time; the
  foot-drag loop, rattle / squeaks / skid, Treatments are the local skater's; a real Skate 2 game as the listener not run.
- Flips (2026-12-06, user after trying it with another player: "im not sending flip trick sounds either, and his flip trick sounds sound
  like almost compressed"; research/ONLINE.md "Flip sounds between players"): the watched skater's whoosh restarted on every landing
  bounce (7 starts for 4 kickflips), its spin was guessed from the deck's axes, and it ran on a private mixer about 7 dB too loud; a
  Skate 2 game got no trick number and no spin from us; unwatched, nobody's flips played. Now the record carries the deck's spin and the
  trick's Skate 2 scorable number (online/skate2_scorables.hpp), its floats are blended between samples (Session::sample), and the
  heard skater's Tricks reads them on the game's MixMap (obj(1,5,1)), one whoosh a trick, watched or not (HOST;
  SKATE3_REMOTE_RETAIL_FLIPS=1 = retail). RUN: watching, flip seconds +6.7 dB -> -0.4 dB against the rider's own, 9 whooshes for 10
  flips; beside the rider unwatched, 9 of 10 flips heard (none before), -1.2 dB. BOTH players need this build.
- Skate 2 players, dark catches (2026-12-06, user after playing with a Skate 2 client; research/ONLINE.md "Hearing a Skate 2 player,
  dark catches, Skate 3-only tricks"): a Skate 2 game's record spikes its skater's COM velocity to 18..108 m/s (standing still too),
  which this port answered with bursts of wind: HOST guard, the heard skater's body speed rises at most 36 m/s2 (watching the real
  Rust game: 33 wind starts up to 342 km/h -> 12, up to 17). The record now carries Skate 3-only tricks as 269 + TU3's id (dark
  catches and flick-outs went as "no trick"), the pop's strength (jump_fraction), the air time, the foot landing bucket and the feet's
  velocities, and this port's own "board is dark" flag in a spare flag bit; the heard skater's Contacts takes the dark flag, the trick
  name and the launch strength. RUN: this port to this port, the watcher plays the rider's 8 dark catches, 16 inverted catches and 8
  flick-out scrapes; the real Skate 2 game accepts the record (22 dark catches beside it, no error). A change for the Skate
  2 port (read the bit for a remote skater, set it from its own Skate 3 physics; 0 -> 30 inverted foot catches, 0 -> 15 flick-out
  scrapes beside this port) was written, tested and then REMOVED the same day on the user's word ("get rid of the code you wrote
  for wispp repo we dont need that do we"): no branch, no build, nothing sent to Wispp. A Skate 2 game plays no dark cue for
  another player; this port plays them for a Skate 2 player from its tricks (below).
- Footplants (2026-12-06, research/SOUND_PROGRESS.md "footplant sounds", TU3 read): a boneless / no comply has no foot step and no
  jump cloth in TU3 either (NOT CHANGED). The aerial footplant was wrong and is fixed: its step played as the largest landing (the
  landing window was held open by the plant), the jump cloth of the plant's end (sk8_foley 67 / 69 / 71, then 68 / 70 / 72 at the
  apex) and of the hippy jump was missing, both feet take the plant's surface, the shoe's "initiate jump" no longer sticks. The
  heard skater gets the same from its record (`hippy_jump_strength` is now sent).
- Against a Skate 2 player (2026-12-06, user: "skate 2 - skate 2 has the dark catch sound works so clearly our client is missing
  something"; research/ONLINE.md "A Skate 2 player's skater against this port's"): two real Skate 2 games measured beside each
  other. A 0.3.6 game plays, for another Skate 2 player's dark catch, the pop, a board hit at the pop, the wheel landing and
  foot scrapes; no foot catch and no dark cue (those would need a change in the Skate 2 port). For this port's rider it missed the wheel
  landing half the time and the board hit always. FIXED in the sender: the wheels' landing as the audio conditioner publishes it
  (a latch, strength over aud_contacts 3D399FE04952B425), the board-airborne rule (TU3 Air 438), the body impacts' four-frame
  maximum: landings 7 of 15 -> 9 of 9. OPEN: the board hit at a standing pop, because this port's physics reports no deck contact
  there (`SKATE3_DECK_TRACE=1`; it does on a rolling ollie); the local game misses that hit too.
- A Skate 2 player's dark catch heard here (2026-12-06, user: the other player's "high pitched, sound that plays right at the end
  of a darkcatch" was missing; research/ONLINE.md "the dark board from its tricks"): a 0.3.6 game sends no dark flag, so HOST: the
  heard skater's dark board is worked out from its record's tricks (`*_darkcatch` / darkslide on, `darktolight*` / `darkslideout_*`
  off; a sender that sets the bit is taken at its word). RUN beside the real Skate 2 game: inverted catches 0 -> 22, flick-out
  scrapes 0 -> 11 for 11 dark catches. Also: the darkcatch landing plays within five updates after the darkcatch ends (TU3
  sub_824B0DA8 / LandGround 824BAC14); Class_Treatment gets the jump height (KnownAir Air +200), not confirmed audible.
- State: MERGED into CE main on the user's word (2026-12-06: "merge this into main ... im gonna make playtest"), not pushed. Test folder: .TESTING BUILDS\Skate 3 Community Edition - Online Sync.

CIGARETTE SMOKE (2026-12-06, branch `cigarette-smoke` from CE main 36ef55f5, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user:
  "make the cigerette model thats used in props always have a small smoke effect on it, use a billboard card looping texture so its
  performant, just find one on the internet"). Details: research/CREATE_A_SKATER.md "the cigarette's smoke".
- The Props item Dan Drehobl Cigarette smokes: one looping card a frame at its lit end (DebugViewer::character_lip_prop_tip, main.cpp
  cigarette_smoke, the retail particle pass). Art: Unity Labs' CC0 CandleSmoke01 flipbook, assets/art/fx/cigarette_smoke.png (README
  there), embedded with cmake/embed_files.cmake (fx_art_file).
- RUN: hidden University runs with the cigarette in the saved skater (record.txt backed up and restored): the part found (50 vertices,
  6.3 cm from LeftLowerLip), the wisp rising past the head from the game camera. ctest -E world_query_candidate 244/244.
- Not covered: Call Skater, online players and Free Play pros (only the drawn player skater).
- State: merged into CE main on the user's "Commit to main" (2026-12-06). Not pushed. Playtest not rebuilt.

ITEM-STREAMING TAKEN BACK OUT OF CE MAIN (2026-12-06, CE main session; user: "ye take it out its not been added to the server MB, in
  future if i say merge all dont include that ill merge that explicitly").
- The 2026-12-05 "merge all work into main" took in item-streaming (5f1a3f6c, branch tip 1ef310cf) despite the hold in its entry below
  ("DO NOT MERGE item-streaming into main until the user says it is in Wispp's server"). This commit reverts that merge (git revert -m 1
  5f1a3f6c): online custom items, online/ce_items, tools/deck_viewer/online_items.hpp, the custom_cosmetics / cas_live_skater / client /
  online_play / main.cpp parts and their docs are out of main. The item-streaming entry below stays as the branch's record.
- A blanket "merge all" never includes item-streaming; the user merges it by name once the server change is live on Wispp's server.
  Git now sees item-streaming as merged: to bring it in, revert THIS commit (then merge any newer item-streaming commits), not a plain
  git merge.
- Playtest 525332 (7b3e6254) still has item-streaming (inert against the 0.3.6 server: no grant, no items); the next playtest rebuild
  from main drops it.

DISCORD STATUS: COMMUNITY EDITION NAME AND ICON, "IN THE LAUNCHER" (2026-12-06, branch `discord-com-icon` from CE main bdc9d81f,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather; user: "change the discord rpc so it says Playing Skate 3 Community Edition and
  have the icon as com_icon" / "have a thing that says in launcher when the game is not open").
- The user renamed the Discord application (1571188180726579341) to "Skate 3 Community Edition" and set its App Icon (the small icon
  beside the player in member lists; the S logo, same picture as the com_icon art). Checked through Discord's public
  /applications/ID/rpc and /oauth2/applications/ID/assets: name, icon hash, assets icon + com_icon.
- Game: tools/deck_viewer/discord_presence.hpp large_image com_icon, hover text "Skate 3 Community Edition" (ctest discord_presence).
- Launcher: backend/discord_presence.py (Discord's local pipe, no library, as the game): "In the launcher" (+ "Playtest build N" and the
  playtest button from the folder's build stamp) while the launcher is open and the game is not; it lets go when the game starts (the
  game's own status) and comes back when it exits; off with config.ini discord_status = off. Started from main.py only (never tests).
  tests/test_discord_presence.py (fake pipe); a handshake-only check against the real Discord pipe passed (no status set).
- NOT tried: the status seen on a Discord profile (needs the launcher run by hand).

WEATHER: FOOTPRINTS FROM THE GAME'S FEET, SPLASHES OFF THE FEET, AFTER RAIN (2026-12-06, branch `weather-walk` from CE main db077d37,
  worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather; user: "can we have it so that walking has a splashing effect, and can we get the
  footsteps accurate to the walking, can we also add a new weather thats after rain where theres like some puddles on the ground").
- Footprints: when each foot is down now comes from the game's own feet bytes (OffBoard 306 left / 307 right: TU3's feet manager, the
  footstep sounds' support test; main.cpp -> HostWeatherFeet::down). Printed once the foot has been down 0.08 s, or as it lifts; the
  sole centre 6 cm back from the toe/foot parts' midpoint (WeatherSystem::sole_ahead, measured with fixed-camera shots of the user's
  skater standing after a walk). SKATE3_WEATHER_FEET=1 logs WEATHER_FEET (each frame) and WEATHER_PRINT (each print).
- Foot splashes (WeatherSystem::foot_splash): drops round a landing foot, a few kicked back at push-off, on wet ground (not snow), more
  with the pace. Same drops / shader as the wheels' spray (no pack change).
- After Rain (render::weather_kind_after_rain = 6; menu Clear / Sunny / Cloudy / After Rain / Rain / Thunderstorm / Snow; storage
  after_rain; --weather after_rain): wet ground 0.5 + 0.3 x intensity with its puddles, nothing falls, clouds breaking up. Random odds
  clear 21 cloudy 21 sunny 20 rain 15 after rain 10 storm 8 snow 5.
- Checked: ctest weather_system (feet bytes, short touch, foot splashes, after rain) and mods_builtin; hidden walk runs in snow 10
  (prints alternate L / R one per step, under the shoes), After Rain 6 / 10 shots, splashes visible off a running foot.

A FAULTING JOYSTICK DRIVER NO LONGER KILLS THE LAUNCHER (OR THE GAME) (2026-12-05, branch `joystick-fault` from CE main
  bdc9d81f, worktree ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; a tester's launcher crashed at start-up: main_window.refresh ->
  controllers_page.set_input_configs -> editor._automatic_draft -> devices.devices() line 401, "OSError: exception: access violation
  writing 0x0000000000000000" from winmm joyGetPosEx).
- The fault is in that PC's joystick driver (JOYINFOEX / JOYCAPSW are right). Launcher: backend/controllers/devices.py _winmm_call
  wraps joyGetNumDevs / joyGetPosEx / joyGetDevCapsW; ctypes raises the fault as OSError, the first one switches winmm joysticks off
  for the run (devices() lists the keyboard, XInput and PlayStation pads; raw_values of a joystick is []).
- Game: src/input/pad_manager.cpp calls the same functions (Manager::devices: F8 and the automatic draft; joystick_values for a
  player on the MMJoystick handler), where a fault would end the game. include/skate3/input/winmm_guard.hpp runs each under SEH
  (access violation / in-page error), the first fault switches them off for the run with one PAD line; SKATE3_TEST_WINMM_FAULT=1
  writes through a null pointer inside the guard (the tester's fault) for the test.
- RUN: launcher tests/test_controllers.py (a fake winmm raising the tester's OSError: the listing goes on, winmm not called again),
  pytest 206; a real ctypes null write is the same OSError. pad_input_tests winmm_guard_tests (the deliberate null write caught,
  JOYERR_UNPLUGGED, off for the run); ctest 244/244 in the worktree.
- State: committed on `joystick-fault`, not merged.

PARTY PLAY SESSION SPOTS FOR SKATE 2, TU3'S END-OF-TURN 2 S, BETTER PARTY PLAY SWITCHES (2026-12-05, branch `pp-session-spots` from CE
  main 8b389d06, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater). Details: research/PARTY_PLAY.md section 26.
- Skate 2's spots take their Session Spot rule (ContestCumulativeScoring: Fun Track and 16 more) as CumulativeScoring in Party Play
  (was false for all). Skate 1 was already a Session Spot (Rosalita Park's record), unchanged.
- The "blackscreen drop": TU3's spot_battle script, a 2.0 s timer after the turn's time (then a 0.5 s fade, end_turn); the port
  already runs it. 1-Up has none (end_run pins and scores at once). No code change for it.
- Better Party Play: "3-2-1 Countdown" (off = removed, as before) and "Press A to Start" (on, every player count) on the setup page
  and the mod page; storage "countdown" / "press_a".
- RUN: hidden Fun Track and Skate 1 parties (both switch settings). ctest -E world_query_candidate 244/244.
- State: merged into CE main on the user's "Commit to main" (2026-12-05). Not pushed. Playtest not rebuilt.

DJ MUSIC FOLLOWS THE SCORE MULTIPLIER (2026-12-05, branch `music-x3-remix` from CE main 7b3e6254, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; a pasted report: "Freeroam music is missing the 3x remix and keeps playing in the
  menu"). Details: research/SOUND_PROGRESS.md 2026-12-05.
- viewer/src/music_system.hpp: update_interactive (UpdateInteractiveMusic 8249D578, aud_interactive tables from db.big) and
  update_x3 (event 0x162EA22: the x3 stinger, then the second mix); main.cpp feeds set_combo (multiplier word + line score);
  SKATE3_TEST_COMBO takes "<hex>@<from>-<to>".
- RUN: hidden University runs: x1.5 and x3 switch the DJ song to its second mix, x3 plays its stinger, both drop back after the hold.
  ctest -E world_query_candidate 244/244 (a first run reported one failure, the rerun with nothing changed passed: flaky).
- Pause menu NOT changed: TU3 keeps the music playing there; the user: "Keep retail".
- State: merged into CE main on the user's "Commit to main" (2026-12-05). Not pushed. Playtest not rebuilt.

PARTY PLAY MAP = THE ONLINE CHALLENGE MAP'S VERSUS TAB (2026-12-05, branch `pp-versus-tab` from CE main 079d98a2, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "just have it as a versus tab and its organised like retail skate 3 online challenge
  map exactly ... people have muscle memory for these things"). Details: research/PARTY_PLAY.md section 25.
- PauseMenuHost::fill_party_map: one Versus tab (Versus: Unranked > Spot Battle / Hall Of Meat Battle / S.K.A.T.E. / 1-Up "(n)", no
  Quick Match rows), each type's list under retail's headings by title (Spot Battles / Session Spots by CumulativeScoring, Hall of
  Meat, S.K.A.T.E., 1-Up), then New San Van (Skate 2) and San Van (Skate 1); custom-map boxes in a Custom Maps tab as online.
  No more tab per event / header per district. Reopens in the last pick's list (ChallengeMapModel::open_child).
  San Van rows titled as the online map's (skate1_party_play.hpp map_title, Title Case; was "Skate 1 - ARE YOU NUTS?").
- RUN: hidden, bug-fix test folder: the lists and the pick / B / B path checked on screenshots. ctest -E world_query_candidate 244/244.
- State: merged into CE main on the user's "Commit to main" (2026-12-05). Not pushed. Playtest not rebuilt.

OLD CONFIG.INI'S ONLINE SPEED REWRITTEN AS 2.5 (2026-12-05, branch `online-speed-config` from CE main 89bf6b16, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "does this add the new 2.5% online speed to the config cause ovs alot of people are
  just gonna switch the exe", then "Yes, do it").
- The game already played an old file's online_speed_percent = 3.33 as 2.5, but the file kept 3.33 and the "3.3% faster" comments, which
  the launcher shows. load() now flags that value (Config::online_speed_percent_legacy) and the --config start-up calls
  playtest_config::upgrade_legacy_online_speed once: the value becomes the template's "online_speed_percent = 2.5" (an inline comment
  stays) and the comments over online_speed and online_speed_percent become the template's (template_key reads them from default_text)
  when they are the old template's own wording; a comment the player wrote stays; CRLF / LF as the file has it; any other value (3.17 ...)
  is the player's and is never touched. Every template since 3.33 became the default has the same wording (checked through git history).
- RUN: playtest_config_tests (old CRLF file -> exactly today's lines, every other line kept, read back as 2.5, a second run changes
  nothing, own comment + inline comment kept with LF, 3.17 untouched); ctest 244/244 in the worktree. Hidden run with a copy of
  build-dist\playtest's own config.ini (3.33): exactly the 4 lines changed (2 comments + value -> today's), 137 CRLF lines kept; a
  second start changed nothing.
- State: merged into CE main on the user's "merge it and rebuild the playtest" (2026-12-05); the playtest is rebuilt from it.

INPUT DELAY IN GAME SETTINGS > MODS > OTHER (2026-12-05, branch `input-delay` from CE main 7000b82b, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-input-delay; user: "in the other section in the game allow the user to increase the MS of input delay").
- Row "Input Delay" (third in the left column, after VSync): Off, 17, 33, 50, 67, 83, 100, 117, 133, 150, 167, 183, 200, 250, 300, 400,
  500 ms (other_settings.hpp input_delays; a hand-edited value joins the list). It sets the running game's input_delay_ms at once,
  writes config.ini's [dev] input_delay_ms (the same key the launcher's developer tab shows) and g_session_config for later maps.
- The steps are whole game ticks: the game takes the pad once a tick (pad_poll_hz 60), so the delay line now waits half a read period
  less than the delay (the nearest whole number of reads; before, a delay of exactly n ticks was n or n + 1 by the frames' timing and
  5 ms was a whole tick). Fixed with it: switching the delay on in play on a frame without a read took front() of an empty line, and
  switching it off then on again started from the old reads (the line is cleared when the delay is off).
- RUN: other_settings_tests (steps are whole ticks, labels, the row wraps, the [dev] line written in place and read back); ctest 244/244
  in the worktree. Hidden University runs, --pad-trace + --virtual-pad ds4, SKATE3_HIDDEN_UNCAPPED=1 (60 fps): --input-delay-ms 17 ->
  the press reaches the game 16.7 ms after its poll, 100 -> 100.0 ms; the row set to 50 from the menu (screen=Mods, up, select, down x2,
  right x3) -> 49.9 ms, config.ini input_delay_ms = 50; 17 then back to Off -> no delay. Screenshot: the page fits its 14 rows.
- State: merged into CE main on the user's "Yes, merge" (f6165363; main ctest 246/246, launcher pytest 205). Not pushed. The
  playtest is rebuilt from it on the user's "then build playtest".

ONLINE SPEED = THE SKATE 2 PORT'S 2.5% (2026-12-05, branch `online-speed-wispp` from CE main 5f1a3f6c, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "look how wispp does the online speed", "Port it", then "just change our 3% to wispp
  2.5% why you doing the other shi bro"). Details: research/ONLINE_SPEED.md "CE".
- online_speed_percent defaults to 2.5 (61.5 / 60 = Wispp's ONLINE_SPEED_STEP 2e9/123 ns); a config.ini's 3.33 (every file the old
  template wrote) reads as 2.5 with a CONFIG line; any other value is kept. Texts (Mods > Other row, template, README) say 2.5%.
  Wispp's other rules (offline only, 60 Hz under the pause menu, no slow motion) NOT taken: tried, reverted on the user's word.
- RUN: bug-fix test folder (its config.ini has 3.33), hidden free skate with --pad-trace --virtual-pad ds4: 61.503 game ticks/s
  (45 samples); test folder "Skate 3 Community Edition - Online Speed" (bug fixes' config.ini, online speed lines as the new
  template): 61.495. ctest -E world_query_candidate 244/244. Left (done 2026-12-05, `online-speed-config`: the game rewrites it): an old config.ini keeps its "3.3% faster" comment, which the
  launcher's Game Settings shows (the game reads the value as 2.5).
- State: merged into CE main on the user's "Commit to main" (2026-12-05). Not pushed. Playtest not rebuilt.

CUSTOM ITEMS BETWEEN PLAYERS ONLINE (2026-12-05, branch `item-streaming` from CE main 4d9f6a66, worktree ..\.CLAUDE WORKSPACES\skate3-ce-custom-cosmetics;
  Rust port worktree ..\.CLAUDE WORKSPACES\skate2-ce-item-streaming, branch `ce-item-streaming` from upstream 0.3.6; user: "can we modify the
  server so that it allows the custom cosmetics to load between clients including streaming meshes and textures if the client doesnt have
  it ... works perfectly normal for skate 2 ... make sure the streaming of custom items are safe"). Details: research/ONLINE.md "Custom items
  between players"; server spec: the Rust worktree's docs/online/ce-items.md.
- Server (Rust, crates/skate2-net ce_items.rs + server/items.rs, written by a Sonnet subagent, reviewed): extension asked after the connect's
  proof, granted after the accept's; item messages 0xC0.. only on granted connections (a Skate 2 connection unchanged, tested); SHA-256 +
  structure check of every upload, LRU cache 256 MiB (--item-cache-mb, 0 off), sent only within the game. cargo test -p skate2-net 155 pass;
  clippy's 55 errors and rustfmt diffs are the untouched tree's (newer toolchain), none in the new files.
- Game: online/ce_items (S3CI container, strict reader, messages, grant), ClientCore asks + paced uploads, online_items.hpp (make / write back
  as a one-item pack / exchange with retries), assets apply_streamed_custom_cosmetics (own registry, never Edit Skater), CasLiveSkater
  build_for_puppet(.., db) thread-local db, main.cpp online_items_frame; a missing pack item no longer stands as an untextured base model
  (a head prop drew a white second head).
- RUN (local server from the branch with the release key in %TEMP%\s2items, hidden clients; scratchpad e2e\items_e2e.ps1): A wears 5
  ce_props items, B without packs receives and checks all 5 (one after a retry: the server takes 4 uploads per owner at once) and rebuilds
  A's skater with them (gloves, wire, chain seen in B's shot); C not asking (SKATE3_ONLINE_NO_ITEMS) stays connected, sees A as before;
  bytes not matching their hash and a broken container are refused by the server, B never gets them. ctest 244/244.
- Skate 2 (user: "make sure you test a skate 2 client"): the real Rust 0.3.6 game in the same game as two of these clients (items_s2.ps1):
  connected throughout, no item message; a pack-wearing player of this port now shows to it as its own skater (pack items as retail
  variants or left off: skate2_without_pack_items), before as Skate 2's default skater (its look did not build).
- A puppet no longer shows a missing pack item as an untextured base model (a white second head).
- State: committed on `item-streaming` (this repo) and on `ce-item-streaming` 571081d, pushed to the user's fork l-S4M-l/skate2-rust-port; the
  user opens the pull request to skate6743/skate2-rust-port. DO NOT MERGE item-streaming into main until the user says it is in Wispp's
  server (user 2026-12-05: "dont merge until i give the word that its in skate 2 server"). Checked: against the unchanged 0.3.6 server
  this branch's clients connect and play as before (no grant, no items), so the merge would not break online either way.

WEATHER: SNOW, RAIN AND THUNDERSTORMS (2026-12-04, branch `weather` from CE main 3bf6ceef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-weather;
  user via the CE main session: "it should add weather effects, we want snow(have actual snow on the floor) rain(make the floor shiny
  screenspace reflection), thunderstorm (basically raining with lighting bolts in the sky with delayed thunder noises(get em from a
  royalty free sound pack thing))").
- Its own built-in mod `weather` since 2026-12-05 (modding/src/builtin_mods.cpp Weather; config.ini [mods] weather = on; user: "make
  the weather mod a separate mod not the graphics overhaul section ... if someone doesnt have the graphics overhaul on tho just make the
  mod greyed out"): Game Settings > Mods > Weather: Weather (Clear / Sunny / Cloudy / Rain / Thunderstorm / Snow), Weather Intensity
  1..10, Random Weather (odds clear 24 cloudy 24 sunny 22 rain 16 storm 9 snow 5, every 0.6..1.4 x Random Every 2 / 5 / 10 / 20 min;
  process-wide state Weather::roll()), keys weather / weather_intensity / random / random_minutes in local/mod-data/weather. Greyed
  out ("Weather (Needs Graphics Overhaul)", a label row) while the overhaul is not On; the launcher greys its card the same way.
  HostGraphics::weather_off (overhaul off) / weather_mod_off (Weather off) -> HostLighting::weather.off. Kinds render::weather_kind_*
  (4 cloudy, 5 sunny: HostWeatherFrame::overcast / sunshine and the clouds' look, no fall). HOST presentation only: render::WeatherSystem
  (render/weather.hpp, main thread, its own std::mt19937) publishes render::HostWeatherFrame; nothing the simulation reads. Off with
  either mod off, in Performance Mode (at once) and in GameRendererScope pictures. Was Graphics Overhaul > Sky & Fog until then.
- Renderer (research/modding/WEATHER.md): overcast relight of baked pixels in map.frag's weather block (host_weather_overcast in
  host_dynamic_light with Dynamic Lighting on), procedural clouds over every sky (Skate 1 / 2 domes too), the weather's own haze, a
  top-down occlusion map (1024^2 over 160 m, map binding 20; casters without any sky) so nothing falls, lies or is wet under roofs, snow
  lying on open upward world faces, wet ground + puddles + rain rings with SCREEN-SPACE reflections from the previous frame's picture /
  depth (bindings 21 / 22, copied after the scene pass), falling rain / snow (weather_fall.vert/.frag, no vertex buffer), the bolt
  (weather_bolt.vert/.frag) and its flash. map_extra_sampled_images 13; frame variant bit OFF_WEATHER 524288.
- Sound (tools/deck_viewer/weather_sound.hpp, weather_sounds.cpp): one audio-engine HOST source 'WTHR': thunder distance / 343 m/s after
  the flash, panned, low-passed with distance; a rain loop; SFX volume. Recordings (user, 2026-12-05: "Yes, download them"): BigSoundBank
  CC0 thunder / rain cut to assets/audio/weather/*.ogg (892 KB), decoded by third_party/stb_vorbis v1.25; licences in docs/licenses
  (BigSoundBank-weather-sounds-CC0.txt, stb_vorbis-MIT-or-public-domain.txt).
- The Weather pack (user, 2026-12-05: "add this as a sce pack where it stores the resources and shaders so that the exe doesnt grow too
  much", "doesnt need to be encrypted like tas"): the recordings and the drops' / bolt's SPIR-V are NOT in the exe but in Weather.sce, a
  plain launcher mod of type `weather` (assets/mods/weather + build target skate3_weather_pack -> <build>/Weather.sce, also copied beside
  the exe as weather\weather). Launcher: backend/weather.py syncs it into gamedata\weather (tests/test_weather.py); the playtest layout
  passes --weather-dir gamedata\weather; the game: tools/deck_viewer/weather_pack.hpp -> render::set_host_weather_shaders (vk_renderer
  ensure_weather_pipelines) and weather_sounds::load(dir). Without the pack: overcast / snow cover / wet ground / flash only.
- Playtest rounds (2026-12-05, research/modding/WEATHER.md): patchy slopes, matte damp ground, wheel tracks (render::WeatherTracks,
  RG8 2048^2 map binding 23: R wheel cut, G footprint id), wheel spray (weather_splash.* in the pack), snow under thin things, deep snow
  (map.frag parallax march, 8 cm at intensity 10: tracks and prints are grooves), footprints (WeatherSystem::steps from the solved pose's
  toes 15 / 19 and feet 16 / 20 while BipedGround / OffBoardPushing; print table in ShadowUniform host_weather_prints[256]; the shoe
  print texture mod/textures/footprint.png, binding 24, from tools/weather/make_footprint.py), louder rain. Weather pack 1.2.0.
- Test aids: --weather KIND[,LEVEL], --weather-strike SECONDS[,METRES[,DEGREES from the view]], SKATE3_WEATHER_AB=1 (+ SKATE3_GPU_TIMING=1:
  RENDER_STATS mode weather / clear), SKATE3_WEATHER_PARTS (1 no SSR, 2 no drops / spray, 8 no copy), SKATE3_WEATHER_DEBUG=1 / 2 / 3 (3: the
  wheels' track map).
- Checked: per-tick state hashes of research/demo/clip_ride.txt identical clear / storm (forced strike) / snow; ctest weather_system and
  mods_builtin (weather rows); screenshots at University, DownTown, Skate 1 San Vanelona, Skate 2 New San Van and with a custom HDRI;
  validation 0; a WAV capture with the thunder 2.33 s after an 800 m strike; ctest 245/245. Cost (in-process A/B, DownTown 1440p MSAA 4,
  shared GPU so +-0.5 ms): rain +1.0, snow +1.2, thunderstorm +2.0 ms. NOT tried: a real pad, the sound heard through speakers, the look
  in motion by hand, custom Blender maps.

GIVER FEST'S SLAB (environment.decal2), SKATE 1'S LOCKED AREAS OPEN, THE BLACK BOX 1-UP IN PARTY PLAY (2026-12-05, branch
  `giver-unlocks` from CE main a07fdfc3, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "givers fest shows up as white, it
  should be blue like the surrounding area", "skate 2 (which i think already has this) and skate 1 have all the areas unlocked on the
  map cause skate 1 and 2 have unlock that unlock areas like megapark and skate regs near art gallery", "in PP there is still no black
  box 1 up").
- GiVeR Fest: its raised slab is `environment.decal2` (effect decal2environment), which the native world shader set lacked (drawn by
  the diagnostic path: white). Ported TU3's decal2environment_defaultPS / _skateparkPS (tools/generate_world_shader.py, i_decal2 =
  bank word 43), the second decal coordinate TEXCOORD3 kept bit-exact in decal_uv (world_district.cpp, map.vert / map.frag, vertex
  attribute 13 as uint, visual_material_flags::decal2_uv bit 22). research/WORLD_MATERIALS_DECAL2.md.
- Skate 1: the 7 unlockable locations of its database (Regs's skatepark, the Mega Park, stadium fences, Art Gallery, DIY park,
  spillway park, mansion pool) open: their 22 locked-state env instances (gates, doors) left out of drawing and collision
  (skate1_world.cpp read_skate1_locked_instances, world_district.cpp skate1_hidden_objects). research/SKATE1_WORLD.md 8b. Skate 2:
  already loads the open states (research/SKATE2_WORLD.md 3b dynamic hulls; unchanged).
- Party Play lists 1up_bbpk_01 "Black Box 1-Up" (party_play_host.hpp locations: no longer skipped; CE has every story reward).
- Tools: skate3_district_check --skate3-near "<data>#<District>" (modes name / shader / coplanar / notes / texture), --skate1-attrib
  <iso> <class or 0x key> '@raw', --skate1-records <iso> [guid ...] (env instances).
- Checked: build clean, ctest 243/243 (-E world_query_candidate: Malwarebytes quarantines that test exe when it runs); hidden shots
  (bug-fix test folder): GiVeR Fest top-down blue (was white), Downtown's decal2 road markings, Skate 1's Mega Park gateway open (needs
  SKATE1_DATA: the test folder's config has no skate1_data), Black Box 1-Up starts ("Set Your Score!"). NOT tried: riding through the
  opened areas, the other 6 Skate 1 locations by eye, DLC worlds' decal2 materials, a real pad.
- State: committed on `giver-unlocks` and merged into CE main on the user's word ("Commit to main", 2026-12-05); not pushed,
  build-dist\playtest not rebuilt (the bug-fix test folder has it).

PARTY PLAY: RETAIL OPTION ARROWS; SKATE 2'S ONLINE GAMES PLAYABLE IN PARTY PLAY (2026-12-04, branch `pp-arrows-skate2` from CE main
  3bf6ceef, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "why are you not using the retail arrows these look horrid
  also can you add all the skate 2 challenges basically if you can play it online as a challenge let you play it on PP", "change the
  arrows in the other mods screen too").
- Arrows: the Party Play settings page and Mods > Other draw the game's own option arrows (source/controls/highlight_selector
  mArrowleft / mArrowright: chevron texture 444, the left one mirrored, glow 443) found in the loaded movies (`PauseMenuHost` init,
  log RETAIL_ARROWS); the drawn chevrons stay only as the fallback. research/PARTY_PLAY.md section 22.
- Skate 2: every Skate 2 own online game of a Party Play kind (33 Own the Spot, 10 S.K.A.T.E., 20 Hall of Meat at San Vanelona's
  spots) is a Party Play row `skate2_<challenge>` under "New San Van: <area> (Skate 2)" headers. HOST: it runs on Party Play's own
  TU3 graph of its kind (the first placed retail game of the type) with Skate 2's record laid over it (tools/deck_viewer/
  skate2_party_play.hpp SpotData: volumes, spawn / wait locators, indicators, fly-through, turn time, rounds, sequences), Skate 2's
  missions.big / globallocators / BAM_Sim.loc places (`skate2::spatial`, now shared with the online host's load_skate2_own), its
  scenes from Skate 2's scene.big, its set objects / hulls while it runs. Skate 2's 1-Ups (not played online here) and Death Race
  (no Party Play list) are not listed. research/PARTY_PLAY.md section 24.
- Also: main.cpp's SKATE2_SET step moved out of the mission host's block (a party scene has none) plus a party-only hull step.
  challenge_lab `--skate2 <db.big> --skate2-own` lists / dumps Skate 2's own games (`--fields`, `--strings`, raw sizes).
- Checked: build clean, ctest 244/244; hidden runs on the bug-fix test folder (s2pp_run.ps1, --party-play skate2_<name>:player):
  Books (Own the Spot: fly-through ownspot_f_1a_01_ots_books_intro, 2 set objects, indicator, 3 rounds of 20 s to the results),
  Plaza Stairs (S.K.A.T.E.: Old Town intro, "Old Town S.K.A.T.E.", leader's turn), Fence (Hall of Meat: intro, 3 set objects, 3
  indicators); the map lists 63 Skate 2 rows (75 / 21 / 36 / 17 in the tabs). NOT tried: a scored line inside a Skate 2 spot, a
  bail scored in a Skate 2 Hall of Meat, 2+ players on a pad, picking a Skate 2 row from the map by hand (travel), a real pad.
- Follow-ups: Skate 1's battles build their indicators as plain tables with `raw` (skate1_party_play.hpp SpotData), which lose their
  bytes in the script, so they likely never show; Skate 2's 1-Ups could go in the same way on TU3's 1-Up graph; the Party Play map's
  helper box shows "Custom map" once the list scrolls (every row, pre-existing; a row helper did not change it).
- State: committed on `pp-arrows-skate2` and merged into CE main on the user's word ("commit it to main", 2026-12-04); not pushed,
  build-dist\playtest not rebuilt (the bug-fix test folder has it).

SPOT BATTLES: A ONE-TRICK SPOT BANKS THE TRICK AT ITS LANDING (2026-12-04, branch `clean-grade`, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "in maps like library exit its a 1 trick thing so even holding a nose manual
  drops the score", asked: the turn should end at the land; "find what makes this different from maloof edge as there you can hold
  a manual and it will not drop the points").
- RECOVERED (IDA, research/SCORING_1TO1.md "manuals_are_connectors"): at a challenge's start TU3 (8256C840) puts the global data's
  Bool Hash_0661A17AA0E5C774 (no name string) in every player's manuals_are_connectors; not set = unchanged (true); the end
  (8256CAB0) sets true. Library Exit and the other base-game plain Spot Battles set it false (a landed trick banks 8 frames after
  its landing even into a manual, NumSequencesToEndTurn 1 ends the turn); Maloof Edge and every DLC spot, the Session Spots,
  S.K.A.T.E., Hall of Meat do not set it; the 1-Ups and Aletown Alley set true; the career's Own the Spot sets false.
- Port: missions ChallengeDatabase::set_field / manuals_are_connectors (a "Hash_<16 hex>" name is a key); Party Play host and the
  online round host take the rule at the start (custom map plain Spot Battle boxes: off, Session Spot boxes: not set), the career
  ChallengeBridge at start / stop; main.cpp's score feed ANDs the three; ChallengeManager.SetManualsAreConnectors now applies for
  TU3's graphs too. Challenge lab: --all-fields, --manuals; its scripts take volume ids as strings and post sequencecomplete as
  the game does. ctests manuals_rule_ots_univ_04_ol / _ots_univ_10_ol / _1up_univ_02.
- Checked: build clean, ctest 244/244 (the party_play_* and online_challenges_lab runs too); challenge lab (Library Exit's graph:
  one sequence ends the turn with its full score, also when it ends outside the spot); hidden Party Play at Library Exit (bug-fix
  test folder, --party-play ots_univ_04_ol:player, a kickflip then a held nose manual): "manuals do not keep a combo going", the
  kickflip banks 123 two ticks after its landing, the Nose Manual comes after as its own trick, the turn ends with 123. NOT tried:
  Maloof Edge in game (DLC world), online, career Own the Spot in game, a real pad.
- State: committed (6e54d32b on `clean-grade`) and merged into CE main 95db545b on the user's word ("Commit and rebuild",
  2026-12-04); build-dist\playtest rebuilt from it as build 923761 (smoke run clean). Not pushed.
SCORING: THE HUD SHOWS THE MULTIPLIED COMBO; ONE CLEAN GRADE (2026-12-04, branch `clean-grade` from CE main 13561b8c, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "fakie points are still too low ... only broken in carreer", "your
  calculating sketch and cleans completly wrong i think you might be stacking clean and sketchy points?", "cleans are like too
  ez to get").
- HUD number: TU3's trick HUD shows Scoring2 +0x24 = int(multiplier x combo) (RECOVERED with IDA: FillPhysOut 82DA42D0..4324,
  PhysOutModule_Hud::Update 82775750 -> TricksBackEnd +0x90 -> GetGeneralInfo 825C2D90 [0]); the port showed the plain combo,
  so at x1.5 / x2 / x3 (free skate, career) its numbers were 1/1.5 .. 1/3 of retail's while the line took the multiplied bank.
  Party Play / online / 1-Ups run with the multiplier off, hence "only career". src/scoring.cpp fill_state + the bank-tick hold.
- Clean grade: one grade on the first ground tick after touchdown (graph_skater.cpp score_landing_wait 1); the second-tick
  regrade (Rounds 5-7, no TU3 evidence) is gone: it made 7 of the user's 71 moving landings CLEAN and let the HUD label (first
  grade) disagree with the points (second grade). The scorer never stacks clean and sketchy.
- Fakie itself: no bug found (career-mode scripted runs: fk=1 after a 180 for regular and goofy, fakie heelflip 100 x 1.25).
- research/SCORE_PARITY_CLIPS.md "Round 10"; tests/scoring_retail_tests.cpp "HUD multiplier".
- Checked: build clean, ctest 241/241 (HUD multiplier: x1.50, heelflip 100 shows 150, bank holds 165, line +165); hidden replays
  (bug-fix test folder): research/demo/clip_ride.txt identical but the one 3.1-deg near miss (220 CLEAN -> 200); fakie script
  in real time with HUD shots: "FAKIE x1.5 10" for the fakie ollie (6.875 x 1.5), "206 / LINE: 387" for the fakie heelflip.
  NOT tried by hand on a pad, not compared against a retail clip at x2 / x3.
- State: committed (6e54d32b on `clean-grade`) and merged into CE main 95db545b on the user's word ("Commit and rebuild",
  2026-12-04); build-dist\playtest rebuilt from it as build 923761 (smoke run clean). Not pushed.

CUSTOM SKIES READ DWAA / DWAB .EXR FILES, AND SAY ON SCREEN WHEN A SKY CAN'T LOAD (2026-12-04, branch `exr-dwa` from CE main
  fb8688dd, worktree ..\.CLAUDE WORKSPACES\skate3-ce-exr-dwa, by the CE main session; user: "why dont this load on the hdri thing
  broski" about a DWAA `red sunset sky.exr`, then "Yes, add it" to the game reading DWA itself).
- assets/src/exr_dwa.cpp (new): OpenEXR's DWAA / DWAB (version 2) chunks -> the uncompressed chunk bytes; host_graphics.cpp's
  decode_exr takes compressions 8 (32 lines) and 9 (256). exr_piz exposes its Huffman stage (exr_huffman_decode) for the AC part.
- assets/src/zlib_inflate.cpp: a dynamic block with an empty distance code (zlib's output for data with no repeats) is read, as
  zlib reads it; it was refused ("invalid distance code"). Only streams refused before change.
- tools/deck_viewer/main.cpp: a sky that can't be read (HOST_SKY "... could not be read: ...") opens the game's popup with the
  reason; before, a bad drop only went to the log and the retail sky stayed.
- Checked: the user's file decodes to OpenEXR's values (Blender's decode: 99.995 % identical, the rest within 0.27 %); ctest
  host_graphics_sky_files with two OpenEXR-written samples (tests/rendering/dwa_samples.hpp) exact and damaged copies refused, and
  inflate_tests with the empty-distance stream. research/modding/SKY_FILES.md "DWAA / DWAB". Not seen by hand in the game: the
  popup, and the sunset as the sky (the user has a ZIP copy, `red sunset sky (zip).exr` in Downloads, that loads either way).

INFINITE ROUNDS FOR EVERY SPOT BATTLE ONLINE (CUSTOM MAPS, SKATE 3, SKATE 1) AND IN PARTY PLAY (2026-12-04, branch `party-play-ui`
  from CE main 13561b8c, worktree ..\.CLAUDE WORKSPACES\skate3-ce-party-play-ui; user via the CE main session: "before you rebuild the
  playtest custom maps need the infinite rounds thing too bro", then in this session: "add infinite rounds to skate 3 maps too and in
  party play").
- Online: Challenge Options > Infinite Rounds for every Spot Battle (online_play.hpp challenge_option_kind); one on TU3's own graph
  (a custom map's box, Skate 1's San Van, a Skate 3 spot without the Skate 2 script) runs sm::spot_battle_online_graph
  (missions/src/skate2_challenge.cpp): the Rust port's JOIN / END sources over TU3's countdown / setup / reset handlers (same
  keys and vars), plus kTu3SpotBattleEndSource (TU3 keeps the round count in vars.NumRounds: the end sets it to 0 too).
  online_challenge.hpp begin: spot_battle_join_ for those. The Skate 2 script's games are unchanged.
- Party Play (Better Party Play): the settings page's Infinite Rounds row on a Spot Battle (Start round -1, carried as
  --party-round -1), PartyPlayHost endless_ (tweaks::EndlessRoundsData + the same graph, stub join natives), "#Party Play"'s
  End Challenge row first while it plays (crossbar facts party_end, "PartyEndChallenge", No / Yes).
- research/ONLINE.md "Extended rounds" (Every Spot Battle since 2026-12-04), research/PARTY_PLAY.md section 23, docs/MODDING.md.
- Checked: build clean, ctest 241/241 (party_play_setup_units with the row). Two hidden clients on a local skate2-server
  (notes ce-online-map\two_clients_ir.ps1) on ExamplePlaza's Spot Battle (cm_exampleplaza_ownthespot_ledge): Infinite Rounds on,
  B joins in play (A holds at round 2, 24 bytes, both "go on from round 2, 1 of 2 turns played", same seed), the host's End
  Challenge taken on both at tick 7340746, challenge_finished / leaderboard on both at the same ticks; 53 of 53 state changes
  equal after the join. The same on a Skate 3 spot on TU3's graph (ots_univ_01_ol, --online-skate2 none): 47 of 47, the end at
  tick 6292548 on both. Party Play (party_ir.ps1, Skate 1 battle of 3 rounds, solo): round 4 plays, End Challenge from the pause
  menu ends it (Congrats screen). Not tried: a pad by hand, sound, the Rust game as a peer of a TU3-graph battle (it never
  meets one: those keys are this port's own).
- State: merged into CE main by the CE main session on the user's word ("before you rebuild the playtest custom maps need the
  infinite rounds thing too bro", 2026-12-04), then the playtest rebuilt. Not pushed.

CUSTOM MAP TITLES: THE LISTS READ THE MAP AS SAVED (2026-12-04, branch `custom-map-titles` from CE main 095cbddc, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater; user: "blender plugin bug name Session name is set to Snow Sesh but ingame it doesnt
  show up properly ingame").
- Cause: the lists that name a map's boxes without loading it (Party Play's rows on the Challenge Map, the online Custom Maps rows and
  the online key's gameplay hash, the Locations rows) read the map's last export in the cache, made before the rename (the user's
  cache: one export from the save before; the newer .blend 3 bytes shorter). The reload watcher only runs with no menu open.
- Fix (viewer/src/custom_map_world.cpp): custom_map_last_markers(blend, settings) runs refresh_custom_map_export first: a .blend with
  an older export of its own but no current one is exported again (once per save in a run; a failed export keeps the last one and is
  not retried until the next save). Exports are a map's own by their INFO's .blend (export_belongs): two maps\x\MAP.blend no longer
  delete or list each other's. The export (export_blend, shared with load_custom_map) removes older exports only after writing.
- The custom-map headers say the map's title (scene s3_title, else the file name), not "MAP" / "map": Party Play
  (Location::world_title), the online Custom Maps tab (ChallengeInfo::map_title). research/CUSTOM_MAPS.md "The lists read the map as
  saved".
- Checked: build clean, ctest 241/241; hidden runs of the bug-fix test folder with a copy of ExamplePlaza as maps\titletest\MAP.blend,
  exported once, then renamed in Blender (Session Spot "Bank Session" -> "Snow Sesh Test", scene "Title Test Map"): the old build
  lists "#Bank Session"; the fixed one exports it again once at load (3.2 s, old export removed) and lists "#Snow Sesh Test", the next
  start exports nothing; Party Play's map shows "Title Test Map (custom map)" > "Snow Sesh Test", the online Custom Maps > Session
  Spots (local skate2-server, name TitleProbe) "Title Test Map" > "Snow Sesh Test"; a never-loaded second maps\titletest2\MAP.blend
  exports nothing and takes no export. Test maps removed from the folder afterwards. NOT tried: the user's own map in their build.
- Open (not changed): two maps of one stem still share challenge ids (cm_map_...), results file and online map name; Blender's export
  runs on the main thread, so the first list after a save waits for it (a few seconds for a big map).
- State: committed on `custom-map-titles` and merged into CE main on the user's word ("commit to main and rebuild playtest",
  2026-12-04); build-dist\playtest rebuilt from that main as build 668396. Not pushed.
ONLINE CHALLENGE MAP: RETAIL'S LOOK, NEW SAN VAN AND SAN VAN PARTS, SKATE 1 SPOT BATTLES ONLINE (2026-12-04, branch `party-play-ui`
  from CE main 2cd8dd4e, worktree ..\.CLAUDE WORKSPACES\skate3-ce-party-play-ui; user: "its time the our games online challenge map
  looked a little more like retail plus some tabs including skate 2 /1 challenges moved to there respective san van and new san van
  parts"; retail from the user's RPCS3 video of every menu, TU3's list from db.big).
- Versus types open as retail's do: Versus Options > Quick Match, then TU3's headings (Spot Battles, Session Spots = CumulativeScoring,
  Hall of Meat, S.K.A.T.E., 1-Up; sorted by title), then New San Van (Skate 2's own challenges of the type) and, for Spot Battle,
  San Van (Skate 1's Spot Battles). Freeskate Locations ends with New San Van (17). The Skate 2 tab is gone; Sessions and Custom
  Maps stay (viewer/examples/mission_host.hpp populate_online_map, main.cpp set_map_opening).
- Skate 1 online: the 26 Spot Battles Party Play runs, as games of this port's own key (CE players with Skate 1): online_play.hpp
  ChallengeInfo::skate1, the list in main.cpp, travel to SanVanelonaSkate1, arrival at the battle's waiting locator,
  online_challenge.hpp Host::load_skate1 (Party Play's set-up on ots_dwtn_10_ol).
- research/ONLINE.md "Online Challenge Map: retail's look" (TU3's list against the video, what is left out and why: Team / Career /
  Ranked / Street / Tranny / Domination / TU3 Deathrace / DLC worlds; the test gotcha: hidden online runs need a skater).
- Checked: build clean, ctest 241/241 (worktree); hidden 1440p runs on a local skate2-server (screenshots sent, notes
  ce-online-map\shots\); a Skate 1 game from the map row (SKATE3_TEST_TELEPORT): travel, host, arrival, rounds running. NOT
  tried: two players in a San Van game, a real pad, sound.
- State: merged into CE main on the user's word ("Merge it", 2026-12-04; no playtest rebuild asked). Not pushed.

PARTY PLAY START UI: THE CHALLENGE MAP PICK AND ONE SETTINGS PAGE (2026-12-04, branch `party-play-ui` from CE main c742c2a4, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-party-play-ui; user: "i want you to be able to use the online challenge map menu to select the challenge
  and then i want all the settings all in 1 page instead of a bunch of little ones, use the larger ui bg we made for the other mods thing").
- The Party Play row opens the Challenge Map (the screen the career and the Online Challenge Map use) with Party Play's listings: a tab an
  event (the Online Challenge Map's Versus labels), the spots under San Van's districts (cursor on the start), the DLC worlds, Skate 1's
  San Van and each custom map; the details panel's one choice, Set Up Party, opens the settings page in its place
  (PauseMenuHost::fill_party_map / take_party_pick, PauseFrontEnd::party_map_opening / party_pick, MissionHost::party_place).
- One page (assets::PartyPlaySetupScreen, party_play_setup.hpp) on the user's other_panel card (render_options_grid generalized to
  render_settings_grid: placed cells, dim rows, "...", the grid's own buttons): Challenge, Players, Better Party Play's Difficulty /
  Round (1-Up) / Cutscenes, Start Party Play; Player 1..4 skaters on the right, A renames a player with the mod (TextEntryPopup).
  B goes back to the map on the same row; the picks stay for the process (Change Settings reopens the page). TU3's four pages
  (PartyPlayScreen) are deleted. The mod page is one page too (Cutscenes, Difficulty, Player 1..4 Name). Storage keys unchanged.
- The career map fills its own listings again after the party map used the shared model (take_party_listed in main.cpp's map_opening).
- research/PARTY_PLAY.md section 22; docs/MODDING.md, docs/CUSTOM_MAPS.md.
- Checked: ctest party_play_setup_units (45 checks); hidden runs 1080p / 1440p (tools in the CE main notes folder,
  ce-party-play-ui-tools\party_run.ps1): map tabs / headers / cursor, details, pick -> page, B -> same row, tab change, the 1-Up Round
  row, a typed name saved as name2, old storage (difficulty n:2, cutscenes b:0, name1 / name2) shown, mod off (2..4 players, no mod
  rows), the reopen path, the career map after the party map, Skate 1 Spot Battles (SKATE1_DATA) and a custom map on the map, Start ->
  "PARTY_PLAY start ots_dwtn_05_ol (... 2 players), difficulty 2, cutscenes off", travel and the party with the names. NOT tried by hand
  on a pad; sounds not heard (hidden runs are muted).
- Left as retail: skate_dwtn_01's title has no string (ID_CHALLENGE_SKATE_DWTN_01_TITLE shows, as in the old setup and online).
- State: merged into CE main by the CE main session on the user's word ("Merge only", 2026-12-04: no playtest rebuild). Not pushed.

CE PROPS: HEADPHONES, EARBUDS, A WALLET CHAIN, GLOVES AND PIERCINGS FOR BOTH GENDERS (2026-12-04, branch `cosmetic-builder`, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-custom-cosmetics, from CE main c2ff52d8; user: "got alot of props added, make these work, all of them
  are gender nuetral ... for the chain and the headphone wires add stiff physics shi thats on the hair but like stiffer"; asked: headphones
  and earbuds in Props, the chains in Belts, the variants as wear styles of one item). Details: research/modding/CUSTOM_COSMETICS.md 2c.
- Pack fields (game assets/src/custom_cosmetics.cpp + launcher backend/cosmetics.py, both checked): "slot" (props / belt / piercing /
  wrist / ring / necklace / glasses: an item with its own mesh in another list; Skate 3 has no belt or piercing model), "location"
  (a piercing's place), "style_of" (a wear style of another entry: one grid entry, Edit Clothing switches), "rope" (cloth of a chain
  or wire: no 2 mm weld, the pieces held together, 2.5 cm), "over_clothes" (moved out over the worn top / trousers at the build:
  drape_custom_cosmetic_over, its cloth rebuilt per outfit). Aliases head_female / head_male (a head is never an item itself).
- Edit Skater: Piercings multi-select, reached from Body Modification (Back Alley Pete's; row 33 after the tattoos when a pack has
  piercings: set_screen_state m_body_mods), Lip row lists "lip"; a pack item's style groups fold in every list; multi-select toggle /
  tick / Remove / style row aware of styles; the style row names a pack item's styles ("Headphones (around the neck)"); gloves
  (custom-mesh wrist item) trim the arm under them. Previews / pictures: piercing, belt, wrist cameras; prop / belt / piercing pictures
  framed by the mesh's band.
- Blender: tools/blender/cosmetic_props.py + the user's spec (Custom textures\items\props_spec.json) -> 42 entries (13 items, styles,
  both genders; the male copies fitted by surface offset; the chain's alpha cards made real rings: a thin cut-out vanished in game).
  Pack: Custom textures\items\ce_props.sce (+ ce_props_pack\, the game's own Edit Skater pictures). Launcher check: 0 warnings.
- Checked: hidden previews / pictures of all 42 with the playtest exe (headphones, AirPods, wires over a tee, chain, gloves, piercings,
  both genders); a hidden ride (push, carves, ollie) with ROPA_TRACE: chain 1.4-1.7 cm off rest (3 cm max), earbud wire 1.1-1.2 cm
  (2 cm max). ctest custom_cosmetics / ropa_tests pass; launcher pytest 197/198 (test_mods_ui grid test flaky under load, passes alone).
  Menus (hidden, My Career > Team > Edit Skater, scratch profile, male): Body Modification > Piercings (Left Ear ... Lip, the game's
  own strings), the Lip list (the lip ring, A toggles, X colour); Props (3 pack tiles, then the marquee props), wear AirPods, Edit
  Clothing's row switches AirPods -> AirPod (left), Headphones -> Headphones (around the neck); Belts (the chain, colour rows + style
  row); Wrist (Gloves first, worn: hand hidden under it). Test folder "Custom Cosmetics" refreshed (build 914919, launcher from this
  branch) with ce_props installed + enabled through its launcher backend (43 items + ce_women's 3 styles load).
- MISTAKE logged: the dev exe run as "retail --hidden ..." showed a window (argv[2] is the map): always "retail University.skate".
- State: committed on `cosmetic-builder` with the earlier skater / workspace commands, main merged in; user 2026-12-04 "Commit and
  merge": merged into CE main by the CE main session (2026-12-04). Not pushed. Open: props have no colour rows (the game's Equipment list has none) and black gloves don't
  tint; the dev exe's --cosmetic-preview shows no skater (the playtest exe's does): not chased.

GLOW CARDS FROZE THE GAME (2026-12-04, worktree ..\.CLAUDE WORKSPACES\skate3-ce-edit-skater, from CE main 8681f9dc; user: "crash
  everytime at this point?" in Skate 2's Funpark online Spot Battle, "its a recent change").
- Not a crash: the game stopped responding (AppHangB1). The render thread compiled the glow cards' ONE / ONE pipeline (the whole world
  shader, 24-50 s with an empty cache) inside the frame the first glow card was drawn; killed, the game never saved the cache, so it
  froze every run. Fix (renderer/src/vk_renderer.cpp): the pipeline is the map set's mp_world_blend_add, compiled with the set on its
  workers. research/PERFORMANCE.md section 10.
- Found with a test-only freeze watchdog (every thread's stack in gamedata\freeze_report.txt when the frame loop stops for 3 s), not in
  main: freeze-harness.patch in the CE main session's notes folder (CMake SKATE3_FREEZE_HARNESS=ON).
- Checked: hidden private online game run (University; the test option does not travel): the old build froze with that stack, the
  fixed one ran 15 min with no freeze and built the glow-card pipeline while loading (63 s on a worker, once). ctest 239/239. NOT run at
  the Funpark itself.
- State: committed on `glow-card-freeze` from CE main c2ff52d8 for the main session to merge.

BETTER PARTY PLAY: PLAYER NAMES (2026-12-03, branch `better-party-names` from CE main 4fb1112d, worktree ..\skate3-ce-edit-skater;
  user: "in the mod setting theres a section called name that lets you set the 4 names you can have thats show up instead of being
  player X").
- Game Settings > Mods > Better Party Play > Names: Player 1..4 typed rows (modding/src/builtin_mods.cpp PartyPlayPlus), saved as
  name1..name4 in the mod's storage. A set name replaces "Player N" in the party (party_play_host.hpp Player::name: the graphs'
  messages, leaderboard, results), the ready screen (PartyPlayStartScreen::ready_text) and the setup's player rows
  (PauseMenuHost::sync_party_player_titles). research/PARTY_PLAY.md section 21.
- Checked in hidden runs: typing names on the page, a 2-player party's ready screen and leaderboard show them. NOT seen: a central
  turn message with a name.
- State: committed on `better-party-names` and merged into CE local main (not pushed); build-dist playtest not rebuilt.

TAS PLAYBACK: A PICTURE FOR EVERY TICK (2026-12-04, branch `tas-playback` from main 3ed8ef54, worktree ..\.CLAUDE WORKSPACES\skate3-ce-tas;
  user, with their Industrial 1-Up run: "playing this back its still framy asf ... when its loading/rerunning run make sure your getting
  every tick cause something is off").
- Cause: a TAS run kept a tick's picture once a FRAME (the draw section), so a load / re-run (24 ticks a frame, unseen) left one picture
  every 24 ticks and playing back through them stepped; a run opened from a file had no picture at tick 0, so Home loaded again.
  Every tick was RUN (no desync over the user's 3589 ticks; Party Play is driven per tick, party->tick in fixed_tick).
- Now each tick's picture is built right after the tick (tas_keep_tick: the board bodies, build_character_pose(1, false) and the game
  camera from camera_current); build_character_pose moved from the draw section to the scene level (it reads only per-tick state).
  The draw section only adds the frame's extra actors (tas_host::add_actors) and the camera's near plane. Seeks run 60 ticks a frame.
  "TAS at tick T after n s (k of its T ticks with their picture ...)" checks it.
- While a picture of an earlier tick is shown (or held during a seek), PauseMenuHost::host_overlay_only leaves out the live HUD, menus
  and menu blur (the run's Party Play results card covered the playback).
- Checked: the user's file (copy) opened: 3589 of 3589 ticks with their picture, load 6.0-6.5 s (as before); Home -> tick 0 from its
  picture, Play: 1751 filmed frames all distinct (mpdecimate), no results card; ctest 240/240 (fresh build tree: online_play_pose
  needs a second configure).

OBJECT DROPPER / PARK EDITOR: THE WORLD TICKS, NO PLACE HITCH, SET OBJECT TO MARKER, RESET PROPS (2026-12-04, branch `object-dropper`,
  worktree ..\skate3-ce-object-dropper, from CE main 3ed8ef54; user: "placing objects stutters the game, cant set object to marker, object
  dropper stops the game ticking so props dont move make sure the game ticks, and park editor has the same issues as object dropper but
  also resets props doesnt work"). Evidence and measurements: research/OBJECT_DROPPER.md "Update (2026-12-04, branch object-dropper)".
- Ticking. Cause: `PauseMenuHost::holds_game()` counted the dropper's screen, so the frame loop held every tick. TU3 pushes no PauseMan
  state for FE 53 / 54 / 55 (table byte_83026088 byte 0 = 0; 1 for the pause menu 56), so SimUpdate1 runs under them. Now 55 ticks the
  whole game (the skater pinned, ForceBrake); 53 (no skater in TU3) steps the DMO pool alone each frame. Not in TAS runs / demo
  playback; demo recordings were already marked unverifiable while the dropper is open. No Replay Editor capture while it is open (55's
  DataSysMan submissions off).
- Place hitch. Causes: the open-world copy's snapshot copied the whole 1.13 M triangle asset when a body was awake (11.2 ms here, a just
  placed prop is awake), the swap freed the old BoardWorld on the main thread (5.7-7 ms, twice per place), and the park editor rebuilt
  the fused park's 57k-triangle tree on the frame the fuser job landed (8.1-10 ms, Starter Full). Now: dynamic tail only (0.2 ms), the
  old copy freed on a worker, `CollisionWorld::set_dynamic` keeps an unchanged tree and takes the fuser job's prebuilt one (1.0-1.4 ms).
- Set object to marker. Cause: the port had no object HUD. TU3: off the board grabbing an object, `hud2/actionoverlay2` state 4
  (DMO_GetParams 8265D2E0): D-pad up Upright, down Reset, right Add to marker, left Remove; Go To Marker puts marked objects back
  (8289C1B8). An Object Dropper spawn has the null asset id, so TU3 does not add it (82899ED8 / 82899F64): only world objects (bins,
  benches...) go on the marker. Port: tools/deck_viewer/dmo_marker.hpp (ctest `dmo_marker_units`), the HUD as
  `MissionEntryModel::View::dmo`, Upright drive in dmo_physics.hpp.
- Reset Props. Cause: the quick menu's Y row was bound to LB + Back (HOST) and erased dropped props. TU3: LB + Y in a skate.Park ->
  ResetAllLocators 82C51140, every park object back at its load / last-commit transform. Now LB + Y -> `dropper_live::reset_park_props`
  (`ParkObject::placed`).
- Checked (hidden, Easy, scratch profiles, this worktree's build/game Release): see the research section (barriers fall and sleep in
  55, the park rail in 53; snapshot 11.2 -> 0.2 ms; park landing 8-10 -> 1.0-1.4 ms; marker add / push / Go To Marker restores the bin;
  Reset and Upright on the bin; LB + Y resets a moved park rail). ctest 241/241 (new `dmo_marker_units`; `collision_contract` 181
  checks with the kept / prebuilt tree). NOT tried by hand in the game.
- PROVISIONAL / open: the volumes (render-bounds boxes, the skater capsule radius 0.3), Upright's P (*(Part+0x48)), the HUD's
  interactable-object half, ResetDynamicObject's board hide, a held dropper spawn's reset cull (kept until the grab ends: HOST), park
  objects on the marker / HUD (not grabbable in the port), 55's replay-buffer reset on leave.
- State: committed on `object-dropper`, merged into CE main by the CE main session on the user's word ("Yes, add it too", 2026-12-04). Not pushed.

VARI FIX: THE FLIP BEFORE A QUICK DARK CATCH NOW SCORES (2026-12-04, branch `vari-fix`, worktree ..\skate3-ce-vari-fix; tester: goofy
  "Nollie 360 Hardflip Dark Catch 360 ... 809 points instead of the expected 1,182", "Nollie Laserflip Dark Catch 360 ... 735 instead of
  1,148"; the user's clips CONSOLE POINTS.mp4 / recomp points.mp4).
- Cause: TU3's scorer runs inside the physics tick (Update5_ProcessOutput 82DB6EC0) and copies the trick data and stance bytes from the
  AnimOut packet of the PREVIOUS animation tick (82DB7974..7980, 82DB7A64..7AA4). score_feed.hpp fed this tick's graph output, so a flip
  whose dark catch starts on the first air tick (B held through the pop) never reached the Air collector: the port showed "<Flip> Dark
  Catch" with no flip line and lost 300 / 275 x 1.375. Not goofy-specific.
- Fix: score_feed.hpp AnimOutScoring keeps the tick's AnimOut fields (trick / grab / handplant names, Score bits, switch, fakie, regular)
  for the next tick; the module, the trick display and the online HUD record read those. Physics inputs unchanged.
- Checks: new ctest `score_feed_goofy_dark_catch` (tools/deck_viewer/score_feed_tests.cpp): goofy fakie-nose-manual airs score the flip
  and add 1,183 / 1,148 HUD points (console 1,182 / 1,148); the old timing gives +770 (the tester's 809 with the manual). Hidden A/B
  (main exe vs fix, goofy + regular, 12 pads): banked combos identical except the B-from-the-pop dark catch (flip now scored).
  NOT checked by hand in the game. research/SCORE_PARITY_CLIPS.md Round 9.

DEMOS VERIFY FROM THEIR REAL START SPOT (2026-12-03, branch `demo-verify-tick0`, worktree ..\skate3-ce-demo-verify, from CE main 4fb1112d;
  found by the Realistic Mod side session: a scripted `--script-realtime` recording "DEMO differs from tick 0", the stock exe too).
- Cause: f523bdcf's University start (TU3 plaza spot, plain starts only) and last-position start are chosen in run_viewer and were not in
  the demo header (only the command line's --spawn / --spawn-yaw). A scripted recording kept the map's spawn, its playback (no script)
  took the University start 15 m away; a live recording from a last position (any F9 clip of a player who skated that district) failed
  the same way.
- Fix (main.cpp): history_begin writes `set start_spot x,y,z,yaw` (float bits, yaw `-` = none), the spot the start rules chose; a
  playback starts there; the University start is never applied to a playback, so a demo without start_spot starts at the map's spawn
  (all demos before f523bdcf). TAS free-skate runs drop start_spot (their spawn / yaw are the skater's spot).
- Checked: hidden capped record + verify, new process, empty profile: scripted kickflip 452 ticks, main's old pinless demo 451, plain
  University start 1227, last position 1236, clip_long 2522: all VERIFIED (main: tick 0 for all but the plain start). ctest 238/238
  (fresh tree: online_play_pose not registered until a re-configure). research/DEMO_FILES.md "The start spot".
- Not covered: demos recorded by f523bdcf builds before this fix that took the University start / a last position (playtest 132252).
- State: committed on `demo-verify-tick0` and merged into CE local main on the user's "merge it ye" (not pushed).

TAS TRIM + RE-RUNS THAT DO NOT LOOK STUCK (2026-12-03, branch `tas-ui-mouse`; user: "allow me a trim a run and also it seems to get
  hung up frame rate wise after changing anything and rerunning i think its not getting the steps properly").
- Play from a viewed tick after an edit sent SEEK + RESUME at once; the core's RESUME with changed inputs re-seeks to ITS tick (the
  game's), so the run went again all the way to where the game had been (a long choppy fast-forward, not from the viewed tick). Now
  the screen asks the SEEK and keeps a pending RESUME (TasScreen::Pending, carried across the restart like Record's) for that tick.
- While a seek runs the picture the player was on is held (tas_host State::freeze, shown_picture) and the bar says "RUNNING THE INPUTS
  TO TICK n  p %" with a strip (the host passes the core's seek target: set_seek). A viewed tick made stale by an edit still shows its
  old picture (not the game far ahead). keep_view's "pictures kept" line printed every frame once the count hit a multiple of 1200.
- Trim (toolbar, Ctrl+T): S3TAS_EDIT_TRUNCATE at the playhead. Export with ticks selected: the demo ends with the selection and its
  clip is the selection (export_demo's new clip argument).
- Checked (hidden, --online-speed): view tick 100, edit from 70, Play -> back to 100 (3.1 s, bar at 55 % mid-way) and played on from
  100; Ctrl+T at 496; Ctrl+E with 123..280 selected -> demo of 280 ticks, clip 123..280, DEMO VERIFIED; ctest 241/241.

TAS EDITOR BESIDE THE GAME / POPPED OUT (2026-12-03, branch `tas-ui-mouse`; user: "could we make it so you can pop out the UI into a
  different window so you can see your full screen while tassing" + "for people with 1 moniter/ wanting to keep it in window allow a
  smaller render thing so you can see the fullscreen and the tas ui at the same time").
- TasScreen::Layout over_game / beside / window (bar buttons Beside / Pop out, Ctrl+B / Ctrl+P), kept across runs (tas_host State).
- Renderer: FrameParams::window (the picture inside `game` of the window, the rest cleared, `ui` drawn at the window's resolution
  straight into the swapchain image) and FrameParams::aux + VulkanRenderer::set_aux_window / clear_aux_window (a second surface and
  swapchain, mailbox / immediate, acquired with timeout 0 so the game never waits for it; its own semaphores in the frame's submit).
  The UI pipeline is made per swapchain format when needed (make_pipeline's new colour_attachment). set_present_area keeps the
  mouse over the smaller picture right.
- Viewer: DebugViewer set_window_layout / open_tool_window (a Win32Window whose close button only closes it: set_ends_game(false)),
  tool_window_input / keys / text keys / clipboard / rect; MouseInput::window_pointer / window_size. The tool window closes with the
  viewer (a carried renderer never presents to a dead window) and reopens at its last place.
- Test aid: SKATE3_CAPTURE_WINDOW=1 films the presented window (SKATE3_CAPTURE_VIDEO).
- Checked: hidden run with --validation (the SDK layer is installed): over game -> Beside -> Pop out -> back, 0 validation messages;
  the filmed window shows each layout. NOT checked: the popped-out window on screen (hidden runs), real mouse / keys in it.

TAS SCRUBBING WITHOUT A LOAD (2026-12-03, branch `tas-ui-mouse`, worktree ..\skate3-ce-tas; user: "scrubbing the timeline makes it so it
  sometimes loads which is really anoyying and needs fixing pronto").
- No savestates are possible here (the sim state is spread over a 9,000-line scene function: research/TAS.md). Instead a TAS run keeps
  the PICTURE of every tick it shows (tas_host.hpp ViewFrame: the Replay Editor's Sample, with the tick's checksum), across restarts.
  The TAS screen shows a tick behind the game from it (`view_tick`, the game holds): ruler drags follow the mouse, Start / Home / the
  table's tick column / Ctrl+click go there, Play runs the pictures on to the game's tick and the game goes on, Step goes a picture at
  a time, Rec goes back for real and records from there. A picture counts only while the core still knows that checksum.
- Real seeks run 24 ticks a frame (was 240): each seek frame's picture is kept too; about the same speed (the ticks cost the time).
- Checked (hidden): Home went to tick 0 with no load, F11 stepped 1-2-3, F4 ran the pictures on (video frames match the ticks), Rec
  from a viewed tick 142 went back once (3.5 s) and recorded from 142; ctest 241/241.

GRAPHICS CARDS WITH SMALL TEXTURE LIMITS (2026-12-03, branch `gpu-texture-limits` from CE main f9004311, worktree ..\skate3-ce-edit-skater,
  CE bug-fix side session; a tester's last_run.log (Intel UHD 620, playtest 219781) ended before the first frame with no reason; user:
  "make it dynamically work where it knows how much it can handles so a higher end machine doesnt miss out").
- The renderer reads the device's plain and update-after-bind sampled-image limits (log line TEXTURE_LIMITS). Plain limit >= the map's
  fixed layout (16,458; every NVIDIA / AMD card): plain sets, unchanged. Below it, with more update-after-bind room: the map's texture
  set and the UI's image table come from update-after-bind pools. The map's frame block (dynamic UBO) moved to map_layout's set 1 for
  that (map.frag / map.vert `set = 1, binding = 0`). Too small either way: a readable reason instead of a silent close.
- The playtest log now has std::cerr lines (the windowed exe's stderr had no descriptor) and the message box gives run_viewer's reason;
  config.ini `msaa = 0` reads as off.
- Checked: build + ctest 239/239; hidden `--validation` runs (plain / forced 200 with update-after-bind / forced 8300 per-map / forced 200
  without) on test folder build 114505: 0 validation messages, same picture, the error case logs its reason. NOT checked: a real
  low-limit card; the UHD 620's real update-after-bind limits (unknown; the next tester log's TEXTURE_LIMITS line says). research/TEXTURE_LIMITS.md.
- State: committed on `gpu-texture-limits` and merged into CE local main (not pushed); build-dist playtest not rebuilt.

TAS PAGE CLOSE + THE MOUSE OVER HOST SCREENS (2026-12-03, branch `tas-ui-mouse` from CE main 1d6b114a, worktree ..\skate3-ce-tas; the
  user's hand test: "clicking close after pressing f7 the menu just gets stuck also anytime its rendering and custom ui element the mouse
  needs to be enabled"; then "do it quickly ... simple fixes so dont worry about testing too much").
- Close / Esc / F7 on the F7 page left it drawn: ui::Canvas keeps its last drawing and the host only runs TasScreen::frame while the
  screen is open or a TAS run is on. The screen now clears when it closes with no run, and main.cpp calls `tas_screen.idle()` on frames
  it does not run it (the bar no longer stays frozen over a menu either).
- The cursor: Custom Logos' Mouse Lock (on by default) locked and hid it on a click unless a menu was up, and the TAS screen did not
  count. `PauseMenuHost::host_overlay_mouse` (beside `host_overlay`; main.cpp sets it to the TAS page / editor or the Realistic Mod's
  window being up) now counts as a menu in main.cpp's mouse block; the Advanced Editor was already counted (replay_active).
  `--tas-trace` logs "TAS mouse at frame N: free / gameplay".
- Checked: build\game Release builds, ctest. NOT checked in a window with a real mouse (hidden runs cannot lock a cursor).
- State: committed on `tas-ui-mouse`, NOT merged (the CE main session merges and rebuilds the playtest).

SWAP SKATER KEEPS STACKED RINGS / NECKLACES / TATTOOS (2026-12-03, branch `swap-skater-stacks` from CE main ed071251, worktree
  ..\skate3-ce-edit-skater, CE bug-fix side session for the CE main session; user to the main session: "pull anything uncommitted/
  unmerged from any branch ... merge it all build playtest").
- The Swap Skater half of `edit-skater-no-import` 005bda5a (the Import Skater row removal went into main with 43886919), ported onto
  today's create_skater.cpp: a setup file carries a host text after the portrait (older files read with none):
  `CasSession::saved_host_text`, `record_text(record, host)`, `swap_in(record, host)` (rewrites record.txt), `find_record(record,
  host)`. `apply_host_overlay` / `host_overlay_text` are the code ensure_loaded used, now shared, and they carry the stacked tattoos
  of 2e2070b9 too (the zones' own tattoo stamps + "tattoo" lines; the extra tattoos only while the zone's own tattoo is the
  record's). research/SKATER_SETUPS.md.
- Checked: skater_setups_tests (host round trip, older layout, find_record by host) and cas_dlc_tests (setup text with 3 rings /
  2 necklaces, older setup with one, shop colour, swap_in restores and rewrites record.txt, reload keeps them, an older setup clears
  them; a setup with its own upper tattoo + 2 stacked: swapped in, host text, reload, not worn under another own tattoo). NOT done:
  saving / swapping setups in the game by hand.
- State: committed on `swap-skater-stacks`, NOT merged or pushed (the CE main session merges). `edit-skater-no-import` is then fully
  superseded.

COMMUNITY EDITION: SKATE 3 CPP SPAWN FIXES PULLED IN (2026-12-03, CE bug-fix side session; branch `bugfix-nov30`; user: "Leaving
  edit skater sometimes spawns U in the sky, Also skating around the game doesn't save your position, also the university spawn is
  wrong it should be back a bit facing the stairs ... Do all this on skate cpp then repull the changes into the S3CE fork").
- skate 3 cpp main 73f14711 (branch spawn-fixes f523bdcf; research/SPAWN_FIXES.md) merged in. Conflicts: main.cpp (the Edit Skater
  capture comment: cpp's; deck_viewer_main: CE's demo / preview / Skate 2 config / Export Assets kept, cpp's last-position start-map
  swap after them, CE's --demo-play / --demo-verify / --demo-record added to its exclusions), this file (CE's, this entry added).
- Brings: Edit Skater return upright on the ground (AdjustSpawnPosition ray), last position kept (<profile>\last-position.txt,
  University / Downtown / Industrial), University starts at the TU3-measured spot (308.682, 74.088, -438.965, yaw -63.29).

Latest checkpoint (2026-12-01, BETTER PARTY PLAY, Claude side session for the coordinator, uncommitted): Party Play+ renamed and extended
into Better Party Play (built-in mod, id `party-play-plus` / config `party_play_plus` kept). Installed in G:\Skate 3 recomp\Skate 3 CE GPU
Limit (skate 3.exe SHA E2DDEB2D...0E46, sce-build.json rewritten without a BOM: a BOM made the launcher say "Unsupported executable build.", config.ini comment); rollback skate 3.exe / gamedata\sce-build.json /
gamedata\config.ini `.before-better-party-play`. Not checked in game (no boot). Nothing committed.
- Setup (assets/src/pause_submenus.cpp PartyPlayScreen::extra_pages, viewer/examples/pause_menu_host.hpp): after the location the same
  box shows Select difficulty (Easy / Normal / Hardcore = Play Mode physics for the party; user's choice), for a 1-Up Select round (All
  Rounds + Round 1..N from StartLocationRotation), Cutscenes (On / Off), on the location page's picker with its label rewritten each frame
  (sync_party_page_title). B steps back a page, picks kept; the difficulty saved in local/mod-data/party-play-plus/storage.txt.
  User follow-up: Cutscenes moved to the mod's page (Game Settings > Mods > Better Party Play, builtin_mods.cpp PartyPlayPlus toggle,
  same storage file, read at party start: PauseMenuHost::party_cutscenes_on). The 3-2-1 is now removed inside Host::tick in the
  update that starts it (the HUD had drawn "3" for a frame), main.cpp shows GO! via take_countdown_skip; Host::held() keeps the
  skater still through setup_run / countdown / setup_round (1-Up pins only at its start, so after a reset he could roll).
  GO! ROOT CAUSE: hudcountdown's mcNumber GO frame is labelled "English" (FELanguage.GetLanguage); the port answered "english" and labels
  match exactly, so GO never showed in any countdown. hud_countdown.cpp now capitalizes. The 3-2-1 timer is set to 0.5 s (GO! held, skater
  held), then the run. Pause menu Create tab gets Edit Skaters (MyCareerTeam; pause_menu_host set_party_edit_skater); the
  CAS trip keeps --party-* args (stripped in the set, restored by saved_arguments) so Finish returns to the event. Start opens the "#Party Play" pause menu in every event with the mod (1-Up disables it all game).
  Round reset (user: only worked on the ground): the restart walked the whole setup (~800 updates, intro included) while the
  skater kept going; Host::begin_fast_reset now snaps him to his turn's start at once and runs the setup at 8x (timers expired,
  NIS skipped) until play: Spot Battle 792 -> 40 updates, 1-Up 144 -> 15, one placement (party_spawn_tests).
  Carried to the party scene as --party-physics / --party-round / --party-cutscenes.
- tools/deck_viewer/party_play_tweaks.hpp (new): 3-2-1 removed (the StartCountdown timer expired), LB + D-pad Up round reset (1-Up
  retry_turn, else restartchallenge), 1-Up round choice (with_round), solo 1-Up / round limit (follow_rounds + new
  ChallengeRuntime::set_var): the graph ends a lone player's game for want of a second competitor; the host carries the rounds on.
- Triple spawn ROOT CAUSE: the graphs' turn setup moves players in steps (all to the wait spot, active to the start, Spot Battle / HoM's
  countdown repeats it on a 0.5 s timer, SetPlayer per player); the port's one skater made each a visible respawn (user log: three
  Teleporting 702 per turn). Host::place_shown merges a setup's moves into one placement (settle 40 updates / fade-in / run start).
- Checks: tools/deck_viewer/party_play_tweaks_tests.cpp (lab graphs: skip, restart, retry, rounds, solo All Rounds / each round, duo
  chosen round, duo All Rounds = retail) and party_spawn_tests.cpp (the real Host: spawns per turn 3,2,2 -> 1,1,1 solo, 6,4,4 -> 1 duo;
  cutscenes off; solo 1-Up runs), built by build/better-party-play/*.cmd: ALL PASSED. Game build build-better-party-play.log: 0 errors.
- Not done / not checked: in game; S.K.A.T.E. solo still ends at once (TU3's graph; not in the request); the older Lua Better Party Play
  in skate3-clean-replays (1.4.1) is a separate, earlier line.

Latest checkpoint (2026-11-30, camera parity: manual sharp turns, Claude side session, uncommitted): research/CAMERA.md "Manual sharp turns". tools/deck_viewer/main.cpp now publishes IsInManual (Processed2720 != 0, TU3 State+60) and TU3's four steering words to the camera; tests/camera_rig_tests.cpp pins it. The rig itself matches TU3. Install (2026-11-30): built in the CE tree, build/playtest Release target skate3_deck_viewer (exit 0, build-camera-parity.log), copied to G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (sha256 1B1347B7...64C7, sce-build.json updated). Rollbacks: skate 3.exe.before-camera-parity (= the previous build e07b21be, the fog-night/glow-additive build) and gamedata\sce-build.json.before-camera-parity. Same tree, so the fog-night, neon, glare cards, glow painter, GPU limit and Switch HUD changes are all still in. The game was running during the install (the old exe was renamed, not killed); the new build loads on the next launch.

HANDOFF.md: READ THIS FIRST. Shared by Codex and Claude (format version 1). Trimmed 2026-11-29: old, finished entries are one-line footnotes at the bottom.

HOW THIS FILE WORKS
- One root HANDOFF.md for every agent; no Claude-only copy. New entries go at the TOP of "ENTRIES, NEWEST FIRST" below: a CAPS heading line

  (WHAT, then date, branch, worktree, session and the user's words in brackets), then "- " bullets: what was done, what was checked, what is
  NOT checked or open, and the commit / merged / pushed state. Link research/ and docs/ instead of copying proof in here.
- Keep an entry in full only while it is current: open or unfinished work, something waiting on the user, or the latest state of a live area.
  When it is finished and merged, cut it to ONE footnote line at the bottom (title, date, commit + line range, doc path, "open:" if anything is
  left) and remove the full text. Never remove an entry without that pointer. Leave other sessions' entries as they wrote them.
- Old text: a footnote's `<hash> L<from>-<to>` is a line range of HANDOFF.md at that commit:
  `git show <hash>:HANDOFF.md | sed -n '<from>,<to>p'` (PowerShell: `git show <hash>:HANDOFF.md | Select-Object -Skip <from-1> -First <count>`).
  8c13399c is the file before the first trim (2026-11-29, 10459 lines, every entry back to 2026-10-27). A later trim adds footnotes with its own hash.
- A full hand-over (stopping a task, or running out of context) uses the v1 shape: a header block `Format version: 1` / `Updated:` / `Updated by:` /
  `Checkpoint:`, then 1 Active task and user instructions, 2 Repository and working tree, 3 Implemented state and evidence, 4 Validation and
  reproduction, 5 Open problems and failed checks, 6 Next actions in order. Replace stale state with the real current state; do not copy an old
  chat prompt over newer work. Stable preferences go in PROJECT_MEMORY.md, findings and proof in research/. The rules for every session: AGENTS.md.

LIVE AREAS (as of 2026-11-30; the latest entry for each is in full below; GitHub main is 95d45cab (the 2026-11-30 bug fixes on 5540d78c), then this list's status fix; playtest 689175 from main a7da661d)
- Custom maps / Blender: CUSTOM MAPS DRAWN FAST (nearest first, LODs, Map Picture camera; pushed), then MAP
  PACKS, BLENDER LIGHTS, SESSION SPOTS (pushed). The base design is a footnote.
- Skater XL maps: SKATER XL GRIND SPLINES, SKATER XL MAPS: ONLY THE LINKED FOLDERS (both pushed). The first version is a footnote.
- Skate 3.exe icon: fixed and pushed; checked in playtest 770888 (RT_GROUP_ICON in the exe) (SKATE 3.EXE ICON).
- Online: COMMUNITY EDITION: BUG TESTING ROUND 2, then ONLINE FIXES + CUSTOM CHALLENGES ONLINE (all pushed). Older online work is footnoted; research/ONLINE.md.
- Edit Skater / cosmetics: EDIT SKATER: MULTI-SELECT RINGS AND NECKLACES, CUSTOM COSMETICS MESHES: FEMALE CLOTHING ... CE_WOMEN MOD, then
  EDIT SKATER: UNDERSHIRT PICKER ... TAKE A TOP OFF, COSMETIC BUILDER, the 2026-11-28 EDIT SKATER / COSMETICS block (all pushed).
  research/modding/CUSTOM_COSMETICS.md.
- Launcher: LAUNCHER PLAY TIME (pushed as c716ff45), LAUNCHER CLEANUP (pushed), then COSMETIC BUILDER FITS
  THE WINDOW (pushed); the two-exe game folder is in
  SKATE 3 CPP SYNC. launcher/README.md.
- Skate 1 (San Vanelona 2007): SKATE 1 FROM THE DISC IMAGE (pushed): ISO setup in the launcher, teleports, own colour grade; then
  Drifty's SKATE 1 LODS + BACK-FACE CULLING (eaa97ba0, end of this file).
- Skate 2 (New San Van): SKATE 2 MAP: SKATE 2'S COLOUR GRADE + TERRAIN + SUN + FOG / SKY (pushed): per-area
  colour cubes, terrain, sun map, fog and sky; Locations "New San Van" with headers. research/SKATE2_WORLD.md.
- Replay Editor: REPLAY EDITOR REWORK (merged into main 6d94c8e0 and pushed 2026-12-02): the normal (retail) editor first, the Advanced
  Editor from its menu (replay_editor = advanced opens it first), projects (.s3replay) and Render Video through the demo renderer;
  its Graphics tab (the Graphics Overhaul per edit, Render Video's supersampling / MSAA / 16x textures / motion blur).
  research/REPLAY_STUDIO.md.
- Mods: DEBUG CAMERA TOGGLE, DRIFTY'S feature/ce-mods-nov26 MERGED (pushed); then WATER SHADER OFF + DEBUG CAMERA WITHOUT THE MOD
  (59f76ae7, merged into main with EVERYTHING MERGED + PLAYTEST). Media Controls, Neon Indicators, custom cosmetics are footnotes.
- Camera / clock: NO BIG-AIR SLOW MOTION (pushed).
- Bug fixes 2026-11-30 (Quit Session confirm, Challenge Options icon, spectating, Mods > Other + MSAA, F10 last run, HUD Colours gaps): BUG FIXES OF
  2026-11-30, merged into main ee07d35e, pushed; in playtest 689175.
- GPU load / performance: PERFORMANCE MODE, then GPU LOAD: FRAME FEATURE VARIANTS (76aa22d1; in playtest 689175), merged with
  Drifty's OPTIMIZE PASS + GPU LIMIT TOGGLE (eaa97ba0, end of this file): one depth pre-pass slot, see the MERGE OF DRIFTY'S GPU-LOAD
  WORK entry. research/PERFORMANCE.md 8-9.
- Neon / lamps (Drifty, eaa97ba0): NEON SIGNS KEEP THEIR BRIGHTNESS AT NIGHT, UNIVERSITY LAMPS REMOVED + GLOW PAINTER LAMP BULBS.
- Video Settings rows: FPS Counter, Colour Grade (Drifty's COLOUR GRADE TOGGLE, end of this file), Performance Mode.
- Water: THE OCEAN (pushed with the above), then WATER SHADER OFF + DEBUG CAMERA WITHOUT THE MOD. research/WATER.md 7c.
- Cheat codes: ONION (pushed); TU3's codes are in research/CHEAT_CODES.md.
- Playtest builds: made by the CE main session (tools/make_playtest.py, docs/TEST_FOLDER.md; layout in SKATE 3 CPP SYNC); older build entries are footnotes.
- Entries below that say "not pushed" / "not merged" (online, cosmetics, launcher, Drifty merge, Skate 1, Skate 2, cosmetics meshes, rings multi-select, Skater XL grinds, Performance Mode, the ocean, frame feature variants, bug fixes 2026-11-30, Skate 1 / 2 / marquee items, the backpack and item codes, the replay editor rework, no story / max board sales, Drifty's DLC link and Glow Painter paint) are out of date: everything up to the 2026-12-02 merge of Drifty's 4a4a49ba is pushed.

ENTRIES, NEWEST FIRST

LIGHTING FIXES: SKATE 1 / 2 DYNAMIC LIGHTING + ONE SAN VAN LIST (2026-12-04, branch `lighting-fixes` from main 4fb1112d, worktree
skate3-ce-blender-challenges, ce-mods-a; user: "dynamic lighting on skate 1 and 2 map have weird lighting issues, also small bug why is san
val listed twice get rid of san vanelona (skate.)"). Details: research/SKATE1_WORLD.md 4b, research/SKATE2_WORLD.md 3g.
- San Van twice: Drifty's Skate 1 Spot Battles merge (97f827a4) added a second Skate 1 Locations entry, "San Vanelona (Skate.)" (its 16
  free-skate starts); main.cpp no longer adds it. "San Van" (34 places) stays (assets::skate1_free_skate_starts is now unused).
- Cause: map.frag host_dynamic took the baked sun shadow and sky occlusion from the RAW rgb of the lightmap texture; Skate 1 / 2 pack four
  surfaces' grey lightmaps in its channels (the material's channel selects its own), so other surfaces' shadows showed (streaks, smudges).
  And these worlds draw at world exposure 1 with lightmaps 1.5..3 x Skate 3's, so the Skate 3-scale live light made Skate 1 half as bright.
- Fix: a FLAG_SKATE2_LIGHTMAP material gives Dynamic Lighting its decoded `lightmap` x host_foreign_baked_scale k (Skate 1 0.7, Skate 2
  0.33 = 0.45 / the game's sunlit ground, measured in the lit path), and the live light comes back / k (baked_scale_live). Skate 3 and
  custom-map pixels: k = 1, unchanged. Skate 1 also gets its own sun (it had University's): assets::read_skate1_sun (rendering `default`
  LightPosition 0.798, 0.444, 0.408) -> debug_viewer skate1_sun -> world_sun() / FrameParams::world_sun (log SKATE1_SUN, A/B
  SKATE3_SKATE1_SUN=0). district_check: --skate1-attrib prints array fields; --skate1-near / --skate2-near ... `normals`.
- Checked (hidden, Easy, scratch profile; scratchpad light_shots.ps1): Skate 1 Cathedral plaza and Skate 2 Old Town, two views each, DL off /
  on: on now matches off (the tower's baked shadow back, no blotches or smudges, same brightness); University DL on = main's exe, 0 px
  (paused); logs: no "San Vanelona (Skate.)" list, SKATE1_WORLD 34 teleports. host_graphics_check: new Skate 2 shadow / brightness model
  (reads the shader's constants). ctest 239/239. Committed 91a5af40 on `lighting-fixes`; main 979fc62e merged in as 70cf10f5 (user: "Merge it"), ctest 239/239; CE main fast-forwards main.
- NOT checked: the user's exact spots (a Skate 1 indoor pool, an Old Town street); night / custom-sky Dynamic Lighting on these maps.
  Skate 2's sunlit streets are near-white with Dynamic Lighting OFF too (its PostFX auto exposure / eExposure layer is not ported,
  SKATE2_WORLD.md 3b); Dynamic Lighting now keeps that brightness instead of its own darker level.

EVERYTHING MERGED + PLAYTEST (2026-12-03 evening, CE main session; user: "pull anything uncommitted/unmerged from any branch or
upstream on GitHub into here drifty should have some Shi about the skate 2 dlc maps so, merge it all build playtest")
- GitHub fetched (both remotes): CE origin/main = c7aeaa44 (nothing new); skate3-cpp GitHub main 87fde5f4 (Drifty's 1 Dec score parity /
  manual camera / clean bonus HUD) is already in CE in content (re-applied by his fork's 28a6a5e0, merged 2026-12-02). NO Skate 2 DLC map
  work is on GitHub in either repo: Drifty's branch below includes `skate2_party_play.hpp` (Skate 2 Spot Battles), which was never
  committed. It is still only on his PC.
- Merged into main (worktree ..\skate3-ce-merge-dec03, branch merge-spot-battle, then main fast-forwarded to 5bcc3f4b):
  - c9f64c9f Drifty's origin/fix/ce-spot-battle-picker-layer (27 Nov): Skate 1 local Spot Battles in Party Play (skate1_challenges.*,
    skate1_party_play.hpp; district_check --skate1-spot-battles on the user's Skate_1.iso: 26 local battles, none unresolved) and
    A skips a Party Play cutscene. Kept from main: the Skate 1 world code (the loader adapted to main's visit_skate1_world) and Better
    Party Play's cutscenes / 3-2-1 / LB + D-pad Up (his toggles, hud_changed and restart combo dropped). Added
    PartyPlayScreen::Location::arrival_heading, which his code uses but never declared.
  - febaf05d realistic-mod (Realistic Mod), 59f76ae7 optimization (Water Shader off, Debug Camera without the mod), a5adb10b
    swap-skater-stacks (Swap Skater setups keep stacked rings / necklaces / tattoos; the port of edit-skater-no-import, recorded as
    merged with -s ours in 5bcc3f4b).
- Checked on the merge: build\game Release clean, ctest 239/239, launcher pytest 188.
- Not merged: cosmetic-builder's two uncommitted tool changes (assets/tools/cosmetics_tool.cpp `skater` export,
  tools/blender/cosmetic_garments.py `workspace`): the CE mods C session (local_5a3b49cb) commits them only on the user's word in that
  session. Left out on purpose: skate 3 cpp pop-hunt (research only) and render-pass-dump (dev only, not for main).
- Playtest: build-dist\playtest = build 840503 (SHA-256 D1266C4C...46E5) from main 5bcc3f4b; hidden smoke run of its exe clean
  (exit 0, glow paint University 7 lights, Realistic Mod listed and off, spawn on board).
- NOT pushed (27 commits ahead of GitHub c7aeaa44). For a push: push_check against both private\online and private\tas.

REALISTIC MOD: SKATER XL-STYLE PHYSICS SLIDERS, MANUAL CATCH, FLICK-SPEED TRICKS (2026-12-03, branch `realistic-mod`, worktree
..\skate3-ce-realistic, side session of the CE main session; MERGED INTO CE MAIN 2026-12-05 with Krinsher's tunables + values, user:
"merge it into main", not pushed; user: "make a full skatexl mod style physics sliders including
manual catch, grind maginitisation animation speed controller with the ability to set it so that the speed of the flick effects, have all
this packed into a new mod called realistic mod", "add anything else as a toggle or slider you think could make the game more realistic
towards a sxl style game but keep the flickit system no 2 analog stick bullshit")
- docs/MODDING.md "Realistic Mod" (players), research/modding/REALISTIC_MOD.md (design, every hook, measurements, test switches).
- KRINSHER'S TUNABLES (user, 2026-12-03 evening: "this was a realistic mod a dude names krinsher make sure you credit him in the readme
  for his work add all his sliders and toggles in tunables ... only use this for names"; his Cheat Engine table Reflipped, Krinsher &
  matt, RPCS3): 126 of his Tunables-group sliders / switches, names his, values the TU3 data's. List: include/skate3/realistic_tunables.inc
  (X-macro) -> RealisticTuning::tunes, text form k.<key>, storage / preset files k.<key>. Window: Tunables tab (groups as chips, sections,
  scroll, values in the game's numbers); pad: Pad Settings > Krinsher's Tunables. Hooks: main.cpp realistic_krinsher (grind HostTuning,
  trajectory cones, plants, off-board, wipeout->s) + realistic_jump (pop heights) + realistic_ground (frictions, push, slope speed, pump) +
  the per-frame camera / look block; GraphSkater (flip speed, spin, pump, grind twist, tweak blends, clip rates via
  PlaybackContext::host_play_rate, arms). What each is and what was left out: REALISTIC_MOD.md "Krinsher's tunables". Credits: README.md
  "Credits", docs/MODDING.md "Krinsher's Tunables". --realistic accepts k.<key>=<game number>; RT lines carry " com x y z".
  Checked: identity (mod off / mod on at stock = the stock exe's per-tick hashes), ctest 241/241, hidden-run measurements in
  REALISTIC_MOD.md; test folder clone .TESTING BUILDS\Skate 3 Community Edition - Realistic = build 952994. Committed with the values below on realistic-mod (2026-12-05, after febaf05d).
- KRINSHER'S VALUES (user, 2026-12-04: "could you copy his like values over too yk"): his table's Ctrl+R hotkeys (Realistic; Ctrl+N =
  Vanilla) and Ctrl+R switches, as the third built-in preset "Krinsher Realistic" (realistic_mod.cpp; percentage sliders 100 %). His
  number as it is where his Vanilla = the port's stock / the same kind of number, his change (stock x R / V) where the port's slider is
  another scale; stand-ins Bail timer 120 (his 9999), Camera Shake Multiplier 5 (x75), Jog Speed 4 (his jog button); General friction
  slow stock (Vanilla 0). Ranges widened: Back/Frontflips -10..20 (his -4), Bail timer to 120, Pedestrians to 20 (his 18).
  --realistic accepts preset=<built-in name>. Table: REALISTIC_MOD.md "Krinsher's values"; docs/MODDING.md, README.md credit.
  The worktree moved to .CLAUDE WORKSPACES\skate3-ce-realistic (2026-12-04): build\game and build\playtest re-configured there.
  Checked: ctest 238/238 (mods_builtin + realistic_screen load it), 24 hidden runs stock vs the preset (REALISTIC_MOD.md), the test
  folder .TESTING BUILDS\Skate 3 Community Edition - Realistic refreshed = build 649573 (a hidden start applies the preset). Committed a7b6174b on realistic-mod (user: "Commit it"),
  main a07fdfc3 merged into the branch (2b400d0d; docs/MODDING.md mod-table row only), build clean, ctest 243/243
  (-E world_query_candidate), then merged --no-ff into CE main on the user's "merge it into main" (2026-12-05). Not pushed;
  build-dist\playtest not rebuilt. Worktree + branch kept.
- New built-in mod `realistic-mod` / config `realistic_mod` (off by default): include/skate3/realistic_tuning.hpp (the tuning, stock
  defaults, its text form), modding/src/realistic_mod.cpp (request, presets), builtin_mods.cpp RealisticMod (Game Settings > Mods >
  Realistic Mod: Physics / Tricks & Catch / Grinds / Assists / Camera / Presets, values shown as "85 %").
- main.cpp realistic_sync (top of control_tick) / realistic_apply: the player's objects only, each value from a stock copy. Hooks:
  DeckLab::set_realistic (gravity words, pop), PhysicsAirTrajectory::set_gravity_scale, Processed2648 sites, the player's ground
  settings (push, top speed, rolling friction, manual wobble, straighten, auto push; kept across surface swaps), GraphSkater::set_realistic (carve,
  air spin via AirReckoningSettings::host_spin_scale, trick rate via SkaterAnimation::host_trick_rate in the air, Manual Catch via
  MotionHost::host_manual_catch), ka::Settings::host_auto_heading, grind lock distance + GrindAirAdjust reach, SlideStock materials,
  wipeout bad-landing scale / deck error, CameraRig::set_host_framing + FOV.
- Presets (user, later the same day: "Does the mod support preset files, if not it should add that then just based off your knowledge
  aim to make a realistic base setting and have a preset that's skate 3s default both built in"): built in Realistic (the mod's base:
  what it starts with) and Skate 3 Default (stock); preset files in local/mod-data/realistic-mod/presets/<name>.txt (percentages,
  on / off, hand-editable), Save New Preset / Saved Preset / Load Preset on the page. The earlier Skater XL / Lite / Heavy / Floaty
  presets are gone. Realistic measured against stock (REALISTIC_MOD.md "Realistic base"): ollie 0.81 m / 36 air ticks (stock 0.96 m /
  44), push cap 7.23 m/s (8.50), coasting loses 0.23 m/s2 (0.35), clip_ride 1 WipeoutGround (3); the stock-scripted handrail ollie
  (rail1923_side178) no longer locks onto the rail (75 % pop + 60 % magnetism): a Realistic grind needs a truer line. ctest
  mods_builtin drives the presets page (built-in, a dropped-in file, Load, Save New Preset through the text popup); full ctest
  240/240 on the presets build (build-8).
- Settings window (user, later still: "a custom UI popup would be better like the advanced replay editor or tas tool, rework it, add a
  save and load button too"): tools/deck_viewer/realistic_screen.{hpp,cpp} (Advanced Editor kit, right-hand panel over the running
  game, tabs, sliders / switches, Presets with Load / Save / Delete / Folder and a name box), F12 or the mod page's Open Settings Window;
  the page = Open Settings Window + Pad Settings (the old list pages). Link: modding::realistic_control(). ctest realistic_screen (22
  checks) + mods_builtin; captured in the Realistic test folder's exe (build 496239) in DownTown with the user's skater (tabs, a preset
  saved through the name box, opened from the page); full ctest 241/241. REALISTIC_MOD.md "The settings window".
- Manual Catch = TU3's own held-flick states (T_Kickflip.xml Cyc1..Quad / Out1..4) without their TimeToLand auto-catch: let the stick
  go to catch; held through the landing = a bail. Kick / heel flips and their nollie versions (the only hold states TU3 has).
- Demos / TAS: header `set realistic <text>` (no line = stock) + `set realistic_changes <tick>=<text>|...` for changes mid-run
  (History::set_setting); a playback / TAS run uses the file's, never the PC's. Online (signed in or in a game): always stock.
- Test switches: --realistic "k=v,...", --realistic-later TICK "...", --realistic-trace (RT / RTC lines). Scripts: the session notes
  folder ce-realistic-tools\.
- Checked (build\game Release of the worktree; hidden, muted runs; research/modding/REALISTIC_MOD.md "Measurements"; scripts in the
  session notes folder ce-realistic-tools): ctest 240/240 (build-6; new checks in mods_builtin: the page driven through the real Mods
  movie, demo_file_tests: a history's changed set line, board_ollie_tests --smoke on the game's board-v4: gravity x1.5 + pop x2 = rise
  x2.007). MOD OFF = UNCHANGED: per-tick state hashes of the TU3 real-run pad tu3-20261123-174137 and ride_ollie_kickflip equal to the
  stock exe (the skate3-ce-tas build of eddee1b7) in Easy, Normal and Hardcore, with the mod off and with it on at stock values. Every
  slider has a measured effect (pop, gravity, push, top speed, rolling friction, carve, air spin, trick speed, board weight, Manual
  Catch, grind magnetism, landing tolerance, auto revert, powerslide, manual wobble, camera; Normal / Hardcore too). ctest 240/240 again on
  the final build (build-7); the identity rerun on it holds. TAS: a run with the mod on,
  saved, reopened in new processes (PC mod off; a conflicting --realistic): 545 ticks, no desync.
- Test folder: skate 3 community edition\.TESTING BUILDS\Skate 3 Community Edition - Realistic (now build 496239 with the settings
  window, SHA-256 273117F5...; before it 992607 with the presets, SHA-256 C687903D...DDAE; hidden smoke run of its exe with only --mod realistic-mod=on and a scratch profile: loaded, the Realistic
  base applied from tick 0, an ollie of 0.82 m, exit 0, nothing written to the folder). The mod is off in its config.ini: switch it on
  in Game Settings > Mods.
- NOT checked / open: nothing tried by hand with a controller (feel, the page with a pad, Manual Catch timing by a person); a slow
  human flick (scripted flicks always score full speed: only the fast side of Flick Sets Trick Speed measured); a demo recorded from a
  scripted --script-realtime run does not verify from tick 0 in this harness, with the mod off and with the stock exe too (pre-existing,
  not the mod; follow-up); Manual Catch covers kick / heel flips (nollie too) only (TU3's only hold states); the rail-holding grind forces
  are stock (Grind Magnetism = lock reach + air assist); online is always stock (no handshake possible on the Rust port's protocol).

TAS TOOLS MOD: SEALED CORE, TAS RUNS, GRAPH EDITOR, PARTY PLAY (2026-12-03, branch `tas-tools`, worktree ..\skate3-ce-tas, side session of the
CE main session; COMMITTED ecb30265, main 28dd8ce9 merged in, MERGED INTO MAIN by fast-forward on the user's "merge this into main",
NOT PUSHED; user: "its gonna make a mod that can be shared, you can pack the code into the exe but make some part of the code
rely on a crucial like rsa key or summit that is only distrubted in the mod ... a complete TAS tooling saving being able to do a run and then go back
and tweak with a graph editor and being able to slow the game down and stitch inputs", "assume btw the source code is going to public so the
encryption of the tas tooling must be able to be seen but without the rsa key its impossible to use", "make sure the tas files can be saved and
loaded", "these tas tools also need to work in like party play too as this is going to be used to figure out like perfect scores")
- docs/TAS.md (players, the lock, developers), research/TAS.md (decisions, measurements), docs/MODDING.md "TAS mods".
- The lock: tas/ (core_abi.h, seal.* AES-256-GCM via bcrypt, memory_module.* in-memory DLL loader, core_loader.*, tas_screen.*, tools/tas_tool.cpp).
  The core's source and key are OUTSIDE this repo (skate 3 cpp\private\tas, configure with -DSKATE3_TAS_PRIVATE_DIR); the repo holds
  tas/sealed/tas_core.sealed only. Without the private folder the committed sealed file is built in. The core has no C++ exceptions (a module
  mapped from memory cannot throw: research/TAS.md).
- Game: tools/deck_viewer/tas_host.hpp + `==== TAS ====` blocks in main.cpp (TAS runs = a header-only demo's run + --tas; F7 / F4 / F11 / PgUp /
  PgDn / Insert / Home; rewind = reload + unseen re-run; Party Play: the party on tick 30, ready screens answered on their tick, standings in the
  checksum and the bar), viewer/examples/pause_menu_host.hpp `host_overlay`. The editor has a graph and a TABLE view (Tab; user: "it would also
  be nice to actually be able to type like in a table the inputs per tick"): cells typed through assets::TextEdit + the window's key queue
  (the editor turns the queue on while it is open, which also keeps the dev viewer's own Esc / keys off).
- Launcher: backend/tas.py (type `tas`: key check, key id, sync into gamedata\tas), tests/test_tas.py. tools/make_tas_mod.py packs the mod
  (its output holds the key: never commit it). Built mod: (CE clone) build-dist\Distributable mods\TAS Tools.sce (key id ae511c1a89689b7c;
  moved there from the TAS worktree on the user's word, git-ignored).
- Checked (build\game Release in the worktree): ctest 240/240 (tas_lock_tests, tas_sealed_core_opens, tas_core_private new); launcher pytest 188.
  Hidden runs: free skate record / save / replay 1359 ticks, reopened in a new process, edits / undo / branch / stitch / export (the exported demo
  verifies), off-board walking 2886 ticks, Party Play Spot Battle ots_univ_01_ol solo 2828 ticks: all replay with no desync. A demo video:
  build\tas_tools_demo.mp4 (sent to the user).
- NOT done / not checked: online and career challenges (ChallengeBridge runs per frame); Party Play with several players; a real mouse and
  keyboard; another PC. Test folder: (CE clone) .TESTING BUILDS\Skate 3 Community Edition - TAS, build 909014, the TAS mod installed and
  switched on in its launcher (gamedata\tas\tas-tools); hidden smoke run from it: key found, record / table edit / save / replay, no desync.
- Secret scan (key hex / bytes and the private source's lines over every file git sees): no key; two shared boilerplate lines only.
- With main's SPAWN FIXES merged in: a played demo / TAS run no longer writes `last-position.txt` (keep_last_position && !demo_play_path),
  else a TAS session moved the player's next cold start. Checked on the merge: build\game ctest 240/240, launcher pytest 188, a TAS run
  (clip_long, 966 ticks incl. off-board) recorded and replayed with no desync, no last-position file written.
- Party Play "on megapark" (user): the stadium MegaPark has no Party Play event in the game data; shown at Danny Way's Mega Compound
  (ots_dwmc_01_ol, score 762, replayed exactly). Wispp's code: full access, no licence question (user, 2026-12-03).
- For a push: run push_check (no key, no private source); TAS Tools.sce stays out of every repo (it holds the key).

WATER SHADER OFF + DEBUG CAMERA WITHOUT THE MOD (2026-12-03, branch `optimization` (fast-forwarded to main 28dd8ce9 first),
worktree skate3-ce-blender-challenges, ce-mods-a; user: "Can you make it so the water shader can be completely turned off and it
used retail while in graphics overhaul, also can you make it so you don't need the graphics mod on when you want to debug cam")
- Water Shader (Graphics Overhaul 1.12.0, Water page's first row; Water Quality's Off before Low): off, every water is the game's
  own with the rest of the overhaul on (Live Reflections too): no planar block / ripples / ocean / caustics, ocean.reflection back,
  the water programs on their own cube maps (map.frag: host_water.x bit 128 keeps s3_host_live_reflect off on water_surface),
  no planar reflection passes, no distant water sets. HostGraphics::water_shader -> HostLighting::Water::shader; `water_shader`
  in the mod's storage and presets (optional in a preset). research/WATER.md 7c "Water Shader", docs/MODDING.md.
- Debug Camera is the game's own: Control Settings > Debug Camera (main.cpp, ModManager::set_control_rows, listed with every mod
  off), config.ini `debug_camera` (save_setting; the existing [dev] key), F2 and D-pad Left + RS (manual_cam.hpp toggle_chord, read
  in main.cpp; the mod's frame() no longer reads it). The mod keeps HostGraphics::debug_camera only for its editors (Lamp Editor /
  Glow Painter). An On saved in the mod's storage is handed over once (assets::carry_debug_camera_setting) and its key removed.
  research/modding/MOD_SYSTEM.md, docs/MODDING.md "Debug Camera".
- Checked (build\game Release): ctest 237/237 (mods_builtin: Water Shader row and save, Water Quality Off past Ultra, the game's
  Debug Camera row with the overhaul off, the old setting handed over once; manual_cam_step: the chord). Industrial pier shots
  (scratchpad water_off_shots.ps1): Water Shader off draws the retail sea (with only Live Reflections on besides, the frame equals
  the overhaul-off frame: 0.001% of pixels, one 20 px spot); water on, paused, = main's exe 0 px. Hidden run with
  --mod graphics-overhaul=off --debug-camera-test: DEBUG_CAMERA on, spawn on board.
- NOT checked: the rows by hand in the game, the pad chord on a real controller (only its unit test), pools / fountains with
  Water Shader off (same switch as the sea's, not shot).
- Committed 59f76ae7 on `optimization` on the user's word ("Commit it"); merged into main by the CE main session (EVERYTHING
  MERGED + PLAYTEST).

PAINTED LIGHTS PACKED IN SKATE 3.EXE + NO SESSION MARKER IN CHALLENGES (2026-12-02 night, CE main session; user: "erm driftys street
lights still dont work", "the set marker when spawn in online is great but it sets it at the start of every challenge too, remove it
setting anndd disable both set and teleport buttons when in a challenge and clear the marker if somehow the user has managed to bug it
and set one")
- Lights: the user updates by copying the two exes, so 176b3073's loose gamedata\mods\graphics-overhaul\glow-paint never reached the
  user's folder (log: "glow paint University: 0 painted light(s)"). tools/playtest_files.txt now packs modding/data/glow-paint/** (+~0.8 MB
  exe); it unpacks into gamedata\cache\files, the working folder. builtin_mods.cpp shipped_glow_paint(): modding/data/glow-paint under
  the working folder first (playtest, or a dev run from the checkout), else <exe>/mods/... make_playtest.py removes 279052's loose copy.
- Session marker (main.cpp marker_challenge / marker_step, replaces 02763387's start marks): while an online / Party Play round, a
  mission or a ChallengeBridge challenge runs, no challenge sets or clears the marker (start marks, repositionMarker, SetSessionMarker /
  ClearSessionMarker requests are drained and logged "ignored"), set / use are refused, the LB quick menu's Place / Go To Marker rows
  are off (phone list can_place_marker / can_use_marker), the player's pre-challenge marker stays, and one that appears during the
  challenge is cleared ("MARKER cleared: it was set during a challenge"). Party Play's LB + D-pad Up reset is separate (unchanged).
- Checked (build\game Release, hidden): free skate --marker-test 20,50 places at tick 21; --party-play ots_univ_01_ol:player
  --marker-test 200,300: "QUICK_MENU marker rows off", "the Party Play round's start ignored", "set refused". ctest 237/237.
  NOT run: an online round (same code path), the clear-a-bugged-marker branch (no way to set one now).

PLAYTEST SHIPS DRIFTY'S PAINTED LIGHTS (2026-12-02 night, CE main session; user: "does this have driftys lights in it?", then "Yes, fix it")
- Drifty's 3dfb9fc8 ships modding/data/glow-paint/*.s3glow (5 maps, 53.5 MB) by a post-build copy next to the dev exe
  (mods/graphics-overhaul/glow-paint); tools/make_playtest.py copied only skate 3.exe, so playtests had the Glow Painter but no paint.
- tools/make_playtest.py copy_glow_paint: every refresh puts them in gamedata\mods\graphics-overhaul\glow-paint (stale files go;
  the testers' zip carries them, ~0.8 MB compressed). The exe does not grow.
- modding/src/builtin_mods.cpp shipped_glow_paint(): <exe>/gamedata/mods/graphics-overhaul/glow-paint when that folder exists, else
  <exe>/mods/... (dev build). The player's own paint (local/mod-data/graphics-overhaul/glow-paint) still wins. New log line on each
  map: "MOD graphics-overhaul: glow paint <district>: N painted light(s)".
- Not handled: a folder rebuilt by the launcher from the two bare exes (bundled_game) gets no paint back.

EDIT SKATER: SEVERAL TATTOOS, CUSTOM TATTOOS (DROP A PNG), NO TATTOO SCALE LIMIT; CROP-TOP TATTOO, TOPLESS BARE TORSO BY GENDER
(2026-12-03, branch `cosmetics-filter`, worktree ..\skate3-ce-cosmetics-filter; UNCOMMITTED; user: "the skin exposed on the crop tops don't
allow custom tattoos on the stomach/back area, taking your shirt off when female puts the male arms on", then "allow multi tattoo, like I
can with cosmetics, also allow a person while on tattoo editor to just be able to drag a png in and it then be a tattoo you can use that
shows up in the list, remove the scale limit too that skate 3 has")
- Crop tops: the bare skin a shaped top leaves (OuterTorsoSkin) takes the upper tattoo, pack meshes carry the base's second UV (build
  version 4). Topless: the bare torso follows the record's gender (Correct swaps a wrong one); the user's male-arms case not reproduced.
- Tattoos: one per zone stays the retail one (SKATER.P); the others in Record::tattoos (record.txt). The list toggles (A on / off at the
  picked region, X Adjust, remove entry = all at the region), Accept returns to the list, Tattoo Categories got B Back (clothes back on).
  Custom Tattoos category = the Custom Logos pictures; a picture dropped in the tattoo screens opens it there. No scale limit on tattoos.
  Drawing: other tattoos are earlier stamp lines of the part in the profile text (older builds online keep the zone's own); the part's
  tattoo ink chart (kind 16 / bank word 15, multiplies as cacstamp_skin does) and pictures' colour chart (kind 17 / word 19), map.frag
  s3_decal_grad (generator bridge). research/CREATE_A_SKATER.md "Several tattoos, Custom Tattoos, no scale limit".
- Checks: ctest 237/237 (tattoo chart, profile-text order, record.txt round trip, decal bridge); hidden runs multi1..3 (notes section 24):
  two tribal + a dropped PNG on her, X re-adjust, Back out and in. Not done: the worn tick (the tattoo grid has no status icon), Swap
  Skater setups carry the zone's own tattoo only, lower-body tattoos not run (same code). Picture build/multi_tattoo.png.

EDIT SKATER: MIKE'S BACKPACK DRAWN AS CLOTH AND FITTED, PROP ALIASES + ITEM CODES (CTRL+C IN DEVELOPER MODE), WRIST ITEMS MULTI-SELECT
(2026-12-02 evening, branch `cosmetics-filter`, worktree ..\skate3-ce-cosmetics-filter; COMMITTED a1952ee4, merged with main 6d94c8e0 as
646d975e and main fast-forwarded on the user's "Commit and merge" (full build, ctest 236/236, launcher pytest 178 on the merge); NOT pushed
by this session (the CE main session pushes); user: "this is
actually a bug from retail with this backpack but fix it in ours so it looks right", "do the strap too but i was on about how it looks
shiny", "it still looks off rendered i think like normals", "expose the cigerette and blackpack by name in the custom cosmetics then allow
any of the skate 1-2 or marquee available with the right code", "make wrist items available for multiselect", "if you have dev mode enabled
you can press ctrl c with the keybind showing in the top left and it copys the code ... make it like the item you have hovered over")
- Backpack: its part file runs "default_skin" with Mike's arm material (environment map, an RGB normal map): drawn with "default_cloth",
  no environment map, cloth gloss 34, the normal map repacked for Skate 3's packing; fitted when the skater is put together
  (assets::fit_marquee_backpack: bag 12 mm off the back, strap wrapped 6 mm off the worn top, reweighted, body-shape targets). Woman in a
  tee: strap 34 -> 13 mm off on median, bag 22 -> 12 mm. research/CREATE_A_SKATER.md "Marquee items"; photos sent (build/backpack_*.png).
- Custom cosmetics: aliases `cigarette`, `backpack`, category `props`; any Skate 1 / 2 / marquee item by its code `0x<model>:0x<variant>`
  (pack reader, launcher check and the Cosmetic Builder's Model box split it); such an item lists under Custom Cosmetics. Found by the
  test: add_foreign_parts made a hidden game row of the pack material, so a pack item on a foreign / marquee model never listed: fixed.
  research/modding/CUSTOM_COSMETICS.md "Marquee props and item codes", docs/MODDING.md "Item codes".
- Developer mode: the launcher passes --developer-mode; Edit Skater's item lists show a Ctrl+C keycap at the top left, Ctrl+C copies the
  highlighted entry's code ("Copied <code> <name>" for 4 s); menu-input action copy_code for hidden runs.
- Wrist Items toggle like rings / necklaces / props (two watches of the same wrist sit on top of each other).
- Checked: full build, ctest 235/235, launcher pytest 165 (run without QT_QPA_PLATFORM=offscreen: the builder fit test fails offscreen
  only); hidden Edit Skater run: hint + copy (Cuz Pop Can's code), two wrist items ticked and worn. Test folder `.TESTING BUILDS\Skate 3
  Community Edition - Cosmetics Filter` = build 379513 (launcher rebuilt). NOT checked: Ctrl+C with a real keyboard, a pack item on a
  marquee / Skate 2 model in game, the backpack under a hoodie.

REPLAY EDITOR REWORK: KEYFRAMES, MOUSE + KEYBOARD, CAMERAS, FX PACKS, EXPORT (2026-11-30, branch `replay-editor-rework` from main 1e33d6c7,
worktree ..\skate3-ce-replay-editor, side session of the CE main session; user: "this is now going to be the session for reworking the
replay editor, firstly anything you implement you should be able to do with a keyboard and mouse in replay editor, i want u to be able to
keyframe properly, custom camera support like the mod for skater xl has where you can add custom effects loaded from fx packs as a mod,
implement anything you think would be good in a modern replay editor")
- User, later the same day: "can we have a complete implementation of the normal skate 3 replay editor and then have this as the
  advanced editor, can we make so theres like a recording project that packs the demo in and the project along with the cool shi and
  have a button thats the render that uses the demo render shi". Done: the normal editor is the FE screen again; its menu's first row
  "Advanced Editor" opens StudioScreen over it on the same recording (EditorScreen::set_suppressed), "Normal Editor" goes back.
  Projects: replay/studio bundle.hpp (.s3replay: manifest with the edit, clip.s3demo = the ride from the demo in the editor or this
  run's history over the recording's ticks, the used FX packs' files); Open unpacks to <projects>\.open\, loads the ride (Load Demo's
  path, same map) and applies the edit. Render Video: the ride as a demo, the Render Video settings, a headless copy with
  --render-edit (studio_play::EditRender: camera and look from the demo's own track, the clock at the speed track; --render-fx-dir).
  Quick Export (in-game, no sound) kept.
- User, later again: "allow toggle of graphics overhaul in this and have all the graphics overhaul settings even add stuff in that
  realistically tanks frame rate but is fine for rendering if we want it to look better". Done: the Advanced Editor's Graphics tab
  (replay/studio graphics.hpp, saved in the edit as "graphics"): Overhaul Game's / Off / On with every Graphics Overhaul setting
  (lighting, shadows, reflections, AO, sun / lamp kelvin, the mod's skies with rotation / brightness / sky lighting, lamps, bloom, fog,
  season, skin, surface detail, neon, refinements), shown live while the editor is open (studio_play::GraphicsOverride: the game's
  own back on leaving) and in Render Video's copy (EditRender::graphics); a project carries its sky. Render Video quality:
  supersampling 2-4x (--render-supersample), MSAA up to 8x (--msaa), 16x texture filtering (--anisotropy, new renderer Option
  max_anisotropy), motion blur 4-32 exposures with a shutter angle (--render-motion-blur); studio::FrameBlender averages in linear
  light. research/REPLAY_STUDIO.md section 7.
- Checked (Graphics tab): replay_studio_tests (graphics JSON, blur / size plans, FrameBlender averages) pass; hidden runs SHUTDOWN clean, 0
  validation: runG1 (Graphics tab, On, Dynamic Lighting, a test .hdr sky from the skies folder decoded and lighting the scene, Fog
  Heavy, project saved with "graphics" and sky/<file>), runG2 (Best Quality + the sky, Render Video 640x360 30 fps: the copy drew
  1280x720, 32 renders a frame, MSAA 8, 16x textures, its sky ready before the first frame; 89 frames + AAC, motion blur visible).
  FOUND: the render copy's re-run "differs from tick 0" in these scripted hidden runs (also in the earlier runB / runB2), so the
  recorded camera did not show the re-run's skater; an edit without camera / shake keys now renders through the demo's own camera.
  NOT checked: by hand; 3x / 4x supersampling at 1080p+ (memory); the drift itself (not looked into).
- User, later still: "need to be able to trim a clip, also you cant disable a effect once youve turned it on". Done (Advanced Editor):
  the trim's ends always on the ruler to drag (before, they showed only after I / O), Set In / Set Out / Clear Trim in the transport;
  FX clips switch off / on without deleting (FxClip::enabled, "enabled": false in the edit; M, the FX tab's lit preset buttons and its
  "Effects at" list, the clip's menu); an FX clip's start / end at the playhead ([ / ], Start Here / End Here). The normal editor
  trims as retail (LB + sticks). research/REPLAY_STUDIO.md section 1.
- Checked (trim / FX switches): replay_studio_tests pass (a switched-off clip weighs 0, "enabled": false round trip); hidden run runT1
  SHUTDOWN clean, 0 validation: FX tab, Black & White added at 0 s (picture grey, button lit, "Effects at" On), its button clicked again
  (picture in colour, clip grey "(off)"), M (on again), 1 s + ] (clip 0 to 1 s), the trim's out end dragged from the end of the ruler
  and its in end from the start (2.13 to 13.25 s, the playhead following), Set Out (3.13 s), M (off), Ctrl+S (the project's edit: in
  2.133, out 3.133, the clip 0..1 "enabled": false), Clear Trim. NOT checked: by hand; the "Effects at" X and the clip menu's new rows.
- Committed as 5c0da77f (user: "commit it at this point but i got more to do"). Round 5, user: "good fishey (no limit on zoom
  basically) bottom limit 10", "pitch and roll", "trip clips with shifting timeline", "save replay files". Done: FOV
  10..170; the Fisheye a lens (the picture keeps its vertical field, the corners see further, black past 82 degrees: a round
  fisheye at 170); Pitch on every camera kind, Roll +-180; Ripple (R, on): the timeline is the trimmed clip and shifts when the
  trim changes; the timeline's zoom held at last (set_recording reset it every frame); the normal editor's Save Replay / Load Replay
  over .s3replay projects, which now carry its take (take.txt). research/REPLAY_STUDIO.md section 1 "Round 5".
- User then: "all those things i said were for the non advanced editor", "the trim is not the normal one, make it so when it trims
  it shrinks the timeline, while you at it make the length thing actually report the length of the clip with seconds". Done in the
  normal editor: zoom from 10 mm (Drifty's unlocked range on main), a fisheye under 24 mm (all of it at 10), in the editor and its Render Video;
  roll LB / RB, pitch LT / RT while a camera is edited; the timeline bar shows the trim alone (the whole take while LB is held);
  "Estimated Video Length: 6.77 seconds". research/REPLAY_EDITOR.md, its last section.
- Checked (normal editor): build clean; hidden runN1 (pad only, SHUTDOWN clean, 0 validation): A; LB + left stick, LB + right stick
  (heads 0.384..0.786; while LB was held the bar showed the whole take, "12.4 seconds"; let go, the trimmed clip filled the bar,
  "Estimated Video Length: 6.77 seconds"); A, A (Follow camera edit); D-pad left held: "Zoom 10 mm", the render at 148 degrees,
  a round-edged fisheye; RB held: roll 0.40 rad; RT held: pitch 0.21 -> 1.00 rad; A: kept after the commit. NOT checked: by hand;
  a long lens; Render Video of a fisheye / rolled take; Free and Tripod pitch; the help pages (retail, they do not list LB / RB / LT / RT).
- Round 5 committed on the user's word ("Yes, commit it") on branch `replay-editor-rework` after 5c0da77f (4231ac36).
- User 2026-12-02: "merge this into main please". Main (43886919, 42 commits on) merged into the branch: conflicts in HANDOFF.md,
  docs/MODDING.md, renderer CMakeLists (replay_fx.frag + map_depth.frag), vk_renderer.cpp (checkpoint(23) after the lens pass, then the
  replay look), editor_screen.cpp zoom (Drifty's 3b0f6bb1 unlocked 10 mm .. kReplayLensMax: kept, with the fisheye's half steps under
  24 mm and tilt_view), main.cpp (--msaa's msaa_asked + --anisotropy; config lines), playtest_config.hpp (replay_editor + main's keys),
  pause_menu_host.hpp, debug_viewer.hpp: both sides kept. Checked on the merge: full build clean, ctest 235/235, hidden runM1 (the normal
  editor as runN1: trim bar, 10 mm fisheye, roll 0.40, pitch 1.01) and runS1 (Save / Load Replay, the trim back), validation 0.
- Checked (round 5): build clean (/W4 /WX); replay_studio_tests pass (orbit / tripod / game pitch, a tilted pose keyed back, FOV
  10..170, lens_render_fov). Hidden runs (SHUTDOWN clean, 0 validation each): runL1 (wheel to 170, X held: roll 0.54 rad, the
  slider 30.9); runL3 (Fisheye 0.94 at 170 / 124 / 90 / 66: a round picture, then a full-frame fisheye with dark corners, then a
  gentle one; the middle soft when strong); runR1 (the in end dragged to 3.48 s: the view eased to 3.23 + 13.87 s, the ruler 0:00
  at the in point; the out end to 14.07: the view 10.93 s; R off / on; the in end dragged past the left edge: scrolled to 0, the
  view back at the clip's start); runS1 (the normal editor, pad only: A, LB + stick (start head 0.37), X > Save Replay (the ride
  499 frames + take.txt in replay-...s3replay), X > Load Replay > the first: the ride reloaded and the take back, heads 0.3717..1).
  NOT checked: by hand; Render Video of a fisheye edit (its headless copy uses the same camera / look code); the Advanced Editor
  opening a project saved from the normal editor.
- replay/studio (new): the model (keys at any time with their own ease, six camera kinds blended through each other, cuts, shake,
  speed ramps, a keyed look, FX clips, FX packs, the edit file, undo) and StudioScreen (own UI in the FE font: timeline with Camera /
  Shake / Speed / Look / FX lanes, inspector Camera / Look / FX / Cameras, help, right-click menus, save / load, copy / paste, export).
  EditorHost::studio_frame plays the recording through it (config.ini `replay_editor = normal | advanced`,
  `--advanced-replay-editor`).
- Mouse: Win32Window::mouse(), DebugViewer::mouse_input() (pointer in UI units, buttons, the frame's wheel / right-drag).
- Renderer: replay_fx.frag (FrameParams::replay_fx, set_replay_fx / set_replay_fx_textures): lens, colour, film, LUT, overlay, frame.
- FX packs: `replay_fx` mods (launcher/backend/replay_fx.py synced into gamedata\replay_fx; game --replay-fx-dir, playtest layout
  passes it; edits in gamedata\replay-edits, videos in gamedata\videos). Example: launcher/examples/example_replay_fx. docs/MODDING.md
  "Replay FX packs".
- Quick Export (Ctrl+E): the trim at 24 / 30 / 60 fps, speed ramps as more frames, scene without UI (set_offline_render), no sound.
  Render Video (Ctrl+R): demo renderer with sound (checked: 640x360 30 fps, 508 frames, AAC sound, from a reopened project).
- Checked: ctest-style `skate3_replay_studio_tests` passes; launcher tests test_replay_fx + cosmetics + mods (60) pass; hidden runs
  (build\game Release, University, Easy, clip_ride.txt, SKATE3_STUDIO_INPUT scripts) all SHUTDOWN clean, 0 validation: keys / modes /
  playback, FX presets (B&W, VX 4:3 fisheye, the example pack's camcorder overlay and .cube LUT), exposure slider key, key drag, box
  select, copy / paste, undo / redo, speed key by double-click and drag (35 %), in / out, save / new / load, context menu.
- NOT checked: by hand with a real mouse / pad; the full ctest; the playtest build; Export Video's file played back (see the entry's
  later lines). Open: export has no sound; Head cam uses hips + 0.72 m; no DOF focus.
- Other session's overlap: bugfix-nov30 (..\skate3-ce-edit-skater) changes replay/CMakeLists.txt, pause_menu_host.hpp, main.cpp.

DLC LINK: EVERY DLC CAREER CHALLENGE OPEN, PARTY PLAY DLC LISTS CLEANED (2026-12-02, CE tree branch dlc-link merged into local main, Claude side session; user: "can u link all my dlcs and all the dlc 1ups and spot battles and stuff")
- Findings and proof: research/WORLDS.md section 4 (closed "DLC challenges"). The 9 packs were already loaded (catalogue 95 DLC challenges,
  all 7 DLC worlds in Challenge Map > Locations, career = retail progression Lua, so the DLC chains are retail's). Never opened by any
  career action: DLC 1-Ups, Dominations, Spot Battles, S.K.A.T.E., free-skate locations; DLC Own the Spots only by discovery.
- tools/deck_viewer/dlc_link.hpp + main.cpp (after RetailCareer::begin): config.ini `dlc_challenges_all` (default on) opens the 35 shipped DLC
  career challenges (photos, films, contests, demos, Dominations, Own the Lots, Own the Spots) at career load; completion stays retail's.
  Opened challenges land in the save's available list. 1-Ups only with a Competitors list: the 4 DLC 1-Ups have none (online / party
  type; played solo they end at round 1), so DLC 1-Ups, Spot Battles and S.K.A.T.E. are played in Party Play (already listed there).
- party_play_host.hpp: the 4 Danny Way's Greatest Hits battles (world dist_dannywaydlc, shipped in no pack, no start) are left out of the
  Party Play lists instead of being rows that cannot travel. The 22 dwgh challenges stay unplayable (no stream in any pack).
- Tools: skate3_progression_run --complete-reachable (career reach sweep), skate3_retail_catalog_check --list-dlc.
- Checks (build/playtest Release): game build build-dlc-link.log exit 0; ctest dlc_link_challenges (new: 35 of 35 complete on the retail
  progression, 0 script errors), playtest_config_exposure, playtest_layout, other_settings: 4/4 passed. skate3_challenge_bridge_check --all:
  every DLC photo / film / contest / demo / Own the Spot / Own the Lot ends Owned or Killed. NOT checked in game (no boot).
- Installed into G:\Skate 3 recomp\Skate 3 CE GPU Limit: skate 3.exe sha256 f8c40135...ccd2, gamedata\sce-build.json updated (CRLF, no BOM).
  Rollback: skate 3.exe.before-dlc-link, gamedata\sce-build.json.before-dlc-link. Not pushed.

PARTY PLAY: 1 S SPAWN HOLD AFTER A ROUND RESET (2026-12-01, party-reset-spawn-hold merged to local main 2952d890, Claude side session) ["make the reset instant but make it wait a while before the timer starts and then gets skipped"]
- party_play_tweaks.hpp: kGoHoldSeconds 0.5 / kResetSpawnHoldSeconds 1.0; fast_forward(rt, keep) spares the skipped countdown timer. party_play_host.hpp: begin_fast_reset arms the longer hold; held() keeps the skater still through the countdown.
- Checked: party_play_tweaks_tests (build/better-party-play) ALL PASSED, 60 updates of hold after a reset in Spot Battle, Hall of Meat and 1-Up (S.K.A.T.E. has no countdown). Not checked in game.
- Installed into G:\Skate 3 recomp\Skate 3 CE GPU Limit (includes the board light 3d10c2ed), sha256 cf845d02...8fce. Rollback: *.before-reset-delay. Not pushed.

COMMUNITY EDITION: SKATE 2 + SKATE 1 ITEMS IN EDIT SKATER, AND THE Y FILTER (2026-11-30 / 12-01, branch `cosmetics-filter` from main 5540d78c, worktree
..\skate3-ce-cosmetics-filter; session started by the CE main session; COMMITTED 6d4c6ce2 AND MERGED INTO LOCAL MAIN 2026-12-02 (with local main bc0eeef8 and
Drifty's fork main 15398f3b), NOT PUSHED; user: "pack all that push this to main and rebuild playtest, make sure to pull any changes to either skate 3 cpp
or this fork"; earlier: "make it implement all of the skate 2 and skate 1
make a filter popup that uses the same like bg that the settings page does that lets you toggle off types so you can just show skate 3/2/1 or only custom
cosmetics make the filter show up when pressing Y on the controller"). research/CREATE_A_SKATER.md "Items from Skate 2 and Skate 1, and the Y filter";
docs/MODDING.md; notes `ce-cosmetics-filter.md` (state, the run recipe) and `ce-cosmetics-filter-skate1-mesh.md` in the session notes folder.
- MARQUEE ITEMS (2026-12-02; user: "your gonna add all of marquee from skate 3 too ... rendering the photos for these ... the custom shi like the
  cigerettes and backpacks"; "The cigarette offset will need moving btw"): every marquee character's clothes and props from Skate 3's own marquee.big,
  a fifth source **Marquee** (CosmeticSource::marquee, marker 0x534D, online bit 4, badge MQ): 303 items of 63 characters, a **Props** row in
  Accessories (the Equipment slot, multi-select: phone, cameras, can, cigarette, cup, bottle, pen, Mike's backpack and crowbar, bolt cutter, horn ...).
  Every part moved onto Skate 3's skeleton (`marquee_rebind`): the cigarette sits at the skater's lips, the hand props (skinned to RIGHT_PROP, a joint
  Skate 3's skater lacks) ride the right hand with TU3's grips (`skate3_clip_bank_list --hold`). z_legend (Isaac Clarke, the Dead Space cheat
  character) left out: its "backpack" is his suit's spine. Marquee decks (one atlas for deck, trucks and wheels) laid out as Skate 3's
  deck map (`marquee_deck_texture`: same spot on each deck, grip / underside by layer, turned when the graphic runs the other way).
  267 pictures rendered by the game's picture tool into assets/art/marquee_cas_icons (MQ_ resources; small items pictured alone and
  grown about their middle, `grown_for_picture`); `--cosmetic-thumbnail-retail` no longer grows on a set reload. Then (user: "stuff
  doesn't fit especially like hats", "these three look wrong") hats and cuts put on Skate 3's head from their character's own
  (`fit_marquee_headwear`: moved as one by the skulls' difference, pushed smoothly 5 mm clear where they cover the skull); the women's
  items pictured as their own primed run (`render_skate1_icons.py --prime`; the first woman's item had shown the man). Big Black's tee
  and jeans are cut for his body (12.4 / 10.5 cm past Skate 3's body, its loosest 6.1 / 3.0): a narrowing was tried and taken out,
  the user to decide. Test build 870437 (full build, ctest 233/233). Then the user's list of eight: hats moved as one piece first and
  shrunk to Skate 3's caps' stand-off (1.5 cm); multi-layer tops (the pro's own tee inside the jacket / hoodie) fitted with layers
  moving together (`fit_garment_layered`), a hidden or hanging-out under layer dropped (`drop_hidden_layers`), the head's neck flap
  trimmed under a marquee top; men's marquee shorts fitted over Skate 3's legs and reweighted (Jason Dill's knees). Test build 998089
  (full build, ctest 233/233). research/
  CREATE_A_SKATER.md "Marquee items". NOT checked: a prop on a woman, the props while riding, online with a marquee item in a real
  session. Found at the merge: checked_profile_text refused "without" masks above 3, so a skater wearing marquee items (bit 4) would have
  gone online as the stock skater; masks 1..7 now pass (online_net_tests "marquee masks").
- Done: Skate 2's and Skate 1's own createacharacter.big (config.ini skate2_data / skate1_data, read in place, nothing converted) merged into the cas_db
  (assets/foreign_cosmetics.{hpp,cpp}, cosmetic_source.hpp, PartDb::add_foreign_parts, Part::source, marked model ids 0x5332 / 0x5331): 3044 Skate 2 and 1737
  Skate 1 part rows (tops, pants, shoes, hats, hair, glasses, necklaces, rings, wrist items, socks, board parts; never the body skins). Skate 1 part meshes read
  through a Skate 1 branch of read_cas_part_geometry (tRMeshData 0x00EB0000). Skate 2's own pictures and names; Skate 1's names from english.big, its pictures
  rendered in this game and built into the exe (below). Y on a part list opens "Filter Items" (Game Settings' own movie as a host screen over Edit Skater): Skate 3 / Skate 2 / Skate 1 /
  Custom Cosmetics On / Off, live lists, saved as config.ini cosmetics_sources; "Y Filter" on the button strip.
- User asks of 2026-12-01, done: (a) items Skate 3 has no list for go where they make sense: Skate 1's 6 belts = a new "Belts" list at the end of Accessories (HOST
  option 121, filter f_belts, a Remove Item entry, recolourable, colour slot 21, saved in SKATER.P); (b) every Skate 2 / Skate 1 tile carries a small "S2" / "S1" badge
  where a DLC item's icon is, as a custom item has its S3CE mark. User 2026-12-01: "if you just gonna type S1 or S2 just use skate 3s normal font" and "make the font
  smaller thats a little big": the badge is the two letters typed in the movie's own Futura bitmap font (CreateSkaterScreen::shape_override over the movie's font atlas,
  CreateSkaterScreen::game_item_badges), light blue, about half the DLC glyph box high.
- Packaged-exe fix (12-01): main() opened the part data (launch_player_skater) before run_viewer applied --config, so skate2_data / skate1_data were not set yet and
  only Skate 3's parts loaded; main now reads --config's two keys into SKATE2_DATA / SKATE1_DATA first (tools/deck_viewer/main.cpp, before launch_player_skater).
  Start-up cost of both games ~1.8 s (FOREIGN_CAS lines: Skate 2 ~1.1 s, Skate 1 ~0.65 s); a missing game just leaves its items out.
- Review (Opus, 2026-12-01, the user asked to double check the work done on Sonnet): two filter bugs fixed. The filter emptied Body Mods' lists (Skate 3
  items only) when Skate 3 was off, and config.ini kept that: `update_parts_list` now filters only a list holding items of more than one source
  (`CreateSkaterScreen::list_sources_`), Y and its hint only there. A saved filter that shows no source with items falls back to every source at load.
  After it: the 10 CAS ctests pass (foreign_cosmetics, cas_dlc_tests, custom_cosmetics, skater_setups_tests, cas_*); the full ctest was not re-run.
- Hair (user 2026-12-01: "have you done the hair and shi skate 1/2", then "just modify the texture at runtime so its desaturated so that you can recolor it"):
  Skate 3's Hair screen is a Style selector + Color row. Skate 2's 58 cuts were already in; Skate 1's 20 (10 styles, each with its cut for under a hat) are added:
  one entry per style (its blonde map made grey at run time, the cut-out moved from the diffuse alpha to the alpha map Skate 3's hair reads), coloured by the Color
  row; names "Afro (Skate 1)" / Skate 3's style names for Skate 2's; a hat swaps to the same game's hat cut, same colour. The Y filter applies to the item grids
  only, not to the selectors. Neither game has facial hair; heads / eyes / body skins stay Skate 3's.
- Checked: full build + ctest 233/233 (2026-12-01 evening, after the Skate 1 look / icons / online / Swap Skater work) with SKATE1_DATA + SKATE2_DATA set (foreign_cosmetics_tests: every part file and texture in the archives, a part of every slot
  reads; cas_dlc_tests, custom_cosmetics, skater_setups_tests, no_new_private_reads 0 new). Hidden runs (--hidden --mute-audio, scratch profile): the popup, the lists
  with each source on / off, Skate 2 tee / cap / shoes / glasses / necklace / deck, Skate 1 tee / shorts (legs + matte) / watch / belts, a Skate 2 cap saved with Finish
  and read back from SKATER.P, the S2 / S1 badges, and the PACKAGED test-folder exe printing both FOREIGN_CAS lines with only --config naming the games.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Cosmetics Filter` (build 220681, 2026-12-01 evening: the Skate 1 look and fit fixes, the built-in Skate 1
  pictures, online / Swap Skater; skate 3.exe 71.8 MB; its gamedata\config.ini already names skate2_data / skate1_data; Y in Edit Skater's item grids opens the
  filter). The packaged exe was smoke-run hidden (both FOREIGN_CAS lines, clean shutdown); make_test_folder ran with --no-addon-install and the add-on zip
  beside the test folders was put back (53AAE4F9...). Video (3 min, hidden runs + ffmpeg, captioned): every Skate 2 / Skate 1 list worn once, the filter, the hair; in the session notes folder
  (skate1-skate2-cosmetics-and-filter.mp4 + a 720p copy), sent to the user; the scripts are scratch (vidplan.py / videoruns.py in the session scratchpad).
- Skate 1 look and fit (user 2026-12-01: "fix those issues bar the belt", "skate 1s rendering is shiny and skate 1s hairs shadows look off"; then "pad through
  shape key ... past the fattest", "just turn off the undershirt it doesnt need it", "The jackets are not clean tf it's jagged asf", "1 if it's closer to the
  game"): Skate 1's normal maps repacked for Skate 3's .ag read and its specular map moved into the diffuse alpha Skate 3 reads as gloss (the shine; Skate 1's
  shader source in `skate 1 codebase\Skate 1 Shaders`); the hair cut in the masked list (cut-out shadows, they were solid); Skate 1 hair / hats widened and
  stretched to Skate 3's taller skull (fit_skate1_headwear); Skate 2 / Skate 1 tops padded 6 mm outside Skate 3's undershirt at its fattest, smoothly
  (push_outside: the collar patches); Skate 1 tops / pants / belts take Skate 3's fat / thin morphs (transfer_morphs); Skate 1 tops ask for no undershirt;
  NOT SOLVED: the band of forehead under Skate 1 cuts (Skate 1 painted the hairline on its heads); the user picked a scalp layer, four versions drew dark
  fragments across the forehead, so it is off (add_scalp_layer behind SKATE3_SKATE1_SCALP=1; CREATE_A_SKATER.md says what to try next). A skater
  built with a foreign item by an older exe is built again (custom_cosmetics.cpp foreign_cosmetics_build_version in the .cosmetics.txt stamp). research/CREATE_A_SKATER.md has the measurements.
- Skate 1 item pictures (user 2026-12-01: "render the icons for the skate 1 items using the existing render thing for cosmetics, make sure the graphics overhaul
  is off", then "PNG 128 ... I'm ok with packing these icons directly into the exe ... so ye put it in the repo it's fine"): 1,620 pictures (tops, pants, hats,
  glasses, shoes, decks) taken with --cosmetic-thumbnail-retail, Graphics Overhaul off, 128 px PNGs in assets/art/skate1_cas_icons, packed as RCDATA S1_<name>
  (tools/deck_viewer/CMakeLists.txt), shown by load_foreign_cosmetic_thumbnail; tools/render_skate1_icons.py takes them again. Belts, wrist items, trucks,
  wheels keep the diffuse-map picture.
- Online and Swap Skater (user 2026-12-01: "make sure all these work with the swap skater thing, and online, including with skate 2 items visible to skate 2
  client"): a Skate 2 item goes to a Skate 2 game as it is (its files are that game's own: same cas_db paths, arena ids); a Skate 1 item goes as its slot's
  default part (no Skate 2 game has Skate 1's files; before, the look was not built at all and Skate 2 players saw their default skater); this port's
  players without a game set up draw the sender's "without" parts (new look lines, an older build shows the stock skater for such a skater); Swap
  Skater's preview / swap give an item of a game not set up its slot's default. research/ONLINE.md "Skate 2 and Skate 1 items online".
- 2026-12-01 night (user: "the shapekeys expand thing it doesnt work it looks goofy asf find a better way", "allow in the body mods section to pick which body
  base you want skate 1 2 or 3", "rewrite the shader so it actually does zdepth checks on hair so they dont overlap", "clipping on the arms"):
  (a) FIT: the push for the fattest is gone. foreign_cosmetics `fit_garment`: a Skate 2 / Skate 1 top kept 3 mm outside Skate 3's undershirt + the arms it asks
  for + jeans at the base shape and at each Body Shape end on its own (`fat_fit` / `thin_fit` targets), every body piece asked (the most any needs), a short
  spread; then `transfer_skin_weights` (sleeve points take the arms' weights within 6 cm, others the undershirt's within 3 cm) and the arm under the top
  trimmed away (trim_custom_cosmetic_covered, 5 cm of cover): a Skate 1 loose tee's sleeve showed the top of the arm at its back in the hanging pose.
  Then (user: "Fix the sliver") the push also looks from the body's side: a body point under the middle of a top's face but less than 3 mm inside it
  (the arm poking out between the sleeve's hem points) moves that face's corners out (`pushed_outside`, two passes; unit test "push_outside: a body
  point under the middle of a face"). Then (user: "females tshirts sit like high asf she look like she got shoulder pads") a Skate 2 top
  on Skate 3's body is first brought from Skate 2's bare torso onto Skate 3's (`retarget_garment`, matched by surface; Skate 2's women
  are ~2 cm broader and higher in the shoulder, the men's and every joint match: "INFO BODY"); SKATE3_NO_RETARGET=1 = without.
  foreign_cosmetics_build_version 4 (skaters wearing a foreign item are built again). Then (user: "why are her shoulders pointy bro")
  the fit pushed points behind the top rim of Skate 3's female undershirt (a front panel at the shoulder) as if inside it: a piece whose
  nearest spot is on its open rim no longer pushes (`on_open_edge`; INFO SECTION / INFO FITSTEP in the data test; HOST diagnostics
  SKATE3_NO_FIT / SKATE3_NO_REWEIGHT). foreign_cosmetics_build_version 5.
  (b) BODY: Body Mods > Body Shape > **Body** (Skate 3 / Skate 2 / Skate 1; CasSession::set_body, the body = the head's game, saved with the skater). Skate 2's
  and Skate 1's arms / legs / heads / eyes / bare torsos merged as never-listed body parts; Skate 1's put in Skate 3's words (eight tones `s1:tone<N>` picked from
  the skin colour, its 8 beards = Skate 3's 8 styles, hair colours); Assembler keeps every body pick in the head's game; Skate 1 parts bound with Skate 3's
  joints (its twist joints are oriented up to 180 degrees apart), its skins drawn with the cloth program tinted by the skin colour's hue, Skate 3's face
  sliders / Body Shape copied onto them (their default shape taken out), Skate 3's hair and hats brought down to its skull. Online / Swap Skater: a player
  without that game gets the nearest Skate 3 head; a Skate 2 game gets a Skate 1 body as Skate 3's. The Body Shape screen closes with A (no B, as Skate 3's
  other selector screens). research/CREATE_A_SKATER.md "the body base".
  (c) HAIR: a depth-writing core pass (alpha >= 0.7 opaque) before the two blended passes, which now test depth strictly (docs/rendering/HAIR_COVERAGE.md;
  SKATE3_HAIR_CORE=0 = without it). Cache stamp foreign_cosmetics_build_version 3. The Skate 1 ISO moved to `M:\Skate 3 Modding and saves\ISOs\Skate_1.iso`.
  Checked (2026-12-01 night, hidden runs): full build + ctest 233/233; tops on 4 turns (scratchpad fitprev.py): Skate 2 tee's hem clean, less boxy; the
  Skate 1 loose tee's arm patch then a sliver at the back of its sleeve hem (the sleeve whole without the arm, SKATE3_CAS_SKIP_SLOT=Arm), gone with
  the body-side check from both sides (fit_after8; seven tops as before, no ballooning); green-dyed cuts before / after the hair pass (SKATE3_PREVIEW_HAIR_COLOUR): the moosed-up cut's top solid, the
  far side no longer washing through; the Body row in Edit Skater (Skate 3 -> Skate 2 -> Skate 1, CAS_BODY lines); Skate 1 heads clean / full beard /
  stache and a Skate 2 head on the head camera; a Skate 1 body saved with Finish and sent online on a local Rust 0.3.6 server: 10 without lines (the eyes
  line: a recheck found the stand-in head had none), a port client without Skate 1 built it, the REAL Skate 2 game built it (208 ms) and showed it.
  With the body-side check (final43): full build + ctest 233/233 again. Women's Skate 2 tops without / with retarget_garment (scratchpad
  checks45 / 46, SKATE3_NO_RETARGET): the square, raised shoulders gone on three tees, a hoodie and a leather jacket (now slope like Skate
  3's own women's tee); Skate 2 men's tee / jacket / hoodie a touch less boxy; no clipping. Then the rim rule (scratchpad checks48 /
  49): the women's shoulder tops round again (shoulder_rim.png: raw / 101717 / now), men's tops and the Skate 1 loose tee's sleeve
  unchanged. final51: full build + ctest 233/233. Test folder: build 215096 (packaged smoke clean, both games from ISOs\, its
  config.ini names ISOs\Skate_1.iso / Skate_2.iso); add-on zip put back.
- Checked in the running game (hidden runs): a female skater (gender switch, Skate 2 women's cuts and tees, one worn); the missing-game fallback (a Skate 1 tee
  saved with Finish, restarted without Skate 1: "CAS_RECORD ... not set up ... default part", skater built); the Skate 1 grid's built-in pictures; Swap
  Skater with a Skate 2 cap + Skate 1 tee setup (saved, previewed, swapped in; without Skate 1 the tank top stands in); online on a local Rust 0.3.6 server:
  the REAL Skate 2 game built and showed our skater in the Skate 2 cap (tank top for the Skate 1 tee), a port client without Skate 1 drew the sender's
  without-Skate-1 parts (log). Runs and pictures: research/ONLINE.md "Skate 2 and Skate 1 items online", notes ce-cosmetics-filter.md section 15.
- NOT checked / open: the launcher tests (launcher not touched). Known: the forehead band under Skate 1 cuts (above); Skate 1's belt is not visible under
  Skate 3 jeans (user: fine); every game's body skins (heads, eyes, arms, legs) are not offered.
- A hidden run once pressed Finish and overwrote the clone's private\cas record.txt + custom.* : restored from skate 3 cpp\private\cas (see the notes file); the
  worktree's private is a real folder now.
COMMUNITY EDITION: EDIT SKATER LIGHT, NO STORY, MAX BOARD SALES, NO IMPORT SKATER (2026-12-02, branch `bugfix-nov30` (= main 589d1617 +
these, uncommitted), worktree ..\skate3-ce-edit-skater; user: "rendering of the skater when you exit edit skater should be rendered withe
graphics mod off / also when the graphics mod when on there should be a light in edit skater, / ... remove the story completely dont make it
togglable on ... keep the references tho cause some thing online wise rely on career challenges but no story to play / make everyone allways
be at max board sales", then "import skater is still in this build it needs removing please"). Details: research/BUGFIX_NOV30.md
"Edit Skater light, no story, max board sales".
- Edit Skater light: GraphicsOverhaul::frame sets render::set_host_studio_light(cas_open); vk_renderer.cpp with_studio_light adds one day
  lamp riding with the camera (weight 2 at night .. 0.7 by day). The Finish photo (GameRendererScope) has none: checked with the user's
  sunset sky at -4 EV (set dark before, lit after; the photo unchanged but for pose-timing edge pixels).
- Edit Skater spotlight (after 43886919, uncommitted; user: "tone the light down ... aim for like a cool looking spotlight that just
  shows the player, make it follow the lighting temp of the lamps"): with_studio_light now adds one Blender-style spot (physical, no
  glow) 4.2 m over the skater aimed at him (FrameParams::host_studio_target from debug_viewer.cpp, the posed character in the "cas"
  location), ~16 degree soft cone, 500 W at night .. 200 W by day, the street lamps' colour (Lamp Temperature) and Lamp Brightness.
  Checked: build 600835 with the user's sunset sky: the skater and a pool round his feet lit, the set dark; the photo unchanged.
- No story: main.cpp `kCareerStory = false`: no RetailCareer, every MissionHost in its no-career state (Locations-only Challenge Map, no
  sign-ups), every progression reward granted to each profile (Progression::all_rewards: 175 of 176 on a new profile, 218 of 500 slots).
- Max board sales: save_components.hpp kMaxBoardSales / shown_board_sales (profile Progression tab), PauseMenuOptions::career_progress
  ("finish", 1,000,000 in the crossbar). retail_stats_tests expects it.
- Import Skater: the Edit Skaters row removal of 005bda5a (branch edit-skater-no-import, never merged) applied here for pause_submenus.hpp /
  .cpp, pause_menu_host.hpp and the docs only; that commit's Swap Skater host-text part (stacked rings / necklaces in setups) does not apply
  on today's create_skater.cpp and is NOT in (still only on edit-skater-no-import).
- Checked: full build + ctest 234/234; hidden runs of the test folder: Edit Skater lit under the user's Overhaul sky, the photo unchanged;
  a new profile: no sign-up character out (0 of 23), Challenge Map = Locations only, crossbar 1,000,000 ("You did it!"), skate.Profile
  1,000,000 / 1,000,000 with every milestone; Edit Skaters menu = Edit Skater / Change Name / Swap Skater. One run lost the Vulkan device
  at frame 3 while a full build ran (Overhaul off, nothing new on the GPU); the re-run and two more were clean.
- Export Assets (uncommitted, after merge e8ab44ec; user: "when enabling dev mode add another tab in launcher, its called export assets it
  takes either the aliased shi or these code ... gives you the model as either a glb or obj let them pick"): assets/asset_export.hpp
  export_cas_asset (alias / model name / 0x<model>[:0x<variant>] -> LOD 0 bind-pose mesh + the variant's diffuse; .glb with the PNG
  inside, or .obj + .mtl + _diffuse.png); skate 3.exe --export-asset ITEM glb|obj OUT [--export-report FILE] exits before any window;
  launcher sidebar page Export Assets (developer mode, gui/export_assets_page.py, backend/asset_export.py, tests/test_asset_export.py).
  Checked: launcher pytest 181; exports from the test folder (backpack, the user's code = ai_skater_09__cargo_pants, skateboard, a bad
  code's message), each ~3 s, rendered in Blender 4.2: textured, right way out, OBJ v flipped right.
- Export Assets committed 5ffa8055, local main fast-forwarded; build-dist\playtest rebuilt from it: build 337255 (smoke run clean).
- Item sections (uncommitted; user: "kirky-wrist.sce ... doesnt work when clicking make edit skater photo and i dont see it ... add all
  those like wrist and all the other sections that are missing"): the pack's model AND material were 0x2c7f38170002067e, the VARIANT of
  marquee coach_frank__wristbands (0x534d236f2e5b93ae); custom_cosmetics.cpp resolve now takes a variant id as the model (its model, that
  variant), asset_export the same. Aliases for the lists that had none: wristband, watch_*, bracelet_female, ring_*, necklace_*,
  chain_*, pendant_*, glasses_*, sunglasses_*, undershirt_* (C++ kAliases = launcher MODEL_ALIASES, research table); categories watch,
  bracelet, ring(s), necklace(s), chain, pendant, jewellery, sunglasses, eyewear, undershirt, belt(s). Edit Skater picture bands for
  Jewellery, WristItem, Accessory (main.cpp cosmetic_thumbnail_band). Checked: ctest 237/237, launcher pytest 181, the user's pack
  loads and makes its picture in test folder build 844863.
- Test folder `.TESTING BUILDS\Skate 3 Community Edition - bug fixes`: build 844863 (all of the above). Not in game with a pad.

COMMUNITY EDITION: PICTURES WITHOUT THE GRAPHICS OVERHAUL, FEMALE PREVIEWS, CLOSING NEVER HANGS, NO STUCK SOUNDS AFTER A MAP SWITCH (2026-12-01,
branch `bugfix-nov30`, worktree ..\skate3-ce-edit-skater; user: "rendering a preview should turn off the
custom renderer same with the edit skater photo", "the edit skater/ preview doesnt work if its a female peice of clothing", "the game when
closing just freezes, make sure the game actually handles its closes so it doesnt just hang when you click close", then "the audio bug still
exists with stuck sounds it happens when switching maps")
- Pictures: the Edit Skater photo / Cosmetic Builder Edit Skater pictures draw under `render::GameRendererScope` (host_sky.hpp: default
  lighting, no lamps, no Performance Mode); picture runs start with Graphics Overhaul, Skater Trail and Performance Mode off. Checked: the
  old build's photo with the Overhaul on had its skin scatter on the face / hands; the new one's face and hands match the Overhaul-off photo.
- Female items: a stale live build of the default skater replaced her after the gender reload; dropped now (`cas_reload_revision`). Checked
  with the ce_women pack: skirt and the three top styles previewed on a female skater, the skirt's Edit Skater picture right.
- Closing: the player's close hides the window at once; a renderer with a pipeline compile still running is kept for the process's end and
  the process ends after its output (render/game_closing.hpp); a close during a load is a quit (no error box); 30 s watchdog. Checked: a
  close during a cold start-up compile 51 s -> 0.7 s, exit 0; a close in play 1.4 s with the career save. Not reproduced: a 30-45 s frame
  feature variant at the close (the driver's own cache now answers in ms); same code path.
- Stuck sounds: AEMS patches never released their engine object when their owner went at a map switch (wind, rolling, seams, emitter
  loops ...); `AemsEngineObject` releases it with the patch. Checked: University -> Edit Skater set -> University, 14 live AEMS instances
  carried into the set before, 3 (the engine's utilities) at each scene end now ("AUDIO_ENGINE ..." lines). Not heard by the user.
- Rules in PROJECT_MEMORY.md "Pictures use the game's own renderer; closing never hangs". Notes: research/BUGFIX_NOV30.md (four 2026-12-01
  sections). Test folder `... - bug fixes` = build 137697 (this work, before the merge of main 30f2849c).
- COMMITTED 8308a4be on `bugfix-nov30`, main 30f2849c (the VSync switch) merged into it, main fast-forwarded to the merge (user: "omg merge
  that rn into main"). NOT pushed.
- build-dist\playtest = build 739880 from main bec492a9 (user: "Refresh the playtest"; its own launcher.exe of 19:01, built from
  40986ea2, put back: the worktree's launcher\dist predates the setup wizard removal; hidden smoke start clean, gamedata put back).
- Follow-up (user, with a screenshot of the online pause menu: "it takes the input but it doesnt like update the UI to say yes ... also
  when like canceling the quit overlay it removes the darkening thing"): ChoicePopup runs its intro to IntroComplete on its first update
  (the highlight moves the frame after the press: hidden online run, shots of each frame); Quit Session's confirmation opens over the
  crossbar like Leave / End Challenge (it closed the crossbar first: No brought it back unblurred); the blur is the same before and after
  a B (requested, tint 90/85/81, radius 8). research/BUGFIX_NOV30.md "Confirmation menus act at once". Committed 40f353a3.
- Drifty's work merged (user: "pull down all of driftys recent pushes and merge then merge into main and build playtest", then "driftys
  push was to cpp keep his new shi on here too but pull from the cpp build and merge the changes into here too"): CE origin/gpu-load-dec01
  a66a54ac (score parity / clean landings, Better Party Play tweaks, glow and neon rendering) merged as 4a4b8b1f (conflicts: main.cpp
  globals + pinned test, party_play_host.hpp place_shown: the session marker now raised where a placement is applied, also the deferred
  Better Party Play one); then skate3-cpp GitHub main's c678b358 (score parity rounds: second-tick grade with the touchdown grade kept for
  bounces, score_multiplier) cherry-picked as 6e135300 (Drifty the author; CE's online / party wiring and the SCORE_LANDING print kept,
  duplicate members / --clean-landings parse dropped). Main = 6e135300. NOT merged: origin/fix/ce-spot-battle-picker-layer (27 Nov: Party
  Play cutscene skip, skip / restart controls, Skate 1 local Spot Battle): 10 files / ~30 conflicts with main's Skate 1 disc-image work and
  the newer Better Party Play; left for the user / Drifty. Not built or run here on the user's word (only the playtest build). NOT pushed.
  build-dist\playtest = build 644296 from main 6e135300 (launcher.exe of 40986ea2 kept); hidden smoke start clean (first load 64 s: the
  map shaders changed, a new pipeline cache). (A stopped build had left a 2 MiB truncated `skate 3.exe` in build\playtest that the next
  build counted as linked: the first refresh, 920025, could not start; its exe and the target's link tlogs were deleted and it relinked.)
- 2026-12-02 (user: "drops the new exes in the old folder it doesnt shout incorrect build", then "get on it"): the launcher accepts a
  playtest skate 3.exe by the intact pack it carries (verification.py read_pack_build) and rewrites gamedata\sce-build.json for it;
  research/BUGFIX_NOV30.md "New exes in an old folder". Launcher pytest 161; build-dist\playtest launcher.exe rebuilt (--launcher-only,
  the clone's launcher\.venv; SCEPatchRuntime.dll checked out again), off-screen run in an old-folder copy rewrote the stamp. The
  Discord notes (build-dist\playtest-644296-discord.md) now say replace the two exes. UNCOMMITTED.

COMMUNITY EDITION: VSYNC SWITCH IN MODS > OTHER + NO LAUNCHER SETUP WIZARD (2026-12-01, main, CE main session; user: "why does my game not go
above 240fps even if i press f3 to unlock or set the cap to 0", then "yes add it in the other thing", then "dont worry about a test build do it
straight into the playtest also please remove this when the game doesnt find a gamedata folder like wtf" with a screenshot of the empty
"Skate 3 Community Edition Setup" wizard)
- Cause: Drifty's 3f602641 made config.ini `vsync` default on (FIFO, capped at the monitor's refresh: 240 on a 240 Hz screen); F3 only switches
  the max_fps cap, and nothing in the game or launcher could turn vsync off; old configs had no line.
- VSync row: Game Settings > Mods > Other > "VSync" (after Frame Rate Cap) switches it at once: `VulkanRenderer::set_vsync` marks the swapchain
  dirty and create_swapchain picks FIFO or IMMEDIATE / MAILBOX; `DebugViewer::set_vsync`; a carried renderer takes the next map's choice;
  g_session_config.vsync wins for the maps that follow; the row saves `vsync` to config.ini. A config.ini without `vsync` gets `vsync = on`
  once (as performance_mode), so the launcher's Settings > Game lists it. --hidden runs stay uncapped (the row only saves there).
- Launcher: gui/setup_wizard.py (+ ui/setup_wizard.ui, generated/setupwizardui.py) deleted; main.py opens the main window whatever
  setup_complete says. The game beside the launcher is still adopted (bundled_game.restore + adopt_bundled_game); without one, Settings >
  Game executable picks it.
- Checked: full ctest 234 / 234 (playtest_config_exposure: vsync default, off reads, the added line), launcher pytest 159, hidden run with a
  config lacking vsync (the line added above [mods], clean exit, screenshot). NOT checked: the live switch in a visible window (hidden runs
  never use FIFO), the launcher with no game beside it.
- COMMITTED 40986ea2 on main, NOT pushed. build-dist\playtest = build 127340 from main 40986ea2 (hidden start: `vsync = on` added to its
  config.ini, clean shutdown). No test folder (the user's words).

COMMUNITY EDITION: CHALLENGE STARTS SET THE MARKER + CONFIRMATIONS ACT AT ONCE (2026-12-01, branch `bugfix-nov30` = main 323d3a55 + uncommitted
edits, worktree ..\skate3-ce-edit-skater; user: "challenges dont set marker on spawn, including online", then "the interaction of the leave menu
should be able to be interacted with instantly please make a note in the mds that any confirmation menus should be immidiatly interactable")
- Marker: a challenge's spawn (career accept, online / Party Play round start, TU3 TeleportPlayerNow with repositionMarker, Lua
  SessionMarker.Set / Clear) places the session marker 3 frames later; the round's end clears it. Files: online_challenge.hpp,
  party_play_host.hpp, main.cpp marker step. Checked in a hidden solo Spot Battle; Party Play and career not run.
- Confirmations: `assets::ChoicePopup` takes A / B / up / down from its first frame (early moves replayed to the movie's picker). The boot's
  autosave warning now ignores the A that took Press Start (same pass). Rule in AGENTS.md + PROJECT_MEMORY.md "Confirmation menus".
  Checked in hidden online runs (test aid SKATE3_ONLINE_TEST_LEAVE_AT_ONCE=1 / 2): down + A on the Leave popup's first frame leaves; an early
  down shows Yes lit.
- Full ctest 233 / 233 (build\game, Release, after a full build). Notes: research/BUGFIX_NOV30.md (two 2026-12-01 sections).
  COMMITTED 02763387 and main fast-forwarded to it (user: "Commit, merge, refresh"), NOT pushed. Test folder `... - bug fixes` = build
  971373; build-dist\playtest = build 779943 from main 9bb28526 (user: "Refresh the playtest"; launcher copied from the worktree's
  launcher\dist of 2026-12-01; hidden smoke start clean, gamedata put back).

COMMUNITY EDITION: SKATE 1 LIGHT RAMP + WRAPPED DECALS (2026-12-01, branch `bugfix-nov30` = main 2ae17566, worktree ..\skate3-ce-edit-skater; user: "the
skate 1 map is still kinda rendering wrong ... weird rendering on the skate 1 community centre where the 'nipple' is with a bunch of graffiti",
with github.com/cookingwithsimon/Skate1Recompiled as the reference: a ReXGlue recompilation running Skate 1's own shaders, no renderer code to compare)
- The nipple = CCD_rampConcreteART, a 14 m mural mound at about (-478.9, 195.4, -1829.8). Two causes, both RECOVERED from the disc / Skate 1 source:
  (1) lighting: the Skate 2 stand-in (selected x 2.12, then Skate 3's postfx gain 1.41) blew sunlit ground to white; Skate 1 lights through
  its 32-texel ramp (RenderMan::Update_LightmapLUTTexture, `rendering` collection: low 6, med 24, four colours) x material diffuse_scale 1.7,
  four-tap lightmap average, no gain. `Skate1LightmapRamp` + ramp textures (`__skate1_ramp`, 32,054 materials) + map.frag bit 29 branch.
  (2) decal addressing: decaldetailspeclightmap and 8 other decal effects sample their decal with a WRAP state (.fxml), the port clamped
  (smeared stripes): `__skate1_decal_wrap` (2,261 materials) clears decal_clamp. New tool: `skate3_district_check --skate1-big`.
- Checked: full ctest 233 / 233 (skate1_world_tests: the ramp texels), hidden runs at the mound, the Community Centre spawn and the Library
  spawn (sheet: shared notes ce-edit-skater-skate1-community-centre-before-after.png). NOT ported: kd, ambient_color, specular, time of day.
  COMMITTED 7a7b69be and main fast-forwarded to it (user: "Yes, do all three, refresh the playtest folder too"), NOT pushed. build-dist\playtest
  = build 351606, test folder `... - bug fixes` = build 459541 (both with a launcher rebuilt from main: pytest 159 passed; the clone's
  launcher\.venv). Notes: research/SKATE1_WORLD.md 4 / 6 / 9.
CLEAN BONUS IN THE ACTIVE HUD NUMBER (2026-12-01, CE tree branch fix/clean-bonus-active-score merged into local gpu-load, Claude
side session; user: "when landing clean in our build it scores the clean points in the bottom of the hud in the line score when it
is meant to be in the numbers above where it stores active points").
- Cause: the scoring module is TU3-exact (Update order, 2-tick reward 82DA88D8 / 82DA3310, IsActivitySequenceWorthy 82DAB2A8 checked
  in tu3-mapped.bin), but the reward and a four-wheel landing's bank fall in the same update, so the HUD saw 2056 -> 0 while the line
  took 2262. Fix (display only): ScoreState::display_sequence_points / display_line_points, fed by score_feed.hpp to the HUD and the
  online HUD record: on that tick the rewarded combo + old line, the bank next tick. research/SCORE_PARITY_CLIPS.md Round 8.
- Checks: build/playtest Release all targets (build-clean-bonus.log, 0 errors); ctest 233/233 (ctest-clean-bonus.log); new
  scoring_retail_tests "clean bonus HUD": active 100 -> 110 (line 0) -> 0 (line 110).
- Installed G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe SHA 1922943A...CFC7 (sce-build.json updated, no BOM); rollbacks
  skate 3.exe.before-clean-bonus (= E45D5FE1..., the CE-merge build) and gamedata\sce-build.json.before-clean-bonus.
- Not checked in game (no boot). Open: TU3's HUD number is pre-multiplied (GetGeneralInfo [0] = Scoring2 +0x24 = mult x sum);
  the port shows the plain sum. Commits 77625d0a + merge 448de4e1, local only, not pushed.

SCORE PARITY VS RETAIL COMP CLIPS (2026-12-01, CE tree, Claude side session; user: "fakie 360 hard flip dark catch dark late
heelflip 360 should give 1075 points but on our build it only gives 1012 ... i think its auto giving me sketchys").
- Full write-up: research/SCORE_PARITY_CLIPS.md. Retail clips (vari, zermatox) decoded frame by frame: 562 -> 850 -> 1,075 =
  (300 + 150 + 50 + 180/360) x fakie 1.25; vari's fakie airs run at 1.25 x AirFromManual 1.1. "Dark Late Heelflip" is
  darktolightheelflip (base 50). The port's 1012 = the same air without that 62.5 (only rule mix that fits).
- The ScoreModule matches every clip value: new pinned cases in tests/scoring_retail_tests.cpp (625/850/1075, 330, 414,
  x1.375); the test exe also gained `--dump` (trick table, scorables, graphs, air scales). skate3_scoring_retail_tests passes.
- Live hidden replays (user-approved, G:\Skate 3 recomp\_clean-parity-run, run_dark.sh): regular 500/550, fakie after a BS 180
  625 and 850 (= retail). Open: the 1012 itself not reproduced (flatground air too short for a 360 after the flick-out); a
  flick-out starting on the DarkCatch -> InAirDark tick is ignored (d7), retail behaviour there unknown; sketchy at
  touchdown when still spinning. Waiting on the user for the port's HUD lines / a clip of the 1012 run.
- Diagnostic: score_feed.hpp trace gains a `sw= fk= reg=` stance column (trace only). No scoring code change, nothing
  installed for this (Skate 3 CE GPU Limit unchanged), nothing committed.
- Round 2 (same day, research/SCORE_PARITY_CLIPS.md "Round 2"): whole clips audited; scoring rules match. Real gaps:
  (1) grabs held into the landing: the port grades the first ground tick while the board still holds the grab pose (BS
  grab +5 deg -> no CLEAN; physics squares it 2 ticks later); retail lands these CLEAN (user's RPCS3 clip). Needs a retail
  recomp recording of held grabs before changing the landing tick. (2) board ~4-7 deg off after board-flipped dark-catch
  flick-outs. (3) offline career 1-Up / Spot Battle keep the multiplier on (retail: challenge setting). Nothing fixed yet.
- Round 3 (same day, user: "Fix it without" the recording; research/SCORE_PARITY_CLIPS.md "Round 3"): FIXED and INSTALLED.
  graph_skater.cpp: the scoring landing grade (out.landing_*, read only by score_feed) is taken on the first ground tick
  after touchdown (that tick's deck velocity / forward / contact normal, the touchdown's air spin); the animation keeps the
  touchdown grade. INFERRED from the retail recording's touchdown o values and the user's RPCS3 clip, not traced in TU3.
  New config.ini keys (playtest_config.hpp, defaults written into new files): clean_landings = retail | strict (strict = old
  tick; --clean-landings), score_multiplier = on | off (off = no multiplier / line anywhere; --score-multiplier). Replays:
  held BS Grab 28 CLEAN (was 26), 360 Hardflip Dark Catch -> Dark Late Heelflip 550 CLEAN (was 500, 3 runs), kickflip out of
  a manual 159 (was 148); plain/FS grab/straight flips and a 6.7-deg landing unchanged.
- Build: build/playtest Release ALL exit 0 (build-score-parity-all.log). ctest 208/230 (ctest-score-parity.log): failures
  not from this change: playtest_config_exposure (test expects max_fps 300, committed default 60), rendering_scene
  (University.s3collision missing), and 20 exit-0xc0000409 tests in libraries this change does not touch (challenge / missions
  / CAS / retail_stats; skate3_challenge_db_check exits 0 when run directly). Not investigated.
- Installed to G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe, sha256 D5E6E771...B421 (sce-build.json updated). Rollbacks:
  skate 3.exe.before-score-parity (= 1B1347B7...64C7, the previous camera-parity build) and gamedata\sce-build.json.before-
  score-parity. Same tree, so every earlier feature is in; also ships the env-gated SKATE3_SELECTOR_TRACE diagnostics
  (air_trajectory.cpp / known_air.hpp, clean-landing session) and the score trace stance column. Nothing committed.
- Open: flick-out board ~4-7 deg off after board-flipped dark catches is now mostly inside the clean window but the cause
  (player-yaw drift 0 -> ~37 deg in those airs) is not found; offline career challenges still keep the multiplier unless
  score_multiplier = off; the d7 boundary flick (flick-out starting on the DarkCatch -> InAirDark tick) is still dropped.
- Rounds 4-6 (same day; research/SCORE_PARITY_CLIPS.md): clean grade now regraded on the first three ground ticks after
  touchdown (graph_skater.cpp score_landing_wait = 3; scoring FrameInput::reward_delay_extra so the reward waits).
  Near misses on flips / drops / grabs now CLEAN; crooked (k1) and spinning (n1) landings still not. INSTALLED
  DEBBDBF5...1932, rollbacks before-clean-three-ticks / before-clean-second-tick / before-score-parity. Test-only --map;
  config clean_landings retail|strict, score_multiplier on|off. Recomp trace mod: F9 start/save, F8 discard,
  pad_hook on (backups *.before-f9). Not tried by the user yet; nothing committed.
- Round 7: vert cleans were graded and paid but the HUD never showed CLEAN (reward on the banking tick). score_feed now
  shows the label when the grade is taken; window back to 2 ground ticks, TU3 reward timing. Screenshots: 144 CLEAN,
  2,056 CLEAN. INSTALLED AA7AEE2F...E51F, rollback before-clean-hud. research/SCORE_PARITY_CLIPS.md Round 7.

GLOW CARDS ADDITIVE (2026-11-30, branch gpu-load, Claude side session; user: "crazy z fighting on some of these bilboards", Skate 2
New San Van downtown at night). Cause: glare / godray cards (families 41/42) went through SRC_ALPHA / ONE_MINUS_SRC_ALPHA as
(light / peak, peak), dimming what is behind by the peak: a lamp's light shaft over a billboard showed as a grey wedge. Fix: BlendTriangle
.additive; sort_blend_triangles puts them last (additive_first); vk_renderer draws that tail with map_blend_add_pipeline (ONE / ONE, no
depth write, made on first use per map layout + capacity); map.frag outputs the light. Test test_glow_cards_drawn_last passes. Also added
district_check --skate2-near (Skate 2 ISO, coplanar / name modes). Installed (SHA E66A4620...C91D); rollback skate 3.exe.before-glow-additive.
Not checked in game by me. Not committed. (The Skate 1 decal pull entry below did not affect this billboard: it is Skate 2's map.)
OPEN, user parked it ("just dont worry about it"): the billboard still cuts into its wall in a close shot after this build: the poster
geometry itself passes through the wall (not coplanar per --skate2-near; maybe a hull/DMO placement). Not investigated further.

SKATE 1 BILLBOARDS: RETAIL DECAL PULL (2026-11-30, branch gpu-load, Claude side session; user: "crazy z fighting on some of these
bilboards", San Vanelona downtown at night)
- Cause: Skate 1 decals (__skate1_decal) used Skate 2's decal bias in map.vert (clip z x 1.0002 = 2e-4 of the distance, ~6 mm at 30 m).
  Skate 1's decal.vsh does Out.Pos.z -= 0.0001 * Out.Pos.z in [0, 1] depth; with its camera near 0.11 m (RECOVERED: Skate 1
  skater.vlt camera NearClipMin = NearClipMax = 0.11, `skate3_district_check --skate1-attrib <iso> camera NearClipMin`) that is ~0.8 m
  at 30 m, which hid billboards lying slightly behind their wall.
- Fix: visual_material_flags::skate1_decal (bit 29) on __skate1_decal materials (visual_map.cpp); map.vert: clip z x (1 + 1e-4 (d - 0.11)
  / 0.11) (exact in the infinite reverse-Z). Skate 2 decals unchanged. Test: rendering_tests test_skate1_decal_pull (flags + the pull
  against decal.vsh at 2 / 30 / 120 m) passes; the run still stops later at the pre-existing islands check.
- NOT confirmed that the billboard in the user's shot is a decal material (game held the log; no position). Installed in Skate 3 CE GPU
  Limit (SHA 7C1352D5...087F); rollback skate 3.exe.before-skate1-decals + sce-build.json.before-skate1-decals. Not committed.

DYNAMIC LIGHTING AT NIGHT NO LONGER WASHED OUT IN SAN VANELONA (2026-11-30, branch gpu-load, worktree mod-research/skate3-gpu-load, Claude
side session; user: "whenever dynamic lighting is on the buildings look super pale and washed out")
- Cause: San Vanelona (Skate 1 / Skate 2 maps) draws its world through Skate 2's PS_Fog_Bloom_Tone in map.frag:
  (lit^2 x fog.a + fog.rgb) x exposure. Dynamic Lighting off: the sky tint afterwards scales that whole fogged result (fog included) by
  the night sky's t^2. On: the sky tint is skipped (the live light is already in lit^2), so Skate 2's daylight fog colour went on at
  full strength over night-dark walls: a pale blue-grey veil with lifted blacks (worse with distance).
- Fix: map.frag scales the fog on a Dynamic Lighting pixel under a custom sky by t^2 + the night fill (the off path's factor), divided
  by host_light_tint^2 (multiplied back at the end). No custom sky / Sky Lighting off: unchanged (the live light is the day's).
- Check: skate3_host_graphics_check "Dynamic Lighting at night: Skate 2's fog takes the night like the off path" (CPU model with the
  synthetic night sky + source guard): wall in fog, DL off 0.040, DL on before 0.225, now 0.040; PASS host graphics check.
- Installed in G:\Skate 3 recomp\Skate 3 CE GPU Limit (SHA 550464BC...5DF8, built from this tree on top of the 83A439B1 glare-cards
  build). Rollback: skate 3.exe.before-fog-night + gamedata\sce-build.json.before-fog-night. Not checked in game. Not committed.

LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30, branch gpu-load, worktree mod-research/skate3-gpu-load, Claude side
session; user: "erm why the light thing got no alpha", Skate 2 Old Town lantern at night)
- Cause: Skate 2's glare.default (177) and godray.spotlight (46) cards were read with alpha mode 0 and drawn opaque and lit. Fix:
  renderer/src/visual_map.cpp blends them on HOST families 41 / 42 (visual_map.hpp host_family_glare / _godray); map.frag adds their
  light (glare: texel; godray: texel^2 x |n.v|) as (light / peak, peak), unlit. Billboard not ported. research/modding/NEON_SIGNS.md.
- Checked: incandescent / neon alpha unchanged (asserts in test_incandescent_keeps_own_light, which passes). skate3_rendering_tests stops
  later at "Opaque: the two islands ..." (test_frustum_cull); it fails at HEAD without these changes too (pre-existing, not mine).
- Installed in G:\Skate 3 recomp\Skate 3 CE GPU Limit (16:57, SHA 83A439B1...0680; includes HEAD's gpu_limit_on toggle). Rollback:
  skate 3.exe.before-glare-cards + gamedata\sce-build.json.before-glare-cards (the 16:14 build). The game was running: its exe was
  renamed, not overwritten; the new build is used on the next launch. Not checked in game. Not committed.

COMMUNITY EDITION: BUG FIXES OF 2026-11-30 (branch `bugfix-nov30` from main 1e33d6c7, worktree ..\skate3-ce-edit-skater, session "Edit Skater changes"
turned into bug fixes; user's list: "leave should have a confirm on it / challenge options needs a new icon (make yourself) / player character
just doenst work / lods dont work when spectating / spectating in freeplay doesnt work / other skate 3 clients audio sounds off / player can
open replay editor while in a challenge"). Full notes: research/BUGFIX_NOV30.md.
- MERGED into the clone's main as ee07d35e (user: "commit this, merge into main and then reset up the branch"; 79c7ad5d + main 5540d78c merged
  + test fixes, full ctest 233 / 233), NOT pushed to GitHub; the worktree stays on `bugfix-nov30` = main. Test folder `... - bug fixes` = build 995847
  (refreshed from this merged main, 2026-11-30 night; the user's demos, profile and config kept). Everything below was written before the commit:
- Done, built (deck viewer + cas / online_net / grain_player / online_boundary / asset tests pass):
  Quit Session now asks (No / Yes, as Leave / End Challenge); Challenge Options has its own icon (ce_challenge_options_icon.hpp: chequered
  flag over a cog, the Mods tile's cut-out style); Back no longer opens the Replay Editor in an online game (TU3's MP type 22 refusal);
  the stream focus follows the watched skater while spectating (the LOD / streaming fix); Player List > Spectate in online free skate
  (any player with frames, B / Backspace stops, this game's skater stands); the heard skater uses its own wheel type (the TU3 NPC rule
  made two default-wheel players sound unlike) and a watched one writes the local board's inputs 11 / 13.
- "Player character doesn't work" (the user: two clients in Custom Cosmetics each saw their OWN skater twice; after leaving and joining again
  the other's showed, "but something is clearly wrong"): `checked_profile_text` refused the whole created-skater text at the first line type
  it did not know (`tint ... whole`, `skin`, `stamp_png`, written by the hex-colour / Custom Cosmetics work), so both games sent the stock look,
  both slot keys were "default" and no puppet was rebuilt ("its puppet already shows it"). Fixed (the lines are kept / dropped, the refusal
  names its line, the puppets' start key is `bundle:<file>` when the own character is not the stock one); online_net tests pass. NOT run with two
  clients; what was "clearly wrong" after the rejoin is not known: needs the user's retest (log lines "ONLINE look of ...", "ONLINE look for puppet N built").
- Checked live afterwards (hidden clients on a local skate2-server, recorded as a video the user got): the Quit Session popup, the icon in the
  real crossbar, Player List > Spectate (B on the pad stops it), Back refused online ("BACK_REPLAY refused: online game"). NOT seen or heard:
  the LOD fix on a far skater and the audio change (compiled and read only). Still open from the audio audit:
  seams / AEMS rolling / foot-drag / body impacts are local-only, the flip whoosh runs on a private mixer, reverb / ambience follow the local
  skater while watching. Test hook added: `--menu-input "F:padbtn=<A|B|X|Y|BACK|START|LB|RB>[:frames]"` (a hidden run has no pad).
- F10 IN A CHALLENGE (user, same day, "not really a bug but you can work on it": "if you're in a challenge either online or party play and you
  click f10 after its your round make it save the full last run instead of saving the flashback length"): `replay/demo/.../challenge_run.hpp`
  (`ChallengeRun`, test `challenge_run_tests`) + main.cpp (F10 block, `challenge_run.tick` in `demo_recorded_tick`): F10 saves this player's last
  run (`...-run.s3demo`, "Saved your last run <length>"), see research/DEMO_FILES.md "F10 IN A CHALLENGE" and docs/DEMOS.md. Party Play keeps a
  history now (clips "NOT VERIFIABLE: Party Play"). Checked in a hidden Party Play S.K.A.T.E.: F10 at tick 3760, 241 ticks into the next player's
  turn, saved the round that had just ended (ticks 2050 to 3519).
- GAME SETTINGS > MODS > OTHER (user, 2026-11-30, "make the toggles like online speed, fps cap, v10 bounce and any other game altering shi
  togglable in game ... put in the mods section under other" and "add a setting for levels of msaa so it can be turned off"):
  `ModManager::set_other_rows` + main.cpp's block before `mod_manager.load_all()` + `tools/deck_viewer/other_settings.hpp` (test
  `other_settings`): rows Frame Rate Cap, Online Speed, 1.0 Bounce Pop, Barrier Break, Brightness, Button Prompts (at once), Anti-Aliasing,
  World Objects, Living World, Speed Wobble, Speed Camera Shake ("(next map)"). Each writes its config.ini key and `g_session_config`
  (applied after the argument loop: every map re-parses the arguments). MSAA: new config.ini `msaa = off|2|4|8|16` (default 4); the
  renderer is carried between maps, so a changed level drops it at the next map load (`DebugViewer::renderer_has_msaa`, `MSAA the
  carried renderer has another level ...`) and a new one is built on the same window. Checked in hidden runs: all 11 rows (log lines
  `OTHER ...`, config.ini keys written, screenshots), 4x -> 2x then Play Mode reload = `msaa=2x` renderer, `msaa = off` start = `1x`.
  Not run: a real window / pad, a launch with no config.ini, the 8x level on another GPU. Notes: research/BUGFIX_NOV30.md, docs/MODDING.md.
  The Other page is a HOST-DRAWN GRID, two settings to a line with a faint line between (user: "two sides per line"): `HostSettingsScreen::columns`,
  `OptionsScreen::grid` / `grid_input` (the game's own controls: left / right change the value, up / down walk the cells down the left column
  then the right, A next value, X previous, B back; the cursor's text glows line by line with the game's chevrons round the value),
  `PauseMenuHost::render_options_grid`. The card is the USER'S ART
  (they edited the empty retail Mods card we sent, local/ui-art/mods_panel_empty_4k.png): assets/art/other_panel/other_panel.png, embedded
  (assets/CMakeLists.txt, other_panel_art.hpp), drawn as three bands; flat quads are only the fallback.
- WRAPPED ROWS (user: "the wordwrap you did is half assed you can select the next line down of the wrap"): `ChallengeMapModel::Item::continuation`
  + ChallengeMapScreen::input (up / down skip a wrapped row's later lines); checked on the empty Sessions tab only (research/BUGFIX_NOV30.md).
- HUD COLOURS (user: "driftys recolor mod ... missing the fakie and switch text plus those arrows"): apt_renderer.cpp `emit` puts `mcSwitch`
  (trickdisplay2) and `mArrowleft` / `mArrowright` on the accent (glow swatch) layer; the Other page follows both swatches. ALSO FIXED: the
  score feed's stance flags (switch showed nothing, only fakie did): `{sw, fk}`. `skate3_hud_colour_check` covers the arrows, the word and
  the table; not checked in play. Notes: research/BUGFIX_NOV30.md.
- HUD COLOURS FOLLOW-UP (user's two Edit Skater screenshots: "this needs its color changing, and the arrow on the right is off color"): slider
  segments (`mNotchHolder`) joined the accent layer, and the arrow names match without case (Edit Style's `mArrowRight`); test aid
  `SKATE3_APT_TRACE=1` lists a screen's shapes at each `shot=`; checked in hidden Edit Skater runs with Red / Red. Notes: BUGFIX_NOV30.md.
- F10 RUN LENGTH (user: "saved run with f10, should only save the length of the run atm it saves the last like 50s when the run was 35"): the run
  is now the time the skater is free (unpinned) until the round's timer runs out / the pin comes back, not from the challenge's start;
  `ChallengeRun` rejoin (5 s) + tests, `run_timer_counting` in main.cpp. Checked in a hidden solo Spot Battle (BUGFIX_NOV30.md "LENGTH").
  Test folder `... - bug fixes` refreshed in place = build 345464 (this + the slider / arrow recolour); the user's demos, profile, config kept.
- F10 FOLLOW-UP (user: "should say saved your last run not saved xx seconds also it just didnt save a demo for me?"): the notice is "Saved your
  last run"; the user's log shows F10 never reached the save code in a second game (no log line at all): F10 (a system key) now stays out of
  DefWindowProc and F9 / F10 use `take_key_press` (latched). Not reproduced with posted key messages; `DEMO F10 pressed ...` is logged now.
  Notes: research/BUGFIX_NOV30.md "F10 follow-up". The test folder (the user renamed Edit Skater to `... - bug fixes`) refreshed in place =
  build 710774 with this; the user's demos\ and profile untouched.
- Test folder (user: "i wanna test it is there a test build?"): `<clone>\.TESTING BUILDS\Skate 3 Community Edition - Edit Skater` refreshed in
  place = build 461493 (every item of this branch's uncommitted work: Other page + MSAA, wrapped rows, F10 run, HUD Colours; make_test_folder.py
  `--skip-launcher-build --no-addon-install --online-key-dir <cpp>\private\online`; launcher.exe is still the 29/11 one, it verifies against
  gamedata\sce-build.json). Smoke from gamedata\ (hidden, muted, no pad, scratch profile): msaa=4x, SHUTDOWN clean, validation 0; the run's
  local\ + private\ removed, config.ini / last_run.log / profile unchanged. The folder's config.ini has no `msaa` key yet (defaults to 4).
- The Import Skater / Swap Skater commit is separate: `edit-skater-no-import` 005bda5a (not merged).

COMMUNITY EDITION: MERGE OF DRIFTY'S GPU-LOAD WORK (eaa97ba0) WITH PERFORMANCE MODE (76aa22d1) (2026-11-30, CE main session; the
user in ce-mods-a: "cool looks good push it"; GitHub main had moved from 1e33d6c7 to Drifty's eaa97ba0 meanwhile, so merged, not forced).
- Conflicts: both sides added a world depth pre-pass in the same pipeline slot (mp_depth_prepass) and a Video Settings row with id
  101 after FPS Counter; HANDOFF entries at the same place.
- Depth pre-pass: one pipeline, depth_prepass_pipeline. The Performance Mode set's is optimization's (map_worldinvariant.vert +
  depth_only.frag), every other set's is Drifty's (map_world.vert + map_depth.frag). draw_scene: in Performance Mode only its pre-pass
  runs, on the Range::prepass ranges; Drifty's runs only with Performance Mode off and this frame's set not the Performance Mode one
  (frame_off bit 262144). Never both in one frame.
- Drifty's sort_world_nearest_first (retail maps: nearest model first) rebuilt the ranges without Range::prepass, so the Performance
  Mode pre-pass would have drawn nothing on retail maps: its pieces now carry their range's flag and are not joined across it.
- Video Settings: FPS Counter, Colour Grade (101, Drifty's place), Performance Mode (102, after it). config.ini keeps both keys.
- Bloom composite: Drifty's colour_grade_enabled mask together with Performance Mode's bloom-off flag.
- Drifty's entries follow as written: NEON SIGNS and UNIVERSITY LAMPS below the optimization entries; SKATE 1 LODS, COLOUR GRADE
  TOGGLE and OPTIMIZE PASS (+ GPU LIMIT TOGGLE) at the end of this file.
- Also: map.vert reads host_ocean at 30352 (was 18064: Drifty's 32 x 32 lamp grid grew ShadowUniform by 12288; the static_assert
  caught it). Two tests already failing on GitHub main eaa97ba0 now follow Drifty's changes: playtest_config "other keys still
  read" (the default max_fps is 60 now) and rendering_scene's HOST block group (0x40000000 | material, add_host_clusters).
- Checked (build/game, hidden, University, fixed camera 290,78,-430 -> 312,76,-441, tick-paced still, --no-living-world):
  ctest 232/232, launcher pytest 159; normal shaders frame variant 0x170 vs SKATE3_MAP_VARIANTS=0: 0 px; Performance Mode
  (variant 0x7fffd) with Drifty's sort vs SKATE3_WORLD_SORT=0: 0 px; world fragments per pixel in Performance Mode 1.56 with the
  sort, 1.62 without (= research/PERFORMANCE.md's University figure with the pre-pass; 1.79 without it), normal mode 3.46;
  the Performance Mode still looked at (trees whole). NOT checked: --validation, DownTown / night / custom maps after the merge, the Video Settings rows by hand, timings.

COMMUNITY EDITION: PERFORMANCE MODE (2026-11-30, branch `optimization`, worktree ..\skate3-ce-blender-challenges; session ce-mods-a;
user: "make a performance mode aim for it to look close to retail ... aim for the highest FPS while keeping the game playable", "like no
shadows low render distance anything to make it run better", "go for 1500", "its gotta be at 1440p", "Fix the simple shader have this as
a toggle ... keep the normal shaders too for when it's toggled off"). research/PERFORMANCE.md 9; docs/MODDING.md.
- Done: Game Settings > Video Settings > Performance Mode (after FPS Counter), config.ini `performance_mode` (added once
  to an old file so the launcher lists it), `--performance-mode on|off`. On: the overhaul paused (its settings kept, Enabled reads
  Paused), no shadows / bloom / glow paint, the simple shader (map.frag OFF_PROGRAMS: world + characters on the plain path with a
  light curve fitted to the programs' output; sky and water programs kept), a depth pre-pass, render distance 300 m (water and big
  meshes kept), shadow atlases recorded once, the x1.41 composite in place, no MSAA from the next start. Native resolution.
- Also: remembered pipeline variants no longer delay the frame's own (a cold one cost ~27 s every launch); bloom's chain skipped when
  bloom is off (same picture).
- Measured (4070 Ti SUPER, 1440p native, hidden): DownTown ~585 -> ~1,400-1,480 fps, University ~430 -> ~1,120-1,240 fps.
- Checked: normal shaders 0 px against main's exe (DownTown, University); Performance Mode screenshots vs the normal shaders (DownTown,
  University, Industrial harbour); ctest 232/232 (mods_check covers Paused and the lighting; playtest_config the key; rendering none).
- NOT checked: the Video Settings row by hand; night; custom / Skater XL maps; a high view of the 300 m cut; the last two changes'
  speed (water programs kept, keep_far) because a testing build of the game was using the GPU; the in-game row's MSAA note.
- User tested the test folder (.TESTING BUILDS\Skate 3 Community Edition - Performance Mode): "cool looks good push it".
- Open: University short of 1,500 (alpha-tested trees' overdraw); the sky program holds the world variant at ~112 registers.
  Committed on `optimization` (with THE OCEAN and FRAME FEATURE VARIANTS); main fast-forward and push asked of CE main.

COMMUNITY EDITION: THE OCEAN: A SEA SHADER FOR THE HARBOURS (2026-11-30, branch `optimization`, worktree ..\skate3-ce-blender-challenges;
session ce-mods-a; user: "the water near industrial at naval looks really wrong have that have a separate shader ... go as hard as you
can on making it look cool and then we'll tone it down for performance after"). research/WATER.md 7c.
- Cause: Industrial's sea plane is at -7.707 but its waterline (the pilings, the retail ocean.reflection fake reflections) is -6.50;
  the overhaul's water reflected at the plane and bent it hard, so fakes, real reflection and floating pilings all showed.
- Done: water_ocean flag (ocean.default + the horizon backdrop); map.frag host_ocean_colour (16 waves + noise filtered
  into roughness, planar reflection at the waterline, Fresnel, GGX sun + glitter, crest light, whitecaps, shore foam, caustics on
  what stands over the sea); map.vert lifts the sea to its waterline; ocean.reflection hidden with the overhaul's water;
  vk_renderer.cpp build_ocean_field (shore distance field, map binding 19, frame block host_ocean / host_ocean_field); planar
  reflection tile 1280 x 720. SKATE3_WATER_TRACE=1 lists water materials.
- Checked: screenshots (Industrial pier / under it / promenade / bay, University reservoir, Downtown horizon); ctest 232/232;
  0 validation messages. Cost at the naval view 1440p: +0.41 ms GPU with the overhaul's water.
- Water section (user: "add a water section in the graphics overhaul have presets for quality on the water with manual toggles
  too"): Options > Mods > Graphics Overhaul > Water: Water Quality Low / Medium / High (default) / Ultra (Custom when a part is
  changed), Live Reflections, Ocean, Reflection Detail (640x360 .. 1920x1080, fixed-size images: resizing in the frame lost the
  GPU), Fine Waves, Shore Foam, Caustics, Sun Glitter, Whitecaps, Crest Light; saved and in presets; each a variant mask bit.
  docs/MODDING.md (table), research/WATER.md 7c; mods_check covers the page.
- Open: the skater is not reflected; night not looked at; the presets' costs not measured in a clean A/B. Committed on `optimization`.

COMMUNITY EDITION: GPU LOAD: FRAME FEATURE VARIANTS OF THE MAP PIPELINES (2026-11-30, branch `optimization` from main 1e33d6c7,
worktree ..\skate3-ce-blender-challenges; session ce-mods-a; user: "some play testers are reporting the game is eating there GPU
massively like they can't even screenshare on discord, he's on 3070 too", "Even capping the FPS doesn't fix it", "1. Including driftys
graphics mod as it's pretty big performance tank"). research/PERFORMANCE.md 4.16 and 8.
- Measured (section 8): a cap does cut the load here (University 1440p 58% at 300, 24% at 60), video memory 1.3-1.7 GB and flat;
  a 3070 is at full load above ~250 fps at 1440p / ~125 at 4K. A 60 cap that still breaks Discord points at the capture path
  (NVIDIA "Vulkan/OpenGL present method: Prefer layered on DXGI swapchain"), not checked on a 3070; the tester's numbers were asked for.
- New diagnostic SKATE3_SHADER_STATS=1 (driver register counts): world map.frag 151 registers, character 168 + spills.
- Done: map.frag `s3_frame_off` (constant_id 1) gates the HOST / Graphics Overhaul blocks; vk_renderer.cpp
  map_frame_off / select_map_variant / compile_map_pipelines(layout, mask, workers): a pipeline set per frame mask, compiled in the
  background, remembered in local/cache/map-variants.txt; SKATE3_MAP_VARIANTS=0 off. GPU per frame 13-19% lower where an overhaul
  setting is off (University 2.53 -> 2.17 ms, DownTown 2.24 -> 1.85 ms, 1440p), ~3% with everything on.
- Checked: 0 px paused screenshots off vs on in six scenes (University x3, DownTown x2, snow sesh pack); ctest 232/232.
- Open: the overhaul's own costs when on (lamps ~0.5 ms, Dynamic Lighting + heavy fog ~0.5 ms, water planar reflections ~0.45-0.6 ms
  at the University channel); material split (stand-in path ~0.3 ms); the character shader. Committed on `optimization`.
LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30, branch gpu-load, worktree mod-research/skate3-gpu-load, Claude side
session; user: "erm why the light thing got no alpha", Skate 2 Old Town lantern at night)
- Cause: Skate 2's glare.default (177) and godray.spotlight (46) cards were read with alpha mode 0 and drawn opaque and lit. Fix:
  renderer/src/visual_map.cpp blends them on HOST families 41 / 42 (visual_map.hpp host_family_glare / _godray); map.frag adds their
  light (glare: texel; godray: texel^2 x |n.v|) as (light / peak, peak), unlit. Billboard not ported. research/modding/NEON_SIGNS.md.
- Checked: incandescent / neon alpha unchanged (asserts in test_incandescent_keeps_own_light, which passes). skate3_rendering_tests stops
  later at "Opaque: the two islands ..." (test_frustum_cull); it fails at HEAD without these changes too (pre-existing, not mine).
- Installed in G:\Skate 3 recomp\Skate 3 CE GPU Limit (16:57, SHA 83A439B1...0680; includes HEAD's gpu_limit_on toggle). Rollback:
  skate 3.exe.before-glare-cards + gamedata\sce-build.json.before-glare-cards (the 16:14 build). The game was running: its exe was
  renamed, not overwritten; the new build is used on the next launch. Not checked in game. Not committed.

NEON SIGNS KEEP THEIR BRIGHTNESS AT NIGHT (2026-11-30, worktree mod-research/skate3-gpu-load, branch gpu-load, Claude side session;
user: "can u make it so all the neon signs in the game keep there neon brightness when set to night time").
- Cause: night is the Graphics Overhaul's night HDRI (or Sky Brightness down). map.frag's sky tint multiplies every lit world pixel by
  host_sky_level (and adds lamp share), so the retail lit signs went as dark as the walls. In TU3 those signs are every
  material_incandescent collection (incandescent.default / backlit / backlituvscroll / videoscreen / transparent; effects
  baseincandescent / scrollincandescent / videoscreen / transparentincandescent, docs/rendering/ATTRIBULATOR_MATERIALS.md), whose
  pixel programs are unlit (i_diffuse x m_params, no lightmap / sun): RECOVERED that they do not depend on the light level.
- Fix: renderer/src/visual_map.cpp sets visual_material_flags::host_emissive on every retail `incandescent.*` material, the flag a
  custom map's emission already uses, so map.frag leaves the sky tint, Dynamic Lighting, lamp light and lamp-head glow off them:
  they draw as by day while the rest of the world darkens. No shader change. Not covered: Skate 1 worlds' decalincandescentmap
  overlays (marked only as __skate1_decal) and neon painted with a non-incandescent material (Glow Painter covers those).
- Test: skate3_rendering_tests test_incandescent_keeps_own_light (PASS 1168, University group skipped: no private/University.s3collision);
  log rendering-tests-neon.log; build build/playtest Release, log build-neon-night.log.
- Installed: G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (SHA D3DF1F85...2BF1, sce-build.json rewritten); rollback
  skate 3.exe.before-neon-night + gamedata\sce-build.json.before-neon-night. NOT checked in game (no game boot). Nothing committed.
- Round 2 (user screenshot: University PCU Tickets OPEN sign still dark): that sign is not incandescent. It is on
  obj_Signs_GL_UN_CCshops_02 drawn by environmentsimple.alphatest. tools/neon_dump (local research tool, added to the root
  CMakeLists) dumped every material and exported 180 sign pages of University / DownTown / Industrial: the only neon pages left on a
  lit program are CCshops_02 and DownTown's JorgenBrwRed (BREWERY). New flag host_neon_page (bit 23, look-slot byte, never with
  colorize) on those; map.frag shows their saturated texels at their own hue x1.35 after the lighting, before the fog.
  research/modding/NEON_SIGNS.md has the evidence and counts.
- AUTO LAMPS REMOVED (user: "also get rid of all the lights on the skate 1 map and completely remove the auto lighter", "and get rid
  of the skate 2 map lights"): viewer/src/debug_viewer.cpp no longer runs find_host_lamps; the district's HostLamps is published
  without heads (district name kept for the Graphics Overhaul). Lamp lists, custom-map lights and Glow Painter bulbs still light;
  Skate 1 / Skate 2 maps have no list, so no lamps. docs/MODDING.md and research/modding/STREET_LAMPS.md updated.
- Round 2 checks: skate3_rendering_tests PASS 1171 (new neon-page asserts). skate3_mods_check now dies with 0xC0000409 right after
  "each switch is reported for the launcher's config" (front end load), 28 ok; it does the same with this round's C++ changes backed
  out (bisected), so it is environmental / pre-existing since the 10:50 glow run (192 ok). Not debugged. Installed 12:20 build:
  SHA 1D41AA09...1BF8; rollback skate 3.exe.before-neon-pages + gamedata\sce-build.json.before-neon-pages. Not checked in game.

UNIVERSITY LAMPS REMOVED + GLOW PAINTER LAMP BULBS (2026-11-30, worktree mod-research/skate3-gpu-load, branch gpu-load, Claude side
session; user: "get rid off all of the lights in the uni district and keep them backed up somwhere else i want you to make a glow
painter type tool when i can draw the lightbulbs on the texture of the lamp posts and it then emits and has all the settings the
current lights have"). research/modding/STREET_LAMPS.md "University lamps removed; painted lamp bulbs", docs/MODDING.md Glow Painter.
- University: modding/data/lamps/University.txt keeps only the 8 floodlights (user: "keep the flood lights in uni but only them"),
  so no lamps and no detected lamps. DownTown and Industrial lists are empty too (user: "just do the same with indust and
  downtown"; they had no floodlights); backups in G:\Skate 3 recomp\Lamp Backups\<District> 2026-11-30. CE Latest
  (no rebuild) gets the same through a player file: builds/latest-skate1-spawn/gamedata/cache/files/local/mod-data/graphics-overhaul/
  lamps/University.txt. Backup of all 30 University lists found on G:\ (5 versions) + the detected heads as a list:
  G:\Skate 3 recomp\Lamp Backups\University 2026-11-30 (README, MANIFEST).
- Glow Painter (already in GitHub main) gains Light per texture (Off / Small / Medium default / Large, .s3glow v3): a lamp texture's
  paint glows with the street lamps (Auto / On / Off, Lamp Temperature) and every painted bulb on every placed copy of the texture is a
  street lamp light (brightness, temperature or the paint's colour, lamp shadows, bloom). Controller painting at the screen's centre
  (A pick / hold paint, LB / RB brush, X erase, Y repick, Back undo, LS Light, RS twice Clear, B close); mouse Light and Clear buttons.
  Both editors keep the street lamps lit while open.
- Code: renderer host_glow_paint.* (painted_lamps, publish_glow_lamps, publish_glow_paint_picker), vk_renderer.cpp (lookup bit 31,
  word 0 = lamp level per frame), paint_glow.glsl / map.frag / paint_emission.frag, debug_viewer.cpp (picker published per map),
  modding glow_painter.hpp, builtin_mods.cpp (refresh_painted_lamps, show_lamps adds them). Test: skate3_mods_check.
- NOT checked in game: the bulbs' look at night, light count / spread on a fully painted University, rebuild time on a big district.
- Installed: G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (D:\Skate 3 (PC stays usable) shortcut), gamedata\sce-build.json SHA rewritten; rollback skate 3.exe.before-glow-painter + sce-build.json.before-glow-painter. skate3_mods_check 192 ok (mods-check-glow.log); build logs build-glow-painter.log / build-glow-check.log.
- Nothing committed. The gpu-load worktree's other changes (GPU limit) are another session's, also uncommitted.

COMMUNITY EDITION: SKATER XL GRIND SPLINES: TOO LOW, NO COLLISION UNDER (2026-11-29, branch `skaterxl` from 11e89ac3, worktree
..\skate3-ce-skaterxl (removed); session ce-skaterxl-bugs; user: "theres a major issue with splines, alot are placed too low and so sliding
doesnt actually work it, and then also some splines dont have collision underneath on skater xl maps so there needs to be fix for that")
- Cause (from Skater XL's own managed code, read reflection-only, nothing run; research/SKATERXL_MAPS.md "Grind lines"): maps made
  with SkaterXL.Map `GrindSpline` keep the line in `splinePoints`; the loader took the line from the object's CHILDREN (the box
  colliders hung under it: lower, at the segment middles). Other lines sat inside or a little over their colliders, or over nothing:
  Skater XL's board follows the spline wherever it is, the game's TU3 grind needs the cross-section in the collision round the line.
  And every SplineComputer was a rail (fairy lights, inactive objects: 1,026).
- assets/src/skaterxl_map.cpp "grinds": SplineComputers on active objects with an enabled collider on them / below them (Skater XL:
  GrindTrigger + GetComponentInParent on Grindable / Coping colliders); GrindSpline lines from their own points; `Grinds` /
  "GrindSpline" children as CustomMapGrindablesCreator takes them. `fit_rails_to_collision`: each line moved as one onto the top face
  within 6 cm across (median offset; raise <= 30 cm, lower <= 10 cm); bare 0.25 m pieces get a 5 x 5 cm collision bar (0.5 m boxes),
  surface from the tag / name. Log line `SKATERXL grind lines: ...`; SKATERXL_RAIL_DIAG=1 logs spline objects and fitted lines.
- Inspector (assets/tools/skaterxl_inspect.cpp): `--rails`, `--rails-verbose`, `--probe X,Y,Z [--bake]`.
- Checked: survey of all 105 map files (inspector): lines under their top face 449 -> 12, over it 348 -> 9, no top face 722 -> 12,
  nothing solid within 60 cm 622 -> 6 (379 raised, 204 lowered, 620 barred). Hidden runs of the game (Easy, launched along a line):
  Hawaiian Vacation GrindSpline ledge 101 of 102 ticks in a 50-50; BerlinXL bars 90 / 64 / 72 ticks, one dropped onto 20; Glenora bar
  34; a slanted ledge on real collision 65. ctest 230 / 230 (build/game Release). Not tried by hand.
- Test folder `<clone>\.TESTING BUILDS\Skate 3 Community Edition - Skater XL`, build 368590 (make_test_folder.py, launcher rebuilt
  with the clone's launcher venv python, --no-addon-install; SCEPatchRuntime.dll restored after). Smoke (its skate 3.exe, hidden,
  `retail <Hawaiian Vacation> --skaterxl-maps <Maps> --physical-skater`): 97 maps listed, 411 rails, SHUTDOWN clean, validation 0.
  The user links the maps folder in its launcher (Folder... picker).
- COMMITTED on branch `skaterxl` (user: "Commit now"), then the worktree was removed (user: "clean up your workspace after"); the
  branch and the test folder are kept. Merged into main 2026-11-29 (user: "merge both into main"), not pushed.

COMMUNITY EDITION: EDIT SKATER: MULTI-SELECT RINGS AND NECKLACES (2026-11-29, branch `edit-skater-multiselect` from main 5cb4c246,
worktree ..\skate3-ce-edit-skater, side session of the CE main session; user: "make so things like rings and necklaces can be
multiselected and clicking a selected one just turns it off")
- The Rings and Necklaces lists toggle: A turns the highlighted item on (check mark) or off and the list stays open; Remove Item takes off
  every one; a highlighted item that is not worn previews as worn with the others (not the one just turned off); X opens Edit Clothing (the
  slot's colour: one colour for all rings / all necklaces) and A there returns to the list with its hand camera; the button strip shows
  X Colour / A Toggle / B Back. The first item is the record's `installed[slot]` (what SKATER.P holds), the others `Record::extras` (readable
  record `extra` lines, applied on load only while the record.txt's first part of the slot is the save's); the built skater gets them as parts
  "Accessory_1" ... (CasLiveSkater keeps geometry per model + slot name). A top with IsNecklaceRemoved takes every necklace off. Design and
  addresses: research/CREATE_A_SKATER.md "Multi-select rings and necklaces".
- Piercings are not included: the game's piercing slot has no part and Edit Skater has no way to its menu (the Piercings menu is in no list).
- Checked: ctest cas_dlc_tests (new multi-select checks: three rings and two necklaces in the built text, the first off promotes the next, a top
  that takes the necklace off takes them all, a previewed ring joins the others, Finish + reload keeps them, another save's record.txt adds
  none), custom_cosmetics, memcard_save; hidden runs (build/game deck viewer): two rings on the hand, two necklaces, toggling off, Remove Item,
  X Colour then A back to the list. NOT checked: by hand with a pad; online (another player's client builds the extra parts from the profile
  text lines, whose names pass `checked_profile_text`: unseen); skater setups / teammate records carry the first ring / necklace only.
- Test folder (user: "Build test folder"): `.TESTING BUILDS\Skate 3 Community Edition - Edit Skater` refreshed in place, build 430044
  (make_test_folder.py, `--no-addon-install`; the exe holds the feature, strings checked; not run through its crossbar).
- COMMITTED on edit-skater-multiselect (user: "Commit it"); merged into main 2026-11-29 (user: "merge both into main"), not pushed. The cache-key
  conflict with the cosmetics meshes (CasLiveSkater::geometry) resolved as the item's id (or the model's) + the slot name.

COMMUNITY EDITION: CUSTOM COSMETICS MESHES: FEMALE CLOTHING, MESH WEAR STYLES, SKIRT WITH SHORTS AND CLOTH, BARE SKIN TIED TO THE
NECK, CE_WOMEN MOD (2026-11-29, branch `cosmetic-builder`, worktree ..\skate3-ce-custom-cosmetics, CE mods session C; user: "set me
up with a blender file for each ill make em and then you reweight and make em work in the game", "crop top is done have it has a option
on the normal shirt", off-shoulder + cropped off-shoulder, a Sketchfab pleated mini "make this lower poly", "add the short shorts ...
otherwise lowcam is just getting flashed", "it also needs the wiggle physics the shirts have", "have the shoulder edge actually be tied
to the neck", "make this a seperate cosmetic mod that people can put in the files", "uvs messup on the longer shirt", "merge into main")
- Pack items with their own shape: "mesh_file" (.glb on a base model's skeleton / body shape), "skin_mesh_file" (a top's own torso
  skin), the bare skin a top leaves (bra painted on the torso taken off; trimmed under the top and other parts, tucked under the
  garment's edge, the Arm part trimmed under pack tops), "wear_style": true (a mesh on a game item's UV layout = another wear style of
  every variant: crop, off-shoulder), "base_under" (the game item drawn under the mesh: short shorts under the skirt), "cloth" (host
  built ROPA effect, sidecar S3ROPA03). assets/src/custom_cosmetics.cpp, tools/deck_viewer/cas_live_skater.hpp; docs/MODDING.md.
- tie_custom_cosmetic_skin: the line on the bare shoulder was a 3.7-5.3 mm GAP in the pose between the head's lower edge and the
  torso skin (each on its own weights / face shapes); skin points on the head's edge now take the worn head's place, weights, shapes
  and normal (any head model). Checked in the game: 7 points tied per off-shoulder, gap 0, line gone.
- tools/blender/cosmetic_garments.py (setup / style / adopt / finish; style weights; UV layers merged per corner across a join) and
  the user's Blender files in Native build\Custom textures\garments (not in the repo: game-derived meshes).
- Launcher: check_cosmetics takes mesh packs by the game's rules (launcher/backend/cosmetics.py; pytest 133/133). The women's
  clothing is the mod ce_women 1.1.1 (Custom textures\garments\ce_women.sce, folder ce_women_pack; NOT in the repo: cut from the
  game's tee / torso, the skirt is a Sketchfab model whose licence the user should check before sharing). Installed + enabled through
  the launcher in the Custom Cosmetics test folder (its launcher = main d4aba226 + this cosmetics.py).
- Commits 62819c3b, e8774af0, 31b0347b; main 48e3dcac merged into the branch as ae861c3d (conflicts: this file, and
  cas_live_skater.hpp ropa flag: the undershirt is never cloth AND a pack mesh is cloth only with "cloth"; game + playtest builds,
  ctest 232/232, pytest 159/159), then main 4be7b8e1 (this file's live areas only); merge into main through the CE main session
  (user: "cool merge into main"). NOT pushed.
- Open: one skin triangle up to 2.8 mm through both off-shoulders' chest in the pose (research CUSTOM_COSMETICS.md "Chest specks and
  the neck line"; the user: not now); a small flap of the neck band at the off-shoulder's centre front. Not driven by hand in Edit
  Skater's wear style row. Full notes: 31b0347b L327-397.

COMMUNITY EDITION: SKATE 2 MAP: SKATE 2'S COLOUR GRADE + TERRAIN + SUN + FOG / SKY (2026-11-29, branch `skate2-map` from main
03ea4d94, committed 9ec018bc, main 668af7c9 merged into the branch; merge into main through the CE main session (user: "merge it
into main and remove workspace"); worktree ..\skate3-ce-skate2, side session ce-skate2 from the CE main session; user: "gonna be working skate 2 map as its
still off", "i wanna grab the lut for skate 2 so it looks like skate 2", with their port vs retail shots of a jungle spot: rocks green,
sun / grade off; then "ye do the sun" with retail / port shots at the Pure park; then "Do sky and fog")
- Fog and sky: San Vanelona had no fog and a fixed default sky. Now Skate 2's per area: eFog / eSky (WorldPainter layers 15 / 16) at the
  camera -> fog_* / sky_* -> material_fog / material_sky (22 / 23 in skater.vlt), blended over 5 s from `default` as
  RenderMan::UpdateWorldPainterAttribs; g_FogK1 / g_FogColour on every San Vanelona map material (PS_Fog_Bloom_Tone) and on the
  characters' fogged programs, the blended m_params on Skate 2's sky. Skate2EnvironmentBlend (assets/skate2_grade), FrameParams::
  skate2_*, ShadowUniform/map.frag skate2_environment[5]. HOST A/B SKATE3_SKATE2_ENV=0; diagnostic SKATE3_SKATE2_TONE=1 (no double
  x1.41: darker, further from retail; off). research/SKATE2_WORLD.md 3f. Checked hidden: Pure park fog_dark + sky_pure (pale
  yellow-white sky as retail), Waterfront fog_waterfront + sky_waterfront, University unchanged.
- Locations: the four "San Vanelona: Landmarks / Plazas / Skate Parks / Spawn Points" entries are ONE entry "New San Van" with those
  four as header rows (user to ce-skate1, passed on 2026-11-29: "do skate 2 as new san van and get it to organize it like yours are
  with the sub headers"). ce-skate1's hunks applied as they are (MapLocation::section in missions runtime.hpp, the header rows in
  viewer/examples/mission_host.hpp; notes ce-skate1-sections.patch), so skate1 and skate2-map merge clean there; main.cpp sets the
  sections. Checked hidden (University, challenge_map > tab_next > search "new san"): New San Van, Landmarks ... Skate Parks headers,
  37 places. Then (user to ce-skate1, passed on: "it should say san van for skate 1 and skate 2 is gonna say new san van") the
  other visible Skate 2 names too: the world row (world_directory.hpp add_skate2), the Online "Skate 2" tab's header / helper / row
  descriptions (mission_host.hpp) and the session list's district (main.cpp) say "New San Van" (ce-skate1 renames only Skate 1's
  rows, "San Van"; not the same lines). Left: the launcher's file-status text (launcher/backend/game_files.py "...and San
  Vanelona"), the installer manifest and code comments.
- Sun: San Vanelona was lit by University's sun_position. Now Skate 2's (RenderMan::UpdateRenderParams, Rust render_environment.rs):
  the world render location's sun-map flag -> the sun_bam map (miscboot.big globaltextures.rx2, 64 x 64) sampled at the skater each
  frame -> g_vLightDir; at the Waterfront (-0.50, 0.30, 0.81), 17 degrees up. It drives the cascade / world / park shadows
  (DebugViewer::world_sun), the characters' g_vLightDir and the Skate 2 sky's sun (FrameParams::world_sun -> host_sun.w = 1 in
  map.frag), terrain kd. assets::Skate2Sun; HOST A/B SKATE3_SKATE2_SUN=0; research/SKATE2_WORLD.md 3e. Checked hidden at the Pure park
  (975.5, -59.85, 948, yaw 320, the user's spot from the test build's last_run.log): shadow toward the camera, sky glow upper left, as
  retail. Not by hand; ctest not run.
- Colour grade: San Vanelona had none (University's cc_financial is not shipped). Now Skate 2's own: its 22 shipped colour cubes
  (data\big\colourcubes.big, skater.vlt colour_cube), the one painted under the camera (WorldPainter eColorCube, read from the district
  read's Sim pass, 536 tiles), blended over 6 s as PostFX::UpdateColourCube; the LUT is updated in place each frame
  (FrameParams::colour_lut_update, no device wait). assets/skate2_grade.{hpp,cpp}; research/SKATE2_WORLD.md 3c.
- Terrain: the 813 terrain.* materials (baseterrain / decalterrain) drew their first layer only (rock faces as grass). Now Skate 2's
  terrain_tone (Rust terrain_material.wgsl): rock / grass by slope from skater.vlt m_params[1], macro overlay, normal-map relief (kd).
  world_district.cpp binds diffuse2 (Skate 2 materials only), retail_world.cpp apply_skate2_terrain fills the material bank, map.frag's
  Skate 2 path draws it. HOST A/B: SKATE3_SKATE2_TERRAIN=0. research/SKATE2_WORLD.md 3d.
- Checked (build/game Release; hidden, muted, no pad, Easy, scratch profile): the Waterfront start (cube cc_waterfront, grade vs
  --no-grade), m_6b_01_filmfriend_rainforest (mound grass -> stone + moss, A/B), University unchanged (COLOUR_GRADE off as before).
  NOT checked: the user's jungle spot (location asked), ctest, by hand on screen. Sky banding is older (there with --no-grade too).
- Open: Skate 2's PostFX auto exposure + eExposure / bloom layers (retail is brighter; the port's concrete has a purple cast),
  specular (retail's blue ground has a sheen) and kd on the other Skate 2 materials, the uv-derivative tangent frame (PROVISIONAL),
  the cc_* / fog_* / sky_* palette typed in from the Rust port.
- Test folder: <clone>\.TESTING BUILDS\Skate 3 Community Edition - Skate 2 Map = build 470158 (user: "Make a test build"; the
  worktree's code; make_test_folder.py with the clone's launcher venv, --no-addon-install; skate3_map_tools.zip restored from a backup,
  SCEPatchRuntime.dll restored with git checkout; profile + input_configs copied from the Online Fixes folder). Smoke: the folder's
  skate 3.exe hidden / muted / no pad, San Vanelona 300 frames: SKATE2_TERRAIN 813, cube cc_waterfront, SHUTDOWN clean, validation 0.
  Skate 2 data found through the "skate 2 data\data" folder up the tree (config.ini skate2_data empty). NOT committed.
  Refreshed with the sun = build 199305 (skate 3.exe only: the launcher step stopped at the launcher's own pytest,
  tests/test_mods_ui.py::test_grid_cards_share_out_the_row_and_list_rows_fill_it, failing twice, launcher untouched on this branch;
  launcher.exe stays the 470158 one, which verifies against gamedata\sce-build.json = 199305). Smoke at the Pure park: SKATE2_SUN
  sun_bam, cube cc_pure, SHUTDOWN clean, validation 0; the user's last_run.log put back; the run's local\ / private\ removed.
  Refreshed again with fog / sky + New San Van = build 162227 (--skip-launcher-build: the game only, launcher.exe still 470158's).
  Smoke (folder exe, working directory gamedata\, Pure park): New San Van 37 / 4 sections, fog_dark + sky_pure, SHUTDOWN clean,
  validation 0; the user's last_run.log put back. .TESTING BUILDS\skate3_map_tools.zip was rewritten at 17:10 by another session
  (not this one), left as it is. Refreshed again with the New San Van labels = build 970491 (game only); smoke clean, log put back.
- Merge of main 668af7c9 into the branch (Skate 1, bug testing round 2, Edit Skater, launcher): map.frag (Skate 1's sky branch kept
  ahead of the Skate 2 sky), debug_viewer.cpp (Skate 1's colour layer + grade beside Skate 2's; the retail / Skate 1 LUT branch kept
  out of the Skate 2 world), retail_world.cpp (Skate 1's colour_lut_from_tiled_cube now calls assets::decode_colour_cube: one
  decoder), this file. Skate 1's MapLocation::section hunks were already identical here.

COMMUNITY EDITION: SKATE 1 (SAN VANELONA 2007) FROM THE DISC IMAGE: SETUP, TELEPORTS + PHOTOS, COLOUR GRADE, SKY, TICKERS, WALL DECALS (2026-11-29, merged into main 2026-11-29 (not pushed), branch `skate1` from main
03ea4d94, worktree ..\skate3-ce-skate1, side session of the CE main session; user: "pull the skate 1 work driftys done, add the setup thing
with the skate 1 iso a note too skate 1 has no dlc so its just skate 1 iso, add the skate 1 telports if not there and also do the skate 1
color cube", then "heres the skate 1 iso" = the retail Skate_1.iso on this PC, 5.34 GB). research/SKATE1_WORLD.md.
- Drifty's Skate 1 work: 387c4c03 "Load the Skate 1 preview map from the player's data folder" is in main (307e6bdf). `git fetch origin` at
  12:50: nothing newer (only feature/ce-mods-nov26, fully merged, and fix/ce-spot-battle-picker-layer, Party Play). Asked the user whether
  Drifty has more somewhere else (another branch, repo or zip).
- The retail disc has the same world stream as the preview (data/content/world/stream/BAM.{xst,xsm,xsf,xss,xmm,loc}): no format work.
  `assets::resolve_skate1_data` mounts the image (game_volume.hpp, as Skate 2's) and returns `<iso>/data`; a folder (the 2007 preview, with
  or without data/) still works. config.ini `skate1_data` (default text + parser in tools/deck_viewer/playtest_config.hpp; main.cpp sets
  SKATE1_DATA from it). Nothing is extracted. Skate 1 has no DLC or title update.
- Launcher: Skate 1 is a row with ISO... (GameFiles.pick_skate1 / skate1_state, disc must hold data/content/world/stream/BAM.xst; a folder is
  accepted by the same pick), no longer "coming later"; a config.ini of an older build gets the `skate1_data` line under `skate2_data`
  (GameSettings.add_after); Settings > Game has ISO... / Folder... for it. launcher/README.md, tools/installer_manifest.json updated.
- Teleports: BAM.loc (864 locators, Skate 1 has no fe_locations vault) -> `assets::skate1_teleport_groups`: Spots (22 Z_<name> zone
  locators), Subway Stations (9 *_subway100N_spawn), Skate Shops (3 *_skateshop / punkshop spawns). ONE Locations entry "Skate 1 (34)"
  whose list has a header row per group (user: "just do the sublists like skate 3 does"; missions::MapLocation::section,
  viewer/examples/mission_host.hpp). Ids fe:skate1_<locator>. HOST: the titles. The entry and the world's name in the map list
  (world_directory.hpp) are "San Van" (user: "dont put san van and send a message to the skate 2 stuff to do skate 2 as new san van
  and get it to organize it like yours are with the sub headers", which I first read as "Skate 1"; then: "it should say san van for
  skate 1 and skate 2 is gonna say new san van"). Both messages went to the Skate 2 map session, the first with the two-file diff of
  the section rows (shared notes folder, ce-skate1-sections.patch); its branch names its entry "New San Van". Its world row still
  says "San Vanelona" (its call). The launcher's setup text still says "San Vanelona as it was in Skate 1".
- Scrolling signs (user, the stock tickers: "pretty sure these move tho") and wall decals (user, a clip at the Library: "bad z
  fighting here"): both from Skate 1's attribute database, data/db/skater.vlt + .bin on the disc, read in place with the port's
  AttribDatabase (`assets::read_skate1_material_rules`; research/SKATE1_WORLD.md 8). Effect diffuseanimmap samples at uv +
  waterspeed.xy x seconds: 14 meshes (two stock-ticker bands at +0.1 / -0.1, the Matrix ticker, the X Games banner) -> the world
  bank's scroll words, map.vert's existing UV scroll. Effects decalmap / decalincandescentmap are overlays laid exactly on a wall
  (the Library's banners: 0 m from it), drawn after the world with the vertex pulled toward the eye (decal.vsh): 357 materials ->
  blended + Skate 2's decal pull (HOST bridge for the amount). Checked hidden: three frames 1 s apart at the tickers (both bands
  move, opposite ways); the Library banner whole from three camera positions (before: hidden / half / hidden).
- Edit Skater (user: "closing edit skater doesnt take me back to where i was in the map"): the way to the character-creator set did
  not keep the player's spot (the Free Play picker, Call Skater and Swap Skater do: session.picker_transform), so the map came back
  at its start. Same in main, any map. tools/deck_viewer/main.cpp now keeps it at take_cas_enter. Checked hidden: the entry logs
  `CAS return spot 8.18,-25.85,1988.51` (the X Games spawn used). NOT checked: the way back itself (leaving Edit Skater = Finish,
  which writes the shared private/cas files: not pressed in hidden runs); the restore is the picker's existing FREEPLAY_RESTORE.
- Location photos (user: "add the photos for the locations as freeskate has the images"): 11 places show Skate 1's own picture in the
  details panel, read in place from the disc's data/fe/screens.big (source/images/locations/<photo>.rx2 + .geo): the nine of Skate 1's
  Free Skate table (its source names locator + photo), Mega Park and the DIY park. A photo is two DXT5 pieces joined as its .geo lays
  them out (`assets::decode_skate1_photo`; pause_menu_host.hpp `skate1_map_photo`). The other 23 places have no picture.
- Sky (user: "we missing the skate 1 sky"): data/content/world/models/DIST_skybox.rx2's dome and its 2048 x 512 picture
  (`assets::load_skate1_sky`), drawn through the port's sky path (marker `__skate1_sky`; map.frag draws the picture as Skate 1's sky.psh
  does, without its sun-following brightness: PROVISIONAL). The sun quad is not drawn. The picture is divided by Skate 3's postfx gain
  (bloom.frag's c254.x = 1.41, which Skate 1's own post does not have): the first version left it in and the clouds clipped to white
  (36 % of the sky's pixels pure white at the Library, 0 after; the lit sky now matches the texture-only view).
- Decals (user, a wall near the Cathedral: "decal rendering wrong ... clipped off"): Skate 1's decal coordinate is its own vertex
  element, TEXCOORD2 (Skate 3 packs it into TEXCOORD0's z / w); the loader fell back to the wall's tiling coordinate, so a clamped
  window of the graffiti atlas showed. Now read from TEXCOORD2 (world_district.cpp); a mesh without it gets (0, 0). Checked with
  `--fixed-camera` at four wall decals near the Cathedral: whole tags. NOT done: the second decal (decal2) and the ground's diffuse2.
- Colour grade: Skate 1's own nine cubes (data\colourcubes\cc_*.rgb in big/miscboot.big, tiled 32^3 like Skate 3's) picked by the
  camera's position from the world-painter colour layer (layer word 19, 344 tiles in the Sim arenas, 128 m quadtrees, region ids 0x87
  financial ... 0x99 outskirts; `assets::Skate1ColourLayer`), crossfaded when the camera changes region (DebugViewer::update_skate1_grade,
  renderer `update_colour_lut_texture`: no render-target rebuild). PROVISIONAL: the blend's 1 s (BLEND_INC is not in the source).
- Lighting (found by the first screenshot: the whole lit world was green, also with the grade off): Skate 1's materials have Skate 2's
  four-grey-lightmaps selector but no chromaticity texture, so map.frag read the raw lightmap RGB. PROVISIONAL stand-in: world_district.cpp
  marks them `__skate1_lightmap`, renderer/src/visual_map.cpp gives them the Skate 2 selected-grey path with a white chroma, and the world is
  drawn at exposure 1 (debug_viewer.cpp, as Skate 2's). Skate 1's own lightmap colour ramp (lightmapLUTTexture), ambient colour and
  shadow terms are NOT ported (research/SKATE1_WORLD.md "Lighting"): lit ground in full sun (suburbs) still blows out to white.
- FLICKER FIX (user, with a clip of the first test build at the Cathedral: "why tf is it flicking bro"): every wall, column and ground
  surface flipped each frame between a detailed and a coarse copy of itself. The BAM stream holds every 200 m cell twice: BAM.xss (CSPA)
  gives each cell a level byte, 0 = near copy, 1 = far copy of the same ground (216 + 213 cells; models 738 only near, 639 only far), and
  the loader drew both, coplanar. `visit_skate1_world` (assets/src/skate1_world.cpp) now reads the far cells last and leaves out the models
  and textures only a far cell holds: 738 models, 21,430 meshes, 4.02 M triangles (were 1,377 / 32,710 / 5.08 M); collision 1,094 and
  rails 16,764 unchanged. Checked: 16 consecutive frames at the Cathedral (`--mission-shot-every 420 435 1`, travel from University):
  mean frame-to-frame difference 12.1 -> 1.3 lit, 17.2 -> 2.3 texture-only (what is left is the skater's idle animation); Library, X Games,
  school and Plan B drawn whole; new synthetic-BAM unit test in asset_loading. research/SKATE1_WORLD.md "Detail levels". NOT done: the
  far copies as the distant level of detail (the whole city draws its near copies).
- Checked (2026-11-29, build/game Release of this worktree, hidden runs `--hidden --mute-audio --no-controller --physics-mode easy
  --profile-dir <scratch>`, the retail disc only through config.ini `skate1_data` = the user's Skate_1.iso, scratch config):
  - `skate3_district_check --skate1-data / --skate1-district <iso>`: 430 cells, 7,331 assets, 32,710 meshes, 4,798 textures, 1,094 collision
    meshes, 16,764 rails, 5.08 M triangles, 4.6 s, no decode errors. `--skate1-grade`: 344 colour tiles, 9 cubes of 98,304 bytes, all 18 X Games
    and 8 Plan B locators in their own cube's region, tile-edge continuity best for the source's child order (11,008 / 13,242 and 10,064 / 13,095).
  - Game run, map SanVanelonaSkate1 at its spawn (Library freeskate locator): WORLD_DISTRICT read from `...\Skate_1.iso\data\content\world\stream\BAM.xsf`,
    COLOUR_GRADE 9 cubes / 344 tiles; `--spawn` at X Games / Plan B / school / skate plaza / parkade: the grade switches cube with a blend
    (xgames, planb, oldtown, oldtown, park); X Games with `--no-grade` differs. Screenshots (shared notes folder / sent to the user).
  - Sky / list / photo (hidden, `--mission-entry-input 100:pause,130:select,170:tab_next,190:tab_next,<16 downs>,330:select,380:select`):
    blue sky with clouds at the Library spawn; Locations shows the entry with "(34)" (now titled "San Van"), its list opens under a "Spots" header, Art
    Gallery's details panel shows its Skate 1 photo (MAP_PHOTO fe/skate1/07_location_photo_artgallery). Photos written by
    `skate3_district_check --skate1-photo` (Library, X Games, Mega Park, DIY, Skate Plaza, School, PJ Mansion) join correctly.
  - Teleports: `SKATE3_TEST_TELEPORT=40:list;100:fe:skate1_z_xgames` in the Skate 1 world: 22 + 9 + 3 = 34 `fe:skate1_*` rows listed, the row teleports
    to 8.18, -26.85, 1988.51 (= Z_XGames); from University `60:fe:skate1_z_zen` travels (TRAVEL next map=SanVanelonaSkate1.skate) and places the skater.
  - ctest asset_loading (new tests/rendering/skate1_world_tests.cpp: cube names, layer quadrants / tiles / other layers, teleport groups, folder
    resolve), playtest_config_exposure, no_new_private_reads pass. Launcher pytest: 131 pass, 1 fails
    (test_cosmetic_builder::test_the_builder_fits_the_window_at_full_size; it fails the same on main's clone, unrelated); test_game_files / test_game_settings 21 / 21.
  - Test folder `.TESTING BUILDS\Skate 3 Community Edition - Skate 1` (first build 997961, refreshed with the flicker fix as build 990558,
    whose packaged exe gave the same 16 Cathedral frames at a mean difference of 1.2; `tools/make_test_folder.py --launcher-python ... --online-key-dir ...
    --no-addon-install`): its packaged `skate 3.exe` run hidden with a scratch config (skate1_data = the ISO) and `SKATE3_TEST_TELEPORT=80:fe:skate1_z_library`
    travelled University -> Skate 1 and drew the Library plaza. Its own gamedata\config.ini has `skate1_data =` EMPTY: pick the ISO in the launcher
    (Settings > Game > Game files and setup... > Skate 1: ISO...). Note the script rewrote `.TESTING BUILDS\skate3_map_tools.zip` (same add-on).
    Refreshed again (game part, `--skip-launcher-build`) with the decals, sky, photos and the "Skate 1" list as build 574878: its packaged
    exe, hidden, scratch config / profile / career save, travelled University -> Skate 1 Library and drew the sky (0 of 5,092 sky samples
    pure white; the build before the gain fix, 566455, had 1,842). The user has since picked the ISO in that folder's launcher.
    Refreshed once more with the tickers, wall decals, the "San Van" name and the Edit Skater spot as build 197409: its packaged exe,
    hidden, logged the 14 scrolling / 357 decal materials and its three ticker frames (1 s apart) show both bands moved.
- NOT checked: by hand with a pad; the launcher window on screen (pytest offscreen only); online; that the nine region ids map to the cube names
  as the source's static data names them (INFERRED: Z_Zen, a Financial plaza, is painted 0x88 = suburbs); the 1 s blend length (PROVISIONAL).
- Files: assets/{include/skate3/assets,src}/skate1_world.*, world_district.{hpp,cpp} (lightmap marker, decal TEXCOORD2, load_skate1_sky),
  assets/tools/district_check.cpp (--skate1-data / -district / -arenas / -grade / -grade-map / -near [shader | name | coplanar] /
  -rx2 / -photo / -sky / -attrib),
  renderer/src/{visual_map,vk_renderer}.cpp + vk_renderer.hpp (update_colour_lut_texture), renderer/shaders/map.frag (Skate 1 sky branch),
  viewer/src/{debug_viewer,retail_world}.cpp/.hpp, viewer/examples/{world_directory,mission_host,pause_menu_host}.hpp,
  missions/include/skate3/missions/runtime.hpp (MapLocation::section), tools/deck_viewer/{main.cpp,playtest_config.hpp},
  launcher/{backend,gui,tests,README.md}, tests/rendering/, tools/installer_manifest.json, research/SKATE1_WORLD.md.
  The Skate 2 map session also touches world_district.cpp / visual_map.cpp / debug_viewer.cpp: expect small merge conflicts there.
- COMMITTED on branch `skate1` (user 2026-11-29: "Yes, commit"; one commit on top of 03ea4d94). NOT merged, NOT pushed: merge and push
  go through the CE main session, on the user's word. Drifty's other work: the user confirmed (2026-11-29) there is none beyond
  387c4c03, which is already in main.

COMMUNITY EDITION: BUG TESTING ROUND 2 (2026-11-28 evening, branch `bug-testing`, committed eb5ccaf7 2026-11-29, merged into main 2026-11-29 (not pushed); the user's answers with two videos
M:\videos\Videos\2026-11-28 16-57-29.mp4 (map move) and "wind and audio missing on player.mp4" (Spot Battle Megapark vs Driifty),
their Online Fixes folder log = build 318580). Items and state:
- 1 Skate 2 GIRL: real Skate 2 spawns the challenge's set (table, rails, funbox) at the game's start; the port showed only a wedge.
  Skate 2's rule (Rust assets.rs challenge_hull_names): the CHALLENGES record's RequiredChallengeHull (inherited: the _ol game takes
  its career parent's), else the challenge name. Done: skate2_challenge.cpp reads it from the challenge record then the global
  (build + skate2_own_online_games, name fallback in both); skate2_online_places.hpp Place::hulls; main.cpp loads every non-free-
  skate Skate 2 online game's set from <Skate 2 data>/content/missions.big with the SanVanelona world (140 named, 17 with
  geometry: c_1a_* / c_2a_* contest props, gvr, m_7a_02) and switches online_host->required_hulls() on while a round runs.
  GIRL's set m_4a_01_skate_carroll_koston has no static geometry: its table / rails / funbox are tDMOData placements. DONE
  (2026-11-28 night, user: "Do GIRL next"): main.cpp skate2_set_groups() + skate2_set_objects: at San Vanelona's load each set
  group's rows via challenge::load_mission_dmos(<Skate 2 data>/content, {}, group), each model from this game's park library by
  its id (as the street objects; Skate 3 kept Skate 2's DMO ids): SKATE2_SET 36 sets with placed objects, 162 of 301 objects
  with a model (21 models missing). While an online round runs its required_hulls' objects are live props (Drop::mission
  "skate2-set:<round>"), taken away when it ends. CHECKED girl6 (scratchpad online/girl6, SKATE3_ONLINE_SHOT_EVERY=900):
  "6 set objects placed", 40 live grind rails / 6 grabbable props, screenshots show the barrier rail, the blue funbox and the
  two side ramps under the arrow (the user's Skate 2 screenshot's set). Missing models: not listed per set yet.
- 2 HUD box after a same-map move kept "Freeskate": hud_leaderboard.cpp re-runs SetupScreen when title / variant change. Built.
- 3 OOB respawn = bail: main.cpp physics_respawn_active (State69 from an out-of-bounds floor or > 300 air frames, until Teleporting
  702 ends) -> Party Play Tick wiping_out + wipeout_over; online facts (online_facts_frame.hpp respawn_started -> just_wiped_out,
  wiping). Built, not run.
- 4 audio: (a) "stuck" sound: their Megapark log plays ambience bed 07_univ_mt_high (a windy bed); the video's floor is steady
  and drops only in a black fade. Not proven a stuck voice. (b) remote run ~10 dB under the player's own: the listener's
  followed position was this game's waiting skater; now the spectated skater (main.cpp audio block, SetLocalIndex). (c) flick-
  outs for the spectated skater: remote_trick_audio (second AemsFlipAudio, private MixMap, made on first spectate) from the
  heard skater's HUD trick_key (CollisionAudioTuning::audio_trick_id_by_key) and deck spin from record axes. Checked: two
  clients (scratchpad duo_audio.ps1 -Tag spect1/spect2): B spectates A and builds the second Class_Flips; A did no trick
  (--online-turn-trick did not act in hidden runs, with or without a virtual pad), so no remote flip was heard yet.
- 5 S.K.A.T.E. glyph stance: hud_abd regular_stance = graph->natural_checkpoint_stance()==1 (Party Play + online). Built.
- 6 play-area outline online: online_challenge.hpp arena_spline (party_play::Host::arena_spline_in shared), main.cpp passes it.
- 7 out-of-range static: the round graphs already run the OOB effect (ChallengeFades slot 0, OutOfBoundsTime) and send the
  player back when it ends; only the static was missing (slot 0 inert). ChallengeFades::oob_amount (linear over the countdown,
  INFERRED) -> Party Play / online hosts' oob_amount -> main.cpp set_teleport_progress(max(marker, oob)). Not seen in a run (the
  Party Play ride-out test stayed inside: party_oob.ps1).
- 8 confirmations slow: PauseFrontEnd::holds_input (outros no longer hold the game) -> PauseMenuHost::holds_game in main.cpp's
  pad / freeze / statistics / challenge advance gates. Party Play Exit is still a full district reload by design.
- Test folder `.TESTING BUILDS\Skate 3 Community Edition - Online Fixes` refreshed to build 778002 (all of the above incl. the GIRL set, the seams fix, the list wrap, the heard skater's filter; config.ini,
  iso.txt, TU3, profile kept). Not started from that folder.
- 3 also logs ROUND_RESPAWN tick N (a long fall / an out-of-bounds surface) when a respawn is counted as a bail.
- User tested 480733: GIRL set works. Then (M:\videos\Videos\repeating sound.mp4, a S.K.A.T.E. lobby after an online move, nobody
  moving, "sounds like person rolling over cracks"): FOUND the local board's wheels flicker in and out of contact at rest after
  the arrival teleport (BOARD_ROLLING_SURFACE grounded 0/1 every frame; girl6 B log) and with the board in hand on foot; Class_Seams
  fires a transition hit on every material change, and "no contact" (143) was a material. FIX main.cpp seams block: each wheel's
  material held while it is off the ground (seams_held), no seams on foot (500s) or Teleporting; AEMS_SEAMS summary at shutdown.
  The flicker itself (a resting board's contact) is not fixed.
- User: word-wrap the Challenge Map's Sessions list ("the no sessions thing it just kinda keeps going"): mission_host.hpp
  wrap_row_text (32 characters, measured on their screenshot): a long session row continues on text-only rows; the empty message
  "No sessions right now. Start one from the Freeskate or Versus tab." in lines.
- User: "the other play audio is still wrong ... it sounds like far away". FOUND (two clients, --online-trace now prints both
  boards' MixMap outputs; SKATE3_MIXMAP_EXPLAIN=40010800:12): the heard skater's SkateBoard high-pass (output 12) = lookup 32764
  x ctl(1,0,1) input 9 "not the local player" = 1109 Hz, against 77 Hz for the local board rolling: TU3's mixer thins every
  non-local skater (since 9a487d5c, 11-17). TU3's SetLocalIndex makes a spectated skater the local one. FIX
  grain_audio_output.hpp remote_write_inputs: input 9 = 0 (local) for the heard skater, HOST also outside spectating;
  SKATE3_REMOTE_RETAIL_FILTER=1 puts the retail filter back. Checked remote4: hp 77 while A rolls 2-3 m from the camera, grain
  volume 0.15-0.20 (the own board's range). The spectate-listener change (SKATE3_TEST_SPECTATE_LISTENER=off to compare)
  changed little (remote1 / remote2).
- User (22:10, "syphrus skate 2.mkv" vs M:\videos\Videos\"syphrus skate 3.mp4", one Megapark Spot Battle run by a Skate 2
  player): "audio is still wrong". Ours went silent through every air and the pops were weak; their log: 48 landings, 0 take-
  offs, no wind for the watched skater. FIX (research/ONLINE.md "The spectated skater is the local player for the sound"):
  main.cpp online_heard_watched (the Skate 2 port's online_audio_local / SetLocalIndex): the watched skater is heard and plays
  as the local player: Contacts / grind set_local (L4 pops and landings), SkateBoard set_remote_local (both wheel slots,
  distortion; reattaches), SenseOfSpeed from its record on obj(1,8,1), the flip whoosh. Remote take-off on the record's
  is_skateboard_airborne with a 0.3 s trick latch (Skate 2 sends the scorable late, this port never). Test aids: --virtual-pad-
  input stick names + "FROM-TO/P@A-B" repeat (pad_input_tests), --online-trace "ONLINE sound edge", scratchpad duo_flips.ps1.
  Checked flips2: B watching A: take-offs with l4_cue, wind 15-22 km/h, rattle 30+ km/h; flips3 SOS_TRACE: wind dry level up
  to ~15000 while watching. Not checked with a Skate 2 sender.
- User: "when you leave a challenge you cant quit session if your host": the host's lobby column had nine rows and the crossbar
  draws eight (max_subcats): Quit Session was the hidden ninth (quit1: SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE logs the rows). FIX
  crossbar_menu.cpp: the unported Xbox LIVE rows (Contacts, XBLPartyInvite, ViewInvites) left out of the Multiplayer column, and
  the quit rows kept inside the eight slots. Checked quit2: seven rows, Quit Session 7th, taken: left the session.
- Online Fixes folder refreshed to build 355243 (all of the above; config.ini kept). Not yet tested by the user. Nothing committed.
- 2026-11-29 (user: "get going"): round 2's unrun checks. GIRL set taken away at round end: CHECKED (girl8, the host leaves:
  "its set objects taken away (the round is over)"). Party Play keeps the free-skate stance: CHECKED (party/oob1, goofy kept).
  The round-2 OOB static (ChallengeFades slot 0) never fires in the online rounds tried; what the user described is the
  online play-area boundary (Skate 2's InvisibleBoundaryManager; Skate 3's miscload.big data/boundary/<place>.xml, 822 files).
  NEW tools/deck_viewer/online_boundary.hpp (+ unit test online_boundary): static within 13 m of the edge (0.1..0.5), breadcrumbs
  only 13 m inside (respawn.hpp Scene::location), outside = sent back to the last breadcrumb (State69, counted as a round respawn),
  loop guard. CHECKED bnd1 (static 0.5 at the edge) / bnd4 (20 m outside -> back at the start). research/ONLINE.md "The online
  play-area boundary". Online free skate is held to its location's area too (retail behaviour; not run). Test aids:
  SKATE3_ONLINE_TEST_OOB=<tick>[:dx,dz|:bounds], ROUND_OOB static log. Note: duo_flips.ps1 -EnvA takes ONE item via -File.
  Online Fixes folder refreshed to build 413473 (all of this; config.ini kept). Nothing committed.
- 2026-11-29 user (a San Vanelona Spot Battle screenshot): (1) no session marker in a challenge: main.cpp marker_step refuses
  set / use while an online round or a Party Play round runs (MARKER ... refused). CHECKED mk1: placed in the lobby, use refused
  in the round. (2) the Skate 2 game's HUD box had no title: build_skate2_own_challenge never set skate3.title_id; now the
  CHALLENGES / global Title, shown through the menu's localizer (Skate 2's tables its fallback) as a literal. CHECKED girl11:
  "Can You Spell Girl?". (3) "skate 2 clients cant see my skater": NOT reproduced; the Skate 2 port hides a round's
  participants from a game not in the round, and in the lobby, unless its Show Ghost Players option is on
  (selected_session_online.rs online_remote_hidden); asked the user when. (4) online pause = overlay: main.cpp `held` leaves the
  game running under the pause menu in an online game (pad neutral). CHECKED mk1: ticks 1970 -> 2216 with the menu up.
  Online Fixes refreshed at 13:25 (refresh7) with all of this.
- 2026-11-29 user: "they see me im just the default skater" (Skate 2 players). DONE (research/ONLINE.md "Our skater in a Skate 2
  game"): the Recipe is now a Skate 2 version 1 catalog (online/remote_look.hpp encode_skate2_look; tools/deck_viewer/
  skate2_look_out.hpp build_skate2_look from the CAC record + online_play::Rig; assets read_rx2_model_skin for the part models'
  bones / inverse binds) that a Skate 2 game with Skate 3's data linked can build, with this port's own look inside as a user-
  generated stamp (`S3LOOK1:` + base64; decode_look takes it back out, so CE players still see the exact skater). Created skater
  and default skater only; a pro still sends the port's look (Skate 2 shows its default). CHECKED byte layout against a real Rust
  game's default-skater blob (scratchpad syph/cmp_looks.py; ONLINE_LOOK_DUMP). RUN against the real Skate 2 game (0.3.6 built from the tag with the key, Skate 3 data linked; scratchpad rust_peer.ps1
  -Spectate 120 -Shots 4): "character built in 112-172 ms", "shows"; its window spectating us shows Skate 3's default skater
  (notes folder skate2-sees-our-default-skater.png); without Skate 3 data linked it shows its own default (rust5); two CE
  clients read each other's look exactly (look3). Created skater not run live (none outside the user's data).
  Online Fixes folder refreshed to build 208203 (all of round 2 + this; config.ini kept).
- 2026-11-29 user tested 208203 with a Skate 2 player: "pants are red shirt is clipping" (black Adidas tee over dark jeans). DONE
  (research/ONLINE.md "Red jeans, a clipping shirt"), all in skate2_look_out.hpp: (1) the recipe sent is rebuilt from the
  profile's drawn parts (build_cac_recipe) when the record's recipe holds others (CASAssembler::Correct's arms are not in the
  record: a tank top's bare arms stayed under a tee); (2) the tints sent are the profile's `tint` lines bound to the recipe's
  component of their slot (the record bound the pants zone's red_clothing to plain jeans, which this game skips as not
  IsColourizable and the Skate 2 game dyed); (3) the body weights in Skate 2's k-th-target order per part (the face was
  scrambled; thin has no Skate 2 zone, so a thin skater shows at the base shape there). Test aids SKATE3_ONLINE_LOOK_TRACE=1,
  SKATE3_ONLINE_LOOK_DRESS=<file> (main.cpp dressed_default_record). RUN rust6 (real Skate 2 0.3.6, the user's older-profile
  tee/jeans ids + red pants zone): built 174 ms, plain jeans, sleeves fit (notes folder skate2-sees-tee-and-jeans-fixed.png).
- 2026-11-29 user: "u can still do carreer missions in online lmaoo, like reda should not be here". DONE: MissionHost::
  set_online_game (main.cpp, every frame from Session::in_game) shuts career_available / auto sign-up / Own the Spot discovery
  in an online game; leaving opens it again. Log "MISSION_ENTRY career shut / open again", "SIGNUP_CHARACTERS out: n of m".
  CHECKED reda1 / reda2 (University, fresh career with Reda's ftl_univ_02 out): 1 -> 0 on join, back to 1 after Quit Session.
  Build note: a source saved while MSBuild compiles it can be skipped by the next build (the .obj is newer); touch it.
  Online Fixes folder refreshed at 17:07 to build 292667 (both fixes; config.ini kept). Not yet tested by the user.
  User: "Commit it" -> eb5ccaf7 (all of round 2). Not merged into main (that is the user's word, through the CE main session).
ctest 231/231 after these (the boundary test added; the Skate 2 look tests in online_net).

COMMUNITY EDITION: GENERIC BUG TESTING - TO DO NEXT (2026-11-27 for 2026-11-28; session ce-mods-b, branch `online-fixes` = main
6fce1fd9 plus nothing yet; user: "this session is just generic bug testing ... add this to a list to get started on tommorow").
The user's words first, then what is known. Screenshot of item 1 (S.K.A.T.E. S4M vs driifto): the session notes folder,
side-session-notes\local_381e03af-...\todo-2026-11-28-skate2-girl-dmo.webp. Nothing started; reproduce each before fixing.
1. "skate 2 challenges sometimes have dmos like here in can you spell GIRL": DMOs in Skate 2 challenges (Can You Spell GIRL, a
   S.K.A.T.E. spot). Find out which objects show, whose they are (Skate 2's own challenge setup or Skate 3 world DMOs) and what
   Skate 2 / the Rust port shows there. Likely tied to 5.
2. "switching map doesnt switch titles of challenge if you dont like go through a loading screen": challenge titles stay the old
   map's after a map switch without a loading screen (the session moving district? the map's/HUD titles?). Reproduce first.
3. "players are in the cuscstenes for online and partyplay": the other players' skaters are drawn during challenge intros
   (NIS / cutscenes) online and in Party Play; hide them while an intro plays.
4. "hitting a OOB": an out-of-bounds hit (online?): what happens is not said yet; reproduce, ask if unclear.
5. "dmos should not be in online when its skate 3": no world DMOs in Skate 3 online games (check what TU3 / the Rust port do).
6. "leaderboard on the end of the challenge needs adding": the end-of-challenge results leaderboard (online) is missing.
7. "player positions are still framy it looks on online, it really is interpolation": remote skaters still look choppy; the
   playout / interpolation of remote frames (online_play.hpp Remote playout, ONLINE motion log lines).
8. "party play spawns you in reg, it shouldnt": Party Play spawns the skater in regular stance (should keep the player's own
   stance, goofy too).
9. "game audio is like too quiet like i can hear there loud stuff like landing but its like its too quiet": the overall game
   mix is too quiet (loud cues such as landings are heard). Compare the port's master / bus levels with TU3's mix.
10. "at some point in gameplay you just start constantly hearing a wind noise i think its the falling sound, it doesnt go away":
   a wind loop (likely the falling / air sound) gets stuck on. Find what starts it and why it never stops.
11. "when doing tricks in skate it sometimes assumes im in the oppisite stance it should take stance into account on the SKATE
   gamemode": S.K.A.T.E. sometimes reads the trick for the opposite stance; the trick to match must use the stance it was done in.
STATUS (2026-11-28, branch `bug-testing` from main 6fce1fd9, uncommitted; the user: "get going", then "Do this task here: Playtest
audio: ambience, music, emitters from retail"):
- DONE 3: online, the other players are not drawn while the round's spot intro (or its fade) is on show (main.cpp remote loop);
  Party Play's waiting players ("ghosts") are hidden while an NIS plays.
- DONE 5: in an online game on a Skate 3 map the street objects (world DMOs) are taken away and come back when the game is left
  (main.cpp world_dmo_census). Checked: "19 street objects taken away" on both clients of a 2-client round. San Vanelona and a
  challenge's own props untouched (item 1 likely means those are fine; ask).
- DONE 7 (likely cause): the frame sent online was the displayed frame's pose, blended partway between two ticks, labelled as
  the tick: up to 16 ms of wobble on every other client. Now the tick's own pose and board (as the replay records them; Session::
  wants_local). Checked: 2-client run, no backwards steps while skating; not checked on a real link.
- DONE 8: Party Play+ gives the player's own skater the stance it has in free skate when the party starts (party_own_regular),
  not skater_setup's regular default (a skater without a saved CAS record is goofy in free skate). Checked (2026-11-29, from
  round 2's party_oob run, scratchpad party/oob1): "PARTY_PLAY the player's own stance: goofy" / "natural stance goofy
  (player)"; runs before the fix logged "regular (player)".
- DONE 6 (code): Spot Battle / Hall of Meat online end with the game's results table (rank, name, points; ID_LEADERBOARD_*
  headings) and Continue; the career end-screen handler stays off it. Checked: 2-client Spot Battle at University, both games
  open it ("The Kink", Rank / Name / Points, TestA / TestB, A Continue) and close it.
- DONE 9: the playtest had no world ambience, no music and silent emitters (their log). Now all three from the retail files on
  the engine: research/AUDIO_CORE_PORT.md "Ambience, music, emitters and the region layers from the retail files".
  Checked from a playtest-shaped copy (make_test_folder.py --no-game-files, the ISO read in place, hidden --audio-out wav:):
  all four "ready" lines, bed decoded 0.71 s, music segments ~13 ms, -22 to -27 dBFS through play. Not heard by the user.
- Test folder `.TESTING BUILDS\Skate 3 Community Edition - Online Fixes` refreshed to build 318580 (this branch, the same code
  as the checked copy; --no-game-files: its config.ini, iso.txt, TU3, profile kept). Not started from that folder.
- OPEN 10: no stuck wind reproduced (a fast ride + stepping off, an 80 m drop: SKATE3_SOS_TRACE / --audio-out wav); the wind tone
  releases below 15 km/h. Ask when it happens. Round 2 (2026-11-28): the user's "repeating sound.mp4" was crack hits from a
  resting board's wheel-contact flicker (Class_Seams; fixed, seams_held); their Megapark "stuck" sound plays the windy
  ambience bed 07_univ_mt_high. Neither proven to be this item; it stays open until the user hears it again.
- OPEN 11: S.K.A.T.E. compares the scorable id (TU3 too, absolute value) and spin; stance (switch) is stored, never compared.
  Ask: wrong trick NAME (e.g. heelflip for kickflip) or should switch / fakie have to match? ANSWERED in round 2 (user: "the
  icon is not displaying based on the spawn stance of the player it always shows the icon as im in reg the trick
  registrations is fine"): the S.K.A.T.E. glyph stance (round 2 item 5, hud_abd regular_stance). Closed.
- 2, 4: answered and done in round 2 (items 2 HUD title refresh, 3 OOB respawn = bail, 7 OOB static).

LAUNCHER PLAY TIME, NO "THE CITY IS YOURS" (2026-11-29, branch `launcher-play-time` from main 5cb4c246, worktree ..\skate3-ce-launcher-hours,
side session of the CE main session; user: "also make the launcher track hours" / "remove the text saying the city is your it looks tacky")
- launcher/backend/play_time.py (new): `data/play_time.json` (total, sessions, last played, last session, seconds per profile).
  GameLauncher.launch counts a session; its monitor thread credits the running game every 60 s and the rest at exit (a launcher closed
  mid-game loses at most a minute; a step that ran far over, the PC asleep, counts as two minutes; a credit that cannot be written is
  carried to the next). Play time never stops a launch. The exit activity line says how long ("... exited with code 0 after 1 h 05 min").
- Home: the "THE CITY IS YOURS" kicker is gone (main.ui, its QSS); a fourth card PLAY TIME (total, "Last played today for ...", this
  profile's share once another profile has time). The four cards share the row evenly; the Installation card's game path is one line
  cut in the middle (whole path in the tooltip) so it no longer widens / lengthens its card. Profiles page rows show each profile's hours.
- Checked: launcher pytest 143/143 (tests/test_play_time.py, 13: service, formats, a fake game credited while running with a slept step,
  a failed credit carried over, broken play time not stopping a launch, Home card / no kicker / profile rows). Hidden screenshots of
  Home at 960x620, 1200x750, 1600x950. Test folder .TESTING BUILDS\Skate 3 Community Edition - Launcher Cleanup: launcher.exe rebuilt
  (--launcher-only).
- NOT checked: a real game session timed by hand. Not counted: a game started without the launcher, or by `launcher launch` (CLI) past
  its start (the CLI process exits at once).
- COMMITTED (user: "Commit it") on branch `launcher-play-time`: not merged into main, not pushed.

COMMUNITY EDITION: EDIT SKATER: UNDERSHIRT PICKER FOR OPEN JACKETS, TAKE A TOP OFF (2026-11-29, branch `edit-skater` from main 03ea4d94, worktree
..\skate3-ce-edit-skater, side session of the CE main session; user: "the outtorsos in skate 3 that select a white undershirt that
actually uses the same UVs as the normal shirts have a button that when clicked takes you to the normal tshirt select menu so you can
pick the undershirt")
- Research (research/CREATE_A_SKATER.md "Undershirts"): the tops that ask for an inner torso are the open jackets / zip hoodies /
  open shirts (`InnerCutTypeRequired`: 18 models, 157 shop parts; male "under open long sleeve", female "under shortsleeve"). The game
  has exactly two InnerTorso parts, a male and a female T-shirt mesh with a white picture (`cac_cloth`, diffuse / decal2 / normal, the
  same channels as every T-shirt). The port always derived the record's inner torso (the white one); a player could not pick one.
- Done: a T-shirt's picture on the retail inner mesh is one more InnerTorso part (`PartDb::add_undershirt_parts`: 478 with the DLC
  data, one per picture, pack tees included; the grid never lists InnerTorso parts). Edit Clothing gets an **Undershirt** row (option
  120) while the worn style of the top needs one (a jacket's closed style has none; stepping the wear style row to the open style adds
  it). A opens the normal T-Shirts list titled Undershirt (Filters and search work): first the plain white one (the remove slot, puts
  the retail one back), then the T-shirt worn under the top (check mark, the highlight starts on it); highlighting previews it under the
  top, A wears it and returns to the top's Edit Clothing, B leaves it as it was. The choice is the record's InnerTorso part: kept while
  a top that needs none is worn, saved in SKATER.P (and the recipe) and read back, and in the profile text going into the game. The
  inner torso is never cloth (cas_live_skater.hpp). The 6 colour-mask blank tees are not offered.
- Checked: ctest cas_dlc_tests (both databases: every top that asks has the retail inner of its cut; every plain T-shirt has its
  InnerTorso part; the session picks one, an open jacket's profile text names it, a top without a need hides it and the choice
  stays, Finish writes it and the saved skater reads back), cas_geometry / cas_material / cas_retail / custom_cosmetics /
  memcard_save / skater_setups tests, no_new_private_reads: all pass (build/game Release). Hidden runs (`--hidden --mute-audio
  --no-controller --physics-mode easy --scene-picker --cas`, scratch profile): male Track Jacket and Coaches Jacket, female Track
  Jacket: Option 2 adds the row, the list, the preview, the pick (Trefoil Tee, Gonz Tee), the plain white one back, B; the Trefoil Tee
  worn and under the jacket have the logo and hem tag in the same place (same UVs); the Example PBR Tee (a pack tee) goes under a
  jacket too.
- Not checked: by hand with a pad; online (other players build a skater from its profile text, so they should see it: unseen);
  a long-sleeve T-shirt's picture on the short-sleeve mesh (its sleeves are under the jacket's);
  the undershirt is not recolourable (the Colour rows still tint the top only); searching the jackets list, then picking an
  undershirt, ends that search (a list entered again starts unfiltered). memcard_save_tests' CasSession check did not run here (no
  local/saves).
- Test folder (user: "make a test folder so i can try it"): `.TESTING BUILDS\Skate 3 Community Edition - Edit Skater` in the clone,
  build 215092, refreshed with the take-off entries as build 785629, then with the pants one as build 113134 (tools/make_test_folder.py, `--no-addon-install`; launcher.exe + skate 3.exe + gamedata). The exe holds the feature
  (strings checked) and starts clean hidden; the Edit Skater flow itself was checked in build/game's deck viewer, not through this
  exe's crossbar. The run also rewrote `.TESTING BUILDS\skate3_map_tools.zip` (the add-on zip, from this branch's add-on).
- TAKE A TOP OFF (user, after trying the folder: "we are still missing the buttons on normal shirts n shi to take them off so if you
  have a shirt on you just cant take it off"): the five top lists (T-Shirts, Button Shirts, Hoodies, Jackets, Sweaters) now start
  with the remove entry the hats / glasses lists have ("Remove Item"). It gives the bare torso (`remove(outer_torso)`: the first
  skinned torso of the skater's gender in the arm's tone, isTopless; the code was already there for the tattoo flow's shirt toggle;
  `bare_torso_part()` now shared). Highlighting it previews the bare torso; a top list opens on the top that is worn (index 1), not
  on the remove entry (whose preview would show the skater shirtless at once). Retail's IsNullablePartSlot has no OuterTorso, so this
  is HOST. Checked in the deck viewer (hidden): T-Shirts (take off the worn tank, reopen: the list starts on remove) and Jackets (wear
  the Track Jacket, reopen: opens on it with the check mark, left = shirtless preview, A = shirtless in Merchandise); Button Shirts,
  Hoodies and Sweaters use the same list code, not looked at one by one. PANTS TOO (user: "pants do shoes dont"): the Pants list gets
  the same Remove Item entry; the game has no Underwear parts (0) and no bare-leg-only state (the Leg parts are the skin under a
  pair of shorts / jeans: removing the pants with no pants part leaves no lower body), so it puts on the white retro shorts, the
  retail's own stand-in for no pants (the lower tattoo view, sub_825FB8C8; `bare_pants_part()`, shared with `toggle_pants`); the
  pants colour is cleared as for any newly worn item; the list opens on the worn pants; highlighting the entry previews the shorts.
  Checked hidden (male: Grass Roots Denim -> Remove Item -> the white retro shorts with the red trim; female not run, the shorts'
  part ids exist for both genders in cas_dlc_tests). Shoes: left alone (user). cas / custom cosmetics / memcard ctests pass.
  The test folder was refreshed (see its line below).
- COMMITTED on edit-skater (user: "cool push it all to main"); merged into main by the CE main session (merge commit, cas ctests
  rerun on the merge).

COMMUNITY EDITION: CHEAT CODE ONION: EVERY HAT 5X BIGGER (2026-11-29, on main, CE main session; user: "add a cheat code to the game
where you type onion and makes all the hats in the game 5x bigger use the scale shi that miniskaters uses to do this")
- assets/cheat_codes: HOST record `onion` (id 100) after TU3's eight, State::onion, kOnionHatScale 5; a toggle in every mode (no
  free-skate gate), kept when leaving free skate clears the TU3 toggles, never saved. Popup "Onion hats: every hat is 5x bigger" / "off".
- DebugViewer::set_hat_scale (called each frame beside mcfly's trucks): each skater model's "Retail_Hat" vertices scaled in bind space
  about the hat's own base (its box's bottom centre), so it stays seated on the head (user: "Seat it on the head" over the first, Head-joint pivot), for the player and the living world's skaters
  (their bundles re-skinned). A new skater or Edit Skater's body-shape positions start at 1 and are rescaled the next frame.
- Checked: ctest cheat_codes_tests; hidden runs typing `onion` in Extras (--menu-input): 4116 hat vertices rescaled with Eric Koston
  (--character private/cas/marquee/eric_koston.s3skater) as the player; screenshots with / without and on-then-off: the cap 5x,
  seated on the head; off again = as built. Not checked by hand or with a pad. Only skater models' "Retail_Hat" parts: pedestrians are not covered.

COMMUNITY EDITION: CUSTOM MAPS DRAWN FAST: NEAREST FIRST, LEVELS OF DETAIL, MAP PICTURE CAMERA (2026-11-29, branch `map-packs` after
8c13399c, worktree ..\skate3-ce-blender-challenges; session ce-mods-a; user: "only getting like 150 fps in a map thats tiny ... are
you doing lod generation while compiling the map ... optimizes performance ... 500fps is good target", "have a item that you can
place in the blender plugin thats a camera that camera when the map is compiled renders ingame from that position to get the
thumbnail"). research/CUSTOM_MAPS.md "Drawing custom maps fast"; docs/CUSTOM_MAPS.md "Share a map", "Limits".
- FOUND (RENDER_STATS, SKATE3_GPU_PASSES, new SKATE3_MAP_FRAGMENTS=1 counter): snow sesh 1440p 6.3 ms GPU (158 fps) vs University
  3.0 ms, all in the scene pass: 3.0 fragments shaded per pixel (University 1.85): HOST blocks drawn in export order.
- Renderer: ClusterCullOptions::front_to_back (one range per cluster, nearest first per cull mode) for HOST-block maps and pack
  LOD islands: 3.0 -> 1.76 per pixel, 6.35 -> 3.16 ms GPU (paced); SKATE3_FRONT_TO_BACK=0 for A / B. A depth pre-pass tried
  after it: no gain (the rest is MSAA edge shading), removed.
- Map packs: LODS (map_pack.cpp build_lods + assets/mesh_simplify.cpp): 32 m cells, two simplified levels (48 m / 128 m), borders
  locked; game: custom_map lods / visual_lods, debug_viewer attach_map_islands -> islands with lod bands, cull lod_select, shadow
  casters level 0 only. snow sesh: 387k -> 69.6k / 32.4k levels, pack 8.5 MB, same picture at the spawn.
- Map Picture camera: add-on role "picture" (Add panel, at the 3D view's eye; checks; 18/18 add-on tests in 5.2); the packer starts
  the game again hidden with --picture-camera (the --fixed-camera path, player hidden via DebugViewer::set_player_hidden) and its
  screenshot replaces the pack's PREV (replace_map_pack_picture, re-sealed under a new id). Seen on a copy of the user's map.
- Checked: ctest 231/231 (map_pack_tests + simplifier / LODS / picture checks). Not checked: the 500 fps target
  (another game shared the GPU during the uncapped runs; paced GPU time is now on par with University, MSAA edges are most of
  the rest), Blender 4.2 tests after the picture change, the picture camera through the release (playtest) exe.
- COMMITTED d3d1393f on map-packs (user: "Commit and merge"); main ca75a912 merged in; fast-forward of main asked of the CE
  main session. Not pushed.

COMMUNITY EDITION: NO BIG-AIR SLOW MOTION (2026-11-29, on main, CE main session; user: "we still have the skate 2 gap slowdown where
going into a big ramp like slows you down get rid of that", then "its not just skate 2 map its a feature from skate 2 youve accidentally
added to here"; asked what it looks like: "Everything slow-mo", "Every big ramp")
- main.cpp no longer reads slowmotion_controller/default, so the camera graph's SlowMotionController (Air.MegaParkAirBugFix, predicted
  air > 2 s) posts no sim rate: the clock stays at 60 Hz on every map. The camera side and sim_rate.hpp are kept; research/PARTY_PLAY.md
  section 18 has the note and the TU3 findings.
- Checked: batch run DownTown `100 launch 6 90 14`, SKATE3_SIM_RATE_LOG=1: before, the timer fell 59 -> 35 Hz from tick 104; after,
  no SIM_RATE lines. With online_speed on (the configs' default) the old code already held 60 Hz, so a player who saw it ran with
  online speed off. Not in a playtest build yet.

COMMUNITY EDITION: LAUNCHER: COSMETIC BUILDER FITS THE WINDOW (2026-11-29, branch `launcher-builder-fit` from main 87f515f3, worktree
..\skate3-ce-launcher-builder, side session from the CE main session; user, with a screenshot of the page squashed at ~1200 x 750:
"cosmetic tools is completly broken with the smaller UI").
- Cause: LAUNCHER CLEANUP made only the Controllers page scale itself; the builder's three fixed columns (pack <= 330, item editor with
  a 4-wide picture grid, preview >= 380) need ~1400 px, so at 1200 the editor was a sliver and at 960 x 620 the pack fields were squashed.
- gui/cosmetic_builder_page.py: New / Open Pack / Open Project / Save Project in a File menu (Export .sce and an orange Install & Enable
  stay); the pack column (270) and the item editor scroll vertically, no sideways scrolling; form rows put the name above the field
  when narrow; combo boxes no longer widen the page (and show long entries from their start); picture slots wrap (the Controllers
  page's FlowLayout); the preview is the third column when the page has room (LEFT_WIDTH + EDITOR_MIN + PREVIEW_MIN + gaps, true at
  1200 x 750), else the item editor and the preview are two tabs, Item and Preview (user: "make the render preview a tab when scaled
  small"); a finished render brings the Preview tab to the front. Title COSMETIC BUILDER styled like the other pages; main.qss
  primaryButton orange.
- Checked: launcher pytest 130/130 (+ test_the_builder_fits_the_window_at_full_size: 1600, 1400, 1200 side by side; 960 tabs; nothing
  cut off at the side); offscreen screenshots 960 x 620 (both tabs) / 1200 x 750 / 1600 x 950. Test folder Launcher Cleanup's launcher.exe rebuilt
  (--launcher-only; its game is still build 805356). Not checked: by hand on screen.
- COMMITTED on launcher-builder-fit (user: "Commit and push"); fast-forward of main and the push asked of the CE main session.

COMMUNITY EDITION: SKATER XL MAPS: ONLY THE LINKED FOLDERS (2026-11-29, on main, CE main session; user: "can we remove the hardcode
for the skaterxl maps from main cause when i link shi it bugs out and shows 2")
- `skaterxl_map_folders()` (viewer/src/custom_map_world.cpp) no longer adds Documents\SkaterXL\Maps and \mod.io\mods by itself: only the
  folders linked in config.ini `[maps] skaterxl_maps` (launcher Folder... picker) or `--skaterxl-maps` are read. `find_custom_maps` drops a
  file reached twice (case-insensitive normal path) before sorting. Default config.ini text, docs/CUSTOM_MAPS.md, research/SKATERXL_MAPS.md
  updated.
- Checked (build/game Release, hidden runs, CUSTOM_MAP locations): no link 0; Maps 97; SkaterXL + Maps 97; Maps twice (lower case, /) 97;
  Maps + mod.io\mods 105 (what the old built-in folders gave). ctest playtest_config_exposure passes. Not in a playtest build yet.
- Players who never linked a folder now see no Skater XL maps until they link one.

COMMUNITY EDITION: MAP PACKS (.s3map): ONE-WAY, SEALED, SMALL (2026-11-28, branch `map-packs` from 46d8b47f, worktree
..\skate3-ce-blender-challenges; session ce-mods-a; user: "want a build system that packs everything for sharing to people ...
a optimized file format for sharing", then "dont let a user open a map pack this should be a 1 way packing that builds it into
better data format for both size and loading on speed maybe generate lods, this is for security more than anything so people
after the fact change it to cheat"). research/CUSTOM_MAPS.md "Map packs"; docs/CUSTOM_MAPS.md "Share a map".
- The game packs: `skate 3.exe --pack-map <map.blend> [<out.s3map>] [--blender <exe>]` (main.cpp pack_map_command, before
  the playtest layout; S3PACK lines). custom_map_world build_map_pack: Blender exports into a temp folder, then
  viewer/map_pack.cpp write_map_pack: TEXS -> TEXB (assets/bc_encode.cpp BC1 / BC3 + every mip; faded-glass and emission
  images stay RGBA8), MESH welded, INFO keeps the .blend's file name only, the rest byte for byte.
- Sealed (map_pack.hpp v2): META readable; MARK (INFO, OBJS, PREV, GAME) stored and MAP LZMS-compressed, each AES-256-GCM
  (bcrypt) with HMAC(map pack key, id), header + META in the associated data. Key: release_gen.cpp
  SKATE3_MAP_PACK_SECRET = SHA-256("skate3 community edition map pack\0" + release key), online::map_pack_secret(), set by
  main first thing; no version in it. A changed / foreign / other-version pack is refused with a popup sentence, not listed.
- Online: custom boxes' wire keys add /map=<gameplay hash> (SHA-256 of MATS, COLL, RAIL, OBJS as exported;
  custom_map_gameplay_hash: a pack's sealed one, a .blend's from its last export), so only the very same skated map meets.
- Add-on 0.4.0: Pack for Sharing (Map panel > Share, File > Export) runs the game's --pack-map (needs the game path in the
  preferences); no Open Map Pack, no .blend in packs; pack.py and the exporter's pack mode gone (export_map.py as on main).
- Seen: map_pack_tests 26/26 (wrong key, changed byte, changed META, newer version refused; hash follows collision not
  textures); ctest 231/231; add-on 17/17 in Blender 4.2 and 5.2 with SKATE3_EXE (the real packer). snow sesh (scratch copy):
  export 69.1 MB -> pack 8.1 MB (LZMS; 11.6 MB XPRESS), read + checked in 267 ms, same picture as the .blend; a pack with one
  byte flipped: "can't be played ... changed since it was packed", University instead.
- FOUND: with SKATE3_EXE set, the add-on test play_in_game_messages ran Play in Game, which saves the open file: it wrote the
  test-modified scene over maps/ExamplePlaza/ExamplePlaza.blend (restored from git; the test now hides SKATE3_EXE there).
- Test folder Blender Challenges refreshed 22:42 with this build and a launcher rebuilt from it (user: "were missing the new
  launcher changes": earlier refreshes used --skip-launcher-build, which copies the worktree's launcher\dist as it is, and
  that was built before main's launcher cleanup was merged). Launcher tests 129/129; SCEPatchRuntime.dll restored.
- COMMITTED on map-packs as 689ed3a7 (user: "merge into main but keep your build"); main ab6608fb (exe icon) merged in.
  Not done: LODs (no level-of-detail switch for custom maps in the renderer yet).
  Not checked: online with two clients on the new key, the buttons by hand in Blender's UI.

COMMUNITY EDITION: SKATE 3.EXE ICON (2026-11-28, on main, NOT BUILT YET; user: "make sure the exe has the proper icon like the
skate 3 cpp does cause atm it doesn ... dont build yet just make a note of it").
- Why it had none: build/game and build/playtest had cached SKATE3_APP_ICON = private/branding/skate3.ico, which CE never had, so
  tools/deck_viewer/CMakeLists.txt skipped the .rc and the exe got Windows' default icon.
- Fixed: the user's skate3.ico (the same file as skate 3 cpp's local/branding, sha256 b661d21e...) copied into CE's ignored
  local/branding; the CMakeLists now looks again (FORCE) when the cached icon path is missing.
- NEXT PLAYTEST BUILD: check the configure picked up local/branding/skate3.ico (CMakeCache SKATE3_APP_ICON,
  build/<preset>/tools/deck_viewer/skate3_app_icon.rc) and that skate 3.exe shows the icon in Explorer and the title bar.

COMMUNITY EDITION: BLENDER LIGHTS: AREA SHAPES, POWER, NIGHT ONLY (2026-11-28, branch `blender-challenges`, worktree
..\skate3-ce-blender-challenges, on top of the Session Spots work below; session ce-mods-a; user: "lighting for area lights does
actually do area lights just does point lights", "lights should be able to specified as night time or not in the skate 3 blender
plugin", "this light is at 10000.0 it should be filling the room i dont think its taking into concideration the power").
research/CUSTOM_MAPS.md "Blender lights" and the LITX row; docs/CUSTOM_MAPS.md "Blender lights".
- Was: LITE gave a light only a size from its power (clamped: 4000 W and up all Large), no colour or shape, and every map light
  was a Street Lamps night lamp, so by day under the retail sky nothing lit.
- Now: export_map.py light_record + LITX chunk (kind, colour, watts, radius, spot cone, area half extents, Custom Distance,
  s3_night_only); custom_map.cpp reads it; debug_viewer.cpp custom_map_lamp (w = P / 1000, area x 4, reach from power);
  HostLampStyle day / physical / shape; vk_renderer.cpp host_lamp_shapes + colour bits 30 / 31, day lights sent whatever the
  Street Lamps setting; map.frag host_lamp_reach's physical branch (inverse square, area from its rectangle's nearest point,
  one-sided) and host_lamp_level per lamp. Blender lights draw no lamp-head glow. Add-on: Night Only on a light (Object
  panel). Emissive objects' lights unchanged.
- Seen: hidden tunnel tests (scratchpad lighttest) before / after, point / spot / area / night-only, Street Lamps On; University
  with Street Lamps On matches main except moving things. Add-on tests 16/16 in Blender 4.2 and 5.2; ctest 229/229.
- Party Play stance: traced (the user's last_run.log: The Legend set "regular" from SkaterSetup's default with no saved record,
  free skate rides the default skater's goofy) and fixed, then taken back out on the user's word ("another branch fixes the pp
  stance thing"). Nothing of it is on this branch.
- Follow-up (user: "its over exposing it massivly", with a Cycles view of the same scene nearly black): the map had a 10000 W
  strip hidden with the eye and two 0.2 W strips showing; the export sent all three. Now a light hidden in the viewport (eye,
  collection, exclusion) is left out (export_map.py light_shown; panel says so; test). Area lights use Lambert's polygon
  formula (exact; the nearest-point version was 2.48 x too bright under a 25 m strip). The user's map re-exported headless:
  only the two 0.2 W strips. ctest 229/229, add-on tests 16/16; test folder rebuilt 17:51.
- COMMITTED on blender-challenges as 6b1f5111 with the Session Spots work below (user: "commit it merge to main"); main
  0fb968b6 merged in (46d8b47f), main fast-forwarded to it. Not checked: Dynamic Lighting on with these lights, real night skies, the panel by hand in Blender's UI, a
  side-by-side of the game and a Blender render at the same power.

COMMUNITY EDITION: BLENDER CHALLENGES: SESSION SPOTS + TURN TIMES (2026-11-28, branch `blender-challenges`, worktree
..\skate3-ce-blender-challenges, from main 6fce1fd9; session ce-mods-a; user: "theres 2 kinds of spots in skate 3 a session spot
and a spot battle, we need both", "anything that requires times too, eg spot battles games of skate hall of meat 1up, they need
the ability to set the time cause some challenges need to be like 1.05 like megapark just allow the person to enter a number of
minutes"). research/CUSTOM_MAPS.md "Session Spots and turn times", docs/CUSTOM_MAPS.md "Challenges".
- RECOVERED: a Session Spot is a Spot Battle (53) whose record has CumulativeScoring true (Megapark, Rosalita Park ...); every
  type's turn time is the record's TimeLimit (s; Megapark 65 = the timer's 1:05).
- Add-on: type `session_spot`; Turn Time (min.sec, stored seconds in s3_time_limit) on every type; ExamplePlaza.blend regenerated
  (Blender 4.2) with a Session Spot "Bank Session" (65 s). Add-on tests 15/15 in 4.2 and 5.2.
- Game: custom_party_play.hpp custom_games puts TimeLimit (every type) and CumulativeScoring (Session Spot) over the template's
  record (Host::Custom::fields); the online Custom Maps tab has a "Session Spots" heading; a box's own rules are in its online key.
- Seen (hidden Party Play, ExamplePlaza, `--menu-input ready/F:select` answering the ready screens, SKATE3_PARTY_SHOTS):
  Session Spot "runs on the retail game ots_dwtn_02_ol with TimeLimit 65, CumulativeScoring true", every turn 64.98 s, 4 turns
  of 2 rounds, board "Bank Session / Session Spot", timer 1:04, DPO "Score 0 / 0"; Spot Battle "Ledge Lord" 15 s and no variant
  line; on a scratch copy S.K.A.T.E. 40 s, Hall of Meat 30 s, 1-Up 50 s all start at their box's time.
- Fresh build `--preset game` Release; ctest --preset game 229/229. Test folder: .TESTING BUILDS\Skate 3 Community Edition -
  Blender Challenges (make_test_folder.py; installs the add-on into the newest Blender).
- COMMITTED with the lights above (6b1f5111). Not checked: online with two clients after the key change, real pads, the panel by
  hand in Blender's UI (only the headless tests).

COMMUNITY EDITION: LAUNCHER CLEANUP (2026-11-28, branch `launcher-cleanup`, worktree ..\skate3-ce-launcher-cleanup, from main
6fce1fd9; user: "the launcher ... got a bit cluttered and i think the mod cards do with some work ... clean up the settings and
the mods and also remove the autoscale thing from every tab but the controller config"). launcher/README.md "GUI behavior";
session log: side-session-notes ce-launcher-cleanup.md (before / after screenshots beside it).
- Autoscale: only the Controllers page scales (gui/ui_scale.py WindowScaler on ui.controllersPage, fitted to ui.pages while
  it is in front); sidebar and other pages full size; window minimum back to 960 x 620.
- Mods: cards drawn by gui/mod_cards.py (picture / initials tile, badge, name, version / author, on-off switch that does not
  open the card); All / Enabled / Built in / Installed, Grid / List; details panel with picture, info table, close.
- Settings (sidebar "Settings"; Open Logs moved into it): Game = config.ini rows in cards with switches, [mods] switches left
  to the Mods page; Launch = executable / options / logs; Developer = developer mode + [dev] testing settings (a second
  GameSettingsPanel). Writes reload the file first (both panels and the Mods page write it).
- FOUND and fixed: GameSettings.save's os.replace refused "Access is denied" ~1 in 6 while config.ini is watched (the change
  was lost with "Could not save"); now retried for up to 0.5 s. Deferred refresh / reload callbacks use widget-owned timers.
- Checked: launcher pytest 125/125 (six guarded runs green), offscreen screenshots 960x620 / 1200x750 / 1600x950.
- Test folder (user: "make a build in .testing build"): .TESTING BUILDS\Skate 3 Community Edition - Launcher Cleanup, build
  805356 (tools/make_test_folder.py from the worktree: game = main 6fce1fd9's code, cmake --preset playtest in
  worktree build\playtest, private junction + own .deps like the other worktrees, SKATE3_FILES = skate 3 cpp's, ISO / TU3
  hard-linked; launcher.exe built by build.bat onefile, its tests 125/125; --no-addon-install). make_test_folder rewrote
  the shared .TESTING BUILDS\skate3_map_tools.zip with main's add-on: restored to the blender-challenges version it was.
  launcher.exe started offscreen once (QT_QPA_PLATFORM=offscreen, 10 s, then stopped): it adopted the folder's game,
  verification valid.
- COMMITTED on launcher-cleanup as 5b430fb7 (user: "Commit it"; the rebuilt launcher/assets/runtime/SCEPatchRuntime.dll
  from build.bat left out, restored). Not merged, not pushed. Main has moved since (dad73e78): no launcher changes there;
  a merge conflicts only in HANDOFF.md (both entries prepended: keep both).
- Round 2 (user: "make it so you can use the scrollwhell on scrollable areas ... make the scoll use the smooth one", "round
  the corners and clean up the top bar"): gui/widgets.py WheelGuard now scrolls the nearest scroll area that can move (inner
  list at its end -> the page), with an eased 240 ms slide per notch (110 px at 3 lines), touchpad pixels direct, item views
  switched to per-pixel; boxes still only take the wheel when focused. FOUND: the old guard sendEvent'ed the wheel to the
  box's parent, and Qt does not propagate non-spontaneous wheel events, so over any box the page did not scroll. Window:
  main.ui sidebar full height, titleHost moved into a mainColumn above the pages; gui/titlebar.py draws its own minimise /
  maximise-restore / close (no logo); mask removed, MainWindowForm radius 10 + 1 px outline, [square="true"] when
  maximised; sidebar / logo drag the window; begin_edge_resize shared. tests/test_wheel.py (4). pytest 129/129. Test
  folder's launcher.exe rebuilt (--launcher-only; add-on zip backed up and restored again: another session had rewritten
  it at 19:15).
- Round 3 (user: "new screenshot for the thing at the top", scroll steps "wayy to fast make the scroll like half the
  speed"): assets/images/community_header.png = the user's screenshot (1682 x 836, 1.3 MB; was 2560 x 1440, 5.7 MB),
  CoverImageLabel.set_source(focus=(0.5, 0.3)) so the crop keeps the skater's head; WheelGuard.PIXELS_PER_NOTCH 110 -> 55.
  pytest 129/129; test folder launcher.exe rebuilt (add-on zip backed up / restored again).
- Also fixed: tests/test_ui_scale.py's fixture read a real XInput pad (only DeviceManager.start was stubbed; the page reads
  XInput on every tick): it now sets backend.controllers.devices.WINDOWS = False.

COMMUNITY EDITION: EDIT SKATER / COSMETICS WORK OF 2026-11-28: WEAR STYLES, HEX COLOURS, SLIDERS, EVERY ITEM RECOLOURABLE, MOUSE LOCK
(session ce-mods-c, branch `cosmetic-builder`, commit 7cb391f3; merged into main and on GitHub since 0fb968b6. These bullets were
appended to the end of the Skater XL entry; moved here unchanged, old text 8c13399c L422-466. Where they say "not merged", it is merged now.)
- 2026-11-28 (user: "if say someone picks like shortsleeve tshirt it default gives it the alternate modes cause all of the
  different "modes" use the same uvs"): custom items get their model's retail wear styles (custom_cosmetics.cpp: the base
  variant's wear-style group on the slot's other models -> CustomCosmetic::styles, materials with the item's texture, parts in
  the item's group; research note "Wear styles"). Tee low hem, sleeves pushed up, open shirts / jackets, hood up, caps x5;
  jeans have none (retail). Checked: ctest 230/230 (custom_cosmetics checks the groups), Edit Clothing in the game (Sunset Tee
  Option 2 = low hem, Neon Cap Option 2 = 45 degrees, same image). Custom Cosmetics test folder build 886698. Committed on
  cosmetic-builder in 7cb391f3 (on main c622a953).
- 2026-11-28 (user: "make so every type of cosmetic can have recolorable Shi and have proper hex selector instead of just preset
  colours"; chosen: whole item tints, sliders + typed code, every colour row): record colours may be "#RRGGBB" (cac::hex_colour;
  colour_tones / colour_preset / nearest_colour in create_skater.cpp: the nearest preset stands in for value strings and the
  saved palette id, the exact colour in the saved rendered values and read back from them); custom items are colourizable in
  every slot (cas_live_skater multiplies the image; a zone-default colour leaves them in their own colours; a preset picked for
  one is stored as hex); shoes colour slot 13 (record.txt); Edit Skater rows 116..119 Hue / Saturation / Brightness / Colour
  Code (TextEntryPopup cas_hex_entry_) under Skin, Hair, Eyes and Edit Clothing. Eyes and retail decks take the nearest preset
  (their colour is a part swap). Checked in the game: Hair slider + typed #FF00AA, custom tee #3366FF, custom shoes #00CC66
  (scratchpad/builder/hex3_*); memcard_save_tests round-trips a hex top; ctest 230/230, pytest 100/100. Custom Cosmetics test
  folder build 625134 (both features). Research: research/modding/CUSTOM_COSMETICS.md
  "Recolouring and hex colours". Committed on cosmetic-builder in 7cb391f3 (with the wear styles work).
- 2026-11-28 (user: "can they have colour/brightness they represent and also make it controllable with a mouse along with the
  controller"): the Hue / Saturation / Brightness rows draw gradient bars with a knob filled with the current colour
  (CreateSkaterScreen::colour_bar via shape_override on mMorphLine / mKnob); the mouse drags them (pointer() from main.cpp,
  mouse_sliders per tick; test hook --menu-input mouse=x/y/down). Also fixed: rows past the 6th ran under the description box
  (hide_blurb hides it in these menus: Hair 7 rows, Eyes 9); eye / deck presets have a black base, so hex eye colours always
  took the first preset and the sliders read #000000 (preset_rgb: the swatch); the code row was stale after a slider was let
  go just after a 12-tick commit. Checked in the game (scratchpad/builder/slider*): Hair drag Brightness + click Hue, Eyes
  click Hue -> blue eyes, Skin bars. Research: research/modding/CUSTOM_COSMETICS.md "The slider rows". Committed in 7cb391f3.
- 2026-11-28 (user: "make retail shi recolorable too so like EVERY item be recolorable, why is i lagging so much when applying
  the color too to the custom shi just multiply it like the customizable clothes"): every shop item has Edit Clothing colour
  rows (retail items with a colour mask keep the game's two-tone tint; the rest, and pack items, are multiplied whole on the GPU:
  bank word 14 / strip word 5, s3_diffuse_grad in map.frag via tools/generate_character_shader.py); host colour slots 14..20.
  The lag was a full skater rebuild + scene re-upload (~0.6 s) per colour step: a recolour now patches the shown banks in place
  (CasLiveSkater::retinted, DebugViewer::patch_character_maps), the sliders commit every 2 ticks. Checked in the game
  (scratchpad/every/*, mouse drags in hidden runs, every step "CAS recoloured revision N in place"): retail trucks (slot 16)
  and a retail adidas graphic tee tinted whole from their own colours, a retail colourizable tee through its mask, a pack tee,
  the PBR Sunset Tee's base colour (emissive stripes untinted); a hex on a tee kept across Finish + reload. ctest 230/230
  (cas_material_tests RECOLOUR 21/21 variants). Not checked in the game: Accessories (glasses / wrist / necklace / ring) and
  piercings (hidden runs could not open Accessories: the menu input landed in the Glasses grid without the movie
  following; looks older than this work), colour decks under a hex. Research: research/modding/CUSTOM_COSMETICS.md "Every
  item" and "GPU tint". Committed in 7cb391f3.
- 2026-11-28 (user: "when your in the menu the mouse dissapears when selecting shi so lets only disable the mouse when in actual
  gameplay" + "select off the default colors when im not on it"): the Mouse Lock (Custom Logos' Control Settings row, default
  on) hid the cursor on any click, menus too; now it lets go while a menu is up (MouseLock::set_menu from main.cpp) and comes
  back in gameplay (not checkable in a hidden run: the lock needs the real window). The preset row highlights no swatch for a
  colour that no preset is (shown_colour_index; checked in the game on a retail tee: own colours, a hue drag, then right on
  the presets picks the next one). Committed in 7cb391f3 (cosmetic-builder; not merged into main).

COMMUNITY EDITION: DEBUG CAMERA TOGGLE ON D-PAD LEFT + RS (2026-11-28, on main; user: "can you make a small change to main where
debug cam bind is left on the dpad and rs in").
- Graphics Overhaul 1.11.1 (builtin_mods.cpp GraphicsOverhaul::frame): with Control Settings > Debug Camera On, D-pad Left + right
  stick click (pressed together, rising edge) toggles the debug camera like F2. Both stick clicks no longer do: they are also the
  bail chord LT+RT+LS+RS. D-pad Left is the Manual Cam's zoom, so the frame that toggles it off may zoom a step.
- mods_check (mods_builtin) checks: both clicks do nothing, D-pad Left + RS toggles once, holding does not repeat, RS alone does not.
  research/modding/STREET_LAMPS.md "Buttons moved off the D-pad", MOD_SYSTEM.md version list, docs/MODDING.md.

COMMUNITY EDITION: ONLINE FIXES + CUSTOM CHALLENGES ONLINE (2026-11-27, branch `online-fixes`, worktree ..\skate3-ce-online, from main
0eb0d76b; session ce-mods-b repurposed for online bug fixes; user: "skate 2 missing custcenes, the spawn locations for skate 2
starts are incorrect too", "custom challenges from blender should be able to loaded in online too, change the challenges that
blender plugin has too to be party play and online challenges we dont care for the story at all", "only our client to our client
needs to be able to connect but needs to work through the existing skate 2 servers"). research/ONLINE.md "Spawn points and Skate 2
intros", research/CUSTOM_MAPS.md "Party Play and online", docs/CUSTOM_MAPS.md "Challenges".
- Spawns: online_challenge.hpp online_spawn (posID spawn point + the Rust sixth rule) for teleports; NEW sync-point teleport (the
  native passes its location; resume_sync moves the local skater off board); San Vanelona arrivals at the global locator's spawn
  point (skate2_online_places.hpp Catalog::spawn). Skate 2 intros: nis_show reads Skate 2's data/big for skate2_own rounds.
- Blender add-on: only S.K.A.T.E. / Spot Battle / 1-Up / Hall of Meat; removed types left out of the export with a Check My Map
  error; trick picker gone; ExamplePlaza.blend regenerated (Blender 4.2). Tests 13/13 in 4.2 and 5.2.
- Game: party_play_host.hpp Host::custom_template / place_custom / custom_data (shared), custom_party_play.hpp all four types;
  online ChallengeInfo::custom (key "skate3-native/"+id), Custom Maps tab, travel to the .blend, Host::load_custom, arrival at the
  start marker; career walk-up sign-ups off for custom maps (SKATE3_CUSTOM_CAREER=1 brings them back).
- Infinite rounds / mid-game join / Round Lock: already in main since ce-bugs (Wispp's latest is still 0.3.6); nothing new.
- Local test server: Rust v0.3.6 skate2-server built with the release key into %TEMP%\s2srv (never in a repo).
- Demo video for the user ("do video demoing everything"; hidden runs captured with the new SKATE3_CAPTURE_VIDEO /
  SKATE3_CAPTURE_REALTIME aids and the `--menu-input` action `online_map`): San Vanelona start + intro, the Custom Maps tab ->
  Ledge Lord -> Create Private Game -> travel -> start, two clients in one custom game, Party Play on the custom map. FOUND and
  fixed while recording: the custom game's HUD showed the retail template's title ("Wrong Hole"); now title_id "#" + s3_title.
- Not checked: real players / pads, Wispp's client in a session with ours after the spawn change, custom S.K.A.T.E. / HoM / 1-Up
  ONLINE (Party Play only). Rebuilt after the title fix: ctest 229/229. Test folder (Online Fixes, build 982287) predates the
  title fix.
- Leaderboard bugs (user: points "listed in the thing as mine and vise versa"; a kick "in a challenge ... the username just gets
  like darkened", the wrong one): research/ONLINE.md "The challenge leaderboard". Reproduced with 2-3 hidden clients (scratchpad
  kick3.ps1 / duo.ps1). Fixed: hud_leaderboard.cpp re-runs SetupScreen when the names by rank change (the movie draws row i under
  mNameArray[i]; scores and the kicked player's dimmed "--" went under stale names; Party Play shares it); main.cpp: on SKATE 2
  graphs the board's highlight ("you") is this game's player, not the turn's; LeaderboardHUDInit highlights network_local_player;
  OnlineChallengeComplete's table row is this game's own. The kick itself was always right (all three screens). Full build,
  ctest 229/229; test folder Online Fixes refreshed to build 124636 (config.ini kept).
- Startup sequence off by default (user: "make the default config for the startup shi to be turned off"): playtest_config.hpp
  default_text `startup_sequence = off`, main.cpp boot_default false in every build, the config test flipped; research/
  BUGFIX_NOV20.md 6. The Online Fixes folder's own config.ini line set to off (other folders keep theirs).
- Pause screen at every start FOUND (user: "its right after startup cause its auto connecting me to ea dont do that just connecting
  to ea nation when i click anything to do with online"): the sign-in popup at startup opened the pause front end. Now the game
  starts signed out and signs in when the player picks something online (Options > Sign in to EA Nation, the Online Challenge
  Map); a failed sign-in / lost connection waits for the player. Sign out ("make the sign out of ea nation actually do summit"):
  the same row reads Sign out of EA Nation while signed in, asks (TU3's SIGN OUT popup), leaves the session and disconnects.
  research/ONLINE.md "EA Nation sign-in". Every game can go online ("make it so the online checkbox is gone"): config.ini
  `online` ignored and gone from the defaults. Online speed on by default (playtest_config.hpp; unset in a config.ini = on; no
  config.ini = off for scripted runs).
- Launcher first-launch window ("first launch thing ... ask the user to pick them in a modal plus a few like simple settings"):
  launcher/gui/first_launch.py + backend/game_files.py (Skate 3 ISO -> gamedata\iso.txt, TU3 / DLC linked into gamedata, Skate 2
  ISO or folder -> config.ini skate2_data, Skate 2 DLC kept in gamedata\skate2\DLC (not read yet), Skate 1 row "coming soon"
  for Drifty's work; online name, Discord status, online speed). Opens on the first start or while Skate 3's ISO / TU3 is
  missing; Settings > Game > Game files and setup... reopens it. The Game page hides `online`. Launcher tests 115/115.
- Checked in hidden runs against a local server (scratchpad signin_probe.ps1): nothing connects at start; Options row signs
  in, reads Sign out of EA Nation, asks, signs out ("You have signed out of EA Nation."), reads Sign in again; the Online
  Challenge Map opened signed out signs in and refills (ChallengeMapScreen::relist); signing out in a session shows TU3's
  in-session prompt, the server logs the player leaving, the pause menu is the offline one. Launcher window rendered
  offscreen only (not clicked through for real). ctest 229/229; Online Fixes folder build 242518 (config.ini kept: the user
  had set online_speed on there).
- Bare folder (user, "wtf?" + a screenshot: the old "Select and verify" wizard, "Unsupported executable build."): the Online
  Fixes folder's gamedata\ was gone (deleted between 19:06 and 19:10, not by this session; not in the Recycle Bin), and the
  launcher needs gamedata\sce-build.json to know skate 3.exe. Now launcher.exe carries its game's stamp and the default
  config.ini (make_test_folder.py bundle_game_files -> launcher\dist-game -> launcher_onefile.spec `bundled_game`;
  backend/paths.py makes gamedata\ in a folder with skate 3.exe and the bundle, backend/bundled_game.py restores the stamp
  only for the exe it names, and config.ini). make_test_folder.py --launcher-only [--build-id N] refreshes just the launcher.
  Launcher tests 119/119 (test_bundled_game.py). The folder's stray launcher data\ / mods\ (19:10) removed.
- Online Challenge Map row signed out (user: "it goes to load to ea nation, but the just pulls up online challenge map and
  locks me, wait for the ea nation popup to either work or fail"): the row no longer opens the map; the crossbar stays
  under the EA Nation popup (PauseFrontEnd::online_map_ready -> "OnlineChallengeMapSignIn"), then the map opens once signed
  in, or ID_ONLINE_SIGN_IN_FAILED_XBOX2 "Failed to sign in to EA Nation, please try again later." stays over the crossbar.
  The user's 20:06 run (old build) showed why it locked: the popup over the map, closed with Back, popped the map too.
  Checked hidden: instant sign-in -> map; server started after the click (scratchpad slow_signin.ps1) -> popup, then map;
  no server -> failure popup after 8 s, OK -> crossbar. ctest 229/229.
- COMMITTED (user: "merge all this shi into main then tell main to build a playtest folder ...uild-dist\playtest"):
  35580139 (the work) + a8a44b34 (main c622a953 merged in: clean, no conflicts; build, ctest 229/229, launcher 119/119, the
  slow sign-in run OK). Not pushed. The merge into main and the build-dist\playtest folder are the CE main session's
  (asked by message; this session never touches the clone's checkout).

COMMUNITY EDITION: COSMETIC BUILDER (2026-11-26, branch `cosmetic-builder`, worktree ..\skate3-ce-custom-cosmetics, from main
783dcea9 = Custom Cosmetics merged and pushed; mods session C; user: "add a dev toggle to the launcher where when turned on it shows
our buttons that says like cosmetic builder, it should have a place to put your images a place to fill out all the metadata feilds
and a thing that renders the previews with the actual game 3d models"). research/modding/CUSTOM_COSMETICS.md 2b, docs/MODDING.md.
- Launcher: Settings > Developer > Developer mode (settings.json ui.developer_mode) shows a sidebar Cosmetic Builder button and
  page (gui/cosmetic_builder_page.py, backend/cosmetic_builder.py): pack fields, items list, per item name / model (alias combo or
  a model name / 0x id) / category / id / variant / shading / normal format and seven image slots (drop or click), live checks,
  Install & Enable, Export .sce, Save / Open Project (.cosmetic.json), Open Pack (.sce / .zip / folder; item ids kept).
- Game: `--cosmetic-preview OUT [--cosmetic-preview-angles N]` (tools/deck_viewer/main.cpp cosmetic_preview_frame): starts in
  Edit Skater's set, CasSession::dress_new_player (new) puts each loaded custom item on a new skater of its gender, the slot's
  Edit Skater camera, 8 LT / RT turn steps captured without UI -> item<i>_<k>.png, then exits (~11 s). CasSession::new_player is
  the gender switch's InitializePlayer, now shared.
- Checked: ctest 228/228, launcher pytest 92/92 (tests/test_cosmetic_builder.py 11), real previews of the user's shirt, the example
  deck, showcase jeans and cap; the launcher page driven offscreen end to end (developer mode -> open the user's .sce -> Render
  Preview -> 8 game views).
- User on the preview: "cool asf keep that". 2026-11-27 ("a button that makes the thumbnail so renders it like as the object
  with a transparent bg like the game does"): Make Edit Skater Picture. The retail pictures (fedynamic.big data/fe/cas, 128 x 128
  RGBA) are the item WORN, cut out, close on it; a deck alone, diagonal. Game `--cosmetic-thumbnail OUT`: standing camera (board
  parts: Boards), the skater photo draw matted on black + white in one frame (PhotoFrame::matte, skater / board flags ->
  FrameParams board_ranges / actor_ranges), cropped to the slot's band of the skater (cosmetic_thumbnail_band) -> item0_thumb.png
  256 x 256; the launcher puts it in the item's picture slot (and the pack picture when empty). Checked: the user's shirt, the
  example deck (its axis from the cut-out's moments, turned to the retail diagonal), showcase jeans and cap; side by side with
  the retail tee / jeans / deck. Test folder (Custom Cosmetics) build 489991 with the new launcher. ctest 228/228, pytest 93/93.
- Not checked yet: the user using it by hand in the test folder. Committed on cosmetic-builder as b2e249f7 (user: "Commit it
  now"). User: "Merge and push": main f357c206 (Drifty's night lighting / fog / Mods menu, the cpp sync, two-exe folder)
  merged into cosmetic-builder; the CE main session fast-forwards main and pushes. (Done: origin/main 0eb0d76b.)
- 2026-11-27 later, committed on cosmetic-builder (user: "Commit it"; earlier: retail is "closer and head tilted down and the arm is still holding the
  board"; "use the s3ce icon" where the DLC icon goes; "give me a blender file ... cameras for each one ill position it"):
  picture pose / bow / turn / tip / crops (research note 2b), the S3CE tile badge (CreateSkaterScreen::shape_override), retail
  comparison (--cosmetic-thumbnail-retail), scene export (DebugViewer::export_posed_obj) and
  tools/blender/cosmetic_picture_cameras.py (build / render / read; --cosmetic-thumbnail-cameras FILE). The user's file:
  Custom textures\picture cameras\picture_cameras.blend. User: "Cameras saved": read back, made the defaults
  (CosmeticPreview::cameras; tee / trucker cap / jeans / shoes / deck). Game and Blender pictures through the same camera have
  identical cut-out boxes. Checked: game build, ctest 230/230, launcher pytest 100/100, custom items' pictures (the user's shirt
  and Arch cap, showcase cap and jeans, test shoes, example deck). Test folder (Custom Cosmetics) refreshed to build 419381 (the badge: the blue mark alone, user "no border"), now the two-exe layout (launcher.exe, skate 3.exe, gamedata). Not pushed, not merged into main. Session log: side-session-notes ce-mods-c.md.

COMMUNITY EDITION: DRIFTY'S feature/ce-mods-nov26 MERGED INTO MAIN, BUILT AND CHECKED, NOT PUSHED (2026-11-26 late / 11-27,
session ce-skaterxl; user: "right driftys shit is now there pull it", "note down where your at quickly i gotta go sleep right now",
then "get back to it").
- 11-27: the first build stopped on map.frag (FLAG_WATER_SURFACE was declared only in the native-world variant; board_part reads it
  in every variant): both water flags moved out of the #ifdef. Then: build clean, ctest 230 / 230; hidden runs University (retail,
  world water 89 regions) and BigCity (Skater XL: grade, AO drawn) clean, validation 0, screens normal. Worktree
  ..\skate3-ce-drifty-merge and branch merge-drifty-nov26 removed. Water horizon not seen by eye (no sea in the shots).
- 11-27 (user: "Yup push all to main and clean up workspaces"): main b25dfc34 pushed to origin (ed747fe7..b25dfc34). Worktree
  ..\skate3-ce-cpp-sync and branch cpp-sync removed (merged; its private junction removed first). KEPT: ..\skate3-ce-custom-cosmetics
  (branch cosmetic-builder, session ce-mods-c): uncommitted Cosmetic Builder work (launcher/backend/cosmetic_builder.py + 14 files).
- History below kept as written the night before.
- Drifty pushed origin/feature/ce-mods-nov26 (387c4c03, 3 commits on old main e9b60d98: CE night lighting, fog and Mods menu with
  Graphics Overhaul pages + presets; replay camera selection / one-frame key fix; Skate 1 preview map from the data folder).
- Merged in worktree ..\skate3-ce-drifty-merge (branch merge-drifty-nov26): 307e6bdf (Drifty's branch), then 6f6b74f1 (main
  3b56e38a, the cpp sync + Skater XL folders; clean). main FAST-FORWARDED to 6f6b74f1 locally. NOT PUSHED (origin/main is ed747fe7;
  main is ahead by the cpp sync too). NOT BUILT, NOT TESTED: next step is `cmake --build --preset game` + ctest in this checkout.
- Conflict resolutions to check: water_horizon (Drifty's bit 30 = host_pbr) moved to bit 28, set only with water_surface; map.frag
  board_part reads 0 on water. Surface Detail's switch moved to host_glow_params.w (Drifty's Scene Refinements took host_atmos.w).
  Surface Detail + Ambient Occlusion are the last two rows of Graphics Overhaul > Enhancements, saved in storage.txt but NOT in
  presets (load_preset requires every appearance key). mods_check: Drifty's Graphics Overhaul test + new Surface Detail / AO checks
  in Enhancements, main's Media Controls block kept (Drifty's test predates Media Controls: open_mod indices may be off by one).
  pause_menu_host: search_entry_ and mods_entry_ both in the typed-entry list. map.frag dn: PBR normal, else Drifty's no-deck rule.
- Push only on the user's word.

COMMUNITY EDITION: SKATE 3 CPP SYNC, PARTY PLAY WITHOUT MULTIPLIER, TWO-EXE GAME FOLDER (2026-11-26, CE main session; branch
`cpp-sync`, worktree ..\skate3-ce-cpp-sync, from main 783dcea9; user: "build/playtest should have a launcher.exe and skate 3.exe
all other shi is stored in the exe par gamedata, that should be a folder alongside the exe like the skate cpp exe but before you do
that some minor fixes skate 3 cpp already did but you missed partyplay doesnt have multiplier, pull down any changes to skate 3 cpp
to add to our skate 3 too", then "in party play points shouldnt have multipliers").
- skate 3 cpp main 3d6545c4 merged in (16 commits since d46853d8: hurt bounce, Free Play without ambient pros, the ~0.4 s black-load
  freeze (UI textures kept by identity), career story DIY Skate Park / map tutorial / New Teammate rows, the stairs climb).
  Conflicts: vk_renderer (Neon hues + UI identity both kept), main.cpp (load gap probes; the debug camera stays where the mods
  moved it; ribbon keep + neon sink; CE's lw_sim kept and cpp's free_play / ai_skaters put into lw_settings_now),
  pause_menu_host (controller cam + map tutorial), this file (both).
- Party Play: no cpp commit differs here (every multiplier commit was already in CE). New rule: a running local party scores without
  the multiplier, like online Spot Battle / 1-Up (main.cpp score_feed.multiplier_active; the trick display shows none).
- Two-exe folder: the root is `launcher.exe` + `skate 3.exe`; config.ini, sce-build.json, maps, demos, videos, cosmetics and the
  launcher's data / mods are in gamedata\ (docs/TEST_FOLDER.md). Launcher: backend/game_folder.py, paths.py (gamedata\launcher),
  verification / game_settings / cosmetics, launcher_onefile.spec + `build.bat onefile` (dist\launcher.exe; launcher.spec's
  onedir build is unchanged), tests/test_game_folder.py. Tools: make_playtest.py (config in gamedata, migrate_layout / merge_move of
  an older folder, no pak.bat / controller config.bat: `--zip-only` and the launcher's Controllers page replace them),
  make_test_folder.py (launcher.exe, old launcher\data / mods -> gamedata\launcher). Game: playtest_layout config ->
  gamedata\config.ini (moves an old one), --cosmetics-dir gamedata\cosmetics; main.cpp maps / demos / videos / cosmetics in
  gamedata (moves old ones), F8 opens launcher.exe, PlayStation prompts also from <exe>\gamedata\ps3.
- Checks: game Release build, ctest 227 / 227, launcher pytest 88 / 88; test folder `.TESTING BUILDS\Skate 3 Community Edition -
  cpp sync` (build 980646): root is exactly gamedata, launcher.exe, skate 3.exe; a hidden start moved a root config.ini into
  gamedata, read gamedata\maps / cosmetics, University screenshot fine. NOT played by hand; launcher.exe not opened (windowed);
  Party Play not run.
- Then (user: "in the launcher we need a way to link skater xl map folder, merge the skaterxl shi in if you havent then add
  that merge it into main and build the playtest folder"): main ed747fe7 (Skater XL maps) merged in (876c0a88; pause menu: the
  tutorial callout and the menu search both kept). Linked Skater XL folders: config.ini [maps] `skaterxl_maps` (';' between
  several) or --skaterxl-maps, listed before Documents\SkaterXL\Maps and \mod.io\mods (custom_map_world
  set_skaterxl_linked_folders; a folder named twice is listed once); the launcher's Settings > Game shows it with a Folder...
  picker (game_settings_panel PATH_PICKERS); make_playtest adds the key to an existing config.ini. docs/CUSTOM_MAPS.md.

FOOTNOTES: OLDER ENTRIES, FULL TEXT IN GIT (newest first)
Format: title (date) - commit and line range of HANDOFF.md at that commit; research / docs path; "open:" = something left when it was written.
Example: `git show 8c13399c:HANDOFF.md | sed -n '87,98p'` prints the PLAYSTATION BUTTON PICTURES entry.
- PLAYSTATION BUTTON PICTURES BUILT INTO THE GAME (2026-11-28) - 8c13399c L87-98; research/BUTTON_PROMPTS.md
- SKATER XL MAPS, READ IN PLACE (the Skater XL part; terrain, search, lightmaps, AO, load time) (2026-11-25) - 8c13399c L310-422; research/SKATERXL_MAPS.md, docs/CUSTOM_MAPS.md; open: slow LZMA / huge-collision maps, city-map texture memory, grinds not tried by hand (L409-411)
- CUSTOM COSMETICS (2026-11-26) - 8c13399c L468-494; research/modding/CUSTOM_COSMETICS.md, docs/MODDING.md
- MEDIA CONTROLS MOD (2026-11-26) - 8c13399c L496-515; research/modding/MEDIA_CONTROLS.md, docs/MODDING.md
- NEON INDICATORS (2026-11-24) - 8c13399c L517-535; research/modding/NEON_INDICATORS.md
- DEMO FILES VERSION 2, IN PROGRESS (2026-11-24) - 8c13399c L537-594; research/COMMUNITY_EDITION_SESSION.md, research/DEMO_FILES.md; open: F9/F10 rebinding in the launcher, take speed/colour in renders, presentation track, controller cam place/size (L592-594)
- DEMO FILES (2026-11-24) - 8c13399c L596-628; research/DEMO_FILES.md, docs/DEMOS.md
- THE LAUNCHER IS IN THE REPO; ONE COMMAND MAKES THE TESTING FOLDER (2026-11-23) - 8c13399c L630-652; docs/TEST_FOLDER.md
- EDIT SKATERS > SWAP SKATER, SAVED SKATER SETUPS (2026-11-23) - 8c13399c L654-667; research/SKATER_SETUPS.md
- SKATE 2 MAP CHALLENGES ONLINE WORK WITH SKATE 2 RUST PLAYERS (2026-11-23) - 8c13399c L669-682; research/SKATE2_WORLD.md
- ONLINE MERGED IN, ONE BRANCH (2026-11-23) - 8c13399c L684-706; research/ONLINE.md, research/SKATE2_WORLD.md
- BUTTON PROMPTS FOLLOW THE PAD, PLAYSTATION PICTURES FROM THE PS3 COPY (2026-11-23) - 8c13399c L708-728; research/BUTTON_PROMPTS.md
- CUSTOM MAPS FROM .BLEND FILES (2026-11-23) - 8c13399c L730-761; research/CUSTOM_MAPS.md
- UPSTREAM MAIN MERGED, THE MODS ARE BUILT IN (2026-11-23) - 8c13399c L763-801; docs/MODDING.md
- PLAYTEST BUG PASS bugfix-nov20b, round 7 (2026-11-26) - 8c13399c L803-812; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 6 (2026-11-25) - 8c13399c L814-823; research/BUGFIX_NOV20B.md
- CAREER-STORY MERGED INTO MAIN c295dda6 (2026-11-26) - 8c13399c L825-836; research/CAREER_STORY.md
- PLAYTEST 684194 = MAIN 0a5dec67 (2026-11-24) - 8c13399c L838-854
- MAIN PUSHED TO GITHUB (2026-11-23) - 8c13399c L856-860
- BUGFIX-NOV20B ROUNDS 4-5 MERGED INTO MAIN f49a9cb3 (2026-11-23) - 8c13399c L862-869
- PLAYTEST BUG PASS bugfix-nov20b, round 5 (2026-11-23) - 8c13399c L871-888; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 4 (2026-11-23) - 8c13399c L890-897; research/LIVING_WORLD.md
- MAIN PUSHED TO GITHUB (2026-11-22) - 8c13399c L899-905
- NATE POP MERGED INTO MAIN (2026-11-22) - 8c13399c L907-923; research/NATE_POP_TIMING.md
- NATE POP / TOMAHAWK POP: TIMING AND HEIGHT (2026-11-22) - 8c13399c L925-1048; research/NATE_POP_TIMING.md
- NATE POP ROUND 2 (2026-11-22) - 8c13399c L1050-1112; research/NATE_POP_TIMING.md
- BUGFIX-NOV20B ROUND 3 MERGED INTO MAIN b512c310 (2026-11-22) - 8c13399c L1114-1121
- PLAYTEST BUG PASS bugfix-nov20b, round 3 (2026-11-21) - 8c13399c L1123-1143; research/BUGFIX_NOV20B.md
- CAREER-STORY PHOTO RESULT + KILL IT CARD + STAMP TIMER MERGED INTO MAIN c3735724 (2026-11-21) - 8c13399c L1145-1155; research/CAREER_STORY.md
- ONLINE: MAIN MERGED IN AGAIN (2026-11-21) - 8c13399c L1157-1165
- ONLINE: MAIN MERGED IN (2026-11-18) - 8c13399c L1167-1175
- SKATE 2 WORLD + THE ONLINE CHALLENGE MAP'S SKATE 2 TAB (2026-11-17) - 8c13399c L1177-1201; research/SKATE2_WORLD.md
- ONLINE: OTHER PLAYERS' SOUND, SCORE BAR, DROPPER, NO AUTO START (2026-11-17) - 8c13399c L1202-1211; research/ONLINE.md
- ONLINE DEATH RACE, WORK IN PROGRESS (2026-11-17) - 8c13399c L1213-1226; research/ONLINE.md; open: Death Race offered only with --online-skate2 ...race; no race finished in any run
- ONLINE: OTHER PLAYERS' OWN SKATERS + EDIT SKATER (2026-11-17) - 8c13399c L1227-1251; research/ONLINE.md
- ONLINE: SPAWN STANCE + LEAVE CHALLENGE (2026-11-16) - 8c13399c L1253-1262; research/ONLINE.md
- ONLINE TEXT CHAT + THE EVENT LOG (2026-11-16) - 8c13399c L1264-1275; research/ONLINE.md
- ONLINE AFTER THE USER'S EVENING PLAY (2026-11-16) - 8c13399c L1277-1291; research/ONLINE.md
- ONLINE ROUNDS: THE GAME'S OWN SCREENS (2026-11-16) - 8c13399c L1293-1327; research/ONLINE.md
- ONLINE STARTS OFFLINE; GOING ONLINE IS TU3'S ONLINE CHALLENGE MAP (2026-11-15) - 8c13399c L1329-1359; research/ONLINE.md
- S.K.A.T.E., SPOT BATTLE AND HALL OF MEAT SHARED WITH THE SKATE 2 RUST PORT: SKATE 2'S OWN SCRIPTS (2026-11-15) - 8c13399c L1361-1402; research/ONLINE.md
- ONLINE PAUSE MENU (2026-11-15) - 8c13399c L1404-1416; research/ONLINE.md
- ONLINE AGAINST THE REAL SKATE 2 RUST GAME (2026-11-15) - 8c13399c L1418-1463; research/ONLINE.md
- ONLINE CHALLENGES (2026-11-15) - 8c13399c L1465-1523; research/ONLINE.md
- ONLINE PLAY, FREE SKATE (2026-11-15) - 8c13399c L1525-1555; research/ONLINE.md
- BUGFIX-NOV20B MERGED INTO MAIN 4679716 (2026-11-21) - 8c13399c L1556-1562; research/BUGFIX_NOV20B.md
- CAREER-STORY SIGN-UP CAMERA + INDICATOR BILLBOARDS + CUTSCENE PEDESTRIANS MERGED INTO MAIN 1214b0f1 (2026-11-21) - 8c13399c L1564-1576; research/CHALLENGE_SIGNUP_CHARACTERS.md
- PLAYTEST BUG PASS bugfix-nov20b, round 2 (2026-11-21) - 8c13399c L1578-1587; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b (2026-11-20) - 8c13399c L1589-1603; research/BUGFIX_NOV20B.md
- CAREER-STORY CUTSCENE CAST + INVISIBLE SIGN-UP FIX MERGED INTO MAIN 20c4d3a / 04c5327 (2026-11-20) - 8c13399c L1605-1614; research/CAREER_STORY.md
- BUGFIX-NOV20 MERGED INTO MAIN 4b70a56 (2026-11-20) - 8c13399c L1616-1624; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 3 (2026-11-20) - 8c13399c L1626-1633; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 2 (2026-11-20) - 8c13399c L1635-1652; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20 (2026-11-20) - 8c13399c L1654-1676; research/BUGFIX_NOV20.md
- CAREER-STORY PHYSICAL REDA MERGED INTO MAIN 9651413 (2026-11-20) - 8c13399c L1678-1686; research/CAREER_STORY.md
- CAREER-STORY MERGED INTO MAIN + PLAYTEST 903107 (2026-11-19) - 8c13399c L1688-1711
- WATER IS NOT SOLID, CAMERA IGNORES WATER (2026-11-20) - 8c13399c L1713-1725; research/WATER.md
- MAIN PUSHED TO GITHUB (2026-11-19) - 8c13399c L1727-1733
- PLAYTEST 268869 = main bdb5bac (2026-11-19) - 8c13399c L1735-1744
- OPTIMIZE (2026-11-19) - 8c13399c L1746-1785; research/PERFORMANCE.md
- PAD READS AT 60 HZ (2026-11-18) - 8c13399c L1787-1815; research/PAD_POLL_RATE.md
- SMALLER PLAYTEST EXE: 489 MB -> 88 MB (2026-11-19) - 8c13399c L1817-1830; research/ISO_PLAYTEST.md
- PLAYTEST 872852, THE FIRST ISO-LAYOUT PLAYTEST, AND INPUT DELAY (2026-11-18) - 8c13399c L1832-1869; research/ISO_PLAYTEST.md
- PARTY-PLAY MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1871-1884; research/PARTY_PLAY.md
- BUG-STUFF MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1886-1893; research/OBJECT_DROPPER.md
- BUG-STUFF (2026-11-17) - 8c13399c L1895-1937; research/CHARACTER_BLEND.md
- XEX READER (2026-11-18) - 8c13399c L1939-1975; research/XEX_READER.md
- ISO PLAYTEST (2026-11-17) - 8c13399c L1977-2001; research/ISO_PLAYTEST.md
- DMO-FRAME-DROPS CLEANED UP (2026-11-17) - 8c13399c L2003-2006
- DMO-FRAME-DROPS MERGED (2026-11-17) - 8c13399c L2008-2018
- DMOs FLASH FOUND AND FIXED (2026-11-17) - 8c13399c L2020-2029; research/DMO_FRAME_DROPS.md
- DMO FRAME DROPS (2026-11-17) - 8c13399c L2031-2061; research/DMO_FRAME_DROPS.md
- DEV SETUP MERGED, MAIN CHECKOUT SET UP (2026-11-17) - 8c13399c L2063-2078
- DEV SETUP FROM YOUR OWN GAME FILES (2026-11-17) - 8c13399c L2080-2100; research/DEV_SETUP.md, docs/TEAM_SETUP.md
- WORLD STREAMING FOLLOWS THE SKATER (2026-11-17) - 8c13399c L2102-2115; research/WORLD_STREAMING_TEXTURES.md
- CAREER STORY (2026-11-14) - 8c13399c L2116-2486; research/CAREER_CHAIN.md, research/CAREER_STORY.md; open: career story items live in research/CAREER_STORY.md (skate 3 cpp keeps its career-story branch)
- PLAYTEST BUILD 269237 (2026-11-14) - 8c13399c L2488-2508
- FALLING WIND FOLLOWS THE BODY (2026-11-14) - 8c13399c L2510-2519; research/AUDIO_CORE_PORT.md
- PARTY PLAY INTRO DUTCH ROLL (2026-11-17) - 8c13399c L2520-2524; research/PARTY_PLAY.md; open: intro audio, Hall of Meat entity hit scorers
- HALL OF MEAT BODY TWEAKS, HEAVY LANDING, DROP HEIGHT FIX (2026-11-17) - 8c13399c L2526-2534; research/PARTY_PLAY.md
- GAME-TIME SLOW MOTION (2026-11-17) - 8c13399c L2536-2550; research/PARTY_PLAY.md
- PARTY PLAY HALL OF MEAT BAIL BONUS AND BROKEN-BONE SLOW-MOTION CAMERA (2026-11-17) - 8c13399c L2552-2562; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. TIMER BETWEEN TURNS, LANDED-THEN-BAILED SETS (2026-11-16) - 8c13399c L2564-2572; research/PARTY_PLAY.md
- PARTY PLAY HUD MOVIES: LETTERS, DPO BAR, HALL OF MEAT BAIL SCORE (2026-11-16) - 8c13399c L2574-2583; research/PARTY_PLAY.md
- PARTY PLAY POPUPS OVER THE CROSSBAR AND THE END OPTIONS (2026-11-16) - 8c13399c L2585-2595; research/PARTY_PLAY.md
- PARTY PLAY CONFIRMATION POPUP NAVIGATION (2026-11-15) - 8c13399c L2597-2603; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. HUD, SPAWN SLOTS, ARENA LINES, LOADING STALLS (2026-11-15) - 8c13399c L2605-2621; research/PARTY_PLAY.md
- PARTY PLAY EXIT / RESTART ROWS, NEXT PLAYER'S STANCE, INTRO FISHEYE + BLOOM (2026-11-15) - 8c13399c L2623-2639; research/PARTY_PLAY.md
- PARTY PLAY WAITING PLAYERS SOLID + KNOCKED OVER, LEADERBOARD LINE (2026-11-15) - 8c13399c L2641-2658; research/PARTY_PLAY.md
- PARTY PLAY THREE ITEMS DONE (2026-11-15) - 8c13399c L2660-2666; research/PARTY_PLAY.md
- PARTY PLAY OPEN ITEMS (2026-11-14) - 8c13399c L2668-2675
- PARTY PLAY WAITING PLAYERS VISIBLE (2026-11-14) - 8c13399c L2677-2679; research/PARTY_PLAY.md
- PARTY PLAY NORMAL PHYSICS / FOOT-DOWN STANCE (2026-11-14) - 8c13399c L2681-2686; research/PARTY_PLAY.md
- PARTY PLAY INTRO / GHOSTS / ARROWS (2026-11-14) - 8c13399c L2688-2701; research/PARTY_PLAY.md
- PARTY PLAY vs RETAIL CAPTURE (2026-11-14) - 8c13399c L2703-2716; research/PARTY_PLAY.md
- PARTY PLAY LEADERBOARD (2026-11-14) - 8c13399c L2718-2725; research/PARTY_PLAY.md
- PARTY PLAY, end of the session (2026-11-14) - 8c13399c L2727-2739; research/PARTY_PLAY.md
- PARTY PLAY, later the same day (2026-11-14) - 8c13399c L2741-2745
- PARTY PLAY (2026-11-14) - 8c13399c L2747-2767; research/PARTY_PLAY.md
- PLAYTEST BUILD 296086 (2026-11-14) - 8c13399c L2769-2818
- SOUND FROM THE RETAIL FILES ALONE (2026-11-13) - 8c13399c L2820-2854
- SOUNDS (2026-11-09) - 8c13399c L2856-2903; research/AUDIO_CORE_PORT.md
- PARK EDITOR UI (2026-11-13) - 8c13399c L2905-3038; research/FE_TEXT_FIELD_RULE.md; open: TU3's authored HTML markup text, Park Setup 'undefined' outside a park (L2978)
- THE CARRIED BOARD FOLLOWS THE HAND IN BIPEDGROUND (2026-11-13) - 8c13399c L3040-3107; research/MOUNT_STANCE.md
- RETAIL DEBUG LEFTOVERS -> F2 DEBUG CAMERA = TU3's MANUAL CAM (2026-11-13) - 8c13399c L3109-3132; research/RETAIL_DEBUG_LEFTOVERS.md
- BODY SPINS / BODY FLIPS ON THE TRICK DISPLAY (2026-11-13) - 8c13399c L3134-3161; research/BODY_TRICKS.md
- PLAYTEST EXE NAME AND ICON (2026-11-13) - 8c13399c L3163-3175
- BEAN PLANT LEDGE POP (2026-11-12) - 8c13399c L3177-3202; research/BEANPLANT_LEDGE_POP.md
- CLOTH / HAIR (2026-11-12) - 8c13399c L3204-3244; research/CLOTH_HAIR.md
- LIVING WORLD / CHEAT BRANCHES REMOVED (2026-11-12) - 8c13399c L3246-3261; research/LIVING_WORLD.md
- CHEAT ENTRY POPUP MERGED (2026-11-12) - 8c13399c L3263-3277
- PLAYTEST LAUNCH.BAT: FOLDERS WITH ")" (2026-11-12) - 8c13399c L3279-3288
- LIVING WORLD MERGED (2026-11-12) - 8c13399c L3290-3311; research/LIVING_WORLD.md
- LIVING WORLD THIRD REQUEST (2026-11-12) - 8c13399c L3313-3331; research/LIVING_WORLD.md
- LIVING WORLD SECOND PASS (2026-11-12) - 8c13399c L3333-3359; research/LIVING_WORLD.md
- LIVING WORLD BUG PASS (2026-11-12) - 8c13399c L3361-3409; research/LIVING_WORLD.md
- PLAYTEST BUILD 612390 (2026-11-12) - 8c13399c L3411-3432; research/LONG_PATHS.md
- LOADING TIMES (2026-11-11) - 8c13399c L3434-3472; research/LOADING_TIMES.md
- CALL SKATER IN THE CHARACTER-CREATOR SET (2026-11-11) - 8c13399c L3474-3514; research/CALL_SKATER.md
- TREE ANIMATION (2026-11-11) - 8c13399c L3516-3537; research/TREE_ANIMATION.md
- STADIUM TICKER SCROLL (2026-11-11) - 8c13399c L3539-3567; research/UV_SCROLL_TICKER.md
- EDIT SKATER PHOTO OFF SCREEN (2026-11-11) - 8c13399c L3569-3604; research/CAS_SKATER_PHOTO.md
- PARK SETUP PICTURES (2026-11-11) - 8c13399c L3606-3636; research/PARK_SETUP_PICTURES.md
- CHALLENGE MAP PANEL + TEXT WRAP (2026-11-11) - 8c13399c L3638-3665; research/CHALLENGE_MAP_PANEL.md
- TRICK ANALYZER (2026-11-11) - 8c13399c L3667-3706; research/TRICK_ANALYZER.md
- LONG FOLDER PATHS (2026-11-11) - 8c13399c L3708-3747; research/LONG_PATHS.md
- TELEPORT / RESPAWN LANDS STANDING (2026-11-11) - 8c13399c L3749-3786; research/TELEPORT_RESPAWN.md
- TRICK GUIDE DEMONSTRATION (2026-11-11) - 8c13399c L3788-3828; research/TRICK_GUIDE.md
- FREE PLAY CHARACTERS (2026-11-11) - 8c13399c L3830-3882; research/FREEPLAY_CHARACTERS.md
- SPEED WOBBLE (2026-11-11) - 8c13399c L3884-3943; research/SPEED_WOBBLE.md
- GRIND FRICTION (2026-11-11) - 8c13399c L3945-3974; research/GRIND_FRICTION.md
- REPLAY EDITOR COLOUR EFFECTS + REPLAY SETTINGS DRAWN (2026-11-11) - 8c13399c L3976-3998; research/REPLAY_EDITOR_SKATE_CREATE.md
- REPLAY EDITOR MENUS = TU3's SKATE.CREATE EDITOR (2026-11-11) - 8c13399c L4000-4033; research/REPLAY_EDITOR_SKATE_CREATE.md
- EDIT SKATER PART TABLE FROM THE .RECIPE (2026-11-11) - 8c13399c L4035-4066; research/CAS_PART_TABLE.md
- FREE PLAY PICKER BACK -> PAUSE MENU (2026-11-11) - 8c13399c L4068-4092; research/FREEPLAY_BACK.md
- KNOWN ISSUE, NOT TO FIX NOW: BEAN PLANT LEDGE POPS (2026-11-11) - 8c13399c L4094-4099
- CAREER CHAIN + OBJECT DROPPER CHECKPOINTS: Duplicate fix, Kill It, Anywhere photos, KILLED IT stamp, Thrasher photos (2026-11-11..14) - 8c13399c L4101-4145; research/CAREER_CHAIN.md, research/RETAIL_STATS.md
- PLAYTEST BUILD 654014 (2026-11-11) - 8c13399c L4147-4159
- SKATER PHOTO ON THE EDIT SKATERS CARDS (2026-11-11) - 8c13399c L4161-4197; research/CAS_SKATER_PHOTO.md
- PLAYTEST BUILD 236133 (2026-11-11) - 8c13399c L4199-4225
- RETAIL STATS + CAREER CHAIN CHECKPOINTS (Codex goal, Claude) (2026-11-11) - 8c13399c L4227-4247; research/RETAIL_STATS.md, research/CAREER_CHAIN.md
- BAIL PHYSICS (2026-11-11) - 8c13399c L4249-4270; research/BAILS.md
- EDIT SKATER FROM THE RETAIL FILES (2026-11-11) - 8c13399c L4272-4297; research/CREATE_A_SKATER.md
- MERGES + CLEANUP (2026-11-11) - 8c13399c L4299-4311
- EXPOSURE SETTING (2026-11-11) - 8c13399c L4313-4332
- SILENT TEST RUNS (2026-11-11) - 8c13399c L4334-4348
- V10 BOUNCE POP (2026-11-11) - 8c13399c L4350-4373; research/V10_BOUNCE_POP.md
- PLAYTEST BUILD 104707 (2026-11-10) - 8c13399c L4375-4396
- BUG SCAN (2026-11-10) - 8c13399c L4398-4415; research/BUG_SCAN.md
- NEXT UP 2026-11-10 (2026-11-09) - 8c13399c L4417-4430; research/SOUND_PROGRESS.md
- PROXY WORLD / PRES CELL RESIDENCY (2026-11-10) - 8c13399c L4432-4461; research/RENDER_CULL_LOD.md
- LIVING-WORLD INSTANCE CULL (2026-11-10) - 8c13399c L4463-4470
- FRUSTUM CULLING: RETAIL DATA AT LOAD (2026-11-10) - 8c13399c L4472-4488
- FRUSTUM CULLING + LOD, DRAW SIDE (2026-11-10) - 8c13399c L4490-4532; research/RENDER_CULL_LOD.md
- WORLD STREAMING + TEXTURE GPU MEMORY (2026-11-10) - 8c13399c L4534-4605; research/WORLD_STREAMING_TEXTURES.md
- OFF-BOARD GESTURES FLAIL (2026-11-08) - 8c13399c L4607-4646; research/MISSION_SYSTEM_AUDIT.md
- MISSION AUDIT + SIGN-UP CHARACTER CHECKPOINTS (Codex, Claude Opus) (2026-11-10) - 8c13399c L4648-4840; research/MISSION_SYSTEM_AUDIT.md, research/CHALLENGE_SIGNUP_CHARACTERS.md; open: follow-mission work stopped at the user's word, open lead at L4706
- MISSION AUDIT CHECKPOINTS (Codex) (2026-11-07..08) - 8c13399c L4842-4990; research/MISSION_SYSTEM_AUDIT.md
- SAVE ICON PLACE (2026-11-09) - 8c13399c L4992-5026; research/SAVE_ICON.md
- CODE REVIEW OF THE RECENT WORK (2026-11-09) - 8c13399c L5028-5110
- REPLAY EDITOR TOP BAR (2026-11-09) - 8c13399c L5112-5136; research/REPLAY_EDITOR.md
- MANUAL PULL-DOWNS (2026-11-09) - 8c13399c L5138-5179; research/PULLDOWNS.md
- DROP INS (2026-11-09) - 8c13399c L5181-5230; research/DROP_INS.md
- MANUAL DISTANCE COUNTS UP LIVE (2026-11-09) - 8c13399c L5232-5266; research/TRICKDISPLAY2_HUD.md
- BACK OPENS THE REPLAY EDITOR (2026-11-09) - 8c13399c L5268-5307; research/REPLAY_EDITOR.md
- CYLINDER / CAPSULE / SPHERE DMO HULLS GET POOL BODIES: THE BIN FALLS OVER (2026-11-09) - 8c13399c L5309-5318; research/CYLINDER_GP.md
- RETAIL OBJECT PUSHING ON THE DMO'S OWN BODY, HANDS ON THE GRIP, NO RE-SYNC HITCH (2026-11-09) - 8c13399c L5320-5336; research/OBJECT_DROPPER.md
- WORLD DMOS: THE OPEN WORLD'S STREAMED DYNAMIC MAP OBJECTS (2026-11-09) - 8c13399c L5338-5379; research/WORLD_DMOS.md
- PARK EDITOR HELD ITEMS: COLLISION AND THE GRAB HITCH (2026-11-09) - 8c13399c L5381-5550; research/park_editor/held_items.md
- NEXT UP 2026-11-09 (2026-11-08) - 8c13399c L5552-5564
- PLAYTEST BUILD 430589 (2026-11-08) - 8c13399c L5566-5577
- CONTROLLERS (2026-11-08) - 8c13399c L5579-5619; research/RPCS3_INPUT_CONFIG.md, research/RPCS3_PAD_HANDLERS.md
- PLAYTEST BUILD 924324 (2026-11-08) - 8c13399c L5621-5631
- PLAYTEST BUILD 843260 (2026-11-08) - 8c13399c L5633-5642
- PLAYTEST BUILD 476048 (2026-11-08) - 8c13399c L5644-5655
- SPEED CAMERA = TU3'S ROAD CAMERA (2026-11-08) - 8c13399c L5657-5682; research/CAMERA.md
- NO COMPLY POP VS SPEED (2026-11-08) - 8c13399c L5684-5766; research/NOCOMPLY_SPEED.md
- WISPP ANIMATION FIXES / MONGO PUSH (2026-11-08) - 8c13399c L5769-5796; research/WISPP_ANIM_FIXES.md
- PLAYTEST BUILD 681880 (2026-11-08) - 8c13399c L5798-5805; research/ONLINE_SPEED.md
- PLAYTEST BUILD 330178 (2026-11-08) - 8c13399c L5807-5814
- PLAYTEST BUILD 700224 (2026-11-08) - 8c13399c L5816-5824
- PLAYTEST-BINDS CHECKPOINT (branch playtest-binds) (2026-11-08) - 8c13399c L5826-5857
- PULLDOWNS CHECKPOINTS (branch pulldowns; board drop, pushing skeleton) (2026-11-06..07) - 8c13399c L5859-5978; research/OBJECT_DROPPER.md
- PLAYTEST BUILD 410405 (2026-11-08) - 8c13399c L5980-5989
- PARK EDITOR PUSHED + PLAYTEST BUILD 218158 (2026-11-07) - 8c13399c L5991-6006
- PARK EDITOR + DMO PHYSICS CHECKPOINTS, rounds 1-14 (Claude park editor session) (2026-11-06..07) - 8c13399c L6008-6463; research/PARK_EDITOR.md, research/OBJECT_DROPPER.md
- REPLAY EDITOR CHECKPOINT (branch replay-editor) (2026-11-06) - 8c13399c L6465-6499; research/REPLAY_EDITOR.md
- PACK-IT-ALL / MERGE-AND-PUSH CHECKPOINT (2026-11-05) - 8c13399c L6501-6522; research/SCORING_1TO1.md, research/SKATE3_PHYS_REPORT.md
- SCORING CHECKPOINT (branch skate3-scoring) (2026-11-05) - 8c13399c L6524-6538; research/SCORING_1TO1.md
- MISSION AUDIT + CONSOLIDATED MISSION / DMO WORK (2026-11-04) - 8c13399c L6540-6549; research/MISSION_SYSTEM_AUDIT.md, research/FTL_LEADER.md
- MUST READ BEFORE ANY WORK box (build from the user's own game; now in AGENTS.md) (2026-11-03) - 8c13399c L6551-6567; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- OBJECT MOVING + OBJECT DROPPER CHECKPOINTS (retail pushing, live props, DMO Blender exports) (2026-11-03..04) - 8c13399c L6569-6649; research/OBJECT_DROPPER.md
- PCU TOUR / FOLLOW-THE-LEADER, FTL HUD, MISSIONS, SCORING CHECKPOINTS (Claude) (2026-11-02..03) - 8c13399c L6651-6822; research/FTL_LEADER.md, research/FTL_SIGNUP_MANIFESTO.md
- CE CHECKPOINTS: testing builds + district lights, Regular Board Catch mod, drop-in updates 26-28 (dynamic shadows) (2026-11-19..20) - 8c13399c L6823-6843; docs/MODDING.md
- INSTALLER STEPS + AUDIO CHECKPOINTS (retail-only audio, dark-catch, foot-board; Claude) (2026-11-02) - 8c13399c L6845-6897; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- SKATE 3 PHYSICS FROM THE SKATE 2 PORT (+ the v1 header block) (2026-11-05) - 8c13399c L6900-6939; research/SKATE3_PHYS_REPORT.md
- Marker TV static (2026-11-09) - 8c13399c L6941-6957; research/SESSION_MARKER.md
- Marker return / respawn: flashes and the bugged-out skater (2026-11-04) - 8c13399c L6959-7015; research/SESSION_MARKER.md
- Uncapped frame rate (2026-11-03) - 8c13399c L7017-7067
- Back-face culling (2026-11-04) - 8c13399c L7069-7154; research/CULLING.md
- DLC world bugs (2026-11-03) - 8c13399c L7156-7201; research/WORLDS.md
- All Skate 3 worlds + DLC, DLC content, Edit Skater DLC (2026-11-03) - 8c13399c L7203-7277; research/CREATE_A_SKATER.md, research/DLC_CONTENT.md
- Six minor bugs (2026-11-02) - 8c13399c L7279-7303
- Branch merge and cleanup (2026-11-01) - 8c13399c L7305-7331
- Widescreen / any-aspect fix (2026-11-01) - 8c13399c L7333-7389
- Smooth 720p upscale (2026-11-01) - 8c13399c L7391-7418
- Save files (2026-11-01) - 8c13399c L7420-7474; research/SAVE_FORMAT.md
- AUDIO / NEW-CAREER / STARTUP / FREE PLAY MERGE CHECKPOINTS (Codex) (2026-10-31..11-01) - 8c13399c L7476-7519; research/SOUND_SYSTEM_CONTINUATION.md
- EDIT SKATER (CREATE-A-SKATER) 1:1 CHECKPOINT (2026-10-31) - 8c13399c L7521-7772; research/CREATE_A_SKATER.md
- OFF-BOARD PHYSICS CHECKPOINT (Claude) (2026-10-28) - 8c13399c L7774-7916; research/TRICK_PARITY.md
- UI / REDA / HUD + LOADING / HUD CHECKPOINTS, session summaries 0 / 0b (Claude, Codex) (2026-10-28) - 8c13399c L7918-7992; research/FREEPLAY_SYSTEMS_CATALOG.md
- v1 SECTION 1: ACTIVE TASK AND USER INSTRUCTIONS (Codex / Claude, incl. upstream 467622b) (2026-10-27..28) - 8c13399c L7994-8569; research/CHALLENGE_TYPES_AND_PROGRESSION.md
- v1 SECTIONS 2-3: REPOSITORY AND WORKING TREE, IMPLEMENTED STATE AND EVIDENCE (2026-10-28) - 8c13399c L8571-8944; research/PHYSICS_RETURN.md
- v1 SECTIONS 4-6: VALIDATION, OPEN PROBLEMS AND FAILED CHECKS, NEXT ACTIONS (2026-10-28) - 8c13399c L8946-9016; research/PAUSE_MENU_SUBMENUS.md
- USER FEEDBACK: FEET IMPROVED, STILL CLIP AND JITTER (foot IK) (2026-10-27) - 8c13399c L9018-9071; research/PAUSE_MENU_SUBMENUS.md
- CAMERA-ONLY PUBLICATION AND MAIN BUILD + long Codex checkpoint log (2026-10-27..28) - 8c13399c L9074-10000; research/LIVING_WORLD.md
- CODEX CHECKPOINTS: board sales / save trace, progression, team name, logo, catch rustle (2026-10-31..11-02) - 8c13399c L10002-10054; research/PARTIAL_DEBUG_SYMBOLS.md
- MISSION AUDIT CHECKPOINTS: spline join, result routing, merged audit + parity scope, end-challenge routing (Codex) (2026-11-07..08) - 8c13399c L10055-10184; research/MISSION_SYSTEM_AUDIT.md
- CUSTOM LOGOS IN THE LOCAL CE CLONE (Codex) (2026-11-17) - 8c13399c L10186; research/modding/CUSTOM_LOGOS_CE.md; open: deck / hat visual testing
- NATE POP LANDING INVESTIGATION + RPCS3 COMPARISONS (Community Edition, Codex) (2026-11-21) - 8c13399c L10188-10459; research/NATE_POP_TIMING.md

SKATE 1 LODS + BACK-FACE CULLING (2026-11-30, Claude side session; user: "pls make the skate 1 map use its lods and use backface culling").
- Uncommitted in this tree (on top of the neon session's uncommitted work). Built build/playtest Release (build-skate1-lods.log, 0 errors).
  NOT installed into Skate 3 CE GPU Limit. research/SKATE1_WORLD.md "Detail levels" has the rule, sources and checks.
- Files: assets/include/skate3/assets/skate1_world.hpp, assets/src/skate1_world.cpp, assets/include/skate3/assets/world_district.hpp,
  assets/src/world_district.cpp, renderer/src/visual_map.cpp (__skate1_cull), viewer/src/debug_viewer.cpp (skate1_lod_residency, Skate1Lod).
- Hidden runs from build/skate1-lod-test (hard-linked Skate_3.iso, copied config.ini, own profile): Z_Zen 12 high / 204 low, X Games
  7 high / 209 low, frames whole, validation 0. Not covered: skate3_district_check not rebuilt; no unit test for read_skate1_stream_lods.
- Installed 2026-11-30: G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (SHA 394A2339...20F8, sce-build.json rewritten); rollback
  skate 3.exe.before-skate1-lods + gamedata\sce-build.json.before-skate1-lods.

COLOUR GRADE TOGGLE + REPLAY EDITOR GRADE (2026-11-30, Claude side session; user: "make the map colour correction thing a toggle in
video settings and make it so it appears in the replay editor"). Uncommitted, built (build-colour-grade.log, 0 errors), NOT run, NOT installed.
- Why the editor had no grade: its frames set FrameParams::ice_postfx, so the park / ICE post chain (park_postfx.frag, uber stage 4)
  replaces the fast uber (bloom.frag stage 5), and only the fast uber sampled the colour LUT.
- Now: park_postfx.frag binding 5 = the colour LUT (written by ensure_park_post_targets / update_colour_lut via write_park_post_lut);
  push w = 1 on the uber stage of an ICE frame with the grade on: the same LUT lookup as bloom.frag (HOST; park worlds without ICE unchanged).
- Toggle: VulkanRenderer::set_colour_grade_enabled masks both; DebugViewer::set_colour_grade; OptionsScreen row_colour_grade (101) after
  FPS Counter in Video Settings (screens 4 / 6) "Colour Grade On/Off"; config.ini colour_grade = on/off (playtest_config), saved on change.
- Test plan: hidden run --demo-record, then --demo-play (opens the editor at the end) with --mission-shot-every, colour_grade on vs off.
- Tested (hidden, build/skate1-lod-test): Skate 1 X Games clip via --demo-buffer-at, --demo-play opens the editor; config colour_grade on vs off: editor frames differ by mean 5 / 8 / 20 (RGB), on = the X Games cube's warm look; validation 0. University shows no difference (its cube cc_financial.rgb is missing in this build: pre-existing). The Video Settings row itself was not driven in a run.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA F0F89CF6...8221, includes the Skate 1 LOD work); rollback skate 3.exe.before-colour-grade + gamedata\sce-build.json.before-colour-grade.

OPTIMIZE PASS (2026-11-30, Claude side session; user: "optimise the shit out of the game"). Uncommitted, built (build-optimize.log), NOT installed.
- Measured (hidden, uncapped, build/skate1-lod-test, SKATE3_GPU_TIMING / GPU_PASSES / FRAME_PROFILE; scratchpad perf.ps1 / perf2.ps1).
  User config caps the GPU at gpu_limit 75 (frame ~= GPU / 0.75): GPU time is what raises fps. 1440p University GO on: GPU 4.0 ms
  (world 2.4, skater+board 1.07, reflection 0.12, post 0.12); GO off 3.4; MSAA 1 saves 0.25.
- 1. renderer/src/visual_map.cpp sort_host_runs_spatially (called in debug_viewer after attach_map_islands): maps without TU3 islands
  get each opaque material run in Morton order, so HOST cull blocks are full. Skate 1: 489,705 -> 237,117 blocks; 900p frame 3.54 -> 1.90 ms.
- 2. add_host_clusters: blocks of one material run share a ClusterGroup (0x40000000 | material): one test per off-screen / non-resident run.
  Skate 1 1440p cull_ms ~1.0 -> 0.71.
- 3. Depth pre-pass (renderer/shaders/map_depth.frag, pipeline mp_depth_prepass, map.vert `invariant gl_Position`): plain opaque world
  depth first; exact with the GREATER_OR_EQUAL world test. University 1440p world 2.40 -> 2.27 ms, GPU 4.03 -> 3.90. SKATE3_DEPTH_PREPASS=0 = off.
- Not done: character / board pass (~1 ms at 1440p, ~0.5 ms fixed), Graphics Overhaul cost (+0.6 ms), translated world uber-shader.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 96AD76A1C5563A00E66560F6CE4550B5BD0E44DC776286360F53682DE2D068F7); rollback skate 3.exe.before-optimize + gamedata\sce-build.json.before-optimize.
- 2026-11-30 later (user: "85 fps with the custom renderer is just not going to cut it", then "just keep the optimisation u got now"):
  profiled with the user's own Graphics Overhaul storage (copied into build/skate1-lod-test). Per-feature A/B at 2560x1377: street
  lamps cost 3.3 ms of 7.2 ms GPU (every other feature <= 0.3 ms). Lamp grid 16 x 16 -> 32 x 32 cells and a circle (not square) stamp
  per lamp (vk_renderer.cpp build_lamp_grid, map.frag host_lamp_mask, ShadowUniform stride 64 KB): GPU 7.2 -> 6.25 ms, 85 -> 101 fps
  at gpu_limit 75 (141 fps at gpu_limit 100). Exact: the shader's own range test decides each lamp's light. Tried and reverted: a
  subgroup-uniform lamp loop (subgroupOr of the masks): no gain. Not done: the remaining ~2.3 ms of lamp shading.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe = 3f602641 (SHA 55CD042C...50AE, sce-build.json rewritten); rollback skate 3.exe.before-lamp-grid + gamedata\sce-build.json.before-lamp-grid.
- GPU LIMIT TOGGLE (2026-11-30, user: "make the gpu limit thing a toggle in dev settings"): config.ini [dev] gpu_limit_on = on/off (playtest_config.hpp; main.cpp: off = no limit whatever gpu_limit says). Launcher Settings > Developer shows it; game_settings_panel.py DEV_KEYS_ADDED adds the line under [dev] to an older config.ini. Game built; launcher.exe NOT rebuilt (no PyQt5 in the system Python, skate-3-community-launcher\.venv points at another PC's Python).
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 83A439B1...0680) + launcher.exe (8B831312...3CB1, built with mod-research\launcher-build-venv) = eaa97ba0; rollback *.before-gpu-toggle (exe, launcher, sce-build.json).
