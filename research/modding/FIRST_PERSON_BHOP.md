# First Person Bhop (plugin mod `first-person-bhop`, Bhop.sce)

2026-12-08, branch `first-person-bhop`. User (via the CE main session): "seeing as the code to make bhopping work is available, make fun
mod where when enabled it puts the player in first person and gives you both portal1/hl2 style bhopping and csgo style bhopping available
to change in the mod. make it a sce mod file so it doesnt show up for me people if they dont got the sce file"; then "pack as much code into
the sce". A plugin mod (research/modding/PLUGINS.md): the code is plugins/bhop, built into `<build>/Bhop.sce`; the game carries only the
plugin host. Not retail behaviour: Skate 3 has no first person or Source movement.

## What "the code to make bhopping work" is

Nothing in the CE repo, the Skate 2 / Skate 3 Rust ports or the Skate 1 source does first person or bunny hopping. Bunny hopping is a
behaviour of the Quake / Source player movement, and Valve's Source SDK 2013 (mp/src/game/shared/gamemovement.cpp) is public: that is the
code ported here. Bhopping is on foot (an FPS walker), not on the board.

## The movement (plugins/bhop/src/source_movement.hpp)

A port of SDK 2013's FullWalkMove without water and ladders: StartGravity / FinishGravity (half gravity before and after the move),
CheckJumpButton (no pogo: the key must be let go, unless Auto Hop), Friction, WalkMove (Accelerate, then a straight move, else StepMove:
the slide along the ground against the slide one step up and back down, whichever goes further; StayOnGround), AirMove (AirAccelerate:
the wished speed capped at 30 u/s for the speed check but the uncapped one for the acceleration: why strafing gains), TryPlayerMove (4
bumps, 5 planes, ClipVelocity, the crease of two planes, stop when turned back), CategorizePosition (on the ground only on a surface with
normal y >= 0.7 within 2 units below, never while rising faster than 140 u/s: ramp slides), CheckVelocity (each axis to sv_maxvelocity),
ducking (on the ground the eye eases down over duck_time; in the air at once, the feet pulled up so the eye stays; standing up needs room).
Units: Source units (1 inch) in the styles, metres in the world. The hull is a capsule (the hull's width as its diameter, 72 units tall)
swept as spheres through the world's collision (the host's TU3 sphere sweep), with 1 cm kept between it and what it meets.

Three styles (mod/styles/hl2.cfg, portal.cfg, csgo.cfg in the pack override the built-in numbers; Source cvar names). The Movement
row's order is Half-Life 2, CS:GO, Portal (1.0.2: Portal split off from "Half-Life 2 / Portal"; the old picks keep their places):

| | Half-Life 2 | Portal | CS:GO |
| --- | --- | --- | --- |
| tick rate | 66.67 | 66.67 | 64 |
| sv_gravity / friction / stopspeed | 600 / 4 / 100 | 600 / 4 / 100 | 800 / 5.2 / 80 |
| sv_accelerate / airaccelerate | 10 / 10 | 10 / 3 (INFERRED) | 5.5 / 150 (bhop server; matchmaking 12) |
| run / sprint / walk | 190 / 320 / 150 | 150 / 150 / 150 (no suit) | 250 / 250 / 130 |
| jump | 160 u/s (21 units) | 160 u/s | sv_jump_impulse 301.993377 (57 units) |
| jump boost / cap | CheckJumpButton's HL2 block | the same (caps 225, crouched 165) | none |
| duck hull / eye / time | 36 / 28 / 0.4 s | 36 / 28 / 0.4 s | 54 / 46 / 0.2 s |

- Portal (1.0.2; user: "autobunnyhopping is still not proper on portal 1 as stopping after a abh you can AFH by holding s, and do csgo
  style shi"): SourceRuns' Accelerated Back Hopping page: the speed caps are the same code in Portal and Half-Life 2 (Portal = no suit:
  150 u/s, 225 standing / 165 crouched), and "on games like Portal with lower air acceleration, you can simply hold S to do AFH's" while in
  Half-Life 2 S must be tapped at the jump. Portal's own movement code is not public, so the low air control is sv_airaccelerate 3
  (INFERRED: tuned to that): holding S costs about 230 u/s a hop, so after an ABH the forward hops keep accelerating from about 460 u/s.
  Measured (ctest bhop_movement): Portal ABH to 500, turned, S held: 3508 u/s after 12 s; Half-Life 2 the same way: back to 285. Hidden
  run at University (bot `afh portal`): 474 u/s by ABH, then 534 -> 579 -> 664 -> 826 -> 2095 u/s holding S, into a wall at 9.7 s.
- Half-Life 2: the jump boost adds half the forward move (a tenth sprinting or ducked), clipped so the speed gets no further than
  1.5 x the max speed; going backwards with the back key let go (or forward held) the clip's sign flips and every jump adds the excess
  over that limit again: Accelerated Back Hopping (v' = 2v - 1.5 max). Forward hopping is held to 1.5 x the max speed.
- CS:GO: CS:GO's documented cvars on a bhop server's terms (no stamina, no sv_enablebunnyhopping cap); none of CS:GO's own code (not
  public). Jumping on the tick of landing skips the ground friction, so hopping keeps its speed; air strafing (A / D with the view turned
  the same way) adds up to 30 u/s a tick at right angles: the speed grows. Past sv_airaccelerate 30 x 64 / 250 = 7.7 the gain a tick on
  the best line no longer grows (it forgives worse strafes); below it, less.

