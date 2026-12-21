# Hall of Meat and Death Race online: sweep (2026-12-21)

User: "i want you to do a full sweep and implementation of both the hall of meet and deathrace game modes online pls ask any
clarifying questiosn". This file is the sweep. The implementation log is added below it.
Labels: RECOVERED (from retail data or the TU3 image), INFERRED, HOST (the port's own).

## 1. What retail does

- **The online list (RECOVERED, research/ONLINE.md "Online Challenge Map")**: Versus: Unranked has Hall Of Meat Battle (6) and
  Deathrace (9) rows. Each one lists the challenges whose global data sets `AvailableOnline`:
  - Hall of Meat battles, type 33, graph `hall_of_meat`. Base game: hom_univ_00..05, hom_dwtn_01..05, hom_indu_01_ol..05_ol.
    DLC: hom_dwgh_01_ol (Danny Way).
  - Death Races, type 19, graph `race_shared`. Base game: race_univ_01..04, race_indu_01..03, race_dwtn_01_ol, race_dwtn_02,
    race_dwtn_03_ol. race_dwtn_01 and race_dwtn_03 (the career's) are not online. DLC: race_dwgh_01 (Danny Way).
- **The scripts are the same ones the game uses offline (RECOVERED, from the lab run on race_univ_01).** `race_shared` has an online
  branch. setup_code prints "Online Mode", and NumCompetitors = Online.GetNumOnlineSkaters. Its `global` state has a
  `playerdisconnected` handler. The heats, legs and gates come from the challenge's local data:
  RaceHeats[] -> Legs[] -> Gates[] -> GateVolume. `hall_of_meat` is the same graph Party Play runs: turns of one bail each, and the
  score is Trick.GetHOMScore at wipeoutover.
- **The Hall of Meat score (RECOVERED, research/PARTY_PLAY.md 5 and 17)** = BailScoringOutData word 299 = the bone score plus the
  bonus sum 82DADA30.

## 2. What the port has

| | Offline | Online now |
|---|---|---|
| Hall of Meat | Career Hall of Meat (type 31, `hom_challenge` / `hall_of_meat_sp`) runs through ChallengeBridge. Party Play's Hall of Meat battle (type 33, retail graph) works end to end: bail score = bone + bonus, the homscoring HUD, the broken-bone camera. Free skate has Hall of Meat mode. | **Without Skate 2 data:** TU3's 17 battles are listed. They run on TU3's graph under this port's own key, so only CE players meet in them (online_challenges_lab: every one finishes with 2 players). **With Skate 2 data** (`--online-skate2 all`, the default): the list shows Skate 2's 17 type-31 spots on Skate 2's graph instead, shared with Rust-port players, and TU3's battles leave the list. |
| Death Race | The career race (race_shared) runs through ChallengeBridge: AI racers, gates and chevrons, the position DPO, race music. | **No TU3 race online.** The Skate 2 graph race (`r_2_2_dr_ur_02_ol` on Skate 3 data, the Rust port's way) is WORK IN PROGRESS and offered only with `--online-skate2 ...race`. No race ever finished in it, and there is no results screen and no finish camera. The Challenge Map's Deathrace row lists only Skate 2's own races. |

Pieces that already exist and can be reused: the online round host (`tools/deck_viewer/online_challenge.hpp`). It is not
turn-based for type 19, it gathers the heats' trigger volumes, and its Skate 2-race code draws the gate ribbons (main.cpp
RACE_GATES). Also: the race manager (`missions/challenge_race.hpp`, Race.* natives), facts scope 19 (`online/facts.hpp`), net type
DEATH_RACE 6 with min players 1 (`online_play.hpp`), and the Challenge Map's Deathrace row (`main.cpp` map_fill).

## 3. Gaps found

1. **Online Hall of Meat scores the bone score only.** `main.cpp`'s online branch sets `hom_bone_score = bail->score` without
   `hom_bonus->bonus()`, which Party Play adds. `online_facts_frame.hpp` sends that number, and its comment still says "the bonus
   terms are not ported". Meanwhile the free-skate branch feeds the homscoring HUD bone + bonus during an online round. So the HUD
   shows one number and the round scores another. Retail: bone + bonus.
2. **With Skate 2 data, retail's Hall Of Meat Battle list disappears**: TU3's type-33 battles are erased in favour of the shared
   type-31 spots (main.cpp, `if(g.game_type==31)std::erase_if(...)`).
3. **TU3's race data does not read in the online runtime.** `missions::ChallengeDatabase` turns `Sk8::Challenge::tRace*Definition`
   values into empty opaque tables. TU3 stores them as RefSpecs to records (challenge/src/lua_values.cpp type_rules, accessor
   0x8283A748). So setup_heat fails with "attempt to index field 'Legs' (a nil value)". Race enums such as RaceType are opaque too.
   The career runtime (`challenge/`) reads both.
4. **Natives race_shared calls that the online runtime lacks** (from its bytecode constants, against missions/challenge_natives.cpp;
   a few may be bound under another name): SimulPlay.IsInSimulPlay / StartRaceStats, ChallengeStatus.Get/SetHighScore,
   ChallengeMusic.PlayMusic / UpdateLapRaceMusic, ChallengeSpeech.Play*Speech, HUD2.LeaderboardHUDSetShowPlayers /
   SetupDistanceHUDData, Objectives.FailAllObjectiveStatus, Online.SetLeaderboardTime, Progression.GetTeamName.
5. **Death Race is not offered**: `challenge_net_type` has no case 19, so no TU3 race reaches the online list. Its key would be
   this port's own (`challenge_wire_key`), so Rust-port players, who run Skate 2's race graph, never meet a different script.
6. **Still not drawn online for a race**: the results screen (eResultsLBType DeathRace: place, name, time) and the finish camera.

## 4. The user's answers (2026-12-21)

- Death Race runs **retail's own script** (`race_shared`) under this port's own key: CE players only. The Skate 2-graph race stays
  behind `--online-skate2 ...race`.
- Hall of Meat lists **both**: retail's type-33 battles first, under their Hall of Meat heading, then the Skate 2-script spots
  shared with Rust-port players, under a heading of their own.
- **Retail rules only**: no CE extras. The Hall of Meat score is bone + bonus online too.
- **Up to 8 players.** Players past a race's grid size start from shared spots.

## 5. What was built (2026-12-21)

- **Race records (missions/src/challenge_data.cpp)**: the `tRace*Definition` types are RefSpecs to records. Each one reads as a table of
  its record's class fields: set ones through the record's parents, unset ones as the type's default (TU3's ref_index). This goes up to
  six records deep, enough for heat -> legs -> gates. The race enums (eRaceType, eRaceGateAudio, eRaceMusicProgress) read as their
  int32. No other type changed, so the graphs shared with the Skate 2 port read what they read before.
- **Natives (missions/src/challenge_natives.cpp)**: race_shared's online run uses the same Race / Map / VisualIndicators / ChallengeTimer
  natives as the Skate 2 race, with the same arguments (traced: StartRaceStats(location, heat), AddPlayerToRace, RegisterPlayerTimer,
  SetPlayerProgress, FinishPlayer, GetRank, StopRaceStats). Added: AI.LoadRaceHeatPaths returns 0 on TU3's graph (the script formats
  it with %d; the Skate 2 graph keeps nil), SimulPlay.IsInSimulPlay false, ChallengeStatus.Get/SetHighScore (0 and nothing: an online
  race keeps no best), Online.SetLeaderboardTime (nothing: the servers keep no leaderboard), Icon.SetVisibility (nothing: the port
  draws no race map icons). The script ends with Online.OnlineChallengeComplete {rows}, which the online host already reports to the
  server (rank, time), then Online.LeaveGame.
