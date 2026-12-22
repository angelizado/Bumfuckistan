# Party Play (TU3) in the native port

Branch `party-play` (2026-11-14). Labels: **R** = RECOVERED from TU3 code or data, **I** = INFERRED, **P** = PROVISIONAL / HOST
(the port's own stand-in, not TU3). TU3 addresses are from the partial-symbol IDB (`research/private/tu3/symbols/sk83_tu3.i64`,
worked on a copy: `sk83_tu3-partyplay.i64`, batch tool `research/private/tu3/symbols/partyplay_run.ps1` + `partyplay_find.py`,
outputs under `research/private/tu3/symbols/partyplay/<name>/`).

## 1. How TU3 runs Party Play

- **R** Menu: SinglePlayer > Party Play is FE state 31 (`partyplay/partyplay`, crossbar row 0x8261C57C). `ReceiveInput`
  0x8260F0B8: page 0 players 2..4, page 1 each player's skater (the marquee list 0x830C1220: leaf `characters_marquee` with
  Hash_95E4332C22316FF9 and Hash_9A19F602E62EC9E0 set), page 2 the event, page 3 the location, A: 0x8260F838 sets GM_PartyPlay
  and starts that challenge in its world. Port: `assets/src/pause_submenus.cpp` PartyPlayScreen (2026-10-30), lists now read at
  run time (pause_menu_host.hpp `load_skaters` from db.big, `party_play::locations` from the challenges + missions.big).
- **R** The four events are challenges with a Lua stategraph (db.big `challenge_stategraph`), lists from ChallengeAIManager
  0x82518E50 by challenge type (0x82565B28), with three skipped keys (0x82565CF8):

  | Event | Type | Graph | States | Challenges (base game) |
  |---|---|---|---|---|
  | 0 Spot Battle | 53 | spot_battle | 14 | ots_*_ol (31) |
  | 1 S.K.A.T.E. | 4 | skate | 25 | skate_* (8) |
  | 2 Hall of Meat | 33 | hall_of_meat | 14 | hom_* |
  | 3 1-Up | 32 | 1up | 21 | 1up_* |

- **R** Handlers are `Attrib::Blob` Lua 5.1 chunks (big-endian, 4-byte size_t, float numbers) defining `h_<KEY16HEX>`, called by
  `cMessageHandler::ExecuteScriptedHandler` 0x82D06DF8 from 0x82D05D38 ("global" state first, then the current state) with
  `(self, message, vars, globalvars, extra)`. ChangeState is the closure 0x82D05F10 (queues cEventChangeState); 0x82D05980 runs
  stateexit / stateenter and does nothing for the same state.
- **R** Timers: `cChallengeTimerManager::AddTimer` 0x82D57B20 (frames = (int)(seconds * 60), ids from a counter); `Update`
  0x82D57960 fires `timerexpired {TimerID}` when frames <= 0, checked before the decrement.
- **R** GameMode enum: SinglePlayer 0, OnlineChallenge 1, PartyPlay 2 (BindEnum table, `missions/src/challenge_enums.inc`). In
  PartyPlay the graphs take their "online" branches: `Online.GetNumOnlineSkaters` = the players, `Online.GetSkaterName(i)`,
  `Online.GetLocalPlayerID` = GameInputManager vt+32 (the input player), set by `ChallengeManager.SwitchCamera` /
  `Online.SwitchCamera` (vt+40).
- **R** `GameModule::ResetGame` 0x826D7070 creates `Sk8::PartyPlayUI` (ctor 0x8289AEC0) for GM_PartyPlay; its Hermes handler
  0x8289B0B8 takes message 1221864495 (`ChallengeManager.SetPlayer`: mPlayerIndex, controller) and shows that player's skater.
  Loading: `PartyPlayLoadingState` 0x827086B8 (HUD group "partyplay_challenge").
- **R** Ready screen: `FrontEnd.OpenPressADialog` 0x828545D0 pushes FE state 32 (`partyplay/partyplay_start`, +60 player, +64
  round); `FEPartyPlay.GetRoundText` 0x825BACB0 (ID_PARTY_PLAY_ROUND) and `GetPlayerReadyText` 0x825BAD18
  (ID_PARTY_PLAY_PLAYER_READY). **I**: A closes it and the challenge gets `hudcomplete` (the graphs wait for it in round_setup /
  prepare_follower / countdown).
- **R** Teleports: `AI.RepositionAI` 0x8284A950 -> `cChallengeTeleportManager::TeleportPlayer` 0x82D54C90: with a transition time
  > 0.001 the requests are queued behind one FadeOut (t * 0.5), moved when it ends, then 30 updates and a FadeIn (t * 0.5)
  whose end sends one `teleporttransitionfinished` (section 7);
  `TeleportPlayerNow` 0x82D550A8. `skaterteleportcomplete` (kind 419471395) comes from `PhysOutModule_MissionSystem::Update`
  0x82DF18B0 when the skater was teleported. **I**: not for a player teleported again to the same locator in the same graph
  state entry (`ChallengeRuntime::state_entries`): spot_battle / hall_of_meat's countdown re-teleports everyone on every
  skaterteleportcomplete (it would never end), while 1up's setup_run waits for one from every competitor, including those
  already standing at the waiting spot (an earlier "not when already there" rule stalled 1-Up with 3+ players).
- **R** Trigger volumes: Lua sees `tTriggerVolumeInstanceID` (+8 u64) as a 16-digit lowercase hex string, in `self` fields and
  in `message.VolumeID`. Volumes and locators are in missions.big mission groups (Sim streams 0x00EB0019 volumes, 0x00EB0009
  locations): `assets::load_mission_spatial_index` reads all 401 groups (+70 DLC) in about a second.
- **R** Results: `FrontEnd.Results_SetPlayerData` 0x82854CD8 -> 0x825ECA28 writes 76-byte rows; the HUDComponents natives
  (`HUDComponentsCmdTranslator::Initialize` 0x8265B870) read them: `Results_GetLeaderboardDataBlock` 0x8265E950 (8 items a row:
  rank, int as text, float, +38 string, time, local, row index, name), `Results_GetNumPlayers` 0x8265E888,
  `Results_GetThrowdownType` (+2456; 2 for S.K.A.T.E.), column titles 0x8265F598. The versus results movie is
  `challenge/throwdownresults` (Mission.GetEndMissionThrowDownType 1 = 1-Up frames, 2 = S.K.A.T.E.; GetWinState; GetTitle;
  options A / B / X = slots 0 / 1 / 2).
- **R** End: spot_battle / hall_of_meat `leaderboard` state: Results_* then `SetEndChallengeOption` {Rematch 2, ExitPartyPlay 16,
  AdjustSettings 17} and `OpenContinueRetryDialog` -> `hudcontinue` / `hudretry`; skate `show_results` the same way. The 1up
  party branch calls only `Online.OnlineChallengeComplete` and `Online.LeaveGame` (Flow message 15).

## 2. The port

The Party Play screens (partyplay/partyplay, partyplay/partyplay_start) and their strings come from the "play" DLC pack
(`play_00000000.big`), read at run time like the other DLC front-end movies (pause_menu_host.hpp `load_movie` -> `dlc_fe_file`;
log line "FE movie source/screens/partyplay/partyplay from DLC ..."). Without that pack the port creates no PartyPlayScreen (not
tried without it).

| Piece | Where | Status |
|---|---|---|
| Lua runtime (TU3 chunk widening, cStateGraph order, timers, ChangeState) | `missions/src/challenge_runtime.cpp` | R, done |
| Challenge data from db.big + DLC (self / local / global data, refspecs, schema defaults) | `missions/src/challenge_data.cpp` | R, done |
| Natives (~230: Challenge, ChallengeManager, GameMode, Online, AI, ChallengeTimer, HUD2, FrontEnd Results, Skate, Trick, Teams, Random ...) | `missions/src/challenge_natives.cpp` | R / I per native (comments) |
| Headless game for the lab | `HeadlessPartyGame` in challenge_natives.cpp, `tools/challenge_lab` | P (test driver) |
| The game in the viewer | `tools/deck_viewer/party_play_host.hpp`, main.cpp `==== Party Play ====` | see below |
| Setup menu lists from the game data | pause_menu_host.hpp `load_skaters`, party_play_host.hpp `locations` | R lists; order: base by key, then DLC packs (matches retail; I packs, section 7) |
| Fades (challenge effects, faded teleports, FE loading fader) | `ChallengeFades` (challenge_natives.cpp), drawn by pause_menu_host `set_party_fade` | R (section 7) |
| Intro NIS (fly-through camera, grade, event banner) | party_play_host.hpp `start_nis` / `nis_camera` / `nis_grade`, trick_guide.cpp (ICE take), `HudSpotFoundScreen` (hud_spotfound.cpp) | R data / code, I timings (section 8) |
| Spot visual indicators (blue arrows) | VisualIndicators natives -> party_play_host.hpp `indicator_add`, drawn by main.cpp with `location_ribbon.hpp` | R (section 8) |
| Waiting players' ghosts | main.cpp `party_ghosts` (extra actors), DebugViewer `swap_with_extra_actors`; solid / knocked over: party_ghost_body.hpp | R look, P one simulated skater (section 8); R rules, H split simulation (section 12) |
| Countdown pin (AI.PinAI / UnpinAI) | party_play_host.hpp `pin_player`, main.cpp `control_tick` | R message, I neutral pad |
| Ready screen | `PartyPlayStartScreen` (pause_submenus.cpp), FE blur (normal floors) behind it | R natives, I A -> hudcomplete, I blur request |
| Central messages / timer | hud2/hudcentral, hud2/hudtimer (existing hosts) | R movies |
| 3-2-1-GO | hud2/hudcountdown, `HudCountdownScreen` (hud_countdown.cpp) | R movie / native, I count = whole seconds left |
| Leaderboard (scores, ranks, letters, turn) | hud2/leaderboardhud, `HudLeaderboardScreen` (hud_leaderboard.cpp), `ChallengeHud::Leaderboard` | R data / natives, I SetState order (section 6) |
| No career challenges in a party scene | main.cpp: no MissionHost with `--party-play` | I (GM_PartyPlay) |
| Versus results | `ThrowdownResultsScreen` (end_challenge.cpp) | R rows / options, I throwdown type from challenge type |

Two APT interpreter fixes the results movie needed (shared by every FE movie): (1) a frame action that sends its own clip to
the frame it is running on is not queued again (apt_renderer.cpp `queue_actions` / `run_action`): throwdownresults' constructor
does `mScreen.gotoAndPlay("intro")` from its root frame action, and re-running that action constructed the screen thousands of
times per flush (the game froze at the results); other gotos to the current frame still rerun its actions (core_menu). (2)
`String.slice` (FillData reads the letters with `"#5".slice(1)`; without it every strip showed 0 letters). The movie never calls
IntroComplete, so its input is live once open. Checked with `SKATE3_TEST_THROWDOWN=<frame>` (opens it with two rows) and
`SKATE3_TRACE_THROWDOWN=1` (natives, clip frames / labels): mcSkate1 at label "5" (frame 49) for 5 letters, screenshot.

Viewer host (party_play_host.hpp), **P** where noted:
- **P** One skater on show: at each `SetPlayer` / `SwitchCamera` the skater is swapped in place to that player's pro
  (`DebugViewer::replace_character`, the Free Play picker's way, marquee.big built at run time); each waiting player's spot is
  remembered. TU3 keeps one skater per player in the world.
- **P** Trigger volumes tested at the deck position; enter / exit sets reset for the skater when the graph changes state
  (**I** from cTriggerVolumeManager::ResetTriggerVolumeCollisionState 0x82DD7EB8 callers).
- Gameplay messages from the port's ScoreModule events: sequencebegin, aircompleted (first trick begun in the air; a bailed air
  sends Wipedout=1), sequencecomplete + objectivecomplete for enabled objective groups (1up_sequence_anywhere), wipeout /
  wipeoutalmostover / wipeoutover, skateroffboard.
- Hall of Meat: **R** `Trick.GetHOMScore` reads BailScoringOutData word 299 (PhysOut+60 +13532, see
  `ChallengeHOMManager::WipeoutOverMsg` 0x825694D8) = `WipeoutScorer::GetBoneScore` 0x82DAD448 + the bonus sum 0x82DADA30
  (written by `OutputBailData` 0x82DADC48). **P** The port gives the bone score only, from the existing `BailDamage`
  (UpdateBones 0x82DAE9A8 / DamageBone 0x82DAE6F0 over `scoring_wipeouts/default`); the bonus terms (moving-wipeout and drop time
  graphs, rotation 0x82DAD528, body tweaks, pedestrian / vehicle / DMO entity scorers) are 0. `bonesbroken`: **I** when a bone
  reaches BreakPart (the central 0x82DAF1D8 counts bones newly at level >= 4 into PhysOut+60 +208). Needs the profile's stats
  (`StatsFeed`) to be loaded.
- Fades are drawn (section 7); the intro NIS and its banner play (section 8). **P** NIS scenes with characters (the teams'
  dom_intro, 1-Up's 02_ProChallenge_Cardiel) and highlight reels are not drawn: they complete at once. Speech is silent.
- **P** The random numbers (`Random.GetRandomNumber`) use a fixed-seed generator.

## 3. Modes

### Spot Battle (spot_battle, type 53)
Players take timed turns (`self.TimeLimit`) at the spot; **R** `challenge_running/sequencecomplete`: a line landed without a bail
inside the scoring boundary (`vars.InScoringBoundary`, or `ForceEnableScoring`) is the player's score when it beats it (the turn's
sum when `UseCumulativePoints`), with `HUD2.LeaderboardHUDSetInt` and a re-rank; `vars.NumRounds` from
`GameMode.SpotBattleHOMNumRounds` (**P** 2, the native's answer in the port); end: leaderboard state -> results + Rematch / Exit
Party Play / Change Settings.

### S.K.A.T.E. (skate, type 4)
Leader sets a trick inside `SpotVolumes` within the time limit (fail: out of bounds, repeated trick, bail, time); the follower must
copy it (`wait_for_copy`, compared by the trick's scorable id); a miss gives a letter; five letters eliminates; last player wins.
Central messages: Set the trick, Player N is the leader, Trick set!, Copy the trick, Repeated Trick!, Tricked out of bounds, Bailed!

### Hall of Meat (hall_of_meat, type 33)
Turns of one bail each from the start locator; the turn's score is `Trick.GetHOMScore` at `wipeoutover`; best score per player,
2 rounds; same leaderboard end as Spot Battle.

### 1-Up (1up, type 32)
A player sets a score with a line (`1up_sequence_anywhere` objective, `sequencecomplete`), the next must beat it ("one up") or
gets a letter; letters eliminate; last player wins. In PartyPlay the end is `Online.OnlineChallengeComplete` + `LeaveGame`.

## 4. How it was tested

Headless lab (`skate3_challenge_lab <db.big> <challenge> --party N --auto`, HeadlessPartyGame plays each state with a fixed
policy; no viewer):
- skate_dwtn_01, ots_univ_01_ol, hom_univ_01, 1up_univ_01 with 2, 3 and 4 players: all 12 reach `complete` with 0 Lua errors
  and 0 missing natives (2 players: frames 4703 / 4864 / 9910 / 11677; 4 players: 10933 / 9604 / 19696 / 24043).
- Every base-game party location (72 challenges, 2 players): all finish, 0 errors.
- `--party-all 2` with the 9 DLC packs (`--dlc`): all 90 placed party challenges (base + DLC worlds: Maloof, Danny Way, the
  Dyrdek / Black Box packs ...) finish with 0 errors.
- ctest `party_play_skate_dwtn_01`, `party_play_ots_univ_01_ol`, `party_play_hom_univ_01`, `party_play_1up_univ_01` (3 players).

Hidden viewer runs (`--hidden --mute-audio --no-controller`, a scratch copy of private\profile, one at a time; helper
`party-play-run.ps1` in the session notes folder; pads are `--script-input` files, menus `--menu-input`):
- Menu path (no debug flag): `career/120:screen=PartyPlay` (the crossbar row), select (2 players), down / right / right (player 2
  = pat_duffy), select, right (S.K.A.T.E.), select, select (location 0 = skate_dwtn_01): "PARTY_PLAY 33 skaters from db.big",
  "43 Spot Battle, 12 S.K.A.T.E., 17 Hall of Meat, 18 1-Up" (with the DLC packs), travel to DownTown, the party starts on
  arrival with mike_carroll / pat_duffy, turns alternate, ready screens answered by `ready/F:select`.
Final validated runs (2026-11-14, `--validation`, VK_LAYER_KHRONOS_validation present; every scene `validation_messages=0`;
`ready/F:select` answers the ready screens, `end/F:<select|back|option>` picks Rematch / Exit / Change Settings, `free/600:quit`
ends the scene the party returns to; `SKATE3_PARTY_SHOTS` PNGs):
- Menu path (menu2): crossbar row -> setup (33 skaters; 43 / 12 / 17 / 18 locations incl. DLC) -> skate_dwtn_01 -> travel to
  DownTown -> party starts, ready screens rounds 1..4.
- S.K.A.T.E. (skate11, skate_indu_03, standing-flick pad): letters to 5, versus results (Player 1 rank 1, Player 2 5 letters),
  Rematch -> `show_results -> restarted -> setup_skate`, a second game; 10500 frames.
- Spot Battle (spot2, ots_dwtn_10_ol, DownTown, standing-flick pad): 3-2-1-GO, "Spot Owned!", lines scored in the spot, 2 rounds,
  `leaderboard -> complete` at 11986, Player 1 522 v Player 2 469; Exit Party Play -> back in DownTown without the party.
- Hall of Meat (hom5, hom_univ_01, University; pad with the HOST `launch 14` test command so the skater goes off the pavilion
  roof): 6 turns ended by bails, scores Player 1 8950, Player 2 2850 (bone score), standings + end options; Change Settings ->
  the Party Play setup opens in the returned scene.
- 1-Up (oneup4, 1up_univ_01, University, standing-flick pad): "Player 1, Set Your Score!", "Score Set: 481", "Player 2 is
  Leading the Round: 481 pts", "Player 1 is eliminated", "Player 2 Wins!", versus results (Player 2 rank 1 1 letter, Player 1
  rank 2 3 letters), Exit Party Play.
Fixes these runs found (all committed): the results movie froze the game (APT re-entrant goto) and showed 0 letters
(String.slice); the career MissionHost hid party central messages; Spot Battle's countdown repeated its teleports forever
(teleport-complete reported for a settling skater); 1-Up never saw gameplay (SwitchCamera-only turns); "%s,%d" message
parameters; Spot Battle / Hall of Meat used the throwdown screen (TU3: types 1 / 2 only).

Earlier runs (development):
- S.K.A.T.E., skate_indu_03 (Industrial, `--party-play skate_indu_03:mike_carroll,chris_cole`), pad = a flick from standing
  every 120 ticks cycling through the 28 skater.pat flip / shuvit patterns (no pushing, so the leader stays in the spot):
  "Set the trick" / "Trick set!" / "It's Player 2's turn." / "Trick not copied" x5, `process_round -> show_results` at frame
  7275 ("Challenge Complete!"), the versus results screen with 3 options: row 1 Player 1 rank 1, 0 letters; row 2 Player 2
  rank 2, 5 letters. A pad that pushes leaves the spot ("Tricked out of bounds") and at skate_dwtn_01 the leader bails on every
  attempt, so no letters: use the standing pad for a quick game.

## 5. Not done

- **HUD movies during play**: all hosted (hudabd since section 14, hudthrowmes / dpo / homscoring since section 15). Drawn: the
  leaderboard, the central messages, the timer, the 3-2-1-GO, the ready screen, the results, the S.K.A.T.E. column, the letters, the
  DPO bar and Hall of Meat's bail score.
- The LeaderboardHUD component's own update (which SetState it sends when) was not found; the host's order is INFERRED from the
  movie script (section 6).
- Hall of Meat bonus points (82DADA30): ported in section 17, without the body tweaks, entity hits and heavy landing (PROVISIONAL 0). The `scoring_wipeouts` bonus
  graphs are in research/SCORING_RETAIL_DATA_S3.md 2.3 but their layout offsets (749 / 757 / 549 / 557) are not mapped to
  field hashes.
- Party Play needs the "play" DLC pack (the screens); the 1-Up end after `Online.LeaveGame` offers the party options (INFERRED).
- One skater is simulated (pro swapped per turn); the waiting players stand as see-through actors playing the stock idle
  (section 8); since section 12 their own physical skeleton is solid and is simulated near the live skater (knocked over by TU3's
  wipeout rules), but not as full skaters (no riding, no recovery after a fall). Not drawn: NIS scenes with characters, highlight reels, speech;
  the intro NIS's audio (99_9133_ots_carve) and dutch roll (section 8; the fisheye vignette and the bloom flashes: section 13).
- The ITeleportManager test TeleportPlayer asks first (vt+20, with the location hash: when true it teleports at once and only
  waits 30 updates) was not identified; the port always fades out.
- Locations of DLC worlds whose start locator is only in a `.loc` table (4 of 90) keep no start and cannot be travelled to.

## 6. The leaderboard HUD (hud2/leaderboardhud)

- **R** LeaderboardHUDData (`ChallengeHud::Leaderboard`): `Reset` 0x8266A5D0 (six 60-byte rows at +12: rank = i + 1, int 0,
  team -1, index i, floats 0, name "#", flags 0; count +412 = 0, +560 dirty, +562 teams 0, +563 show players 1). The HUD2 natives
  write: `LeaderboardHUDInit` 0x82851018 (+556 layout, +412 count, +562 teams; per player row+24 "#" + PlayersBackEnd name,
  row+56 = local player, row+8 team), `SetRank` 0x82851598 row+0, `SetInt` 0x82851680 row+4, `SetFloat` 0x828517D0 row+16,
  `SetIgnoreStatus` 0x82851708 row+57, `SetPlayerHighlight` 0x82851B20 row+56, `LeaderboardSetTurn` 0x828513C8 row+58 (with
  its 4th argument only that row), `SetVariantString` 0x82851AA0 -> `SetContestVariantNameString` 0x8266A800 (+424 = the
  localized text; "#Unknown" for ID_COMMON_UNKNOWN or "#Unknown", which Reset passes: corrected 2026-11-15, section 12). The graphs call Reset then Init (skate check_players, spot / hom reset, 1up
  check_players). Layouts (BindEnum 0x8284DF88): IntStringInt 0 (Spot Battle, Hall of Meat), ThrowDown 1 (1-Up), Skate 7.
- **R** The movie's natives (HUDComponentsCmdTranslator): `Leaderboard_GetSetupDataBlock` 0x8265DBC8 [+412, +384, +556, +424,
  +562, online, +563]; `Leaderboard_GetLeaderboardNameBlock` 0x8265E510 [the names in rank order, 2 team names];
  `Leaderboard_GetLeaderboardDataBlock` 0x8265DFD8 [per rank: rank, int, the value text (switch on (unsigned)(layout - 4): 0 time
  0x8265DDF8 of +20, 2 / 5 / 6 distance 0x8265DF38 of +16 ("%.1f" + ID_COMMON_DISTANCE), else FormatNumber of +4;
  ID_SCORE_NOT_COUNTED when ignored, 0x8265DCF0), highlight (+58 in GM_PartyPlay, else +56), the +58 flag, team + 1, the index
  in its team (or rank - 1), +12; then 2 team blocks]. `FELeaderboard.GetVoipStatus` is only used online.