## In the game

- Switched on (Game Settings > Mods > First Person Bhop > Enabled; off by default), in free roam the plugin takes the player at his
  skater's feet facing the game camera's way: first person, the skater held and hidden. Switched off (or a challenge, the Replay Editor,
  Edit Skater, an online challenge's round ... starts), the player is given back: in free roam the skater is put on foot where the player stands,
  facing his way. While it has the player, the hidden skater is put where he stands on the ground every 1.5 s once he is 20 m away (the
  people and props round the skater follow). Falling 12 s or 250 m below the start: back to the last ground stood on.
- Online (2026-12-11, user: "make the bhop mod work online just render the player like tposing while bhopping"): an online free skate
  is free roam. The host (main.cpp, the online block) sends the other games a T-pose (online_play::tpose_wire: RIG_TPOSE, which
  stands with the arms down and out, then each upper arm and forearm turned level and out to the side) at the plugin's focus (the feet),
  facing the view's horizontal way, board speed 0, and the board under the feet at scale 0 (user: "make the tpose hide the board"):
  to_puppet marks such a board hidden (PuppetPose::board_hidden) and main.cpp draws neither it nor its floor shade; a game older than
  this draws the board there. (The board sent 1 km down instead lost the watcher the whole skater, culled with it.) The first frame
  each way goes as a teleport so no game blends from the held skater to the hopper. The plugin is unchanged (no new ABI fields, no new
  signature). Test: online_play_pose (elbows and hands level with the shoulders, the arms out, the board hidden, a skater's own not). Checked with two hidden games on the local 0.3.7 server (scratchpad pb\bhop_online_run.ps1): the watcher drew the
  bhopper T-posing at the spot.
- Page: Movement (Half-Life 2, CS:GO, Portal; CS:GO by default), Auto Hop (On), Air Accelerate (Movement's Own, 10, 12, 100, 150,
  1000), Mouse Sensitivity (0.5 .. 15, 2: Source's 0.022 degrees a count; up to 15 since 1.0.1, user: "allow mouse sense up to 15"), Stick Sensitivity (1 .. 10, 5: 200 degrees a second at 5, the
  stick squared), Field of View (70 .. 110, 90: Source's horizontal at 4:3), Speedometer (On: units a second at the bottom), Crosshair (On), Player Height (40, 50, 60, 75, 100 %; 50 % by default since 1.0.1,
  user: "feel like i should be about half as tall": the hull, eye and duck sizes of Source's player times it; speeds, jumps and the
  step up stay; 50 % = eye 0.81 m, 0.91 m tall, 0.41 m wide).
- Keys: WASD move, mouse look, Space or the mouse wheel jump (a wheel notch = a press: scroll-wheel hopping), Ctrl / C duck, Shift sprint
  (HL2) / walk (CS:GO), Alt walk (HL2). Pad: left stick move, right stick look, A / RB jump, B / right stick click duck, LB sprint / walk.
  Start still pauses; the mouse is let go under a menu.

## Test aids

`SKATE3_PLUGIN_TEST="<bot> [hl2|csgo|portal] [aa=N] [yaw=DEG]"` drives the walker with a bot (source_movement.hpp Bot) and logs speed / place
every 0.5 s: `strafe` (air strafes on every hop, keeping within 25 degrees of its heading), `abh` (runs backwards, hops to the limit, a
0.15 s strafe over it, then hops facing away with nothing held), `hop` (forward + jump), `walk`, `afh` (back hops to 500 u/s, turns round, hops forward holding S); `strafe` holds S at the jump in Half-Life 2 / Portal once over the cap. Without yaw= the bot first simulates a
20 s hop along 16 headings and takes the one that gets furthest (`probe` line). Scratchpad tool of the session: bhop_run.ps1 (hidden,
muted, scratch profile copy, Easy, `--mod first-person-bhop=on`, SKATE3_CAPTURE_VIDEO + SKATE3_CAPTURE_REALTIME for a real-time video).

## Checks (2026-12-08, build\game Release of the worktree)

- ctest `bhop_movement` (plugins/bhop/tests/source_movement_tests.cpp, a world of planes): CS:GO jump 1.39 m (v^2/2g 1.45), HL2 0.51 m;
  CS:GO runs at 250.0 u/s and stops in 26 ticks; D at yaw 0 goes -x (FreeFlyCamera::right); a wall stops the hull at its radius and a
  45-degree run slides along it; a 20 m/s run into a 35-degree ramp slides 4.6 m up it; CS:GO strafing 770 u/s after 10 s (aa 100 the
  same, aa 1 438), CS:GO forward hopping keeps 250; HL2 back hopping 3456 u/s after 8 s, forward hopping held at 285.
- Hidden runs at University (career spawn 308.68, 75.05, -438.96; heading 202.5 by the probe): CS:GO strafe bot 250 -> 859 u/s in 14 s
  (then into the Megapark tunnel's walls), HL2 back hopping 285 -> 3144 u/s (80 m/s) in 7.9 s (then a wall). The skater, his board and
  his shadow are not drawn; the hidden skater follows by location teleports. Video: session notes ce-bhop-first-person.mp4 (27 s).
- Not checked: real keyboard / mouse / pad input and the mouse capture (hidden runs have no window input); a map travel while the
  plugin has the player; the pause menu's Mods page by eye (the listing is checked by mods_builtin).
