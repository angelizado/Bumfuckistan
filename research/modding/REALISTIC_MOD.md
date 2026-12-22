# Realistic Mod: design, hooks and measurements (2026-12-03, branch `realistic-mod`)

User, 2026-12-03 (through the CE main session): "make a full skatexl mod style physics sliders including manual catch, grind
maginitisation animation speed controller with the ability to set it so that the speed of the flick effects, have all this packed into a
new mod called realistic mod", "add anything else as a toggle or slider you think could make the game more realistic towards a sxl style
game but keep the flickit system no 2 analog stick bullshit". Players' page: docs/MODDING.md "Realistic Mod". Everything here is HOST.

## Shape

- `include/skate3/realistic_tuning.hpp`: `RealisticTuning`, every default the stock game, `on` false = stock whatever the fields say.
  Its text form (`to_text` / `from_text`): `off`, or `on` plus the fields that differ from stock as `key=<8 hex digits of the float>`.
- `modding/src/realistic_mod.cpp` + `builtin_mods.cpp` `RealisticMod`: the page (Game Settings > Mods > Realistic Mod: Physics, Tricks &
  Catch, Grinds, Assists, Camera, Presets), the saved values (`local/mod-data/realistic-mod/storage.txt`), the request
  (`modding::realistic_request()`). Off by default (`realistic_mod = off` in config.ini).