- **Online list (main.cpp, online_play.hpp)**: challenge_net_type(19) = DEATH_RACE, under this port's own key. race_ind_01 (graph
  "dummy", a placeholder with AvailableOnline set) is left out, which leaves retail's 10 base-game races plus Danny Way's. Hall of
  Meat keeps retail's type-33 battles next to the shared type-31 spots. The Challenge Map lists the shared spots under "Hall of Meat
  Spots: Shared with Skate 2 PC", after retail's Hall of Meat heading (OnlineMap::shared_spots).
- **Hall of Meat score online (main.cpp)**: bone + bonus (hom_bonus->bonus()), as Party Play.
- **Players**: HeadlessPartyGame holds up to 8 for the lab's online rounds. With 7 or 8 racers, race_shared takes the sixth start scene
  itself (`Sk3_online_racestart_6`), and the host's online_spawn already gives players past the sixth the sixth spawn point.
- **Race ranks (online_challenge.hpp, challenge_natives.hpp)**: the race manager ranks racers in its update, which the host ran through
  `after_timers` for Skate 2 graphs only, so a TU3 race reported every rank as -1. after_timers now runs for every graph (the TU3
  graphs have no other use of it). The lab's headless game gives every named locator a position, so StartRaceStats tracks there too.
- **Race results screen (main.cpp, the server's Results event)**: a Death Race opens the end-challenge table that race_shared filled
  through Results.* (type from Results_SetMenuType, title ID_CHALLENGE_COMMON_RACE_TIMES by default): place, name, race points,
  status and time. Results_SetPlayerStatus / Results_SetPlayerTime now keep status and time in their own fields; SetPlayerTime used
  to overwrite the row's values with the time.
- **Lab Hall of Meat (HeadlessPartyGame::policy)**: the headless bot took TU3's type-33 battles for a line challenge (they carry no
  ScoringBoundary), so every turn ran out of time with 0 points in Party Play and online alike. It now bails in types 31 and 33;
  the result rows carry the bail scores (5000 / 3500 with `--auto`).
- **Tests**: `online_challenges_lab` now also runs every online race to its finish with 2 racers (the lab's race policy rides the gates
  in order; 82 challenges, 0 not finished); `online_death_race_eight` runs race_univ_02 with 8 (ranks 1..8);
  `online_hall_of_meat` checks hom_univ_01's result rows carry each player's bail score.
- **Test aid**: `--online-race-gates N` (HOST) moves the local skater into the next course volume every N ticks of run_heat, so hidden
  clients race to the finish over the real trigger test and facts.
- **Test aid**: `SKATE3_ONLINE_TEST_BAIL=<ticks>:<limit>:<up m/s>` (HOST) bails on every turn of this game's own, thrown up so the fall
  breaks bones. Without the third number it stays the one bail at a round tick it was.

## 6. Runs: two hidden games on a local server (0.3.8, throwaway key), University

- **Death Race, race_univ_01** (`--online-race-gates 90` / `130`): three races in a row with rematches. "Gate Passed!" at every gate, the
  race times table on both games, places 1 and 2 as finished, the same script states on the same round ticks in both logs. No ERROR or
  MISSING.
- **Hall of Meat, hom_univ_01** (TU3's `hall_of_meat`): three rounds, a scored bail in each turn. The leaderboard and the final results
  are the same on both games (RacerB 600, RacerA 500: each player's best bail), every turn ends on the same round tick, then the
  results table and the rematch. A bail in the other player's turn (950 points) does not count.
- **Not run**: more than two games at once (eight racers only in the lab), a race ridden by hand, a player leaving mid-race, the
  shared Skate 2 spots (this PC's test run had no Skate 2 data), the finish camera (not drawn, gap 6).
