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
- Both modes again on the tree merged with origin a758ca09 (one race, one Hall of Meat): the same outcome, both games in step.
- **Not run**: more than two games at once (eight racers only in the lab), a race ridden by hand, a player leaving mid-race, the
  shared Skate 2 spots (this PC's test run had no Skate 2 data), the finish camera (not drawn, gap 6).

## 7. Scoring and HUD check (2026-12-21; user: "can u pls overlook the scoring system and hud for hall of meat and deathrace pls")

RECOVERED from the mapped TU3 image (private/menu/tu3-mapped.bin, Capstone and tools/ppc_listing):

- **Race manager.** StartRaceStats 0x82856708 -> StartRace 0x8255FDF0: each leg's gates are its SplitTimeTriggers (0x82560BC8), as in
  Skate 2. Update 0x82560170 and UpdateHUD 0x82560468 differ from Skate 2's:
  - Time to finish = distance along the course x 0.111111. A gate already behind the racer is passed over (0x82560790: the signed
    projection 0x82560A88 below 0 moves on to the next gate).
  - Split = own time to finish - the leader's, plus (own race timer - the leader's time) once the leader has finished.
  - Every 30 updates the board gets, for EVERY racer, the place (+0), the finished flag (+59) and the time (+20): the race time once
    finished, else the split. The leader's own split is 0; TU3 never writes the leader's running clock (Skate 2's does).
- **The board's text** (0x8265E158, layout RankNameTime 4): finished -> the time; else place 1 -> `#--`; else the gap with a `+`
  (BuildTimeFormatString 0x8290EB38, flag 2), ID_RACE_LEADER while |gap| <= 1.19e-7 (0x8265DDF8).
- **The race times table** (0x8265E950 / 0x8265F660): BuildTimeFormatString with its hundredths; a time below 0 is ID_RACE_DNF.
- **What an online race shows**: the script itself hides the position bar (HUD2.Show 15) and the timer (HUD2.Show 0) when the board comes
  up, so the board alone is right.
- **StartRaceStats' 4th argument** is an indicator group that follows the leader (0x82D4F470, AddFollowIndicator's list). Its only traced
  reader is the replay serializer (research/FTL_LEADER.md), so nothing is drawn for it here.

Found and fixed:

1. The race manager never got the racers' positions on TU3's graph (the host kept a tick's frames for Skate 2 graphs only): every split
   was 0, second place showed 0:00.00, and unfinished racers were placed by player number. Now the places and gaps are live.
2. The manager followed Skate 2's rules. `RaceManager::tu3` follows Skate 3's (above); Skate 2's graph keeps its own.
3. The board's time text was a guess (M:SS.cc). It is retail's now. INFERRED still: the format's field widths (`time_text`).
4. The race times table, online and career, shows hundredths, and online DNF for a racer without a time.
5. The board's data had TU3's six rows, so a seventh and an eighth player had none, in every online mode. The movie has eight row clips
   (player_0 .. player_7): the data now grows to eight (HOST).
6. The Hall of Meat bail HUD online showed the total alone. It now has the five rows Party Play has (speed, drop, air time, duration,
   rotation), from the same meters.

Run again after the fixes (two hidden games, local server): race_univ_01 with `--` and `+22.12` on both boards and 08.25 / 12.06 in the
table; hom_univ_01 with a 1,033 bail shown as 100 bone + 933 air bonus and 1,291 / 1,033 on both boards. The unit test is
`mission_objective_runtime` (death_race); the board of eight is in `skate3_hud_colour_check` (by hand).

Looked at and right: Hall of Meat's score (bone + bonus, best of a player's three bails, own turn only), the total equal to the board
after each turn, round and turn marks, the own row's highlight, the results table; the race's "Gate Passed!" and finish text. (The gate marks were called right here too: they
were not, see 8.)

## 8. Gates and tricks (2026-12-21; the user's own test race: "some of the gates for the deathrace are floating")

- **Gates.** The online drawer put the ribbon's shape at the trigger box's centre at its own size, so a gate hung above the ground where
  the box is taller. TU3 scales each axis by 2 x the box's extent / the shape's size (GetTransformMatrix 0x827AF330; CAREER_STORY.md
  "Race gates"), as the career race here already did. Now the same, with no range limit.
- **Style.** AddTriggerIndicator's 4th argument (a tSplineBankObject) was dropped and one fixed ribbon drawn. The keys are kept now
  (`ChallengeContext::TriggerIndicator`): the script gives a gate its RibbonInstance (racegate 624E29026A97C02E), the gate after the next
  RaceGateGreyRibbon where gates may not be skipped (RaceGateSkipable false; not seen on screen), the finish RaceFinalGateRibbon (red). Its 3rd argument, eSk8ChallengeIndicators, read as 0; it is a number now.
- **DeleteGroup** did not take the group's gates, so a gate passed over could stay for the next heat.
- **Tricks.** run_heat/sequencecomplete formats the message's StartTick (the only script that reads it) and stopped there with "bad
  argument #4 to 'format'": a racer's trick points (HeatPoints -> TotalPoints) never counted. The message has it now: the round tick the
  line began at, Time.GetVisualGameTick's clock, which the handler compares it with. The ten base-game races read are RaceType 0; only
  TrickForTime (1) turns a line into time.