- `tools/deck_viewer/main.cpp` `realistic_sync` (before every tick, at the top of `control_tick`) decides the tuning the tick runs with
  (`realistic_now`) and `realistic_apply` puts it into the player's objects, each value from a stock copy:
  - live play: the mod's request (or the `--realistic` test switch); **online: stock, unless the game's host allows custom
    physics** (signed in but not in a game: stock). Each client simulates only its own skater and sends poses (research/ONLINE.md),
    so the host decides whether tuned skaters may play: Host Actions > Allow Custom Physics sends the Rust port server's challenge
    option `CUSTOM_PHYSICS` (3), which the server tells every member and later joiners (`Session::custom_physics`; research/ONLINE.md
    "Custom Physics"). User 2026-12-21: "add a host option where people can allow custom physics ... so people that want to play
    with realistic mod on online can but host has to allow it".
  - **Party Play: always stock** (user 2026-12-21, asked whether the mod should keep running there: "Stock in Party Play"): its
    Difficulty sets Easy / Normal / Hardcore for the whole party (`party->running()` in `realistic_sync`).
  - a played demo / TAS run: the file's `set realistic <text>` (no line = stock: an old demo or one made without the mod) and its
    `set realistic_changes <tick>=<text>|...`, each change before its tick. The PC's own mod is never read in a playback.
  - a change in live play (a row moved in the pause menu) is applied before the next tick and added to the history's header
    (`History::set_setting`), so every clip (F9 / F10, the Replay Editor's Validate / Render) that crosses it plays back with it. Nothing
    is marked unverifiable for it.
  - a new TAS run pins the tuning it starts with (`set realistic`, no changes): the sealed core stores the start text as it is.
- Reda, the Party Play ghosts, the living world and the `*_vs_rust` tests never see it: the hooks are setters on the player's
  `DeckLab`, `GraphSkater`, `CameraRig`, `PhysicsAirTrajectory` and copies of settings main.cpp owns; no shared kernel changed its maths.

## Hooks (stock = the stock value / arithmetic, untouched)

| Setting | Where | What it scales |
| --- | --- | --- |
| Gravity | `DeckLab::set_realistic` (simulation words 36..38 for the board and skater bodies; external bodies keep the stock words), `PhysicsAirTrajectory::set_gravity_scale` (the COM trajectory's 822F8B40), main.cpp Processed2648 (`realistic_gravity_y`) and the profile gravity the foot plant / wipeout predictions read | the world's pull on the player. The pop kernel (82D93618) computes its speed from g and its target height, so heavier gravity keeps the pop height and shortens the air time |
| Pop Height | `DeckLab::launch_jump`: the jump velocity's component along the filtered ground normal (Processed576) x sqrt(pop), before main.cpp reads the jump (the selector's launch uses it) | the rise an ollie / nollie adds (x pop). A first version scaled v_jump - v_deck: the ollie animation already lifts the deck at ~2.25 m/s when the jump event fires, so pop x2 gave only x1.2 |
| Push Strength | ground settings `propulsion.mode_speed_changes` (MaxPushDVStart / End) | a push's speed gain per tick |
| Top Speed | `propulsion.maximum_pushable_speed` (MaxPushableSpeed) | the speed pushes stop adding to |
| Rolling Friction | `speed.surface_friction` (FrictionVsSpeedNew) and `no_input_friction` curves (y x) | how fast the board slows while rolling |
| Carve Response | GraphSkater steering `general_scalar` (both copies) | the truck tilt for a stick angle |
| Air Spin Speed | the graph's `AirReckoningSettings::host_spin_scale`: x Reckoning1572 (the spin speed the air states turn the heading by, after BodySpin's dynamics) | how fast the body (and the board with it) spins in the air. A first version scaled MaxSpinSpeed: no effect on a left-stick spin, which BodySpin drives from the processed stick (`physical_body_spin`) |
| Board Weight | trick clip rate / weight | heavier board, slower flips |
| Landing Tolerance | the player's wipeout `bad_landing_scale` per mode (below 100 %: the bad-landing check runs in every mode) and `max_deck_error` | the landing angle / impact / deck error a landing may have |
| Powerslide Friction | SlideStock `materials` (the surface's WheelStaticFriction / WheelDynamicFriction that SlideGround puts on the four wheels, 82D3A900) and `speed_to_force` (Powerslide_SpeedToForce), every surface | how hard a powerslide brakes. A first version scaled only Powerslide_SpeedToForce: no change in the slide's speed loss (the wheels' contact friction does the braking) |
| Manual Wobble | the player's ground settings `manual_.procedural_noise_scale` and `animation_noise_scale` (physics_manual ProceduralNoiseScalar / AnimationNoiseScalar) | the manual's own wobble around the stick's target angle (the PID still drives to it) |
| Trick Speed | `SkaterAnimation::host_trick_rate`: the clip clock x rate while IsDoingTrick, set only in the air (PhysicsAir / KnownAir / grind trick 202) so the pop clip's jump event keeps TU3's timing | the flip / trick animation, the board's flip with it (the hook drive follows the animated board) |
| Flick Sets Trick Speed | GraphSkater: the right-stick gesture's GestureSpeed (Flick-It's strength, 82696B18: ticks per pattern point, 1 at 1.75 or less, 0 at 4.4 or more; Hardcore 1.5 / 3.0), kept from the flick that started the trick; rate x clamp(1 + sensitivity (0.75 strength - 0.6), 0.25, 2) | a full-speed flick x1.15, half x0.78, the slowest x0.4 (sensitivity 100 %). A first version timed the stick from the centre; a fast down-then-up flick can skip the centre between two 60 Hz samples, so it read slow |
| Manual Catch | `MotionHost::host_manual_catch` (motion conditions.cpp TimeToLand) | see below |
| Grind Magnetism | `grind_lock_distance` (GrindLockDist), GrindAirAdjust reach (MaxDist*, AngleYAssist*, MaxOffset*, MaxAngleDelta) | how far the trajectory locks onto a grind and how far the air assist pulls the board onto it |
| Auto Revert (off) | ground settings `straighten_.strength` = 0 | the board is no longer turned back to the travel direction by itself |
| Air Auto-Align (off) | KnownAir `host_auto_heading` = false | no automatic spin of the body to line up with the landing |
| Grind Air Assist (off) | GrindAirAdjust reach 0 | no in-air steering onto the grind the trajectory found |
| Auto Push (off) | `auto_push_enabled` = false | Easy's automatic push |
| Camera Height / Distance / FOV | `CameraRig::set_host_framing` (elevation angle and look-at height, PositionDistance), the FOV as scaled_fov does | the follow camera |

## Presets (2026-12-03, user: "Does the mod support preset files, if not it should add that then just based off your knowledge aim to make a realistic base setting and have a preset that's skate 3s default both built in")

- Built in: **Realistic** (the mod's base: `RealisticMod::start` falls back to it for every value the player has not saved) and
  **Skate 3 Default** (every value stock, the mod on). The earlier Skater XL / Realistic Lite / Heavy / Floaty presets were dropped for
  these two. A third, **Krinsher Realistic** (2026-12-04), is his own Realistic set: "Krinsher's values" below.
- The Realistic values and why (real skating against the measured Skate 3 numbers above): pop 75 % + gravity 110 % (an ollie of
  ~0.72 m over ~0.6 s instead of 0.96 m over 0.73 s), push 80 %, top speed 85 % (~7.2 m/s pushed), rolling friction 70 %, carve 115 %,
  air spin 80 %, landing tolerance 80 %, powerslide 90 %, manual wobble 130 %, Flick Sets Trick Speed and Manual Catch on, grind
  magnetism 60 % (air assist kept), auto revert and auto push off, air auto-align kept on (Skate 3's left-stick spin is coarse: off,
  most spin landings bailed), camera height 80 %, distance 90 %, FOV 110 %. Measured: see "Realistic base" below.
- Preset files: `<mod data>/presets/<name>.txt` (`realistic_preset_text` / `realistic_preset_parse`, modding/src/realistic_mod.cpp):
  `format 1`, `name`, every float as a percentage of stock, every switch on / off; `key = value` or tabs; a key left out = stock; an
  unknown key is reported (a newer build's). The page: Save New Preset (the game's text entry popup, as Graphics Overhaul's), Saved
  Preset, Load Preset; the folder is read at the mod's start and after a save. ctest mods_builtin drives all three through the Mods
  movie (a file dropped in the folder, Load, Save) and round-trips the text.

## The settings window (2026-12-03, user: "For that I think a custom UI popup would be better like the advanced replay editor or tas tool, rework it, add a save and load button too")

- tools/deck_viewer/realistic_screen.{hpp,cpp}: a panel on the right of the screen drawn with the Advanced Editor's kit (replay/studio
  ui.hpp: Canvas + mouse Input, the front end's Futura font, the TAS tools' colours). The game keeps running under it (the pad skates,
  the mouse sets values: a change is felt at once). Header On / Off (ModManager::set_enabled) and close box; tabs Physics / Tricks /
  Grinds / Assists / Camera (the page's values, ranges and steps); sliders (drag; the wheel a step; right click or double click = 100 %,
  the mark on the track; orange when not stock), switches; Presets: built-ins + saved files (the matching one "current"), a name box
  (assets::TextEdit, the window's text queue while typing), Load / Save (named, or over the picked saved preset; "exists" turns the
  button into Replace) / Delete (asked first) / Folder; the footer shows the hovered row's hint or a message.
- It reaches the mod through modding::realistic_control() (realistic_mod.hpp), filled by RealisticMod::offer_control() in start() and
  emptied in stop(): settings, set(tuning, save) (a drag applies every frame and saves when let go), saved_presets, save_preset(name,
  replace), load_preset, delete_preset, presets_folder, open_requested.
- main.cpp: F12 toggles it (F1 / F3 / F8 were taken); the mod page's Open Settings Window sets open_requested and the game closes the
  pause menu (PauseMenuHost::toggle once, guarded by holds_game(): a second toggle during the outro would reopen the crossbar) and opens
  it. Hidden while a menu, the Replay Editor or the TAS editor is up; the cursor is shown and free while it is open (MouseLock
  menu_mouse); drawn after the TAS screen through PauseMenuHost::host_overlay. Keys read: Esc, Enter, Ctrl+S; typing takes the text queue.
- The page: Open Settings Window, Pad Settings (the list pages for a pad without a mouse), notes.
- Test hook `--realistic-window "F:open;F:tap=tab:1;F:move=x,y;F:tap=name;F:type=TEXT;F:key=RETURN;..."` (frames from the window's first);
  `tap=` clicks a named place (test_rect). ctest realistic_screen (22 checks: drag saved on release, wheel, right click, a switch, tabs,
  Load, Save / Replace / Delete, Off / Switch On, Esc, the close box); mods_builtin drives the page (Open Settings Window sets
  open_requested; Pad Settings > Physics / Presets as before).

## Krinsher's tunables (2026-12-03, user: "this was a realistic mod a dude names krinsher make sure you credit him in the readme for his work add all his sliders and toggles in tunables ... only use this for names")

Source: Krinsher's Cheat Engine table *Reflipped* (Krinsher & matt), made for the PS3 game under a very old RPCS3. Only the NAMES of the
Tunables group's entries and the stock numbers written in them were used (his addresses are for that build; his scripts were not read).
Each name was traced to the port (five read-only traces, session notes `ce-realistic-tools\krinsher_trace_A..E.md`, by number match
against the db.big attribute dumps and the port's literals, then by meaning). Credit: README.md "Credits", docs/MODDING.md
"Krinsher's Tunables", the settings window's Tunables header, the pad page.

Storage: `RealisticTuning::tunes` (one float each, stock = the TU3 value), the list `include/skate3/realistic_tunables.inc` (X-macro:
key, window group, his sub-group, his name, switch, stock, range, step, physics, hint). Text form `k.<key>=<hex bits>` (demo header,
settings events); mod storage and preset files `k.<key>` with the game's number, only when changed. The hooks read `tune_ratio`
(value / stock: 1 when off or untouched) or the value itself; every hook keeps TU3's arithmetic when its tunable is stock.

| His name (stock) | In the port | Hook |
| --- | --- | --- |
| General pop height (-2) | the ollie kernel's -2 in sqrt(-2 g dh) (82D93618, a private-kernel literal) | x the pop rise, like Pop Height (`DeckLab::set_realistic` pop) |
| High / Low / Manual pop height (1.71 / 1.71 Easy / 1.53 Easy) | physics_mode +72 JumpMaxHeight / +68 JumpMinHeight / +64 (out of a manual): the body centre's target height | main.cpp `realistic_jump` on the player's `jump_inputs` copy |
| Board/Lip, Grind/blunt, Tail/Nose pop out (2.61 / 2.5 / 2.61) | physics_mode grind jump pairs by jump group (boardslide / 50-50, 5-0, blunt / tip slides) | `RuntimeSettings::HostTuning::pop_out[group]` |
| Side Ollie Force (0.2) | physics_jump JumpAdjustXFactor (cache word 1692) | `realistic_jump` |
| Footplant Damage (10) | physics_footplantmanager +0x104, the descending speed that bails a footplant | `plants->footplant.settings.max_descending_speed` |
| Footplant Forever (2) | physics_footplantmanager +0x10C release outward speed (the only 2; guess) | `release_outward_speed` |
| Footplant/No Comply Speed (1.92) | CalcBonelessJump 82D4CC18's forward floor literal | `BonelessSettings::host_forward_floor` |
| No Comply Pop (3) | the boneless curve 0 (up to 3 m/s) | its y points x ratio |
| Hippy Jump Fall Damage (11.5) | physics_wipeout MaxSpeedLandingOnBoard | the player's `landing_runtime.settings.maximum_landing_speed` |
| Hippy Jump Height (19.6) | Toolkit_CalcHippyJumpVel 82D79F00's 2 g | `hippy_jump::Input::two_g` via `landing_runtime.host_hippy_two_g` |
| Grind friction 1 / 2 (x) | the grind friction 82D3FD88: FrictionVsTime / the ops' strengths (no stock in his names; two factors of one force) | `HostTuning::friction_time` / `friction` |
| Pinch amount (40) | forces::pin (-40 along the rail normal, drop-ins) | `HostTuning::pin` |
| 5050 Center Force (800) | the Align op's lateral spring (800 50-50, 3000 5-0 / backslash, in step) | `HostTuning::centre` |
| Exit Grind Manually Height (125) | release_force's lift (leaving without a pop) | `HostTuning::release_lift` |
| FS / BS Grind Spin speed (0.5) | the grind twist fade's max step (anim_motion grind_twist), by the step's sign (positive = FS: not checked in game) | `FadeSettings::host_positive_step / negative_step` |
| BS Spin speed after grind (x) | no grind-only value: the air spin after a grind, backside by the BodySpin channel rule (spin turned for the stance < 0) | graph `host_spin_scale` while `realistic_after_grind` |
| Grind/Slide Lock-In force (10) | slide_control's inward pulls (10, 201 preparing a jump) | `SlideInput::inward_scale` |
| Foot pressure force (600) | truck_compensation (-600 x pitch, 50-50 / 5-0) | `HostTuning::foot_pressure` |
| General friction slow / medium (x) | the rolling drag (FrictionVsSpeedNew) below / from 5 m/s (no stock in his names) | `SpeedModelSettings::host_friction` |
| Ditch friction slow / medium (x) | the same on steep ground (normal y < 0.94, ~20 deg): no "ditch" value exists in TU3 (guess) | `host_steep_friction` |
| Auto/Manual Pumping force (x) | UnintentionalPumpScalar (automatic) and PumpEffectFactor 18 (the graph's manual pump) | ground settings + graph `pumping_mode` |
| Fall damage (11.2) | physics_wipeout Wipeout_AirMaxSpeedIntoGround | `wipeout->s.requests.air.max_landing_speed` |
| Push force (1.5) / Push top speed (8.5) | MaxPushDVStart / End, MaxPushableSpeed (the Push Strength / Top Speed percentages' values) | `realistic_ground`, multiplied with the percentages |
| Spin speed (x) | the air body spin (Air Spin Speed's value) | graph `host_spin_scale` x |
| Landing helper (0.01) | physics_landingondeck BodySpinDeltaAuto (the rider turning to land on the deck; one of several 0.01s: guess) | `landing_runtime.settings.automatic_delta` |
| Back/Frontflips speed (5) | physics_reckoning FlipMaxSpeed | graph `air_settings.body_flip.maximum_speed` |
| Ramp/Grind Magnet (0.01745) | the degrees-to-radians word the trajectory cones use (0x3C8EFA35) | `SelectorSettings::host_cone_scale` (the player's runtime; not the global constant) |
| General Vert/Pump Force (0.25) / Gravity (9.8) | physics_speed_conservation GeneralAmount / Gravity (its cap 7 in step) | `realistic_ground` |
| Gravity (-9.8) | the world gravity (the Gravity percentage's) | `realistic_gravity_k` x |
| Gravity 2 (-9.8) | the off-board skater's gravity (owner gravity) | `offboard->gravity` |
| Bail Gravity/Object Gravity (-9.8) | the lab bodies' gravity while the player is in state 300 | `realistic_bailing` in `realistic_gravity_k` |
| Hippy Jump Gravity (-9.8) | the hippy trajectory's gravity (landing_deck GRAVITY) | `Entry::host_gravity_k` |
| Jumping Gravity (-9.8) | the gravity of the off-board air a launch from the ground starts | `Owner::host_jump_gravity_k` / `air_gravity()` |
| Jump Height (19.6) | air_launch::jump's 2 g x physics_biped JumpHeight 0.9 | `air_launch.jump_height` x ratio |
| Jump Forward Amount (1) | physics_biped JumpSpeedScalar (0.8; his 1 = a multiplier) | `air_launch.jump_speed_scalar` x |
| Jog Speed (6) / Run Speed (10) | the SpeedVsInput / sprint curves (his numbers as the ratio's base; the curves were not read) | curve y x ratio |
| Infinite Sprint | sprint without the button | `movement_intent::Settings::host_always_sprint` |
| Sprint Timer (4) | the sprint blend's time cap (header word) | `sprint_time_cap` x |
| Writhe On Ground (+ Amount 0.5) | roll_on_ground on every pose / RollingOnGroundTorqueVelScalar (his 0.2 matched nothing) | the profiles |
| Remove Ragdoll Alignment / 2 | the air alignment (TorqueDistScalar, horizontal alignment) / the ground alignment torque | `torque_distance = 0`, `host_no_horizontal`; `ground_align_torque = 0` |
| Falling Spin Speed Forward And Backward (-3) / Falling Spin Speed (0.25) | free_fall forward_spin / TorqueVelScalar | profile 0 |
| Remove Ragdoll forces | no profile / air / ground control (the below-surface push kept) | `StockSettings::host_no_forces` |
| Upper / Mid / Lower Body Friction (0.9) | FrictionRagdoll(Head) by part: upper = head, hands, arms (1, 3-5, 7-9), legs 15-22, the rest mid | `host_friction`, at the next bail's set-up |
| Tweak Speed Up & Down / Left And Right (0.05) | anim_wipeout blend_gesture_y / x | graph motion settings |
| Head And Arms / Legs Rebound Amount (0) | RestitutionRagdoll(Head) by part | `host_restitution` |
| Ragdoll Damping (x) | the settling drag (set_wipeout_drag) | `host_drag_scale` |
| Ragdoll Muscle Stiffness (1) | DriveStrengthLocal / RootLocal | `drives.strength` x |
| Tweak Damping Amount (1.5) | TimeToRemoveDrives (the only 1.5; guess) | `weights.remove_drives_time` |
| Self Preservation Damping Amount (0.1) | DynamicDriveWeightVelCollision (one of several 0.1s; guess) | `weights.collision_step` |
| Bail timer (3.5) | TeleportMinTimeForAutoReset (and the settled 2.5 in step) | `recovery.minimum_time` x |
| Bone Breaking Multiplier (0.75) | scoring_wipeouts +0xBFC | `BailDamage::set_host_damage_scale` |
| Disable Bone Breaking Slowmo | the broken-bone camera shot (Hall of Meat mode) | `hom_camera_slowmo` |
| Hall of Meat Bail Timer (20) | TeleportMaxTime | `recovery.maximum_time` |
| The five poses' Speed Cap / Backward / Forward Speed | DriftMaxSpeed / DriftFactorZ (Backward: a new pull-back factor, TU3 uses Z both ways) | `Profile::host_drift_backward` |
| Helicopter Spread Eagle (0) / Super Torpedo Spin (-4) | swan_dive / torpedo sideways_spin (his 0.25 for the helicopter matched no field: the spin itself, stock 0) | profiles 3 / 4 |
| Slow Fall Spread Eagle (1) / Slow Fall (0) | swan_dive / free_fall drift_drag | profiles 3 / 0 |
| Ollie North / South Speed Start / End, NoComply Speed Start / End, Landing Speed (x) | the PlayAnimation speed of clips by name (B_OLLIE_G / _A, B_NOLLIE_G / _A, B_NOCOMPLY_* (_A = end), BLEND_LAND / B_LAND*) | `PlaybackContext::host_play_rate` (the player's) |
| OffBoard Idle Speed / (Boardless) (x) | off-board clips named *idle* (board there / not) | same |
| Spin / Grind Shoulder Direction (1) | the BodySpin intent the shoulder channels follow / the grind twist's stick share | `SpinSettings::host_direction`, `fade.input_scale` |
| Stops Running (5) / Stops Running Fast, Start jogging speed (x) | BipedPhase::stop's x5 / the cadence thresholds run -> sprint, walk -> run | `host_stop_rate`, `host_thresholds` |
| Arms Windmill (x) | the low-air arm reach curve (inair_disttocog lo_air_arm_extend) | graph motion settings |
| Skate 2 Hall Of Meat Camera (Low / High) | CameraManager +972's forced camera (2 = unforced): hold Low / High | `s.camera_type` |
| Field of View (60) | the camera's field of view (60 = the CameraFrame default; the ratio on the tangent like the FOV percentage) | main.cpp after `scaled_fov` |
| Remove Very High Speed Camera Effects / Camera Shake Multiplier (x) / Shake Speed (0.5) | the speed shake (camera_shake AmplitudeMin / Max, FrequencyMin / Max 0.5) | `CameraRig::set_host_shake` |
| Far Cam (x) | the shot distance at speed (blended in from 10 to 20 m/s) | `set_host_shake` far |
| OffBoard Horizontal Speed (4.488) / Offboard Vertical Speed (x) | the orbit turn rate (pi / 0.7 literal) / FreeCamElevationSpeed | `set_host_orbit` / `set_host_shake` |
| Object dropper cam speed (x) | objectdropper camera yaw / pitch / zoom rates | `GodHand::host_camera_speed` |
| Remove Cameraman Fisheye Effect, Cameraman Fisheye (1) / Lens Distortion (0.9) / Lens FOV (0.72) | postfx/main's fisheye warp (Party Play intros, story photos; gameplay has none) | `look.fisheye`, `DebugViewer::set_host_lens` |
| Bloom (0.1) / Lens Flare (0.5) | post_fx/bloom medium / fine (the port draws no lens ghosts: "flare" = the fine glow) | `DebugViewer::set_host_bloom` |
| Saturation / Contrast (1) | no live-play grade in TU3: the Replay Editor's colour pass (not while the editor runs) | `set_replay_fx` each frame |
| Landing Particle Size (x) | the player's landeffect particles' size | `SkaterController::host_land_scale` |
| Back To Marker Speed (x) | the session marker's hold pace | `SessionMarker::host_speed` |
| Pedestrians (x) | the census scale (his 1.875 not found; x the Free Play setting) | `lw::System::host_ped_scale` |

Measured (hidden runs, Easy, University, `--realistic k.<key>=<value>`; session tools kt_batch*.txt / kt_analyze.py; RT lines carry the
skater's COM): mod off and mod on at all-stock values replay the stock exe's per-tick state hashes exactly (tu3_174137 620 ticks,
ride_ollie_kickflip 660: 0 different).

| Tunable(s) | Script | Stock | Tuned |
| --- | --- | --- | --- |
| High + Low pop height 2.4 | pop_flat | 68 air ticks, launch 5.37 m/s | 87 ticks, 7.08 m/s |
| General pop height -3 | pop_flat | 68, 5.37 m/s | 77, 6.17 m/s |
| Push force 3 + Push top speed 12 | push | top 8.50 m/s | 11.85 m/s |
| General friction slow + medium 0 | coast (hands off) | 7.88 -> 6.84 m/s (ticks 300-480) | 7.86 flat |
| Field of View 90 | coast | 66.7 deg | 89.2 deg |
| Spin speed 2 | spin180_16 | yaw -199.6 deg | -398.4 deg |
| Grind friction 2 x3 | rail1923 (50-50 on a handrail) | 8.54 -> 9.39 m/s over the grind | 8.54 -> 7.06 m/s |
| 5050 Center Force 0 + the three pop outs 6 | rail1923 | 79 grind ticks | 22 (the board leaves the rail) |
| No Comply Pop 6 + No Comply Speed 5 | boneless | launch 2.89 m/s up, no rise | 5.67 m/s, deck 1.34 m up |
| NoComply Speed Start 0.5 | boneless | B_FS_BONELESS_G 7 ticks | the trick and its ending change |
| Hippy Jump Height 40 / Hippy Jump Gravity -4 | hippy_jump | COM rise 0.42 m | 0.91 m / 1.22 m |
| Jump Height 40 / Jumping Gravity -4 | offboard_jump | COM rise 1.11 m | 2.16 m / 2.11 m |
| Jog Speed 12 + Run Speed 20 | offboard_jump | 6.07 m/s | 7.01 m/s |
| Infinite Sprint + Run Speed 20 | offboard_walk_remount | 6.13 m/s | 8.84 m/s |
| Footplant Damage 2 | footplant | rides out | bails at the plant |
| Fall damage 2 | pop_flat | lands | bails on landing |
| Bail timer 10 | footplant (Footplant Damage 2, nothing pressed) | reset after 277 ticks | still down at 312 (run's end) |
| Ollie North Speed Start 0.5 + Landing Speed 0.5 | ride_ollie_kickflip | B_OLLIE_G 9 ticks, BLEND_LAND 41 | 21, 84 |
| Ragdoll Muscle Stiffness 0 + Remove Ragdoll forces | footplant bail | reset after 277 ticks | 290, another path |
| Saturation 0 + Contrast 1.6 / Bloom 1 + Lens Flare 3 | a still at the spawn (screenshots) | saturation 70.7, brightness 146.2 | 0 (grey), 152.3 / 72.7, 148.8 (more glow) |

Not measured in a run (no scripted pad reaches them, or a look only; each is a plain value set on the player's own settings): the Hall
of Meat poses' drift (needs the Hall of Meat right-stick poses), Writhe, the alignment switches, the per-region friction / rebound,
Tweak Speed / Damping, Bone Breaking Multiplier, Exit Grind Manually Height (grind_rolloff no longer reaches its grind), Lock-In,
Foot pressure, the FS / BS split (which sign is frontside was not checked in game), BS Spin speed after grind, Back/Frontflips speed,
Landing helper, Ramp/Grind Magnet, the Animation group's other clips and shoulders, the camera shake / Far Cam / off-board camera /
dropper camera, the fisheye, Landing Particle Size, Back To Marker Speed, Pedestrians.

Left out (no value in this port, a readout, or already a game setting): Current speed and the Ground Detections times (readouts); his
enabling switches (Movement Speeds, Jog, B, Movement Speed); Online Mode / Online Pause and HUD (Career) (online pause, career HUD: CE
has no career; Game Settings > HUD); Replay L3 and the zoom limits 75 / 24 (CE unlocks the zoom, 10 mm to 100 m); the loading symbol
colours (the HUD Colours mod skips loading screens on purpose); Difficulty, Hall Of Meat Mode, Camera Angle (Game Settings); Object
dropper camera 1 / 2 (tuning ids, not values); Skate 2 Ragdoll (no ragdoll switch in TU3); Hall of Meat Brightness, Show Bones and the
bone colours, HOM Revisioned (the port draws the retail x-ray and screen effect since 2026-12-21,
ONLINE_HOM_DEATHRACE.md 9, without settings for them; Revisioned is his own pose set); Atmosphere (the
Graphics Overhaul's fog), Fix Neck Bug, Disable Xray / Xray Visibility (no x-ray fade in the port), Dynamic DOF / DOF Amount (TU3's
open world has no DOF pass), Water Normal Size (the port's water is a HOST shader).

## Krinsher's values (2026-12-04, user: "could you copy his like values over too yk")

His table keeps his values in its hotkeys: on almost every Tunables entry Ctrl+R "Set Value" writes his Realistic number (the
description says Realistic / Real / R) and Ctrl+N writes his Vanilla one; on a script entry Ctrl+R / Ctrl+N Activate or Deactivate it.
Three values come from scripts: Movement Speeds (Ctrl+R on) writes Run 8.5 and walk 1, his Jog script raises the walk to 5 while his
jog button is held ("Jogging Realistic" 4 is a hotkey of its own); "Remove Ragdoll Alignment" and its "2" are restore scripts
(Activate = the game's code back), so Ctrl+R switching them OFF is the alignment removed, and their off state also blanks the two
falling spin numbers (a NOP over -3 / 0.25). Read with `ct_hot.py` / `ct_scripts.py` (session notes `ce-realistic-tools\`: the
CheatEntry tree's `Hotkeys/Hotkey` Action / Value / Description / Keys, 17+82 = Ctrl+R, 17+78 = Ctrl+N, and the scripts); the table
saves no LastState values.

They are the built-in preset **Krinsher Realistic** (modding/src/realistic_mod.cpp; the percentage sliders stay 100 %). Rule: his
Realistic number as it is (`k`) where his Vanilla number is the port's stock or the same kind of number (a height, a speed, a
gravity); his change (`r`: the port's stock x Realistic / Vanilla) where the port's slider is a multiplier or a field his Vanilla
number does not match. The three pop heights are his heights as they are: they are the body centre's target heights, and the slider
holds Easy's (the target mode), so Easy pops to his 1.65 / 1.375 / 1.3 m.

| His name | Vanilla (Ctrl+N) | Realistic (Ctrl+R) | Port stock | Port value | How |
| --- | --- | --- | --- | --- | --- |
| General pop height | -2 | -1.25 | -2 | -1.25 | as is |
| High / Low / Manual pop height | 1.7 / 1.3 / 1.33 | 1.65 / 1.375 / 1.3 | 1.71 / 1.71 / 1.53 (Easy) | 1.65 / 1.375 / 1.3 | as is (heights) |
| Board/Lip, Grind/blunt, Tail/Nose pop out | 2.61 / 2.5 / 2.61 | 1.25 / 1.75 / 1.5 | same | 1.25 / 1.75 / 1.5 | as is |
| Side Ollie Force | 0.25 | 0 | 0.2 | 0 | as is |
| Footplant Damage, Footplant/No Comply Speed, No Comply Pop | 10, 1.92, 3 | 7.5, 1.5, 2.25 | same | 7.5, 1.5, 2.25 | as is |
| Hippy Jump Fall Damage, Hippy Jump Height | 11.5, 19.6 | 8, 13 | same | 8, 13 | as is |
| Grind friction 1 / 2 | 40 / 50 | 60 / 75 | 1 / 1 (x) | 1.5 / 1.5 | ratio |
| Pinch amount | 0.25 | 0.4 | 40 | 64 | ratio |
| 5050 Center Force | 400 | 300 | 800 | 600 | ratio |
| Exit Grind Manually Height | 125 | 250 | 125 | 250 | as is |
| FS / BS Grind Spin speed | 0.85 / -0.85 | 1 / -1 | 0.5 / 0.5 | 0.588 / 0.588 | ratio (the port's BS slider is the size) |
| Grind/Slide Lock-In force | 90 | 8 | 10 | 0.889 | ratio |
| Foot pressure force | 90 | 0.75 | 600 | 5 | ratio |
| General friction slow | 0 | 0.25 | 1 (x) | 1 | left stock: no change can be read from a Vanilla 0 |
| Auto/Manual Pumping force | 0.016 | 0.0135 | 1 (x) | 0.844 | ratio |
| Fall damage | 11.2 | 4.5 | 11.2 | 4.5 | as is |
| Push force / Push top speed | 0.6 / 8.5 | 0.4 / 15 | 1.5 / 8.5 | 1.0 / 15 | ratio / as is |
| Spin speed | 1 | 1.2 | 1 | 1.2 | as is |
| Landing helper | 0.018 | 0.025 | 0.01 | 0.0139 | ratio |
| Back/Frontflips speed | 5 | -4 | 5 | -4 | as is (range now -10..20): TU3's clamp with a negative maximum gives every active body flip -4 rad/s |
| Ramp/Grind Magnet, General Vert/Pump Force | 0.01745, 0.25 | 0.0065, 0 | same | 0.0065, 0 | as is |
| Gravity, Gravity 2, Bail / Hippy Jump / Jumping Gravity | -9.8 | -12.5 | -9.8 | -12.5 | as is |
| Jump Height, Jump Forward Amount | 19.6, 1 | 12.5, 1.4 | same | 12.5, 1.4 | as is |
| Jog Speed / Run Speed | 6 / 10 | walk 1, jog 4 / 8.5 (scripts) | 6 / 10 | 4 / 8.5 | Jog = his jog (no jog button here) |
| Infinite Sprint | off | on | off | on | switch |
| Writhe On Ground, Remove Ragdoll Alignment, ... 2, Remove Ragdoll forces | off | on | off | on | switches (alignment: see above) |
| Falling Spin Speed Forward And Backward / Falling Spin Speed | -3 / 0.25 | NOP (0) | -3 / 0.25 | 0 / 0 | as is |
| Upper / Mid / Lower Body Friction | 0.9 | 0.6 | 0.9 | 0.6 | as is (his group hotkey) |
| Tweak Speed Up & Down / Left And Right | 0.05 | 0.03 | 0.05 | 0.03 | as is (his group hotkey) |
| Head And Arms / Legs Rebound Amount | 0 | 0.02 | 0 | 0.02 | as is |
| Ragdoll Damping, Muscle Stiffness, Tweak Damping, Self Preservation | 1, 1, 1.5, 0.1 | 0.2, 1, 10, 0.04 | same | 0.2, 1, 10, 0.04 | as is |
| Bail timer | 3.5 | 9999 | 3.5 | 120 | stand-in (range now to 120): the reset comes at the Hall of Meat Bail Timer (wipeout.hpp: maximum_time forces it), 100 s in his set, either way |
| Bone Breaking Multiplier, Disable Bone Breaking Slowmo | 0.75, off | 1, on | same | 1, on | as is |
| Hall of Meat Bail Timer | 20 | 100 | 20 | 100 | as is |
| HOM Spread Eagle Backward / Forward, Slow Fall Spread Eagle, Super Torpedo Spin, HOM Cannon Ball Backward / Forward | 4 / 4, 1, -4, 3 / 3 | 0 | same | 0 | as is |
| Ollie North Speed Start | 1.2 | 0.75 | 1 (x) | 0.625 | ratio |
| Ollie North Speed End, Ollie South Speed Start / End, Landing Speed | 1 | 0.75 | 1 (x) | 0.75 | as is |
| Spin / Grind Shoulder Direction | 1 | -1 | 1 | -1 | as is |
| Stops Running / Stops Running Fast | 1 / 1 | 0.75 / 0.75 | 5 / 1 | 3.75 / 0.75 | ratio / as is |
| Arms Windmill | 1 | 2.5 | 1 | 2.5 | as is |
| Skate 2 Hall Of Meat Camera (Low, High) | off | on, on | off | on, on | switches (Low holds; his Ctrl+R also sets Camera Angle 0) |
| Remove Very High Speed Camera Effects, Remove Cameraman Fisheye Effect | off | on | off | on | switches |
| Camera Shake Multiplier / Shake Speed | 0.01 / 0.5 | 0.75 / 0.75 | 1 (x) / 0.5 | 5 / 0.75 | stand-in (x75, past the slider; the speed shake is off in his set) / as is |
| Offboard Vertical Speed | 1 | 1.25 | 1 (x) | 1.25 | as is |
| Saturation / Contrast | 1 / 1 | 0.6 / 1.4 | 1 / 1 | 0.6 / 1.4 | as is |
| Landing Particle Size | 0.8 | 0 | 1 (x) | 0 | ratio (0) |
| Back To Marker Speed | 0.2 | 0.25 | 1 (x) | 1.25 | ratio |
| Pedestrians | 1 | 18 | 1 (x) | 18 | as is (range now to 20; the census pool holds 40 at once) |

Not in his Ctrl+R set (left stock): Footplant Forever, General friction medium, the Ditch frictions, BS Spin speed after grind,
Vert/Pump Gravity, Sprint Timer, the Writhe amount, Helicopter, the speed caps, the Torpedo / Judo Kick / Gliding speeds, Slow Fall,
the NoComply and idle clip speeds, Start jogging speed, Field of View, Far Cam, OffBoard Horizontal Speed, the dropper camera speed,
the fisheye numbers, Bloom, Lens Flare. His Ctrl+R things with no row here (see "Left out" above): Skate 2 Ragdoll 0, Show Bones 0, the
Hall of Meat colours 1.1 / 0.9 / 0.9, HOM Revisioned, Atmosphere, Water Normal Size 0.5, the loading-symbol colours, Difficulty
Medium, Hall Of Meat Mode 1, Camera Angle 0, the Replay zoom 500 / 10 and Remove L3, Online Mode, HUD (Career), the dropper camera ids.

Measured (hidden, Easy, University, the pads of the tunables table above; `--realistic "preset=Krinsher Realistic"`, a test-switch
item that loads a built-in preset; session scratch kr_batch.txt, kt_analyze.py). Every run ends normally (no crash, no NaN):

| Script | Stock | Krinsher Realistic |
| --- | --- | --- |
| pop_flat | 68 air ticks, launch 5.37 m/s | 56 ticks, 3.14 m/s, lands |
| push | pushes stop at 8.50 m/s | 11.80 m/s (Push top speed 15; the pad ends before it), then the board hits an object at 11.7 m/s the stock run never reaches: a bail |
| coast | 8.46 m/s at most | 7.88 (Push force 1.0) |
| spin180_16, ride_ollie_kickflip | land (68 / 112 air ticks) | land (56 / 88) |
| rail1923 (handrail, the stock ollie) | grinds | no lock: the lower pop and the 0.0065 magnet (37 %) miss the rail, as with the Realistic base |
| hippy_jump | both hippy jumps back on the board | the first back on the board; the second, on a turn, ends on foot (hippy out) |
| offboard_jump | COM rise 1.11 m | 0.55 m (Jump Height 12.5, Jumping Gravity -12.5) |
| offboard_walk_remount | running 4.8 m/s (90th percentile) | 5.5 m/s (Infinite Sprint, Run 8.5) |
| footplant | rides out | bails at the plant (Footplant Damage 7.5) and is still down at the run's end, 315 ticks later (Bail timer) |
| clip_ride (1700 ticks) | 3 bails | 1 (in its last ticks) |

## Manual Catch: why this input

TU3's own kickflip graph (`MotionGraphIncludes/Tricks/T_Kickflip.xml`, read from the player's game) already keeps the board flipping
while the flick is held: Cyc1 -> Cyc2 (double) -> Cyc3 (triple) -> Quad, and the catch states OutN are entered when the hold intent
(`KickflipHold`, published while the stick stays at the flick's end) is gone OR `TimeToLand` is under 0.525 s (0.8 s from a double) OR
the body flips. The TimeToLand part is an automatic catch near the ground. Manual Catch removes only it: while the hold intent is set,
TimeToLand is false. So the catch is the stick going back to the centre (one stick, Flick-It), a held flick keeps the board spinning
(more flips, scored as doubles / triples by TU3's own states), and a board still flipping at touchdown is a landing on a flipping
board (the wipeout's deck-error check bails it). The other flips (varial, hardflip, 360 flip, shove-its) have no hold states in TU3's
graph: they catch as authored.

## Test switches (hidden runs)

- `--realistic "gravity=1.5,manual_catch=1"` (decimal values; `stock` = the mod on with every value stock; `preset=<built-in name>`
  loads a built-in preset, the items after it change it): the request for this run.
- `--realistic-later TICK "..."`: the request changes before that tick (a change mid-run, for the demo test).
- `--realistic-trace`: an `RT` line a tick (deck position, velocity, up / forward axes, angular velocity, state, trick rate, the last
  flick's ticks, the MotionGraph tree) and an `RTC` line a frame (camera distance / height over the deck, FOV in degrees).
- Scripts and the batch runner: the session's notes folder `ce-realistic-tools\` (rm_run.ps1, rm_batch.ps1, rm_analyze.py, identity.ps1,
  pads\).

## Measurements

Hidden, muted runs of the worktree's `build\game` Release exe (University, default spawn, Easy unless said, `--advance-ticks 60`,
640 x 360 window, `--mods off`, `--no-aa`, scripted pads; `--realistic` sets the tuning; `RT` lines measured by rm_analyze.py). The
scripts are in the notes folder's `ce-realistic-tools\pads` and `tools/deck_viewer/scripts`.

**Mod off = unchanged.** The same pads through the stock exe (the TAS worktree's build of eddee1b7, the same physics as CE main
ed071251) and this one, every tick's `--state-hash` compared: the TU3 real-run pad `tu3-20261123-174137.script.txt` (619 ticks) and
`ride_ollie_kickflip.txt` (660 ticks) give identical hashes with the mod off and with the mod on at every stock value. (A log line
from another thread can land inside a HASH line: compare the hash values, not the lines.)

| Setting | Script | Stock | Tuned |
| --- | --- | --- | --- |
| Gravity | pop.txt (an ollie onto a ledge) | 37 air ticks, rise 0.945 m | 70 %: 45 ticks, 0.965 m; 150 %: 30 ticks, 0.948 m (the pop keeps its height, the air time changes) |
| Pop Height (free board, board_ollie_tests --smoke on the game's board-v4 profile) | the kernel's launch | rise 1.662 m, 70 ticks | gravity 150 % + pop 200 %: 3.337 m (x2.007), 81 ticks |
| Pop Height (in the game) | pop_flat.txt (one push, an ollie on open ground) | launch 3.38 m/s up, deck rise 0.96 m, 44 air ticks | 60 %: 2.62 m/s, 0.73 m, 34; 150 %: 4.14, 1.27 m, 53; 200 %: 4.78, 1.57 m, 60 (all land) |
| Gravity (in the game) | pop_flat.txt | 44 air ticks, rise 0.96 m | 70 %: 52 ticks, 0.98 m; 150 %: 36 ticks, 0.95 m |
| Landing Tolerance | spin_4.txt (an ollie with a short left-stick spin: the board lands ~77 deg off; Air Auto-Align off) | rides it out | 200 %: rides; 30 %: bails (bad landing angle, request 5, 1.35 rad) |
| Auto Revert | spin_6.txt, Air Auto-Align off: the board's angle to its travel 10 ticks after touchdown | 36 deg | off: 55 deg (squared up by the wheels ~20 ticks after touchdown either way) |
| Push Strength | push.txt, the first push | 4.79 m/s | 200 %: 6.24; 50 %: 3.86 |
| Top Speed | push.txt | pushes stop at 8.50 m/s | 150 %: 11.8 m/s |
| Rolling Friction | coast.txt, ticks 300-480 | 7.88 -> 6.84 m/s (0.35 m/s2) | 0 %: 7.86 flat; 300 %: 7.81 -> 4.83 (0.99 m/s2) |
| Carve Response | carve.txt, heading change over 0.67 s at ~8 m/s | 46 deg | 50 %: 35 deg; 200 %: 66 deg |
| Trick Speed | kickflip.txt, deck flat -> upside down -> flat | 21 ticks | 50 %: 42; 150 %: 14 |
| Board Weight | kickflip.txt | 21 ticks | 200 %: 42 |
| Manual Catch | kickflip held 20 / 35 / 60 ticks after the flick | 20: one flip, caught; 35 / 60: TU3 catches after one flip near the ground and rides on | 20: the same; 35 / 60: Cyc1 -> Cyc2 (a double), still flipping at touchdown, WipeoutGround |
| Grind Magnetism | rail1923_side178.txt (a handrail) | grinds (403 / 401) | 30 %: grinds; 0 %: no lock, the board bounces off |
| Manual Wobble | manual_roll.txt, the manual's target angle over its 69 ticks | span 0.248 rad, deck pitch up to 16.8 deg | 0 %: 0.000 (steady), 15.4 deg; 300 %: 0.744 rad, 17.9 deg |
| Skater XL preset (an early preset, since dropped for Realistic) | clip_ride.txt (1700 ticks, written for stock) | 1 bail | 5 bails (harder: no assists, Manual Catch, 60 % landing tolerance) |
| Camera | coast.txt | distance 1.85 m, height 0.51 m, FOV 66.7 deg | height 50 % + distance 80 %: 1.48 m, 0.36 m; FOV 120 %: 76.6 deg |

| Air Spin Speed | spin180_16.txt (left stick 16 ticks in the air) | yaw -199.6 deg | 50 %: -100.4; 200 %: -398.4 (lands: a 360 from the same input) |
| Powerslide Friction | powerslide.txt, speed lost over the slide (ticks 220 -> 250) | 2.20 m/s | 30 %: 1.29 m/s; 300 %: the wheels grip, the slide ends at once and the board rolls on at 4.84 m/s |
| Grind Magnetism | rail1923_side178.txt | grinds | 200 %: grinds (the first version, which also doubled the pull a frame, yanked the board to 15 m/s and bailed) |
| Flick Sets Trick Speed | kickflip.txt (a scripted flick, 1 tick a point: GestureSpeed 1) | flip 16 ticks (deck up.y < 0.5) | on: rate 1.15, 14 ticks; sensitivity 200 %: rate 1.30, 12 ticks |
| Flick Sets Trick Speed, slow flicks (Realistic base, DownTown plaza, the user's skater) | the right stick swept in a straight line from the Kickflip pattern's first point to its second over N ticks (session tools slow_flick.py) | - | N 0: GestureSpeed 1, rate 1.15, upside down 10 ticks, lands; 3: 0.91, 1.08, 11, lands; 6: 0.53, 0.80, 15, lands; 8: 0.34, 0.66, 18, lands (caught at touchdown); 10: 0.15, 0.51, 21, bails (deck up.y 0.65 at touchdown); 14: 0, 0.40, 25, bails (board upside down) |

The `flick NAME FILE DWELL` script command cannot make a slow flick: holding the first point does not age a Flick-It gesture and the
pattern's points are close enough that GestureSpeed stays 1. Only ticks spent between the points (out of both tolerances) slow it, and
over 10 such ticks the gesture is dropped. `flick` writes the pattern's Y negated (pattern +Y = the stick pulled back); a `right X Y`
line written from pattern coordinates must negate Y too, or the stick goes up first and the game reads an ollie.

**Realistic base** (the built-in Realistic preset, `--realistic` with its values; Easy; the same pads, written for stock):

| Script | Stock | Realistic |
| --- | --- | --- |
| pop_flat.txt | ollie rise 0.96 m, 44 air ticks | 0.81 m, 36 ticks (lands) |
| push.txt | pushes stop at 8.50 m/s | 7.23 m/s |
| coast.txt | 7.88 -> 6.84 m/s over ticks 300-480 (0.35 m/s2) | 6.57 -> 5.88 m/s (0.23 m/s2) |
| kickflip.txt | lands | lands (32 air ticks, rides on) |
| kickflip held 35 ticks | caught by TU3 near the ground, rides on | still flipping at touchdown (Manual Catch): WipeoutGround |
| spin180_16.txt | yaw -199.6 deg | -148 deg (air spin 80 %), lands |
| clip_ride.txt (1700 ticks, counted as `enter WipeoutGround` lines) | 3 | 1 |
| ride_ollie_kickflip.txt | no bail, air 44 / 44 ticks | no bail, 37 / 37 |
| rail1923_side178.txt (handrail, the stock ollie) | grinds | no lock: the ollie's 0.83 m (pop 75 %) with 60 % magnetism lands beside the rail; a Realistic grind needs a bigger pop / truer line |
| camera (coast.txt) | distance 1.87 m, FOV 66.7 deg | 1.68 m, 71.8 deg |

The ollie comes out at 0.81 m over 0.6 s, not the 0.72 m first worked out: Pop Height scales the launch speed by sqrt(pop), but the
deck's rise in the game moves less than the launch's height (60 % alone gave 0.73 m, not 0.58 m), so part of the rise is not the launch.

**Demos and TAS runs.** A TAS run started with the mod on records `set realistic on,...` in its start; 545 recorded ticks, saved,
then opened in a new process twice (the PC's mod off; `--realistic gravity=2,pop=0.5,...` on the command line): both run with the
file's tuning, fast-forward all 545 ticks with every checksum equal (greenzone 545, no desync). Recorded demos carry `set realistic`
and `set realistic_changes 200=...` (a change made mid-run); their playbacks run with the file's tuning (the PC's own and a conflicting
command line give the same tick hashes) and apply the change at its tick. A demo recorded from a scripted `--script-realtime` run did not
verify from tick 0 in this harness, but the same happens with the mod off and with the stock exe (the same hashes): a harness / pre-existing
matter, not the mod's (the CE main session has it as a follow-up).

**Normal and Hardcore** (the same scripts, `--physics-mode normal | hardcore`): Air Spin 200 % -201 -> -402 deg (both); Gravity
150 % air 41 -> 33 ticks (both); Top Speed 150 % pushes to 11.8 (Normal) / 11.2 m/s (Hardcore) instead of 8.5; Trick Speed 50 %
(Hardcore) doubles the upside-down time of the kickflip, 12 -> 24 ticks. The mod-off identity (both pads) holds in both modes too.

**Found on the way** (each corrected before the numbers above): Air Spin first scaled MaxSpinSpeed (no effect on a left-stick spin);
Powerslide Friction first scaled only Powerslide_SpeedToForce (no effect); Pop first scaled v_jump - v_deck (x1.2 for x2); Grind
Magnetism above 100 % first doubled the pull rate (a yank); Flick Sets Trick Speed first timed the stick from the centre (a fast flick
can skip the centre between two samples). `--script-live` never records the history (only `--script-realtime` and live play do).
