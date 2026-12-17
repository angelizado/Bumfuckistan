# TAS tools (tool-assisted runs)

The TAS tools mod lets you build a run tick by tick: record it, slow the game down, step one tick at a time, go back to any point and
record again from there, edit every input in a graph editor, keep several takes side by side and stitch them together, and save the
whole thing as a `.s3tas` file. It works in Free Skate and in Party Play (the whole event, scored as the game scores it).

The tools are in every Community Edition `skate 3.exe`, but locked: they need the **TAS Tools mod** (`TAS Tools.sce`, type `tas`).
Install it in the launcher (Mods > Install), switch it on, and play. Without it, F7 says the TAS tools are unavailable.

## Starting a TAS run

- **Free Skate:** F7 opens the TAS page: **New TAS run here** starts a TAS run from the skater's spot and heading (the game loads
  the spot again, a clean start), **Open a TAS file** opens a saved one.
- **Party Play:** set the event up as usual (Better Party Play's choices included), then F7 > **New TAS run here**: the TAS run is
  that event from its start. The party starts on tick 30 of the take (the game's own settle time); the take's first 30 ticks are
  neutral and the run goes straight there. The ready screen ("Press A") is answered on the tick it opens. The bar shows the
  standings (the leaderboard's scores) as the run goes. The bar and F7 stay up over the event's own screens (its results at the
  end, a pause menu): the editor opens over them and going back to an earlier tick starts the run again as usual.
- Not yet: online games and career challenges (F7 says so).

## Keys

| Key | |
| --- | --- |
| F7 | the graph editor (open / hide) |
| F4 | pause / play |
| F11 | one tick (held: ten a second) |
| PgUp / PgDn | speed: 1, 2, 5, 10, 25, 50, 75, 100, 150, 200 % |
| Insert | record on / off: from this tick the pad is written into the take |
| Home | back to tick 0 (editor closed) |

Every tick is still 1/60 s of game time, whatever the speed: a run made at 10 % plays back the same at 100 %.

## Where the editor goes: over the game, beside it, or its own window

The bar's **Beside** and **Pop out** buttons (Ctrl+B / Ctrl+P; the same again goes back) move the editor:

- **Over the game** (neither on): the editor covers the lower half of the picture, as it always did.
- **Beside** (one window; for one monitor or a windowed game): the game's whole picture is made smaller above the editor, nothing of
  it covered, and the editor is drawn at the window's own resolution.
- **Pop out**: the editor in a window of its own (move it to another monitor, size it as you like); the game shows full size and
  uncovered. Its keys work there as in the game's window (F4, F11, PgUp / PgDn, Insert, typing in the table). Closing it puts the
  editor back over the game; it comes back where it was after a reload (going back for real).

The choice is kept for the next TAS run. Hiding the editor (F7) shows the game full size; F7 again brings the layout back.

While the TAS page or the editor is up, the mouse cursor is shown and free (Custom Logos' Mouse Lock lets go of it, as for a menu); when
the editor is hidden again, a lock that was on comes back with the game.

Recording overwrites the take from the tick it starts at and keeps the ticks after the last one recorded. To try something else from
a point, **Branch** first (a copy of the take) or just record over it (Ctrl+Z takes a whole recording back).

## The graph editor

The active take over the ticks: the sticks (LX LY RX RY) and triggers (LT RT) as curves, the 14 buttons as bars. The orange line
is the game's tick (red while recording). Under the ruler: green = the ticks whose result is known (their checksum from the last
run of these inputs), orange = inputs changed before the playhead (the game shows the old result until it runs them again), red
= a desync.

Mouse: drag on a stick / trigger lane to draw its values; drag on a button lane to paint it on or off; right-drag (or Shift+drag)
selects ticks over the lanes it crosses; a click on the ruler (or Ctrl+click on a lane) goes to that tick; the wheel zooms, Shift+wheel
or a middle-drag scrolls.

**Right-click** (a click, not a drag; in the graph, the table, on the ruler or anywhere on the editor) opens a menu of every action,
each with its key beside it: playback, the edits, markers, saved inputs, the view, takes and files. Actions that need a selection (or
a marker, or the clipboard) are greyed out without one. A right click inside the selection keeps it; elsewhere it clears it (in the
table it picks the cell). "Go to tick n" and "Add a marker" use the clicked tick.

Keys on a selection: Delete clears it, Shift+Delete deletes the ticks (later ones move back), Ctrl+I inserts that many empty ticks,
L draws a straight line from its first value to its last, S smooths it (Shift+S more), 0 sets the sticks to the middle, + / - nudge
the values, B toggles the selected buttons, Ctrl+C / Ctrl+X / Ctrl+V copy, cut and paste over (at the selection or the playhead).
**Ctrl+Shift+X** cuts the selected ticks (every lane) and closes the gap: the ticks after them move back. **Ctrl+Shift+V** pastes as
new ticks: the ticks from there on move on (Ctrl+Shift+X then Ctrl+Shift+V somewhere else moves a stretch of the run).
Ctrl+Z / Ctrl+Y undo and redo, F fits the take, Home / End go to its ends, Esc clears the selection (again: hides the editor).

Buttons: Play / Pause, Step, Rec, speed - / +, Start (tick 0), Re-run (the whole take again from its start, see below), the take (< >),
Branch, Stitch (this take before the playhead + the next take from the playhead on, as a new take), Delete (the take), **Trim** (the
take ends at the playhead: the ticks after it go; Ctrl+T; Ctrl+Z brings them back), Save, Save new, Open, Export (a demo; with ticks
selected, only those: the demo shows the selection, the ticks before it run unseen when it plays and the ones after it are left out),
New (a new TAS run here), Leave (back to your own game), Table / Graph, Hide.

While the game runs its inputs again (going back for real, or Play after an edit), the picture you were on is held and the bar shows
`RUNNING THE INPUTS TO TICK n` with how far it is; the game goes on from there.

## Markers

Named ticks: **M** drops one at the playhead (or "Add a marker" in the right-click menu at the clicked tick) and asks for its name
(Enter keeps the one offered). They show as flags with their names on the ruler and a line over the lanes (a diamond by the tick
number in the table). **[** and **]** go to the marker before / after the playhead; dragging along the ruler sticks to a marker near the
mouse. Right-click near one to rename or delete it. Markers are saved in the `.s3tas`, Ctrl+Z takes their changes back, and inserting
or deleting ticks before a marker moves it with them.

## Saved inputs

A lot of a run is the same few moves. Select ticks (and the lanes you want), **Ctrl+K** saves their inputs under a name, as
`tas-runs\inputs\<name>.s3tasclip` (a small text file: it can be shared). **Ctrl+L** lists the saved ones: **Put in** inserts one at
the selection (or the playhead) as new ticks (later ticks move on), **Over** writes it over the ticks there (only the lanes it was saved
with). Both are one undo step.

## Re-run

**Re-run** runs the whole take again from its start, to its end, with the inputs as they are now (every tick keeps its picture), then
shows the tick you were on: afterwards the whole take can be scrubbed without a load. The bar shows the progress meanwhile.

## Controller cam

**Ctrl+G** (or the bar's **Pad** button, or the menu) puts a controller over the game showing the inputs of the tick on screen: off,
Xbox, PlayStation in turn. It is the Replay Editor's controller cam (the same setting and pictures; bottom right, movable with Movable
HUD). While scrubbing it shows the viewed tick's inputs.

## Debug info

**Ctrl+D** (or the right-click menu's View > Debug info) turns the readout at the top left on and off (on to start with; it sits where
the FPS counter goes, under the TAS bar, and moves with the FPS counter in Movable HUD). It is the tick on screen's, so it follows
scrubbing:

- `TICK n` (and `VIEW` while scrubbing), what the board is doing (Ground, Manual, Take-off, Air, Grind, Grind trick, Plant, Bail, Off
  board), the air time while in the air or the wheels on the ground, and the physics state number;
- `SPEED` along the ground (across it in the air), `UP` (the vertical speed) and `Y` (the deck's height in the world; in the air also
  its height over where it left the ground), in the game's units (Game Settings: metric km/h and m, imperial mph and ft);
- the last landing: clean, sketchy or bailed, its tick and how many ticks ago, and that air's height and drop;
- the trick line's score and multiplier while a line is going.

## The table

Tab (or the Table button) shows the same take as a table: a row a tick, a column each for LX LY RX RY, LT RT and the 14 buttons. The
playhead's row is orange, green tick numbers are the ticks whose result is known.

- Type a value and press Enter: sticks as -1 to 1 (`0.5`, `-1`, `+.25`) or the raw value (`16384`), triggers 0 to 255 (or `0.5` for half).
  Enter moves down a row, Tab right a column, Up / Down move too, Esc cancels. Enter or F2 (or a double click) on a cell edits its value.
- With several cells selected (Shift + arrows, or a drag), the typed value goes into every one of them (sticks and triggers each read
  it their way; buttons: 0 off, anything else on).
- Buttons: Space (or Enter, or a double click) toggles the selected button cells; 1 presses them, 0 lets them go.
- A click on a tick number takes the game to that tick. The wheel scrolls; Home / End go to the take's first / last tick.
- Delete, Shift+Delete, Ctrl+I, Ctrl+C / X / V, Ctrl+Z / Y, L and S work on the selection as in the graph.

Typing goes through the game's one text-entry framework (assets::TextEdit and the window's key queue), as every typed entry does.

## Going back: scrubbing without a load

There are no save states, but the game keeps the **picture** of every tick it runs (the skater's pose, the board and the game camera
as the tick left them, plus the people around as the frame drew them), with that tick's checksum: the ticks a load or a re-run goes
through unseen get theirs too, so a run opened from a file plays back smoothly at once. Going back to a tick (the ruler, Start / Home,
a tick number in the table, Ctrl+click) shows that picture at once and the game holds where it is: drag along the ruler and the
pictures follow the mouse. The bar says `VIEW` and the game's own tick; a thin line on the ruler marks it. A viewed tick shows its
**own HUD**: each tick also keeps what the HUD showed after it (the trick display, and in Party Play the timer, the score bar, the
leaderboard, the S.K.A.T.E. column), so scrubbing, editing and Re-run keep the Party Play UI as it was at that tick. The live game's
menus and end-of-event cards (a results card at the run's end) are left off it, and so are the HUD's one-off events (central messages,
letters, the 3-2-1). While a seek runs (the picture held), no HUD is shown. With the editor over the game, the HUD of the lower half
(the timer, the score bar, the leaderboard, the trick display) is drawn above the editor, all of it lifted alike; Beside and Pop out
show the game's whole picture as it is.

- From a viewed tick, **Play** runs the pictures on to the game's tick and the game goes on from there (no load), **Step** / F11 goes a
  picture at a time, **Rec** goes back for real (a load) and records from that tick.
- A picture counts only while the core still knows that tick's checksum for the inputs as they are: after an edit before it (or on
  another take) it is not shown, and going there loads.

Going back for real (a tick never shown, inputs changed, Rec from a viewed tick) loads the run's start again (2 to 3 s) and runs every
tick up to T (about 500 ticks a second here, 60 a frame; the log line `TAS at tick T after n s (k of its T ticks with their picture)`
says every tick got its picture), then holds. Going forward over
inputs that did not change runs on from where the game is. After an edit before the playhead, Play first re-runs the inputs to there,
then goes on. The pictures take memory (up to ten minutes of ticks are kept).

Each run of a tick compares its checksum (the board's and skater's bodies, in Party Play the standings too) with the last run of the
same inputs: if one ever differs, the bar says DESYNC and the tick.

## Files

- `.s3tas` (Ctrl+S, Save new): the run's start, every take, the active take, the playhead, the speed, the markers and the known checksums. In
  `gamedata\tas-runs` (a checkout: `local\tas-runs`). Opening one (Open, or `skate 3.exe --tas-open FILE`) starts its run and goes to
  where it was saved. The file is checked on load (a changed byte is refused).
- **Export** writes the active take as an ordinary demo (`gamedata\demos\<map>-<time>-tas.s3demo`, marked `set tas 1` in its header):
  anyone can play it, check it (Validate / `--demo-verify`) and render it to a video with the demo renderer, with or without the mod.

## The lock (how "no mod, no TAS" works)

The source is public, so a key check alone would be one deleted `if`. Instead the TAS core is not in the source at all:

- The core (the take and its edits, stitching, the `.s3tas` reader / writer, the per-tick choice of pad, the playback controls)
  is a DLL whose source is kept privately. The repository holds it only **encrypted**: `tas/sealed/tas_core.sealed` = AES-256-GCM of
  the DLL (Windows' bcrypt), its header authenticated with it. `tas/include/skate3/tas/seal.hpp` describes the format exactly.
- The key is 32 random bytes that exist only in the TAS mod (`mod/tas.s3taskey`). The game reads it from `gamedata\tas\<mod>\mod`
  (the launcher copies it there for an enabled mod), opens the sealed core with it and maps the DLL from memory (it is never written
  to a file: `tas/src/memory_module.cpp`). Everything the game asks of it goes through one C interface, `core_abi.h`.
- Without the key the ciphertext cannot be opened, so the public build has the hooks and the editor's drawing but nothing to drive
  them.
- Not RSA: a signature only says who made something; it hides nothing. Encryption is what makes the code unavailable.

The limits, plainly:

- Anyone who **has** the mod has the key, and anyone running the TAS can read the opened core out of the game's memory and share it.
  The lock keeps the tools away from people without the mod; it cannot keep them from someone who has it and wants to leak it.
- The game's own code is public and already re-runs recorded inputs exactly (demos). Someone could write their own TAS on it. The lock
  protects these tools, not the idea.
- TAS-made demos are marked `tas`, but the mark is a header line: it can be removed. A demo's checksums prove the inputs give that
  run; they cannot prove a human played them (research/DEMO_FILES.md said so from the start).

## For developers

- `tas/` (public): `core_abi.h` (the interface), `seal.*` (the format, bcrypt), `memory_module.*` (the in-memory DLL loader),
  `core_loader.*` (key search, opening, `Session`), `tas_screen.*` (the bar and the editor, on replay/studio's `ui.hpp`),
  `tools/tas_tool.cpp` (`skate3_tas_tool keygen | seal | check | id`, never prints a key), `tests/` (ctest `tas_lock_tests`: the format
  against known answers, wrong key / changed bytes refused, a stand-in core sealed with a throwaway key and run from memory).
- `tools/deck_viewer/tas_host.hpp` + the `==== TAS ====` blocks in main.cpp: TAS runs (a header-only demo is the run's start,
  `demo_launch` sets the game up from it; `--tas` marks the run), the tick loop, Party Play's start tick and ready screens.
- The private core is built only when CMake is given `-DSKATE3_TAS_PRIVATE_DIR=<folder>` (its `core/` source and `tas.key`): the build
  then seals the DLL and refreshes `tas/sealed/tas_core.sealed` (the same DLL seals to the same bytes, so an unchanged core does not
  change the file). Without it the committed sealed core is built into the game. The core is built for the loader: static C runtime,
  no thread-local storage (`/Zc:threadSafeInit-`), and **no C++ exceptions** (a module the Windows loader does not know cannot find a
  throw's type information: `_HAS_EXCEPTIONS=0`, `/EHs-c-`).
- An ABI change (`S3TAS_ABI_VERSION`) needs the core rebuilt and resealed by whoever has the private folder. ABI 2 (2026-12-13):
  `marker_set` / `marker_get`, and `S3TAS_ACT_RERUN` with a tick (the whole take: its length).
- `tas/include/skate3/tas/input_clip.hpp`: the saved-inputs file (ctest `tas_input_clip`).
- `python tools/make_tas_mod.py KEY OUT.sce` packs the mod (never commit its output: it holds the key).
- Test hooks (hidden runs): `--tas-key FILE`, `--tas-new-at FRAME` (the TAS page, and 45 frames later a new run), `--tas-script
  "run 1|run 2|..."` (the TAS screen's keys and mouse per run: `F:key=K`, `hold=K/N`, `click=x,y`, `drag=x0,y0,x1,y1,N`,
  `rdrag=...`, `wheel=N`), `--tas-trace` (a `TAS_SCREEN` line a frame, and a `TAS mouse` line when the cursor is freed or given
  back to the game), and with `--script-input FILE --script-realtime` the script is
  the player's pad while recording. `SKATE3_CAPTURE_VIDEO=<file.mp4>` films a captured TAS run at game speed.
  `SKATE3_TEST_TAS_PAUSE=<frame>` opens the pause menu over the first TAS run at that frame (a menu over the run; `--menu-input` does
  not reach a TAS run: demo_launch drops it). In `--tas-script`: `rclick=x,y` (the right-click menu), `type=TEXT` (also into the name
  box), keys `LBRACKET` / `RBRACKET`, `key=CTRL+SHIFT+X`. The trace line names the popup, the markers and the controller cam.
