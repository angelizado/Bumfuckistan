# TAS tools: design notes and measurements (2026-12-03, branch `tas-tools`)

User, 2026-12-02: "its gonna make a mod that can be shared, you can pack the code into the exe but make some part of the code rely on a
crucial like rsa key or summit that is only distrubted in the mod, the mod is going to be a complete TAS tooling saving being able to do
a run and then go back and tweak with a graph editor and being able to slow the game down and stitch inputs", "assume btw the source
code is going to public so the encryption of the tas tooling must be able to be seen but without the rsa key its impossible to use";
2026-12-03: "make sure the tas files can be saved and loaded", "these tas tools also need to work in like party play too as this is going
to be used to figure out like perfect scores". Players' and developers' page: docs/TAS.md. Everything here is HOST.

## Decisions

- **The lock:** the TAS core (model, edits, file format, per-tick decision, controls) is a private DLL; the repository and the exe hold
  it only as AES-256-GCM ciphertext (tas/sealed/tas_core.sealed); the key is only in the mod. Not RSA (a signature hides nothing). The
  ciphertext's nonce is HMAC-SHA256(key, "s3tas nonce\0" + DLL)[0..12): deterministic, so the sealed file only changes when the DLL does
  (the DLL is linked /Brepro, no debug directory).
- **Rewind = re-simulation**, no snapshots (the reasons are research/DEMO_FILES.md's census: Lua and the graph cannot be copied): a TAS
  run is a demo-play run of a header-only demo (the run's start), so demo_launch / the playback set-up (props, population, skater, pinned
  settings, frozen profile) apply as they do to demos.
- **A TAS tick is a scripted tick**: the core's pad in `tick_pads[0]`, push 0, steer / brake from `viewer::host::decode` (as
  `--script-input` ticks), `control_tick` + `camera_tick`, the camera basis left as `camera_tick` set it (not forced from a recording).
- **Party Play**: the run is the event from the scene's start with the party's arguments (header `set party_*` lines; the Better Party
  Play switch and its cutscenes switch pinned with `--mod party-play-plus=...` / `--party-cutscenes`); the party is created on tick 30 of
  the run (not on presented frame 30 with its data read in the background); the press-A ready screen is answered right after the tick
  that opened it; the waiting players' shapes are handed to the solve after every tick; Better Party Play's LB + Up reset is off. The
  per-tick checksum adds the leaderboard rows' values.

## Found on the way

- **C++ exceptions cannot work in a DLL mapped from memory.** `_CxxThrowException` asks `RtlPcToFileHeader` for the throw's image;
  for a module the loader does not know it finds none, the type match fails and the process ends with 0xC0000409 (fail fast). Seen with
  a stand-in core that threw and caught: `RtlAddFunctionTable` (registered) is not enough. The core is built with `_HAS_EXCEPTIONS=0`,
  `/EHs-c-` (nothing in it throws; out of memory ends the game as anywhere else). The loader also refuses static TLS and delay imports.
- `SKATE3_CAPTURE_VIDEO` writes 30 frames a second of video but the game's clock followed the real clock, so a hidden run's video
  was slow motion. A captured TAS run now steps 1/30 s a frame (`raw_frame_seconds`).
- **The user's first hand test (2026-12-03): Close on the F7 page left the page on screen, and nothing could be clicked.** The canvas
  (replay/studio `ui::Canvas`) keeps its last frame's drawing until `begin`, and the host only runs `TasScreen::frame` while the
  screen is open or a TAS run is on, so after Close (or Esc / F7) with no run the last drawing of the page stayed up for good. Now
  the screen clears itself when it closes with no run, and the host calls `idle()` on a frame it does not run it. The mouse: Custom
  Logos' Mouse Lock (on by default) hid and clipped the cursor on the first click, because the mouse block counted menus and the
  Realistic window but not the TAS screen. The host's own overlay screens now say whether they take the mouse
  (`PauseMenuHost::host_overlay_mouse`, next to `host_overlay`), and the mouse block counts that as a menu: the TAS page / editor and
  the Realistic Mod's window; the Advanced Editor was already counted (the Replay Editor's `replay_active`).
- **Scrubbing loaded the map (user: "really anoyying ... needs fixing pronto").** Savestates were looked at and dropped: the tick's state
  is in a 9,000-line scene function's locals and lambdas, about 15 function-local statics, unique_ptr hosts (party, living world with
  per-AI graph drivers), a DeckLab with a raw pool pointer and camera callbacks bound by reference, and demo_checksum covers only the
  bodies (a missed field would be a silent desync). Instead each shown tick's picture is kept (the Replay Editor's Sample: snapshot,
  joints, game camera, extra actors) with that tick's checksum, and shown for a tick behind the game while the core still knows that
  checksum. The capture runs once a frame (the pose is built at draw time), so real seeks now run 24 ticks a frame instead of 240 to
  leave a picture every 24 ticks (a tick shows the nearest kept picture of the 30 before it). The core's tick reads the target one
  frame before its seek is over (tick_done sets it), so "record once there" retries until the core accepts RECORD.

## Measured (hidden, muted runs, Easy, this PC, build\game Release of the worktree)

