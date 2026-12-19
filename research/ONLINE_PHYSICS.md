# Online physics (TU3's network-game rules)

2026-12-11. Source: the TU3 notes the user passed on (`SKATE3_ONLINE_PHYSICS_FIX.md`). The user asked for items 1 to 4 below
"under a toggle in the other section": **Game Settings > Mods > Other > Online Physics** (`config.ini online_physics`, on by
default, `--online-physics 0|1`). Then: "the online physics should be a toggle so players in party play can turn it on too": the
same toggle covers Party Play (HOST: TU3's own Party Play physics was not traced). 2026-12-19: row 5 from Wispp's Skate 2 Rust notes
(`docs/skate-3-physics/05-what-we-fixed.md`, row "Online animation blend cut-off"; the user: "wispp has got some changes for online
physics we should add").

Skate 3 (TU3) changes its physics as soon as the game is a network game. Community Edition ran the single-player physics online
until this change.

## What runs online (Online Physics on, in an online game or Party Play)

| # | TU3 online | Where | Address |
|---|---|---|---|
| 1 | 25 solver passes (50 offline) | `DeckLab::solver_passes`: the lab's solve, the prop pool's separate islands and its own step (`dmo_physics.hpp`) | 82763E00: 50 when the island flags (+8) are 3 (offline), else 25 |
| 2 | The skater's parts never collide with each other, riding or bailing | `deck_lab.cpp`: the self pairs are skipped (the tables are left alone: `wipeout_owner.hpp` saves and restores the riding table round a bail) | flag set at 825910D0 / 825910E0; riding table 82BE82C0 (check 82BE848C), bail table 82BE8728 (check 82BE88F4) |
| 3 | The online group table: 4-4, 5-5, 5-6 and 5-7 stop colliding | `native_collision_groups_allow(a, b, online)`: rows 4 / 5 / 6 / 7 swapped; the lab's six calls and the prop pool's `groups_allow` | 82765EF0, online part 827679B4 |
| 4 | Board and skater share at most 80 ground contacts | `deck_lab.cpp`: the SkaterGround buffer's capacity 80; a full buffer drops the rest instead of throwing; the last batch is still flushed | 827641A0, value at 827642D8..827642F8; last batch 8277CA14 |
| 5 | The animation blend cut-off is 0.1 for every skater (0.01 for the local player offline): a blend child under 10 % weight drops out of the pose mix and its tags stop counting (Wispp: the fastplant, the ground dismounts) | `GraphSkater::set_online_blend` (main.cpp, from `DeckLab::online()` each tick): SkaterAnim bit 27 before each advance; `AnimationState::cull_threshold`, `PhaseBlend::evaluate` (pose) / `attributes` / `query_attribute` (tags) already read it | bit 27 set at 82B975F4, the cut-off 82B98078 (SkaterAnim virtual 172) |

The pair that shows most is 5-7: standing off the board, the arms and head pass through the loose board online.

How it is switched: `DeckLab::set_online` before every tick (main.cpp, next to `lab.tick`): Online Physics on and
`online_play::Session::in_game()` (joined a game, its free skate between rounds too) or a running Party Play party (`party->running()`,
from its load to its leaderboard). A party's simulated waiting players (party_ghost_body.hpp, their own DeckLab) take the live lab's
switch each tick. The log says `ONLINE_PHYSICS on at tick N: 25 solver passes, ...` when it changes. Row 5 follows the same switch
(`GraphSkater::set_online_blend`, the player's skater); a played demo takes it from its own `online_blend` note. With it off nothing changes:
offline physics and offline demos are as before.

In Party Play this means the live skater passes through the waiting players (5-5 and 6-5 are off; boards 4-4 too), so the knock-over
of research/PARTY_PLAY.md section 12 happens only with Online Physics off.

## Demos

A recording notes `online_physics 1` / `0` (DemoRound) at the tick that first ran with it; a playback runs as its notes say. Demos
without the note (every demo before this change, every offline demo) play with the offline physics, as they were recorded.
Row 5 has a note of its own, `online_blend 1` (from 2026-12-19; the user: "make it mark new demos from this point on so old demos can
still be verified and rendered"): an online demo recorded before it has only `online_physics 1` and plays with the 0.01 cut-off it was
recorded with.

## Not done

- Slow motion online (82857EC8 forces 1/60 in a network game): moot. Community Edition had no big-air slow motion since 2026-11-29
  (the camera got no settings for it), and the user then asked to remove it completely: the code is gone (research/PARTY_PLAY.md
  section 18, "Removed from the code").
- No pedestrians / traffic online (EvaluateCensus 826B71F0; the skater-against-pedestrian / vehicle jobs run offline only, 82764364):
  not asked for.
- Smaller ones: skater against props limited to 80 contacts and skater against skater / board to 40 online (8276434C, 827643A0),
  the second prop-against-ground pass (Island +0x55A0) not run online. Not traced.

## Checks

- `skater_solve_tests`: the online table differs from the offline one only in its four pairs (both symmetric); 25 passes online, the
  profile's 50 offline.
- `mods_check`: Video Settings > Anti-Aliasing (moved there from Mods > Other the same day).
- Offline unchanged: `research/demo/clip_long.txt` recorded by the build before the change (2cc86cf3) verifies bit for bit on this
  one (2521 ticks).
- Online, local 0.3.7 server, The Kink (ots_univ_01_ol, `--online-start-alone`): `ONLINE_PHYSICS on at tick 9: 25 solver passes, ...`
  and the note `online_physics 1`; with `--online-physics 0` no line. A forced bail mid-turn (`SKATE3_ONLINE_TEST_BAIL=1048876`,
  the round's ticks start at 1 << 20) ragdolls (WipeoutGround, ragdoll group 6, board group 7) and the run ends cleanly, on and
  off. The 80-contact cap was not reached in these runs (`SKATE3_GROUND_ROWS`: at most 45 rows, 38 with it off); the capped
  buffer itself is covered by world_contacts_tests.
- An online demo (online physics) verifies bit for bit when played back offline with `--online-physics 0` given (3059 ticks):
  the note wins. With the forced bail, online demos stop verifying at tick ~646 with Online Physics on or off alike (the test
  aid's wipeout request is not a demo input).
- Party Play (2026-12-11, one-player Spot Battle at The Kink, `--party-play ots_univ_01_ol:player --party-cutscenes 0 --party-flag
  press_a=0 --max-frame-rate 60`, research/demo/clip_long.txt shifted to the round): `ONLINE_PHYSICS on at tick 35` as the party
  starts and the note `online_physics 1`; two turns, a bail in the first (WipeoutGround at tick 562; with `--online-physics 0` the
  same pad bails at 864 instead, and no ONLINE_PHYSICS line); both demos (2861 ticks) verify bit for bit.
- Slow motion removed: research/demo/clip_long.txt recorded on 2cc86cf3 still verifies bit for bit (2521 ticks); ctest 256/256
  (the `sim_rate` test went with the code).
- Not tried: the loose board / arms passing through each other on screen, bails into stairs or tight corners, two players (online
  or a 2+ player party: the waiting players passing through).
