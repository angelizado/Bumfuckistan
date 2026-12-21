# Demo files: does replaying inputs reproduce a run? (measured 2026-11-24)

The user wants demo files like the Source games': a recording that plays back exactly and can be re-run to check a clip for
cheating. This note is the test of the first question: given the same inputs, does the port's simulation do the same thing
again? The demo system built on the answer is described under "What was built"; docs/DEMOS.md is the players' page.

## Recommendation the test was for

One file holding both: the pad per game tick is the proof, a state track is the playback.

- Header: build number, map and its hash, physics mode, every setting that changes physics, skater stats, start position.
- Inputs, one row per tick: the authoritative part.
- States per tick (skater, board, moved objects) and a checksum.
- Playback re-runs the inputs and compares its checksum with the recorded one every tick: equal = verified; not equal = the
  clip still plays from the states but is marked unverified, with the first tick that differs.
- A re-run catches edited physics, speed, position, stats, scores, a tampered file, the wrong map or build. It does not catch
  tool-assisted input (slow motion, frame advance, macros): those inputs are legal.

## How it was measured

- `--state-hash` (tools/deck_viewer/main.cpp, new): one `HASH tick N <fnv64>` line per game tick over the raw words of every
  board body and every skater part. Two runs that differ in any bit of that state differ on that line.
- Inputs: `--script-input` scripts (script_input.hpp). research/demo/clip_long.txt (40 s from the University spawn: pushes,
  turns, ollies, five flip tricks, a manual, braking, off the board and walking, back on) visits PhysicsGround,
  GroundAnimation, PhysicsAir, KnownAir, both grinds it runs into (50-50, 5-0), WipeoutGround, BipedGround; 38 state
  changes. research/demo/clip_ride.txt is the same without the off-board part. research/skate3_phys/grind_182128_32156.txt
  is a real recording of the user's pad (analog sticks, 645 ticks).
- Three pacings: the script's ticks before the frame loop (default), one tick per rendered frame (`--script-live`), ticks
  on the real clock with frames in between as they come (`--script-realtime`, how the game runs when played).
- Hidden, muted, default skater, Easy, this PC only, one build.

## Results

| Test | Runs | Result |
| --- | --- | --- |
| clip_long, ticks before the frame loop | 3 | identical, all 2525 ticks |
| clip_long, one tick per frame | 2 | identical, all 2400; identical to the run above |
| clip_long, real clock | 2 | run 1 identical to the runs above; run 2 differs from tick 1261, in BipedGround |
| clip_ride (on the board only), real clock | 3 | identical, all 2521 |
| the real pad recording, real clock | 3 | identical, all 766 |
| clip_ride with pedestrians and traffic on, real clock | 2 | differ from tick 2131 |

So the skater and board simulation is exactly repeatable: same inputs, same bits, whatever the frame pacing. Two things
outside it are not:

1. **Off the board the left stick is camera-relative**, and the camera moves per rendered frame.
   `graph->set_camera_basis(camera_rig->basis())` (main.cpp, "the completed presentation frame for PlayerUI's off-board stick
   remap 82898D20") hands the control code a value that depends on frame timing. At tick 1261 the two runs' deck velocities
   differ in the third digit; by the end the skater is 70 m away. A bail has the same remap (State+83).
   Fix for a demo: the camera basis the tick read is part of that tick's input row.
2. **The living world is not repeatable between runs.** In one run the ambient skater pat_duffy rode into the player at
   tick 2131 (`LIVING_WORLD AI skater bump ... the player bails`); in the other he was not there. Until that tick the runs
   with and without the living world are identical, so it only matters when something of it touches the player.
   Fix for a demo: either make it tick-driven with a recorded seed, or record its actors' transforms and replay them as
   given (then a clip's verification covers the player, not whether the pedestrian was really there).

## Not tested

- **Another PC.** One CPU here. Maths library routines can pick different code by CPU and differ in the last bit; this is
  the main risk for checking someone else's clip and needs a second machine.
- Another build: any physics change breaks old input replays (the state track is what keeps them watchable).
- Props knocked around, vehicles hitting the player, online players, custom maps, the park editor, challenges and scoring,
  runs of several minutes, Normal / Hardcore, a saved skater with other stats.
- The checksum covers the board's bodies and the skater's parts only (not props, not the living world, not animation state).

## What was built (2026-11-24)

User: "Yes, build it", then: "with the rendering i want to able to say like `skate 3.exe -demo-play --render 2160x1440 -fps 240
-o "some/output/folder/video.mp4" clip.s3demo` and it render it at those settings, so even people with shit pcs it just renders
the frame rate ... the render will just "run the game" slower so they can hit that fps and reder target for the clip".

For players: docs/DEMOS.md. HOST feature; nothing here is from TU3.

### The file (replay/demo demo_file.hpp, until 2026-11-24 tools/deck_viewer; ctest demo_file_tests)

Text. Header: the build, the map, the play mode, living world on / off, the start spot and heading as the text `--spawn` /
`--spawn-yaw` took, `set <key> <value>` lines (the set-up the recording applied: see below), the skater's profile text (his
look). One `t` row per tick: the pad the tick read (buttons, triggers,
sticks, the subtype-7 bit), push / steer / brake, the camera basis in effect before the tick (nine hex floats, `-` none, `=`
unchanged) and an FNV-1a 64 checksum of every board body and skater part after it. `e <tick> teleport ...` rows for teleports
asked for from outside a tick. `end <ticks>`. About 8 KB a second. Only the inputs: no state track yet (see "Not done").

### Recording and the clean start

- `lab` is built once; `lab.reset()` restarts `lab.ticks()` at 0. `drop()` / `drop_at(deck)` place the skater; later resets go
  through the retail teleport route (`respawn->reply = Candidate{...}; teleport_reply_pending = true`, consumed in `fixed_tick`).
- **A teleport in the middle of a session is not a clean start.** research/demo/start_fresh.txt against start_midsession.txt
  (the same marker teleport, the same inputs after it): the checksums are equal on the first tick after the teleport and
  differ from the second. The deck is identical; the animation pose is not (`animation COM in deck frame` differs in the 5th
  digit): the animation graph's state survives a reset.
- **A reload of the map inside the process is not a clean start either.** F9 as an in-process `MapTravelRequest` reload
  recorded clips that did not verify (first difference at tick 199 with the reload at frame 400, at tick 949 with it at frame
  30). Cause: street props (world DMOs). (1) The pool upkeep and the census (`dropper_live::physics_tick`,
  `world_dmo_census`) ran once per rendered frame in live play and once per tick in the verify loop, so a prop joined or left
  the physics a tick apart between runs (census at tick 239 against 242; the cull at 950 was the 949 divergence), and the
  skater had hit a bin. (2) `dropper_live::drops[stem]` and the `dmo_physics` pool are process globals that survive the
  reload. (3) A fresh process restores moved props from SKATER.P (`world_spawner::restore`), so the start depended on the
  profile.
- So: **F9 starts a new process** at the skater's spot and heading (`--demo-restart-game|dev PID` as the first argument, then
  the viewer's own arguments, `--spawn`, `--spawn-yaw`, `--demo-record FILE`). The new process waits for the asking one to
  exit (its files, pad and log are free); in a `--hidden` run the asking process waits for the new one instead and passes
  its exit code on. F9 again closes the file (`<game>\demos\<map>-<stamp>.s3demo`; the dev viewer: `local/demos`).
- In a demo run (record or play), `dropper_live::demo_mode`: the props are the map's own layout (nothing restored from the
  profile, no prop records written), and their upkeep runs once after every tick. No living world at all (not the called
  pros or a mission's leader either): one bump from it ends the match, and it is not replayed yet. No startup sequence.
- Ticks of one frame share one pad; the session marker is evaluated once per frame from the raw pad, outside `tick_pads`.
  Teleports asked for from outside a tick are therefore events with their tick; playback injects them and ignores the live
  marker. The camera basis the off-board stick remap reads is set by `camera_tick` after each tick; the recorder stores the
  basis in effect before each tick and playback sets it before each tick.
- **The skater's record is an input too.** A demo recorded with a saved skater (`--saved-skater`, a copy of a real save)
  did not verify: from tick 130 on a PC with an empty profile, from tick 726 on a copy of the same save. Truck tightness,
  wheel hardness, stance, style, posture and the four gesture selections come from the Create-A-Skater record
  (`ApplyPlayerAttributes`), and the playback read them from the local profile; the 726 case was the record itself coming
  from another source in the playback process (no `--saved-skater` there, so not SKATER.P's slot), equal in every value
  the log prints (which field differed was not isolated; the gesture selections are the ones the log leaves out). Now `SkaterSetup` (main.cpp) is filled in one place, written into the header as `set` lines (`record`,
  `truck`, `wheel`, `custom`, `stance`, `style`, `animation_style`, `posture`, `gestures`, and the host settings that change
  physics: `v10_bounce_pop`, `speed_wobble_strength`, `speed_wobble_start`), and a playback applies the header's and nothing
  of its own profile or config.ini. F5 (the 1.0 bounce pop) does nothing during a demo run.
- **The off-board world copy came in by the clock.** With a copy of the user's real profile (goofy, his own set-up) the
  same script recorded twice gave two different demos (checksums equal to tick 1289, the pads equal throughout), and neither
  verified. The skater was running off the board through a row of newspaper boxes. Cause: the BoardWorld the off-board
  skater and a respawn read is a copy that is rebuilt on a worker ~250 ms after a prop moves or comes to rest and swapped
  in when ready ("DROPPER worlds synced": 13 times in that recording, 0 in the offline verify, 7 in a frame-loop
  playback). In a running demo the copy is now started right after the tick that asked for it and swapped in exactly 30
  ticks later (`demo_copy_delay`; the worker is waited for if it is not done): `demo_hold` ends a frame's ticks at those two
  points so the frame's own code does both. The grab registry's rebuild after a census change is held the same way.
  `--demo-verify` no longer has its own loop before the frame loop (nothing of the frame's code ran there): it is the
  ordinary playback with up to 600 ticks a frame.
- `SKATE3_DEMO_DUMP_TICK=N` prints every body's words after demo ticks N and N + 1 (`DEMO_DUMP` lines), in a recording
  and in a playback: two logs to compare when a demo stops matching. `--state-hash --pos-trace 1 --parts-trace
  --anim-trace` on both sides narrows it first (scratch `tick_diff.py`).

### Playing and verifying

`--demo-play FILE` (or the file's name alone): `demo_launch` sets the map, play mode, spawn and heading from the header,
`launch_player_skater` builds the header's skater into `local/cache/skaters/demo-<fnv16>.s3skater`; the rows feed the ticks
at game speed and the checksum is compared every tick ("DEMO VERIFIED" or "DEMO NOT VERIFIED ... from tick N").
`--demo-verify FILE` is the same playback with as many ticks a frame as there are: exit 0 or 2. A played demo freezes the profile (`ProfileSave::set_frozen`):
nothing of that process is written to the player's save.

Checked (hidden runs, this PC, the dev viewer; scratch `ce_demo_suite.ps1`; every verify in a new process, on an empty
profile unless said):

| Case | Result |
| --- | --- |
| clip_long recorded from a fresh start (walking, a bail, props hit), verified | all 2521 ticks |
| the same file with the left stick pushed over for half a second from tick 700 | "differs from tick 700", exit 2 |
| (one right-stick value changed in one tick: the state after it is the same, so the file still verifies) | |
| a session-marker place + use while recording | the teleport is an event; all 2721 ticks verify |
| recorded with a saved skater (a copy of a save) | all 2521 ticks |
| recorded with a copy of the user's playtest profile (goofy, trucks / wheels 0.3, slouch, gestures 18 7 12 10) | all 2521 ticks |
| the same script and profile recorded again, while a full build ran | the same demo, tick for tick |
| playing a demo on a copy of a real save | SKATER.P unchanged, no profile write |
| F9 at frame 400, new-process start | all 2522 ticks |
| rendered playback (1280x720 at 60, with and without the HUD) | verifies while it renders |

### Rendering (replay/demo video_writer.*, until 2026-11-24 tools/deck_viewer; DebugViewer::set_offline_render)

`--render WxH --fps N --output FILE` with `--demo-play` (+ `--quality`, `--bitrate`, `--encoder`, `--no-hud`). main()
(`demo_friendly_arguments`) takes the player's spelling: one dash or two, `-o`, the `.s3demo` anywhere on the line or alone
(a file dropped on the exe), and makes the file names absolute before the game changes to its working folder.

- The size is `RenderResolution::Mode::fixed`: every pass renders at W x H whatever the window and the monitor are.
- `set_offline_render(1 / fps, sink)`: the viewer's frame time is 1 / fps whatever the clock says (no frame cap, no
  hidden-run cap), `raw_frame_seconds` in the game loop the same, so the 60 Hz ticks, the pose interpolation between them,
  the HUD clock, auto exposure and every effect advance by video time. A slow PC takes longer; the video is the same.
- Each presented frame's internal image goes to the sink (the scene with the HUD; `--no-hud` without). The world's
  textures are waited for while cells are owed, instead of arriving over the next frames.
- The frame drawn at the top of a loop pass shows the pass before: `render_take` marks whether it belongs to the demo
  (not while the game is held); the pass after the rows end finishes the file and ends the run. No sound, no live pad.
- Frame read-back: the renderer's read-back buffer was host-visible memory without `HOST_CACHED` (write-combined on
  NVIDIA): copying a 2160x1440 frame out of it took ~40 ms, the whole render ran at 24 frames a second. With cached memory
  and one reused frame buffer: 173 frames a second (a 42 s demo at 2160x1440 and 240 frames a second in 59 s).
- Before that, at 1280x720: 64 frames a second, because the texture wait slept 1 ms (a 15.6 ms timer tick) every frame;
  it now only waits while cells are owed.

Encoders (Media Foundation's sink writer; NV12 made here, BT.709 limited range, tagged; a decoded frame matches the source
picture within 2 levels, top row first). On this PC (RTX, Windows 11):

| | takes | refuses (`MF_E_INVALIDMEDIATYPE`) |
| --- | --- | --- |
| H.264, NVIDIA MFT | 2560x1440 at 144, 1920x1080 at 240 | 2160x1440 at 240 |
| H.264, Windows' software encoder | 2560x1440 at 120, 3840x2160 at 60 | 1920x1080 at 240, 2160x1440 at 240 |
| H.265, NVIDIA MFT | 2160x1440 at 240, 3840x2160 at 240, 5120x2880 at 120 | |
| H.265 in software | not in Windows 11 here (no mfh265enc.dll) | |
| ffmpeg (libx264) | everything tried | |

So "auto" is H.264 on the graphics card, H.264 in software, H.265, then an ffmpeg.exe if the player has one.

How good the video is, measured: the same 42 s demo rendered through libx264 at a very high rate (600 Mbit/s at
2160x1440 and 240, 300 Mbit/s at 1920x1080 and 60: near-lossless, so the figures are a little low) as the reference, then
`ffmpeg -lavfi psnr / ssim` of each encode against it (luma; 8 s of fast riding for the first table, the whole clip for
the second).

| 2160x1440 at 240, H.265 on the graphics card | file | rate | PSNR | SSIM |
| --- | --- | --- | --- | --- |
| a fixed 56 Mbit/s (the first default: 0.12 bits a pixel, half weight above 60 frames a second) | 281 MB | 56 Mbit/s | 32.9 dB | 0.887 |
| quality 60 (the default) | 1000 MB | 199 Mbit/s | 38.0 dB | 0.954 |
| quality 75 | 1692 MB | 337 Mbit/s | 40.4 dB | 0.973 |
| quality 90 | 2762 MB | 551 Mbit/s | 42.6 dB | |

| 1920x1080 at 60, H.264 | file | rate | PSNR | SSIM |
| --- | --- | --- | --- | --- |
| graphics card, quality 60 | 230 MB | 46 Mbit/s | 35.9 dB | 0.941 |
| Windows' software encoder, quality 60 | 304 MB | 61 Mbit/s | 35.6 dB | 0.936 |
| graphics card, quality 75 | 376 MB | 75 Mbit/s | 37.9 dB | 0.967 |
| Windows' software encoder, quality 75 | 480 MB | 96 Mbit/s | 37.7 dB | 0.964 |

The game's picture is hard on an encoder (ground texture with grain all over the frame, moving fast): a rate that suits
film leaves it soft, which is why the default is a quality (`CODECAPI_AVEncCommonRateControlMode` Quality +
`CODECAPI_AVEncCommonQuality`, handed to the sink writer as encoding parameters; the three Windows encoders here take it
and give about the same picture for the same number) and `--bitrate` is the choice for a small file. An encoder that
refuses the quality settings is opened again with a rate of 0.15 bits a pixel. Quality 60 was chosen by eye too: beside
the reference at full size the ground is a little smoother, nothing else differs.

Speed on this PC: 2160x1440 at about 170 frames a second, 1920x1080 at about 165 (so something other than the picture's
size sets the pace now; not profiled further).

### Not done

- (Sound in a video: done in version 2, below.)
- A state track (the skater's and the props' transforms per tick), so that a demo of another build, or one that no longer
  verifies, can still be watched; and the living world, online players, challenges and their scoring in a demo.
- Props the player dropped or moved before recording are not carried into a demo.
- A page for demos in the launcher.
- Not tested: another PC (a different CPU), runs of several minutes, Normal / Hardcore, custom maps, the park editor.

## Version 2 (2026-11-24, the demo files v2 work session)

What the user asked for next (relayed by the Community Edition main session): sound in rendered videos; every clip
verifiable and recorded instantly mid-session (no restart: "cheat checks need to happen on tricklining too"); F9 start /
stop, F10 saves the last 2 minutes (a replay buffer that always runs), a red dot and a timer through the game's own HUD
movies; the Replay Editor as the demo player (trim, render in the same process behind a black screen, cancel); the
replay editor's code in a folder of its own. Order: sound, verifiable clips, keys and marker, code layout, demo player.

### Sound in a rendered video (done)

- `AudioOut` (viewer/src/audio_device.hpp) has PACED mixing: `begin_paced` / `advance(n)` / `end_paced`. Every sound
  producer (the RWAC engine's output worker, the music stream, the old per-class streams: 17 in a University run) keeps
  its WinMM-style queue full from its own thread; while paced, nothing is mixed by the clock: `advance(n)` mixes exactly n
  frames, then waits until every producer has written again the buffers that finished (`timeBeginPeriod(1)` while paced:
  they poll with `Sleep(1)`). A producer renders a queue's length ahead (RWAC: 8 x 256 = 2048 frames), so each stream is
  placed that much earlier in the video's track (`Stream::capacity48`): the sound of a frame's state lands on that frame
  within one of its buffers. The track is folded to stereo with RWAC's 6-to-2 map and handed back; `end_paced(&pcm)` mixes
  the queues' tail with the game held at its last frame so the track is exactly as long as the picture.
- A render (`--demo-play` with `--render` / `--fps` / `--output`) chooses the virtual output by itself
  (`hidden_runs_discard_audio`): nothing reaches the speakers; `--no-sound` / `-no-sound` renders the picture alone. A hidden
  test run is muted unless it names an output: tests pass `--audio-out null`.
- The video (replay/demo video_writer.*): `Settings::sound`, `Writer::sound(lr, frames)`; Windows' AAC encoder at
  192 kbit/s into the .mp4 (an encoder that refuses it: the picture alone, `sound_note()` says why); with ffmpeg the picture
  goes to `<name>.part-video.mp4` and the sound to `<name>.part-sound.wav`, joined (`-c:v copy -c:a aac`) when the file is
  finished. ctest `video_writer_tests` writes a 440 Hz tone (left only, then both) with every encoder here and reads it back.
- WHEN the frame's sound is mixed matters: what a tick queues (splices, AEMS events) starts at the audio engine's frame
  update (`menu->frame` -> `engine.frame()` -> `SpliceManager::Update`), which runs later in the pass than the picture's
  capture. Mixed in the capture callback, every sound was a frame late: measured with `av_sync.py` (scratch: the strongest
  sound onset near each landing's `STATE tick N: ... -> 100 PhysicsGround`) +21 ms at 60 frames a second, +7 at 240 (one
  frame, 16.7 / 4.2 ms, plus ~3 ms of the engine's 256-sample block). The frame's samples are now owed in the callback and
  mixed after the audio update, before the ticks (`render_sound_take`). `SKATE3_DEMO_FRAME_TRACE=1` prints which tick each
  video frame shows (`DEMO_FRAME video K shows ticks T alpha A`). Measured after the fix, against the picture from that
  trace (tick N's result is first drawn at (N + 1) / 60 s: the presentation interpolates toward the newest tick), the
  landings' sound onsets: median -4 ms at 60 frames a second AND at 240 (the four clear landings -16, -16, -4, -1 ms at
  both rates): in step within a tick, whatever the video's rate. (Why 60 frames a second draws tick N's result a tick
  later: `lab.timestep()` is the float 1/60 = 0.016666668, a hair longer than the video frame 1/60 in double, so the first
  frame runs no tick and every frame after runs one, with alpha just under 1.)
- AAC delay: none in the files Windows writes (a sound put at sample 48000 decodes at 48000 in Windows' and ffmpeg's
  decoders). ffmpeg's own AAC carries 1024 priming samples behind an edit list: ffmpeg / VLC honour it, Windows' source
  reader plays them (the test allows that one case).
- The render's speed with sound: 1280x720 at 60 frames a second ~116 frames a second (was ~165 without sound), at 240
  ~220: the producers' refills between frames.
- Measured (the user's real skater from a copy of his playtest profile, clip_long, 42 s): 42.05 s of sound for 42.05 s
  of picture, no underruns, no stalled refills, the demo still verifies bit for bit while it renders.

### Verifiable clips without a restart: the census (2026-11-24)

The brief: a demo starts from a SNAPSHOT of the whole game state taken in-process, then the inputs and the checksum;
playback restores it and re-runs. Four read-only surveys of what one tick reads and writes (Sonnet; reports kept in the
shared notes folder `local_21432801-...\demo-v2-census\`):

- The tick (`fixed_tick` 9794-11471, `graph_tick`, `game_owner_tick` 7816-9252 and 68 lambdas they call) reads or writes
  about 370 locals of `run_viewer` and about 35 long-lived objects, plus process globals (`dropper_live::*`,
  `dmo_physics::*`, `world_dmos::*`, `park_session::*`, `world_spawner_host::*`), about 35 function-local statics, and the
  collision world's dynamic triangles (props write into `CollisionWorld`).
- Copy as it stands: `lab` (DeckLab: value data, one pointer to the prop pool), `foot_ik`, `known_air`, the props and most
  loose locals copy as they are. NOT copyable: `graph` (GraphSkater: copy deleted, ~110 fields behind a pimpl with a
  `unique_ptr<SkaterAnimation>`, which holds references), `offboard` (60 nested owners, `unique_ptr<BoardWorld>`, a grind
  lambda), `grind` (its evaluator points back into itself; the trajectory runtime holds a lambda on it), `camera_rig`
  (move-only), `lw_system` (a `unique_ptr<GraphDriver>` per AI skater, futures, mt19937), and every Lua state (missions,
  challenges, Party Play, the career story: one `lua_State` per objective; stock Lua 5.1 cannot save one).
- Lambdas stored in long-lived objects capture `run_viewer` locals by reference (`graph->shove_query`, the grind board
  hooks, `services.*`, `pushing_state_update`, `mission_host->set_native_host`, ...): a restore has to assign into the same
  objects and re-bind those.
- Outside the tick, state is batched per rendered FRAME, not per tick: the living world (and the shapes it pushes into the
  lab), `marker_step`, the prop pool's upkeep and its lone clock steps (`physics_clock`), the world copy swapped in when a
  worker is ready, `challenge_bridge->advance`. Demo runs pin props and the world copy (`demo_props_after`, `demo_hold`,
  the 30-tick copy delay) but switch the living world off. Pads are read once per frame and shared by its ticks.
- Randomness: the sim's RNGs are constant-seeded (grind's 8-word generator, `MotionRandom` in the graph, the living
  world's `mt19937{0x5EED5}`, challenge / Party seeds); load-time seeds from the clock or `random_device` (the AI skater
  cast shuffle at main.cpp:3426, the teammate preset, speech, music). No FP-environment changes; the sim is `/fp:strict`.

So a whole-state snapshot written INTO A FILE (needed for another process or PC to verify) means a hand-written serializer
for every one of those objects (no reflection here), deep copies with pointer re-binding for the non-copyable ones, and
it can never cover a running mission / challenge / Party Play (Lua state). Estimate: an in-memory snapshot of the skater,
board and props is days; the serialized whole game is weeks, with Lua out of reach.

The other design (asked of the main session, 2026-11-24): every session is recorded from its CLEAN START (the map's
load), always, in memory (the replay buffer); a clip is that history up to its end plus the range it shows; verifying
and playing re-run from the start (fast-forward without drawing to the clip's first tick). No serializer at all, Lua and
the living world simply re-run; it needs what the snapshot needs anyway (every live system deterministic by ticks) plus
a clean in-process map load (the process globals above reset, the profile's saved props in the header) and the menu
events that change the game recorded. Its cost: a clip from late in a long session takes the re-run of that session.

### The decision and the history (2026-11-24 evening)

The user ("Yes, switch"): inputs are always recorded from the map's load; a clip = that history + its range; verify = re-run
from the load; the clip carries a presentation track of its range for instant watching; no in-process snapshots. Every map
load starts a new history. The history should be compact (the main session measured a v1 demo at ~132 B a tick as text,
~28 MB an hour).

Built (main.cpp, demo_file.hpp / .cpp):
- The HISTORY: from the run's first tick (`history_begin`), every tick's row is kept in memory (`history_rows`, the events in
  `history_events`); its header is how the run started (map, mode, spawn, skater and set-up, the pinned settings, the
  population's sliders and cheats `set lw_settings p,t,ai,zombie,mini,hover`, and the props the run starts with as `world`
  lines: the catalogue props in the live list and the street props' records). A run that cannot be described keeps none
  (a scene, Party Play, a played demo). The camera basis is kept only for a tick that read it (`GraphSkater::
  take_camera_basis_read`: the off-board / bail remap).
- Taints (`history_watch`): the first tick a re-run cannot repeat (an online game, a challenge, F5, the population's sliders
  or a cheat changed, the object dropper or the park editor open, called pros riding along). A clip that reaches it is
  saved with `unverifiable <reason>`; a playback says "NOT VERIFIABLE".
- F9 starts a clip at once (`clip_from`; the marker shows its time), F9 again saves `demos\<map>-<stamp>.s3demo`;
  F10 saves the last two minutes, `...-buffer.s3demo`; a clip still open when the run ends (a map travel, the game
  closing) is saved then. `--demo-record FILE` = the whole run as the clip; test hooks `--demo-start-at FRAME`,
  `--demo-buffer-at FRAME`. No restart any more.
- F10 IN A CHALLENGE (2026-11-30, user: "if you're in a challenge either online or party play and you click f10 after its your round
  make it save the full last run instead of saving the flashback length"): `replay::demo::ChallengeRun` (challenge_run.hpp, test
  `challenge_run_tests`) keeps the stretches of ticks a challenge gave this player: Party Play = the player shown (`party->shown()`,
  a run a turn), online = this game's player's turn (`online_host->view_player()==local()`; a round every player skates at once is
  one run). F10 saves `[run start, run end)` (to now while it goes on) as `...-run.s3demo`, "Saved your last run <length>"; runs
  under 2 s are not runs, a run under 10 s old does not replace an earlier last run (Party Play hands the turn over the moment a
  round ends), the last run is kept while the challenge goes on and 20 s after it. The recorder's capacity grows to hold the run's
  frames (to the five-minute cap, steps of ten seconds). Party Play keeps a history now (it had none: `history_allowed` no longer
  needs an empty `party_play_arg`); every Party Play clip is tainted "Party Play" (unverifiable: a re-run cannot play a party),
  and plays in the Replay Editor from its recorded frames like an online or challenge clip. F9 works there too. Log lines:
  "DEMO challenge run: tick T actor A -> B" at each hand-over, "DEMO F10: the last run of a challenge, ticks A to B".
- Format v2 (header comment in demo_file.hpp): the text header, then the ticks in binary (a flags byte, only what
  changed, the basis only when read, the checksum every tick inside the clip and every 60th outside), packed with LZMS
  through Windows' Compression API (Cabinet.dll: nothing new to ship). Written to `.part` and renamed. v1 files still play.
- Playback of a clip: the ticks before the clip run unseen at up to 600 a frame, then the clip at game speed; a render
  takes only the clip's frames; a playback starts with the header's props and population settings, not its own save's.
- Measured (hidden, a copy of the user's profile, living world on, clip_long): the whole 42 s run as a clip: 36.6 KB
  (every tick's checksum kept), verified on an empty profile; F9 at 10 s + run end: ticks 609..2521, verified (re-run from
  the load, 1922 checksums compared); F10 at 33 s: 0..2028, verified; the F9 clip rendered: exactly its 31.9 s of picture
  and sound.
- Size and verify time, a 10-minute session (`make_long_script.py`: clip_long's moves repeated with varied sticks and
  tricks, 36000 ticks, real time, hidden, living world on, the user's profile copy; F10 at 9 min 34 s):
  | | |
  | --- | --- |
  | F10's clip (the last 2 min of a 9.5 min run) | 851 KB, saved in 216 ms |
  | the whole 10 min run, every tick's checksum | 1.17 MB, saved in 264 ms |
  | the history outside a clip | ~83 KB a minute = ~5 MB an hour (scripted sticks: a real pad moves more) |
  | checksums | 8 bytes a kept tick: the 2-minute clip's 7200 = 58 KB, packing does nothing for them |
  | verify of F10's clip (re-run of all 9.5 min) | 82 s wall, 8 s of it loading: ~465 ticks a second, 7.8x real time |
  So a clip made an hour into a session takes about 7.7 minutes to verify on this PC, and its file is ~5 MB. What the
  re-run spends its time on: the simulation (~2 ms a tick) and each off-board world copy (1.1 M triangles, rebuilt and
  waited for whenever a prop moved: 2 in this run, 10 in clip_long); not the log.
- A map travel's run (the Challenge Map to another district: `MapTravelRequest` -> the next run's `--mission-inspect
  fe:<location>`, which drops the skater at the destination and teleports him there before the first tick): the history's
  header keeps `set start_inspect <location>` and a playback passes it again, so the same arrival code runs. Measured:
  University -> DownTown's Core Plaza in one process, F10 there, verified in a fresh process (2023 ticks). Before, with
  only the teleport as a tick-0 event, it differed from tick 0 (the first drop was at the map's spawn). Walk-in teleports
  keep `start_world` / `start_ground` / `start_teleport`; any other teleport pending at the first tick is the history's
  event at tick 0. Every load also starts with an empty prop pool and fresh pool keys now (an in-process reload kept the
  run before's moving bodies).
- The start spot (2026-12-03): f523bdcf added two start rules that read things a playback does not have: the last position
  (a plain start of University / DownTown / Industrial at the profile's `last-position.txt`) and the University start (the
  TU3-measured plaza spot, 15 m from the map's spawn, for starts without a script). The header kept only the command
  line's `--spawn` / `--spawn-yaw`, so neither was in it ("spawn the map's"). A scripted recording at University (the rule
  skips scripts) started at the map's spawn and its playback (no script) at the University start: "DEMO differs from tick
  0" (every body 15 m apart in the `SKATE3_DEMO_DUMP_TICK=0` dumps). A live recording from a last position failed the same
  way: every F9 clip of a player who had skated that district before. Now the history's header keeps the spot and heading
  the rules chose, `set start_spot x,y,z,yaw` (float bits; yaw `-` = none, the map's +Z drop), and a playback starts there
  (main.cpp, after the University start). The University start is never applied to a playback, so a demo without
  `start_spot` (recorded before f523bdcf) starts at the map's spawn as it did. Not covered: demos recorded with f523bdcf
  builds before this fix that took the University start or a last position (that day's local builds, playtest 132252).
  A TAS run started in free skate drops `start_spot` (its `spawn` / `yaw` are the skater's spot).
  Checked (hidden, capped, the dev viewer; each verify in a new process on an empty profile; scratch `dv.ps1`):

  | Recording | Before (main 4fb1112d) | Now |
  | --- | --- | --- |
  | scripted kickflip pad, `--script-realtime` (map's spawn, no heading) | differs from tick 0 | all 452 ticks |
  | the same pad's demo recorded by main (no `start_spot`) | differs from tick 0 | all 451 ticks (the map's spawn) |
  | plain start, empty profile (the University start) | all 53 ticks | all 1227 ticks |
  | plain start, profile with a University last position | differs from tick 0 | all 1236 ticks |
  | clip_long, `--script-realtime` (off the board, a bail, props) | - | all 2522 ticks |
- NOT done yet: the presentation track (the clip's range as the Replay Editor plays it, for watching at once): it is the
  Replay Editor's input and goes with step 4. A render re-runs the history instead (exact picture and the game's sound at
  any size and rate; the part before the clip costs the re-run time).

### The live game runs its world by ticks (common to both designs, 2026-11-24)

Whichever way a clip is verified, everything a tick reads that is not recorded must repeat from the inputs:

- `ticked_world` (main.cpp, on unless `SKATE3_FRAME_WORLD=1`): the props' upkeep and census after every tick
  (`demo_props_after`), the off-board / respawn world copy swapped in 30 ticks after the tick that asked (the worker waited
  for when late), the frame's ticks held at those points (`demo_hold`), in EVERY game, not only in a demo run.
  `world_tick` counts the ticks for the copy's due tick. The `--record` PNG path (one tick a frame) keeps the per-frame
  upkeep (`world_untracked_ticks`).
- The living world's simulation is one lambda, `lw_sim(dt)` (the census, spawns, the pedestrians', vehicles' and AI skaters'
  steps, the skater's contacts, the shapes handed to the next tick's solve), run after every tick; the frame keeps the
  presentation (poses, voices, arrows, the taze effect). HOST: the AI skaters' spawn rings are measured from the skater
  (`lw::System::set_ai_origin_player`), not from the drawn camera, which depends on the frame rate and the PC's camera
  options. The living world stays on in demo runs; the header pins it (`living_world 1`) and the ambient cast drawn at
  start-up (`set lw_cast a,b,c`: the playback draws it again with `--lw-ai-cast`). Called pros and a mission's leader stay
  out of a demo for now.
- Found on the way: `world_dmos = off` in a config.ini (the user's test folder has it) removes the street props, which a
  demo did not pin: a demo recorded with props played back without them (not verified from tick 642). The header now has
  `set world_dmos 0|1` and a playback starts with `--world-dmos` / `--no-world-dmos` after the config.
- Measured (hidden, a copy of the user's real profile, clip_long 42 s, University spawn):
  - the world by ticks, no living world: recorded, verified in a new process, all 2522 ticks.
  - living world ON (15 pedestrians, 3 ambient AI skaters, a pedestrian knocked down by contact): two live recordings of
    the same script are identical, all 2521 rows; the verify on the same profile copy: all 2521 ticks, and the
    population's own state (`SKATE3_LW_HASH=1`: `LW_HASH tick N <pedestrians> <vehicles> <AI skaters> <the rest>`) equal on
    every tick. Before this change the same test parted at tick 2131 (research above).
  - the same demo verified on an EMPTY profile: not verified from tick 230, the population different from its first
    update. The career's sign-up characters stand in the world by the profile's progress (SKATER.P), and the empty
    profile had other ones (`SIGNUP_CHARACTER` lines). So the career progress at the clip's start is an input too.
    The header now pins it as far as the world sees it: `set lw_signups a,b` (the challenges whose sign-up character is out,
    `-` none; `lw::System::signup_challenges`, `MissionHost::challenge_signup_shown`), and a playback's living world takes
    that set instead of its own save's (`demo_signups`). The same demo (recorded on the user's profile copy: one sign-up out,
    ftl_univ_03) verifies on an EMPTY profile: all 2521 ticks.
- The re-run cost of the world copy: in clip_long 10 copies of 1.1 M triangles (`DROPPER worlds synced`), a good share of
  a verify's time.

### Pieces of the in-game render (step 4) that do not depend on the clip design

- A cancelled render leaves nothing: `video::Writer::abandon()` stops the encoder without finishing and deletes the video,
  ffmpeg's two parts and its log (ctest `video_writer_tests`, every encoder).
- The game's sound off the speakers and into the video in the middle of a running game: on the real device every WinMM
  stream is now a wrapper round its own stream (`AudioOut::open` in device mode; `DeviceApi` holds the WinMM calls), so
  `begin_paced` takes the streams off the device (`waveOutReset` hands each producer its buffers back; what it writes
  next goes into the paced mix) and `end_paced` puts them back. ctest `audio_out_tests` runs that against a stand-in for
  WinMM (silent: nothing is played): a producer thread's ramp reaches the device; once paced, one reset and no more device
  writes; the paced track is the ramp with no frame lost or repeated, exactly as long as asked; then back on the device.
  NOT checked by ear: the test runs never play sound, so the wrapped device path in a real game is for the user to hear.
- The export settings: a "Render Video" screen on the game's own Game Settings movie (`replay/demo` `render_settings.hpp`:
  Resolution 1280x720 / 1920x1080 / 2560x1440 / 3840x2160, Frame Rate 30 / 60 / 120 / 144 / 240, Quality slider 10..100,
  HUD, Sound, File Name, a label saying where videos go, Render). Two new kinds of settings row (`HostSettingRow`):
  `activate` (an `option` that acts on A) and `typed` (a `selector` whose A opens the text entry popup over the list, the
  one text-entry framework; `OptionsScreen::text_popup`, `PauseMenuHost::settings_entry_`). A typed name keeps letters,
  digits, space and - _ . ( ) [ ], loses a ".mp4"; `video_path` never overwrites (" (2)"). ctest
  `demo_render_settings_tests`; driven in a hidden run (`SKATE3_TEST_RENDER_SETTINGS=1` lists it under Game Settings:
  open, change the resolution, type a name through the popup, Render -> `DEMO render asked: ...`). Its real home is the
  Replay Editor's menu (step 4, not wired yet).

### The recording marker (step 3)

While a demo records: a red dot and the recording's time (its recorded ticks / 60) in the top right corner, through the
retail `hud2/hudtimer` movie (the challenge timer: two more instances of it, `PauseMenuHost::set_recording_marker`). The
HUD font (Futura Glow) has no circle character (`SKATE3_REC_MARKER_DIAG=1` lists the non-ASCII codes it maps: no U+25CF,
no U+2022); Futura's full stop is a circle, so the dot is a red "." drawn at 300 % (the movie's red, `[1] == 0` of
`Timer_GetData`), with the font's glow. `HudTimerScreen::set_text` / `place` / `set_blank` (HOST): any text, red or white;
the clip moved and scaled by its root (the movie authors it at the bottom centre, 640, 632); a blink without the
intro / outro. The dot goes off for half a second every four. Shown over menus too (the recording goes on); never in a
rendered video. `SKATE3_REC_MARKER_XY=dot_x,dot_y,time_x,time_y,dot_scale` moves it for tests.

### The Replay Editor as the demo player (step 4, 2026-11-24)

- A played demo (not `-demo-verify`, not a render) keeps the clip's presentation: the Replay Editor's recorder is cleared at
  the clip's first tick and keeps the whole clip (`Recorder::set_capacity`, TU3 keeps 5400 frames); at the demo's end the
  editor opens on it (`PauseMenuHost::open_replay_editor`, as Back opens it). Its menu gains **Render Video** while it shows a
  played demo (`EditorModel::render_video`; stock editor: Render Video / Exit, Skate.Create: first in its menu).
- Render Video opens the export settings over the editor (Game Settings' host screen `core:demo/render`, opened straight on
  it: `OptionsScreen::open_on`; B closes it back to the editor; the editor gets no pad meanwhile).
- Render: the run ends and the main loop runs the demo again IN THIS PROCESS with `--render WxH --fps N --quality Q --output
  <videos>\<name>.mp4 --render-in-game --render-trim FROM,TO [--no-hud] [--no-sound]` (the CLI render, unchanged), then
  plays the demo again (the editor at its end, the result as a notice). The trim = the editor's heads mapped onto the clip's
  ticks; the editor's take is kept for the render run (`g_render_take`): each frame whose camera clip is not the game
  camera is drawn from the take's camera at that point (`evaluate_camera` with the live hips and game camera as the avatars,
  `editor_camera` with the shake takes). Not honoured yet: the take's TIME_SCALE (slow motion) and colour channels.
- The screen meanwhile (`replay/demo/render_cover.hpp`): the game's window is hidden and a black window of the same size stands
  in its place with "Rendering video", a bar, frames and time left; Esc there or B / Back on the pad cancels
  (`Writer::abandon`: no file). The world's sound is gated until the video's paced mix takes the sound (so the part before
  the clip, run unseen, is not heard). Not shown in hidden runs.
- Measured (hidden, the F9 clip of a living-world run, 20 s from 13 s in; `SKATE3_TEST_DEMO_RENDER=640x360,30,0.25,0.75`):
  the demo verifies, the editor opens on 596 frames (20.3 s), the settings open over it, the render takes ticks 1114..1723 ->
  305 frames = 10.2 s of video (the middle half exactly), the demo plays again and verifies, the editor opens again. With
  sound (`--audio-out null`, no `--mute-audio`): 10.1667 s of AAC for 10.1667 s of picture. Cancelled after 100 frames
  (`SKATE3_TEST_RENDER_CANCEL_AT=100`): "nothing was kept", no file, the editor opens again. Through an editor camera
  (`SKATE3_TEST_DEMO_RENDER_TRIPOD=1`: the take on a tripod 4 m from the clip's middle, looking at the hips) at 1280x720: the
  skater at the picture's centre 1 s and 8 s in, the view turning to follow him from one spot. The black cover and the pad /
  Esc cancel are not drawn in hidden runs: not seen yet (the user's to try).
- The presentation track (the clip's frames in the file, so the editor opens at once): NOT built. The editor gets the
  clip by playing it (its own length; the part before it unseen). What a track would hold per tick: the skater's joint
  palette (~130 joints: 20 bytes each packed as the living-world actors are = 2.6 KB), the board's bodies, the camera, the
  living world's actors (packed already: ~23 MB for 999 recorded frames of a busy street in the Replay Editor's trace =
  ~23 KB a frame) and its extra records (opaque, would need their own serializer). Estimate for 2 minutes (7200 ticks): ~19 MB
  without the street, ~180 MB with a busy street, before LZMS. That is why a re-run (inputs only, ~5 MB an hour) stays the
  file's content and the editor plays the clip to get its frames.

### Load Demo in the Replay Editor (2026-11-24, the user: "a thing in the menu to load a demo file and it have a list of demos")

- The editor menu's rows of the port's own come first: Render Video (a played demo), Load Demo (always). Stock editor: those +
  Exit, on B / X as TU3 opens the menu; Skate.Create: before Replay Mode / Reset (X), B stays TU3's quit popup.
- Load Demo: `EditorModel::demo_list` (the game's: `demos\` beside the exe, the dev viewer `local\demos`; newest first by the
  file's time; label = file name + the clip's length from its header; files this build cannot read are left out) shown by
  `EditorScreen::demo_list_popup` in the editor's own popup, five a page + "More demos (page n of m)" (the retail sk8popup's
  row count is not known to take long lists).
- Picking one: the run ends and the main loop plays it in this process (`--demo-play` through `demo_launch`, as a dropped file).
  Loaded from the player's own game, that game's arguments are kept (`g_demo_return_arguments`, without the startup
  sequence): leaving the loaded demo's editor loads the player's game again (fresh, at its start; the session's state is
  not kept, as no in-process snapshot exists). A file that cannot be played: the notice "This demo cannot be played" and
  the game loads again.
- Test hooks: `SKATE3_TEST_LOAD_DEMO=N` (the Nth file as soon as an editor is open), `SKATE3_TEST_LEAVE_EDITOR=1`.

### The track, Validate and the headless render (2026-11-24 night; the user's design)

The user: no reloads and no second visible game: "playing back in the replay editor we just playback the non input shi we got
where its like state data, no validation, then in the replay editor have a validate thing where it starts a headless session
that reports back to the main, ... same with the render ... the black off screen and with the loading bar and get the stdout
of the headless render". Real save-states stay the way forward (not built; their size: the census in demo-v2-census).
- THE TRACK (replay/capture track.hpp): every F9 / F10 clip saves the clip's recorded frames (the editor's recording of its
  ticks: `Recorder::stamp` gives each frame its history tick, `Recorder::range` takes them) as the file's track. Kept: the
  board's bodies, the skater's joints (packed about the hips), the camera, the hips, the living world's shown actors and
  looks; each skater / actor joint as the change from its own frame before, every run of values in byte planes. The recorder
  keeps F10's two minutes, or all of an open F9 clip up to five. The file is written on a worker (`History::copy_clip` +
  `write_clip`, std::async): "Saving the demo ..." then "Demo saved" (packing takes seconds).
- Measured (hidden, a living-world street, 944 recorded frames of a 31 s clip): ~35 KB a frame before packing (the people on
  the street 24 KB, their looks 4 KB, the skater's 313 joints 6 KB), ~11.8 KB a frame packed: 11.1 MB for 31 s, written in
  5.3 s on the worker. Only 27 % of the joint changes are zero (the street really moves every frame). OPEN: smaller clips
  (the street's people at a lower rate or precision, or left out of the track).
- LOAD DEMO with a track of this map: the frames go into the editor's recorder in place of the game's recording
  (`PauseMenuHost::show_in_editor`, `EditorScreen::restart_take`): no re-run, no reload; leaving the editor clears them as
  it clears any recording and the game goes on exactly where it was. Another map or no track: a question, then the old way
  (the game loads the demo).
- VALIDATE (`EditorModel::validate`) and RENDER: a headless copy of the game (`start_headless_game`: this game's viewer
  arguments with `--demo-restart-game|dev 0`, `--hidden`, its output on a pipe, "cancel" on its input). Validate goes on in
  the background (the verdict comes back as the editor's popup). Render: the take written as text (`take_text`, ctest
  replay_take_tests) for `--render-take`, `--render-trim` from the heads; this game waits behind the black cover (sound held
  with `AudioOut::begin_paced`), the bar from the copy's "DEMO rendering ... (frame x of y" lines, Esc / B / Back -> "cancel"
  (then killed after 15 s and its files removed); then the editor as it was. The in-process render of 8aed1e98 is gone.
- Checked (one hidden run): own game -> editor -> Load Demo (944 frames shown) -> Validate ("Verified: all 2521 ticks") ->
  Render (ticks 1084..2042 -> 16.0 s of video, 15.97 s of sound) -> the editor left -> the same run went on to its 3000th
  frame (no second load). The user tests the rest by hand.

### Validate's progress and View Inputs (2026-11-25; the user: "use the same like render progress bar ... so the user is
getting some feedback", "a view inputs button ... with timestamps into the users default notepad so moderators can review
inputs to flag macroing")

- Validate waits like Render: `wait_covered` (main.cpp) is the one wait behind the black cover for both (the cover's title is
  a parameter: "Checking the demo" / "Rendering video"); the headless verify prints "DEMO verifying N % (tick x of y)" every
  250 ms (flushed: its output is a pipe); cancel kills it at once (it writes nothing). One hidden run: Load Demo -> Validate ->
  "Verified: all 2521 ticks" -> the editor left, the run went on.
- View Inputs (`replay/demo` inputs.hpp `inputs_text`, ctest demo_inputs_tests): per tick where a button or trigger changed
  (LT / RT pressed past 30), m:ss.mmm from the map's load, the tick, +pressed / -released, what is held, the triggers and the
  sticks; the clip's start and end marked; per button the presses, shortest hold and shortest press-to-press gap. Written to
  %TEMP%\Skate 3 demo inputs\<demo> inputs.txt and opened with ShellExecute "open" (the player's .txt program; not in hidden
  runs).

### The controller cam (2026-11-26; the user: "inside the same menu add a controller cam per se, pull your images from gamepad
viewer, allow the user to toggle between ps and Xbox controller", then "Pull from here - https://gamepadviewer.com/")

- The pictures: GamePad Viewer's classic overlay (gamepadviewer.com redirects to its beta; the classic one is
  overlay.gamepadviewer.com/?p=1&s=0, an iframe of /loader/index.html). Skins `.controller.xbox` (xbox-assets/*.svg, 750 x 630)
  and `.controller.ds4` (ps4-assets/*.svg, 806 x 598): Illustrator SVGs with <style> sheets (so not Direct2D's SVG: no CSS),
  the Xbox base with an embedded PNG.
- THE ART: first drawn placeholders (GDI+; the user through the CE main session: "Draw your own placeholders then I'll get
  assets after the fact"). Then the user sent "their" SVGs (2026-11-26, PS4 then Xbox): all 15 were byte-for-byte GamePad
  Viewer's served files (hash-compared with overlay.gamepadviewer.com/loader/*-assets/); asked whether they may go in the
  repository, the user: "Repo, I have rights". So the 14 SVGs the layout uses are in replay/editor/art/controller/{xbox,ps4}
  (README.md there: source, the user's word, how to change them; the Xbox quadrant.svg is not used, so not there).
  `tools/make_controller_art.py` (was fetch_controller_images.py) turns each into the PNG beside it with Edge headless
  (`--screenshot`, transparent background, 2 device pixels per SVG pixel: base 1500 x 1262 / 1614 x 1198; 407 KB of PNG in
  all). The build puts them in the game: cmake/embed_files.cmake (cmake -P, a build step in replay/CMakeLists.txt) writes
  generated/controller_art.cpp, `controller_art_file("xbox/base.png")` -> the PNG's bytes; `ControllerCam::load` decodes them
  through WIC (a memory stream). A PNG in a controller folder still replaces a sheet (per sheet, at controller.txt's scale):
  `controller\` beside the exe (with controller.txt), `SKATE3_CONTROLLER_DIR` overrides (tests: an empty folder = the game's
  own); no local\controller fallback any more. The placeholders and GDI+ are gone.
- The layout (replay/editor controller_cam.cpp `controller_quads`, ctest controller_cam_tests) is style.css's places and
  background positions (a background repeats: a positive position x shows the sheet from width - x), and tester.js's
  behaviour: a button is pressed past 0.25 (`pressed`: bumpers / back / start / Xbox d-pad shown, face buttons and the DS4
  d-pad switch to their lit row, Xbox face buttons 5 px lower), triggers' opacity = their value, sticks move 22 CSS px per
  unit outside a 0.25 dead zone (its 3D tilt is left out), rotateY(180deg) = mirrored. The Xbox quadrant (player number) and
  the DS4 touchpad / PS button have no input in a demo: not drawn.
- In the game: `ControllerCam::load` makes the sheets (the folder's PNGs, else the built-in ones, through WIC) into the pause host's UI textures
  at start-up (UI textures get mips); `PauseMenuHost::draw_controller_cam` puts it bottom right, 22 % of the screen's height, over the replay and under
  the editor's screens. The inputs: main.cpp each frame before the menu's frame: in the editor the row of
  `EditorHost::shown_tick()` (the history tick of the sample at the playhead, `Recorder::sample` now carries it) from the
  demo in the editor (its rows) or this run's `History::row`; in a headless render the demo's last tick (the HUD's timing).
- The editor's menu row "Controller: <skin>" opens Off / Xbox / PlayStation (`EditorModel::controller_cam` /
  `set_controller_cam`). Render Video passes `--render-controller xbox|ps`;
  with the HUD off the UI layer is kept but holds the controller only (`set_controller_only`). Test hook:
  `SKATE3_TEST_CONTROLLER=xbox|ps` turns it on as soon as an editor is open.

### The code's own folder (step 5, 2026-11-24)

The user: the Replay Editor's code goes into a folder of its own ("in the code forsure"), laid out for a rebuild with proper
keyframing. Done: `replay/` next to `online/` and `modding/`, four libraries (research/REPLAY_EDITOR.md section 7 has the table
and where keyframing goes): `replay/take` (the keyframe model), `replay/capture` (the per-tick recorder), `replay/editor` (the
retail editor screen + `EditorHost`, the editor in a running game), `replay/demo` (demo files, `History` = the run's history and
its clips, the video writer, the export settings). Namespaces `skate3::replay`, `skate3::replay::demo`, `skate3::replay::video`.
main.cpp keeps the game's side (the header from the game's state, the ticks, playback, the render loop). The shared per-tick
capture online uses is online's own (the Rust port's replay frames in `online/`), so nothing there moved.

### Round events: online runs re-run (2026-12-06)

The user: "demos are broken ... playback of runs failed this clip is not cheated and yet failed anyway", then "it also seems to be
when rendering it gets stuck on the last 2-5 seconds, but the desync seems to happen wayyy more in party play/online". The clip:
an F10 "last run" of an online Spot Battle in San Vanelona (Infinite Rounds), recorded and rendered on the same build (525332).

Why it failed. Render Video and Validate re-run the demo in a headless copy (only Load Demo shows the recorded frames), and an
online round does things to this game's skater from outside the simulation that the file did not keep, so the re-run was another
run (the video: the skater bailing into fences). Measured on that file (hidden `--demo-verify`, the user's config and cosmetics
copied so his own skater builds): the first tick that differs was 990 of 3360, with a neutral pad from 576 to 1260 (the player
waiting). Adding what the round did, one thing at a time (test aid `SKATE3_DEMO_TEST_NOTES`): a hold from 990 -> differs at 1019
(the round's teleport); that teleport one tick later (`SKATE3_DEMO_TEST_TELEPORT_SHIFT=1@1000`) -> differs at 1260 (the player's
first A press: still held); the hold released at 1260 (1080 / 1140 / 1200 / 1240 differ at their own tick) -> NO difference over
all 3360 ticks. The run was clean; the round's hold (4.5 s, 990..1260) and the teleport's tick were all that was missing.

What a round does to the local skater (main.cpp), now kept as round events (`replay::demo::Note`, "e <tick> <kind> <value>"):

| kind | what | recorded | applied in a playback |
| --- | --- | --- | --- |
| `hold 1/0` | the scripts' pin (and Party Play's held, spectating in free skate): ForceBrake + a neutral pad and no push / steer / brake | the value control_tick ran with | control_tick |
| `bail_limit <hex>/-` | the round's wipeout limit (wipeout_owner turn_bail_limit) | as the tick starts (the wipeout reads it before the round steps) | before the tick |
| `round_set <challenge>/<hulls>` or `-` | a Skate 2 round's set objects (dropper props) and its hull geometry (mission hulls) | where the round's set is read | the same two places |
| `bounds <place>/-` | the online play area: the out-of-bounds return (State69) and the respawn position filter | as the tick starts (the frame's) | before the tick (`online_bounds_load`, `RespawnOwner::play_bounds`) |
| `online 1/0` | in an online game: no street props on a Skate 3 map (world_dmo_census), no career challenges | after the tick (the props' census reads the frame's) | the census, mission_host |

And the round's teleports themselves were noted on the wrong tick: a round asks for one INSIDE a tick (online_host->sim_tick,
after the tick took its checkpoint reply, Processed2468 bit 1), so the next tick takes it; the file said the asking tick and a
playback put it in a tick early. A teleport asked during a recorded tick (`demo_ticking`) is now noted on the next tick. (One asked
between ticks, the round's idle steps while the game is held, keeps its tick: shifting every teleport of the user's file broke
tick 59.)

An online run is no longer tainted "an online game" (files of older builds still are).

Party Play (the same day; the user: "the desync seems to happen wayyy more in party play/online"). A party's run re-runs the PARTY
itself, as a TAS run in a party does (research/TAS.md): the header keeps the set-up (`set party_play <challenge>:<recipes>`,
party_physics, party_round, party_cutscenes, party_plus, and Better Party Play's switches party_countdown / party_press_a, pinned
in a playback with `--party-flag KEY=0|1`), demo_launch starts the same party, and the party's Lua steps in the ticks as it did.
What the frame does to a running party between two ticks is kept as party events, noted on the tick that runs next; a playback
stops its ticks at each and the frame applies it in place of the pad:

| kind | the live frame |
| --- | --- |
| `party_start` | the party is made (presented frame 30, its data read in the background): a playback makes it on that tick, waiting for its data |
| `party_ready skip/a` | a ready screen answered (Press A to Start off, or A) |
| `party_skip_nis` | A skipped a cutscene |
| `party_reset` | Better Party Play's LB + Up |
| `party_restart_challenge`, `party_end_challenge` | the pause rows |
| `party_choice <EndMissionOption>` | an end screen's choice (Rematch / Retry / Continue / Exit / Change Settings) |

The waiting players (party_ghosts: their stand animation, spot, physical skeleton, simulated target near the live skater, the
shapes handed to the next tick's solve) were stepped once a DRAWN frame with the frame's time; they now step after every tick
(`party_ghosts_step`, from demo_props_after: live, demo playback and TAS alike), and the frame only draws them (dt 0). While a
party runs in a playback the file's teleports are not put in (the party asks for its own). The pro swap at a turn
(`replace_character`) is drawing only and stays per frame. Party Play is no longer tainted.

Render "stuck on the last seconds": with online speed on (the playtest's default) a video frame takes 2.5% more game time (the
frame accumulator), so a clip fills 2.5% fewer frames than the progress counted (the user's 2776-tick clip: 1355 frames of 1388
at 30 fps; nothing in the video froze, checked frame by frame). The count now divides by the speed, so the bar ends at the end.

### What a run was in, and its HUD (2026-12-06)

User: "the demos need to keep track of if they are recorded in a PP/online and maps type like revert maps or session" (a
"revert map" is the competition players' word for a spot like Library Exit: the turn's trick banks at its landing even into a
manual, the challenge's manuals rule off, research/SCORING_1TO1.md "manuals_are_connectors"); "make sure its got the ui ... where
it shows the cumulative score"; "add in the options menu to toggle UI on/off in replay playback".

- Two more round events, noted on change in `demo_recorded_tick`: `score_rules <manuals> <multiplier>` (what the score feed ran
  the tick with: the round's manuals rule ANDed as before, the multiplier off in Party Play and online Spot Battles / 1-Ups) and
  `spot <mode>|<challenge>|<kind>|<title>|<revert>` (party / online / career; Spot Battle, Session Spot = CumulativeScoring,
  S.K.A.T.E., 1-Up, Hall of Meat; `revert` when the challenge's manuals rule is false; the hosts' new `manuals_rule()` and
  `cumulative()`). A playback runs the score feed with the file's rules (the online round that set them is not re-run, so a
  re-run of a Library Exit run kept manuals connecting); `spot` is a label only.
- `save_clip` adds two header lines from the notes over the clip: `set recorded_in party|online|career|free` and `set spot ...`
  (the round at the clip's start, else the first in it). Load Demo's list reads them (header only): "University-...-run (46 s) -
  Online: Library Exit (Spot Battle, revert map)".
- The HUD a demo keeps (`tools/deck_viewer/demo_hud.hpp`): once a frame the Recorder reads the HUD movies (getters added to the
  DPO bar, leaderboard, timer, central message, 3-2-1, letters, banner, HoM score movies, and the trick display's hidden flag) and
  notes each change as `hud_*` on the tick that runs next; a central message / letter is an event (the movie's show serial). The
  timer is noted only where it leaves the clock (from its last note it counts 1/60 s a tick, or stands): a 2-minute turn is a
  few notes. The trick display is noted per tick as the online frames' trick HUD record (online_hud_record.hpp): `hud_trick k
  <16 hex words>` every 120 changes, `+i=hex,...` (the words that changed) between. `History::copy_clip` keeps of the `hud_*`
  notes before a clip only what its first tick still shows (per kind from the last full value on).
- The Player puts the HUD as the notes have it at a tick on the same movies (a show / hide only where the note in force
  changes; letters only within 1.5 s of theirs). Used by: a played / rendered ONLINE demo (`online 1` in force and no party:
  the round's HUD from the file; Party Play re-runs its own), and the Replay Editor with its new menu row **HUD: On / Off**
  (default On): the notes of the demo in the editor (Load Demo, a played demo's editor) or this run's history, at the editor's
  `shown_tick()`; the trick display from the `hud_trick` records through the score feed's watched display (as an online round
  shows another player's), feeding each record between two frames or, after a jump (the editor opening, scrubbing), the records
  from the one before the last trick event within 6 s of the tick (a trick's name comes with its event). In the editor the HUD
  the run did not keep (career cards, the event log, the vote, chase arrows) stays off. With a party or online round still running
  live, the editor leaves the round's movies to it (they are set every frame) and shows the trick display alone from the notes.
  A demo playing with the row Off draws no HUD (PauseMenuHost::set_demo_playing).
- The round's black (user, after a merge of CE main: online and Party Play have the "black screen drops", the 2 s after a turn's
  time and the fade): `hud_fade <effect>|<loading>` (PauseMenuHost::set_party_fade, to 1/100, "-" for none) is in the tape too and a
  played / rendered online demo sets it each drawn frame (the editor leaves it out, the replay stays to be seen). Checked: an online
  Library Exit (TU3's graph) render goes black for its turn end and fades into the next turn. Party Play makes its own again.
- Test aids: SKATE3_TEST_EDITOR_HUD=0|1 (the row at start), SKATE3_TEST_EDITOR_SHOT=<png> (a picture of the editor after 90 frames).
- FOUND (not changed here): the online Spot Battles run on Skate 2's script (ONLINE_CHALLENGE "... runs Skate 2's script", the
  online host's skate2_graph_: manuals_connect_ = true at begin, and the script never sets it), so online Library Exit scores like
  any spot: its demo notes `score_rules 1 0` while Party Play's Library Exit has `0 0`. The label still says "revert map" (the
  spot's own rule, from its record). The same swap hid a Session Spot's CumulativeScoring from the online host (its `self` is the
  Skate 2 template's): the host keeps the flag from the load (`cumulative_`).
- Checked (hidden, local skate2-server for online): online Session Spot Megapark 2 min VERIFIED 7322 (spot `Session Spot`, the
  cumulative score in the notes 94 / 314 / 424 / 1,252), rendered with "Score 1,252 / 424", the board, timer, "Round 3" and the
  3-2-1; its editor (HUD On) "0 / 1,252" + the board at the last tick, (HUD Off) none; Party Play Session Spot VERIFIED 7322; online
  Library Exit VERIFIED 7322; plain free skate VERIFIED 2521 (`recorded_in free`, 304 trick records in 42 s); the user's repaired
  10:15 run VERIFIED 3360.

### Render Video "stuck at the end" (2026-12-06 evening, branch render-end from CE main c6727c75)

User: "there still a bug where it get stuck at the end of rendering" (a solo Party Play Naval Assault run, build 693381 = c6727c75;
its video `naval.mp4` was complete: 1329 frames = the clip at online speed). Reproduced with the user's own exe (a copy in a scratch
playtest layout, the hidden game: Replay Editor, Load Demo, Render Video by the test hooks): the headless copy renders all of it and
exits 0; the game then shows "Video saved: ... A Continue" over the Render Video settings, and A does nothing (pictures of three
presses). The settings were to close as the render starts (`close_render_settings`: B on their page), but that B left them up, so
`render_over_editor_` stayed true and the editor got no pad: its popup could not be answered; only B (closing the settings) got out.
Fix: `PauseFrontEnd::pop_overlay` closes the settings overlay from the host when the render starts; the editor is current again for
its message. Also: leaving the editor with its HUD row On left the replay's last trick on the live trick display ("Nose Manual
2,201" in free skate): it is closed (CloseTrickDisplay) as the game's own display comes back.

### Load Demo drew another skater as pink shards (2026-12-06 evening, branch render-end)

Seen while reproducing the render's stuck end: Load Demo of the user's Party Play run, in a game with another skater (the default),
drew the skater as stretched pink shards. Not Party Play: a recorded frame keeps the skater's joint matrices in the RECORDING game's
joint table (`build_character_pose`, by index), and the editor put them on this game's skater by index. With the demo's own skater
loaded (`--character` of the demo skater playback builds) the same frame drew right. So any demo of another skater (another
player's, or one's own after a look whose skeleton differs) drew broken; one's own demos with one's own skater were fine.
- `DebugViewer::set_character_joint_poses_named`: each recorded pose lands on the loaded skater's joint of the same name (the
  case aside: one skater's NECK is another's Neck). A joint the recording does not have rides on its nearest ancestor it has; a root
  helper (LeftUpLegHlp: a root on the default skater, absent on the user's) on the joint its name helps (LeftUpLeg), else on the hips;
  never the bind pose at the world's origin (that was the band across the road). The map is kept until the names change.
- The recording's joint table: new demos carry it (`set skater_joints a,b,...`, history_begin: the loaded skater's names, as many as
  a frame poses). Older ones: the demo's skater as a playback builds it from the header's profile (local/cache/skaters/demo-<id>,
  built when missing; needs the same data a playback does: the cosmetics packs, Skate 1 data for Skate 1 items), its model's names.
  `EditorHost::joint_names` holds the table while a Load Demo is in the editor (empty = this skater's own order: own recordings, a
  played demo's editor, the same table).
- Checked: the user's Naval Assault demo in a default-skater game: "102 recorded, mapped by name onto this skater's 103"; the end, the
  middle and the start of the clip draw clean (pictures), where the same exe without the map drew shards.

## Seals (2026-12-17, branch demo-seal)

The user: "they should be sealed, with checksums so if someone makes a custom build it cant be verified on ours". The
re-run proves the inputs give the run on this build; it never proved an official build made the file (a TAS export or a
build that only changes how inputs are made verified too). Now an official build ends a live run's clip with
`seal <hex>`, an HMAC-SHA256 of every byte before that line. The key is derived from the release key at build time, like
the map pack key (online `demo_seal_secret()`), and never committed. A seal that does not match makes a demo "not
verifiable", whatever its re-run shows; a demo with no seal still verifies, with a warning that it could be suspicious
(user: "allow old demos to still be verified atm just warn the user that it was before seals"). Format and rules: replay/demo demo_file.hpp "seals"; which runs seal: main.cpp `history_seal`;
players' text: docs/DEMOS.md. Limits: the key sits in the exe, and an outside tool feeding a virtual pad still gets sealed.

## Owner line (2026-12-21, branch demo-owner-id)

User: "make demo files include id that is sent off to servers normally get so we can catch people who are cheating in party play,
make a local exe file drag it on gives the hwid and username if it can get it from the server private tool".

- Every run's history header gets `owner <hex>` when it begins (main.cpp, before `history.begin`), so every clip of the run (F9,
  F10, Auto Save PB Demos, Party Play and online alike) carries it; a demo loaded and saved again keeps its own header, so the line
  stays its recorder's. It is in the header, so an official build's seal covers it. Older builds skip the line.
- What it holds: the online name the game is set to (`online_settings.name`, config.ini `online_name`) and this machine's hardware
  IDs (`online::hardware::local()`: the HMAC digests the 0.3.8 sign-in sends and a server's hwid-bans.json holds; never a serial
  number). A shared demo must not give anyone those IDs (a server trusts them: copied, they would frame a player for a ban), so the
  line is a sealed box (`online/demo_owner.hpp`: ephemeral X25519, HKDF-SHA256, ChaCha20-Poly1305, the online library's own
  primitives) to the moderators' public key; a fresh box per run, so two runs' lines differ.
- The reader: `skate3_demo_id.exe` (online/tools/demo_id.cpp), never shipped. Its secret key, `demo-id.key`, lives only beside it
  (build-dist\demo-id (private)\, ignored); `--new-key` made it once and printed the public half now in online/src/demo_owner.cpp.
  Dropped demos: build, map, sealed or not, the online name, each hardware ID with its kind, whether the server's hwid-bans.json
  (put beside the exe) already bans one of them and under what name, and an entry to paste into hwid-bans.json. The server keeps
  names only for bans (no record of every player's IDs), so the name a demo itself carries is what the tool shows for anyone else.
- Checked: online_net_tests (round trip, another key refused, a changed or cut box refused, fresh per box, a long name cut to 64
  bytes); demo_file_tests (the line round trips). A hidden Party Play 1-Up (1up_univ_01, --online-name DemoIdTest,
  SKATE3_TEST_PB_DEMO) saved "Test PB.s3demo" with a 254-digit owner line; the tool read DemoIdTest and the machine's two IDs; with a
  hwid-bans.json holding one of them (upper case) it said "BANNED already, under ..."
- Limits: a custom build can leave the line out or seal anything into it (only a sealed demo is trustworthy); lose demo-id.key and
  no owner line can be read again.

## To repeat

```
skate3_deck_viewer retail University.skate --physical-skater --hidden --mute-audio --no-controller --physics-mode easy
    --script-input research/demo/clip_long.txt --state-hash --pos-trace 1 [--script-live | --script-realtime] [--living-world]
```

Run it twice and compare the `HASH tick` lines.

### A render's world detail follows its camera (2026-12-07; user, with a clip: "rendering a clip doesnt do the lods based on the camera
position in renders instead of player positiopn")

- The render process (`--demo-play ... --render ... --render-take | --render-edit`, what Render Video starts) put the editor's camera on
  the frame (`set_gameplay_camera`) but left the stream focus on the skater: the world's detailed cells (the Pres cells / proxy world,
  Skate 1's tiles) and its high-resolution textures were loaded around the skater, so a camera away from him drew the low-detail
  world (blurry ground, blocky buildings). The Replay Editor itself already streamed around its camera and the recorded skater
  (`set_replay_stream_focus`, editor_host.hpp); the render now does the same: main.cpp `render_stream_focus` = {the take's / the
  Advanced Editor's keyed camera, the skater's hips}, handed over where each frame resets that focus (it is reset after the camera
  is set, so it is kept in a variable until then).
- Checked: the worktree's University demo rendered through a hand-made take (a tripod 350 m from the skater, looking at him; ticks
  1000..1300): before, STREAM_TEX followed the skater and the foreground near the camera was the low-detail world; after,
  `STREAM_TEX ... focus 294.6,-82.6 replay_skater 294.6,-432.7` and the full detail around the camera (side by side in the session).
  A render with the game's own camera (no take, or an edit without camera keys) is unchanged.

### F10 saved the wrong round of a solo Party Play (2026-12-13, branch f10-last-run from CE main c1030a48)

User (through the CE main session): a demo "bugged out", `shxsta.s3demo` (build 645622: Party Play solo, Session Spot Megapark, Party
Play+, 65 s rounds, ~110 LB + Up resets in 51 min; F10, then Rename Demo). The file is sound: the user's own Validate and a hidden
`-demo-verify` both say VERIFIED, all 184297 ticks. It holds the wrong round.
- Its clip is 181912..184297: the round AFTER the 80,688 one, F10 pressed 38 s into it ("Saving your last run ..." note at 184294). The
  80,688 round: free at 177461, buzzer 181362, its last line (12 tricks in sequence, takeoffs 181375 / 181434 after the buzzer) landed
  at ~181476, the board showed 80,688 at 181477, held 181635. The replayed party's round ends (SKATE3_PB_TRACE `end_turn` board):
  72556 10677 76787 76793 x3 72445 70114 75571 11095 78727 80688.
- A port of ChallengeRun fed with the file's notes reproduces the saved range exactly and shows three faults:
  1. a run going on that is 10 s old is "the last" (the `fresh` rule): a solo Party Play+ round starts by itself ~9 s after the
     buzzer, so the round that ended was F10's only for ~19 s;
  2. Better Party Play's LB + Up pins the skater for ~0.6 s, under the five seconds a respawn may pin him, so every attempt joined the
     one before (also a round that ran out of time and was reset on its end screen): F10 in those 19 s would have saved 75044..181362,
     29.5 minutes;
  3. the run ended at the buzzer, but a Session Spot scores the line going at the buzzer when it lands: even the right run stopped
     before its 80,688.
- Now (challenge_run.hpp, main.cpp's per-tick actor and the two restart sites): the last run is the last one that ENDED (a stopped run
  counts while it could still be rejoined; a run going on only while none has ended; an earlier challenge's run only 20 s);
  `ChallengeRun::restart()` (LB + Up, Restart Challenge) drops the attempt going on, unless its time had run out; `after_timer` keeps a
  free skater in the run after the timer while `score_feed.telemetry().in_sequence` (the TU3 ScoreHolder sequence flag) holds, then
  out until pinned; a run whose time ran out is never rejoined. challenge_run_tests: the LB + Up, buzzer-line and shxsta timeline
  cases (fail on the old header with main.cpp's old timer rule: 10 checks), four old expectations of the `fresh` rule changed.
- Live (fix build 546689, hidden, a copy of the test folder with the user's data, solo Megapark Party Play, no input, 30 fps
  hidden cap): runs 374..4275, 4826..8727, 9278.. (`DEMO challenge run` lines; 3901 ticks each, ended at the buzzer); F10 at
  11231 (32.5 s into round 3) saved 4826..8727. The old rule gave the round going on from 10 s on.
- The user's run as its own demo: `Native build\Fixed demos\shxsta - Megapark 80,688 run.s3demo` (clip 177461..181636 re-cut from the
  file, its ticks cut at 181636, the old clip's track left out): VERIFIED all 181636 ticks on build 645622, the replay ends on
  `end_turn` board 80688.
- Seen, not chased: the PB book (`local\mod-data\pb-leaderboard\pbs.txt` of the user's game) got none of that session's 12 round ends
  (last written 2026-12-12 20:36; the mod loaded); the log of that session was overwritten.

### Load Demo of another map: a travel, not a re-run (2026-12-13, branch load-demo-travel from CE main 9290dace)

User (through the CE main session): Load Demo "restarts the whole game to play the clip ... just teleport the player to the map then
load the demo". What it did: a demo of another map (or one without a track) ended the run and the main loop re-entered `run_viewer`
with `--demo-play` (the same process, but no window / menu carried: a full load), re-ran the WHOLE map run before the clip unseen,
played the clip, opened the editor, and leaving it loaded the player's own game again (`g_demo_return_arguments`): two full loads and a
re-run of everything before the clip (the shxsta file: 181636 ticks).
- Now a demo of another map WITH a track: the question "This demo was recorded on X. Go there and watch it?", then a map travel like any
  other (`travel_to_demo` in run_viewer -> `MapTravelRequest` at the frame loop's top: window, renderer and loading host carried; a
  retail world: the plain travel with the header's `start_world`; a custom map: the park travel), with the player's own arguments and
  skater. `g_demo_open_on_arrival` names the demo: the arrived map's frame loop puts its track into the editor (Load Demo's same-map
  path, `editor_demo_pending`) once the loading fade is over (`PauseMenuHost::loading_fade`), no menu or editor is up and it is the
  demo's map (`demo_recorded_map`, shared with `demo_launch`). Leaving the editor: the player skates on that map from its start.
- Nothing is re-run: the editor shows the recorded frames, so no tick of the run is computed again (Validate still re-runs it headless).
  A file with no track (an older one, or a re-cut like the shxsta one) still re-runs as before. The PB list's watch does the same.
- Loaded from a re-run demo's game, the travel starts from the player's own arguments; online it is refused (the online session's map).
- Test hook: `SKATE3_TEST_LOAD_DEMO_YES=1` answers Load Demo's question Yes (with `SKATE3_TEST_LOAD_DEMO=N`).

### Render Video: no FPS counter or now-playing card; the replayed timer was see-through (2026-12-15, branch render-hud from CE main d66f67ef)

User: "dont show fps or media player in demo rendering", "timer is partially transparent in demo rendering or replay editor needs to
render properly".

- A render draws the UI layer into the video, so the FPS counter (config.ini `fps_counter`) and the now-playing card (the game's
  music / Media Controls, `chyron`) went into it. `PauseMenuHost::rendering_video` (set by main.cpp's demo render) skips both.
  Checked: a Party Play demo rendered with `fps_counter = on`: CE main's frames show "242 FPS" top left, this branch's none. The
  card was not seen in a test (no music in the checkout, no Windows media session in a hidden run): its draw has the same switch.
- The timer: where the HUD comes from the file (the Replay Editor's HUD row, an online demo's round), `demo_hud.hpp` `timer()` called
  `set_text(nullopt)` before `set_time()` on every frame it was applied. `set_text(nullopt)` hides a shown timer (state 2, root
  hidden) and `set_time()` then shows it again with Show(true) (state 1, the hudintro), so every frame showed the intro's first,
  faint frame. Now it leaves the text mode only when the timer is in it. A Party Play demo is not affected: its render re-runs the
  party, whose timer is live (checked: both builds' timers alike there). Checked on an online demo (two hidden games on the local
  server, The Kink, the client recording; rendered 640x360 with CE main's exe and this branch's, a timer crop every 5 s): CE main's
  white timers (14, 10, 13, 12) are see-through, this branch's solid; under 10 s both keep the movie's once-a-second red pulse.