- A gap under 0.01 s shows as a bare `+`: TU3's formatter prints neither seconds nor hundredths when both are 0. Kept.
- Checked: two hidden games on race_univ_01 and race_univ_02, screenshots of the whole course; no script errors, both games on the same
  ticks. The lab's race of eight lands a line per racer and counts the eleven marks with their ribbons (`online_death_race_eight`).
- Open (career, not changed): ChallengeBridge::gate_style gives every gate its own RibbonInstance, never RaceGateGreyRibbon.

## 9. The bail's screen effect and the bones x-ray (2026-12-21; user: "u need to add the hom screen effects and the blones xray effect")

Read from TU3's code and data (R unless marked). Both run while the Hall of Meat visuals are on, the local skater is wiping out and no
front end state is active: every Hall of Meat challenge (ChallengeHOMManager 0x82568EE0), and free skate with Game Settings' Hall of
Meat mode. The port had them off in online battles and career challenges (`bit4` in main.cpp); now on there, which also turns on the
broken-bone slow-motion camera there, as TU3.

**Screen effect** (PostFX 0x827F4D28 picks post-effect set 0x193E = bloom, visualfx, effect, full uber; VisualFX_Animation 0x827F5450):
- effect = max(curve(score), curve(seconds)), db.big post_fx / functions_hall_of_meat (65D868CEE4BE7BA4): score 259ACD98CA3CFA0C
  (2,000 -> 0, 15,000 -> 1), seconds 137FD3AE19DDA9A5 (0 -> 0, 1.73 -> 0.62, 5.2 -> 1). Score = bones + bonus, seconds = the whole
  bail (overall wipeout frames / 60).
- The FxMatrix rows go from the default colour_matrix to colour_matrix_hall_of_meat (BBD0B8DAE3AF1522) by the effect: multiply
  (1, 1, 1.2) near and far, contrast 1, no add: a blue tint. bloom_hall_of_meat equals the default bloom.
- hom_slomo_effect (466BD782948828C8): f_Hom_Params = (saturation, 0.8, 0.5, flash), f_Hom_Vig_Params = (0.4, 0.2, 0.2, 0.2). The
  middle two pinch the picture's edges for the whole bail. flash = 1 while a broken bone's 30-tick hold runs, then -0.02 a frame: a red
  edge vignette. TU3 draws 30 frames a second, so the port takes 0.01 a tick.
- Saturation falls 0.1 a frame only while the game time itself is slowed (Simulation +0x7C over 20 ms). That is only ever
  Air.MegaParkAirBugFix's slow motion, never online, and the port has none (PARTY_PLAY.md section 18): it stays 1.

**Bones x-ray** (0x82785C40 builds it, 0x82786E70 per frame, 0x827873B0 draws it from RenderMan 0x827FF7D0 after PostFX::End, before
the front end):
- The marquee model dem_bones_hom: 19 parts for the 25 damage bones (both upper-arm bones one part, spine two and two, face = skull,
  groin = hips), skinned with the skater's own joints.
- A bone under level 2 is hidden; sprain / dislocate (2, 3) (0.8, 0.8, 0.8); break (4, 5) (0.8, 0.05, 0) (rendering /
  hall_of_meat_skeleton F0F9216BB8A17D8C). Of two bones on one part the later one's colour stays.
- The depth buffer is cleared first: the bones show through the skater and the world and hide only each other. The grade is not on them.
- Shader defaulthom (material_character/default_hom), see hom_bones.frag. Not ported: its fog (nothing at a bail's distance).
- The first bone to show in a bail plays its own `fe` sound, once a bail (GlobalFEPlaySound 0x825DFAF0, 25 cues in hom_visuals.hpp). These
  records have no menu sound (id 0) but a HOMTrigger (845A10052522A2FB: 24, 25 or 26; the groin's 0 = none): PlayMenuSound 0x824955B8
  plays it from splice bank slot 2 at the record's level, not before the last one's wait (9DAD777AFEA4E73C, ms) has passed. Slot 2 is one
  of HOM_Set_1..5, picked at random at start up (0x82489118, 0x82489218); nothing ever asks for another.
- characters_marquee 10263E0D8F17DDA2 = false for steak and dr_pepper: no bones.
- Not ported: PauseMan 0x1C's 40-frame freeze (input word bit 3, never set in a Hall of Meat challenge).

Port: `tools/deck_viewer/hom_visuals.hpp` (what to show), `DebugViewer::set_hom_bail` / `set_hom_skeleton` (the picture, the skinning),
`FrameParams::bones` (the pass, hom_bones.vert / .frag). The bones' meshes carry normals and no tangent frame
(read_cas_part_geometry's normals_only makes one). Test: `hom_bail_bonus`. The local skater's bails only. Performance Mode runs no
bloom chain, so it shows the bones but not the picture (as the zombie look).
