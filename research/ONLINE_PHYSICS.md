# Online physics (TU3's network-game rules)

2026-12-11. Source: the TU3 notes the user passed on (`SKATE3_ONLINE_PHYSICS_FIX.md`). The user asked for items 1 to 4 below
"under a toggle in the other section": **Game Settings > Mods > Other > Online Physics** (`config.ini online_physics`, on by
default, `--online-physics 0|1`).

Skate 3 (TU3) changes its physics as soon as the game is a network game. Community Edition ran the single-player physics online
until this change.

## What runs online (Online Physics on, in an online game)

| # | TU3 online | Where | Address |
|---|---|---|---|
| 1 | 25 solver passes (50 offline) | `DeckLab::solver_passes`: the lab's solve, the prop pool's separate islands and its own step (`dmo_physics.hpp`) | 82763E00: 50 when the island flags (+8) are 3 (offline), else 25 |
| 2 | The skater's parts never collide with each other, riding or bailing | `deck_lab.cpp`: the self pairs are skipped (the tables are left alone: `wipeout_owner.hpp` saves and restores the riding table round a bail) | flag set at 825910D0 / 825910E0; riding table 82BE82C0 (check 82BE848C), bail table 82BE8728 (check 82BE88F4) |
| 3 | The online group table: 4-4, 5-5, 5-6 and 5-7 stop colliding | `native_collision_groups_allow(a, b, online)`: rows 4 / 5 / 6 / 7 swapped; the lab's six calls and the prop pool's `groups_allow` | 82765EF0, online part 827679B4 |
| 4 | Board and skater share at most 80 ground contacts | `deck_lab.cpp`: the SkaterGround buffer's capacity 80; a full buffer drops the rest instead of throwing; the last batch is still flushed | 827641A0, value at 827642D8..827642F8; last batch 8277CA14 |

The pair that shows most is 5-7: standing off the board, the arms and head pass through the loose board online.

How it is switched: `DeckLab::set_online` before every tick (main.cpp, next to `lab.tick`): Online Physics on and
`online_play::Session::in_game()` (joined a game, its free skate between rounds too). The log says `ONLINE_PHYSICS on at tick N: 25
solver passes, ...` when it changes. With it off nothing changes: offline physics and offline demos are as before.

## Demos

A recording notes `online_physics 1` / `0` (DemoRound) at the tick that first ran with it; a playback runs as its notes say. Demos
without the note (every demo before this change, every offline demo) play with the offline physics, as they were recorded.

## Not done

- Slow motion online (82857EC8 forces 1/60 in a network game): the user was not sure what it is; left as it was (it follows Online
  Speed).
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
- Not tried: the loose board / arms passing through each other on screen, bails into stairs or tight corners, two players.
