# Replay Editor (Create > Replay Editor), TU3 Xbox 360

Port (since 2026-11-24 in the folder `replay/`, section 7): `replay/take` (the ICELITE take: edit model, curves, the camera a key
describes), `replay/editor` (`editor_screen.*`: cameras, FE state, natives; `editor_host.hpp`: the editor in a running game),
`replay/capture` (recording + display-rate presentation), `viewer/examples/pause_menu_host.hpp` (movies, pause stack, Back),
`tools/deck_viewer/main.cpp` (capture / frame calls, test hooks). Shake data is read from the game's `big/scene.big`
at run time; `tools/replay/export_shake.py` is the Python cross-check of that reader (it imports the Rust tree's BIG reader).

Evidence: headless IDA on copies of `sk83_tu3.i64` (`research/private/tu3/symbols/sk83_tu3-replay-*.i64`, dumps
`symbols/replay-{fe,time,backend*,camera,shake*,timeline,setup}/`). Detailed agent reports (addresses, decompile excerpts) are in
the side-session notes folder `replay-{fe,time,backend,camera,shake,timeline,setup}.md`. Labels: **R** RECOVERED (read in TU3
code/data), **I** INFERRED, **H** HOST (port-only), **M** MISSING. The base-XEX / TU3 identity warning of the project applies.

## 1. Entry, exit, input rate
- R StartHub row `ReplayEditor` (option 0, `ID_START_HUB_SKATE_REPLAY_EDITOR`) -> Flow message 144 -> `Flow::StateReplay`
  (vtbl 0x8230E338): `PauseMan::Push(SHOTEDIT)`, dynamic hulls saved, `Push(DEACTIVATESIM)`, then FE state **12**
  `FrontEndState_Replay2` (vtbl 0x823035D0; OnEnter 0x826102A8, OnUpdate 0x82610F18, ReceiveInput 0x826127B8, OnLoaded
  0x82610458) on movie `replay2/replay_editor2` (screen 72), or `replay2/replay_editor3` (screen 71) when the Skate.Create
  product CCF0007 is granted: that movie and `replay_help2` ship in the Skate.Create pack (`creator_00000000.big`), and the
  CCF0007 branches change the editor throughout (channels, panels, menus): research/REPLAY_EDITOR_SKATE_CREATE.md.
- R **Back during play** (Xbox Back / PS Select; FE keycode 1 `AptSelect` = `Back.pressed`) sends the same Flow message 144. It is not
  an FE state's input: `StateManagerFrontEnd::ReceiveInput` 0x825EC0E8 calls the manager's global pre-handler 0x825EB998 for every
  keycode before the active state (keycode 0 = Start pushes the Start hub, state 56). Only these two code sites send 144 (scan of all
  `Flow::Manager::SendMessage` 0x824FCAD8 callers); FE state 12 is pushed only by StateReplay 0x8271CED8. Back's refusals (return
  without sending), in order: ScreenHider fade > 0; teleport (FEMgr+0x1C4, or the 5-frame FEMgr+0x1C0 countdown after one);
  SaveLoadManager busy; SM vtbl[4] false; Flow state-type 20 active; latch SM+0x82 (set by the send, cleared when state 12 loads);
  LoadScreenManager up; FE state stack empty or a popup open; the active state's screenState != 0 or the Start hub's != 0; an online
  session unless MP attribute 830C6118 == 22; `0x8250B8F8` false = fewer than **150 (0x96) DataSysMan frames** recorded (2.5 s of
  60 Hz sim ticks), or its FEMgr mode word / dword_83085418+0x58C list test. Nothing about the skater (board, off board, bail, air)
  or challenges is checked. On success: GlobalFEPlaySound 0x394015B6_8783BE9E, FlowMessage 144, SM+0x82 = 1. The Start hub keeps
  Back unhandled (0x8261B560 default case). Inside the editor, instant replay mode 5 with the UI hidden takes Back as the editor
  menu (0x82613988 case 1: SetState 19, show UI, sound 0x5B9C9313, 0x82614F38; X is not handled there); with the UI shown Back is
  ignored. Flow 0x8270B3D0 case 144 sets StateReplay+94 = 1 for both routes, so Enter 0x8271BD78 only pushes PauseMan SHOTEDIT
  (no hull restore buffer / DEACTIVATESIM; replay-fe.md section 5 read the +94 == 0 branch). Back is also `DebugResetWorld`
  (input id 53), posted every press by `GenerateGameInputEvents` 0x82696680 as `cMsgInputEvent` 4 to the skater's action graph
  (U what the graph does with it; no C++ consumer); `ICEEditorOn` (RT + Back, id 86) has no reader. Full notes: side-session notes
  `back-replay.md` (dumps `symbols/backreplay/`).
  Port: `PauseMenuHost::back_replay_refusal` (H mapping of the gates onto port state: any pause FE screen / CAS / free skate options /
  challenge poster / end-of-challenge screen / loading outro / the editor already open / fewer than 150 recorder samples; I: LB held
  = the LB quick menu, whose Back row stays Reset All Props) and `PauseFrontEnd::open_screen_alone("ReplayEditor")` (no hub under
  it); the editor's exit closes it back to play. M: teleport / save-busy / online gates (no port state), the cue (record name not
  recovered). The editor starts with the buttons already down marked held (cInputPad records are global 0x82966F30: the press that
  opened it, Back or the hub's A, has no new edge in state 12).
- Free Play and online (2026-12-11, branch `freeplay-replay`). Offline Free Play (Pause > Free Play > Go Skate) was never blocked:
  the FreePlay crossbar has Create > Replay Editor, Back opens it, the quit returns to Free Play with no reload (checked by hidden runs).
  (Test trap: `--menu-input spawn_picker` toggles the crossbar open and leaves it open through Go Skate, so `PauseFrontEnd::active()`
  stays true: nothing records and Back is refused. Drive the real row instead: career pause, 5 x down = SoloFreeskate, select.)
  Online the port refused it everywhere (user, 2026-11-30). HOST (user, 2026-12-11 "online freeplay"): Mods > Other "Online Replay
  Editor" (config.ini `online_replay_editor`, default on) allows Back and the Create row in online free roam (lobby / free skate),
  never while a round loads or runs (`facts.online_round` = `round_busy()`); a round that loads with the editor open closes it
  (`PauseMenuHost::close_replay_editor`). The game is held under the editor and `Session::set_held_still` resends the last sample
  (as from the character-creator set), so the others keep seeing the skater where it stood. M: TU3's allowed online case (MP
  attribute 830C6118 == 22) was not identified. `--replay-trace` refusals now print `[fe <what is open>; N recorded]`.