- **R** Movie SetState: 1 Show(true), 2 Show(false), 3 SetupScreen, 4 / 5 RefreshAll, 6 UpdateVOIPIcons. **I** Host order:
  shown while any HUD group has HUD2.Show(group, LeaderboardHUD = 10, true): 3, 1, 5 on show; 3 again when the count or layout
  changes; 5 whenever the data changes; 2 on hide. **P** FormatNumber groups thousands with "," (2,850); the distance
  text layout is not used by Party Play and is an approximation (the time layout: research/ONLINE_HOM_DEATHRACE.md 7).
- Checked (hidden, `--validation`, 0 messages; `SKATE3_PARTY_SHOT_FRAMES` screenshots): S.K.A.T.E. (title, both players, the
  SKATE strips filling as letters come, the turn marker moving), Spot Battle (rank / name / score 522 / 469, the variant line,
  the timer beside it; it stays up with the final standings beside the end options, so the earlier HOST standings message was
  removed), Hall of Meat (2,850 / 2,350), 1-Up (the 1UP strips).

## 7. Checked against a retail capture (RETAIL PP.mp4, 2026-11-14)

The user's retail Party Play video (Spot Battle, The Ninth Dimension, 2 players) against the port:

- **Setup defaults and order.** OnEnter 0x8260EAB8 puts every index at 0; the retail screen opens on John Rattray for every
  player and on "Wrong Hole" for Spot Battle, then steps through Park This, Splitter, Kube Bowl, Sherwin Pool, Drainage Ditch,
  The Carvatron, Grinds of Destiny, Drydocks Duel, The Wall, Twin Pools, The Ninth Dimension, Rock Blocks: exactly the base
  game's challenges by ascending attrib key (ots_dwtn_02_ol 026C54A9930EC93B, ots_indu_03_ol 0CA73BAF.., ...), with none of the
  DLC spots (Twin Spires 0AE9D296.., Money Banks 0F5A39FF.., ...) between them. Skaters: characters_marquee by ascending key
  (john_rattray 01E75E70D00E5847 first). **R** 0x82565CF8 appends one challenge collection to its event's list (types 53 / 4 /
  33 / 32) and 0x82565E10 erases one: a pack's collections are added / removed one by one. The port: base by key, then each
  DLC pack's by key (`ChallengeDatabase::Challenge::source`). **I**: the base walk is in key order and the packs append in load
  order (who calls the pair was not found: no direct reference in the image).
- **Fades** (`ChallengeFades`, used by the viewer host and the lab's HeadlessPartyGame):
  - **R** cChallengeEffectsManager: StartEffect 0x82D5BEB0, update 0x82D5BB80, 0x82D5BFB0 (finish; also Lua
    `Effects.ResetEffect` 0x82D5B860). Four 20-byte slots at +24 (OOB 0, FadeIn 1, FadeOut 2, FadeOutFadeIn 3): active +0,
    finishing +1, time +4, total +8, persistent +12, delay +16. Each 60 Hz update takes 0.016666668 off a running slot and sends
    the fade amount (message -1.4569116e-35f bits, 20 bytes): FadeIn t / T, FadeOut (T - t) / T or 1 once persistent,
    FadeOutFadeIn (T - t) / (T / 2) over the first half and t / (T / 2) over the second; OOB sends its own message. A FadeOut
    that runs out becomes persistent and sends `effectfinished { Effect = 2 }` at once; the others set delay 5, finish when it
    counts out, and the next update clears the slot and sends `effectfinished`. StartEffect while the FadeOut is persistent: a
    FadeOut only repeats its effectfinished, any other effect but OOB clears the FadeOut slot.
  - **R** Faded teleports: TeleportPlayer 0x82D54C90 queues a teleport when the transition is > 0.001 s or one is running; the
    first sets +52 (in transition), +56 = t / 2 and starts FadeOut(t / 2). The effect listener 0x82D55940: FadeOut finished ->
    0x82D55FA8 moves the queue, +60 = 30; FadeIn finished -> +52 = 0, the queue moves, message -2012647376 (16 bytes, no fields:
    `teleporttransitionfinished`). The update 0x82D55A20 counts +60 down and starts FadeIn(+56) at 0. `GetTeleportFadeInProgress`
    0x828402D0 returns +52.
  - **R** FE loading fader (FrontEndManager event entry [1][8]): `Challenge.OpenLoadingScreen` 0x82840578 sets reason bit 1
    (+20) and, below alpha 1 (+12), speed (+16) 1.0 when instant else 0.04; `CloseLoadingScreen` 0x82840460 ->
    0x825E6BF8(fader, 1, 0) clears the bit and, with no reason left and alpha or speed above 0, sets speed -0.04 (-1 when the
    +1 byte asks for an instant close).
  - **I** The fade amount is the black over the game for that update (it is sent again every update while a slot runs, a
    persistent FadeOut keeps sending 1, and nothing runs after `ResetEffect(FadeOut)` while spot_battle's end_turn opens the
    loading screen in the same handler), so the port draws this update's amount and 0 when none was sent. The fader steps once
    per 30 Hz FE update (as the port's FE blur ramp) and stops at 0 / 1. (Corrected in section 8: the fader is not black when a
    party challenge starts; the intro NIS's own black is, and the capture shows the world around the fly-through.)
  - Drawing: the effect fade under the HUD (the retail capture keeps the "Spot Battle" banner over a black world), the loading
    fader over the HUD; **I** both under the ready / end screens.
  - The turn change this gives Spot Battle (as in the capture, about 3-4 s of black): the run's timer -> FadeOut(0.5) ->
    end_turn (2 s, 1.5 s on the last run) -> ResetEffect(FadeOut) + OpenLoadingScreen(true) -> 0.5 s -> countdown -> the
    teleports -> 1 s -> CloseLoadingScreen (0.83 s fade) -> 0.5 s -> the ready screen.
- **The next player at the teleport.** **R** `AI.RepositionAI` 0x8284A950 passes its 6th argument as TeleportPlayer's last:
  instant -> after the move `SetLocalIndex(player)` and, when +48 == 16 (**I** Party Play), the SetPlayer message 1221864495;
  faded -> kept at +64 and applied when the queue moves (0x82D55FA8). spot_battle / hall_of_meat's countdown passes true for the
  active player, so the fade-in already shows the next player (it was swapped in at the later SetPlayer before). The host now
  also keeps the skater position it just set (the countdown calls SetPlayer for each waiting player in the same update).
- **Ready screen per turn.** FE state 32's OnEnter sets the screen every time, so its movie starts fresh and asks
  GetRoundText / GetPlayerReadyText again; the port kept the first movie and every turn read "Player 1 ready!". The screen is
  rebuilt on each open now. **I** The in-game HUD movies are not drawn while it is up (the capture has no leaderboard behind
  "Player 2 ready!" though spot_battle never hides it), as for the pause menu.
- **Countdown pin.** **R** `AI.PinAI` 0x8284ADC8 / `UnpinAI` 0x8284AF20: for a human player's skater (not a network game) the
  simulation broadcaster gets message 2034883265 with byte 1 / 0 and no player id (AI skaters: skater flag 0x4000000). Graphs:
  spot_battle / hall_of_meat pin after the countdown teleports and unpin at challenge_running; skate pins before its ready
  screens and unpins on hudcomplete; 1up unpins in perform_run. **I** The port keeps one flag and gives the skater a neutral pad
  while it is set (the capture shows the skater standing through the 3-2-1).
- **Ready screen overlay.** The capture shows the world blurred and dark behind "Round 1 / Player 2 ready! Press A to
  begin.": the FE background blur. FE state 32's OnEnter 0x8260FD88 only calls SetScreen(68, 0); **I** who requests the blur for
  it was not found. The port holds the blur while the screen is open (and not while the pause menu has it). Corrected on
  2026-11-15 (section 11): at its NORMAL tint floors (90 / 85 / 81), not the dark floor (30) first used here.
- **Timer text.** **R** TimerHUD::UpdateTime 0x82663940 -> GetTimeFromFloat 0x82663BC0: ceil(max(t, 0)) whole seconds, hundredths
  always 0; EA::Localizer BuildTimeFormatString 0x8290EB38 prints a field only when it is non-zero or after a printed field; a
  field's digits are max(its TimeFormatInfo width, the value's digits) and the seconds field is 2 wide. The capture shows "20",
  "19", ...; the port's earlier "0:11.55" text is gone ("20", "1:20", and "02" under 10 s since 2026-11-15, section 11; the first
  version printed "2"). The movie's text
  refresh (SetState 3) is sent only when the whole second changes. This is the shared TimerHUD, so career timers change too.
- Not matched: the opening fly-through (blue-tinted overview, then the "Spot Battle / The Ninth Dimension" banner), the waiting
  player's ghost, the spot's blue chevrons. Round 1 started with Player 2 in the capture: spot_battle draws its start index from
  `Random.GetRandomNumber` (the port's generator has a fixed seed).

## 8. The intro, the spot indicators and the waiting players (2026-11-14)

The retail capture's intro (0.5 s steps): loading screen, about 1 s of black, a 5 s fly-through around the spot (cuts, blue grey
shots with bright flashes and a round fisheye vignette), the last shot with the "Spot Battle / The Ninth Dimension" banner,
a fade to black under the banner, the players at the waiting spot (see-through), black, the ready screen. Blue down arrows
mark the spot once the turn runs.

