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
a `pb-leaderboard 1` line, then tab-separated `S key title type map mode kind` and `R key player value fvalue when demo` lines (tabs and
line breaks in text become spaces; the demo path UTF-8). Two games writing at once: the last one's book wins.

## Demos

- `save_clip` (F9's clip, F10's last run / two minutes) notes the clip's history ticks in `g_pb_scene_demos`; a run of this scene whose
  ticks are at least 60 % inside the clip gets the demo (`pb_link`), whichever of the two comes first. F10 right after a turn saves the
  turn's run (ChallengeRun), so it lands on that run. Rename Demo moves the link (`Book::rename_demo`).
- A on a run with a demo (`links.view_demo`): this map's demo with its recorded frames goes into the Replay Editor over the game
  (`editor_demo_pending`, as Load Demo does: nothing of the game changes; leaving the editor goes back to the game). Another map's, or
  one without recorded frames: a question first, then the game loads it (Load Demo's re-run, then back to the game, a fresh load). Not
  in an online game (the Replay Editor is off online).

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

## Entry points

- Tab while you skate.
- The **PBs** crossbar row (ce_pbs_icon.hpp: a trophy cut out of the Mods / Challenge Options tile so the row's accent shows through):
  "#Party Play"'s challenge column right above Exit Party Play; the online Multiplayer column under the Player List (lobby and round).
  The menu closes (PauseFrontEnd `pbs_requested_`) and the overlay opens on this session.
- The Party Play map's Versus list: a **PBs** type under 1-Up: All Sessions, then each Party Play session with a score (helper: PB,
  type, map, runs, demos); A opens the overlay on it (`party:pbs[:key]`, the menu closed a frame later).
- Game Settings > Mods > PB Leaderboard > Open PB Leaderboard (`pb_leaderboard_control().open_requested`).

## Checks (2026-12-11, build\game Release)

- ctest pb_book_units (ranking by kind, ties, sessions order, the file round trip with a tab and a UTF-8 demo name, rename).
- crossbar_tests: PBs above Exit Party Play only with the fact; under the Player List in ONLINE_FREESKATE / ONLINE_CHALLENGE, lobby and
  round.
- Hidden Party Play runs (scratchpad pb\pb_run.ps1; `--script-live` with a push-and-flick pad, SKATE3_TEST_PB drives the overlay):
  scores above recorded; F10 at a turn's end linked its demo (ticks 500-1701 to run 501-1823); the pause row and the map list open the
  overlay; A on a run with a demo opened the Replay Editor on its 964 recorded frames.
- Not run: an online game (the row and the run watch are the same code paths), Hall of Meat, a real pad's lock (hidden runs have no pad;
  the lock is the debug camera's way), the mouse.
