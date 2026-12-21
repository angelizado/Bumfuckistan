# PB Leaderboard (CE built-in mod `pb-leaderboard`, 2026-12-11)

User, 2026-12-11: "want a PB leaderboard, so basically it shows a list of all the scores youve got on that session, design the UI so
its kinda like a transparent overaly that pops up when you press tab, if someone saves a demo run while on this map it will show the
demo file and allow you to click it to view the run ... tab is a pretty decent toggle or add a thing in the party play menu that says
PBs and same in online make a custom icon for it in the game too that opens the same menu when your in the leaderboard lock the player
controls and have up and down both dpad and analog stick control the selection have the selection be a colored outline like the mods
page and press b or esc to exit".

All HOST (Community Edition); nothing here is retail behaviour.

## What a session and a run are

- A **session** is a challenge on a map: `<mode>|<challenge id>|<map stem>`, mode `party` or `online` ("party|cc_s3c_berm_turn|DownTown",
  "party|1up_univ_01|University"). Its title is the challenge's (title_id, localized), its type Session Spot / Spot Battle / 1-Up / Hall
  of Meat / Own the Spot.
- A **1-Up's round** is a session of its own (user, 2026-12-21: "for 1ups, pbs should do by round"): the key gets "|round N" and the
  title " Round N" ("party|1up_univ_01|University|round 2", "John Cardiel - 1-Up Round 2"). N is the round's start spot, the 1up
  script's `vars.CurrentStartIndex` from 1 (lab `--one-up-online`: 1 1 1 2 2 2 3 3 3 over three rounds; online's Round Lock pins
  it); a Better Party Play round choice plays its spot as the only one, so N is the choice. The ghost and the pause menu's PBs follow
  the round's session. 1-Up runs saved before this stay in their old all-rounds session.
- A **run** is one turn of the player: from the challenge script's running state (`challenge_running` for spot_battle / hall_of_meat,
  `perform_run` for 1up) to its end state (`end_turn` / `end_run`), watched once a frame in main.cpp (`pb_frame`). Party Play: every
  local player's turns (`party->shown()`, the name `party->player_name`); online: this game's player's turns (`local_turn()`), and a game
  with no such turn (a race) gets its final result (`take_result`, `pb_online_final`).