| Check | Result |
| --- | --- |
| ctest `tas_lock_tests` (SHA-256 / HMAC vectors, seal round trip, other key / changed byte / changed header / changed tag / forged key id refused, stand-in core mapped from memory and called, key search) | pass |
| ctest `tas_sealed_core_opens` (the real sealed core opens with the private key, makes / saves / loads a project in a second mapping) | pass |
| ctest `tas_core_private` (rows coding, file round trip / damage / format, edits, record, stale + rerun, desync, branch, stitch, save / load through the API) | pass |
| Free skate: new TAS run, recorded 1359 ticks of clip_ride (the script as the player's pad), saved (13.6 KB), Home, replayed | all 1359 ticks equal, no desync |
| the saved file opened in a new process (`--tas-open`), fast-forward to its cursor | 1359 ticks equal to the file's checksums (a later file: 2886 ticks fast-forwarded in 4.2 s, no load in it) |
| mouse paint on A from tick 100, undo, redo, Play (stale: restart + rerun), Branch, draw LX, Stitch, Play, Export | done; the exported demo: `--demo-verify` "DEMO VERIFIED: all 1359 ticks" |
| clip_long (off the board and walking, BipedGround 1263..1467: the camera-relative stick), recorded 2886 ticks, Home, replayed | all equal, no desync |
| Party Play `ots_univ_01_ol:player` (Spot Battle, solo, Better Party Play): new TAS run, recorded to tick 2828 (two turns), saved, Home, replayed | ready screens answered at ticks 729 and 2320 both times, all 2828 ticks equal (standings in the checksum), no desync |
| the table: "0.5" typed into LX at tick 5, "-1" into RX over a selection of ticks 6..9, Space on A at 10, Ctrl+Z / Ctrl+Y | the edits as typed (filmed: SKATE3_CAPTURE_VIDEO) |
| the editor's Open list from a free-skate TAS run, picking a Party Play file | the party set up from the file, 2828 ticks fast-forwarded, 7.6 s with the load |
| Party Play at Danny Way's Mega Compound (`DLC_DW_MegaCompund.skate --party-play ots_dwmc_01_ol:player`, Spot Battle "Garden Rail"): recorded 1379 ticks (score 762), back to tick 0, replayed at 50 % then 100 % | ready screen at tick 219 both times, the same 762, no desync (filmed: build\tas_megacompound_party.mp4). The stadium MegaPark has no Party Play event in the game data |
| a restart (reload) to tick 0 | 2.7 to 2.9 s |
| speed 25 %: ticks a frame; F11 | 0.25 x the clock; one tick a press |

## Not done / not checked

- Online games and career challenges (`ChallengeBridge::advance` runs per frame with `frame_seconds`; research note from the Party Play
  survey: move it into the tick for a TAS run, pin its seed per run).
- Party Play with several players (ghost skeletons: their poses advance per frame; checked only solo). The end-of-event screens are
  left to the player (the take ends there).
- Another PC (the same caveat as demos: CPU-dependent maths).
- The in-game look with a real mouse and keyboard (all checks were scripted, hidden).

## 2026-12-13: right-click menu, markers, saved inputs, Re-run, controller cam, Ctrl+Shift+X, Party Play's lost bar (branch `tas-more`)

User, 2026-12-13: "a bug is when a user is in party play the user just kinda loses the ui", "all a user to save section of inputs as
alot skate 3 is kinda the same shi", "allow a user to right click to pull up a context menu that has all the stuff you can do in
keybinds, including displaying the keybinds next to the thing in the menu", "let users drop like named markers in the timeline", "make
rerun, rerun everything not up to where the scrubber up too", "allow the user to toggle on a controller cam", "add a keybind thats
control shift x where it cuts and shifts the timeline back". docs/TAS.md has the player's side.

- **One command table** (`TasScreen::Cmd`, `run`, `enabled`): every key, toolbar button and right-click menu item runs the same code,
  and the menu (`draw_context_menu`) lists each with its key. Items that need a selection / marker / clipboard are greyed out.
- **Markers are the core's** (ABI 2: `marker_set`, `marker_get`): saved in the `.s3tas` as `marker <tick> <name>` lines (a 1.0 core
  skips unknown lines, so old cores still read new files), part of each undo step (the Undo entry carries them), and moved by INSERT /
  DELETE of the active take (a marker inside deleted ticks goes to the cut's start; two on one tick: the first stays).
- **Saved inputs are the screen's** (`input_clip.hpp`, `<tas-runs>\inputs\<name>.s3tasclip`, text): just pad rows and the lanes they
  hold; putting them in is an ordinary INSERT / PASTE edit through the core. Rows keep only the selected lanes (the others neutral).
- **Re-run** = `S3TAS_ACT_RERUN` with the take's length: always a restart, to the end, then the screen shows the old playhead from its
  picture (`Pending::kShowTick`, carried across the restart like Record's pending).
- **Ctrl+Shift+X** = copy every lane of the selected ticks + DELETE (later ticks move back); **Ctrl+Shift+V** = INSERT of the clipboard
  (its lanes only) as new ticks.
- **Controller cam** = the Replay Editor's (`PauseMenuHost::controller_skin`, the same setting): in a TAS run the controller cam block
  feeds the row of the last tick before the picture on screen (the viewed tick's, else `demo_tick - 1`); `host_overlay_only` (an earlier
  tick's picture) clears the HUD, so the cam is drawn again after that clear.
- **Party Play's lost bar:** `screen_runs` needed `!menu_up` unless the editor was already open, so any front-end screen over a TAS run
  (an event's end screens, a pause menu) hid the bar and swallowed F7; and while a menu held the game (`held`) the core's `frame` was
  never called, so even a restart could not happen. Now a TAS run's screen runs over menus, the core's frame runs while held (restart
  works; a seek runs its ticks under the menu; plain play does not).