- **Intro NIS** (R: data and call chain; I: where marked). spot_battle / hall_of_meat `nis_flythrough` runs
  `NIS.EnterNISUsingDefinition(self.NISFlythroughDefinition)` 0x828490C8: the definition (`Sk8::tNISPlaybackDefinition`, 0x34
  bytes: +0 SceneName Text, +4 IgnoreTeleportToLastBreadcrumb, +5 UseLocationOverride, +0x10 / +0x20 the override) is now
  decoded (challenge_data.cpp); an empty SceneName completes at once. ots_dwtn_10_ol -> `ots_dwtn_10_intro`, hom_univ_01 ->
  `HOM_univ_01`. skate / 1up run `ChallengePresentation` groups (AddPresentationGroup 0x82856E00, AddPresentationEvent
  0x82856EE0 -> cChallengePresentationGroup::AddPresentationEvent 0x82DBB458, StartPresentation 0x82856F30 -> director
  0x82DBACA0 / sub_82DBADE8, events in order, then presentationeventgroupfinished); their `IntroPresentationEvents` hold one NIS
  event (type 5; `tChallengePresentationEvent` {Type, Param1, Param2}) naming `skate_indu_03` / `02_ProChallenge_Cardiel`.
  - The scene: miscboot.big `data/scene/scene_000.bin` (big endian 'scen', 104-byte records: +0 hash = trick_guide::scene_hash,
    +4 type, +0x20 length, +0x24 entity count) and its ICE take in scene.big `data/scene/ice_000.bin` (the trick guide's reader).
    NISManager::RunBasicNIS 0x8285E968 starts a black NIS load screen; SceneManagerImpl::UpdateNIS 0x8281FB00 runs the take;
    StopNIS 0x82820978 starts a BLACK_FADE, StopNISTransitionInCallback 0x82820828 / OutCallback 0x828208F0 restore the game and
    send the completion once faded back in.
  - The port's NIS player (party_play_host.hpp): black, the take (its camera on the gameplay camera, its TIME_SCALE), the fade out
    (camera held), the fade in, then the completion (nischallengenotify / the presentation's next event). **I** 0.5 s for the
    load black and for each half of the BLACK_FADE (untraced; the capture shows about that). **P** a scene with characters (entity
    count > 0: dom_intro, 02_ProChallenge_Cardiel) is not played (completes at once). While it plays the pad is neutral and the
    in-game HUD is off (TU3 RunBasicNIS pushes PauseMan state 0xC: the game is paused).
  - The take's grade (R): channel 18 contrast (elements 53-56 far / far midpoint / near / near midpoint, flag 120), 19 saturate
    (57 / 58, flag 121), 20 tint (59-61 near X Y Z, 62-64 far, flags 122 / 123, 124 on), quantised as ICE::RegisterElements;
    ICEUserChannelTint::UpdateFrameEnd 0x8267A840 turns X Y Z into a colour with ICE::XYZ2HSV 0x828ED5C0 (hue = ICE::ATan(Y, X) as a
    16-bit turn, saturation = min(sqrt(X^2 + Y^2), 1), value = Z) and ICELITE::HSV2RGB 0x82C872B8. ots_dwtn_10_intro keys contrast
    0.79, saturate -1 and a light blue tint (near (0.72, 0.78, 1.0)) for 0.846-3.371 s: the capture's blue grey shots. The port
    applies it through the viewer's ICE post-fx look (`set_replay_look`: contrast / midpoint / saturate, the tint as the colour
    matrices' modulate). **I** linear between an interval's keys; flags 122 / 123 read as near / far, both applied when 124 is on.
  - The banner (R trigger, I movie mapping): the take's overlay channel 7 (element 109, per interval) posts cMsgNISFEEvent 0x4EB59F71
    with the eSk8HUDNISState id (ICEUserChannelOverlays::UpdateFrameBegin 0x82675B68); id 2 SpotFound_BottomLeft comes at 5.533 s;
    FrontEndManager::ReceiveNISFEEventMsg 0x825DDA88 -> FrontEndState_NIS 0x825EFFD8 / 0x825F0028 sends the screen state 4.
    `HudSpotFoundScreen` hosts challenge/spotfound (fedata.big): Mission.GetIsPartyPlayMission true, GetTitle = the challenge's
    localized title, SetState 4 at id 2, **I** SetState 5 (its BottomLeft outro) as the BLACK_FADE starts; **I** that the NIS
    state table opens spotfound for id 2 (the table did not decompile; the movie's labels and natives fit).
  - Not done here (done in section 13: the round fisheye / dark circular vignette, the bloom threshold flashes at the cuts), the
    take's audio (channel 33: id 9133 = audio/post.big 99_9133_ots_carve), the
    camera's dutch roll (the trick guide ignores it too). Hall of Meat's takes are camera only (no grade, no banner).
- **Spot visual indicators** (R): VisualIndicators.CreateGroup 0x82D50598, AddIndicator 0x82D500A8 ->
  cVisualIndicatorGroup::AddVisualIndicator 0x82D4F720 (one node per locator: its matrix, the item's ribbon_indicator and
  ribbon_spline_colour keys), RemoveIndicator 0x82D500F8 -> 0x82D4F7E8 (by locator), DeleteGroup 0x82D50628. A
  `tVisualEditorData` item is 80 bytes: +0 type (0 location, 1 spline), +0x10 spline guid, +0x18 Locator, +0x20 ribbon_indicator
  RefSpec, +0x38 ribbon_spline_colour RefSpec. GetVisibleIndicators 0x82D5D478 always takes the running challenge's groups,
  nearest 22 within 400 m. Spot Battle: 4 locators (ots_dwtn_10_vis_1..4), ribbon_indicator `arrow` (spline 0001AE2203E38707 of
  miscload.big visual_indicators_sk82.rx2, Offset (0, 1, 0), not a billboard), colour `default` (visual_indicator_blue /
  _bg_blue). Drawn as TU3's location ribbon (VDWriter::AddLocationRibbon -> VIPresentation 0x827AEF08 -> SplineIndicator; the
  sign-up emblems' code, now shared in tools/deck_viewer/location_ribbon.hpp). **I** the locator's rotation as the shape's axes
  and the Offset added in world space (SetLocalToWorldMatrix 0x827B14E0 not traced). Type 1 items (skate's arena spline): section 14.
- **Waiting players' ghosts**: TU3 draws a skater that is not collidable at opacity 0.5 (sub_8278C4D8; technique `ghost`, a
  depth pre-pass then SrcAlpha / InvSrcAlpha), and Ghost::UpdateActorInfo 0x8266CA50 ghosts a teleported skater standing still
  (R; who spawns the Ghost object offline was not found). **P** One skater is simulated, so each waiting player (placed, not on
  show) stands at his spot as an extra actor: his pro built from marquee.big with his own board, the stock OnBoard bank's
  R_STAND_IDLE2_N_0_CYC stand with a foot down (section 9), opacity 0.5 (the viewer's actor dither, not TU3's blend); ghosts
  at one locator stand 1.5 m apart by their posID (HOST). The viewer's in-place character swap now keeps extra actors
  (DebugViewerOptions::swap_with_extra_actors: each bundle's materials and textures are kept and appended after the new character).
- Also: the pros are read ahead at the start (the swap is ready for each SetPlayer), and player 1 is on show from the start (I).
- Checked (hidden, `--validation`, 0 messages): Spot Battle intro shots (black, cuts, blue grey grade, the banner "Spot Battle /
  Rosalita Park", fade back), the arrows after "Go!", a waiting ghost on its board (fixed camera); whole games of every mode
  (Spot Battle to its end screen, S.K.A.T.E. with its camera-only intro and the waiting ghost beside the active player, Hall of
  Meat with its 5 s fly-through, 1-Up with its character intro skipped); lab --party-all 2 / 4: all 72 finish; ctest 198 / 198.

## 9. Physics mode and the stance while waiting (the user's retail play, 2026-11-14)

- **Normal physics.** Retail Party Play plays Normal, not the profile's Play Mode. R: `Character::PlayerLoaderImpl::ApplyPlayerAttributes`
  0x827D8450 copies the profile's Play Mode (ProfileBackEnd +180; the Options row 0x8260DE60 changes it) into a player's
  PlayersBackEnd row (+172) only when the row's type (+24) is 1, the profile's own player; the party's players keep their row's value.
  I: that value is TU3's factory Normal (the user's play; PAUSE_SUBMENUS.md: the factory Play Mode is Normal). The port loads a
  `--party-play` scene with physics_mode normal (main.cpp, this scene only: the arguments keep the player's mode for the way back).
- **Countdown stance.** The capture's pinned skater stands with one foot on the board and one on the ground. R: AI.PinAI / UnpinAI
  send cMsgPinPlayer (0x7949DAC1; also ForceLocalPlayerStop / ForceLocalPlayerAndAIStop 0x8284AB18 / 0x8284ABF0) ->
  `Sk8::PlayerUI::ReceivePinMsg` 0x82899C90 -> a skater command {player, pin}. The stock graphs (private/stock/data/state): the
  ActionGraph state `OnBoardGeneral/ForceBrake` (ActionGraphIncludes/onboardgeneral.xml, on the AG intent ForceBrake, not while
  teleporting) creates the MG intents Brake + ForceBrake; the MotionGraph goes Brake.Stationary (B_STAND_INTO / CYC) -> `ForceBrake`
  (MotionGraphIncludes/forcebrake.xml: R_STAND_IDLE2_N_0_CYC, mongo R_STAND_IDLE_MONGO_0_CYC), and the ForceBrake intent keeps
  gestures from starting (CharacterGesture). I: the pin command raises that AG intent. The port: `GraphSkater::set_force_brake`
  adds the ForceBrake action intent each tick while the party pin is on (the pad stays neutral too).
- **Gestures while held (2026-12-07, user: "cannot gesture while waiting to start online and PP", "i mean when its doing the 3 2 1").**
  R: ForceBrake does not stop a D-pad gesture starting in play: CharacterGesture's start test is `!(ForceBrake && !bypass)` and the
  bypass (Actor +44 virtual 24) is true outside FE states 55 / 27 (animation/host motion/gesture.cpp, graph_skater.cpp's
  `force_brake_bypass`). The port's hold made the whole pad neutral, so no gesture could start during the 3-2-1 / the ready screen /
  an online round's start. main.cpp's hold now keeps the D-pad's four buttons (the pin still stops the skater: no sticks, triggers,
  face buttons); not during a cutscene (the game is paused) or while the pause menu or Party Play's end options / results are up
  (they take the D-pad). INFERRED: the rest of the pad stays neutral as before. A demo records the pad after the hold, so older
  recordings (zeroed D-pad) replay unchanged. Checked (hidden runs, virtual DS4 pad pressing D-pad Up every 90 frames): Party Play
  Fun Track with Better Party Play's 3-2-1 on (gestures on "3" and "2", foot down), the Press A ready screen, and a solo online
  Spot Battle on a local 0.3.7 skate2-server (`--online-start 3 --online-start-alone`: gestures during the round's 3-2-1).
- **Waiting players.** The capture's waiting player stands the same way. R: ActionGraph `NoInputBrake` (TimeSinceLastInput > 10 s,
  noinputbrake.xml: MG intent Brake) takes an idle skater to the stationary brake stand. The ghosts play R_STAND_IDLE2_N_0_CYC
  (I: the B_STAND tree's leaf).

## 10. The waiting players are fully visible, on the ground (the user's retail play, 2026-11-14)

- The user: the waiting player is completely visible and stands on the floor. The port drew him at opacity 0.5 (section 8) and
  at the raw locator height (floating where a locator sits above the ground). Now: identity look (opaque); upright on the
  locator's heading; stood on the first surface below locator + 1.5 m (a 4 m collision ray down, as the living world's AI
  skaters: HOST ground placement).
- Section 8's TU3 reading stays recovered (sub_8278C4D8 draws a non-collidable skater at 0.5), but it needs a Sk8::Ghost and
  nothing was found that spawns one offline; the capture's see-through skaters were close to the camera. **I** that is a
  near-camera character fade (not traced, not ported).
- Corrected in section 11: the 4 m ray from 1.5 m above the locator missed the floor at ots_dwtn_10 (the locator is 2.8 m up), so
  that waiting player stood in the air at the locator's height; where it hit, the board sank 9 cm into the floor.

## 11. Ready screen darkness, timer digits, the waiting player's wheels (the user's retail play, 2026-11-15)

- **Ready screen darkness (R code, R capture).** The user: the Press A screen is far too dark. FeBlur sub_825C08B0 has two floor
  sets: 90 / 85 / 81 and, with the global flag at Presentation+0x7FFC, 30 / 30 / 30; the tint multiplies both blur passes
  (FE_MENU_REFERENCE.md 3.3), so the world keeps (tint / 255)^2 of its value: x0.125 / 0.111 / 0.101 or x0.014. The retail
  capture (RETAIL PP.mp4, 60 fps, 27.53-27.65 s and 28.47-28.55 s; each frame least-squares fitted against the frame just before
  the screen opens / just after it closes, 800+ flat 10 px blocks outside the text) darkens in equal steps on every channel, x0.893,
  0.597, 0.421, 0.271, 0.159 = tint 240, 195, 165, 135, 105 (15 per FE update; 2 or 3 updates per video frame because the capture's
  game ran at ~145 fps, its counter in the corner), then holds R > G > B at x0.114 / 0.100 / 0.080 (offset -5 / 255: the video's
  black level) and comes back the same way after A. Only the normal floors split the channels; the dark set stays grey at 0.014.
  The port held the dark set; it now holds the normal floors (`hold_pause_blur(false)`): measured x0.124 / 0.111 / 0.101 on its
  own ready screen (spot11 frame 770 v 900), against retail's 0.114 / 0.100 / 0.080 (the video's dark end reads 5-20 % lower;
  the old dark version measured 0.013). **I** who requests the blur for FE state 32 (as before). The port's FE update is 30 Hz
  (11 updates to the floor, 0.37 s); the capture's quicker fade is its frame rate.
- **Timer digits (R).** BuildTimeFormatString 0x8290EB38: a field is max(TimeFormatInfo width, digits) wide and the seconds are 2:
  "02" under 10 s (the user), "20", "1:20". `timer_hud_text` prints "%02d" seconds; rendering_tests checks "02", "09", "20",
  "1:20", "00". **I** the minutes' width 1. In game (timer1, Spot Battle's 20 s TimeLimit): "20" at the turn start, a red "08"
  at 7.5 s. Not compared: under 10 s the movie's state 4 flash fades the digits out about 0.5 s after each change; the capture's
  only timer stretch (38-41 s) ends at "13" (white, solid).
- **Waiting player on the floor (R ray, HOST lift).** The live player's teleport to the same TurnBasedWaitingLocation runs TU3's
  AdjustSpawnPosition (SkaterManager::OnCommand 0x82597A70: 0.75 m above the locator, 500 m down, the retail thin line test). The
  waiting player now uses that ray (TrajectoryWorld::thin_line_hit): at ots_dwtn_10 he moves from the locator's 33.38 m to the floor
  at 30.55 m, where the live player arrives (30.70 = deck 0.15 above). Then the whole pose rises until the lowest corner of the
  board bundle's bind-space box (`extra_actor_bind_bounds`) through its attachment matrix meets the floor: +0.092 m for the
  R_STAND_IDLE2 stand (the 9 cm the wheels sank). HOST: TU3's waiting player is a simulated skater on its wheels; the port's is an
  animated actor, so the board's box stands in for the wheel contact. Side-on fixed camera (wheels3): wheels on the floor, the
  planted shoe on the floor; the log gives the planted foot's toe-base joint 0.038 m and ankle 0.121 m above the floor (inside the
  shoe), the board foot's 0.12 / 0.21 m. spot12 (a whole Spot Battle, 6 turns, results): every waiting player placed the same
  way, 0 validation messages.

## 12. The waiting players can be hit and knocked over; the leaderboard's variant line (the user's retail play, 2026-11-15)

- **The user** (retail capture `M:\videos\Videos\players cant be hit.mp4`, Wrong Hole = ots_dwtn_02_ol, an emulator window at 1280x720): the
  live player ollies at about 5 m/s into the waiting player standing on his board; both bail and lie side by side. The port's
  waiting players were drawn only (no collision).
- **TU3 (R, traced 2026-11-15 on the IDB copy; side-session note party-play-skater-hit.md).** Every party skater is simulated.
  There is no skater-on-skater rule beyond the ordinary skeleton feedback: no skater OnEntityCollision (only Vehicle 82C3C150,
  DynamicObject 82C54618, Pedestrian 82E38FB8), no message, no impulse (Processed2488 bit 21 / 944 is the on-foot walking velocity
  a bail starts from, BAILS.md 9.2, the 1792 block is the AI skaters' trajectory input). SkeletonCollision 82BD4A30: a contact with another skater's riding
  skeleton (group 5) is |relative velocity . normal| x physics_collision SkaterSkeletonScalar (0.5) and makes the ground
  thresholds x SkaterSkaterThresholdScalar (1.5, check_ground 82D8F9E0); a wiping-out skater's ragdoll (groups 6 / 7) is the
  generic case, unscaled against the plain Wipeout_GroundSkeletonMaxContact 8.5. The native group table pairs skeletons (5-5)
  and boards (4-4), never a riding board with a skeleton (4-5). Island::InitWorld 82764FE8 builds a SkaterSkater pipeline.
- **Port** (`tools/deck_viewer/party_ghost_body.hpp`, main.cpp `party_set_shapes` and the tick loop after `lab.tick`):
  - Solid (R shapes): each shown waiting player's skeleton is the skater physics profile's 24 parts (SkaterAssembly, SetUpNormal
    82BE7280: group 5, animated masses) posed on his stand animation through map_animation_parts (anim_parts.hpp; checked: the
    skeleton's hips part 0.921 m above the floor = the drawn HIPS joint), plus his board as one box (group 4, the board bundle's
    bounds); given to the live solve as DeckLab external bodies. The live skater's side is the existing TU3 feedback and wipeout
    checks (it bails or bumps by TU3's rule).
    HOST: a waiting player is solid only once the live skater has been 1.5 m clear of him this turn: the port's one skater changes
    pro where the last player stood, on top of the player who just became a waiting one (TU3 has two skaters there); without this
    the live skater bailed in the intro (conflicting contacts, spot13). A teleport of the live skater (his ticks restart or his hips
    jump 3 m) clears that, and a waiting player not yet simulated is left out while the live hips are within 1 m of his.
  - Simulated near the live skater (H): within 2.5 m between the hips his skeleton runs in a DeckLab of its own with his board,
    driven to the stand pose as the live skater's skeleton is to its animation (update_animation + the four root targets);
    contacts slacken the bone drives for CollisionEffectTime (82BD4A30's timer, the drive weight). The live solve stays the only
    place the two skeletons meet: his parts are refreshed every tick (`party_set_shapes`) and each part takes the velocity the
    live solve gave it (new `DeckLab::SolvedContacts::external_velocities`). Back to the animation past 4 m once still.
  - Knocked over (R rules): TU3's ground check on his side: pose error (PoseErrors 82BEBEA8 over parts 23, 17, 18, 16, 21, 22, 20,
    1) over Wipeout_GroundMaxSquash 0.6, or the strongest contact on a skeleton part (the hitter's part velocity . normal; x0.5
    from a riding skeleton against 8.5 x 1.5 = 12.75, unscaled from a ragdoll against 8.5; arms against ...MaxContactArms 30).
    I: his own velocity is zero (a stationary skater). Then WipeoutGround Enter (wipeout_owner enter 82D3B5E8: SetUpRagdoll,
    board group 7) on that skeleton, and every tick update_weights + ragdoll_strengths (82BEB0C8). H: the bone drives aim at the
    stand pose (TU3: the wipeout state's clips); no control profiles; no recovery: he lies until his next placement (the next turn).
  - Drawn: every joint follows its physical part rigidly (from the stand target while standing, from the fall once down).
  - Diagnostics: `SKATE3_PARTY_GHOST_AHEAD=<m>` keeps the waiting players on the live skater's line until 2.5 m away (tests only);
    `SKATE3_PARTY_TRACE=1` prints the contacts and pushes.
  - Stack (HOST build): main.cpp run_viewer's frame is about 620 KB and the owners it calls add about 200 KB, so the default 1 MB
    main-thread stack was a few KB from overflowing; this work's additions tipped it (0xC00000FD loading the free-play scene after
    a party). The viewer now links with /STACK:16777216 (tools/deck_viewer/CMakeLists.txt); the header's functions are noinline
    and each waiting player's skeleton is on the heap.
- **Checked** (hidden, Wrong Hole at 1280x720, `--validation`, 0 messages; scratch runs hit*/fast*/knock1):
  - a straight push: the live board stops on his board box (no body contact, as the native table);
  - an ollie into his head at 5.6 m/s: he is shoved 0.40 m off his pose (a visible stagger) and stays up;
  - three pushes and an ollie into him: the hitter bails on the contact (requests 1), his ragdoll hits the waiting player's leg at
    8.92 m/s > 8.5, the waiting player falls (hips from 0.92 m to 0.16 m above the floor) and both lie side by side, as the
    retail capture; he stands at his spot again at the next turn.
  - The pure riding-contact path rarely knocks anyone over (x0.5 against 12.75); the retail-like case is the bail into him.
- **The leaderboard's empty line (R).** Retail at Wrong Hole shows the title then the rows; the port showed an empty band under
  the title. LeaderboardHUDData Reset 0x8266A5D0 calls SetContestVariantNameString 0x8266A800 with ID_COMMON_UNKNOWN, which copies
  the literal "#Unknown" (0x821F5A90; also for "#Unknown" itself); the movie's SetupScreen hides the variant line only for
  "#Unknown" / "ID_COMMON_UNKNOWN" (and in 1-Up / S.K.A.T.E.). The port sent "#", so every board without a variant had the empty
  line (Spot Battle spots 01-06, Hall of Meat). Fixed in hud_leaderboard.cpp. Spot Battle sets ID_VARIANT_SESSIONSPOT only when
  the challenge's CumulativeScoring is true (spot_battle reset: `if vars.UseCumulativePoints`): spots 10-14 and dwtn_05 ("Session
  Spot" is right at Rosalita Park, ots_dwtn_10_ol), not 01-06. Side by side with the user's crop at 1280x720: same box.

## 13. Leaving / restarting a party, the next player's stance, the intro's fisheye (the user's retail play, 2026-11-15)

- The user: the waiting players' collision works; there is no way out of Party Play (no menu row); after a turn that ended in a
  bail the next player stood on the wrong foot; the intro needs its fisheye and filters.
- **The pause menu: Restart Challenge / Exit Party Play (R, side notes party-play-pause.md).** The user could not leave Party Play: the
  port showed the career crossbar in a party scene. TU3's crossbar selector `sub_8261B1F0` (run on every open) takes mode 7 for
  GM_PartyPlay with no other condition: "#Party Play" (vtable 0x82303EBC, title 0x82620930), rows SinglePlayer [6 RestartChallenge,
  48 ExitPartyPlay], Create [ReplayEditor], Learn [TrickGuide], Options [GameSettings, SignIn]; its row predicate 0x82620870 enables
  every row. Row dispatch `sub_8261BC30` (jump table 0x8261BD24):
  - ExitPartyPlay (0x8261C5AC): a popup WARNING / ID_QUIT_GAME_MESSAGE_NO_DATA_LOSS ("Are you sure you want to quit?"), ID_COMMON_NO /
    ID_COMMON_YES over the crossbar; No (or B) closes it, the crossbar stays. Yes (`sub_8261CC60`): PlayersBackEnd back to the one local
    player, Flow message 30, `sub_8261AFA0` (unpause, pop the crossbar). Message 30 (StateMainGameFlow::FilterImpl 0x8270B3D0 case 30):
    the loading screen, cChallengeAssetManager::UnloadAll, sGameInfo.gameMode = GM_SinglePlayer, GameModule::ResetGame, the career
    skater's attributes again (ApplyPlayerAttributes(0)), PostLoadingState: no world reload, no teleport. The results screen's Exit
    (EndChallengeOptions 0x825F13F8 case 16, popup 0xD5) does the same.
  - RestartChallenge (0x8261C0E4, the career row's code): popup 0x10C WARNING / ID_OPTIONS_MENU_RETRY_CHALLENGE ("Are you sure you wish
    to restart the current challenge?"), No / Yes; Yes (RetrySelectedCallback 0x8261D600): cActivityManager::RestartMainChallenge(mgr,
    0) 0x82BD2008, unpause, pop. The graph's global/restartchallenge (turn_based_uniform: DisablePauseMenuAndBackpack, restarted ->
    setup) plays the whole challenge again with the same players (I: the restart reaches the graph as that message).
  - When Start opens it (0x825EB998): not while StateManagerFrontEnd+0x82 is set, the byte `Pause.DisablePauseMenuAndBackpack` /
    `EnablePauseMenuAndBackpack` (0x82840A28 / 0x82840A58) set and clear. turn_based_uniform disables it in `initial` and enables it
    at the countdown's timerexpired: no pause in the intro, the ready screen's setup or the 3-2-1 (I: the ready screen is also an FE
    state, which refuses Start).
  - Port: a party scene's crossbar is "#Party Play" (main.cpp `menu_options.crossbar_mode`); the two rows keep the crossbar up and the
    host asks first (`PauseMenuHost::confirm_crossbar_row`, the park flows' sk8popup popup); Yes closes the front end, then Exit leaves
    the party at once (the end screen's district reload at the skater's position, HOST for TU3's in-place unload) and Restart posts
    `restartchallenge` to the graph. Start does not open the menu while the graph has the pause disabled.
  - Over the crossbar (2026-11-16): StateManagerFrontEndBase::OpenPopup puts the popup on the FE's popup list over the current state, so
    the crossbar (state 56) stays up under it. `PauseFrontEnd::push_crossbar_popup` keeps the crossbar drawn and current under the popup,
    gives the popup the input, and Start is ignored while it is up (the popup list, as over the park editor); before, the popup replaced
    the crossbar and the screen behind it was black.
  - The end options' popups (R, FrontEndState_EndChallengeOptions::OptionSelect 0x825F13F8): Exit Party Play (option 16) always opens
    popup 0xD5 (template 0x8302804C + 56 x 213: ID_COMMON_WARNING_TITLE / ID_QUIT_GAME_MESSAGE_NO_DATA_LOSS / ID_COMMON_NO, ID_COMMON_YES,
    callback sub_825F1B08); Retry / Rematch (1 / 2) open popup 0xD9 (template 217: WARNING / ID_REMATCH_CONFIRM_MESSAGE / No, Yes,
    callback sub_825F1A08) when the state's +61 is set, else run sub_825F1A08(0, 1) at once. +61 is FrontEnd.OpenContinueRetryDialog's
    first argument (0x82854360): spot_battle and hall_of_meat pass true, 1up challengeWon, skate true unless the winner is an npc, so a
    party's Rematch asks. Only Yes runs the option; No closes the popup and the end options stay (the state is not popped). Port:
    `EndChallengeScreen` / `ThrowdownResultsScreen::option_for` (the option a button picks, unpicked), `PauseMenuHost::open_end_popup`
    (its own sk8popup ChoicePopup drawn over the end screens), main.cpp asks before the choice and applies it on Yes; the end popup moves
    with the D-pad or the left stick. I: B cancels both (as the crossbar's confirmations); the end screen 1-Up shows after
    Online.LeaveGame (no OpenContinueRetryDialog) keeps +61 clear, so its Rematch does not ask.
  - The popup's No / Yes (R, fixed 2026-11-15 after the user's test: the pad could not move): sk8popup's UpdateInput (movie 0x17E3)
    passes every key but a cancelling AptPrevious to `mcPanel.mMenuPicker.UpdateInput`, which moves the highlight and reports the
    row with `Game.OnMenuHilight(menu, row)`. `assets::ChoicePopup` now forwards up / down and keeps that row (its own clamped step is
    the fallback, I); before, it only stepped its own index, so the highlight stayed on the first option in every ChoicePopup.
- **The intro's fisheye and filters (R pass / shader / texture, I constants).** The retail capture's fly-through shots are barrel-warped
  with a dark round lens edge, and flash white at the cuts. Not an ICE channel: the take keys no FISHEYE (channel 15), and the live
  fisheye block (ICEPostFX +0x130..+0x154) is read nowhere but its WarpMultiplier (+0x150) in SetParameters (side notes
  party-play-fisheye.md).
  - R: the final post pass `sub_827EE180` (from 0x827F50B0 when PostFX+3429) picks its effect from PostFX+3420: 0x80 the
    fisheye + noise program (the session marker's TV static), else 0x20 / 0x1000 `postfx_basictex_fisheyePS` (effect 0x20559385), else
    a plain copy. 0x827F4D28 sets 3420 every frame: 5 in gameplay (plain), 4414 (0x113E: 0x20 and 0x1000) while an NIS runs (the
    NISManager virtual), the ICE post-fx are active, the ICELITE editor is on.
  - R: `postfx_basictex_fisheyePS` (translated ucode, literals c254 (-1, 0.5, 0, 0), c255 (-0.5, -0.8888889, 1, 1.7777778)):
    p = ((u - 0.5) * 16/9, v - 0.5); rr = (u - 0.5)^2 + (v - 0.5)^2; scene = tex(screen, (uv - 0.5) * (Warp.x * rr^2 + Warp.y) + 0.5);
    vig = tex(f_vignette_texture, (VignetteUVOffset.x + 1 - |p| * Warp.z, VignetteUVOffset.y)); out = scene * ((sat(vig +
    VignetteUVOffset.w) - 1) * bTint.y + 1).
  - R: f_vignette_texture is `vignette_gradient.Texture` (PostFX::SetTexturePointers 827ED6A0, PostFX+3048) in miscboot.big
    data/content/textures/globaltextures.rx2: 512 x 2, row 0 black at u < 0.06 rising to white by u = 0.31.
  - I: f_Fisheye_Warp = postfx/main's three floats SetParameters loads into PostFX+0x440 every frame (Hash ..5E35E90C 0.72,
    ..09FC3D00 0.9, ..5DF6C989 1.0): the effect's parameter table binds by a name hash that was not resolved, so the member behind c1
    is inferred; the ICE branch lerps +0x440 with the WarpMultiplier (default 1, read as unchanged). f_VignetteUVOffset (0, 0.25, 0,
    0) and f_bTint (0, 1, 0, 0) (PostFX+0xD66 = 1, as the uber pass's): with Warp.z = 1 the vignette's black edge is at |p| = 0.94,
    which is where the retail capture (2560 x 1440) has it on every clean ray (0.916 - 0.942).
  - Bloom (R data, I / HOST mapping): the take's channel 13 (override 114 on in every interval) writes ICEUserChannelBloom's live
    threshold / intensity (82678780; ICE defaults 1.4 / 0.5). ots_dwtn_04_intro: intensity 1.0, threshold 1.40 -> 0.60 over each
    shot, 0.60 -> -0.23 into the cut (the dip lands on the camera cut, 0.836 s), back to 1.40 within 0.13 s. SetParameters' ICE
    branch halves the live threshold (827F3D20: bloomThreshold * 0.5) before the bloom setup 827EF1F0, whose mapping onto the pass
    was not traced. The port moves the bloom collection's threshold by 0.5 x (take - 1.4) and scales the bloom by intensity / 0.5
    (HOST). Checked against the retail capture's first cut (frame means, Ninth Dimension): the full offset whitened the frame
    0.3 s too early, the take's value used as the threshold stayed far below retail's flash; with 0.5 the bloom builds through the
    shot and washes the frame at the cut like retail (a little weaker at the peak, a little stronger mid-shot). Test aids
    SKATE3_LENS_BLOOM_K=<k>, SKATE3_LENS_BLOOM_DIRECT=1.
  - Port: `renderer/shaders/fisheye.frag` (the program above) as a final pass before the FE blur and the UI (`FrameParams::lens`,
    `VulkanRenderer::set_vignette_texture`, the texture read at run time with the board occlusion sprite); the party host turns it on
    for the whole take (DebugViewer::ReplayLook::fisheye) with the take's bloom (`party_play::Host::nis_bloom`); ICE channels 13 / 15
    now load with the takes (trick_guide.cpp). Test aids: SKATE3_PARTY_NIS_SHOTS=t,t (shots at take times), SKATE3_NO_LENS=1.
    Not done: the take's audio, the dutch roll; SetParameters' VMX use of the ICE fisheye block (fisheyeH/VWarpMultiplier,
    VignetteMultiplier, VUpscaler, WarpMultiplier x 20, WarpPower x 11.25, stored to PostFX +0x1A0 / +0x330..+0x350) was not run
    through vmx_run.py, so whether it changes the shader constants in an NIS is open.
  - Checked (hidden, ots_dwtn_04_ol, retail capture aligned by the banner's onset 23.017 s = take 5.533 s and the first cut 3
    frames later than the take's): the same shots, barrel and round black edge; 0 validation messages.
- **The next player's stance (R chain, I source).** The user: after a turn that ended in a bail (riding switch), the next player
  stood through the 3-2-1 with the wrong foot on the ground. The port has one skater and kept the stance it was in (location
  teleport = the current checkpoint stance), and it never gave a swapped-in pro his own natural stance.
  - R: a party teleport is `cChallengeTeleportManager::TeleportPlayerNow` 0x82D550A8 -> `cTeleportManager::TeleportPlayer`
    0x82864330 / 0x82864038, which in GameMode PartyPlay (sGameInfo.gameMode == 2) always posts `cMsgTeleport` (0x8FCDC5E2: matrix,
    onboard, session-marker byte; no stance) unless the skater takes Actor::Teleport directly. `PlayerUI` 0x82899560 turns it into
    `PlayerTeleportData {player, footForward = PlayerUI+192, matrix, onboard, marker}`; `SkaterManager::OnCommand` 0x82597A70 case 5:
    AdjustSpawnPosition, CensusMan::ClearPoint, `Actor::SpawnFootForwardStance` 0x82592C08 (actor+1876 = foot, the animation's
    given stance), `Actor::Teleport` 0x825926F8 -> ResetToGivenStance. So every turn starts in a spawn stance, never the ridden one.
  - I: PlayerUI+192 is the spawn stance `cMsgSetSpawnStance` (0x8BAC4885, Deliver 0x8238D1B8) last set (StateLoading::SendTeleportMsg
    0x827070C0 posts it before its teleport with the profile's stance); who sets it in a party was not traced. Each TU3 player has
    his own skater with his pro's natural stance, and the user's retail play shows the natural foot down: the port spawns each turn
    in the shown pro's natural stance.
  - Port: at each SetPlayer (`show_player`) the skater takes the pro's natural stance from his characters_marquee leaf (the regular
    flag A43E91B7F8380244, `PauseMenuHost::marquee_regular_stance`, the field Free Play's rows read), and the party teleport asks for
    that stance's leading foot (`GraphSkater::natural_checkpoint_stance`: 1 regular, 0 goofy) instead of the current one. The waiting
    players' stand plays mirrored for a regular pro (the OnBoard bank is goofy-authored; `lw::Pedestrian::base_mirror`), so each
    waiting player stands on his own natural foot too (before: every waiting player stood goofy).
- Checked (hidden, `--validation`, 0 messages): Exit Party Play through its popup leaves for the district in the Career mode (scratch
  pause_exit); Restart Challenge through its popup runs challenge_cleanup -> reset -> the intro -> countdown -> play (pause_restart);
  a whole Spot Battle (stance1: Mike Carroll goofy, stance 0 at each of his turns; Chris Cole regular, stance 1).

## 14. S.K.A.T.E.'s HUD, spawn slots, arena lines; the party's loading stalls (the user's retail play, 2026-11-15)

- **The user** (retail clip `M:\videos\Videos\2026-11-15 16-44-28\2026-11-15 16-44-28_BOTTOM.mp4`, Piers of SKATE = skate_indu_02):
  no multiplier or trick text during S.K.A.T.E.; the tricks are listed down the left side ("Already been done:", then "Set the trick" /
  "Copy the trick" with a right-stick gesture glyph and the trick's name, red when not copied, green when copied); blue lines outline
  the arena on the ground; the port's spawn on the pier was wrong; loading into a party had a bad frame rate.
- **The trick display (R, side notes party-play-skate-hud.md).** skate's `setup_skate/stateenter` calls `HUD2.Show('main',
  TrickDisplayHUD, false)` (and `HOM.EnableHOMVisuals(false)`), `complete/stateenter` turns both back on. HUD2.Show 0x82850138 sets the
  in-game group "main"'s TrickDisplayHUD (gHUDComponentNames[8], movie hud2/trickdisplay2) visible byte; HUDManager2::Update 0x82C0F870
  sends it OnHide and its update 0x82666BC0 stops: no trick text, spins, multiplier or score for the whole game. The port's HUD2.Show
  only knew challenge groups: now `ChallengeHud::trick_display`, and PauseMenuHost::set_trick_display_hidden stops the trick display's
  movie (reset when the party's scene ends). Not done: HOM.EnableHOMVisuals.
- **The ABD column (R).** `hud2/hudabd` (fedata / fedynamic), component ABDHUD (index 14, vtable 0x82305CD8): OnShow 0x82667450 state 1
  (show + update all), OnHide 0x82666FF0 state 2, Update 0x826675E0 while ABDHUDData is dirty: list 4, set trick 5, copy trick 6, list
  visible 7 / hidden 8. The movie reads `HUDComponents.ABD_GetNumTricksInList`, `ABD_GetTrickHalNames` (the names then the spins),
  `ABD_GetTrickSetData` / `ABD_GetTricCopyData` ([HAL name, gesture, spin]), `ABD_GetMoveToUpperPosition` (false) and
  `PlayerStance_IsRegular`, shows a spin as "NAME 360", and compares the copy with the set itself (success / failed animations, the
  FE_SOUND_GESTURE_COPY_SUCCESS / _FAIL cues). The data (HUD2.ABDHUDRefreshSetTrick 0x82852858 / CopyTrick 0x828528D0 / TrickList
  0x82852678, ABDHUDSetListVisible 0x82852AF0): a trick is TrickScoringSettings' HAL name, gFETrickGuideGestures[TrickButtonInputs[0]]
  (58 / 59 -> none) and 180 x |completed air 180s|; empty = "#", "none", 0; the list is the ring of `limit` (at most 5) slots in slot
  order, "#" rows included. Skate.AddTrickToAlreadyBeenDoneList 0x8256CE20 refuses the same trick with the same spin count and advances
  the ring (index + 1 mod limit), setting the set item. Port: `assets::HudAbdScreen` (hud_abd.cpp, a RetailScreen: the localizer,
  sounds, edge offset and gesture_item come with it), `ChallengeHud::Abd` (TU3's ABDHUDData with serials for its dirty bytes), the
  HAL name from the scoring_trick's TrickName_HAL (`ScoreFeed::trick_hal`), the gesture from db.big's scoring_trick
  TrickButtonInputs (`PauseMenuHost::trick_gesture`, Hash_03ACC9F200807B87, read at run time). The skate graph shows ABDHUD in
  round_setup, hides the list while a follower copies (prepare_follower) and deletes the group in complete.
- **Spawn slots (R).** cLocationManager::GetSpawnLocation 0x82910EB0: a locator with spawn slots (its record's +0x60 count, +0x64
  offset; 112-byte entries, the matrix first) gives slot posID, out of range slot 0 moved (0, 0, -5 posID) in world axes; without
  slots the locator moved the same way. The port read only the locator: S.K.A.T.E.'s leader (skate_indu_02_startlocator_01, 6 slots)
  now spawns at slot 0, 11 m further along the pier (where the retail clip has him), the follower at the wait locator's slot 1. Every
  party teleport goes through it (`assets::spawn_location`); the waiting players lost the port's 1.5 m posID spread (HOST).
- **The arena lines (R data, I style).** skate's VisualIndicators item of type 1 names a world-space spline: an EB0021 record in the
  challenge's own mission group in missions.big (skate_indu_02's 2C70170700400002: data/content/missions/skate_indu_02/cSim_Global.xsf,
  the Sim stream, 16 segments, header flags 8; `party_play::Host::arena_spline` searches the group named after the challenge, then the
  groups holding its trigger volumes, every stream; `skate3_attrib_field_probe --arena-splines missions.big GROUP` lists them). The
  port's finder had only taken world-space splines with flag bit 0 or 1; looked up by id it now takes any flags. Built as Spline::InitFromSplineHeader 0x827B0490 does (find_indicator_spline_tu3) and drawn with the location ribbon's
  SplineBlock at the spline's centre on world axes. INFERRED: the item has no ribbon_indicator of its own, so the class's `default`
  collection (D7EDBD362D7D2152) gives the ribbon, as an Attrib lookup of an empty RefSpec does; colour `default` (visual_indicator_blue).
- **Loading stalls (HOST).** SKATE3_FRAME_PROFILE on a party load: the steady frame time equals a party-less scene's; the stalls were a
  2 s frame when the party started (the challenge database and the 471 mission groups read on the game thread) and about 0.6 s per pro
  swap (DebugViewer::replace_character rebuilds and re-uploads the whole visual map), three of them around the intro (the career
  skater -> player 1 in the fly-through, then player 2 and back to player 1 as the countdown's SetPlayer calls go through each player).
  Now: the data is read on a worker from the scene's load (`party_play::Host::prepare`); the scene's own skater is player 1's pro
  (built behind the loading screen, so no swap in the intro); a swap waits until the wanted pro has held for 20 frames (the countdown's
  back-and-forth costs none). A real turn change still swaps once, under the turn change's black.
- **Checked** (hidden, `--validation`, 0 messages; scratch runs skate1..5, pad_skate_push.txt pushes into the arena before each flick):
  the leader spawns on the boardwalk between the banner lamp posts (retail's spot), the blue outline lies on the concrete ahead, the
  column shows "Set the trick", then after the leader's Heelflip "Already been done: Heelflip" and "Copy the trick" with the RS
  gesture glyph and "Heelflip"; the follower's turn hides the list (the Copy block stays); no trick text, score or multiplier. The
  load: no 2 s or 0.6 s stalls through the intro (worst frame 272 ms, the scene's first).

## 15. The other in-play HUD movies: the letters, the DPO bar, Hall of Meat's bail score (2026-11-16)

Traced by a research agent on its own IDA copy (side notes party-play-hud-more.md: addresses, graph pcs, data offsets). Port:
`assets/src/hud_party.cpp` (three RetailScreen hosts of the original movies), fed from `ChallengeHud` in main.cpp like the ABD column.
- **ThrowDownMessageHUD (19, hud2/hudthrowmes) (R).** The movie reads no natives. HUD2.ShowSkateMessage(group, n, skate = true, local =
  false) 0x82850F18 writes the component's data (+16 n, +12 skate, +13 local); its Update 0x82669468 -> 0x826692F8 sends SetState(n)
  (S.K.A.T.E.: the n-th letter) or SetState(n + 5) (1-Up) and plays one native FE sound: S.K.A.T.E. 0x4490DB56 (letters 1..4) /
  0x5221C726 (5); 1-Up letters 1 / 2 / 3: the local player's 0xCB9624A4 / 0x59708C04 / 0xBB725A63, the other's 0x806E8F25 / 0xA64002B7
  / 0x29E6ED21. Update ignores the visibility and no graph shows the component: the movie shows itself (any state but -2). skate gives
  `SkatersList[j].letters`, 1up end_run `(NumLetters, false, CurrentCompetitorIndex == LocalPlayerIndex)`. Port: `HudThrowMesScreen`.
- **DPOHUD (15, hud2/dpo) (R).** A "numerator / denominator" bar with a title and an icon. OnShow 0x82667758 states 1 (SetupDPO) and 3,
  OnHide state 2, Update 0x82667880 only while shown: 3 when dirty. DPO_GetParams (sub_8265D420; IDA's sMethod_DPO_GetParams 0x8265D540 is
  DPO_IsUsingTwoDPOs) = [text A, text B, title, icon, highlight]. The texts (0x8266AF68, each rebuilt only when its value changes; the
  ctor 0x8266ADA8 starts both values at -1): A = FormatNumber(a) (formats Ints 0 / Points 1 / Players 4), "%.1f" + ID_COMMON_DISTANCE
  (3), a time (2); B = ID_COMMON_NUMBER (0) / ID_DPO_STR_POINTS (1) / ID_DPO_STR_FINISHED (4) with b, distance, time. DPOSetParams
  0x82852D20 reads a missing number as 0. SetupDPO moves the bar to 684 - _global.LeaderboardHUD_Height when that is above 163: TU3's
  one _global holds the leaderboard movie's height (leaderboardhud 0x8C10), so the host reads it from that movie. Users: 1-Up (setup:
  DPOSetFormatType Points; each run: title = the round leader's "#name" or the set-score message, params (run best, round best); shown
  at setup_run, hidden at end_round) and Spot Battle's Session Spots (UseCumulativePoints: ID_COMMON_SCORE, (turn score, best total)).
  Port: `HudDpoScreen` (the texts built in main.cpp; Time is PROVISIONAL, no party graph uses it).
- **HOMScoringHUD (13, hud2/homscoring) (R).** Not the graphs' (they only hide it): it lives in the "main" group and PhysOutModule_Hud
  drives it. StartWipeout 0x82774E88 shows it at a bail's start when the physics external-input word has 0x200, UpdateHoM 0x82774828
  writes the data each tick of the bail, ReactivateScoring 0x82774648 hides it when the skater recovers. States 1 / 2 / 3 (show, hide,
  update while shown), 999 / 1000 (a HoM challenge completed in the bail: red background; not in Party Play). Natives HOM_GetScore
  (d+12 = BailScoringOutData word 299), HOM_GetMultiplier, HOM_GetBonusScores / HOM_GetBonusData (five metric pairs: speed, drop, air
  time, bail duration, rotation), HOM_GetBonusCollisionData / HOM_GetBonusCollisionScore (cars, DMOs, pedestrians; [" "] when empty).
  The movie shows a metric only above its threshold (mSpeedThreshold 1, drop 1, air time 5, bail time 1, rotation 9) or with its flag.
  Port: `HudHomScoringScreen`; PROVISIONAL: the score is the bone score (section 5), the metrics and bonuses 0, so the movie shows the
  score alone.
- **HOM.EnableHOMVisuals (R).** 0x82856BE8 -> ChallengeHOMManager (Simulation +0xDC +0x200) 0x82569450: byte +0x2C = the flag (+0x28 = the
  activity when off). The activity's start (0x82568EE0, I: the name) calls it with type == 31 || type == 33, so Hall of Meat has it on
  without Lua; skate's setup_skate / 1up / spot_battle turn it off, skate's complete on. Its reader 0x8275F430 builds the physics
  external-input word: 0xFFFFFFF7 with a main challenge and the flag (0x4 broken-bone slow motion, 0x200 the homscoring HUD, 0x800 HoM
  stats), else 0x1C0, or 0xFFFFF7F7 out of challenges with the Game Settings "Hall of Meat mode" on. Port: `ChallengeContext::hom_visuals`
  gates the homscoring HUD, the broken-bone slow motion (section 17) and, since 2026-12-21, the bail's screen effect and bones x-ray
  (ONLINE_HOM_DEATHRACE.md 9).
- **Checked** (hidden, `--validation`, 0 messages; scratch runs_hud15 / runs_hud16): 1-Up (1up_univ_01) the bar above the leaderboard
  "Set a Score 0 / 0 pts", then "Player 1 115 / 0 pts" during the run (the leaderboard's height moves it up, as SetupDPO does); Hall of
  Meat (hom_univ_01) "THRASHER Hall of Meat 1,450" at the bottom left through each bail, hidden at the recovery (the score through
  FELanguage.GetLocalizedFormatNumberString, the movie adds the '#'); S.K.A.T.E. (skate_indu_02) the big SKATE with the S lit after the
  follower missed the Heelflip.

## 16. S.K.A.T.E.: the timer between turns, a landed-then-bailed set (the user's clip, 2026-11-16)

- **The user** (`M:\videos\Videos\2026-11-16 19-17-52.mp4`, Piers of SKATE): the countdown ran on (red 10, 09, 08 ...) through the
  ready screen into the next player's turn; a 360 Flip landed on the board and bailed straight after showed "Trick set!".
- **The timer (R).** HUD2.StartTimer 0x82850540 points the group's "timer" data at the timer id and makes the timer instance visible
  (+8 = 1); skate's `wait_for_scoring/stateexit` and `wait_for_copy/stateexit` call `HUD2.Show(self.Name, TimerHUD, false)` while the
  ChallengeTimer keeps running until it expires. The port showed any running timer: `ChallengeHud::Timer::group` + StartTimer's
  `shown[0] = true`, and the host draws the timer only while that group's TimerHUD is visible.
- **aircompleted's Wipedout (R).** PhysOutModule_MissionSystem::GenerateScoringMessages 0x82DF0878 sends cMsgAirCompleted (kind
  0x33B34DCC: +16 PlayerID, +20 Wipedout, +24 UsedSessionMarker, +28 FirstScorableId, +32 WasSketchy; cMsgAirCompleted_BuildMessageTable
  0x8239CB58) when the score output's byte +0x3932 is set, which ScoreHolder::RewaredAirSequence 0x82DA6468 does when it pays the air
  (copying AirPeriodData, holder +0x12B0, to the output +0x1CE0). Wipedout = (output +0x2686 == 0) = ScoreHolder +0x1C56 (`landed_ok`),
  cleared when a wipeout, runout or off-board takes the reward inside its 2-frame delay (CheckSequence 82DA3840). skate's
  `wait_for_scoring/aircompleted` ignores a Wipedout air, and its `wipeout` handler fails the leader. The port sent every reward as
  landed: `ScoreEvent::landed_ok` now carries +0x1C56 and party_play_host sends Wipedout = !landed_ok. Test: scoring_retail_vault
  (clean landing 1, wipeout in the reward delay 0).
- **Checked** (hidden, `--validation`, 0 messages; scratch runs_timer2 skate_timer1): the timer goes off at leader_success /
  follower_not_copy and starts again at 15 with the next attempt; a follower's bailed air logged as "bailed out of", not landed.

## 17. Hall of Meat's bail bonus and the broken-bone slow-motion camera (2026-11-17)

- **Before:** the Hall of Meat score (Trick.GetHOMScore = BailScoringOutData word 299) was the bone score alone (section 5, P).
- **The bonus (R).** HoM::WipeoutScorer::Update 82DAE4F0; the bonus sum 82DADA30 (decompiled, scratch
  research/private/tu3/symbols/pp-hom/h1) = the run-up score 82DAD528 + six stored scores (+2052 / +2044 / +2188 / +2184 / +2220 / +2216:
  max rotation, bail speed, current and accumulated drop height / time) + curve(+2180, response strength sum +2092) + curve(+2980,
  moving wipeout frames +2020 / 60) + the pedestrian / vehicle / DMO scorers (+16 / +20 / +24 ->+124). 82DAD528 = curve(+2340, tweak
  entity hits) + curve(+2100, tweak 1 time) + curve(+2740 / +2660, whole spins floor((rotation + 90) / 360) of tweaks 3 / 0) + the
  body tweak score. Both match the Skate 2 port's Skate 3 mode (`skate 2 rust rewrite`, scoring/wipeout_skate3.rs), whose window,
  in-wipeout and air drop code (82DAEDC8, 82DAF1D8, 82DAECB8, EndAir 82DAEBC0, rotation 82DAD640, RotationTracker banking 82DF0CF8)
  the port follows.
- **The curves (R, scoring_wipeouts/default, PointNegGraphData8 from layout +2100, 80 bytes apart):** bail speed (+2820) from 10 m/s
  (750) to 50 m/s (10000); drop height (+2580) from 7 m; airtime (+2500) from 1.5 s; rotation in the window (+2260) from 180 deg, in
  the wipeout (+2900) from 720 deg; moving bail duration (+2980) from 5 s; response strength sum (+2180) 100 at 1 .. 10000 at 10.
- **Port:** `tools/deck_viewer/hom_bail.hpp` (`hom::BailBonus`), stepped once per game tick after the score module (its FrameInput:
  filtered state, air lock, damped centre of mass), with the hips frame (pose part 23) and the wipeout fill's Skeleton +599 / +580,
  State +68 / +69 and bone contacts (airborne = no bone on the world with normal.y > 0.33). The party's HoM score = bone + bonus; the
  homscoring HUD gets the five metric pairs. PROVISIONAL: body tweaks (the wipeout gesture), entity hits and the heavy landing have no
  port source (0); INFERRED: the hips columns' order, the damped COM velocity for the bail speed, which output words the HUD's five
  metric pairs are. Test: `hom_bail_bonus` (12 m/s run-up, 10 m / 1.5 s fall, 6 s bail: 2150 + 1178 + 766 + 5000 = 9094).
- **Broken-bone slow motion (R / I).** 82DAF1D8's end: a bone reaching damage level 4 holds +2036 at 30 ticks, the output's +200 is
  1.0 while it runs (+208 = bones broken this tick). The camera's IsBrokenBoneSlowMo (Subject+688) = output +200 > 0 and the external
  input word's bit 4 (8275F430: 0xFFFFFFF7 with a main challenge whose ChallengeHOMManager +0x2C is set, 0xFFFFF7F7 out of challenges
  with Game Settings' Hall of Meat mode; Skate 2 port publication.rs). The port feeds the camera's WipeOut.SlowMo branch (wipeout_slowmo)
  and, as the Skate 2 port's camera manager does, the first slow-motion frame kicks the one-shot shake x 20. (Corrected in section 18:
  TU3 has no game-time slow motion here; its one is the big-air camera state's.) Checked: the hold in `hom_bail_bonus` (30 ticks); the
  scripted Hall of Meat bails (hom_bonus1 / 2) break no bone and stay under every curve's start (7.9 / 8.9 m/s, 1.1 / 2.2 s, 231 / 275 deg).

## 18. Game-time slow motion; Hall of Meat's score in free skate (2026-11-17)

**Switched off in CE (2026-11-29).** The user called the big-air slow motion a Skate 2 feature added by accident ("we still have the
skate 2 gap slowdown where going into a big ramp like slows you down get rid of that", "its not just skate 2 map its a feature from
skate 2 youve accidentally added to here"). main.cpp no longer reads slowmotion_controller/default, so the camera graph's
SlowMotionController posts no sim rate and the clock stays at 60 Hz on every map. The reader is in git before that commit; the camera
side and sim_rate.hpp are unchanged (the `sim_rate` test still runs). The notes below describe the TU3 behaviour as found.

**Removed from the code (2026-12-11).** The user: "just completely remove the slow motion thing from the game". The camera's
SlowMotionController (camera_rig.cpp `slow`, `slow_rate`, `set_slow_motion`, `take_sim_rates`, CameraSubject `predicted_air_time`),
tools/deck_viewer/sim_rate.hpp, its `sim_rate` test and main.cpp's dispatch / countdown / `sim_rate.speed()` factor are gone: the
game clock is 60 Hz (61.5 with Online Speed; the TAS speed and a replay edit's speed track are separate). The camera graph still enters
Air.MegaParkAirBugFix for its shot. The port described under "Port" / "Checked" below is in git before that commit (branch
`online-physics`). The Hall of Meat broken-bone "slow motion" is a camera shot only (no clock change) and stays.

- **Correction to section 17 (R).** The broken-bone slow motion is a camera shot only: cameragraph_low.xml's WipeOut.SlowMo has just
  CameraChooseShot `wipeout_slowmo`; nothing posts a sim rate for it, and PlayerPhysics +0xDC is not its source. TU3's only senders of
  `cMsgSetSimRate` are `Sk8::Behaviours::SlowMotionController` and the Lua message binding (no retail script posts it: every .big
  searched, research/private/tu3/symbols/pp-slowmo/s1). The Hall of Meat tutorial's "Hold L Trigger to trigger slow motion bails"
  (miscboot English table) has no code found behind it (no L-trigger read reaches the rate, the slow-motion names or the input word).
- **The slow motion TU3 has (R).** The Low graph's one SlowMotionController is `Air.MegaParkAirBugFix` (PredictedAirTime > 2 s, not
  after a grind): Begin 82BB1DD8 / Update 82BB1EE0 / End 82BB20A8 post `cMsgSetSimRate` (+0x10 fSimTime, +0x14 TicksOfSlowMotion).
  Begin: progress 0; Update: time += the graph's dt; while PhysOut Air +184 (the entity's physical +1808, vtable +92, +8) is <= 0 (or
  NaN) progress 0.1 and, before the latch, the pre-prediction time grows; the first positive value is latched; progress = time /
  (pre-prediction time + latched air time); the rate = 1 / (timescale(progress) x (fps_at_scale_one - 60) + 60), 1 tick. End: 1/60,
  0 ticks. Nothing is posted in an online game. slowmotion_controller/default (db.big, read at run time): fps_at_scale_one 35, the
  timescale PointGraphData16 rises from 0 at 0.001 to 1.0 at 0.199 and falls back to 0 at 0.711.
- **The clock (R).** Simulation::OnRequestSetSimRate 82857EC8: 1/60 in a network game; +0x7C = the rate; +0x80 = 0 for exactly 1/60,
  else ticks + 1 (180 for ticks <= 0); ExecutionMan::SetTimerHz((int)(1 / rate + 0.5)). SimUpdate2 8285A3C0 (flags bit 0): +0x80 -= 1,
  at 0 the rate is 1/60 and the timer 60 Hz. So each tick still steps 1/60 s and the game loop wakes at 35..60 Hz: the game slows to
  35 / 60 at the curve's peak. The StateGraph controller runs the old state's End, the new state's Begin, then every Update in one
  frame (the Skate 2 port's skate-core graph/controller.rs).
- **Port.** camera_rig.cpp (`slow`, `slow_rate`, `take_sim_rates`; settings through `set_slow_motion`), tools/deck_viewer/sim_rate.hpp
  (the handler and the countdown), main.cpp: the queue is dispatched at the start of each control tick, the countdown runs before the
  camera tick, the real-time accumulator advances at `timer_hz / 60`. HOST: the port's online speed stands for the network game (no
  slow motion), as the Skate 2 port does. INFERRED: the graph's dt is the tick's 1/60 (the camera graph runs once per tick); TU3's
  queue reaches the handler at the next tick (Skate 2's SimController::Update1). `--script-live` and `--record` still step one tick
  per frame (the slow motion shows in real-time play only); `SKATE3_SIM_RATE_LOG` logs every rate change.
- **Checked.** Test `sim_rate` (the hold, the two-tick reset, End, 0 ticks = 180, the network game). Hidden run slow1 (DownTown,
  `launch 6 90 14`: a 2.87 s KnownAir jump, Air184 2.848 s): the timer goes 59 Hz at tick 124 (Begin at 123, dispatched next tick),
  35 Hz at ticks 154..161 (progress ~0.2), 59 Hz at 213, 60 Hz at 224 (progress 0.59), landing at 293; 0 validation messages.
  The script command `launch SPEED HEADING UP` (UP = vertical m/s) is a HOST test aid.
- **Free skate's Hall of Meat mode (R).** PhysOutModule_Hud::StartWipeout 0x82774E88 sets homscoring's visibility from the input
  word's bit 0x200 (Scoring2's copy), which 8275F430 sets with a Hall of Meat challenge (0xFFFFFFF7) and, out of challenges, with
  Game Settings' Hall of Meat mode (0xFFFFF7F7). The port now runs the bail score (bone score + bonus) and hud2/homscoring outside
  parties with the option on (HOST: a running career challenge counts as 0x1C0). `SKATE3_TEST_HOM_MODE` turns the option on for a
  hidden run. Checked: homfree1 (University pavilion, `launch 32`): "FREE_SKATE HoM score shown", broken-bone camera at tick 126,
  hidden at the recovery with 12,850.
- **The metric rows' text (R).** The movie writes statText with FELanguage natives: speed = GetLocalizedFormatStringCustom
  ("ID_HOM_SPEED_VALUE", String(m/s)), drop = (..."ID_COMMON_METRIC_METERS", m), air time and bail duration = GetLocalizedTime(s) +
  GetLocaleText("ID_COMMON_METRIC_TIME"), rotation = "#". LanguageCmdTranslator: GetLocaleText 0x825AA818 (the localized string),
  GetLocalizedFormatStringCustom 0x825AAAA8 (the pattern with one string argument), GetLocalizedTime 0x825AAC08 (seconds clamped at
  0 -> BuildTimeFormatString 0x8290EB38 with hours / minutes / seconds / hundredths). Field types: FEBackEnd::ProcessSpeed 0x824FE968
  (imperial x 2.25 + ID_COMMON_MPH, metric x 3.6 + ID_COMMON_KMPH, "%s %s"), ProcessDistance 0x824FE848, ProcessTime 0x824FE900
  (+ ID_COMMON_METRIC_TIME). Port: `HudHomScoringScreen` (`units`, `time_text`); the speed row was "undefined" before. INFERRED: the
  time separators ':' / '.', the widths, a field's ".N" as its decimals. Checked: homfree3 frame 440 "30 MPH 3,000" (imperial
  profile), rendering test for `time_text`.

## 19. Hall of Meat: body tweaks, the heavy landing, the drop height (2026-11-17)

- **Body tweaks (R).** UpdateBodyTweaks 82DAD728 (in the air drop 82DAECB8, so only while airborne, before or in the wipeout): the
  PhysOut Trick wipeout gesture (Processed2916 / 2920, WipeoutGestureStickX / Y) past the threshold (scoring_wipeouts
  0x9C494E9614FA5ED6) picks the authored tweak (0x5717CFCCCA59BD47, BodyTweakAttribData 0x18: ID, direction, hold frames,
  points; four in the retail data, tweak 0 = 15 frames / 500 points) within pi / 4 of it; holding the same one counts frames, its
  slot's time and rotation (the combined rotation since +2100), and reaching its hold frames adds its points once. The run-up
  82DAD528 = curve(+2340, tweak-2 entity hits) + curve(+2100, tweak 1's time) + curve(+2740 / +2660, whole spins of tweaks 3 / 0)
  + the points. Ported from the Skate 2 port's wipeout_skate3.rs into hom_bail.hpp; test `hom_bail_bonus` holds tweak 0 for its 15
  frames (500). PROVISIONAL 0: the entity hits (no wipeout entity scorers in the port).
- **Heavy landing (R).** Wipeout request 6 (the bad landing, its value the speed into the ground; the Fill's special wipeout info:
  kind 1 / 2 when the left / right foot was planting, else 0 both feet) -> 82DAEDC8 keeps the feet's speeds 3 ticks -> 82DADB48 on
  entering the wipeout: bone 15 (left foot) curve(+2420, speed) x the damage scale (+3068), bone 14 (left toe) that x the toe scale
  (+3064, 0.4), 19 / 18 the right foot's, through DamageBone 82DAE6F0. Port: main.cpp at Enter WipeoutGround (`BailDamage::hit`,
  `StatsFeed::heavy_landing`). INFERRED: kind 0 (the port publishes no PhysOut Air foot-planting flags).
- **Drop height (fix).** The score feed never set the input's damped COM, so every drop read 0 m (sections 15 / 17's runs). The
  Hall of Meat frame now takes the skater's physical COM (INFERRED: SystemReckoning +64 as the camera subject's Reckoning64).
- **Checked (hidden, free skate with SKATE3_TEST_HOM_MODE, DownTown).** tweak2 (`launch 6 90 14`, manual bail LT+RT+LS+RS at tick
  150, right stick up held): 16,015 = speed 3,770 (15.0 m/s) + drop 1,245 (10.5 m) + air 4,500 (3.08 s) + body tweaks 500 + the
  bones; heavy1 (`launch 2 90 22`, landing on the board): "HOM heavy landing at 21.7 m/s: each foot 31.3 damage", bones broken at
  once (slow-motion camera the next tick), 27,409. 0 validation messages.

## 20. The intro fly-through's dutch roll (2026-11-17)

- **R.** ICECameraMover::UpdateTransformationMatrix 0x828F2C38 passes the take's DUTCH (a 16-bit turn) to CreateWorldCameraMatrix
  0x828F3450: forward = look - eye, the side and up rows from the scene up, then ICE::SinCos(dutch) turns the side and up rows about
  the forward one: the same rotation as the replay's ICELITE matrix, which replay_host.hpp turns into FreeFlyCamera roll = dutch x
  2 pi (exact at any pitch: the unrolled up is the projected world up). Decompiles: research/private/tu3/symbols/trickguide/r5.
- **Port.** main.cpp's NIS camera sets `roll = dutch x 2 pi` (it was 0). The Ninth Dimension intro (ots_dwtn_04_intro) rolls 4.9 deg.
- **Checked against the retail capture** (party-play-fisheye-retail-vs-port.png, the banner shot at take 6.52 s): the orange bar's
  top edge falls 19 px over 400 px in retail (325 -> 344 at x 200..600 of the 800-wide panel); the port's was flat (346 -> 347) and
  now falls 19 px (338 -> 357). Hidden run dutch1: 0 validation messages.
- Still not done: the take's audio (99_9133_ots_carve).

## 21. Better Party Play: the players' names (HOST, 2026-12-03)

User: "in the mod setting theres a section called name that lets you set the 4 names you can have thats show up instead of being
player X". Game Settings > Mods > Better Party Play > Names: Player 1..4, each a typed row (the text entry popup, 16 characters of
letters, digits, space and `-_.!`; "Not set" until typed; an empty entry clears it). Saved in the mod's storage
(local/mod-data/party-play-plus/storage.txt, `name1`..`name4` = `s:<name>`, beside `cutscenes` / `difficulty`).

Where a set name stands instead of "Player N" (only while the mod is on; TU3 has no names, PlayersBackEnd::UpdatePlayerName
0x824FF158 gives every player ID_PARTY_PLAYER_PLAYER "Player {0:d}"):
- party_play_host.hpp `Player::name` (Host::names, read at the party's start: PauseMenuHost::party_names), so everything reading
  `player_name`: Challenge.GetPlayerName / Online.GetSkaterName (the graphs' central messages), the leaderboard HUD's rows, the
  versus results and end screen, the stats line.
- The ready screen (PartyPlayStartScreen::ready_text): ID_PARTY_PLAY_PLAYER_READY ("Player {0:d} ready! Press <B:A> to begin.") with
  the player's "Player N" replaced by the name ("Alex ready! Press A to begin.").
- The setup's player rows (mPartyplay.player0..3.mTitle, the movie writes "Player N" once): rewritten every frame the setup shows
  (PauseMenuHost::sync_party_player_titles, as sync_party_page_title does for the extra pages' label). Since section 22: the
  setup page's player rows (PartyPlaySetupScreen::player_title).

Checked (hidden runs, test folder "Skate 3 Community Edition - bug fixes"): the Names page typed "Alex" / "Sam K" (storage written,
the page shows them); a 2-player ots_univ_01_ol party: "PARTY_PLAY player 1 is "Alex"", the ready screen "Alex ready! Press A to
begin.", the leaderboard "1 Alex / 2 Sam K". Not seen in a run: a central message with a name (none came up in the frames run).

## 23. Better Party Play: Infinite Rounds for a Spot Battle (HOST, 2026-12-04, branch `party-play-ui`)

User: "add infinite rounds to skate 3 maps too and in party play" (after "custom maps need the infinite rounds thing too", the
online option). The settings page has **Infinite Rounds** (On / Off, per process like the 1-Up's Round) on a Spot Battle with
Better Party Play; Start hands it over as round -1 (the round choice's channel: `--party-round -1`, kept across the travel
and the restart). `PartyPlayHost` then runs the battle as online's Infinite Rounds does: `tweaks::EndlessRoundsData`
(`NumRounds` infinity) over the data and `sm::spot_battle_online_graph` (with stub natives for its join: no join in Party
Play). The pause menu's "#Party Play" column gets **End Challenge** first while the battle plays ("PartyEndChallenge",
crossbar facts `party_end`, No / Yes as online's): Yes runs `pc_end_spot_battle_now` at the next update the battle is in a
turn or its countdown (the turn in play ends; `vars.NumRounds` / `self.NumRounds` 0) and the battle ends through its own last
round: challenge_finished, highlight reel, leaderboard, the end screen (Rematch keeps Infinite Rounds).
- RUN (hidden, `ce-online-map\party_ir.ps1`, Skate 1's `skate1_mp_fp_u1_ownspot_18`, 3 rounds of 14 s, solo): round 4 starts
  (frame 2481), End Challenge from the pause menu in it (frame 2841: "taken (state challenge_running)"), countdown ->
  challenge_finished -> highlight_reel -> leaderboard, the Congrats screen.

## 22. The start UI: the Challenge Map pick and one settings page (HOST, 2026-12-04, branch `party-play-ui`)

User: "i want you to be able to use the online challenge map menu to select the challenge and then i want all the settings all in 1
page instead of a bunch of little ones, use the larger ui bg we made for the other mods thing". TU3's own setup (section 1: FE state
31, partyplay/partyplay: players, skaters, event, location, then Better Party Play's difficulty / round pages on the location's
picker) is no longer opened. All of this is **P** (the port's own UI); the lists, rules and start are TU3's as before.

1. **The Challenge Map.** (Its layout since 2026-12-05: section 25.) The Party Play row (and `--menu-screen PartyPlay` before any pick) opens the Challenge Map screen
   (map/challengemap, the one the career and the Online Challenge Map use) with Party Play's listings
   (`PauseMenuHost::fill_party_map`, `PauseFrontEnd::party_map_opening`): a tab an event with the Online Challenge Map's Versus
   labels (ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE / _SKATE / _HOMBATTLE / _1UP), each the event's challenges (the same lists:
   `party_play::locations`, the Skate 1 Spot Battles, the custom maps' boxes) under a header a world, by title:
   - San Van's districts with the Locations tab's titles and order, the cursor on the challenge's start (`MissionHost::party_place`,
     map_offset as the online rows);
   - the DLC worlds by the world list's title, Skate 1's world as "San Van", each custom map as "<map> (custom map)", after them.
     These have no cursor: their spots are not on San Van's map.
   A row's details panel (the challenge's description) has one choice, Set Up Party; picking it (`party:<event>:<index>`,
   `PauseFrontEnd::party_pick`) opens the settings page in the map's place. B on the map: the crossbar.
   Skate 2: Skate 2's own online games are in the same tabs under "<area> (Skate 2)" headers since 2026-12-04 (section 24).
2. **One settings page** (`assets::PartyPlaySetupScreen`, party_play_setup.hpp), drawn on the user's widened Mods card
   (`assets/art/other_panel/other_panel.png`) by `PauseMenuHost::render_settings_grid` (the Mods > Other renderer, generalized):
   - left: Challenge (the event and spot; A goes back to the map), Players (2..4; Better Party Play 1..4), Better Party Play's
     Difficulty (saved `difficulty`), Round (a 1-Up's: All Rounds or one, kept per 1-Up for the session), Cutscenes (saved
     `cutscenes`), Start Party Play;
   - right: Player 1..4, each player's skater (left / right; The Legend first with the mod); a player past the count is dim and the
     cursor passes it. With Better Party Play, A on a player types the name (TextEntryPopup, saved `name1`..`name4`) and the row
     shows it.
   - Up / down walk the rows (the left column, then the right), left / right (X: back) change the value, A the next value, B goes
     back to the map on the same tab and row. The buttons at the bottom say what A does on the highlighted row.
   - The selected value's arrows are the game's own option arrows (2026-12-04, user: "why are you not using the retail arrows these
     look horrid", also for Mods > Other): `source/controls/highlight_selector`'s mArrowleft / mArrowright, a 16x16 chevron
     (texture 444, pointing right; the left one is its mirror) over a 32x16 glow (443), found in the loaded movies by the sprite
     placement names (`PauseMenuHost` init, log `RETAIL_ARROWS`). Drawn chevron 18 px, 7 px off the value; the old drawn chevrons
     only when no movie has them.
   - The picks (challenge, players, skaters, row, rounds) stay for the process: Change Settings at a party's end
     (`--menu-screen PartyPlay`) reopens this page with them, its B the map.
3. Better Party Play's own page (Game Settings > Mods > Better Party Play) is one page too: Cutscenes, Difficulty, Player 1..4
   Name (no Names page). Every key is the one the mod always used (`local/mod-data/party-play-plus/storage.txt`).

The party itself is unchanged: Start hands the same request (challenge, world, start, recipes, difficulty / round / cutscenes) to
main.cpp's travel as A on TU3's location did.

## 24. Skate 2's own games in Party Play (HOST, 2026-12-04, branch `pp-arrows-skate2`)

User: "can you add all the skate 2 challenges basically if you can play it online as a challenge let you play it on PP". Online, this
build plays Skate 2's own Own the Spot, S.K.A.T.E. and Hall of Meat games at San Vanelona's spots (and Death Race; research/ONLINE.md,
`skate2_online_places.hpp`). Each of the first three is now a Party Play row `skate2_<challenge>` in its kind's tab (Spot Battle,
S.K.A.T.E., Hall of Meat), under "<area> (Skate 2)" headers (Waterfront, Old Town ...). Death Race has no Party Play list; Skate 2's
own 1-Ups (net type 4, 10 games) are not played online here, so they are not listed (possible later: the same overlay on TU3's 1-Up).
Needs the user's Skate 2 data and the San Vanelona world (`skate2_world_available`), as the online games do.

- **RECOVERED (Skate 2 db.big, `skate3_challenge_lab <any> <name> --skate2 <Skate 2 db.big> --skate2-own [--fields a,b] [--strings
  text] [--list]`, new):** Skate 2's records name the same fields TU3's spot records set over their templates:
  SpotVolumes / ScoringBoundary / LocalSpotVolumes, TurnBasedAttemptSpawnPoint, TurnBasedWaitingLocation, StartLocation,
  MapStartLocation, VisualIndicators, NISFlythroughDefinition (S.K.A.T.E.: ChallengeBoundary, TurnBasedStartVolume,
  IntroPresentationEvents type 5). Through its templates Skate 2's Own the Spot is TimeLimit 20, NumRounds 3, NumSequencesToEndTurn 2
  (f_1a_01_ots_pj01_books); its S.K.A.T.E. and Hall of Meat TimeLimit 15. Skate 2's Own the Spot and Hall of Meat scripts never
  call SetManualsAreConnectors; its S.K.A.T.E. does (check_players, complete), as TU3's skate graph does (false at the start).
  Online's count: 33 Own the Spot, 10 S.K.A.T.E., 20 Hall of Meat (those whose Location is in BAM_Sim.loc are listed).
- **HOST: TU3's turn graphs, Skate 2's place.** Skate 2's own online script assumes every player on his own skater and votes
  (the online round host runs it); Party Play is one skater passed round, so a Skate 2 game runs on Party Play's own TU3 graph of its
  kind, as Skate 1's battles do: the first placed retail game of the type (`Host::custom_template`, the custom maps' pick; Own the
  Spot 9 -> Spot Battle 53, S.K.A.T.E. 4 -> 4, Hall of Meat 31 -> 33), with `skate2::SpotData` over its record: Skate 2's values for
  the fields above (the turn time, rounds and sequences too; CumulativeScoring false), a place field Skate 2 lacks blanked where
  the TU3 record names a Skate 3 place; IntroNIS blank (TU3's dom_intro is the teams' character scene). The indicators are Skate
  2's own typed items (Opaque, 80 bytes), each with its own look as online draws them (until 2026-12-08 every one took the TU3 item's
  bytes: Fun Track's small ground chevrons, d6c61bc5bc0f285a, became big arrows, b094183c726deb4e; the TU3 look now only fills an
  item without its bytes). It must stay a typed value: only an Opaque value carries its bytes into the script and back to the natives
  (challenge_runtime.cpp), so a plain table with `raw` set reaches VisualIndicators.AddVisualIndicator without them and is dropped
  (skate1_party_play.hpp builds its markers that way). Struct fields come back typed too (NISFlythroughDefinition is Opaque, 64
  bytes). The manuals rule is not taken from the TU3 record.
- The game's volumes and locators: Skate 2's missions.big hull groups, data/big/globallocators.big, the world's BAM_Sim.loc
  (`skate2::spatial`, shared with the online round host's `load_skate2_own`); read on the party's loading worker
  (`Host::prepare(..., challenge)`), not the Skate 3 mission groups. The intro fly-through plays from Skate 2's own scene.big /
  miscboot.big (`Host::scene_dir`), the arena splines from Skate 2's missions.big. The set pieces (RequiredChallengeHull geometry and
  tDMOData objects) show while the game runs, as an online round's (`Host::skate2_hulls`). A party scene has no mission host, so
  main.cpp's set-object step (SKATE2_SET) now runs outside the mission host's block for both, and a party-only hull step
  (MISSION_HULLS party game set) sets the active hulls.
- Titles: Skate 2's string tables through the localizer (as the Online Challenge Map's New San Van tab), else the location's words.
- Arrival: the setup row's start is the online arrival (the place's spawn 0 among the global locators), its heading the spawn's
  forward; travel goes to the SanVanelona world.
- The map: "New San Van: <area> (Skate 2)" headers (order 1500: after San Van's districts and the DLC worlds, before Skate 1's San
  Van), each row's description "Skate 2's own spot in <area>.". NOT FIXED (seen in the hidden runs, every row, Skate 3's too):
  once the list scrolls, the map's small helper box shows "Custom map" (the career Locations tab's custom map district helper,
  custom_challenges.hpp map_district); giving the party rows a helper did not change it (the movie's box keeps its text), so it
  was left as it was.
- RUN (hidden, bug-fix test folder, `--map SanVanelona.skate --party-play skate2_<name>:player`, flick-ollie pad script):
  f_1a_01_ots_pj01_books "Books" runs on ots_dwtn_02_ol (spot_battle): Skate 2's TimeLimit 20, NumRounds 3, NumSequencesToEndTurn 2;
  557 hull groups, 2438 volumes, 3552 locators; fly-through 6.8 s with its overlays; turns at f_1a_ots_pj01_books_challenge_locator,
  the waiting player at the observer locator; 1 indicator (style b094183c726deb4e); 2 set objects; 3 rounds to the results.
  ol_skate_01_ot_plazastairs "Old Town S.K.A.T.E." on skate_indu_02 (skate): its intro presentation skate_OL_01_OT_plazastairs (5 s),
  wait_for_leader, "Set the trick", 1 indicator. ol_hom_01_pj05_fence "Fence" on hom_univ_03 (hall_of_meat): intro 5 s, 3 set objects,
  3 indicators. The map: 63 Skate 2 rows (Spot Battle 42 -> 75, S.K.A.T.E. 11 -> 21, Hall of Meat 16 -> 36).

## 25. The Party Play map is the Online Challenge Map's Versus tab (HOST, 2026-12-05, branch `pp-versus-tab`)

User: "the menu thing for party play why tf are you doing it by district or sorting by challenge just have it as a versus tab and its
organised like retail skate 3 online challenge map exactly ... people have muscle memory for these things and you keep changing shi
that fucks with that". The map no longer has a tab per event with a header per world (section 22 item 1). It is laid out as the Online
Challenge Map's Versus tab (`MissionHost::populate_online_map`; retail's list: research/ONLINE.md "Online Challenge Map: retail's
look"), by `PauseMenuHost::fill_party_map`:
- **Versus**: header Versus: Unranked (`ID_MAP_COMMAND_UNRANKED_VERSUS`), then a row a type in retail's order, each "(count)": Spot
  Battle, Hall Of Meat Battle, S.K.A.T.E., 1-Up (online_competitive 5, 6, 11, 12; labels `ID_MAP_FILTER_CHALLENGETYPES_*`, helpers
  `ID_MAP_HELPER_OL_COMP_*`). Party Play has no matchmaking, so retail's Quick Match rows (and Versus: Ranked, Versus Options) are
  not listed: the type rows are where they are in retail's Unranked block, without the Quick Match row above them.
- **A type's list**: retail's headings, each sorted by title (case aside, a title starting with a digit last): Spot Battles /
  Session Spots (a Spot Battle with CumulativeScoring: `Location::session_spot`, read in `party_play::locations`), Hall of Meat,
  S.K.A.T.E., 1-Up; the DLC worlds' challenges with the rest, as retail lists them; then **New San Van** (Skate 2's own games) and
  **San Van** (Skate 1's Spot Battles), as the online map's parts.
  The San Van rows have the online map's titles (`party_play::skate1::map_title`, shared with it: Skate 1's capitals in Title Case, "Are
  You Nuts?"; was "Skate 1 - ARE YOU NUTS?"). Since 2026-12-10 the challenge's own Title (the banner and the leaderboard's heading,
  Party Play and online) is the same text (`skate1::title` = `map_title`; user: "change all skate 1 challenges to not have the Skate 1 -
  at the start ... THE WALRUS becomes The Walrus"; hidden Party Play run: the leaderboard reads "The Walrus / Session Spot").
- **Custom Maps** (only when a custom map has boxes): the online map's Custom Maps tab, a row a type (Spot Battle, Session Spots, Hall
  Of Meat Battle, S.K.A.T.E., 1-Up), the boxes under their map's title.
- Where it opens: the last pick's list on its row (`ChallengeMapModel::open_child` / `open_child_selected`, consumed by
  `ChallengeMapScreen::open`: the list is pushed as A on its type row does, so B goes up to the type rows); with no pick yet, the
  Versus tab on Spot Battle. The rows, their details panel (Set Up Party) and the settings page are as before.
- The same rule as the online map, so the same difference from the user's RPCS3 video (research/ONLINE.md): the two Mega Compound
  spots (Garden Rail ots_dwmc_01_ol, ots_dwmc_02_ol) have CumulativeScoring true in the user's DLC pack and list under Session
  Spots; the video's copy (a different Mega Compound pack: no Mega Compound 1-Up) shows Garden Rail under Spot Battles. Retail's
  map_category records (spot_battle / spot_battle_session) filter with `return true`, so the data does not say more.
- RUN (hidden, bug-fix test folder, `--menu-input screen=PartyPlay ...`): Versus: Unranked > Spot Battle (75), Hall Of Meat Battle
  (36), S.K.A.T.E. (21), 1-Up (18); Spot Battle: [Spot Battles] Arbor Ledge, Bump Riser, Concrete Playground ... The Ninth Dimension,
  [Session Spots] D.I.Y., Danny's Pool ... Twin Pools, [New San Van] Alphabet ... Winged Bench (no Skate 1 data in that folder's
  config: no San Van part); Hall Of Meat Battle: [Hall of Meat] Bone Tower Bash, Brute Chute ... (the video's order). Picking
  Concrete Playground, Set Up Party, then B: the map back in Spot Battle on Concrete Playground; B again: the type rows on Spot Battle.

## 26. Session Spots for Skate 2's spots, the end of a turn (TU3's 2 s), Better Party Play's 3-2-1 and ready-screen switches (2026-12-05, branch `pp-session-spots`)

User: "maps like fun track in party play are not set as session spots they are in online tho they are set as maps like library exit
we in the comp community call a revert map, find what makes fun track a session map and apply it to each map same with skate 1",
"the end a session spot/1up has a what we call a blackscreen drop where after the timer runs out you have about 2 seconds to finish
your line find the value in TU3 so its not a guess", and "better party play mod, have a toggle for turning off the 3 2 1, and also
add a toggle thats default on for having the thing of pressing A to start in party play".

- **What makes a Session Spot (RECOVERED).** TU3's Spot Battle graph scores cumulatively when the challenge's CumulativeScoring is
  true (sequencecomplete: `UseCumulativePoints`); with it false a turn is a plain one (Library Exit, the "revert maps"), and the
  manuals rule differs too (section 22 / party_play_host manuals). Session Spots: Rosalita Park (NumSequencesToEndTurn 1), Aletown
  Alley (10); plain: Library Exit, The Kink. Skate 2's records carry the same rule as **ContestCumulativeScoring** (17 of the 33
  Own the Spots: f_1a_28_ots_svm05_funpark_ol "Fun Track", alphabet, sewer, boatpool, tech, megapark, stadium, snakebowl, communal,
  permission, pinkmotel, plazafountain, navarette, artstructure ...; read with `skate3_challenge_lab <db.big> <name> --skate2 <Skate 2
  db.big> --skate2-own --fields ContestCumulativeScoring`); the online graft hands it to its game as CumulativeScoring.
- **Fixed:** Party Play's Skate 2 spots (skate2_party_play.hpp SpotData) set CumulativeScoring = Skate 2's ContestCumulativeScoring
  (or CumulativeScoring); before, false for all of them. Log: `PARTY_PLAY scoring: Session Spot (CumulativeScoring)` / `plain Spot
  Battle (not cumulative, as Library Exit)` for every Spot Battle.
- **Skate 1** was already a Session Spot in Party Play and online alike: both run a Skate 1 battle on Rosalita Park's record
  (ots_dwtn_10_ol, CumulativeScoring true) with no manuals rule; Skate 1's own data has no such flag. Checked in a hidden run.
- **The end of a turn (RECOVERED, TU3's own script; the port runs it unchanged).** spot_battle `challenge_running` timerexpired
  (chunk h_6C94E9C37482DE81): when the turn's MainTimer runs out it hides the timer HUD and, unless it is the last run, starts
  `ChallengeTimer.AddCountdownTimer(2.0)` (a constant in the bytecode, LOADK 2.0) as EndRunTimerID; the turn goes on (a line landed
  then still scores: sequencecomplete is still handled in challenge_running); when that timer expires:
  `Effects.StartEffect(FadeOut, 0.5)` and `end_turn` (2 s, 1.5 s on the last run, section 7). So the "blackscreen drop" is 2.0 s
  plus the 0.5 s fade. Headless trace (Rosalita Park): run timer 20 s at tick 489, the 2.0 s timer at 1690, the fade and end_turn at
  1811. The same 2.0 s after the turn's last sequence (sequencecomplete, line 174). Skate 2's online graft (skate2_challenge.cpp
  EndRun) uses the same 2.0. **1-Up (RECOVERED):** no such window. perform_run's timerexpired on ChallengeTimerID (an
  AddHUDCountdownTimer of TimeLimit) goes straight to end_run, whose stateenter pins the skater (AI.PinAI) and takes RunBestScore at
  once; end_run handles no sequencecomplete / objectivecomplete, so a line landed after the timer does not count.
- **Better Party Play switches** (setup page and Game Settings > Mods > Better Party Play; the mod's storage "countdown" / "press_a",
  b:0|1): **3-2-1 Countdown**, Off by default (the 3-2-1 removed, as the mod always did), On keeps the game's countdown
  (`party_play::Host::countdown`); **Press A to Start**, On by default: the ready screen between turns for every player count
  (before: skipped with one player), Off skips it every time (main.cpp, `PauseMenuHost::party_flag`); 1-Up has no ready screen of its own: section 30).
- RUN (hidden, bug-fix test folder): Fun Track (`--map SanVanelona.skate --party-play skate2_f_1a_28_ots_svm05_funpark_ol:player`):
  Session Spot, the ready screen up with one player. Skate 1 mp_fp_u1_ownspot_18 with countdown b:1 / press_a b:0: Session Spot,
  three turns with "ready screen skipped: Press A to Start is off", no 3-2-1 removed. The same with the defaults and A on the ready
  screen: the ready screen each round, "3-2-1 removed" after each. ctest -E world_query_candidate 244/244 (party_play_setup_units
  checks the two rows).

## 27. The 3-2-1 after a round reset; the end of a turn measured in retail footage (2026-12-07, branch `online-sync`)

Reported by a tester through the user: "The 3-2-1 countdown works perfectly the first time. However, after restarting Spot Battle or
1-UP, the countdown no longer works and immediately displays GO! instead" and "The final two seconds seem to be shorter than they
should be. It feels similar to the host player's timer, where you don't really get the full two seconds to land your final two tricks.
This is especially noticeable when playing online."

- **The 3-2-1 after a restart (HOST, fixed).** Better Party Play's round reset (LB + D-pad Up: `Host::begin_fast_reset`) runs the
  graph's setup with every wait expired (`tweaks::fast_forward`) until a run plays. It spared one timer: the countdown's, when this
  game had just removed its 3-2-1 (the GO! hold of section 26's switches). With the mod page's **3-2-1 Countdown** on, nothing removes
  the 3-2-1, so the reset expired the countdown's timer with the other waits and GO! came at once: the countdown worked at the
  game's start and never after a reset. Now `tweaks::fast_forward_keep` names the timer the fast-forward leaves running: the
  countdown's when its 3-2-1 was removed OR is kept (`party_play::Host::countdown`). The reset is instant up to the countdown, which
  then counts the player in as at the start. With the switch off (the default) nothing changes: GO! after the spawn hold.
- **The end of a turn, measured (MEASURED, retail).** The user's own retail Own the Spot runs (`M:\videos\Videos\skate 3 pbs\`
  `ditch 40k.mp4`, `megapark 60k.mp4`, `87 snow.mp4`, `Drydocks 40.4.mp4`; 1080p, 60 fps; frames read one by one, the fade found from
  the mean luma):

  | clip | "01" first shown | timer gone | fade starts | black | timer gone -> fade | fade |
  |---|---|---|---|---|---|---|
  | ditch 40k | 2129 | 2188 | 2308 | 2337 | 120 frames = 2.00 s | 29 frames |
  | megapark 60k | 4003 | 4062 | 4184 | 4213 | 122 = 2.03 s | 29 |
  | 87 snow | 4065 | 4124 | 4248 | 4277 | 124 = 2.07 s | 29 |
  | Drydocks 40.4 | 2295 | 2354 | 2476 | 2505 | 122 = 2.03 s | 29 |

  The timer shows "01" for 60 frames and then goes; "00" is never shown (the HUD rounds up, as `timer_hud_text` does). Lines landed
  after the timer went still scored (ditch: 35,672 at frame 2188, 38,888 at 2230, about 40,000 at 2306). Each whole second of the
  timer lasted 60 frames, so these games ran their timer at 60 Hz (a session with only the local player, research/ONLINE_SPEED.md).
- **This game against that.** The graph's window is the 2.0 s timer of section 26: 121 updates from the run timer's end to the fade
  (headless trace there). The game's timers count updates (TU3 `cChallengeTimerManager::Update` 0x82D57960: one frame a tick), so
  the window's length in real time is the tick rate's: 2.02 s at 60 Hz, and **1.97 s with Online Speed on** (61.5 Hz, the playtest's
  default: research/ONLINE_SPEED.md), where every second of the turn's timer is 0.976 s too (a 20 s turn is 19.5 s: measured in
  the online 1-Up runs of 2026-12-07, 1200 ticks = 1171 frames at 60 fps). Retail with another player in the session ran its timer
  at 62 Hz (the same window in 1.94 s). So nothing is missing from the window itself; with Online Speed on it is 0.06 s shorter
  than in the clips above, and the same as retail's when Online Speed is off. NOT changed: whether a turn's timers should be
  stretched by the Online Speed factor is the user's call (it would be this port's own rule, and cannot be done in an online round
  shared with the Skate 2 port, whose games count the same ticks).
- **Online, one more thing (fixed in the HUD):** research/ONLINE.md "The 1-Up's turn player" (the run timer where this game's own
  play stands).
- RUN: `party_play_tweaks_tests` (now ctest `party_play_tweaks`, missions/CMakeLists.txt; built by hand before) test 5c: after a
  restart, the updates from the reset's HUD2.StartCountdown to the run are 1 without the keep and 183 / 183 / 181 with it (Spot
  Battle, Hall of Meat, 1-Up; S.K.A.T.E. has no countdown), 1-Up's turn reload 252 updates to the run; ALL PASSED. Hidden game
  (`--party-play ots_univ_01_ol:player --party-cutscenes 0 --party-flag countdown=1 --party-flag press_a=0`, a virtual pad pressing
  L1 + D-pad Up every 900 frames): three resets, each `countdown` 188 frames long and "playing again after 192 updates", no
  "3-2-1 removed" line, `SHUTDOWN clean`, 0 validation messages. ctest -E world_query_candidate 246/246.
  NOT RUN: the reset by hand on a pad, the 3-2-1's numbers looked at on screen (the countdown HUD code is unchanged).

## 28. Is the end of a run tied to the tick rate? "Host drops" (2026-12-07, branch `online-sync`)

User: "can you check retail, cause im not sure if the time at the end of a run the time it waits before finishing the round is
it tied to tickrate or not as ive been told its too fast, theres something called 'host drops' that happens where the ending
time is not as long for the host, i believe wispp has a fix for host drops on his build".

- **Yes, it is tied to the tick rate (RECOVERED, TU3; IDA on a copy of the symbol database, decompiles in the session's
  scratchpad).**
  - `cChallengeTimerManager::AddCountdownTimer(float)` 82D57C98 and `AddTimer` 82D57B20 store the time as whole ticks:
    `(int)(time * 60.0f)`. The Spot Battle's `AddCountdownTimer(2.0)` is 120.
  - `cChallengeTimerManager::Update(cTriggerTester const*)` 82D57960: a countdown at `<= 0` sends its expiry and is removed on the
    next update, else it loses one tick (a paused one keeps its count; a count-up timer gains one). No clock is read.
  - `GetTime` 82D57DE0 = ticks x 0.016666668; `TimerHUD::UpdateTime` 82663940 shows that value as it is.
  - Who calls Update: `Simulation::SimUpdate2` 8285A3C0 (from `SimController::Update2`, once per simulated frame) -> the
    challenge system's update 825523E0 -> the activity manager's update 82BD0E98, which calls every sub-controller's virtual at
    +80 = that Update. So a timer counts simulated frames, one each.
  - The simulated frames follow the game's timer: 60 Hz alone; with another player in the session
    `OnlineNetwork::UpdateInputRate` sets it again every update, 58 to 62 Hz, normally 62 (research/ONLINE_SPEED.md). So the
    same 120 ticks last 2.00 s offline or alone (the four clips of section 27: 2.00 to 2.07 s to the fade) and about 1.94 s in
    a retail session with other players.
- **Measured in retail online footage (MEASURED).** Four captures of online S.K.A.T.E. on the campus with two or three players
  (`M:\videos\channel shit\DRK\clips\lSAMl_Skate3_20220505_20-25-35_Trim`, `20220523_17-09-40_Trim`, `20220524_19-25-09_Trim`,
  `20220601_22-24-08_Trim`; 1080p, 30 fps, even frame times), the set-trick timer from 15 to 10, the first frame of each new
  digit: gaps of 29 29 29 29, 29 30 28 29, 31 29 29 29 and 29 29 29 29 frames. Pooled 29.1 frames = 0.971 s a displayed second;
  three of the four are 116 frames for four seconds = 0.967 s, which is 62 ticks a second (0.968 s); 30 frames (real time) is
  ruled out. The solo Own the Spot clips of section 27 show 60 frames a second at 60 fps. So the retail timers run 3.3% fast
  in a session with other players and at real time alone, as the code says.
- **Nothing in the retail script or timer code is the host's alone.** The Spot Battle graph (393 distinct names in its
  handlers) and the 1-Up graph (501) hold no host, latency or ping name: of the online ones only `IsOnline`,
  `OnlineChallengeRoundSyncPoint`, `OnlineChallengeComplete`, `MakeOnlineBonusObjective`, `GetNumOnlineSkaters`. The run timer's
  handler (`h_6C94E9C37482DE81`) is the one of section 26 for everyone. The network's measured latency in frames
  (`INetwork::GetAvgLatency`, vtable +0x28) is stored at `Simulation + 0x94` by `SimController::Update1` (8285C998); of the 1119
  functions that use the Simulation singleton, none reads that field off it (47 have some read at +0x94, all off other
  objects), so it was not found feeding a timer or the HUD. NOT FOUND, then: what makes the retail host's end shorter. What
  the code does give each console of its own is the timer rate above and how far its pad runs ahead of its simulation
  (smallest for the host, whose own commands make no trip): INFERRED only that "host drops" comes from one of those.
- **Wispp's port.** Nothing in it is called host drops (repository, notes and commit subjects searched at v0.3.7). What it
  has: a turn is paced by its own player's game alone, "so its HUD shows exactly its own time" (docs/online/facts.md), the
  0.3.5 changes for Skate 3's 1-Up ("Skate 3 1-Ups have been fixed with full Skate 3 round and timer logic implemented":
  ported here 2026-12-07, research/ONLINE.md "The 1-Up's turn player"), and Online Speed ("forces your game to always be
  slightly faster just like lobbies on original game were", 61.5 Hz).
- **This game.** The same 120 ticks: 2.02 s with Online Speed off, 1.97 s with it on (61.5 Hz; the playtest's default), for
  every player alike, host or not, since a run is counted in its own player's ticks. Until 2026-12-07 a 1-Up's run could
  also lose time to the other players' games (ONLINE.md, same section); that is fixed.
- **The end of a run at real time (HOST, 2026-12-07).** User, to "make the end-of-run window last 2 real seconds even with
  Online Speed on": "Yes, do it". While the end timer of the LOCAL player's own run counts (`vars.EndRunTimerID` names a
  running timer: TU3's own Spot Battle graph, and the Skate 3 rules over Skate 2's script; online only on this game's own
  turn, `online_challenge::Host::local_turn`), the game's clock runs at 60 Hz in place of Online Speed's 61.5 (main.cpp, the
  accumulator's `run_end_clock`; the pad's per-tick read follows the same rate). The ticks are untouched (still 120 and the
  one of the expiry), so every other game of an online round sees the same run: each game paces its own. Without Online
  Speed nothing changes. A 1-Up has no such window (section 26) and is not touched. The game logs each one: `RUN_END the
  run's end: N ticks in S s (...)`. A/B: `SKATE3_RUN_END_TICKS=1` keeps Online Speed through it.
  RUN (hidden, 60 fps, notes folder `ce-online-sync-tools/pp_runend.ps1`, Party Play `ots_univ_01_ol:player`): Online Speed
  on = 121 ticks in 2.017 s and 122 in 2.033 s; with `SKATE3_RUN_END_TICKS=1` = 121 ticks in 1.967 s (twice); Online Speed off
  = 121 ticks in 2.017 s (twice). Two hidden games online (`oneup.ps1 -Challenge`): `ots_univ_01_ol` (TU3's graph) every own
  run 121 ticks in 2.017 s (two on one game, three on the other), `ots_univ_10_ol` (Skate 2's script) 121 ticks in 2.017 s
  on the player whose run ended, nothing on the one watching; the two games' state lines the same, `SHUTDOWN clean`. ctest -E
  world_query_candidate 247/247. NOT RUN: by hand on a pad; against a Skate 2 port player (nothing of it is on the wire).

## 29. Every run gets its 2 s, the last one too (QOL, 2026-12-07, branch `new-mods`)

User: "this is a QOL mod so just rewrite the code and have a dev config.ini thing to turn it off but dont expose to user / theres a
thing at the end of a online challenge in the comp community its gets called challenge and it makes it so the user doesnt the extra
2 seconds you normally get, can you remove that so every round gets 2s extra not just the ones that arnt the challenge yk".

- **TU3's rule (RECOVERED, headless trace `skate3_challenge_lab <db.big> ots_univ_01_ol --party 2 --auto --trace`).** challenge_running
  timerexpired (h_6C94E9C37482DE81) at the run timer's end: removes the timer, hides its HUD and the spot's indicator, then either
  starts `ChallengeTimer.AddCountdownTimer(2.0)` as `vars.EndRunTimerID` (its expiry: FadeOut 0.5 and `end_turn`, section 26) or, on
  the challenge's LAST run, `ChangeState("end_turn")` at once: the last run of a battle has no 2 s. A Session Spot (Rosalita Park)
  the same: its last run 121 updates shorter than the others. `vars.EndRunTimerID` is never cleared (61 after a three-round
  battle). Skate 2's script with the Skate 3 rules (Wispp's SKATE3_SOURCE EndRun, skate2_challenge.cpp kSkate3Source) already gives
  every run the 2 s, the last one included (it leaves out only the fade).
- **Changed (HOST).** `kTu3LastRunWindowSource` (missions/src/skate2_challenge.cpp) over TU3's timerexpired and sequencecomplete:
  the handler's own direct `end_turn` (the last run's) starts a 2.0 s timer of ours (`vars.PcLastRunTimerID`) instead; its expiry
  ends the turn as the last run's own end does (no fade); the game's own window (EndRunTimerID's expiry) passes through untouched.
  Online: `spot_battle_online_graph` carries it (every Spot Battle on TU3's graph online); Party Play: `spot_battle_last_run_graph`
  for every type 53 battle (Skate 3, Skate 2 and Skate 1 spots all run TU3's graph there; Infinite Rounds' graph has it already).
  main.cpp's real-time clock for the end window (section 28) watches PcLastRunTimerID too, so the last run's 2 s are real seconds.
- **The switch (developers only).** config.ini `[dev] last_run_window = off` gives back TU3's rule; on when unset. Not written into
  the shipped config.ini (playtest_config.hpp default_text): the user asked for it not to be shown to players. The game logs
  `LAST_RUN_WINDOW ...` when the key is set and `ONLINE_CHALLENGE the last run's 2 s after the timer: on|off` at each online round.
- **Challenge packs: no window at all (2026-12-14, branch `pack-timer-cut`; user: "the custom smokey challenges make em so they, cut
  off when the timer finishes like skate 2 challenges no extra 2 seconds").** A `cc_` game (Party Play and online) gets
  `kTu3CutAtTimerSource` in place of the last-run wrapper (`cut_at_timer`, whatever the switch): when timerexpired or
  sequencecomplete starts the 2.0 s window (a new `vars.EndRunTimerID`), that timer is removed and the turn ends at once, as TU3 ends
  the last run. The window is started by sequencecomplete in a plain battle (NumSequencesToEndTurn 1: the lab's auto play lands its
  line 60 updates in, so ots_univ_01_ol's runs end by their line, not their timer as the checks above say) and by timerexpired in a
  Session Spot. Checks: `spot_battle_last_run_window` adds the cut graphs (ots_univ_01_ol 60 x6; by hand ots_dwtn_10_ol 1201 x6 against
  1322 x5 + 1201); hidden Party Play cc_s3cv_megapark (22 s, two players): six turns of 1321 frames each, results and leaderboard.
  Online: the lab's online graph only. A CE game of an older build in the same pack round still gives its own runs the 2 s.
- **Online.** Every game of the round runs the same graph, so every CE game of this build gives the last run its window; a game
  without it (an older CE build) would end the last turn 2 s sooner than this one. A Skate 2 port game runs Skate 2's script, which
  already has it.
- **Checks.** ctest `spot_battle_last_run_window` (challenge lab `--last-run-window`, ots_univ_01_ol, 2 players, 6 runs: shipped
  181 x5 then 60; with the window and as the online graph 181 x6; online graph with the switch off 181 x5 then 60), the same by hand
  on ots_dwtn_10_ol (a Session Spot: 1322 x5 then 1201, and 1322 x6 with it). Hidden Party Play (`nm_pp_runend.ps1 -OnlineSpeed`,
  one player, three rounds): three `RUN_END the run's end: 121 ticks in 2.0 s`, the third (last) one new. Two hidden games online on
  the local 0.3.7 server (`nm_oneup.ps1 -Challenge ots_univ_01_ol`): six runs, each game's own three with `RUN_END 121 ticks in 2.017
  s`, the last run's (game A's) among them; both games' state changes at the same ticks; results and the next challenge on both.
  NOT RUN: by hand on a pad; with an older CE build or a Skate 2 port game in the round.

## 30. "Press A to Start" in 1-Up: the host's ready screen before each run (2026-12-08, branch `press-a-1up`)

User: "the press a to start toggle doesnt work in 1 up my guy fix that shi".

- **Why it did nothing (RECOVERED).** The switch (section 26) acts on `FrontEnd.OpenPressADialog`, the graph's own ready screen.
  TU3's 1up graph never calls it: `skate3_challenge_lab <db.big> 1up_univ_01 --party 2 --auto --trace` has 0 calls in 11,712
  frames (setup_run -> countdown -> perform_run -> end_run, the hand-over is `Online.SwitchCamera` and the teleports), where
  ots_univ_01_ol has 6 in 20,000. The 1up graph is the online 1-Up's (each player on his own console), so retail 1-Up in Party Play
  has no ready screen between runs. A hidden 2-player run with the switch Off and with it On was the same: no ready screen.
- **Changed (HOST, Better Party Play only; party_play_host.hpp `ready_1up`).** With the switch On, the host asks for the same ready
  screen itself at each run: in the update the 1-Up's `countdown` state starts (the run's player already on show at the round's start
  spot), after the 3-2-1's removal, it sets `results.dialog = "press_a"` with player = the player on show + 1 and round = the rounds
  Better Party Play has counted + 1 (the graph has no round number: `Telemetry.BeginNewRound` is its only use). main.cpp shows it as
  the graph's own (the name from the mod's Names, the blur, A). While it is up the graph is not updated (no timers, no messages):
  the skater stays pinned, the 3-2-1 (switch On) or GO!'s 0.5 s hold starts after A, and main.cpp keeps the countdown HUD and the
  run's central message ("Player 1, Set Your Score!", "It's Player 2's turn.") back until then. A answers it through `post
  ("hudcomplete")`, which the host keeps (the graph never asked). Not after a round reset (LB + D-pad Up: the fast reset answers the
  others' screens too), every player count, Off = as before.
- **Determinism.** Asked after the update's own work, so a screen answered before the next update (TAS: main.cpp answers every
  ready screen at once) leaves every update as it was. Demo files: the answer is noted as the other screens' (`party_ready a`); a
  file recorded with it carries `party_ready_1up 1` in its header, and a playback of a party file without it (recorded before
  2026-12-08, no ready events in its 1-Ups) runs with `--party-flag ready_1up=0`: no screen asked.
- **Checks (hidden, `party_run.ps1`, 1up_univ_01, `ready/F:select` every 90 frames).** 2 players, switch On: before each of the 7
  runs "1-Up ready screen asked by the host: round 1, player 1 / 2 / 1 ...", the screen up ("Round 1 / Player 1 ready! Press A to
  begin.", screenshot), the countdown held until A (81 frames at the first), then GO! and the run; the central message after A.
  Switch Off: no screen, the state changes as before. One player: a screen before each of his
  own runs ("Player 1, Set Your Score!" after A each time). The 3-2-1 switch On too: the 3-2-1 starts after A (screenshot: "3"
  and "Player 1, Set Your Score!"), the run 88 frames later. ctest -E world_query_candidate 251/251. NOT RUN: by hand on a
  pad; a recorded demo of a 1-Up played back; a TAS in a 1-Up.

## 31. Better Party Play's Scoring Boxes (HOST display, 2026-12-07/08, branch `party-scoring-boxes`)

- The boxes a Spot Battle line must touch are the challenge's `SpotVolumes` (RECOVERED from the spot_battle graph's bytecode:
  entering sets `vars.InScoringBoundary`; leaving with a line begun sets ForceEnableScoring). `challenge_running` does not read
  the larger `ScoringBoundary`. TU3 draws neither.
- Scoring Boxes On (the mod's flag `show_boxes`, off by default, read twice a second) draws each SpotVolume's twelve edges as
  world ribbons (tools/deck_viewer/scoring_boxes.hpp, `party_play::Host::spot_boxes`). HOST; nothing in the rules reads it.
- Data: of the 44 playable Spot Battles in db.big + the packs, 43 have their boxes in the mission groups (41 one, one two, one
  three). `ots_dwgh_01_ol` (Danny Way) misses its box, start and wait locators there.
- 1-Ups: every one (15 base, 5 DLC) has empty SpotVolumes / ScoringBoundary / ChallengeBoundary and the objective
  `1up_sequence_anywhere`. missions.big still holds per-round boxes for two of them, `_1up_univ_01` (5) and `_1up_univ_04` (14);
  no record in db.big holds their ids (a byte search), so they look like leftovers of a cut rule and are not drawn.
- **Online too (2026-12-10, branch `online-scoring-boxes`; user: "driftys scoring areas, are meant to show up in online, they
  dont").** Only Party Play's draw call passed the boxes. `online_challenge::Host::spot_boxes` gives the running round's SpotVolumes
  (Skate 2's own spots, type 9: LocalSpotVolumes too) from its own spatial index; main.cpp's online indicator draw passes them while
  the same switch (`show_boxes`) is on and logs `ONLINE_CHALLENGE scoring boxes drawn N`. A box wider than a world (a challenge
  pack's "area": "anywhere") is not outlined (scoring_boxes.hpp). Checked: hidden game on the local 0.3.7 server, ots_univ_01_ol
  (The Kink): 1 box, its outline round the kink rail; switch off: none; f_1a_02_ots_wf01_artstructure_ol (Skate 2 graph, Swiss
  Cheese Moon): 1 box drawn; each cleared at the round's end.
- **The HUD's colour (2026-12-11, branch `hud-scoring-boxes`; user: "can u make it so the scoring boxes change colour with the
  hud").** The outline takes HUD Colours' glow swatch (what recolours the HUD's blue panels and frames), else its text swatch, else
  its own cyan (HUD Colours at Retail or switched off: as before). `scoring_boxes::hud_colour()` reads `assets::apt_hud_palette()`
  every drawn frame, so a change in the menu shows at once; Party Play and online share the one draw (main.cpp draw_indicators).
  Alpha unchanged. Checked: hidden Party Play runs at The Kink with Red (swatch 4), Lime (9) and Retail.
- **Bounding Box Walls (2026-12-20, branch `scoring-box-walls`; user: "walls u can see and not just the outline of the box ... same
  colour as the box ... a toggle called like bounding box walls ... change the oppacity").** Two rows under Scoring Boxes on the mod's
  page: Bounding Box Walls (`box_walls`, off by default) and Wall Opacity (`box_wall_opacity`, 10..90 % in 10s, 30 to start with),
  read twice a second in draw_indicators. With walls on, `scoring_boxes::append` adds the six faces at that alpha in the outline's
  colour, before the edges, in the same ribbon batch: alpha blended, depth tested, no depth write, no culling (seen from inside too).
  From outside the near and far faces stack, so 70 % looks almost solid. Only shows while Scoring Boxes is on. Checked: hidden Party
  Play at The Kink, walls at 30 % and 70 %, validation 0.

## 32. The Party Play map: no Custom Maps tab, the Game row (2026-12-09, branch `online-sync`)

User (for the Online Challenge Map, which this map copies): "filter by like skate 1 skate 2 skate 3 or custom maps, also dont have a
seperate tab for custom maps just put whatever challenge in its catagory". `fill_party_map`: a custom map's boxes are in their type's
list under the map's title ("<map> Session Spots" for its Session Spots), so the map has the Versus tab only. With two games or more
each type's list opens with Versus Options > "Game: <name>" ("party:filter"); A goes to the next game (`party_game_filter_`, the
games the lists have places of), `take_party_pick` fills the map again and puts the cursor back in the same list on the same row
(it opens no setup page). HOST. Checked (hidden run, pause > Party Play): 181 challenges; Skate 1 26, Skate 2 63, Skate 3 87,
Custom Maps 5 (Example Plaza: Ledge Lord, Bank Session under "Example Plaza Session Spots"). research/ONLINE.md "Custom maps on the
Online Challenge Map; the Game filter".

## 33. Rock Blocks: TU3's manual boxes, and Rock Blocks (Manual) (2026-12-15, branch `rock-blocks-manual`)

User: "rock blocks now player 1 it's a manual map so they can hold a manual and it doesn't drop the points and player 2 it's revert
map ... look at tu3 code and find wtf is wrong w it", "It's whoever is "red" player so the player with the red square", and "add
another version of rock blocks that's the opposite of what rock blocks is ATM".

- **RECOVERED (TU3, names from sk83_tu3 symbols; code read in tu3-mapped.bin).** `Sk8::Challenge::cSequenceConnectorManager`
  (vtable 822FF348; ctor 8256C278) decides each player's manuals rule (the player row byte +116 = ExternalInput +0xAE4 bit 30):
  - `RunMainActivity` 8256C918 (the challenge activity's start; not for ChallengeType 8 Best Trick or 15): when the global data
    has `SetManualAndWalkAsConnector` (= Hash_0661A17AA0E5C774, the name hashed at run time by Attrib::hash64 from the string at
    0x82235520) `SetGlobalManualConnectorForChallenge` 8256C840 gives rows 0..6 its value; true also turns the boxes off (+1104).
    Then `AddSpotVolumes` 8256C738 lists the local data's `ManualWalkConnectInSpotVolumes` (= Hash_0A67561520C85C04, named by
    Num_ManualWalkConnectInSpotVolumes 8255E468; missions/skate2_challenge.cpp calls it "LocalSpotVolumes") and resets each one's
    trigger state (cTriggerVolumeManager::ResetTriggerVolumeCollisionState 82DD7EB8). The per-player counts (+1072, 7 ints) start at 0.
  - `ReceiveTriggerEnterCollisionMessage` 8256CBF0 / `...Exit...` 8256CC60 (message ids 0x5EAD1B62 / 0xE961529A, subscribed in the
    ctor): for a listed volume, `AdjustManualConnector(on, msg.PlayerID)` 8256CB60: the first box entered sets the row to 1 (manuals
    connect), the last one left sets it to 0; leaving the last one while in a manual (Score::IsDoingATrickOfType 82DA1838, type 8)
    sets row byte +117 (the line is ended). Activity end 8256CAB0 sets every row back to 1.
  - Wispp's Skate 2 port has the same manager (`skate 2 rust rewrite` crates/skate2-core/src/challenge/sequence_connector.rs,
    Skate 2 addresses), the same rules.
  - The ids agree: the trigger message's PlayerID is the tester's Actor +1768 (cTriggerVolumeMessageGroup::Update 82DD70E8: tester
    vt+8 82594600 -> Actor vt+44 8258E8E8), and the scoring's row is Actor +1768 too (8275F670: PhysicalPlayerHiLOD vt+104 82DB8860
    -> its +1924, the Actor's IActorQuery (+56, the Actor ctor's Init_IPhysical +36) vt+20 825A1200 -> 8258E8E8).
- **Rock Blocks' data.** ots_indu_02_ol sets SetManualAndWalkAsConnector false (a revert map, as Library Exit) and lists its spot box
  (ots_indu_02_spotvolume_01, 0008938203e38706, the same box as its SpotVolumes; 31.7 x 5 x 11.2 m) as a manual box. So by design
  Rock Blocks is a manual map inside its spot and a revert map outside it. ots_dwtn_01_ol and ots_indu_01 / 03 / 04 / 05_ol list
  manual boxes too; univ_01..05 and dwtn_02..04 / 06 do not (challenge_lab --all-fields).
- **What can break it (RECOVERED code, INFERRED effect).** The Spot Battle graph's `challenge_running` stateenter calls
  `Trigger.ResetTriggerVolumeState` on every SpotVolumes box at each turn's start; cTriggerVolumeMessageGroup::ResetTriggerVolumeState
  82DD7018 erases the box from every tester's "inside" list and posts no exit. A skater still marked inside then gets a second enter
  (count 2) or never gets its exit, so its count cannot get back to 0: its manuals connect everywhere until the challenge ends.
  The connector manager is never told about the reset.
- **Why only the red player (INFERRED, the last step not proven).** Nothing in this code treats player 0 apart: the counts, rows
  and ids are per player. What differs is where the players stand when the challenge starts. Rock Blocks' marker (its Location,
  ots_indu_02_challengelocator_01, 374.58, 69.59, -40.93: where Party Play loads player 1, the online sign-up ribbon) is in the
  middle of the box, 0.2 m above its top; the start / waiting locator (377.09, 66.31, -59.78, both the same) is 0.75 m outside it
  (the tester is a 0.34 m cylinder from 0.07 m below the feet). A hidden CE Party Play game from the marker logs "player 1 entered
  ots_indu_02_spotvolume_01" at its first frame (CE tests the deck point, smaller than TU3's tester), player 2 never. So at
  RunMainActivity's box reset only player 1 is inside: count 1. If that player's exit is lost (the move to the start happens while
  the trigger test keeps the old list, and challenge_running's ResetTriggerVolumeState wipes "inside" before an exit is posted),
  the count stays 1 for the whole game: manuals connect everywhere for player 1 only, while the others get the box as designed
  (manuals connect only inside it, and leaving it in a manual ends the line). Not proven: that the exit is lost (needs the row
  bytes, table [0x83067068] + 168 * player + 116, and the counts, manager +1072, per tick in a real two-player game). Prediction:
  the other two spots whose manual box is their spot box and whose marker is inside it, Planter Madness (ots_dwtn_01_ol, marker
  inside by 1.3 m) and Grinds of Destiny (ots_indu_01_ol, inside by 0.2 m), do the same; Library Exit (no box) does not. Park
  This, Splitter and Concrete Playground (indu_03 / 04 / 05) list a different manual box from their spot.
- **CE.** Party Play and online apply only the record's rule (manuals_rule_), not the boxes: CE's Rock Blocks is a revert map for
  every player, inside the spot too. **Rock Blocks (Manual)** (party_play_host.hpp kManualVariants): a second Spot Battle row,
  "ots_indu_02_ol~manual", the same game with the rule true for every player; its own title and PB key. Party Play only. The
  game's own row (and its banner / results) is titled "Rock Blocks (Revert)" (user: "call 1 Rock Blocks (Manual) and 1 Rock
  Blocks(Revert)"); online keeps the retail title.
  Checked: hidden two-player game from the marker: "manuals keep a combo going", six turns, results, leaderboard, clean
  shutdown; PB key party|ots_indu_02_ol~manual|University; demo label "Rock Blocks (Manual)" with no revert tag. ctest 258/258.

## 34. Every revert Spot Battle that spawns player 1 in a manual box; Planter Madness and Grinds of Destiny (Manual) (2026-12-15, branch `manual-map-spots`)

User: "check what maps are revert maps that spawn the players in the spawning box and make it a "manual map"".

- **Scan** (challenge_lab `--spatial` now also prints the manual boxes, Hash_0A67561520C85C04; markers from MISSION_SPAWN_INDEX.csv
  SIGNUP_MAP_LOCATION; margins in each box's own axes): of the 32 Spot Battles (type 53) with a marker position, six are revert
  maps (SetManualAndWalkAsConnector false) with a manual box, and in all six the marker (player 1's spawn) is inside it:

  | game | name | manual box | marker | turn start / waiting spot |
  |---|---|---|---|---|
  | ots_dwtn_01_ol | Planter Madness | the spot box | inside (13.1 / 6.3 m in, 1.3 m under the top) | outside |
  | ots_indu_01_ol | Grinds of Destiny | the spot box | inside (25.9 / 2.5 m in, 0.2 m under the top) | outside |
  | ots_indu_02_ol | Rock Blocks | the spot box | inside (13.6 / 5.6 m in, 0.2 m over the top) | outside (0.76 m) |
  | ots_indu_03_ol | Park This | its scoreboundary box | inside | outside |
  | ots_indu_04_ol | Splitter | its scoreboundary box (68 x 24 x 52 m) | inside | inside (all three the same spot) |
  | ots_indu_05_ol | Concrete Playground | its scoreboundary box | inside | start outside, waiting spot inside |

  ots_ind_01_ol has no marker in the index (not scanned). The other revert Spot Battles (univ_01..05, dwtn_02..04 / 06) list no
  manual box.
- **INFERRED split.** The lost exit of section 33 needs the per-turn `ResetTriggerVolumeState`, which the Spot Battle graph runs on
  SpotVolumes only. Where the manual box is the spot box (Planter Madness, Grinds of Destiny, Rock Blocks) it can leave player 1's
  manuals on everywhere; where it is another box (Park This, Splitter, Concrete Playground) nothing resets it per turn, so player 1's
  exit should be posted as usual. Neither traced in a real game.
- **CE.** kManualVariants (party_play_host.hpp) now holds the three spot-box games: rows "Planter Madness (Manual)" /
  "Grinds of Destiny (Manual)" (`<game>~manual`, rule true for every player) beside the games' own rows, now titled "... (Revert)".
  Party Play only; online keeps the retail titles.
  Checked (hidden two-player games from the markers on the right maps, DownTown.skate / Industrial.skate): both Manual rows "manuals
  keep a combo going", six turns, "All rounds completed", two results, clean shutdown at 12000 frames; PB keys
  party|ots_dwtn_01_ol~manual|DownTown and party|ots_indu_01_ol~manual|Industrial; demo labels "Planter Madness (Manual)" /
  "Grinds of Destiny (Manual)"; the plain rows (700 frames) "Planter Madness (Revert)" / "Grinds of Destiny (Revert)" with the revert
  rule. ctest 258/258.
- **REMOVED again** (2026-12-15, branch `manual-maps-online`; user: "only do rock blocks the planter madness and grinds of destiny
  dont need adding remove those from the game i told you earlier they didnt need to be added i was just curios"): kManualVariants
  holds Rock Blocks only; Planter Madness and Grinds of Destiny are their plain rows with their retail titles again. The scan above
  stays as research.
- Correction to section 33: its Rock Blocks runs loaded University.skate (the challenge's volumes and spots are coordinates, so the
  rule and turns ran, but the place was not the real one, the top of Industrial's quarry). Its PB key there read ...|University.

## 35. TU3's manual boxes in CE: Park This, Splitter, Concrete Playground, Planter Madness, Grinds of Destiny (2026-12-16, branch `online-dlc-maps`)

User: "the map park this that has a manual zone isnt there so idk if any other maps with manual zones have it set the same".

- **Scan, every challenge of db.big and the five packs** (skate3_challenge_lab --fields ManualWalkConnectInSpotVolumes,
  SetManualAndWalkAsConnector): manual boxes in the Spot Battles ots_dwtn_01_ol (Planter Madness), ots_indu_01..05_ol (Grinds of
  Destiny, Rock Blocks, Park This, Splitter, Concrete Playground), the career's Own the Spots ots_indu_01..05, film_dwtn_03,
  otl_indu_02_tag_02 and street_univ_02 (ChallengeType 8: RunMainActivity skips it). All set the rule false. No DLC challenge has one.
  Park This' box is its ScoringBoundary ots_indu_03_scoreboundary_01 (2c70170600250473; centre -273.65, -0.47, 11.98, half 24.4 m
  along world Z, 8.9 m along X, 5 m tall: the spot box and around it).
- **CE now runs them** (section 33's cSequenceConnectorManager, the design, not the lost exit): sm::ChallengeDatabase::manual_boxes
  (challenge_data.hpp: the local data's Hash_0A67561520C85C04 ids; none when the rule is true or for types 8 / 15). A player inside
  one has manuals keep the combo going; leaving the last one sets the record's rule again, which ends a manual in progress (the
  scoring's UpdateManual turns a manual off under the revert rule; TU3's +117 line end is not ported apart). Party Play
  (party_play_host.hpp: the shown player's deck position, the same box test as the trigger volumes), online (online_challenge.hpp:
  the local player's tester base) and the career (challenge_bridge.hpp: player 0's point, the trigger volumes' capsule).
  **Rock Blocks is left as it was:** its two rows are the user's all-revert / all-manual versions (kManualVariants), so neither
  takes the box.
- Checked: party_play_tweaks_tests (Park This' box is its scoring boundary, Rock Blocks' its spot box, Library Exit and a 1-Up
  have none); hidden Party Play of Splitter (ots_indu_04_ol, Industrial.skate, scratchpad party_box.ps1, Better Party Play on, Press
  A off): "player 1 is in a manual box: manuals keep a combo going" at the turn's start (its spots lie inside), "left the manual
  boxes: manuals do not keep" when it rolled out, the same for player 2 on its turn. Park This ran too (its turn starts outside the
  box; the run's script pad does not drive a Party Play skater, so it only rolled downhill, past the box). NOT checked: a real pad
  holding a manual across the box's edge; the career Own the Spots in game.