- The **score** of a run, read from the script as its end state starts (SKATE3_PB_TRACE=1 runs, 2026-12-11; the script's variables at
  each state change are in the log):
  - 1-Up: `vars.RunBestScore` (1up_univ_01: 313.48, then 745.99).
  - Session Spot (CumulativeScoring): the DPO bar's A, the turn's total (cc_s3c_berm_turn: 22, then 125.4 from six lines; B is the best
    total).
  - plain Spot Battle: `vars.TopSequence`, the turn's best line: 0 as each turn starts (countdown -> challenge_running), the best line at
    end_turn (ots_dwtn_02_ol: 11, then 22; Berm Turn's second turn 55 of its six lines). `LastScore` is the last line's.
  - else the leaderboard row's value when the run raised it (Hall of Meat: NOT checked in a run).
  - S.K.A.T.E. (type 4) has no score (letters): not in the book. A run that scored nothing (0) is not in the book.
  - Not from a played demo or a TAS run.
- Better / worse: points and distance more, time less (INFERRED: the time layout's games are races).

## The book (viewer/examples/pb_book.hpp)

`local\mod-data\pb-leaderboard\pbs.txt` (the mod's data folder; the playtest's `local` is the game's own), read at its first use
(`pb::book()`; a menu a scene opens at its start may read it first), written after each run and demo link (a temp file, then renamed):
a `pb-leaderboard 1` line, then tab-separated `S key title type map mode kind` and `R key player value fvalue when demo from to start`
lines (tabs and line breaks in text become spaces; the demo path UTF-8; `from` / `to` the run's history ticks in its demo, -1 or absent
in an older line: not known; `start` "x,y,z" where the board was as the run began, "-" or absent: not known). Two games writing at once: the last one's book wins.

The mod page's switches are the mod's storage (`local\mod-data\pb-leaderboard\storage.txt`, `key\tb:0|1`), read by `pb::setting`:
`ghost` (PB Ghost) and `auto_demo` (Auto Save PB Demos), both on unless switched off.

## Demos

- `save_clip` (F9's clip, F10's last run / two minutes) notes the clip's history ticks in `g_pb_scene_demos`; a run of this scene whose
  ticks are at least 60 % inside the clip gets the demo (`pb_link`), whichever of the two comes first. F10 right after a turn saves the
  turn's run (ChallengeRun), so it lands on that run. Rename Demo moves the link (`Book::rename_demo`).
- A on a run with a demo (`links.view_demo`): this map's demo with its recorded frames goes into the Replay Editor over the game
  (`editor_demo_pending`, as Load Demo does: nothing of the game changes; leaving the editor goes back to the game). Another map's, or
  one without recorded frames: a question first, then the game loads it (Load Demo's re-run, then back to the game, a fresh load). Not
  in an online game (the Replay Editor is off online).
- Auto Save PB Demos (user, 2026-12-11: "maybe a setting to auto demo a pb would be cool"): a run that is its session's new PB and has
  no demo yet saves itself once it ends (`pb_record` asks, `pb_after_frame` saves after the runs' watch): `save_clip` over the run's own
  ticks (at most five minutes, history on) into the demos folder's `PBs` subfolder as `<game> PB <score>.s3demo` (" (2)" and on when taken; a time's ":"
  becomes "."), no Rename Demo prompt (the name is given). The clip's ticks are the run's, so the run gets it (`pb_link`) with its
  `from` / `to`. Once the file is on disk, one line "Saved your PB: <name>" at the top left (user 2026-12-19: "make it show up like
  where the old chat thing was"): the chat box (grey) in an online game, else the game's event log movie (hud2/hud_online_eventlog2,
  its lines leave on their own after 20 s). Before, "Saving your PB ..." / "Saved ..." were central texts, and in Party Play (no
  challenge host, so nothing hid central texts) they stayed on screen; demo notices now hide after 3 s there too.

## The PB ghost (tools/deck_viewer/pb_ghost.hpp)

User, 2026-12-11: "a compare against ghost would be sick".

- A Party Play scene, and a scene of a game that can go online (it keeps the online puppets' slots: user, 2026-12-11: "do the PBS
  ghosts show up online btw, ovs only for U"), with the mod on and not the character-creator set, keeps two extra actors: a copy of the player's character and of
  the stock board, each as a bundle of its own (`pb_ghost::own_bundle`, the same file spelt `<folder>/./<name>`): the instances of one
  bundle share one look, and the ghost's is see-through, which must not reach the online puppets or a waiting Party Play player that
  ride the same files.
- Its track: the session's best run with a demo (`Book::best_with_demo`: the PB when it has one; before a run, read ahead), and once
  the player's run begins, the best one that began within 10 m of where it began (each run keeps its start: a 1-Up's rounds are at
  other spots, a Session Spot's first turn begins at the map's spawn); read on a worker once its file is on disk (`pb_after_frame`; the
  mod page's switch read twice a second). Shown only when the track's first frame is within 10 m of the run's start (an older run with
  no start is measured this way); "PB <score>" over it, "Best here <score>" when it is not the session's PB. A demo of another map or
  without recorded frames is not shown.
  The frames are kept packed (`replay::math::pack_actor`, 20 bytes a joint) with the deck body and the hips.
- Its clock: a Party Play run, or an online turn of this game's player (the watch's `player` >= 0; another player's turn is -1),
  starts it at the watch's running state (`live_from`, the history tick, as the book's `from`). Online it is drawn in this game
  only: nothing of it goes over the wire, and its label goes with the online name tags. Each drawn frame shows the PB run's tick `from + (ticks - 2 + alpha) - live_from` (a recorded frame after n ticks is tick
  n - 1, and the frame's skater is drawn between the last two), blended between the two recorded frames around it as the Replay Editor
  blends (`Recorder::sample`). It goes at the end of that run's ticks, when the run ends or restarts, in the Replay Editor, while a
  demo or a TAS run plays, and when PB Ghost is off.
- The skin: the recorded joints by name (the demo's `skater_joints`), a joint the demo lacks on its nearest ancestor that it has
  (set_character_joint_poses_named's rule). The board: the deck body as online play's board (`online_play::rigid` of the snapshot's
  last body), its wheels turned by `board_wheel_spin`.
- Its skater (user, 2026-12-11: "the demos literally pack the skater recipe in just use that"): the demo header's profile (the
  Create-A-Skater recipe it was recorded with), built on a worker as online play builds another player's created skater
  (`CasLiveSkater::build_for_puppet` + its own board, `board_for_puppet` / `marquee_board_model`) and swapped onto the pair in one
  rebuild (`replace_extra_actors`; ghost scenes set `live_actor_looks`, so the swap replaces the model's part alone: 55-85 ms). The
  swaps pass `ActorSwap::keep_look`, so the new bundles keep the ghost's look slot (a swapped instance had none: solid). A recipe is
  built once a scene; one that does not build leaves the scene's own skater on the pair.
- The look: opacity 0.5, TU3's ghost opacity (sub_8278C4D8's Sk8::Ghost; here the 4x4 dither of map.frag's look slot), and
  "PB <score>" over the hips (1.3 m, the online name tags' height) in the shxsta label's way (append_overhead_label).

## The overlay (viewer/examples/pb_overlay.hpp)

- A see-through panel (navy at 78 %, the UI grain at 10 %) in the Mods list's dress: `CeListKit` is render_mod_list's drawing (the same
  colours, card inner shadow, glow text, the lit frame with breaks round the highlighted row, the game's button pictures).
- Runs view: header (PERSONAL BESTS, the session's title, type, map, mode), the PB strip (the best score, runs and demos, who and when),
  the runs best first (place, score, player, "Today 14:32", PB and DEMO tags). Sessions view: every session with a run, the one played
  last first (title, type, map, runs, demos, PB). A plays a run's demo / opens a session; Y switches views; B goes back (to the sessions
  a session was opened from) or closes; a question (another map's demo) takes A / B.
- Input: PauseMenuHost::frame takes the pad while it is open (A / B / Y / Start closes; up / down from fe_directions: the D-pad and the
  left stick with the front end's repeat); main.cpp keeps the pad for it (`pb_pad`, read before the Media Controls block) and gives the
  frame's other readers a neutral one (as the debug camera does), so the skater, Party Play's ready screen and the mods see nothing.
  Keyboard: Tab toggles it (main.cpp, not over a menu, typing, an editor, the debug camera, a demo or the Replay Editor), Enter / Esc /
  Up / Down become A / B / D-pad in the menu's buttons (a Keyboard pad with the same keys gives one press, not two). Mouse: rows and the
  button hints (pb_mouse, from the Mods list's mouse). The exposure arrows are off while it is open.
- Delete (2026-12-12; user: "allow a user to delete pbs in the menu"): X (keyboard Delete, the hint's click) asks first (the overlay's
  own question: A yes, B no). In the runs view it deletes the highlighted run (the PB too), in the sessions view every run of the
  highlighted session. `Book::remove_run` / `remove_session` take a run out by clearing its key (indices stay valid: main.cpp holds
  run indices for demos still being written, and link_demo skips a deleted run); ranked / summaries / save leave it out, and a session
  left with no run is not written. `Links::demos_removed` gives the host the runs' demos: one in demos\PBs (Auto Save PB Demos)
  that no other run has is deleted (and dropped from g_pb_scene_demos); a demo saved by hand stays in Load Demo's list. Test hook:
  SKATE3_TEST_PB command `x`.

## Entry points

- Tab while you skate.
- The **PBs** crossbar row (ce_pbs_icon.hpp: a trophy cut out of the Mods / Challenge Options tile so the row's accent shows through):
  "#Party Play"'s challenge column right above Exit Party Play; the online Multiplayer column under the Player List (lobby and round);
  (user 2026-12-19: "make the pb leaderboard always be in the menu") every other mode right under its Party Play row (free skate's
  Career > Main: 8 rows, the movie's most), else at the end of its first column (crossbar_tests checks Career, CareerPark, FreePlay,
  FreePlayPark). Not in a career challenge's own column (Restart / Objectives / Quit). Still only while the mod is on.
  The menu closes (PauseFrontEnd `pbs_requested_`) and the overlay opens on this session (none, as in free skate: on all sessions).
- The Party Play map's Versus list: a **PBs** type under 1-Up: All Sessions, then each Party Play session with a score (helper: PB,
  type, map, runs, demos); A opens the overlay on it (`party:pbs[:key]`, the menu closed a frame later).
- Load Demo (the Replay Editor's menu) lists one folder at a time (user: "in the load demo have it click that folder then have the list
  be that"): in the demos folder a row for each subfolder with demos first ("PBs folder (n demos)"), then its own demos; in a
  subfolder "Back to all demos" first (`EditorModel::open_demo_folder`; opening Load Demo from the menu starts at the demos folder).
- Game Settings > Mods > PB Leaderboard > Open PB Leaderboard (`pb_leaderboard_control().open_requested`); the same page has PB Ghost and
  Auto Save PB Demos.
- The launcher's Mods page: a PB Leaderboard card (built in, its switch the config.ini `[mods] pb_leaderboard` line) whose details also
  have PB Ghost and Auto Save PB Demos (user, 2026-12-11: "where is the toggle to turn on and off auto demo pbs ... make this entire like
  pb system a togglable mod in the mods section"): launcher/gui/main_window.py MOD_PAGE_SWITCHES, written to the game's own storage of
  them (gamedata\cache\files\local\mod-data\pb-leaderboard\storage.txt, backend/game_settings.py `set_mod_flag`). The launcher lists the
  game's mods from the config.ini's [mods] lines, so a config.ini older than a mod gave it no card (the user's had no
  `pb_leaderboard`, `custom_font`, `custom_challenges` or `movable_hud`): at its start the launcher adds the missing lines from the
  default config.ini it carries (backend/bundled_game.py `add_missing_mods`), valued as the game has them (its local\mods.txt switch,
  else the default).

## Checks (2026-12-11, build\game Release)

- ctest pb_book_units (ranking by kind, ties, sessions order, the file round trip with a tab and a UTF-8 demo name, rename).
- crossbar_tests: PBs above Exit Party Play only with the fact; under the Player List in ONLINE_FREESKATE / ONLINE_CHALLENGE, lobby and
  round.
- Hidden Party Play runs (scratchpad pb\pb_run.ps1; `--script-live` with a push-and-flick pad, SKATE3_TEST_PB drives the overlay):
  scores above recorded; F10 at a turn's end linked its demo (ticks 500-1701 to run 501-1823); the pause row and the map list open the
  overlay; A on a run with a demo opened the Replay Editor on its 964 recorded frames.
- Not run: an online game (the row and the run watch are the same code paths), Hall of Meat, a real pad's lock (hidden runs have no pad;
  the lock is the debug camera's way), the mouse.
- The ghost and Auto Save PB Demos (scratchpad pb\pb_ghost_run.ps1: `--script-input` + `--script-realtime`, which records demo
  history, unlike `--script-live`): Berm Turn turn 1 scored 201 and saved "Berm Turn PB 201.s3demo" (1421 frames), the ghost read it
  and showed in turns 2 and 3 (hidden at each end). That run began at the map's spawn and the later turns at the Berm, which is why a
  run's start is kept and the ghost is the best run that began within 10 m of the player's. 1up_univ_01: a run whose inputs matched the
  PB run's put the ghost and the skater at the very same board position at every traced tick (the clock is exact); a later round at
  another spot hid the ghost ("began 293.8 m from where this run began") and its 300 saved "John Cardiel - 1-Up PB 300.s3demo".
  Screens: the ghost dithered at 0.5 with "PB 132" over it (scratchpad pb\runs\u1_1900.png, u2_1800.png).
- With the user's skater (scratchpad pb\pb_user_run.ps1: SKATER.P + config.ini copied from build-dist\My version): the ghost's skater
  built from the demo's recipe in 43 ms and swapped in 55-85 ms, still dithered (u3_1800_zoom.png); Load Demo showed "PBs folder (1
  demo)" and, picked, "Back to all demos" + the PB demo (u5_2760 / u5_2850). Video (notes folder ce-new-mods\pb_ghost_video.mp4):
  run 1's PB saving itself, run 2's ghost (the skater standing so the camera watches it), Tab, Load Demo > PBs. Capture runs
  (SKATE3_CAPTURE_VIDEO) step 1/30 s a frame: --menu-input / SKATE3_TEST_PB frames are about (tick - 61) / 2 there; a
  --script-realtime run ends 2 s after its pad script's last line.
- pb_book_units also: the run's ticks and start read back, an older R line (no ticks) reads as "not known", best_with_demo picks the
  PB, or the best run that began at the player's spot, or none; a PB demo's name.

## Rollaway tail: Skate 2 world and challenge pack PB demos (2026-12-19, branch pb-rollaway)

User: "make skate 2/ smokey demos extend demo into the 2s so you can see the rollaway when auto demos are recorded". HOST.

- `pb_rollaway_ticks` (main.cpp): a run in a Skate 2 world (San Vanelona, its DLC worlds) or a challenge pack's game (Smokey's
  Challenges: cc_ ids in the session key) ends on its landing, so its Auto Save PB Demos clip ends 120 ticks (2 s) after the run.
  `PbAutoDemo::to` is then ahead of the history: `pb_after_frame` waits for those ticks; a scene that ends first saves what it has
  (the run's end flush before the open-clip save). Other runs are as before (to = the run's end).
- SKATE3_TEST_PB_DEMO uses the same rule. Hidden runs (free skate, hook at frame 900): San Vanelona "the clip 4 s (1758 to 1998)",
  2 s before the hook and 2 s after; University 2 s, saved at once.
