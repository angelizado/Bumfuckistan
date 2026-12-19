# Spawn fixes: Edit Skater return, last position, University start (2026-12-03)

User: "Leaving edit skater sometimes spawns U in the sky, Also skating around the game doesn't save your position, also the
university spawn is wrong it should be back a bit facing the stairs. Do all this on skate cpp then repull the changes into the
S3CE fork". Branch `spawn-fixes` (skate 3 cpp, from main 3d6545c4), then merged into the Community Edition.

## Edit Skater return

- Before: skate 3 cpp kept NO spot on the way into Edit Skater (`take_cas_enter`), so leaving it restored a stale
  `session.picker_transform` (another feature's spot) or the map start. The Community Edition had added the capture
  (2026-11-29, "closing edit skater doesnt take me back to where i was in the map"): `obo::board_pose::body_matrix(lab.body())`,
  the DECK's full pose, replayed by `drop_at` on the `leave_scene` arrival (FREEPLAY_RESTORE) with no ground check. Opened mid-air,
  mid-bail, with the board flung, the player came back at that height ("in the sky").
- Now (main.cpp): the capture is in both (same block), and the restore (`resume_career` / `leave_scene`) sets the deck upright (its
  heading about +Y only) and down on the ground as TU3's AdjustSpawnPosition places an arrival (82598428: a ray from 0.75 m
  above, 500 m down, + 0.15 m on a hit; the Challenge Map's `location_teleport` does the same). No hit: the saved height stays.

## Last position (HOST)

- Nothing kept the player's spot across runs: `FreePlaySession` lives in one process. Retail has no free-roam spot either: a
  career loads at the last challenge's locator (Progression::Data 40dd4ce8, research/SAVE_CAREER.md; the host reads it, not applied).
- Now: `<profile dir>/last-position.txt` (`map=`, `position=x y z`, `yaw=` degrees), written at most every 3 s when the respawn
  history records a checkpoint (82BFB1E0: a spot on a surface the respawn accepts, grounded) in University / Downtown / Industrial.
  A cold start of that district map begins there (`LAST_POSITION start at ...`: grounded, `--spawn-yaw` drop). The playtest always
  starts University.skate: deck_viewer_main swaps the map to the saved district (`LAST_POSITION start map ...`) when the start is
  plain (no --spawn / --world / --map / --mission-inspect / --party-play / scene / script / preview / export flags).
- Not kept: parks, custom maps, scenes (Edit Skater set, Trick Guide), scripted runs, Party Play, mission inspection.

## University start

- University's own spawn is its gamestart locator `ftl_univ_02_challengelocator_01` (294.641, 74.117, -432.601, heading 114.5 deg;
  `resolve_district_start`, fe_locations `gamestart`). The heading never reached the drop (no `--spawn-yaw`): the deck faced +Z.
  Facing 114.5 deg instead faces a concrete bank, not stairs.
- The real game (MEASURED, the user's own session tu3-20261115-164145, research/NATE_POP_TIMING.md 13.2): the spawn standstill is
  308.682, 74.088, -438.965, yaw -63.29: 15 m on from the locator along its heading, on the round plaza, facing back across it
  toward the bridge between the two glass buildings (the user: "facing the stairs"; checked only by screenshot). A plain University start now uses it (`UNIVERSITY start (TU3 measured)`); a saved last position,
  test placements, scripts and arrivals keep theirs. Downtown / Industrial unchanged (no TU3 numbers).
- Screenshots (hidden, test folder): map spawn yaw 0 (buildings, rail at the right), locator heading 114.5 (the bank), the TU3
  spot (the plaza, the bridge and its walkway ahead).

## Edit Skater return, again (2026-12-09, CE branch `ce-bugs-dec09`)

User: "another bug that can still happen is spawning in the sky after exiting edit skater". The way back's ray (0.75 m up, 500 m
down) runs on the arrival, before the district has streamed its collision back in: on a miss it kept the saved height, the deck's
when the menu opened (an ollie, a bail, the board flung). The spot is now put on the ground when Edit Skater opens (`take_cas_enter`,
the same ray, where the collision around the player is surely in); the way back logs `FREEPLAY_RESTORE no ground under the spot yet`
on a miss. Checked (hidden): University spawned 16 m up, Edit Skater opened mid-fall: `CAS return spot grounded: 79.0242 -> 74.15`.
The way back itself (Finish) is not run in hidden runs: it writes the shared private/cas files.

## Last position in any map; safe mode (2026-12-19, CE branch `resume-maps`)

User: "make it save position for like custom maps and skate 1/2 maps so closing the game puts you back in the map, add a safe mode in
the launcher settings thats off by default but if turned on only loads you into skate 3 maps, and if the map doesnt exist in the files
anymore just load straight to skate 3 default spawn".

- `last_position_map` (main.cpp): the districts as before, plus custom maps (viewer::is_custom_map: .blend, .s3map, Skater XL),
  Skate 1's San Vanelona and Skate 2's (assets::is_skate2_world, its DLC worlds). keep_last_position uses it, so last-position.txt is
  written and read in those maps too. Skate It's levels too (2026-12-19, user: "make last position keep skate it levels too":
  assets::find_skate_it_world of the map's stem; map_available needs --config's skate_it_data, set in the same loop first).
- The start's map swap (deck_viewer_main, a plain start of University): the last map when it is a kept map and installed
  (viewer::map_available, with --config's skate1_data / skate2_data set first); else University's own start, with a LAST_POSITION
  line saying why. config.ini [maps] `safe_mode = on` takes only a district.
- Checked: ALL_BUILD Release clean with location-tabs, update-check and marker-through-cas merged (local test branch), ctest 262 / 262; hidden starts of University with a last-position.txt naming San Vanelona: "LAST_POSITION start map SanVanelona.skate", the skater at 786.14, -59.34, 882.69; with safe_mode = on: "not reloaded (safe mode: Skate 3 maps only)", the University start; naming C:\gone\Old Park.blend: "is not installed any more", the University start. Not checked: a real custom map or Skate 1 start, the launcher's page.