- R Exit: menu / quit popup Yes -> Flow message 145 -> state 12 popped, `TransitionToExit`; StateReplay leave 0x8271BE40 restores
  the hulls, `PauseMan::Pull(DEACTIVATESIM)` and **`DataSysMan::ResetSystem`** (the recording is cleared). Port: the pause stack
  closes (gameplay resumes where it was paused). HOST (Community Edition, user 2026-12-19: "footage should go back in replays after
  closing and reopening"): the recording is kept, so reopening shows the footage from before plus what was played since
  (`Recorder::restore`); a demo / saved replay shown in place gives the game's own recording back. Such a demo also draws the
  skater it was recorded with (its header's profile, built as a played demo builds him: `demo_skater_model`), swapped in place
  (`DebugViewer::replace_character`, which needs the scene's live data: every game that can go online keeps it), and leaving the
  editor puts the player's skater back. The board stays the player's.
- R FE runs one tick per `GameModule::Update` at a fixed 60 Hz, `OnUpdate(dT = 16)` (FrontEndManager::Update 0x825D8B50, see
  notes `cas-input-timing.md`); pad buttons are 0.5-threshold records with a 3-poll debounce and 24 / 12 repeat (cInputPad::Update
  0x82966F30), sticks a radial dead zone 0.25 rescaled x1.4285715 (0x8296D5F8). Port: the same, `ReplayEditorScreen::tick`.
- I `ReplayEditorBackEnd::UpdateCameras` 0x82509558 runs on the render thread once per rendered frame; TU3 renders at 30 fps.
  The per-call camera steps are therefore applied as 30 x step per second (port `kRenderRate`). The per-tick steps (scrub, heads,
  zoom) are applied as 60 x step per second, continuously with the frame time, so the take moves at display rate.

## 2. Recording and playback time (R unless noted)
- `DataSysMan` ctor 0x82726170: 5400 frames (sim tracker), 11 MiB compressed data, one frame submitted per 60 Hz sim tick
  (`GameModule::Update` 0x826D78B0 -> `SubmitFrame` 0x82726908). ~90 s.
- Each rendered frame `GameModule::Render` 0x826D7E20 calls the time controller's `Update(real dT)` and `RestoreFrame` 0x827269D8:
  every presentation system restores frames N and N-1 blended by the controller's delta (`DataMan::InternalRestore` 0x82DBC338).
  Camera: `CameraFrame::Lerp` 0x828E0FD8 (quaternion shortest path, nlerp when dot > 0.9961947 = cos 5 deg, else slerp; positions,
  FOV lerp; a hard-cut byte (+0xD4) shows the newer frame). Skater: root `UpdateSkater` 0x8278D5A0 and per-bone nlerp / lerp
  0x8278C9E8; a teleport is not blended.
- The editor's controller is `SceneLiteReplayTimeController` (Update 0x82836460): replay frame = scene time x 60 + start frame;
  the scene time = take parameter x take length. `ICELITEAuthor::AdvanceAnimation` 0x82C85950 (Play): parameter += mSimTime /
  Length x dT, mSimTime = clamp(TIME_SCALE x 0.01, 0.01, 1.0) (`ICELITECameraMover::UpdateFrameBegin` 0x82C8A808); stops at the end
  head. `ManualTimeController` (0x82728628..) is the film / photo path, not the editor.
- H Port recorder (`ReplayRecorder`): one sample per sim tick of what the renderer is fed (board bodies, skater joint palette,
  gameplay camera, hips = physical part 23), stamped with the presentation time `(tick - 1 + alpha) x step`; samples are blended
  with TU3's rule (nlerp / slerp at cos 5 deg, lerp) at the exact take time each rendered frame. The living-world pedestrians and
  vehicles ride along per frame (`ReplayExtra`, `lw::System::replay_record` / `pose_replay`; research/LIVING_WORLD_REPLAY.md).
  M ambient AI skaters, sign-up characters, particles, audio and the visual director are not recorded (TU3 records them:
  `LivingWorldPresentation`, `ParticlePresentation`, ...).
- I Take length = recorded seconds (`pTakeData->Length`; the writer of Length for the live recording was not read).

## 3. Edit model = the ICELITE take (R)
- Playhead `fParameter`, start / end heads 0..1 of the take (defaults 0 / 1, `LoadCurrentTake` 0x82C84130); editor frames are
  30 fps: `frame = (int)(p x Length x 30 + 0.0005)`.
- Channels: 0 camera, 1 lens aux, 4 shake, 5 time (speed). An interval spans [P(i-1), P(i)] (u16 / 65535); each has two keys; a
  boundary is a **hard cut** (clip marker) when the neighbours do not share a key, else a **key** (soft marker) (`IsHardCut`
  0x82C879D8). `IsOverMarker` 0x82508D88: within +-0.0089 of an interval start, not at the take ends (0.0089 / 0.9911).
- Evaluation `ICELITETake::SetParameter` 0x82C89A50: Hermite `((a t + b) t + c) t + d`, slopes `GetSlope` 0x82C89828:
  non-uniform Catmull-Rom across a shared key (`dvn x wNb + dv x wOwn`, wOwn = sN / (sN + sI), wNb = sI / sN x (1 - wOwn)),
  the chord dv at a hard cut / take end, times TANGENT_EYE / LOOK (default 1.0). CUBIC_EYE / LOOK default 1. TIME_SCALE linear.
  Integer elements round half up; per-interval selectors (86-92) are stepped.
- Insert `ICELITETake::Insert` 0x82C892D8: refused within one 30 fps frame of any boundary; index i stays the left part.
  Marker limit 100 keys or 100 intervals (0x82613500). `InsertKeys` 0x82C7F610 (D-pad down) = hard cut on channels 0, 5, 4, 1.

## 4. Cameras (R)
Selectors per interval (86 SPACE_EYE, 87 SPACE_LOOK, 88 / 89 / 90 AVATAR_EYE / LOOK / ORBIT, 92 AVOID_STATIC); avatar values
2 ReplayCamera (the recorded game camera), 3 ReplayLookat (3 m along its forward), 4 FocusPlayer (hips); spaces 0 player, 1 world.

| camera | eye | look | avoid | controls (per call) |
|---|---|---|---|---|
| Follow (mode 7) | player, game-camera position + key offset | hips + (0, 0, lookZ) | 1 | R stick orbit 2.5 deg x stick (max 3), L stick Y distance (max 0.2 m), D-pad up / down look height +-0.01 (total +-1 m), D-pad left / right lens +-0.5 mm |
| Tripod (8) | world (frozen) | hips + (0, 0, lookZ) | 1 | same as Follow |
| Free (10) | world | world | 1 | R stick turn 2 x clamp(2.5 x stick, 0.8) deg, L stick move (max 0.2 m) in the yaw frame, D-pad up / down height (+-0.015 accumulating, clamp 0.2, decay x0.6; total +-10 m), lens +-0.5 |
| Game (9) | the recorded game camera | its look-at | 0 | lens only |

- GetCamera 0x82508CE8, Setup*Cam 0x82C7FFB8 / 0x82C80298 / 0x82C80540 / 0x82C807F0, bubble ToBubble 0x82C82A50 /
  FromBubble 0x82C82E40 / ChangeKeyElementValue 0x82C826D0 (65536 / 360 units per degree, tilt +-85 deg, size 0.5..1000; the
  free camera negates spin / tilt), UpdateTripodCamPosition 0x82C80A78 (look x / y re-centred), UpdateTripodCamHeight 0x82C80EA0.
- Lens: 24..75 mm (UpdateCameraZoom 0x82C80B48), default 24; FOV = 2 atan(15.960001 / lens) (0x82684C68) used as the vertical
  FOV (I: the presentation FOV the port already uses as fov_y). Near plane 0.1.
- Simple camera (effects row 0..3): Setup inserts a temporary hard cut at the cursor and edits the left part's end key E;
  `EndSetup` 0x82C7F0A8 copies E over the clip and deletes the temporary part: **the whole clip gets the camera, constant pose**.
  Advanced (rows 4..6): a soft key at the cursor (the camera moves between keys, Catmull-Rom); EndSetup copies E onto a hard clip
  end and leaves the cursor at p + 0.0001. Re-editing a key: A on a key marker, the edit starts on A release (state 15).
  Overwrite rules `CheckCameraOverwrite` 0x82614148 (`ID_REPLAY_EDITOR_REPLACE_CAMERA_DESC` popup, `ClearSoftMarkers` + reset).
- Shake (channel 4; `UpdateShake` 0x82C8AF50): Off / Low = Jog (type 3) 0.35 / 0.35 / Medium = Jog 1 / 1 / High = RunFast (4) 1 / 1
  (0x8250A6E8). Recorded takes from `scene.big` `data/scene/ICELite.bin` context 1000 "Shake": frame = floor(t x freq x 30) mod N,
  lerp, scaled by amplitude x sin(fov / 2) / sin(30 deg), applied in camera axes. Read at run time from the game's
  `big/scene.big` by `replay::load_shake_takes` (13 takes, 1634 frames: the same as the Python cross-check
  `tools/replay/export_shake.py`) (I: group k = shake type k; matched by names / magnitudes only).
- Collision (User_ICELITEWorldManager `ResolveAgainstStaticObjects` 0x82683680, only while byte_83037414 is set and AVOID_STATIC):
  40 m from the hips (kICELITEMaxCameraDistance 0x821EB794), then `HandleCollision` 0x82682D80: nothing when the camera did not
  move (|move|^2 <= FLT_EPSILON); two fat-line tests of thickness 0.1 x 1.3 = 0.13: (a) the previous post-collision position ->
  the destination, (b) hips -> destination. First frame after Reset 0x82682A40 with (b) hit: hips + (dest - hips) x max(t - 0.01,
  0); later frames with (a) hit: hold the previous position, try the slide (I: the move minus its component along the hit normal;
  the TU3 code is VMX-heavy), use it if clear. The keys follow the corrected eye (HandlePostCollisionOrbitCam 0x82683450; the
  free camera moves eye and look). Port: both tests are `research::fat_line_query` (TU3's camera fat-line query, camera_sweep.hpp).
  I: Reset when the collision is not in use (edit timeline, play) and when the editor opens.

## 5. Effects and timeline (R)
- Effects menu (A off a marker; rows: internal 0 Follow, 1 Tripod, 2 Game, 3 Free, 4..6 advanced, 7 Speed, 8 Shake; table
  0x8302CCE0 to the row ids): up / down wrap; Speed -+10 % (10..100), Shake cycles; B applies speed / shake to the clip at the
  cursor (0x82507438) and returns. Footage length `CalculateFootageLengthInSeconds` 0x8250B590, valid <= 60 s.
- Timeline keys (`ProcessEditTimeLineInput` 0x82612C28): RB play / pause, LT / RT scrub (`v += ((RT - LT) x 0.005 - v) x 0.25`,
  clamp +-0.005 of the take per tick; HOST (user 2026-12-19: "based on tickspeed"): the 0.005 is at most 3 s of footage a second,
  3 / 60 / length a tick, so a kept two-minute recording no longer scrubs 36 s a second; a take under 10 s scrubs as TU3. It was
  never the frame rate: measured 0.295 of the take a second at 30 fps, 0.279 at 710 fps (the Advanced Editor's 1.5 s a second:
  1.483 / 1.498), LB held + left / right stick X moves the start / end head (min gap 0.1), D-pad left / right
  previous / next marker, D-pad down insert clip marker (warning popup when the clip has keys), D-pad up delete clip / key (popups),
  A edit, B finished (quit popup), Start help (`replay_help`, FE state 13, `GetHelpMode` 0x82613FE8), L3 show / hide the UI.
- Timeline overlay (custom control "CustomTimeline", `mCustomRender` at stage (228.5, 53); `sub_82509B80`): clip bands
  x = param x 817, y 3..30, colours per camera (dim / lit, alpha 0.65 / 0.85); marker quads 13 x 51 with
  `fe/source/images/icons/{marker,key}_{default,glow}.rx2`; drawn when the UI is shown, markers only after the instant replay.

## 6. Status
- Verified against TU3 code: everything marked R above (addresses), the natives (35 `FEReplayMenu` methods, 825AD800).
- Verified by run (2026-11-06, `build-replay`, hidden, University, Easy; the scripted ride `--f8-replay` + `--menu-input`
  `replay` / `rpad=` presses, `--replay-trace` per presented frame, captures in the session scratchpad):
  - Recording + playback: an 18.6 s take (1044-tick ride); play advances the parameter at a constant 0.0538 / s (spread
    +-0.05 % over 300 frames) with the frame time; frame time 34 ms mean, max 41 ms, none over 50 ms (hidden runs present at
    ~30 fps). Eye path (trace corrected for its one-frame print lag): median speed change 0.14..0.21 m/s per frame.
  - Controls: RB play / pause, A instant replay -> edit timeline, LT / RT scrub, D-pad down clip marker, A on a fresh marker
    does nothing (cursor on it), D-pad up delete-marker popup (No keeps it), D-pad left / right previous / next marker, LB +
    left stick start head (0.3 / s), effects menu order Follow / Tripod / Game / Free / Advanced x3 / Speed / Shake, Speed 50 %
    on one clip halves that clip only, help, quit popup Yes -> the pause stack closes and play resumes (SHUTDOWN clean).
  - Screens drawn from the retail movies: instant replay, edit timeline with the clip bands / marker / cursor overlay, Pro Edit
    Menu, Tripod / Free camera edit bars with "Zoom 24 mm", Help - Main Timeline.
- Fixed after the first runs: the markers take the custom control's alpha (they showed over the Pro Edit Menu, verified
  gone); the collision is now TU3's (two fat-line tests via `research::fat_line_query`, section 4) instead of a thin ray that
  left the eye ~1 cm from walls (one capture beside the University rock wall showed the world inside out through the 0.1 m
  near plane). Rechecked: tripod orbit radius constant (2.67 m about the hips), free camera 0.1 m per 1/60 s (= 0.2 m per
  30 Hz update), free camera lowered into the ground held at 0.13 m above the hit surface (eye 74.136 m, 36 hit frames).
  Pressed against sloped rock at a downward angle the frustum corners (~0.17 m) can still reach past the 0.13 m sphere, as
  TU3's own 1.3 x near-plane margin allows.
- End-to-end run with `--replay-test` (inputs timed from the end of the ride): Pro Edit Menu, Shake Medium (Jog take, type 3)
  on the new clip and its playback, Free Camera via the replace popup, commit, quit popup Yes -> the editor closes;
  `REPLAY shake takes 13 (1634 frames) from scene.big` (equal to the Python cross-check). The trace's shake angle (the frame's
  camera against the same frame without shake): 0 on unshaken clips, median 1.84 deg / max 2.97 deg and 2.5 / 3.5 cm while
  the Medium clip plays (the Jog take peaks at 3.9 deg / 3 cm before the sin(fov / 2) / sin 30 scale).
- HOST / not ported: photos, upload / render-to-web (CanSaveMedia false: the menu falls back to TU3's quit popup); saved replays
  are HOST rows of the editor menu since 2026-11-30 (Save Replay / Load Replay: .s3replay projects, research/REPLAY_STUDIO.md);
  the CCF0007 colour channels; Replay Mode (green screen); the online instant replay; living-world / particle / audio replay.
- INFERRED: the 30 Hz camera-update rate; the take length; instant-replay A -> edit timeline; avatar orientations for the hips;
  the collision slide and when the collision manager resets.
- Help text (2026-11-06 follow-up). R: Apt's `AptCIH::EnsureStringAllocated` 0x82E59760 fills `AptAllocateStringParameters`
  (bMultiline +0x1C = flag bit 0, bWordWrap +0x20 = bit 1) for `gAptFuncs.pfnAllocateString` = 0x825D6B68 (set in
  `AptIntegration::SetupCustomCallbacks` 0x825D3840) -> the FE text builder 0x82CA14D0. That builder runs its line loop only
  when bMultiline is set (it never reads bWordWrap), and there `^` (compare at 0x82CA1BB8) is a forced break whose character
  is overwritten by the line terminator. The port's `AptInstance::text_lines` now splits multiline fields at `^` (`^^` gives
  the blank paragraph lines), and scripts can read / set `multiline`. R (movie): `replay_help`'s constructor reads
  `mMode = GetHelpMode()` once and its only page step is `SetState(0)` -> `NextHelpPage` (no `UpdateInput`; ScreenManager's
  UpdateInput only forwards to the class), so the port's help screen loads the movie per open (`rebuild_each_open_`) and A
  sends SetState(0); INFERRED: state 13's ReceiveInput itself was not traced. Verified by a hidden run: Instant Replay help
  pages 1 / 2, Main Timeline help after a later open (was stuck on the first open's mode), pages 1 / 2 / back to 1.
- In / Out heads (2026-11-08, user report: both clip heads drawn together at the end of the bar). R (movie): SetState
  kMoveStartMarker / kMoveEndMarker set mReplayIn / mReplayOut._x = mFrameCursorOffset + GetCursorOffset(), and
  GetCursorOffset ignores its argument: GetPlayheadPosition() (TU3 825ADD28: the take's fParameter) x 817. R: TU3 sends
  1000 / 1001 only straight after MoveStartHeadFrame / MoveEndHeadFrame (OnUpdate 0x82610F18), while the playhead sits on
  the head. The port also sent both whenever a head frame differed from the last one seen, which on open put both at the
  playhead (the end of the take); that extra send is gone, and the editor movie is loaded per open (FE state 12 entry, the
  movie's Destroy) so the heads start at the two ends each time. Verified by hidden runs: edit timeline heads at both ends,
  LB + left / right stick moves each one, and after closing and reopening they are back at the ends.
- Top bar (2026-11-09, user report: "replay editor top bar renders incorrectly compared to retail"). References: TU3's movie
  data and code (IDA copy `sk83_tu3-replay-topbar.i64`, dumps `symbols/replay-topbar/`, movie read with the port's own Apt /
  geo / rx2 readers) and the only retail capture of the editor found on this machine, the Instant Replay screen in
  `M:\videos\channel shit\DRK\clips\tls\bowl random speed glitch\lSAMl_Skate3_20220903_20-31-13_Trim.mp4` (1920 x 1080):
  playing at 11.0 s (RB, D-pad prompts dimmed) and paused at 13.0 s. No retail capture of the edit timeline or camera views
  exists here (M:\videos sampled by contact sheets; some mid-2026 NVIDIA clips only partly sampled). Evidence per element:
  - R (movie `replay_editor2`): the top bar is root depth 1 `mCustomRender` (228.5, 53; `_type = 'CustomTimeline'`, its own
    shape an 817 x 30 fill of alpha 0) under root depth 3 `mReplay` (225, 36), whose top-bar children are depth 305 (two geo
    LINE units at y 17.5 / 46), 306 `mBottomLine` (3, 45: an 819 x 2 bar and 74 ticks 5.5 px high, colour 0x3B4E66),
    309 `mReplayOut` (812, 1; colour x0.396 + 60 grey), 311 `mReplayIn` (-4, 1) (both texture 86, a blue bracket, In mirrored)
    and 313 `mPlayhead` (-13, 1.5; texture 91, a blue triangle drawn twice, mirrored: above and below the bar). Clip markers
    are the separate `fe/source/images/icons` textures: marker_default orange arrow, marker_glow green, key_default dark bar,
    key_glow yellow.
  - R: Apt draws no geo LINE units in TU3: `AptRenderingUnitFactory::GenerateUnit` 0x825D5DC8 makes a unit only for type 1
    (AptVectorUnit) and 2..3 (AptTextureUnit), nullptr otherwise. The port's renderer already skips them (no change).
  - R: the timeline draw uses the same blend state as every Apt shape: `sub_82509B80` and `pfnDrawRenderingUnit` 0x825D4490
    (case 0) both dispatch blend `dword_83068094`.
  - R: DrawMarkers 0x82509298 quad (asm 825094D0..82509534): (x - 6.5, 0) (x + 6.5, 0) (x + 6.5, 51) (x - 6.5, 51); UVs at
    0x8309A770 written by the static initialiser 0x82F72488: (0, 0) (1, 0) (1, 1) (0, 1), colour ONES. Same as the port.
  - R: DrawHardCuts 0x82508E08: lit (alpha 0.85) only when `sub_825084C8() == -1` (playhead off every marker) and the interval
    is the current one and BE+0x30 (mode) != 5 (instant replay); else 0.65. The port lit the current clip always. FIXED.
    Retail capture agrees: paused instant replay = the dim olive band (0.41, 0.41, 0.19 at 0.65; measured ~(85, 93, 40) over
    dark foliage), playing (mode 1) = the lit yellow band.
  - Draw order. R: `pfnCustomControlRender` is called from `AptRenderableCustomControl`'s render (0x82E82780), an element of
    the same render list as the movie's geometry (`pfnDrawRenderingUnit`, 0x82E82920) and strings (0x82E82938);
    `AptRenderListSet::Render` 0x82E85D00 draws that list in order; `AptRenderItemCustomControl::CopyFromSprite` 0x82E84768 puts
    the control in place of its sprite. I: the list is filled in display-list (depth) order, so mReplay covers the bands and
    markers. The port drew them after the whole movie, over the heads, playhead, ticks and bottom line. FIXED: a generic
    `AptHost::custom_control` hook draws custom controls in their display-list slot (`apt_renderer.cpp`), and
    `ReplayEditorScreen::custom_control` draws "CustomTimeline" there (world matrix and widescreen frame from the renderer).
    Retail capture agrees: the dark ticks and bottom line are crisp over the band (the port's were tinted under it).
  - Verified by hidden runs (University, Easy, `build-topbar`): instant replay paused / playing, edit timeline with the
    playhead off and on a new clip marker, Pro Edit Menu (bands and markers hidden), Follow camera edit (setup cut: band dim,
    that marker not drawn), against the retail frames where they exist. Not verified: the dimmed-button alpha during playback
    (retail looks a little fainter, but compression and different backgrounds make it unmeasurable; the movie script sets it
    in both); the edit timeline and camera views against retail (no capture).
- Open: not exercised by the runs: advanced (soft key) cameras, key re-edit, frame step, the marker-limit popup. TU3's
  builder also wraps on width only in multiline fields while the port wraps on wordWrap (left as is; not a Replay Editor
  change). The scripted ride does not repeat exactly between real-time runs, so captures of one place cannot be repeated on
  demand.

## 7. The replay folder (Community Edition, 2026-11-24)

The user: the Replay Editor "is gonna be basically overhauled in the community edition as its straight ass, you cant even
keyframe properly", so its code is a folder of its own, `replay/` next to `online/` and `modding/`, laid out for that rebuild.
Four pieces, each its own library (`replay/CMakeLists.txt`), namespace `skate3::replay`:

| piece | library | what | used by |
| --- | --- | --- | --- |
| `replay/take` | `skate3_replay_take` | THE TAKE, the keyframe model: ICELITE channels (`Channel<Key, Selectors>`: intervals between keys over the take parameter 0..1, hard cuts, `insert` / `harden` / `remove_boundary`, the Hermite / Catmull-Rom curves of section 3), the keys (camera, time, shake, colour), `Take`, the spaces and avatars (`to_world` / `to_space`), `evaluate_camera`, `lens_fov_degrees`. No game, movie or renderer code. | the editor; the trick guide (`assets/trick_guide`: the retail game's own ICE takes are read into the same channels, so `skate3_assets` links it) |
| `replay/capture` | `skate3_replay_capture` (headers) | THE CAPTURE: `Recorder` (TU3 DataSysMan: one `Sample` of the presentation per sim tick, 5400 kept, its own clock across resets), the packed living-world actors, the `Extra` records, `math` (the blends of section 2) | the editor; the career's highlight reels (`main.cpp` `reel_sample`); the living world (`main.cpp` `LivingWorldReplay`) |
| `replay/editor` | `skate3_replay_editor` | the retail editor: `EditorScreen` / `HelpScreen` (the movie, its natives, the pad, the ICELITE controller that edits the take), `load_shake_takes`, `editor_camera` (a take's camera as the renderer's camera), and `EditorHost` (the editor in a running game: the recording, the screens, each editor frame) | the pause host (`viewer/examples/pause_menu_host.hpp` keeps what is its own: loading the movies, the pause stack, Back's refusals) |
| `replay/demo` | `skate3_replay_demo` | demo files (`demo_file`: `.s3demo` v1 text / v2 binary + LZMS), the run's history (`History`: every tick since the load, F9 / F10 clips), the video writer (`video_writer`: Media Foundation / ffmpeg, sound), the export settings (`render_settings`) | the game (`main.cpp`: recording ticks, playback, verify, render) |

The tests moved with them (`replay/tests`: `replay_recorder_tests`, `demo_file_tests`, `video_writer_tests`,
`demo_render_settings_tests`, same ctest names). Online play shares none of it: the per-tick frames players send each other are
the Skate 2 Rust port's own replay frames (`online/include/skate3/online/frames.hpp`, built from the drawn skater in
`tools/deck_viewer/online_play.hpp` `send_local`), already a piece of their own in `online/`, unchanged.

What stays outside, and why: the renderer's half of the editor's look (`DebugViewer::ReplayLook` / `set_replay_look`, the colour
grade passes in `viewer/src/debug_viewer.cpp`: drawing, not editing; the editor decides the look per frame in `EditorHost::frame`);
the call sites in `main.cpp` (the capture after each tick's pose, the reel scenes, the living world's `Extra`, the history's
header (it reads the game's state), the ticks fed to and from demo files, the render loop) and in `pause_menu_host.hpp` (thin
forwarders: `replay_capture`, `replay_frame`, `replay_editor()`).

### Where keyframing goes (not built: the user's rebuild)

- `replay/take` is the keyframe model, so a real keyframe system replaces or grows it: per-property tracks with keys at any time
  (not bound to TU3's one interval = two keys structure), each key with its own interpolation (step / linear / ease / Bezier
  handles), keys added, moved and deleted on their own, camera position / target / roll / FOV / speed / effects as separate
  tracks. Keep a way in for the retail takes: the trick guide's ICE tracks are `Channel`s, so a converter from `Channel` to the
  new tracks (or `Channel` kept as one track kind) keeps the trick guide working.
- The editor UI (`replay/editor`) is the retail movie today (`EditorScreen` drives `replay_editor2/3` and edits a `Take` through
  ICELITE's controller rules). A new editor is a new screen beside it working on the new take; `EditorHost::frame` is the seam:
  it asks the screen for the camera at the playhead (`camera_pose`, `resolve_collision`) and draws the capture's sample there.
- Nothing in the capture or the demo pieces depends on the take: the playhead is a time into the recording (`Recorder::sample`),
  and a clip's frames (the presentation track of step 4) are capture samples. A keyframed camera over a demo clip needs only
  the clip's samples (the avatars: the skater's hips, the game camera) at a time.
- `editor_camera` (take camera -> renderer camera, the shake takes) is where a new camera model meets the renderer.

### Community Edition camera keys (2026-11-26)

Camera picker confirmation is scoped to the active clip. Before the first advanced key of a different camera type is inserted, the editor converts the clip as a whole. Both intervals sharing the key then interpret the same camera data. The picker highlights the current clip's camera and confirms a change that would discard authored camera data. Returning to the same advanced camera preserves the earlier keys.

Marker selection uses half a source frame at 30 Hz. Adjacent keys can be one frame apart, with allowance for rounding the stored u16 positions. The editor snaps to stored key and cut boundaries after placement. In the edit timeline, right stick left or right steps one source frame. The triggers still scrub. These are Community Edition input and authoring choices.

### Community Edition: lens, roll / pitch, the trimmed timeline, saved replays (2026-11-30, HOST)

User: "good fishey (no limit on zoom basically) bottom limit 10", "pitch and roll", "trip clips with shifting timeline", "save
replay files", then "all those things i said were for the non advanced editor", "the trim is not the normal one, make it so when
it trims it shrinks the timeline, while you at it make the length thing actually report the length of the clip with seconds".
All HOST (the retail rules are kept where these do not reach); branch `replay-editor-rework`.

- Zoom (D-pad left / right while a camera is edited): 10 mm up to effectively unlimited (`kReplayLensMin` / `kReplayLensMax`,
  Drifty's 3b0f6bb1 on main; the retail editor's UpdateCameraZoom 0x82C80B48 stops at 24..75). Half steps under 24 mm, steps
  growing with the lens past 48 mm. Under 24 mm the
  lens turns into a fisheye, all of it at 10 mm (`lens_fisheye`, editor_host.hpp): the frame is rendered wider and bent back by
  the replay_fx pass (the same lens as the Advanced Editor's Fisheye, research/REPLAY_STUDIO.md section 1 round 5: the vertical
  field kept, black past 82 degrees off the middle, so 10 mm is a round-edged fisheye). The edit bar's "Zoom N mm" shows it.
  Render Video of the take does the same (main.cpp: a Game clip with its own lens / roll / pitch now goes through the take too).
  2026-12-18 (user: "make it so the black area around this is togglable also, the rendering of the character looks low res"): the
  menu's "Fisheye Border: On / Off" row (HOST, after HUD; Render Video gets --render-fisheye-border-off). Off is a full-frame
  fisheye: the field narrowed until the frame's corners are 70 degrees off the middle (camera_rig.hpp full_frame_half), no black.
  The blur was the bend: at 10 mm the one rectilinear picture is rendered wide enough for 82 degrees, so its middle is stretched
  3.4x (border on; 1/(h/t), h = 1.01 rad, t = tan(the rendered half field) = 3.46). Now a frame whose middle is stretched past
  1.25x is drawn at twice the size (DebugViewer lens_supersample, FrameParams::replay_fx.supersample; at most the 200% scale,
  an 8K picture at most): 1.7x left with the border, about 1.1x without. A video frame drawn at twice its size is halved again
  before it is written.
- 2026-12-20 (user: "add back the original 10mm camera in replay not the current one but have the one in the game now be a
  toggle called other fisheye"): the fisheye above is now the menu's "Other Fisheye: On / Off" row (HOST, after HUD, default
  Off; Render Video gets --render-other-fisheye; Fisheye Border shows only while it is On). Off is retail's lens, from TU3's own
  code: ICELITEUserChannelLens::UpdateFrameEnd 0x82684C68 clamps element 9 LENS_LENGTH to 10..500 mm and turns it into the
  vertical FOV 2 atan(15.960001 / lens) and nothing else (take.cpp `lens_fov_degrees`). The editor's post-effect set 4414 has
  the fisheye bits 0x20 / 0x1000, but 0x827F50B0 has no branch for them, so the editor draws set 286's passes
  (research/REPLAY_EDITOR_SKATE_CREATE.md "Effect set"; DebugViewer's replay look keeps no lens pass; Game Settings > Cameraman
  still adds its lens over it, as in play). So
  10 mm is a plain perspective of 115.8 degrees vertical (24 mm: 67.2), straight lines kept, no black edge. Retail's normal
  editor only zooms 24..75 (UpdateCameraZoom), so 10..24 mm is reached by the CE zoom range; the picture there is still what
  TU3's lens element draws for that value.
- Roll: LB / RB held while a camera is edited (any kind): the key's DUTCH, 22.5 degrees a second, +-180. Pitch: LT / RT held:
  Follow / Tripod / Game the point looked at up / down about the eye (LOOK_Z, up to +-80 degrees, past the D-pad's +-1 m look
  height); Free its own tilt (as the R stick). Both buttons do nothing in TU3's camera edit modes (ReceiveInput: Start, A).
  Not in the retail help pages.
- The timeline bar shows the trim alone: after LB + sticks move the heads, the bar is the trimmed clip (mReplayIn at its left
  end, mReplayOut at its right, the bands and markers spread over it); while LB is held it shows the whole take again, so the
  heads can grow back. `view_from` / `view_to` / `shown`: GetPlayheadPosition, GetCursorPosition, GetFrameCount,
  Get{Start,End}HeadPosition and the CustomTimeline draw are on that part; `place_heads` re-places the In / Out heads (the movie
  takes them from the playhead, so it is put on each head in turn) when LB is pressed / let go and when a saved take opens.
- "Estimated Video Length": the trimmed clip's playing time with its slow motion, in seconds ("6.77 seconds"; TU3 shows the
  rounded whole seconds alone). `footage_seconds` (whole, for IsEncodedLengthValid <= 60) is unchanged.
- Save Replay / Load Replay (the editor menu, after Advanced Editor): .s3replay files with the ride, this take (take.txt) and the
  Advanced Editor's edit; Load Replay reopens one with its take (heads, cameras) as the edit timeline. Section 6 "saved replays".
- Name Replay (2026-12-19, user: "being able to name replays like you can demos"): Save Replay writes replay-<date>_<time>.s3replay,
  then "Name Replay" opens over the editor on that name (popup/sk8popup's keyboard stand-in, as Rename Demo; EditorScreen::name_popup).
  A / Enter renames the file to the name typed (History::clean_name; a name another replay has is refused), B / Esc keeps the date
  name; the saved line shows after, with the file's name. The editor reads the pad itself: its pad branch gives the entry A / B,
  main.cpp gives it Enter / Esc (PauseMenuHost::replay_name_input). The Advanced Editor's Ctrl+S is unchanged (no prompt).

## 8. Where the editor opens: online free skate too (Community Edition, 2026-12-11)

User: "Replay editor doesn't exiat in freeplay, it shouldn't exist anywhere else online but in a freeskate U can go on replay editor".
- TU3's crossbar tables (read at run time; `SKATE3_CROSSBAR_ROWS=1` logs each mode's table once, `CROSSBAR_TABLE <mode>: [tab] rows`, and
  the rows of every crossbar opened, `CROSSBAR_ROWS`): Create > ReplayEditor is in Career, CareerPark, FreePlay, FreePlayPark,
  FreeSkateRestricted, #Party Play and **ONLINE_FREESKATE**; ONLINE_CHALLENGE has no Create tab. Offline Free Play had it already.
- The port had the row off in every online mode (`CrossbarMenuModel::online_row_enabled`, since 2026-11-15), which also hid online free
  skate's Create tab. GitHub main built the same thing the same day (c951cd1e, the "Free Play and online" bullet in section 2); merged
  2026-12-12 as one rule: the row and Back work in ONLINE_FREESKATE only, with Mods > Other "Online Replay Editor" on and no round loading
  or running (`online_row_enabled`, `back_replay_refusal`). The game is held under the editor and `Session::set_held_still` resends the
  last sample.
- A round loading while the editor is open (a free skate that becomes a challenge): main.cpp closes it first
  (`PauseMenuHost::close_replay_editor`, "REPLAY_EDITOR closed by the game"). CE's own `EditorHost::request_exit` went in the merge.
- Checked (local 0.3.7 server, one client, `--online-join`): ONLINE_FREESKATE's rows `[multiplayer] OnlineChallengeMap HostOptions
  PlayerList MyCareerTeam QuitSession [create] ReplayEditor [learn] TrickGuide(off) OnScreenHelp [options] ...`; pause, right, A:
  `FE push ReplayEditor`, the session on to a clean shutdown. Not run: the round-loading exit (no free skate session starts a round on
  the test server), the editor's own quit online by hand.
