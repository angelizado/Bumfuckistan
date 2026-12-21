# Online play: a client of the Skate 2 Rust port's servers

HOST feature (not TU3's own online): user request 2026-11-15, "implement online that connects to the skate 2 rust
servers ... dont make a online server just make it so the client can connect to the skate 2 custom servers".
TU3's online needs EA's servers (gone) and is lockstep: every console simulates every skater from pad input
(research/ONLINE_SPEED.md). The Skate 2 Rust port (`../skate 2 rust rewrite`, GPL-3.0, `crates/skate2-net`,
`docs/online/implementation.md`) replaced that with a dedicated server and replay-frame netcode: each game simulates
only its own skater and sends it every tick; the others show it as a puppet. This port speaks that protocol as a
client, so its players meet in the same lobbies as that game's players.

## Parts

| Piece | Files |
| --- | --- |
| Wire layer (no game code): encryption, transport, messages, frame codec, threaded client | `online/` (`skate3_online`) |
| The release this build joins (build secret, default server, version string) | `online/src/release.cpp`, `online/tools/release_gen.cpp`, `online/CMakeLists.txt` |
| Interop check from the command line | `online/tools/online_probe.cpp` (`skate3_online_probe`) |
| Unit tests (`ctest -R online_net`) | `online/tests/online_net_tests.cpp` |
| The game's session, pose conversion, playout | `tools/deck_viewer/online_play.hpp` |
| Hooks | `tools/deck_viewer/main.cpp` (`==== online ====`), `tools/deck_viewer/playtest_config.hpp` |

`online/` is a C++ port of the client half of `skate2-net` (protocol 19, release 0.3.7 since 2026-12-06; protocol 17 with 0.3.6 from 2026-11-24; protocol 16 with 0.3.5 from 2026-11-16, 0.3.4 before): `crypto.rs`, `codec.rs`,
`range.rs`, `frames.rs`, `protocol.rs`, `transport.rs`, `client.rs`. The server half is not ported and nothing here
hosts games. The coding has to match bit for bit: the server decodes every run of frames and codes it again for each
receiver.

- **Encryption** (`crypto.cpp`): X25519 key exchange, HMAC-SHA256 handshake proofs keyed by the build secret,
  HKDF-SHA256 session keys salted with it, ChaCha20-Poly1305 on every datagram after the handshake (8 clear bytes, a
  4-byte counter, the body, a 16-byte tag; replay window 128). The primitives are written out (no crypto library) and
  checked against RFC 6234 / 4231 / 5869 / 8439 / 7748 vectors in the test.
- **Transport** (`transport.cpp`): UDP datagrams of at most 1200 bytes; a reliable channel (cumulative acks, resends,
  fragments of 1000 bytes) and an unreliable one (the frames).
- **Frames** (`frames.cpp`, `range.cpp`): each tick quantized, coded against frames the receiver acknowledged with the
  adaptive range coder; runs of three ticks ending in a sample (the tick with the pose).
- **Client** (`client.cpp`): the connection on its own thread (Winsock UDP), so the frame codec and the network never
  hold a simulation tick.

## The build secret (never committed, never printed)

A server takes only clients that prove they hold its release's build secret:
`SHA-256("skate2 release build\0" + release key (64 lowercase hex) + "\0" + release version)` (`apps/build_secret.rs`
in the Rust port). The release key is the Rust port maintainers' private `release-secret.txt`; the user supplied it and
`release-server.txt` (the default server) on 2026-11-15. They live in the ignored `private/online/` and are read at
BUILD time by `skate3_online_release_gen`, which writes `<build>/online/generated/online_release.inc` with only the
derived secret: the key itself never reaches the executable (as the Rust game's own executable carries only its
secret). Without the files the build works and gets the all-zero development secret, which no release server takes.

CMake cache: `SKATE3_ONLINE_RELEASE_VERSION` (0.3.7 on item-streaming, for the Rust port release with the item extension; an existing build folder whose cached value is the previous default
follows a raised default by itself (`SKATE3_ONLINE_RELEASE_DEFAULT_SEEN`); one given by hand stays: pass
`-DSKATE3_ONLINE_RELEASE_VERSION=<version>` to it: raise it when the Rust port releases, its servers turn older
builds away), `SKATE3_ONLINE_GAME_VERSION` (`skate2-pc/0.1.0/net2`: the string players are matched on, the Rust
game's `GAME_VERSION`, which uses its core crate's version, not the release's), `SKATE3_ONLINE_KEY_DIR`.
The build prints the build id (`online: release 0.3.4, build 6342bfb2`); the server prints the same id at start.

## What the game does (v1)

- Every interactive game can go online (2026-11-27, the user: "make it so the online checkbox is gone now just make every
  client work on online"): config.ini's old `online` key is read and ignored, the launcher hides it. config.ini
  `online_name`, `online_server`; or `--online-name`, `--online-server`. A `--hidden` run stays offline unless `--online`;
  `--no-online` turns it off for a dev run.
- One session per process (`online_play::Session::instance()`), kept across map loads. The game starts OFFLINE and SIGNED
  OUT and signs in when the player picks something online ("EA Nation sign-in" below), and the player goes online from the
  pause menu ("Going online: the Online
  Challenge Map" below). With the test aid `--online-join` (or once the player picks Solo Freeskate Here), on a district
  map (University, DownTown, Industrial) it asks for the lobby list and joins the fullest public online free skate at
  one of that district's locations, else matchmakes at the district's first location (which makes a public game).
  Leaving the map leaves the game. The locations are the `freeskate_<district>_<area>` collection names typed into `online_play.hpp`
  (key = `attrib_hash64(name)`, the `challenges` collection key). CHECKED 2026-11-15 against the bank
  (`skate3_challenge_lab db.big --challenges`, type 22): all sixteen exist with those keys. The parks' and DLC maps'
  free skates (`freeskate_park_*`, `freeskate_dlc_*`; `freeskate_sksc_hub` too until 2026-12-07, "Skate School and San Van free skates") are not joined: the Rust port offers
  district worlds only. (Since 2026-12-12 the DLC ones are Community Edition places: "Skate 3 DLC free skates" below.)
- Sends the local skater once a simulation tick (runs of three, 20 samples a second); `Busy` every 250 ms while no
  tick runs (pause, menus); the recipe (look) is this game's skater as a Skate 2 character with this port's own look inside
  ("Our skater in a Skate 2 game" below; a pro still goes in the port's format, which a Skate 2 game answers with its default
  skater).
- Shows up to seven other players on puppet slots reserved at viewer creation (a skater and the retail board each),
  each as the skater its player sent ("Other players' skaters" below) under its name in its player colour; hidden after
  three seconds without frames.
- Joins, leaves, chat lines and connection notices show as hudcentral messages.
- Freeskate activities are not played. A proposed activity is accepted and left as it loads (`LeaveChallenge`),
  because a proposal waits for every skater in the game's world: the other players can still play it and this game
  watches from the lobby.
- Challenges: see "Challenges" below.

## Challenges (2026-11-15)

config.ini `online_challenge = <name>` (or `--online-challenge NAME`) plays a challenge instead of free skate: the
name of a placed 1-Up, S.K.A.T.E., Spot Battle or Hall of Meat battle of the district the player is in
(`1up_univ_02`, `skate_univ_01`, `ots_univ_01_ol`, `hom_univ_01` ...; the 67 the bank marks AvailableOnline in the three districts, listed at start from
the retail challenge bank: `skate3_challenge_lab db.big --challenges`). The game joins a game of that challenge or
makes one (PlayNow Custom: type, key), arrives at the challenge's start locator, and plays its rounds.

**How a round runs (the Rust port's protocol, its docs/online/facts.md).** Not TU3's lockstep of simulations: each
game simulates only its own skater and sends, tick by tick, the facts the challenge reads of it (a `MissionFrame`:
the trigger tester's three points, air / sequence / wipeout / Hall of Meat events ..., `online/facts.hpp`, a port of
`skate2-core/src/online/facts.rs`: 23 smooth floats as Elias-gamma deltas against a two-point extrapolation, the rest
as an XOR delta of a fixed layout). Every game runs the whole challenge script for every player on those frames, in
the same tick order, so turns, scores and results come out of the shared run.

- `tools/deck_viewer/online_challenge.hpp` `online_challenge::Host`: TU3's own challenge graph (the `missions/`
  ChallengeRuntime, as Party Play runs it: research/PARTY_PLAY.md) with one seat per player. The local seat is fed from
  the ScoreModule's events (the Party Play mapping), the others from the network. Game mode 5
  (`Challenge.GameMode.OnlineChallenge`), `Online.IsOnline` true, `Online.GetLocalPlayerID` this game's index.
- Pacing (the Rust port's `Round::contributors`): before the first turn every player paces (sends its facts every
  tick; a tick runs once every pacing player's facts for it are in); once `AI.RepositionAI(..., setCamera = true)`
  names a turn player, that player and any player being teleported. Both flags are set at the call, as the Rust
  port's `challenge/natives.rs` does. FOUND: Skate 3's `1up` graph switches turns with `Online.SwitchCamera` only, so
  in 1-Up every player paced every tick UNTIL 2026-12-07: since then a 1-Up's turn player is the one
  `HUD2.LeaderboardSetTurn` names, as the Rust port has it since its 0.3.5 ("The 1-Up's turn player" below). A player that
  begins to pace again starts a new stint.
- Script random numbers: `Sk8::Random::RandValue` as the Rust port has it (six words, add with carry), seeded from
  the Challenge reset's seed: every game draws the same start player and bonus objective.
- Sync points: `spot_battle` and `hall_of_meat` call `Online.OnlineChallengeRoundSyncPoint(round, location)` in
  `countdown` and wait for the message `onlinesynccomplete` (its handler: `Online.UnpauseSim`, `AI.PinAI(LocalPlayerID)`,
  the teleport delay timer). The host stops its ticks and facts there, the session sends `SyncPoint{round}`, and on the
  server's release every game counts its ticks from `sync points so far << 20` and the script gets the message.
- Round flow in `online_play::Session` (the server's, server.rs): `GameReset(LoadChallenge)` -> the game loads the
  challenge (database, graph, mission locations and volumes: seconds, the connection says `Busy`) and answers
  `ChallengeLoaded`; `GameReset(Challenge)` -> the round starts (its participants table = the player indices, its
  seed); `Facts` both ways; `Complete` when the script calls `Online.OnlineChallengeComplete` (its own row = this
  game's result); `Results` after `AllPlayersComplete`; `FinalResults` -> the rows as central messages, ticks stop;
  `ExitPostChallenge` -> the host sends `ResetAttributes` (the same challenge again); `GameReset(LobbySkate)` -> the
  round is over. A player who leaves is disconnected at the first tick its facts are missing (`playerdisconnected`).
- HUD: the Party Play screens the same graphs drive (hudcentral, the timer, the leaderboard, the 3-2-1), the
  challenge effect fade. The local skater is pinned / teleported by the script; the others move on their own games.
- The host starts the challenge with Multiplayer > Start Challenge (TU3's ONLINE_CHALLENGE host list; the Rust
  port's GoToStartChallenge sends the same GameRequest(1)); neither game starts a round by itself. Test aid
  `--online-start SECONDS`: the host starts it that long after enough skaters are in and again after each round (until
  2026-11-17 this was on by default at 15 s and restarted its countdown, announcing it again, whenever someone's
  frames lapsed: the user saw "The challenge starts in 15 seconds" flash and rounds start unasked); `--online-start-alone`
  lets one player start the types the server allows it. Voting is off (`GameMode.GetMinPlayersForVoting` answers 99 online: the voting HUD is not ported, retail
  needs 3 players for it); presentations, scenes and highlight reels are not played and complete on the next tick;
  while the simulation does not step (pause menu) the skater stands and its facts still go out; a game that fell
  behind sends up to three standing ticks more per tick to catch up.

**Which games the Rust port's players share: free skate and 1-Up (and, with the user's Skate 2 data, the other three:
see "S.K.A.T.E., Spot Battle and Hall of Meat with the Skate 2 port's players" below, which replaces what this
paragraph says about them).** Two games share a round only when they run the same script the same way, tick for tick. A Rust-port game on a Skate 3 map runs Skate 3's own graph for 1-Up
(`challenge_stategraph\\1up.vlt`) and Skate 2's scripts over the Skate 3 spot for S.K.A.T.E., Spot Battle and Hall of
Meat (skate3.rs ONLINE_GRAFTS), which this port does not have. The server lists and matches a game only for clients
whose `Content` message has its key (server.rs `listed`, `play_now`), so:

- this game sends `Content` after sign-in: the free skate locations (the retail keys: shared with every player) and
  its challenges' keys;
- 1-Up games keep the retail key (`StringHash64` of the collection's name): both ports' players meet in them
  (`--online-1up-own` makes them this port's only);
- S.K.A.T.E., Spot Battle and Hall of Meat games are made under a key of this port's own
  (`StringHash64("skate3-native/" + name)`, `online_play::challenge_wire_key`): this port's players find each other
  there and the Rust port's players are never offered a game they would run differently.
- Only challenges the bank marks `AvailableOnline` are offered (10 of the 13 district 1-Ups, 9 of the 10
  S.K.A.T.E.s ...): the same set the Rust port lists (`SKATE2_DIAGNOSTIC_ONLINE=list`).

**Against a Rust-port game (RUN 2026-11-15).** The Rust game (`skate2-pc`, built from its source with the release key:
see "Testing against the Rust game") as a peer of this port's client on the local server:

- Free skate: the Rust game logs the port's player joining, builds its default skater for it ("empty character")
  and plays its frames ("delay 5.4, pace 1.000"); this game draws the Rust player's skater standing on its board at
  the location's spawn (screenshot, side-session notes `online-skate2-player-in-skate3.png`).
- 1-Up (`1up_univ_02`, the Rust game hosting): facts decode both ways, both draw the same start player from the
  seed, and with the rules below every state change of the graph lands on the same tick in both games (their trace
  counts from 1, this one from 0): initial 1 / 0, check_players 2 / 1, setup_run 33 / 32, countdown 193 / 192,
  perform_run 374 / 373, end_run 1575 / 1574 ... through the rounds; both show the same scores, leaders and round
  winners, each with its own HUD text. BEFORE the rules below the same run was already the same game (scores 220, 352,
  254; same winners) with this game's script a constant 6 ticks behind.
- 1-Up, THIS game hosting (its host start; the Rust game joining with `join:4`): a whole game, 61 of 61 state
  changes on the same tick through tick 13536 and into the rematch; the Rust game's final results carry this
  game's row (ranking 1) and its own (three letters, ranking 2); this game showed the same and started the
  rematch with it.

The Rust port's round rules the host follows (READ in its source, side-session notes `online-s2-1up-ticks.md`, then
checked by that run). They are the Skate 2 engine's and differ from TU3's as Party Play has them, so they are used
online only:

- the graph's first state change waits in the queue for the first tick's flush (`ChallengeRuntime::start(...,
  false)`);
- one tick queues, in this order: the players who left, the scene / speech ends another game announced, each
  player's mission messages in index order (air, sequence begin, sequence complete, wipeout almost over, wipeout over,
  wipeout, off board, teleport complete), the timers' expiries, the effects' ends, the trigger volumes, `hudloaded`
  for the HUD groups created since the last tick; then one flush delivers it all (`advance_timers`, `pump`);
- the game's own listeners hear a message as the queue reaches it (`ChallengeRuntime::set_receiver`): the objectives
  post `objectivecomplete` behind a `sequencecomplete`, the teleport manager moves the skaters and starts its fade in
  on `effectfinished`, the presentation director goes to its next event;
- effects (`ChallengeFades::skate2_rules`): an effect ends when its time is below 0.001 s and reports at once (TU3:
  at 0, and the fade in five updates later); `ResetEffect` reports at once; a faded teleport's fade in starts 30
  updates after the fade out ended and takes its first step in that update;
- `hudloaded` comes one tick after `HUD2.CreateGroup` (not for a group that exists already or has no components);
- a presentation group runs its events inside `StartPresentation` and reports
  `presentationeventgroupfinished` in the same flush when nothing waited; scene events are dropped (the Rust port
  drops the 1-Ups' intro scene: its log, "Skate 2 scene, skipped"); `NIS.EnterNISUsingDefinition` and
  `HighlightReel.PlayHighlightReel` report in the same flush;
- `Online.GetLocalPlayerID` is this game's index at the start of each tick and follows `Online.SwitchCamera` / a
  camera teleport within it; `Online.OnlineChallengeComplete`'s table row was picked by it (since 2026-11-27: this game's
  own player, see "The challenge leaderboard" below);
  `Entity.DoesSkaterExist` is false for a player who left;
- a scene's or speech line's end another game announces (`FactsNotes.presented`, the Rust port's presentation
  leader) is delivered once, at the tick of the facts that carry it. This game plays no scene and announces none.

NOT matched / open: Lua numbers (the Rust port computes in float, this port's handlers in double: no difference
seen in 1-Up, whose numbers are small integers and tick counts); `Entity.IsPlayerStanceRegular`; the Rust port's fix
of `check_players` for a player who left before the graph listed the skaters (script_fixes.rs); voting.

**Physics.** No protocol field names a player's physics: the Rust port's `skate3_physics` flag stays in its own game
(its replay frames' audio record leaves it out: `online/audio_record.rs` visit()). This game has only Skate 3's
physics, and that shows where the wire carries it: its frames are that simulation's, and the tricks in a challenge's
facts (`tricks_ended`) are named by Skate 3's trick keys, `StringHash64` of the ScoreModule's trick name, as the Rust
port's own Skate 3 physics mode names them (physics/.../scoring/skate3_catalog.rs `lookup`). The log says so at sign-in
(`ONLINE physics: Skate 3, always`) and counts the tricks reported at the end of a round. Both sources agree on the
key: the hash is the one behind the shared 1-Up challenge key (the two games match on it), and both hash the lower-case
`scoring_trick` collection name (this port's `TrickSettings::name`; the Rust port's `definition.identifier`, the 332
all-lower-case `IDENTIFIERS` of its skate3-engine `scoring/catalog.rs`). Not compared on the wire.

**Testing against the Rust game.** Session scratchpad scripts (not in the repo): `rust-build.ps1` builds `skate2-pc`
(`cargo build --release --locked -p skate2-pc`, `SKATE2_RELEASE_SECRET` from the private key, target folder outside
its repo, `CMAKE_GENERATOR=Ninja` inside `vcvars64` with cmake and ninja on PATH: the Visual Studio generator's
MSBuild step fails on long paths); `rust-run.ps1` runs it as a peer: `SKATE2_GAME_ROOT` = the Skate 2 data folder, a
scratch `SKATE2_SAVE_ROOT` whose config.json links the Skate 3 data, `SKATE2_DIAGNOSTIC_BACKGROUND_WINDOW=1` (its
window opens off every monitor), `SKATE2_AUDIO_DUMP` (no sound), `SKATE2_TRACE_ONLINE`, `SKATE2_TRACE_CAREER`,
`SKATE2_DIAGNOSTIC_ONLINE=create:<net type>:<challenge name>` (or `join:<type>`, `list`),
`SKATE2_DIAGNOSTIC_ONLINE_START=<lobby ticks>`, `SKATE2_DIAGNOSTIC_TURN_TRICK`. Its `--live-skating` capture mode
cannot be used online (no main menu). Compare its `career graph <name> @<tick>: enter <state>` lines with this
game's `ONLINE_CHALLENGE @<tick> STATE a -> b` lines.

**The other games (lobby browser, HOST).** TU3's online menus are not ported. F6 asks the server for its games and
the game's own popup (popup/sk8popup) shows the ones this build can join, one at a time (Join this game / Next game /
Stay here): free skates at any of the three districts and this port's challenge games. A few seconds into the first
game the session looks once by itself and the popup comes up when there is something to join. A game on another
district is joined by travelling there (`MapTravelRequest`; the session joins once that map is up). `--online-pick`
(test aid) joins the first listed game without the popup.

**The pause menu online (TU3's online crossbar modes, 2026-11-15).** In an online game the pause crossbar is TU3's own
online mode: `ONLINE_FREESKATE` in a free skate, `ONLINE_CHALLENGE` in a challenge game (title "Online Freeskate > Xbox
LIVE" / "Online Challenge > Xbox LIVE"). The modes are read out of the executable like the others (`CrossbarTables`):
their row accessor is not a leaf, it calls a chooser for the Multiplayer tab that returns one of several row lists by
the session's state (ONLINE_FREESKATE accessor 0x825E83B8, chooser 0x8261FCB0, plain table 0x82205C88; ONLINE_CHALLENGE
0x825E8448 / 0x8261FF58 / 0x82205E10), so `crossbar_menu.cpp` `dynamic_rows` evaluates the plain path and collects the
chooser's lists (`CrossbarMode::variants`). Which list a state takes is INFERRED from the lists' contents
(`CrossbarMenuModel::online_rows`): a round under way = the plain table (Player List, Contacts, Quit Session); the
lobby = the list with Host Actions for the host (the challenge mode's also has Start Challenge), the one without for a
guest; the team, ranked and activity lists are never taken. `PauseMenuHost::set_online_mode` switches the mode while
the pause stack is closed and goes back to the mode it replaced when the game is left. Online Challenge Map opens the
Challenge Map screen with the online listings (next section); Start Challenge goes to `Session::start_now`, Quit
Session to `quit` (out of the game, still signed in: the offline game again, as TU3 returns to the Career crossbar).
Host Actions (sub-option kind 2: TU3's Allow / Disable Challenge Proposals, Make Session Private / Public, Reset All
Objects) shows its privacy row only, labelled by what it does next (`CrossbarFacts::online_private`), and sends the
server's CHANGE_PRIVATE_STATUS: HOST, the Skate 2 port's servers have no challenge proposals and no shared object
reset. HOST: TU3's Player List screen is not ported; the game's popup stands in (alone: TU3's own line
`ID_PLAYER_LIST_EMPTY_PLAYER_LIST`). Contacts, Xbox LIVE Party, View Invites, Sign In, the replay editor and the Trick
Guide are greyed out in these modes.

**Going online: the Online Challenge Map (2026-11-15, the user's retail run-through `M:\videos\Videos\online
example.mp4`).** The user: "why are you spawning me in a online session spawn me offline", "basically just keep versus
and freeskate as thats all skate 2s online has". So the game starts offline (signed in to the server, in no game) and
the retail route is the way in: pause, Career > Multiplayer, Online Challenge Map. That row (and the online modes' row
of the same name) opens the ported Challenge Map screen; `PauseFrontEnd::map_opening(online)` lets the host fill the
model as it opens (`MissionHost::populate_online_map`, the career's listings again for the Challenge Map row).
- The listings follow TU3's `online` map listing in db.big (classes map_listing / map_category / map_commands /
  map_filter; order field 982BD1EAE2334504), with its strings. Retail's tabs are Team | Career | Freeskate | Versus;
  HOST: Team and Career are left out (the Skate 2 port's servers have neither), and so are Versus: Ranked, the team
  lobby rows and the game types that port does not share (Street / Tranny Contests, Deathrace, Domination).
  - **Freeskate** (`ID_FREESKATEOPTION_START`): header Freeskate Options (`ID_MAP_COMMAND_FREESKATE_OPTIONS`, only out
    of a session, as TU3's filter `MapMode.GetOnlineMode() == NotInSession`) with Solo Freeskate Here
    (`online_freeskate_here_solo`); header Freeskate Locations with Downtown, Industrial and University District
    (`online_freeskate_<district>`, orders 5, 6, 7; helper `ID_MAP_HELPER_OL_FREESKATE_*`), each listing that district's
    `freeskate_*` collections by their own titles, with their map icons.
  - **Versus** (`ID_MAP_FILTER_VERSUS`): header Versus: Unranked, Quick Match (out of a session), then Spot Battle, Hall
    Of Meat Battle, S.K.A.T.E., 1-Up (`online_competitive_*` orders 5, 6, 11, 12; labels
    `ID_MAP_FILTER_CHALLENGETYPES_*`, helpers `ID_MAP_HELPER_OL_COMP_*`) with the number of spots. A type's listing
    opens with Versus Options > Quick Match (`online_versus_unranked_challengetypequickmatch`), then the spots under a
    header a district. SINCE 2026-12-04 retail's headings ("Spot Battles", "Session Spots" ...) and the New San Van / San Van
    parts: section "Online Challenge Map: retail's look" below. Before that, INFERRED: retail groups a type's spots by its own categories ("Spot Battles", "Session Spots");
    the district headers are this port's.
  - **Sessions** (out of a session only): the server's games (`list_lobbies`, asked for while the pause menu is up, at
    most every 3 s), one row a game: type, spot, players, with the spot's map cursor. HOST: TU3 has no such list; it
    is the Skate 2 port's lobby browser on this screen. F6 still opens the popup browser.
- A row's details panel (`ChallengeMapModel::Item::options`, the choice in `option_request`): out of a session
  **Join Public Game** (`ID_UNRANKED_GAME_TYPE_JOIN`) / **Create Private Game** (`ID_UNRANKED_GAME_TYPE_CREATE`); in one,
  the host's **Move to Challenge** (`ID_ONLINE_MOVE_TO_CHALLENGE`), nothing for a guest. Map command rows
  (`Item::immediate`) act on A with no panel. Row ids: `online:solo`, `online:free:<location>`, `online:quick`,
  `online:quick:<type>`, `online:<challenge>`, `online:join:<game>`.
- What the rows do on the Rust server (`online_play.hpp`; the player's choice is `Session::Wish`, none = offline):
  Join Public Game = PlayNow Custom / Freeskate with the spot's key (a public game of it with room, else a new public
  one); Create Private Game = the same with `private` (always a new game; that server lets nobody into a private game,
  so the host opens it with Host Actions > Make Session Public); Solo Freeskate Here = the fullest public free skate of
  this district, else a new one; Quick Match = the server's list, then the best game with room (of that type; this
  district's first, a lobby before a round under way); a Sessions row = `join_lobby`. Move to Challenge = the host's
  `RequestChange` (lobby only): everyone gets GameChange, then GameAttributes 2 s later. A place of another district
  is travelled to with the game KEPT (`take_travel`; `configure` keeps a game that is, or is moving to, a place of the
  new map; the connection's thread says Busy during the load); the HUD line is TU3's "The Host has changed the game
  settings." and "Moving to <type>: <challenge>" / "Session is moving to a new location". A spot of another district
  picked out of a session loads that district first, then matchmakes.
- Test aids: `--online-join` (the old behaviour: the district's free skate once signed in), `--online-challenge NAME`
  (that challenge once signed in), env `SKATE3_TEST_TELEPORT="FRAME:online:<row>[@option];..."` (a map row without the
  menu), `--menu-input` for the real screens.
  The row `online:find:<collection>` joins the listed public session at that spot or location and never makes one
  (it looks every 3 s for two minutes); `--online-say "TEXT"` sends one line to the text chat five seconds into the
  first game joined (`Session::send_chat`; the server takes 1 to 200 printable ASCII characters).
- RUN 2026-11-15, hidden, local Rust server: offline start (signed in, no game); pause > right > A opens the map with
  Freeskate / Versus / Sessions (screens checked against the video); Create Private Game at `ots_univ_01_ol`, Move to
  Challenge to `skate_univ_01` (same district), to `skate_dwtn_02` (Downtown: travel, the same game) and to
  `freeskate_university_central` (back, ONLINE_FREESKATE mode), one game on the server throughout; Host Actions >
  Make Session Public ("The session is public"); three clients in one public 1-Up game: made from a map row, joined by
  Quick Match, joined from the Sessions tab with menu inputs; a guest (joined by Quick Match) follows the host's Move
  to Challenge from `ots_univ_01_ol` to `skate_dwtn_02`: both load Downtown and arrive at the spot, still the one game
  with both members on the server; a 1-Up round between two clients started with `--online-challenge`. ctest 196/196 at
  the commit. NOT run: the Skate 2 Rust GAME as a member of a session that moves, the live server.

**The lobby HUD: the "Challenge Lobby" panel and Coach Frank's hints (2026-11-15).** Traced in TU3 with IDA on a copy of
the symbol database (side-session notes `online-lobby-hud.md`; work folder `research/private/tu3/symbols/lobbyhud`) and
checked against the user's video.
- RECOVERED: `StateOnlineGame::OnEnterState` opens two HUD groups (`FrontEndManager::OpenOnlineLobbyHuds` 825DF238):
  "lobbyhud" = {leaderboard, timer}, visible in LobbySkate only (Event_Enter / Event_Exit, `HUDGroup::SetVisible`
  82C10AC0), and "onlinehuds" = {onlineeventlog, tutorialinstruction}, up for the whole state.
- **The panel is the leaderboard HUD** (`hud2/leaderboardhud`, the movie Party Play and the rounds already use). 826E7D40
  fills it on every roster or attribute change: layout `eLeaderBoardHUD_RankName` = 11 (the movie's enum: IntStringInt 0,
  1up 1, IntString 2, RankNameScore 3, RankNameTime 4, RankNameRoundswon 5, RankNameFloatscore 6, Skate 7, TeamChallenge
  8, RankNameDistance 9, RankNameFloatDistance 10, RankName 11, TeamnumName 12; 2, 11 and 12 hide the score), a row a
  player (name "#gamertag", +12 its colour, +56 the local player, +58 the host: the arrow beside the row). The header is
  `Mission.GetTitle` (825BBFA8): with no challenge running it is the id `ID_FREESKATE_CHALLENGE_LOBBY` ("Challenge
  Lobby"), in an online free skate `ID_FREESKATE_LOBBY` ("Freeskate"). The line under it (`SetContestVariantNameString`
  8266A800) is the challenge's template Title (`ID_MISSION_TEMPLATE_OWN_THE_SPOT_TITLE` "Spot Battle", `_SKATE_TITLE`,
  `_1UP_TITLE`, `_HALLOFMEAT_TITLE`), in a free skate the location's own Title. Port: `main.cpp` "the lobby HUD"
  (`Session::lobby_players`, `game_place`), `HudLeaderboardScreen::Data::online` = setup block [5]; the round's own
  block drives the same movie while a round runs. This panel replaces the "waiting for skaters" line the port printed.
- **Coach Frank Says is the tutorial callout movie** (`hud2/hudtutorial`, component TutorialInstructionHUD; the title is
  the movie's own static text `ID_TIPS_COACHFRANKSAYS`, the portrait its bitmap). RECOVERED (component update 82667A70 /
  82667B58): a new text id (`GetTutorialHalText` 826611D8) sends SetState 12 (visible, SizePanel, "intro"; 11 when the
  box is already up); "#" or its 10 s timer sends 13. Port: `HudTutorialScreen::set_instruction`, 10 s by the clock.
- TU3's hint producers, RECOVERED but with attribute tests that are not decoded (`Net::GetAttributeValueBool` 4 / 15 /
  16): as the lobby is (re)entered (826E7120's tail) the host's 8270D398 picks INVITE_CONTACTS / SESSION_SETTINGS /
  START_CHALLENGE / START_ACTIVITY, a guest's 8270D258 picks ONLINE_CHALLENGE_MAP / INVITE_CONTACTS (about 70 % with
  fewer than 6 players) / PLAYER_LIST; 8270D7D0 after a challenge (SELECT_NEXT_CHALLENGE ...), 8270D8C0 "You are the
  new Host", 826E8878 SESSION_PRIVATE / SESSION_PUBLIC (all `ID_ONLINE_HELPER_MESSAGE_*`).
- HOST: which hint shows here. TU3's commonest one (the user's video: "Invite friends or teammates to your session using
  the contacts menu") points at contacts, which the Skate 2 port's servers do not have, so only hints that are true in
  this port are shown: a private session's host gets SESSION_SETTINGS (Host Actions: that server lets nobody into a
  private game), a public challenge lobby's host gets START_CHALLENGE once enough skaters are in (INFERRED trigger: the
  arrival that makes it startable), a free skate's host and a host back from a round get SELECT_NEXT_CHALLENGE, a guest
  gets PLAYER_LIST; SESSION_PUBLIC when the session goes public, "You are the new Host" on a host change. A host alone
  in a public challenge lobby gets none.
- RUN hidden, local Rust server (screens against the video, positions equal: panel 0.80 to 0.94 of the height, the box
  0.44 to 0.58): private Spot Battle lobby (panel, host arrow, SESSION_SETTINGS), public S.K.A.T.E. lobby of two (both
  rows in their colours, the local one highlighted, the arrow on the host; START_CHALLENGE on the host as the guest
  arrives, PLAYER_LIST on the guest), a free skate lobby ("Freeskate", "University Central", SELECT_NEXT_CHALLENGE), a
  1-Up round between two clients: the panel goes as the round loads, the round's leaderboard takes the movie, the panel
  is back after the results.

**What a round shows: spectating, the letters board, the results (2026-11-15; the user: "skate doesnt really work, a
normal skate game should have the other player spectated when its there turn").** Found by taking a PNG of a two-client
S.K.A.T.E. round every few hundred frames (test aid: env `SKATE3_ONLINE_SHOTS=<dir>` + `SKATE3_ONLINE_SHOT_EVERY=<frames>`,
scratchpad `round-shots.ps1`; the HUD groups' state is logged as `ONLINE_CHALLENGE hud ...`).
- **Spectating.** The view of a round is on one player: TU3's `SkaterManager::SetLocalIndex`, set by `Online.SwitchCamera`
  and by a teleport that takes the camera (`AI.RepositionAI`'s setCamera, as its fade out ends); `Host::view_player`.
  When that is another player the game shows that player's OWN game camera, which the frames carry on sample ticks
  (`NetFrame::camera`: position, rotation quaternion, the camera frame's vertical field of view in degrees; the Rust port's
  `remote_skater.rs camera_values / camera_at` and `online_challenge.rs online_view`). The port did neither half: it sent
  no camera (so a Skate 2 player whose view went to this port's skater kept their own camera) and never showed one. Now
  `Session::set_local_camera` sends this game's camera (never the one it is watching) and `RemoteView::camera` is the
  remote one at the moment on show (rotation slerped, position and FOV lerped, not across a teleport); `main.cpp` cuts
  to it while the view is on that player and back when it returns. The camera matrix is TU3's camera frame: rows X = up
  x at, up, at (the `look_basis` of `camera_rig.cpp`), then the position; a proper rotation, so it goes as a quaternion.
  NOT run against the Rust game: only port to port, where both ends use the same conversion.
- **The letters board of a SKATE 2 graph.** The leaderboard movie lists its rows by rank (`Leaderboard_GetLeaderboardNameBlock`
  8265E510: the row whose rank is 1, 2, ...). TU3's graphs keep the ranks a ranking; SKATE 2's S.K.A.T.E. graph leaves a
  player's rank 0 until the player is out, which put one player's name, colour and turn arrow on every row. HOST: ranks
  that are not 1..n each once are shown in order: the players still in by player index, then the ones out by rank.
- **The results.** TU3's throwdown types (1-Up, S.K.A.T.E.) end on `challenge/throwdownresults` (as Party Play shows it,
  `PauseMenuHost::open_throwdown_results`): the server's board is each game's own row (its rank, the letters as its
  score). HOST: one option, Continue; the screen also goes with the next round, the session, or after twelve seconds.
  The other types still list their standings as lines.
- **The spot's arrows.** `VisualIndicators` (Spot Battle's blue arrows over the spot): the round host keeps the nodes as
  Party Play does (`Host::indicators`), and one drawer (`main.cpp draw_indicators`) serves both; a round's arrows go over
  the career's sign-up emblems of that frame.

**The round's own screens (2026-11-16; the user: "get on that shi" = the list left the evening before).** All on the
game's own movies; each was looked at in PNGs of two-client rounds on the local server (`round-shots.ps1`), not only in
the state log. Notes: side-session `online-trick-hud-record.md`, `online-skate-hud.md`, `online-round-intro.md`,
`online-voting-hud.md`; the Party Play session's `party-play-skate-hud.md` and `party-play-hud-more.md` traced the same
components in TU3 (the component numbers, the trick display switch and the letter cues below are theirs).
- **The watched player's tricks (the trick HUD record).** A frame carries what the trick display shows of its skater at
  that tick (`NetFrame::hud`, the Rust port's `online/hud_record.rs`: 16 words, state and wrapping event counters, the
  trick as its 64-bit Vault key). `online_hud_record.hpp` is that format; `ScoreFeed::hud_record` fills this game's (sent
  every tick through `Session::set_local_hud`), and while the round's view is on another player the trick display is fed
  from that player's records (`RemoteView::hud_steps`, `ScoreFeed::watched_step`: a second `TrickNameDisplay` on the
  record's trick, spins, flips and events). Before, a Skate 2 game watching this port's skater had a blank trick HUD and
  this port showed its own last trick. HOST: the context list (big tricks, cleared entities) is neither sent nor shown.
  Seen port to port (the watcher shows "Heelflip" and 100 as the other lands it); NOT run against the Rust game.
- **S.K.A.T.E.'s trick panel** (`hud2/hudabd`, component ABDHUD = 14): "Already been done:" with the list's five
  slots, "Set the trick" with the trick's name and its stick gesture, "Copy the trick" with the attempt (the movie itself
  compares the two and plays success / failed). The host, `ChallengeHud::Abd` and the HUD2 ABD natives are PARTY PLAY's
  (`assets/hud_abd.hpp HudAbdScreen`, research/PARTY_PLAY.md section 14: merged into this branch the same day; this
  branch had built its own first and dropped it for theirs, so there is one). What is online's: the round block feeds the
  screen from the round's `ChallengeHud` exactly as the Party Play block does, and the Skate 2 graph paths behind
  `skate2_graph`: the list rows are Skate 2's ring slots (`SkateTrackers::ring`), an item's spin is its |half turns| (-1 =
  no air), and a trick number is the facts' trick index, not a scorable: `Skate2Tricks::index_key` -> the collection
  (`ScoreFeed::collection_of`) -> its HAL name (`ScoreFeed::trick_hal_of`, the round host's `trick_hal_name`) and its first
  input's gesture art (`PauseMenuHost::trick_gesture`, read from db.big); before, the name was looked up as a scorable id.
- **The big letter** (`hud2/hudthrowmes`, ThrowDownMessageHUD = 19; `HudThrowMessageScreen`): one banner per
  `HUD2.ShowSkateMessage` (S.K.A.T.E. letters 1..5; 1-Up's are the same call with skate mode off, states 6..8). The
  component is never shown by a script: its update sends the state whether or not it is visible and the movie shows
  itself. The component's cue goes out as `FE sound 0x<key half>` beside the movie's own.
- **The in-game trick display in S.K.A.T.E.** TU3's graph hides it for the whole game (`HUD2.Show("main", TrickDisplayHUD
  = 8, false)` in setup_skate, shown again in complete). "main" is the in-game HUD's own group, which no challenge creates,
  so the port's `HUD2.Show` dropped the call: `ChallengeHud::trick_display` keeps it (Party Play's) and the round block
  hides the trick display while it holds (`PauseMenuHost::set_trick_display_hidden`). Skate 2's S.K.A.T.E. script makes the
  same call, so an online S.K.A.T.E. has no trick names either way.
- **The vote** (`hud2/hudonlinevoting`, OnlineVotingHUD; `HudVotingScreen`): up for every player but the one on show while
  a vote runs (a Skate 2 graph's Spot Battle / Hall of Meat with three or more players), starts every vote at OK, and A / B /
  X / Y (keys 1 to 4) choose Fail / Whatevs / Tight / Sick = scores 0 to 3, as Skate 3's movie lays its labels on the pad's
  diamond (the Skate 2 port's own HUD has X / A / B / Y; the scores on the wire are the same). A press of another button
  changes the vote (once a run before).
  The screen reads no data: SetState 1 / 2 show / hide, 3 + score the vote.
- **The round's scene** (the spot's intro: `tools/deck_viewer/nis_show.hpp`). The round only counts a scene's length and
  waits for the leader's announcement (`Host::start_scene`); `Host::scene_view` now tells the viewer which scene is being
  counted, and `nis_show::Show` plays its ICE take beside the count: the camera, the take's grade, the overlay channel's
  SpotFound banner with the challenge's title (`hud_spotfound`, where the take has one), the in-game HUD off. Display
  only: it reads the count, never changes it and posts nothing, so the lockstep is as before (the same `scene ended`
  tick with and without it). The take is read on a worker thread (the whole of scene.big's ice_000.bin is parsed); the
  picture is black until it is ready. HOST: retail's load screen and StopNIS fades are longer than the scene's length, so
  the show fits inside the count (black lifting over the first half second, coming in over the last, half a second back
  to the game after it; the banner stays up to the end of the take, over that black, as long as Party Play's intro keeps
  it). After the party-play merge the scene also has the intro's fisheye final pass and the take's bloom, as Party Play's
  intro (research/PARTY_PLAY.md section 13). The scene comes before the view on another player, as in the Rust port's
  `online_view`. Seen: skate_univ_01 (5 s, no overlay interval) and ots_univ_01_intro (7 s, banner "Spot Battle / The Kink").
- **The turn's bail limit.** The Skate 2 port ends a wipeout in an online S.K.A.T.E. turn after 5 s and in a Spot Battle
  turn after 4 s (its `TURN_BAIL_LIMIT` / `SPOT_BATTLE_BAIL_LIMIT`, in either physics; Hall of Meat has none), so a bail
  kept going cannot hold the next player's turn. The port had the number (`Host::bail_limit_seconds`) and never used it:
  `wipeout_owner.hpp Owner::turn_bail_limit` now applies it where that port does (after `manage_recovery`: past the limit
  the reset is pending with the usual fade), set from the round each simulation tick and cleared when it ends. Test aid:
  env `SKATE3_ONLINE_TEST_BAIL=<round tick>[:<limit seconds>]` requests a wipeout at that tick of a round. Seen: with
  the limit shortened to 1.5 s a requested wipeout is ended by it at 1.52 s and the reset follows at 2.05 s; under the
  real 5 s a plain fall recovers by itself at 5.1 s (its own recovery was pending before the limit), so the limit only
  acts on a bail that is kept going. NOT seen: such a kept-going bail.
- Not done: the trick record's context list, a name for a Skate 2 trick this game has no collection for (shown as
  "Trick <index>"), the metric and bonus rows of Hall of Meat's score.

**After the user's play of that build (2026-11-16 evening; with a retail capture of a Session Spot Spot Battle at The
Ditch, `Downloads\vlc-record-2025-03-04-...Replay 2024-01-13 20-09-45.mp4`: "ive got multiplier in spot battle thats not
meant to happen", "im missing the current time in all gamemodes", "player interpolation needs to be added so the other
players arnt framy", "points display doesnt exists", "skate gamemode is pretty much perfect par there being no timer").**
What the capture shows of retail Spot Battle: the turn timer at the bottom centre (white, red for the last five seconds),
the bar "Score  14,425 / 39,970" on the right above the board (the turn's score over the best total), the board "The
Ditch / Session Spot" with the scores and a coloured rank square a row, the trick display with its score and context list
and NO multiplier, "Spot Owned!" as the lead changes.
- **The timer was hidden by the career.** The follow-the-leader timer of the career's mission host set the shared timer
  movie to "none" every frame, before the online block showed it: the movie restarted its intro each frame and never
  drew. Party Play has no mission host, so it never showed there. The mission block now touches the timer only while its
  own timer is up (and once to take it down). The online block shows the timer while its group's TimerHUD is visible, as
  Party Play's block (S.K.A.T.E. hides it between turns).
- **party-play merged again (358fef1)**: its hosts of the letters, the DPO bar and Hall of Meat's score (`assets/hud_party.hpp`)
  replace this branch's letters class; `assets/hud_skate.hpp` keeps only the vote. The online round block feeds them as the
  Party Play block does: the letters with their cue, the DPO bar (the "points display": a Session Spot's score, 1-Up's
  score to beat), the Hall of Meat score while the local skater bails with the round's HoM visuals on (PROVISIONAL as
  Party Play's: the score alone).
- **The multiplier.** `Physics::IsScoringMultiplierActive`: a Skate 2 graph scores OwnTheSpot without the sequence
  multiplier (the Rust port's challenge/system.rs: types 6, 8, 9, 26, 35, 36); TU3 reads the challenge's own setting (key
  0xCB837EEF50958FBB), false in the 1-Ups'. `Host::multiplier_active` (off for Spot Battle and 1-Up, on for the rest; HOST:
  the setting itself is not read) goes into the ScoreModule's input each tick (`ScoreFeed::multiplier_active`), and the
  trick display and the HUD record show 1 while it is off. This is scoring, not only display: before, a Spot Battle line
  on this port scored with a multiplier the other players did not get.
- **Other players' movement** (`online_play.hpp Playout`): the Rust port's playout, constant for constant (its
  remote_skater.rs): the moment shown follows the line through the recent arrivals at the sender's pace, as far behind it
  as the late arrivals have been (95th percentile, or the median and a slowly forgetting reserve) plus 3 ticks and the
  sender's run spacing. The port had a fixed 7 ticks behind the newest frame, which stops whenever a run comes later than
  that and then hurries: the steps the user saw. Arrivals during this game's own long frame (a load, a travel: over 0.1
  s) are not counted, as the Rust port's `paced`; counted, one round load left every remote 40 ticks late for minutes.
  HOST: stepped once a drawn frame on the session's clock, not once a tick. Test aids: env
  `SKATE3_ONLINE_TEST_BURST=<ms>` delivers the remote frames in bursts that far apart; `--online-trace` prints, every two
  seconds a remote, the frames it stood still while moving and how far behind its newest frame it is shown. Seen: with
  150 ms bursts no stalled frame while the other skater rides; shown 14 to 27 ticks behind in hidden test clients that
  draw about ten frames a second (their own frame time is most of that). NOT seen on a real link.
- The round's board is an online game's (`Data::online`, not Party Play's): the highlighted row is this game's own
  player, the arrow the turn. The DPO's second number is grouped as its first ("1,558 / 1,558"), as the capture has it.
- Seen (two hidden clients, `ots_univ_10_ol`, a Session Spot): the timer from 65, "Score 0 / 29" then "1,558 / 1,558",
  "Megapark / Session Spot" with the scores, a 1,435 point sequence at x1.00 with no multiplier or line, "Spot Owned!".

**Text chat and the online event log (2026-11-16 night; the user: "make pressing T open a text prompt to type in chat and add
a chat view in the top right", then, on seeing a panel drawn by the host there: "i meant the top left and use the already
exisiting like popup message thing like skate 2 does").**
- **The event log is the game's own**: `hud2/hud_online_eventlog2` (template HUD2_OnlineEventLog, component onlineeventlog of
  the "onlinehuds" group), the five lines at the top left, hosted by `assets/hud_skate.hpp HudEventLogScreen`. RECOVERED from
  the movie's bytecode (`private/hud-data/actions/*_hud_online_eventlog2.txt`): Refresh reads `EventLog.GetNumEntries()` and
  `EventLog.GetLogEntries()` = [text0, state0, text1, state1, ...]; state 0 plays the line's "intro", 1 its "outro", anything
  else stops it on "shown"; SetState 1 = Refresh, 2 / 3 = Show(true / false). The log's timing is the Skate 2 port's
  event_log.rs (Skate 2's FE::OnlineEventLog: a line shown from update 20, its outro from 1180, gone at 1200, a full log
  drops its oldest); TU3's own FE::OnlineEventLog is NOT traced, the movie is the same one.
- **What goes in it** (`Session::take_events`): a player joined ("{0:s} joined.", ID_ONLINE_EVENT_JOIN_SKATER) or left
  ("{0:s} left.", ID_ONLINE_EVENT_LEAVE; kicked / lost connection in the host's words), and a chat line as "[name]: line",
  broken at spaces into rows of 50 characters (the Rust port's chat::lines; each row is a line of the log). These were central
  messages before; the other session notices still are (TU3 has event strings for the host change, the move, private /
  public: not routed yet). The log is cleared when the game is left. It keeps timing out under a pause and is not drawn there.
- **The prompt**: T on the keyboard, once the server said ChatEnabled (the Rust port's key and rule: the server relays a
  player's lines once it holds its recipe and a frame; `Session::chat_enabled`). `PauseMenuHost::open_chat`: the keyboard
  stand-in every typed entry uses (TextEntryPopup on popup/sk8popup, "Lobby Chat: <line>|", as the cheat code's), but over the
  RUNNING game: not a pause state (`active()` stays false, the HUD stays up, the skater keeps its pad). Enter sends the line
  trimmed (an empty one sends nothing), Esc cancels, a pause state opening takes it down, leaving the game too. While it types:
  a keyboard-driven pad (RPCS3 keyboard config) holds nothing, and the game's own keys (exposure arrows, the vote's 1..4, the
  results' Enter) are not read. The server's limits are the prompt's: 1 to 200 printable ASCII characters; the server DROPS a
  connection that sends any other line, so only a trimmed line that `net::valid_chat` passes is sent.
  The popup is drawn exactly as the cheat code's, its own dimmer included. (A first version drew the dimmer at a third and
  put a dark band behind the rows, with a character count under the line; the user, 2026-11-17: "its got like the weird box
  overlay just use the normal text input thing were using for the cheat codes".)
- Test aids: env `SKATE3_ONLINE_TEST_CHAT=<line>` opens the prompt `SKATE3_ONLINE_TEST_CHAT_WAIT` (default 3) seconds after
  the chat is enabled, types the line through the prompt and sends it; with `SKATE3_ONLINE_SHOTS=<dir>` PNGs of the prompt
  (chat_prompt.png), of the log after the send (chat_view.png) and, on any client, a moment after its first chat line
  (chat_heard.png). `--online-say` still sends one line without the prompt.
- Seen (two hidden clients in one lobby, local Rust server): "Test ch_B joined." at the top left, a 102 character line typed
  through the prompt on one client shown as three rows on both, the other's "yo nice line" under it, the prompt over the
  running game with the log readable beside it. NOT seen: a real keyboard (hidden runs cannot press keys; T, Enter and Esc are
  read as the other prompts' keys are), the live server, a line from the Rust game.

**Spawning in switch (2026-11-16 night; the user: "when i spawn in sometimes im in switch, it was a bug in the party play
build too so look how it fixed that").** Party Play's fix (main.cpp, the comment at `party->teleport`): TU3's teleport spawns
the skater in PlayerUI's spawn stance (PlayerTeleportData.footForward -> Actor::SpawnFootForwardStance -> ResetToGivenStance),
never in the stance being ridden, so its turn teleports pass `graph->natural_checkpoint_stance()` to `location_teleport`. The
two online teleports did not (the arrival at a joined game's location, a round's teleports through `online_host->teleport`):
without a foot `location_teleport` keeps `checkpoint_stance()`, the stance of that moment, which is the other foot while the
skater rides switch or rolls fakie. Both now pass the natural stance. Seen: a two-client S.K.A.T.E. round on the local server,
every arrival and round teleport logged with the natural stance. NOT reproduced: the switch spawn itself (the hidden test
skaters stand still, so the old and the new foot are the same there).

**Leave Challenge (2026-11-16 night; the user: "can you add a leave challenge button like we can do on skate 2, its in the
rust port", "its not in skate 3 so just add it above the quit section and just reuse the icon for it").** A PC addition of the
Skate 2 Rust port (its pause menu's row above Quit Game, `ClientMessage::LeaveChallenge`, tag 21); TU3 has no such row.
- HOST row: `CrossbarMenuModel::leave_challenge_item_` = Quit Session's row (its icon) named LeaveChallenge, "Leave Challenge",
  listed above Quit Session in the online modes' Multiplayer tab while `facts.online_leave` (`Session::can_leave_challenge`:
  the local player plays the round and its script has not finished, the Rust port's rule).
- The row asks first, as the Party Play rows (the crossbar stays up, `confirm_crossbar_row`): "Leave the challenge? You will
  wait in the lobby until the others finish." No / Yes (the Rust port's wording, "pre-game lobby" there). Yes:
  `Session::leave_challenge` sends the message and ends the round here (the Ended event takes the round's host and HUD down);
  the server takes the player out of the round, which goes on for the others as without a player who left the game, and tells
  everyone (`ChallengeLeave`): their event log reads "<name> left the challenge.".
- Test aid: env `SKATE3_ONLINE_TEST_LEAVE=<round tick>` opens the pause menu from that tick of a round, walks to the row,
  takes it and answers Yes (PNGs leave_row / leave_popup / leave_after in `SKATE3_ONLINE_SHOTS`).
- Seen (two hidden clients, S.K.A.T.E., local server): the row above Quit Session with its icon, the popup, the leaver back in
  the lobby with the round's host gone, the other game told and its round ended with its results; the next round started with
  both again. NOT seen: with three or more players (the round going on for the others), the Rust game, a real pad.

**The rest of the event log, and the first runs against the real Rust game (2026-11-17 morning).**
- The lines the Skate 2 Rust port logs now go to the event log here too, in TU3's wording (`Session::take_events`, main.cpp
  `online_log_line`): a new host ("{0:s} is now the host", ID_ONLINE_EVENT_ADMIN_TRANSFER; the Rust port's key is Skate 2's
  ID_ONLINE_EVENT_HOST_CHANGE), the session made private / public by its host (ID_ONLINE_EVENT_PRIVATE_SESSION / _PUBLIC_SESSION),
  the session moving (ID_ONLINE_EVENT_CHANGED_SETTINGS, then "Moving to {0:s}: {1:s}"; both were central messages), a player
  who joins during the local player's round ("<name> has joined pre-game lobby.", the Rust port's own line), "<name> has left
  the challenge.", "You were removed from the challenge (out of sync)." when the server takes this game out of a round. A member
  who was not in the local player's round leaves unlogged, as there. Every line is also printed ("ONLINE log: ...").
- Test aids: env `SKATE3_ONLINE_TEST_PRIVATE=<seconds>`, `SKATE3_ONLINE_TEST_MOVE=<seconds>:<challenge>`.
- Seen port to port (lg_A / lg_B): "Test lg_A has made the session private.", "The Host has changed the game settings.",
  "Moving to Spot Battle: The Kink", "Test lg_A left.", "Test lg_B is now the host".
- AGAINST THE RUST GAME (scratchpad interop-run.ps1 -HostOurs, the 0.3.4 test build as the second player of a S.K.A.T.E. game):
  its chat line (SKATE2_DIAGNOSTIC_ONLINE_CHAT) shows in this port's event log under "RustA joined."; this port's line typed
  through the prompt is relayed by the server; Leave Challenge taken in this port: the Rust game logs "Test ic left the
  challenge" and "back to lobby skate", and the next round loads with both. NOT seen: the Rust game's own screen (its capture
  mode ends when the game leaves the front end).
- MORE RUNS AGAINST THE RUST GAME that morning (cmp_states.py, every script state change compared by tick): S.K.A.T.E. with a
  kickflip on every turn of both games 42 of 42 on the same tick ("Trick set!", "Repeated Trick!", a letter), Spot Battle with
  scored lines 28 of 28 through complete. Port to port: 1-Up with a scored line (the score bar "110 / 0 pts", "Score Set:
  110", the letter, the round's winner).

**Death Race (2026-11-17; WORK IN PROGRESS: offered only with `--online-skate2 ...race`, not by "all"). Since 2026-12-21 the
online list's Death Races run TU3's own `race_shared` under this port's key instead (research/ONLINE_HOM_DEATHRACE.md); this
Skate 2-graph race stays behind the flag.** The Rust port plays
online Death Races (net type 6, challenge type 19) by running Skate 2's race graph `r_2_2_dr_ur_02_ol` on a Skate 3 race's
data. This port now does the same. Research: side-session notes `online-deathrace-rust.md` (the Rust side, by file and line)
and `online-deathrace-s3.md` (this port's side).
- **The graft** (`missions/src/skate2_challenge.cpp`, the Rust port's skate3.rs ONLINE_GRAFTS): template `r_2_2_dr_ur_02_ol`
  with RaceType, VisualIndicators, RaceLocation (Skate 3's OnlineEndCameraLocation), StartLocation and RaceHeats from the
  race's local data. New here: the **record join** (skate3.rs graft_records). A value of a record type (heat, leg, branch,
  gate) names a record by class and key; the record is resolved when the challenge is built into the value itself (its
  class's fields by name, on the first leaf record of its class in Skate 2's data with that record's own fields dropped; a
  gate takes every field its Skate 3 parents give it; a leg's Skate 3 `Gates` is Skate 2's `RandomGates`). HOST: the Rust
  binding resolves lazily through its database; the field names here are the identifiers in the graph's own chunks. Also:
  a Skate 3 value of an enum type the Skate 2 binding gives as an int (a race's RaceType) is a number; an array field
  without a value is its array object with Count 0, as attrib_lua.rs push_field gives it (this is for every Skate 2 graph).
- **The race manager** (`missions/include/skate3/missions/challenge_race.hpp`): the Rust port's race.rs
  (cChallengeRaceManager): legs of gate centres (a leg's SplitTimeTriggers: in Skate 3's races the finish volume alone),
  each racer's estimated time to finish = distance along the legs / 9, ranks by its sort (finished, racing, left), the
  leaderboard rows every 30 updates (Skate 3's own rules, where they differ: ONLINE_HOM_DEATHRACE.md 7). Updated once a tick after the timers (`ChallengeRuntime::after_timers`; the online host
  calls it after voting::update, before the effects, as system.rs orders them). HOST: plain float lengths where the Rust
  port uses its VMX stand-ins.
- **Natives** (`challenge_natives.cpp`, "==== Death Race ===="): Race.* (11), Map.AddRaceGate / CheckPoint / Finish /
  RemoveRaceObject (handles only), VisualIndicators.AddTriggerIndicator / RemoveTriggerIndicator / RemoveByType (kept in
  `ChallengeContext::trigger_indicators` for the host), ChallengeTimer count-up timers, pause and GetCountupTime /
  GetCountdownTime (float ticks * 0.016666668), ChallengeManager.SwitchChallengeCamera (kept in
  `ChallengeContext::challenge_camera`; nothing draws it yet), Trick.GetCompletedGrindDistance / IsDoingTrick /
  IsSkaterInAir, Time.GetVisualGameTick, NIS.EnterOnlineNISUsingDefinition (through the game's enter_nis), and stubs for
  sound, speech, replay, save and the AI racers. Skate 2's enum tables Race.eRaceType / eRaceGateAudio /
  eRaceMusicProgress, VisualIndicators.eChallengeIndicators, ChallengeMusic.eSk8MissionMusicTrigger. Native arguments are
  read five tables deep (was three: heat.Legs[i].SplitTimeTriggers[j]).
- **The online host** (`online_challenge.hpp`): the frames' tester base, the mission index's trigger volume centres and
  locations for the race manager; every trigger volume id in the joined heat records goes into the volumes the trigger
  pass tests; the gates the script marks are drawn as indicators at the gate volume's box (HOST: Skate 3's ribbon
  indicators racegate / racegate_finish).
- **Run.** Lab (`tools/challenge_lab ... race_univ_01 --skate2 <Skate 2 db.big> --party 2 --online --game-mode 5 --auto`):
  the whole graph from initial to complete, no missing native. Two hidden clients on the local server: start grid, 3-2-1,
  run_heat, the first gate crossed on both games at the same tick, the board (RankNameTime) with the leader's time, the
  180 s limit. AGAINST THE RUST GAME (it hosts `create:6:race_univ_01`, this port joins and pushes through the first gate):
  14 of 14 state changes on the same tick through complete, and the same final ranks (this port 1, the Rust game 2).
- **The course's markers** draw: the route's chevrons (the race's VisualIndicators) and a ribbon at every gate the script
  marks. Their splines (right_chevron 0x1AE2503E38707, racegate 0x1AE2703E38707) are in visual_indicators_sk82.rx2 flagged 2
  (not billboarded, the park markers' kind), which `find_indicator_spline_tu3` only gives when asked for world-space splines
  too: `draw_indicators` now asks again that way (notes `online-deathrace-splines.md`). Seen: the next gate's ribbon across
  the way ahead of the start grid, the board with the leader's time and the second racer's split. HOST: one gate style
  (racegate; racegate_finish for RaceFinish); whether the next gate differs from the others in retail is unchecked.
- **NOT done** (why the type is not offered by default yet): no race was FINISHED in any
  run (nobody reached the finish volume: FinishPlayer, the finish camera, a finisher's time and results are unrun). The
  results screen (eResultsLBType DeathRace: place, name, time) and the finish camera are not drawn. The heat's online scene
  ("Online_RaceStarts_0N") goes through enter_nis: its length against the Rust game is unchecked beyond the runs above. The
  Rust tester posts events for every trigger of the world (it entered 0x2c701706003d071c, not one of the heat's); here only
  the heat's volumes post. FollowMe / TrickForTime race types (RaceType 1, 2, 4) are untested. No Online Challenge Map tab or
  lobby label for net type 6 yet.

**The Player List, Quit Session, the tabs (2026-11-15; the user: "player list has a UI use it", "i cant leave a game it
doesnt do anything", "the carreer section is still there with nothing to press in online normally its just not there
at all").**
- Player List is TU3's screen: `online/friends.swf` (screen registry entry 64, FE state 57) in its Players mode,
  `PlayerListScreen` (`assets/pause_submenus.*`; notes `online-player-list.md`): the session's other players a row; A on
  one opens the movie's sub-menu with the host's Kick (TU3's confirmation `ID_MESSENGER_KICK_CONFIRM`) and Make Host
  (the server's KICK_PLAYER / MAKE_HOST requests); a join or leave refreshes the list. Alone, TU3's state shows the popup
  "You are the only player in the session." instead of the list, and so does the port. HOST: TU3's rows for everyone
  (Send Friend Request, View gamer card) are the console's and are left out, so A does nothing for a guest.
- Quit Session leaves at once. The port had put a Yes / No popup in front with No as its default, so A did nothing; TU3
  has no confirmation (the user's capture goes straight to the loading screen). HOST, 2026-11-30 (the user: "leave should have a
  confirm on it"): it asks again, the same No / Yes popup over the crossbar as Leave Challenge and End Challenge ("Are you sure
  you want to leave the online session?", opening on No; down + A is Yes; `confirm_crossbar_row`). Test aid:
  SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE now walks down + A on the popup (quit_popup.png).
- An online mode's tab with no row to press is not shown (`CrossbarMenuModel::visible_tabs`): TU3's tables give
  ONLINE_FREESKATE a Main tab (skate.Profile: Career) and a Create tab (Replay Editor), whose rows the port greys out.
  (2026-12-11, the user: the Replay Editor belongs in online free skate: its row now works there and the Create tab shows;
  research/REPLAY_EDITOR.md section 8.)
  The pause menu of a session then opens on the Xbox LIVE tab, with Learn and Options beside it, as ONLINE_CHALLENGE's.
- RUN hidden, local Rust server, menu inputs: the list with one other player, the sub-menu (Kick, Make Host), Quit
  Session from a private lobby (offline at once, Career crossbar), the free skate session's three tabs; a S.K.A.T.E.
  round of two clients with each watching the other's turn through the other's camera, the board listing both, and the
  results screen on the one left when the other went. NOT run: Kick and Make Host through to the server's answer.

**S.K.A.T.E., Spot Battle and Hall of Meat with the Skate 2 port's players: SKATE 2's own scripts (2026-11-15).** For
these three types on a Skate 3 map the Rust port runs SKATE 2's state graph of a template challenge (its
`ChallengeCore.vlt`: `ol_skate_01_ot_plazastairs`, `f_1a_24_ots_svm13_rockgap_ol`, `ol_hom_20_svm05_megacompound`) with
the Skate 3 game's data grafted into the template's records, on Skate 2's natives. This port can now run the same
script on the same data, built at run time from the user's own two installs (nothing of either game is in the repo):

- `missions/skate2_challenge.*`: Skate 2's `data\db\db.big` (a BIG4 archive) and its vaults read with the Rust port's
  lookup rules (`Skate2Database`); `build_skate2_online_challenge` grafts a Skate 3 game onto its template as that
  port's `attrib_db.rs graft()` does (a new record under the template's PARENT with the template's own values minus the
  dropped fields, plus the Skate 3 values from the game's own records; a dropped field Skate 3 has no value for reads
  the parent chain), with that port's script fixes (`script_fixes.rs`: the S.K.A.T.E. `prepare_follower` bytecode
  correction and `check_players` wrapper, the three Spot Battle "Skate 3 rules" wrappers; the Lua text verbatim,
  compiled at run time); `skate2_online_games` lists the games that port offers with its filters (9 S.K.A.T.E., 32 Spot
  Battles, 17 Halls of Meat: Skate 3's type 31 `hom_*_sp` games, not the type 33 ones this port plays among itself);
  `skate2_port_graph` hands the result to `ChallengeRuntime`. Lab: `skate3_challenge_lab <s3 db.big> <game> --skate2
  <s2 db.big>` (`--list`, `--party N --online --game-mode 5 --auto`), `--skate2-games`, `--skate2-all`.
- The runtime and the natives follow the Rust port's Skate 2 natives behind switches whose defaults keep TU3's
  behaviour (`ChallengeRuntime::skate2_rules`, `ChallengeGame::skate2_graph`): the current state's handlers before
  `global`'s, an expired timer kept one update, `HOM.GetHOMScore`, `AI.RepositionAI`'s 1.0 s default, `Skate.*` (a
  ring of five set tricks, repeated = same trick and spin, `MatchedPattern` on the facts' pattern flags and spin), the
  voting natives, `Trigger.ResetTriggerVolumeState`, the 5-argument `Online.OnlineChallengeComplete`.
- The round host (`online_challenge.hpp`, `load_skate2` / `use_skate2_challenge`): the facts in the Skate 2 game
  type's scope (S.K.A.T.E. 4, Spot Battle as Own the Spot 9, Hall of Meat 31: `FactsScope::for_challenge_type`), the
  Rust port's trigger tester (a cylinder from the facts' three tester points), votes through the facts' notes, and
  scenes: that port plays a scene the script asks for only when it is one of Skate 3's camera scenes that Skate 2's
  scene directory lacks (`online_scenes.hpp` reads `data\scene\scene_000.bin` of both games' `miscboot.big`); such a
  scene runs its length here (HOST: not filmed) and its end reaches the script through the round's presentation
  leader, as there; any other scene goes as "no scene".
- The facts are filled as the Rust port's Skate 3 physics mode fills them (`online_facts_frame.hpp`; see "Physics").
- The Skate 2 data is found through `config.ini` `skate2_data` (the folder holding `data\db\db.big`; it sets the
  environment variable `SKATE2_DATA`) or a `skate 2 data` folder beside the game's folders. Without it nothing changes:
  the three types stay games of this port's own (TU3's graphs, this port's own keys).
- With the data, the shared games are in the list under the retail key, in place of this port's own game of the same
  spot (Hall of Meat: the type 31 games in place of the type 33 ones). That is the default since each type ran a whole
  game tick for tick against the real Rust game (below); `--online-skate2 <skate,spot,hom|all|none>` narrows it or
  turns it off (`none`: this port's own games of TU3's graphs). A round that diverges would stall the other players,
  and those are real players on the live server: after any change to the script path, run the Rust game as a peer
  again before shipping it.

**The trigger test of a Skate 2 script round (RUN 2026-11-15).** Every game derives a player's enter / exit of the
challenge's volumes from the facts' three tester points, and the script acts on them (S.K.A.T.E.: leaving the start
volume starts the attempt), so the answer has to be the same on every game, tick for tick. The Rust port tests the
tester cylinder against the trigger's box with its port of RenderWare's `Overlap`: sixteen candidate separating
directions (the cylinder's axis, the box's three normals, six rim / corner-edge pairs, six centre-line / silhouette-edge
pairs), the best of them, `!(separation > fatness1 + fatness2 + padding)`, behind an inclusive bounds test. That is not
an exact distance: it goes on reporting an overlap a little after the shapes have parted. `online_trigger_overlap.hpp`
ports it operation for operation in single precision (`std::fma` where the Rust code has `mul_add`; /fp:strict), and
`Host::tester_overlaps` calls it; ctest `online_trigger_overlap` replays recorded tester points against the recorded
volume (overlap through tick 1894, apart from 1895, the Rust game's exit tick). History of the difference, for whoever
touches this again: an exact convex distance test in float flickered in and out at world coordinates (41 ticks early),
the same test in doubles was 1 tick early, the port of the Rust routine is on the tick.

**Against the Rust game, S.K.A.T.E. (RUN 2026-11-15).** The Rust game hosting `skate_univ_01`
(`SKATE2_DIAGNOSTIC_ONLINE=create:5:skate_univ_01`), this port joining with `--online-skate2 all`: the round loads
("runs Skate 2's script (template ol_skate_01_ot_plazastairs, 1 script fix group(s))"), the intro scene `skate_univ_01`
runs 300 ticks and both games leave `pres_overview` on the Rust leader's announcement at tick 336, and a game of many
turns ran with 78 of 78 state changes on the same tick (to tick 15212, where the test's time limit stopped the Rust
game). Compare two logs with the session's `cmp_states.py <rust log> <port log> <challenge>` (Rust `career graph <name>
@N: enter <state>`, this port `ONLINE_CHALLENGE @N-1 STATE a -> b`); the Rust game prints its trigger events as `career
trigger: enter|exit 0x<guid> player N`, this port as `ONLINE_CHALLENGE @T trigger enter|exit 0x<guid> player N base ..
com .. top ..`, and `SKATE2_TRACE_ONLINE_INPUTS=<from>-<to>` makes the Rust game print every player's frame of those
ticks. Later runs the same day, all whole games with every state change on the same tick: S.K.A.T.E. with both
skaters sent into the spot (`SKATE2_DIAGNOSTIC_TURN_TRICK=150:15::d-ul:2c701706001501bf` there, `--online-turn-trick
150:15:2c701706001501bf` here): 111 of 111; this port's kickflip in the spot is the set trick on both games ("Trick
set!"), the Rust player does not copy it and takes a letter, "Repeated Trick!" on later turns, results. Spot Battle
`ots_univ_01_ol` (`create:0:...`; give the Rust test peer `SKATE2_DIAGNOSTIC_ONLINE_START=7200`, a one-player type
starts alone otherwise): 28 of 28, three rounds, the flythrough scene `ots_univ_01_intro` (420 ticks). Hall of Meat
`hom_univ_01_sp` (`create:7:...`): 28 of 28. 1-Up `1up_univ_02` with the Rust game in its Skate 3 physics mode: 41 of
41, and its printed frame of this port's player carries the ended trick with `trick_attrib_key 0x720b8465436ff5c4` =
`StringHash64("kickflip")`, `trick_index 114`, type 2: the trick as that port's own Skate 3 physics mode names it.
S.K.A.T.E. with THIS port hosting (the Rust game `join:5`): the port, as the presentation leader, announces the intro
scene's end, and the games run in step. Not exercised: a successful copy in S.K.A.T.E., a scored line in Spot Battle,
a scored bail in Hall of Meat (the test pads scored nothing there), three or more players (voting), a player leaving
mid-round.

**S.K.A.T.E. barrier break (a setting of this branch, user request 2026-11-15; a quality-of-life mod: never on
main).** Skate 3's S.K.A.T.E. graph is Skate 2's plus one handler: `skateroffboard` in `wait_for_scoring` and
`wait_for_copy` ("Went offboard!!!", the attempt fails with "Invalid trick attempt"). Skate 2's graph has no such
handler, and in both graphs leaving the spot volume in the air with a valid launch trick does not fail the attempt and
the entered-volume flags stay set, so in Skate 2 a player could clear out of the S.K.A.T.E. area in the air, get off
the board before landing, and then set the trick anywhere outside it. `config.ini` `skate_barrier_break = on`
(`--skate-barrier-break`; default off) brings that back where TU3's graph runs: Party Play does not post
`skateroffboard` in a S.K.A.T.E. (`party_play::Host::barrier_break`), and in an online round of TU3's graph the local
skater's facts do not report the off-board flags (`online_challenge.hpp local_frame`), so no game posts the message and
the round stays in step. A round shared with the Skate 2 port runs Skate 2's own graph and allows it whatever the
setting. Checked hidden in Party Play (`skate_indu_03`, a pad that gets off the board during the attempt): off, "Leader
failed because of invalid trick" at once; on, the attempt goes on.

**Checked.** Lab: `skate3_challenge_lab db.big x --party-all 2 --online --game-mode 5` runs all 72 placed challenges
of the four graphs to their end as network games (auto-play). Two hidden game clients through the real Rust server
(built locally with the release key): see HANDOFF.md for the runs. `online_net` test: the facts coder's round trip,
the `Facts` message.

## The pose on the wire

A frame is the Skate 2 replay recorder's: a 208-byte header (52 words; only words 32..51 travel: root rotation
quaternion, root world position, board speed, flags) and, on sample ticks, one local scale / rotation / translation
per bone of the Skate 2 skater's presentation hierarchy (148 bones, RIG_TPOSE of its SkaterPresentationDB), the hips
and the board (SKATEBOARD_ROOT) in the root's space, plus twist ratios, the camera, an audio record and a trick HUD
record.

COMPARED 2026-11-15 (both games' `data/anim/SkaterPresentationDB.abin`, read with this port's abin loader):

- Skate 2: 148 bones. Skate 3: 131.
- 127 are in both, in the same relative order, with the same parents and bit-identical RIG_TPOSE locals.
- Skate 3 only: LEFT/RIGHT SHOULDERHLP, LEFT/RIGHT UPLEGHLP (TU3's helper bones).
- Skate 2 only: HEADEND and twenty hair bones, at the end (wire indices 127..147).

So the wire's bone order is derived at run time from the retail Skate 3 skeleton (drop the four helper bones) and
checked against known Skate 2 indices (TRAJECTORY 0, HIPS 1, HEAD 8, SKATEBOARD_ROOT 25, RIGHTARMTWIST 70,
LEFTUPLEGTWIST 77). PROVISIONAL: the rest pose of the 21 bones Skate 3 lacks is typed into `online_play.hpp`
(`wire_extras`, Skate 2's RIG_TPOSE values): this game has to send something for them.

- **Sending**: each skin joint's world matrix (palette x inverse of its inverse bind) becomes its bone's local against
  its presentation parent; bones the skin has no joint for stay at bind. Root = the animation root
  (`roots.animation_to_world`); board bone = the deck body. Twist ratios = animation/twistbones (arm, forearm,
  forearm1, up-leg). Camera, audio record and HUD record are sent empty (accepted: no spectating view, no sound, no
  trick HUD of this player on other games).
- **Receiving**: rotations and translations from the wire on the presentation bind, the twist and helper bones made
  with TU3's own formulas (`presentation_helpers.hpp`, 82474A80) as the sender's game makes its own, hierarchy
  composed under the root, palette = bone world x the puppet skin's inverse bind. Playout: seven ticks behind the
  newest frame, advancing at 60 ticks a second and steered to that target; root and pose blended between the frames
  around the moment on show, never across a teleport flag.

## Other players' skaters and Edit Skater in a session (2026-11-17, branch online-skaters)

The user (2026-11-16, after playing the online build): "skaters doesnt share or sync and i cant edit skater now". Spec and
trace: side-session notes `online-skater-trace.md`; state and test rig: `online-skaters.md`.

**The Recipe message (`online/remote_look.hpp`).** The server never reads a recipe: it stores each member's last one,
relays it, sends the stored ones to a joiner, drops one that comes less than 2 s after the member's last, and takes the
first as "this player is in the world" (RECOVERED, Rust `crates/skate2-net/src/server.rs`). Two formats cross it:
- A Skate 2 Rust port game: byte 0 = 1, then its replay archive's character catalog, big-endian: one recipe in the game's
  own `CharacterEntity::Pack` v7 stream with Customizations v2 (components -> model -> LODs -> material -> {channel,
  texture id}; colours bound to a model and material id; 21 body weights), the sender's skinning tables and its rig
  (RECOVERED byte for byte from Rust `session/online/remote_skater.rs`, `replay_editor_archive/{codec,characters,records}.rs`,
  `skate2-formats/src/recipe.rs`; CHECKED on two blobs real Rust games sent: 31,641 bytes for the default skater
  `marquee` / `tutorial_male`, 32,414 bytes for a created skater `createacharacter` / `cas_db`). `decode_look` checks every
  count against the bytes left before allocating, holds the recipe to the Rust receiver's limits (32 components, 4 models a
  component, 4 LODs a model, 64 LODs, 512 texture parameters), validates and skips the skinning tables and the rig (this
  port binds by bone name from the part files) and refuses trailing bytes.
- This port: 'S' '3', a format byte (1), a kind byte: 0 the stock skater, 1 a pro (u8 length + his marquee.big recipe name,
  `[a-z0-9_]{1,48}`), 2 a created skater (u16 length + the profile text Edit Skater's builder takes, cut down to its
  select / scalar morphs.* / tint / stamp / male lines, every field checked: `checked_profile_text`). DESIGN, this port's
  own. Byte 0 is not 1, so a Skate 2 game answers it as it answered the empty recipe this port sent before: RUN, the Rust
  game's trace says "character failed: character format 83" and "shows as the default skater".
A look that is empty, of another format or fails a check is the stock skater here (as the Rust port shows its default).

**Sending.** `online_local_look(character_model)` (main.cpp): the scene's character is a pro when its folder is
`pros_f` / `pros` / `cas/marquee` (name = the file's stem), the created skater when it is `private/cas/custom.s3skater`
(text = `private/cas/custom.profile.txt`, the text it was built from), else the stock skater. `Session::set_local_look`
keeps the bytes; the first recipe of a game goes with the first frames, a changed one (back from Edit Skater, another
character) goes on its own from `update()`, never within 2 s of the last.

**Receiving and drawing (`tools/deck_viewer/online_looks.hpp`, main.cpp "The other players' own skaters").** The puppets
start as copies of this game's character; each slot keeps the key of the look its bundle shows. A player's new recipe is
taken up when the worker is free: a pro = `marquee_character` (his marquee.big build) + `load_character_swap`; a created
skater = `CasLiveSkater::build_for_puppet` in memory from this game's own part data (a part it lacks, e.g. a DLC pack that
is not installed, is left out; no cloth); a Skate 2 character = `build_skate2_skater` (below); the stock skater otherwise or
when the build fails. One build at a time (`std::async`), the finished ones handed to `DebugViewer::replace_extra_actors`
together once nothing more is being built, so players who arrive together cost one swap. Each call used to rebuild the
scene's whole upload (0.5 s in University: the join freeze); since 2026-12-06 it replaces the skater model's part alone
("The join freeze" below). A puppet is not drawn while its player's look is awaited
(3 s from arrival) or in work (8 s at most). HOST: the batching, the hide and its limits are this port's.

**The viewer (`DebugViewerOptions::live_actor_looks`, `DebugViewer::replace_extra_actors`).** With the option the load keeps
the map, the board, the player's character (before `merge_character` took its textures) and every extra actor bundle's
materials and textures as read; unlike `live_character` it leaves the cloth clock alone. `replace_character`'s second half is
`rebuild_live_upload`, shared by both swaps. A swapped instance gets a bundle of its own (no look slot); bundles no instance
shows any more are dropped. NOT MEASURED: the memory of the kept copies in a district (Party Play keeps the same).

**Skate 2 players (`assets/skate2_data.hpp`, `tools/deck_viewer/skate2_skater.hpp`).** The recipe names files of Skate 2's
`data/content/createacharacter.big` / `marquee.big`: mesh `data\content\<category>\model\<schema>\<component>\0x<arena
id>.rx2`, texture `data\content\<category>\texture\0x<id>.rx2` (RECOVERED, Rust `recipe.rs asset_requests`). They are
read at run time from the user's Skate 2 data folder, the one the shared games' db.big is already found in (`SKATE2_DATA`,
else a `skate 2 data` folder beside the game's or up the tree): `Skate2Big` reads Skate 2's BIGF / BIG4 archives (named
table, RefPack payloads; RECOVERED Rust `big.rs`, `mount.rs`). Nothing is converted or copied.
- RECOVERED by reading every part file of both games (notes 2.7): the part meshes and textures are one RW4 format (same
  vertex and texture formats), and every shader variant a Skate 2 skater part names exists in Skate 3's
  `material_character` class. So the parts go through this port's own `read_cas_part_geometry`, `decode_cas_texture` and
  `build_cas_part_material`, as a pro's. RUN: both captured characters and Skate 2's big_black build with a native bank for
  every part.
- PROVISIONAL: a Skate 2 material is shaded by the effect SKATE 3's vault gives its variant. Where that effect samples a
  map the Skate 2 material lacks (Skate 2's skin has no specular map) a flat 1 x 1 stand-in is bound
  (`cas_part_missing_channels`: specular 0.15 grey, flat normal, opaque alpha) so the part keeps its native bank.
- The colour a player gave a part is the customization colour whose model and material ids are the part's (Rust
  `edit_skater_colour_filter.rs bound_to`): the bank's modulate colours. CHECKED on the created skater's blob (a red skin on
  the face and bare torso, black hair).
- The rig (`online_play::Rig::make`) has Skate 2's 21 own bones after the presentation skeleton's (the head's end, the five
  hair chains; binds = `wire_extras`), posed from the wire, so hair skinned to them follows a Skate 2 player's pose.
- The body shape of a created skater: the recipe's 21 weights go onto the parts' morph targets by the Rust port's
  reconstruction of the game's blend job (`rendering/character_morph.rs`): the body zones' keywords are read from Skate 2's
  `data/db/db.big` skater vault (class 0x7F47CA62F4100F41: the layout's int at +4 = zone, its text at +0 = keyword;
  `Skate2Characters::morph_zones`, 21 found), a mesh's targets are ordered by the zone their name starts with
  (`global_fat...` counts as `fat`), and the k-th target in that order takes the k-th weight (the game hands its sorted
  targets the weights in sequence, not by zone), added to the positions when above 0.001. RECOVERED from the Rust code;
  RUN on the captured created skater (3 of its 6 parts shaped, PNG looked at: a whole, plausible body); NOT checked against
  a picture of the same skater in the Rust game. Normals are not morphed (the port's own created skaters' are not either).
- NOT DONE: cloth (extra actors are skinned rigidly), the player's own board and deck graphic (a puppet rides the shared retail board),
  reading the Skate 2 disc image in place (the extracted folder is read; the Rust port also reads the `.iso` through
  XDVDFS). This port's skater in a Skate 2 game: done 2026-11-29 ("Our skater in a Skate 2 game" below).

**Edit Skater.** The regression (RECOVERED by reproduction on bb67ce6): the seven puppet slots were loaded in the
character-creator set too, and `replace_character` refuses to swap the skater while extra actors without sources are up, so
every part pick logged "CAS could not swap the skater in place" (the Free Play picker's swap the same). The set gets no
puppets. In a session there was no way in (TU3's ONLINE_FREESKATE / ONLINE_CHALLENGE modes have no such row, and
`Session::configure` left the game when the next map was the set). Now: `configure(..., scene)` keeps the game while the set
is up (the session says Busy from there: the server kicks a member silent for 2 s), a round that loads meanwhile is declined,
the online pause menu has an Edit Skaters row (HOST, as the Rust port's online Edit Skater: the Career mode's own
`MyCareerTeam` row above Leave Challenge / Quit Session, not during a round), the crossbar takes the session's mode before it
opens on arrival, the lobby panel is not drawn over the set, and back from the set the skater is put at the session's
location again. The Rust port's editor is an overlay and its skater idles in the lobby under it; here the set is its own
scene, so the session sends the last sample it sent again from the set (`Session::update`: standing still, a run of three
ticks every twentieth of a second) and the others keep seeing the player where it stood. HOST: the last pose, not an idle
animation; during the two loads (into the set and back) only Busy goes out, so the puppet can blink out for the load.
RUN: the watcher's PNG while the other client was in Edit Skater shows it standing in the lobby (st_W d2300.png).

**Pulled out of Edit Skater (2026-12-15, branch `edit-skater-online`).** User: "when someone's in edit skater and the map
switches it bugs the whole lobby out, make it so if the lobby is gonna switch maps or start the challenge it pulls the client
out of edit skater". Before: the session's move to another district travelled straight from the set (a plain map load with the
set's arguments), and a round that loaded while the set was up was declined (`round_loaded(false)`: out of that round). Now,
while Edit Skater is up and the session has a move (`travel_pending`) or a round to load (`round_load_pending`), main.cpp runs
Edit Skater's Finish without its question (`CreateSkaterScreen::finish_now`: any popup closed, the record saved, the skater
built, the take_cas_exit path) and goes back into play (no crossbar). Neither is taken on the set; `Session::configure` keeps
them on the way back (`back_from_scene`: no travel reset; a loading round is not left), so the world then travels or loads the
round (the server waits up to 90 s for every player's load, `LOAD_TIMEOUT`). The set's other screens (Free Play picker, Call /
Swap Skater, Trick Guide) keep the old behaviour.

**RUN** (hidden clients on a local Rust server, PNGs looked at): Edit Skater signed in and inside a joined game; two port
clients, a pro and a created skater, each drawn on the other's screen; a jacket changed in Edit Skater mid-session shown on
the other client; the real Rust game joining this game's lobby with its default skater and with a created skater (a copy of
the user's Skate 2 save), each drawn from Skate 2's data; the Rust game's trace for this game's player. `online_net` tests
cover both formats (synthetic vectors, limits, truncations, hostile names and texts, the two captured blobs when present).
Test aids: `--menu-input F:shot=NAME` (PNG into `SKATE3_ONLINE_SHOTS`), `SKATE3_ONLINE_TEST_LOOK=<file>` (send a file as this
game's Recipe), `SKATE3_ONLINE_RECIPE_DUMP=<folder>` (keep received Recipes).
Also RUN: three clients, the second and third arriving together (one swap of two puppets, 0.46 s); hostile Recipes through the
wire (noise under version 1, a real character with a component count of 0xFFFFFFF0, a "../.." recipe name, 128 KiB of
0xFF: each refused with its reason, the puppet shows the stock skater, nothing written); Party Play's turn swap after the
`replace_character` refactor. MEASURED (one client, University, one sample each): private bytes peak 2,308 MB without and
2,459 MB with `live_actor_looks`; load "ready" 8.0 s and 10.1 s (the kept copies and the part data opened at load).
**NOT RUN:** a real link, the live servers, a real controller through the new menu row, a Skate 2 player wearing Skate 3
clothing (the Rust port's linked Skate 3 data: its recipe then names files this reader does not look for).
**KNOWN COSTS:** a swap freezes the game for the rebuild (0.3 to 0.5 s) whenever a player arrives or changes skater; a
created skater's part this game lacks (a DLC pack not installed) is left out, not replaced by the slot's default part.

## Other players' sound, the score bar, the object dropper (2026-11-17 night)

The user, after playing with another player: "sounds betweek clients just dont work idk how wispp does it", "object dropper
should be disabled in online", "the score display is like updating based in the best score while im in a run it should
update ... after a run and it should also expand to fit more score", "it keeps flashing challenge starts in 15 seconds".

- **The audio record** (`online/include/skate3/online/audio_record.hpp`): what the Rust port sends in every frame (its
  `online/audio_record.rs`): Skate 2's `SkaterAudioPhysOut`, the PhysOut values `AudioPresentation::FillSkaterData`
  (0x827f4c48) reads, flattened in that port's `visit` order: 123 floats, 35 integers, then 43 flags packed into 2 words;
  the centre of mass, deck and wheel positions as offsets from the frame's root. This port sent none, so a Rust game heard
  nothing from a Skate 3 player, and this port played nothing of anyone. Now main.cpp fills one each simulation tick (before
  the tick's audio block, whether or not the game has sound) from the values the local skater's own sound reads: the COM and
  its velocity, the deck's position / velocity / nose / up, the solved wheel contacts and points, the wheels' surface tags
  and seam patterns, the ground speed, grind / bail / manual / brake / push, the state number (500s = off the board, as both
  games number them). PROVISIONAL: the hips' Y axis is the deck's nose; a wheel's landing strength is its speed into the
  ground at touchdown; no scorable id (Skate 2's numbering differs) and no grind type. `Session::sample` decodes the record
  of the frame on show at the root shown (`RemoteView::audio`), with the wheel landings of the ticks passed since the last
  frame drawn OR-ed in. Test: `online_net_tests` (the layout's counts, a round trip, a short list refused, the root offsets).
- **Playing it: TU3's second CSTATE_Player.** `CSTATEMGR_Player::EnterGamePlay` makes two states with every player object;
  `UpdateParams` attaches the local skater and another skater within 30 m of microphone 0 (the Rust port's
  `PlayerManager`, `player/mod.rs`). The second state's objects are the MixMap's second instances (`RETAIL_INSTANCES`: slot
  1 has two). `BoardRollingAudio` (viewer/src/grain_audio_output.hpp) now holds that state's board: a second
  `rwac::SkateBoard` with `local` false (TU3's non-local branches: one rolling slot, no distortion / modulation / pattern
  ducking), its own four grain timers, InitSFX on attach and Destroy on detach. Each tick it writes PlayerPhysics
  ctl(1, 0, 1) as `UpdateNicotine` (0x8253dc30) does for a non-local skater: input 9 = not the local player, 11 = the bail,
  12 = the NPC wheel type (the opposite of the local skater's, `GetNPCWheelType` 0x8254fee0), 13 = the speed relative to the
  local skater capped and slewed by GeneralAttributes RelativeSpeed; the positions ctl(1, 1, 1) / ctl(1, 2, 1); the board's
  SetDMixInput writes go to obj(1, 0, 1), and its UpdateParams / ProcessUpdate run in TU3's group A / B order beside the
  local board's. main.cpp picks the skater: within 30 m of the camera (the listener), the one playing while it stays in
  range, else the nearest (HOST: TU3 takes the first in range in the frame's order). Its pops, landings, wheel hits and push
  plants: a second `CollisionAudioOutput` made `make_remote()` (TU3's second state's SFXObj_Contacts on the MixMap's
  Contacts obj(1, 1, 1); not the local player's effects (`skate3_effect` local false), spread 0, no ollie / land L4
  sweeteners), driven each tick by `update_landing` with the other skater's wheel contacts and surfaces, its board's
  position and its velocities (the listener and the local skater of the frame stay). Off the board or bailing is not
  airborne (no landing when it steps back on). The take-off's pop needs a trick under way: a Skate 2 game's scorable id, or
  this port's `is_starting_to_jump` (sent = the local audio's trick flag at the take-off). The rail, trick (flip), clothing
  and footstep objects are not run for it yet.
  RUN (online-sound.ps1, two hidden clients, the listener's sound to a WAV): the rider attached ("BOARD_ROLLING remote board
  attached"), its rolling level 3818 / grain volume 0.117 at 4.9 m/s 7 m away, 371 / 0.011 at 0.46 m/s 21 m away, 0 at rest.
  A second run with the rider arriving 35 s later: attached on its arrival, detached when it left ("no other skater in
  range"); the listener's level rose 1 to 1.5 dB over the flat -28 dBFS ambience while the rider rolled at 5 to 9 m/s 5 to
  12 m away; the WAV's peak (-3.1 dBFS, the spawn) the same as the listener alone. A third with the rider ollieing: its
  take-offs on the second Contacts (ollie cues 1097 at level 0 and 1099 at level 2 with the scrape, no L4), its wheel hits
  (cues 1073 / 1076 / 1079, wet send 0.07 to 0.11), the WAV's peak -2.2 dBFS.
  NOT RUN: against the real Rust game (does it hear this port's record; does this port hear its), by ear.
- **The score bar** (hud2/dpo): "15,902 / 15" came from main.cpp passing the grouped number into ID_DPO_STR_POINTS's
  `{0:points}`, which `fe_format` read with stod (15). The retail rule (the Rust port's localizer, ProcessPoints 0x8255a468 /
  the integer token): `points` and `d` read the argument as atoi and print it grouped. `fe_format` does that now and the
  callers pass the plain number ("98,765 pts"). HOST (the user's rule): the round's best (B) is held while the bar is up for
  a run and catches up when it hides; the run's score (A) counts on. The bar's width: TU3's movie never resizes its box (the
  clip tree, test aid `SKATE3_ONLINE_TEST_DPO=<a>:<b>`: mDPO.mPrimary's shape keeps x-scale 100; AlignText only slides the
  numerator and the separator left of the denominator). "123,456 / 98,765 pts" fits inside it; ten-digit scores run past its
  left end, as they would in TU3. A host widening was tried (x-scaling that shape) and dropped: the visible box did not move,
  so it is drawn by something else. What the user saw ("15,902 / 15", a best that looked cut off) was the formatting bug.
- **The 1-Up's score to beat (2026-12-07, branch online-sync; user: "its not changing the score to beat thing on the hud
  after switching rounds", "person A hits 30,252, player b ... it should say 0/30,252 at the start").** The hold above
  released B only when the bar hid. A 1-Up keeps the bar up for a whole round: its setup_run (each run) calls
  DPOSetTitle, DPOSetParams(0, the round's best) and HUD2.Show(group, 15, true) again while the bar is up, and hides it
  only at end_round (traced headless: Show 15 true at every setup_run, false at end_round; a Session Spot shows it at
  challenge_running and hides it at end_turn). So the bar kept the B of the round's first run ("Set a Score", 0) for
  every later run. Now `ChallengeHud::Dpo::show_serial` counts HUD2.Show(…, 15, true) calls (also while shown) and
  main.cpp's hold lasts one showing: a new showing takes the current B. A Session Spot's run still holds its best.
  Checked: `skate3_challenge_lab ... 1up_univ_01 --party 3 --one-up-online` (ctest online_one_up_turn) now also fails
  unless every run shows the bar again and the bar's B at the run's start is vars.RoundBestScore: "to beat 0 5000 5000"
  each round. Party Play never held B (no change there).
- **Auto start**: off by default (above, "Challenges"). **The object dropper**: no quick-menu row, LB + B refused and an open
  world spawner closed while in an online game (props are this game's own; nobody else would see them).

## Other players' motion on 0.3.6 frames, the turn-wait flag (2026-11-24, branch ce-bugs)

User: "its not flickering, its got no interpolation on its jittering ... check its actually working on the new packet data".

**What 0.3.6 changed in the frames.** Nothing in their layout or pacing: `frames.rs` is the same (runs every 2 ticks while a
round plays, 3 otherwise, a pose sample at each run's end), and the Rust receiver (`remote_skater.rs` Playout, `around`,
`pose`, `header_at`) is this port's `Playout` / `Session::sample`. The one addition: `TURN_WAIT_FLAG` 0x0800 in header word 48,
set in the frames of a player who skates freely through another player's turn (Online Settings' Skate During Turn Wait); the
other games leave that skater undrawn and unheard (`RemoteSkater::turn_wait`). This port drew and heard it; now
`RemoteView::turn_wait` hides its puppet and keeps it out of the heard skater.

**Checked against the real Rust game 0.3.6** (scratchpad `rust_interop.ps1`: the Rust game built from `git archive v0.3.6`
with a short CARGO_TARGET_DIR (SDL's CMake objects must stay under 250 characters), its window inactive off every monitor,
`SKATE2_DIAGNOSTIC_ONLINE=join:8`, `SKATE2_DIAGNOSTIC_PUSH_OLLIE` under `--live-skating --live-controls-demo main-menu` with
`SKATE2_DIAGNOSTIC_FRONTEND_END` raised; this port hosting San Vanelona's free skate on a local 0.3.6 server, hidden, with
`SKATE3_ONLINE_FRAME_LOG=1`, a new diagnostic: every frame received and every moment shown). 5832 frames, every tick, in
batches of 3 every 2 to 4 local ticks; 2818 moments shown: none held, none going back, every one blended between two
received frames. The 2 to 3.5 m steps the motion trace showed were in the Rust skater's own roots (tick 2085 to 2086: 837.35 to
835.15 m, no teleport bit; its scripted push ran it into an obstacle), the same on every run. The `--online-trace` motion
line now also counts steps that turn back (root and drawn hips). NOT RUN: at the user's frame rate (hidden runs draw about 30
frames a second, `--max-frame-rate` does not lift it), over a real link, a Spot Battle with Skate During Turn Wait on.

## The spectated skater is the local player for the sound (2026-11-28, branch bug-testing)

User, two captures of one Megapark Spot Battle run by a Skate 2 player (Syphrus), one from a Skate 2 game and one from this
port: "audio is still wrong ... the skate 2 clip is quiet but its pretty obvs the difference". The same run lined up: the Skate
2 capture keeps a steady bed through every air (wind, flip whoosh); this port's went silent from each pop to the landing (above
2 kHz down to -93 dB, about 0.25 to 0.5 s each trick) and its pops were weak. The user's log (Online Fixes build 778002) during
that turn: 48 landings and not one `CONTACTS_ENGINE takeoff`, no `AEMS_SENSE_OF_SPEED` post, the second Class_Flips posting.

**What the Skate 2 port does.** `selected_session_online.rs` `online_audio_skaters` / `audio_roster`: the remote skater the
console follows (`online_audio_local`) goes to the audio as `local: true` and the console's own skater as not local, as
`Online.SwitchCamera`'s `SkaterManager::SetLocalIndex` (0x82600380) makes it: "its record sounds as the player's own does in a
replay". Its audio is record-driven for every skater (`presentation.rs` `fill_skater_data`), so every local-only object runs
from that record: Tricks, SenseOfSpeed, HandGrabs, Treatments, the L4 sweeteners, the local SkateBoard branches.

**This port (HOST, main.cpp `online_heard_watched`).** While spectating, the skater on show is the heard one (picked before the
nearest) and plays as the local player:
- Contacts (`CollisionAudioOutput::set_local`): the local effects, spread and the ollie / land L4 sweeteners.
- The grind loop (`AemsGrindAudio::set_local`): its packet's local fields.
- SkateBoard (`BoardRollingAudio::set_remote_local`): the local branches (both wheel slots roll, the distortion voice, the local
  effect). The voices are made with the flag, so a change attaches the board again (`BOARD_ROLLING remote board attached (...,
  as the local player)`).
- SenseOfSpeed: the one `AemsSenseOfSpeedAudio` runs from that skater's record (deck speed, |COM velocity|, bail) on the
  MixMap's second state (obj(1, 8, 1); `remote_write_inputs` writes its PlayerPhysics inputs, 14 included). The local skater
  waits pinned at the start meanwhile.
- The flip whoosh: the second Class_Flips (before: `online_spectating`, now the same flag).
Not ported for it: HandGrabs, Treatments, the AEMS heel steps, Class_Seams.

**The take-off.** The remote Contacts took off on "no wheel in contact" with a trick = scorable or jump start at that frame.
A Skate 2 record reaches no-contact a frame or two before either flag (Syphrus: 0 of 48); this port's own record never sends a
scorable (`raw_scorable_id` -1) and sets `is_starting_to_jump` from just before the wheels leave (`--online-trace` lines
`ONLINE sound edge`). Now (the Skate 2 port's `FillSkaterData`: in_air = `is_skateboard_airborne`): air on the record's
airborne flag, a trick = scorable, jump start or jump seen within 0.3 s, and the air edge waits up to 0.1 s for one (a roll off
a ledge takes off without a pop).

**Checked** (scratchpad `duo_flips.ps1`: A on a scripted virtual pad, push + flick in a loop, `--virtual-pad-input`'s new stick
names and `FROM-TO/PERIOD@A-B` repeat form; both clients record): B watching A posts A's take-offs with the L4 cue (12 in two
short turns), the wind (15 to 22 km/h) and the rattle (30 km/h and up) from A's record; flips3 (`SKATE3_SOS_TRACE=1` on B):
the wind on for 857 frames of A's turn, its dry level (obj(1, 8, 1) output 4) up to about 15000 at 24 km/h COM speed. A Skate 2
sender could not be run here.

**Quit Session out of sight (same day).** User: "when you leave a challenge you cant quit session if your host". The test aid
`SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE=1` (with `SKATE3_ONLINE_TEST_LEAVE`) logs the rows after leaving: the host's lobby
Multiplayer column was Start Challenge, Online Challenge Map, Player List, Host Actions, Challenge Options, Contacts, Xbox LIVE
Party, Edit Skaters, Quit Session: nine, and the crossbar movie has eight row slots (`max_subcats`), so Quit Session could be
selected but was never drawn (taking it worked). HOST: `CrossbarMenuModel::rows` leaves the Xbox LIVE rows this port cannot act
on out of the Multiplayer column (`online_row_unported`: Contacts, XBLPartyInvite, ViewInvites; they were greyed), and keeps
the quit rows inside the eight slots if a list is still longer.

## Pause overlay, the marker in rounds, Skate 2 titles (2026-11-29, branch bug-testing)

- **The pause menu online is an overlay.** User: "pausing the game, in online game should not pause the player it should just
  put the overlay on". main.cpp `held`: in an online game (Session::in_game, not the Replay Editor) the open menu no longer holds
  the ticks; the pad stays neutral (menu_open), so the skater rolls on with no input. Checked (mk1, the leave test's menu up
  mid-round): lab ticks 1970 -> 2216 over 120 frames, the closed menu's rate.
- **No session marker in a round.** User: "you shouldnt be able to use set and teleport to marker while in challenge". TU3's
  VerifyChallengeOkToSet and the rounds' marker natives are not ported (the career's ChallengeBridge handles its own); HOST:
  `marker_step` refuses set and use while an online round or a Party Play round runs ("MARKER set / use refused"). Checked
  (mk1, --marker-test): placed in the lobby, use refused in the round.
- **No career in an online game.** User: "u can still do carreer missions in online lmaoo, like reda should not be here" (Reda's
  sign-up arrow in a Spot Battle's lobby). The career's walk-up content all asks `MissionHost::career_available`: the sign-up
  characters (`challenge_signup_shown`), their indicators, the sign-up posters (the entry controller's admission), the walk-in
  teleports and the Challenge Map's career rows. Party Play shuts it per scene (`mission_entries_enabled`), but an online game is
  joined and left within one scene. HOST (TU3's online modes run the online challenge alone; INFERRED):
  `MissionHost::set_online_game`, called every frame with `Session::in_game()`, makes `career_available` false, stops the auto
  sign-up and Own the Spot discovery, and closes a poster open at the join; a career challenge already running plays on. Leaving
  the game opens the career again. Log: "MISSION_ENTRY career shut / open again", and "SIGNUP_CHARACTERS out: n of m" whenever
  the number standing changes. Checked (scratchpad online_solo.ps1, University, ots_univ_01_ol, a fresh career whose first
  challenge is Reda's ftl_univ_02): reda1: "out: 1 of 23", joined, "career shut", "out: 0 of 23", the online challenge ran;
  reda2 (SKATE3_ONLINE_TEST_LEAVE=300 + SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE=1): still shut after Leave Challenge (the lobby is
  still the game), then Quit Session, "career open again", "out: 1 of 23".
- **A Skate 2 game's HUD title.** The round's box showed no title for Skate 2's own games: `build_skate2_own_challenge` never
  filled the round's title_id. Now the CHALLENGES record's Title, else the global's (as `skate2_own_online_games`), shown as a
  literal through PauseMenuHost::localize_utf8 (Skate 2's string tables are its fallback; the movie's localizer has only Skate
  3's). Checked (girl11): "Can You Spell Girl?".
- **"skate 2 clients cant see my skater".** Then "they see me im just the default skater": done, "Our skater in a Skate 2
  game" below. Before that, ruled out as hiding: the Skate 2 port hides a remote player that takes part in a
  round from a game not in that round, and a round's participants in the lobby, unless its Show Ghost Players option is on
  (`selected_session_online.rs` `online_remote_hidden`); in a round, turn-based spots it marks hidden (`online_spot_hidden`).
  This port's frames say local, collidable (header 48 = 0xC000) and never TURN_WAIT.

## The online play-area boundary (2026-11-29, branch bug-testing)

Round 2's "out of bounds area for online where it like gives you the static for being out of range and then teleports you back"
was wired to ChallengeFades slot 0 (a graph's OutOfBoundsTime effect). Hidden runs since: no online round used it (Megapark's
Spot Battle, GIRL, Piers of S.K.A.T.E.; in S.K.A.T.E. leaving the spot is the graph's own failure, "Left spot volume and not
tricking"). The thing the user described is another system: **Sk8::Challenge::InvisibleBoundaryManager** (Skate 2's executable
as the Skate 2 port follows it, `crates/skate2-core/src/challenge/invisible_boundary.rs`). Every online game has a polygon in
`data/boundary/<challenge or free skate location>.xml` (miscload.big; Skate 3's holds 822, every `*_ol` / `ots_*` / `hom_*` /
`1up_*` / `skate_*` / `freeskate_*` place and Skate 2's: `<Boundary><Point>x, z</Point>...`). Update posts
cMsgOutOfBoundaryAmount (the teleport static's noise pass, research/SESSION_MARKER.md) within 13 m of an edge, 0.1 there to 0.5 at
5 m and outside; the network game's collision constraint sends a skater that is outside back to a breadcrumb, and breadcrumbs are
kept only 13 m inside. INFERRED for TU3: the same manager (the same files and message; its code not traced).

HOST port (`tools/deck_viewer/online_boundary.hpp`, unit test `online_boundary`): main.cpp reads the game's place's file when the
place changes (`ONLINE_BOUNDARY <place>: play area of N points, x .., z ..`), active while this game's skater plays (not while it
waits through another player's turn): the static (`round_oob_static`, logged `ROUND_OOB static on / off (peak)`), the respawn's
breadcrumb gate (`rf::respawn::Scene::location`, 82BFBB48, which was always true), and outside the area the out-of-bounds
surface's teleport (State69) to the last breadcrumb (`ONLINE_BOUNDARY tick N: outside ...`), which a round counts as that respawn
(round 2's rule). Guard: sent back twice within 3 s and still outside (a breadcrumb from before the area was known), it waits
until the skater is inside again. Test aid `SKATE3_ONLINE_TEST_OOB=<round tick>[:dx,dz | :bounds]`.
**Checked** (scratchpad duo_flips.ps1, Megapark ots_univ_10_ol, area x 203..496, z -795..-513): bnd1, put at x 493.5 (2.5 m
inside): the static at 0.5; bnd4, put 20 m outside the corner (204, -795): the next tick "outside ots_univ_10_ol ... back to the
last breadcrumb", the deck at the start (343.5, -729.1), the turn ended as a respawn. Online free skate is held to its location's
area too (freeskate_university_central.xml etc.), as in Skate 2; not run.

## Our skater in a Skate 2 game (2026-11-29, branch bug-testing)

User: "skate 2 clients cant see my skater", then "they see me im just the default skater". This port sent only its own 'S' '3'
look, which a Skate 2 game cannot read ("Other players' skaters" above). Now the Recipe is a Skate 2 version 1 catalog the Skate
2 game can build, with this port's own look inside it (`online/remote_look.hpp` `encode_skate2_look`,
`tools/deck_viewer/skate2_look_out.hpp` `build_skate2_look`, main.cpp after `online_play::Rig::make`).
- **What a Skate 2 game can draw.** It rebuilds a remote player from the catalog: the recipe, the skinning tables and the rig
  (Rust `session/online/remote_skater.rs`, `assets/character.rs`). It reads every part file the recipe names from its own mounts;
  one missing file and it shows its default skater (`fill_missing_parts`). With Skate 3's data linked (the Rust port's Skate 3
  data option) its mounts hold Skate 3's createacharacter.big and DLC under the paths Skate 3's recipes name
  (`data\content\createacharacter\model\cas_db\<component>\0x<arena>.rx2`, textures `...\texture\0x<id>.rx2`). RECOVERED from
  the Rust code.
- **What goes.** The created skater (its CAC record, Edit Skater's slot 0) or the default skater (`SavedRecipeFallbackMale.bin`).
  - The recipe of the parts this game draws (the record's, or rebuilt from the profile's parts when the record's recipe holds
    others: "Red jeans, a clipping shirt" below), its v7 parts as they are, with Skate 2's Customizations v2 in place of TU3's v6:
    - the gender;
    - the tints this game draws: the profile's `tint` lines, each bound to the recipe's part of its slot (its model and LOD 0
      materials, the ids a Skate 2 game matches a tint by); a profile without parts falls back to the record's colour list.
      See "Red jeans, a clipping shirt" below for why the record's list is not used;
    - none of Skate 3's stamps (the parts carry their decals);
    - six embedded entries (k, 8) as Skate 2 writes;
    - the 21 body weights in the order a Skate 2 game hands them out (below), taken from the profile's
      `scalar morphs.<target>` lines through `cas_morph_weight` (this game's own weights).
    - Colours are clamped to 0..8 and weights to -4..4 (the Rust reader's limits).
  - The skinning tables at LOD 0, over Skate 2's 148-bone presentation hierarchy in wire order (`online_play::Rig`: Skate 3's
    131 bones minus its 4 helpers plus Skate 2's 21 extra bones):
    - each part's bone remap by name: Skate 3's helpers stand in for their limbs (LeftShoulderHlp -> LeftArm,
      LeftUpLegHlp -> LeftUpLeg, as the Rust port's skate3.rs), and any other bone the hierarchy lacks goes to the hips;
    - the hierarchy's inverse binds filled as the game's FillInvBPBuffer: parts in RwHash32 order of their component names,
      each bone written where the hierarchy has its name;
    - packed = the model's total bone count (`assets::read_rx2_model_skin`, the RX2's 0x00EB0001 tRModelData section).
  - The rig: parents, an empty trajectory, no skeleton parts, the bind locals (RIG_TPOSE), the inverse binds (the palette's),
    the hips, the board, the 14 twist bones, and the bounds (the parts' box, y - 1).
  - At most 128 KiB, the Rust reader's limit.
- **This port's look rides along.** A Skate 2 game drops user-generated stamps before use (`shared()`), so the 'S' '3' look
  goes in as one: path `S3LOOK1:` + base64, user-generated flag set. `decode_look` takes it back out (format Skate 3), so this
  port's players still see the exact skater (pros, cloth, every tint). A catalog without it is a Skate 2 player's, as before.
- **A pro** (Skate 3's marquee.big files, which no Skate 2 game mounts) keeps this port's look alone: Skate 2 players see their
  default skater.
- **CHECKED** (scratchpad `syph/cmp_looks.py`): the default skater's bytes (test aid `SKATE3_ONLINE_LOOK_DUMP=<file>`) against
  the catalog a real Rust game sent for its own default skater (research/private/online-looks).
  - Ours: 32,207 bytes, 10 parts, 0 bones on the hips, 18 of 21 zones.
  - The same: hierarchy 148, parents, binds within 6e-7, hips 1, board 25, the twist bones, 106 inverse binds each (within
    0.012: other part meshes), rig inverse binds = the palette's, bounds close.
  - Different: the component order (TU3's alphabetical, Rust's by hash; the receiver keys by name), the recipe header's memory
    and clone counts (not read by the receiver), no skeleton parts (Rust sends 18; a remote does not use them).
  - `online_net` tests: the round trip with the embedded look, the clamps, the 21 weights, refused inputs, a cut catalog.
- **RUN against a real Skate 2 game** (the Rust port 0.3.6 built from its tag with the release key, scratch saves; scratchpad
  rust_peer.ps1, our hidden client hosting GIRL at San Vanelona with the default skater).
  - Skate 3's data linked: the Skate 2 game's trace says "character building (32207 bytes)", "character built in 112-172 ms",
    "shows" (three runs; never "parts this console lacks" or the default skater). Its window spectating our player (its test
    aid SKATE2_DIAGNOSTIC_ONLINE_HUB_SPECTATE; PrintWindow capture, scratchpad capture_window.ps1): "Watching: TestA" shows
    Skate 3's default skater (white tank top, dark jeans, grey shoes) whole and skinned on the board. Before, it showed Skate
    2's default.
  - Without Skate 3's data linked (rust5): "character failed: replay skinning part outside recipe" (its missing parts were
    swapped for Skate 2's), "shows as the default skater", the black hoodie on screen.
  - Two of this port's clients (look3): each reads the other's 32,207 bytes as this port's look ("stock skater").
  - NOT RUN: a created skater (none outside the user's own data).
- **INFERRED, not run:** an older build of this port reads the catalog as a Skate 2 player's and draws it from Skate 3's parts
  (`skate2_skater.hpp` falls back to this game's data, 2fda494b): close to the skater, without cloth.

### Red jeans, a clipping shirt (2026-11-29, user test of build 208203)

User, with a created skater in a black Adidas tee over dark jeans: in a Skate 2 game "pants are red shirt is clipping", and the
jeans looked baggier than in this game. Three causes, all in what this port sent (`build_skate2_look`):
- **The recipe held other parts than this game draws (the clipping).** This game draws the profile's parts: the record's after
  CASAssembler::Correct, which swaps in the arms a shirt's sleeves ask for, the legs the pants ask for and so on
  (`CasSession::profile_text`). Edit Skater's save writes the record as edited, and `build_cac_recipe` corrects the inner
  torso, hair and socks but not the arms. So a record's recipe can keep earlier arms: the default skater dressed in the user's
  tee kept the tank top's bare arms (af71f8ae8ef28d10) where this game draws the short-sleeve arms (c1bfb2aab883833c). A Skate
  2 game builds the recipe, so whole bare arms stood under the sleeves. Fix: when the recipe's components are not the drawn
  parts (per slot, the model), the recipe sent is rebuilt from the drawn parts with `build_cac_recipe`; a part the database
  lacks (DLC) keeps the record's. The record itself is unchanged. Log: "the recipe rebuilt from the drawn parts", and in the
  trace each slot that differed.
- **Red jeans: the record's colour binding.** A Skate 2 game tints any mesh whose model and material ids match a customization
  colour (Rust `character_material_admission.rs` `view`: the recipe model's id and the mesh's first LOD material's), with no
  further check. This game tints a hat, top, socks or pants only when the part IsColourizable (CASAssembler::CorrectColours,
  `create_skater.cpp` `colour_target`). But this port's `record_to_save` binds a zone's colour to whatever part its slot holds
  whenever the part or the colour changes (`kColourPart`), so a zone default such as the pants' `red_clothing` stays bound to
  plain jeans. The record's list went out as it was, and the Skate 2 game dyed the jeans. Fix: the tints sent are the profile's
  `tint` lines, exactly what this game draws (the skin on the head and arms, the hair, a colourizable top or pants), each bound
  to the recipe's component of its slot (every model, every LOD 0 instance's first material). The record keeps the stale
  binding (and so does the recipe's own customization block); Edit Skater's save is not changed here.
- **The body weights' order (the face).** A Skate 2 game's blend job orders a mesh's targets by the zone keyword their name
  starts with (`global_fat...` as `fat`; a target of no zone is left unshaped) and gives the k-th of them the k-th of the 21
  weights, not its zone's (Rust `rendering/character_morph.rs` `CharacterMorph::apply`: "Native sorted target buffers consume
  the contiguous multipliers in order"; this port's `skate2_skater.hpp` reads Skate 2 players the same way). Skate 2's zones
  (db.big): 0 `fat`, then the face's (`local_brows_rotation` 4 ... `local_eye_rotation` 20); Skate 3 has no `thin` zone in
  them. A Skate 3 clothing part carries `fat_<part>` and `thin_<part>` (the tee, the jeans, the arms: fat at k 0, thin left
  out), the head `fat` and 17 face targets. Weights sent by zone gave the clothes the right fat (zone 0 = k 0) but put the face
  values on the wrong face targets. Fix: each LOD 0 part's targets are read (`read_cas_part_geometry`), ordered as the Skate 2
  game orders them, and weight k is what this game gives the k-th target of each part (`cas_morph_weight`). Where parts want
  different values at one k, the value most parts want goes (ties: the smaller). Test aid `SKATE3_ONLINE_LOOK_TRACE=1` prints
  each part's targets (name = weight here @ zone), each weight and each tint.
- **Limit (the baggier jeans).** Skate 3's Body Shape thin has no Skate 2 zone, so a thin skater (the user's: thin 0.5) is drawn
  at the base shape in a Skate 2 game. Every part is alike, so it does not clip. The log counts these targets ("shaped targets
  Skate 2 leaves unshaped").
- **Test aid** `SKATE3_ONLINE_LOOK_DRESS=<file>`: the default skater's record re-dressed in memory and its recipe rebuilt as Edit
  Skater's Finish does. The file's lines are `wear <model> <material>`, `colour <slot> <cac_colour>` and `morph <zone> <value>`.
  It lets a check use clothing a player picked without that player's save.
- **CHECKED** (scratchpad look_probe.ps1, outfit online/dress/tee.txt: the user's tee b803b68ce3267a72 and jeans
  d92b14a037b78985 from retail, `red_clothing` on the pants zone, thin 0.5): the recipe was rebuilt (Arm af71f8ae -> c1bfb2aa),
  3 tints (arms, hair, head; none on the jeans), 18 weights, none disputed, 4 thin targets unshaped.
- **RUN against a real Skate 2 game** (rust6: rust_peer.ps1 -Dress tee.txt -Spectate 120, the Rust port 0.3.6 with Skate 3's
  data linked): "character building (31743 bytes)", "built in 174.4 ms", "shows". Watching TestA: the short-sleeve shirt over
  plain dark jeans (no red), the sleeves over short-sleeve arms, nothing through the shirt (notes folder
  `skate2-sees-tee-and-jeans-fixed.png`). The retail ids from the user's older profile draw a plaid button-up, so the user's
  current Adidas tee is another part; the user's own skater has not been run (it is the user's data).

## The heard skater's high-pass, the spectated skater (2026-11-28, branch bug-testing)

User: "the other play audio is still wrong ... it sounds like far away or summit". Two hidden clients in a Spot Battle, both
pushing (scratchpad duo_audio.ps1, `--online-trace` on B: the heard skater's and the own board's SkateBoard MixMap outputs).
`SKATE3_MIXMAP_EXPLAIN=40010800:12`: the second state's SkateBoard output 12 (its rolling / carve voices' MAIN_HIGH_PASS) is
lookup #22 (32764) x product of ctl(1, 0, 1) input 9, "not the local player": 1109 Hz for any other skater, against 77 Hz for
the local board while it rolls. TU3's mixer thins every non-local skater's board that way. TU3 SkaterManager::SetLocalIndex
makes the skater a spectating game shows the local one, so a watched turn is heard full. HOST: the heard skater's input 9 is 0
(the local player) in and out of a watched turn (`BoardRollingAudio::remote_write_inputs`); `SKATE3_REMOTE_RETAIL_FILTER=1`
gives the retail filter back. Checked: high-pass 77 Hz while the other skater rolls 2 to 3 m from the camera, grain volume
0.15 to 0.20 (the own board's range at those speeds). Also this round: while spectating, the listener's followed position is
the spectated skater (main.cpp audio block; `SKATE3_TEST_SPECTATE_LISTENER=off` compares; it changed the levels little), and
the spectated skater's flip whoosh plays on a second Class_Flips (not heard yet: the test player did no flip).

## The other player's whole sound (2026-11-24, branch ce-bugs)

User, after a six-player Spot Battle with Skate 2 Rust players: "the audio for other people is really weird like i can kinda
hear them land but no other sounds and landing sounds weird".

**What TU3 plays for another skater.** `CSTATEMGR_Player::EnterGamePlay` makes two `CSTATE_Player` states; the local skater
takes one, the other goes to another skater within 30 m of the camera, kept while in range (the Rust port's `PlayerManager`,
`player/mod.rs`, which follows the executable). For a skater who is not the local player the objects that run are SkateBoard
(rolling), Contacts (take-offs, landings, wheel hits, push plants), Rail (the grind loop and its contact voices), Wheels (the
spin in the air and in a manual), Clothing (the push leg foley, a bail's body slides and cloth falls) and OffBoard (each step's
cloth, the jump off the board). Tricks (the flip whoosh), HandGrabs, Treatments, the AEMS heel steps, the held board's rattle
and the land / ollie L4 sweeteners are the local skater's only (`ctx.local` checks in the Rust port's tricks.rs,
hand_grabs.rs, treatments.rs, offboard.rs, contacts.rs). So another skater's flips are silent in the real game too.

**What this port did.** Only SkateBoard and Contacts' `update_landing`, and the Contacts only while the LOCAL skater rode.
- The landing pair (the board on the ground) and rail landings went to the remote Contacts' own ten collision states, which
  nothing updated (`update_collisions` runs for the local one only): they never started, so a landing was the wheel clicks
  alone. `AudioSystem::PlayCollisionSound` is the game's one `CSTATEMGR_Collision`: the remote Contacts now attaches to the
  local one's states (`CollisionAudioOutput::share_collisions`).
- A frame without the heard skater's record (no frame on show yet, no pose) detached the state for that frame, cutting its
  voices and restarting them. HOST: the record is held up to 30 frames while that player is still listed and not out of range.
- The OffBoard and Clothing push foley read the local skater's mixer objects; they take the state's instance now.
- Rail, Wheels and Clothing run for the heard skater (second instances of `AemsGrindAudio` (not local: words 13 / 14 / 15 of
  its packet 0, INFERRED from the flip packet and the Rust port's rail.rs), `WheelsAudio` (`local` false: no HoldingBoard)
  and `AemsClothingAudio`), on the MixMap's second instances (obj(1, 3 / 2 / 6, 1)); `BoardRollingAudio` exposes the second
  Rail's outputs and the remote wheel occlusion. The grind type is TU3's eGrindType (0 50-50, 1 boardslide, 2 tipslide, 4
  backslash: the same numbering in Skate 2), its tag the grind edge's. PROVISIONAL: the record's first six skeleton contact
  points stand for Skate 3's six body regions.
- This port's own record now also carries what those objects read on the other games: the grind type and tag, the feet on
  the ground and planting (OffBoard 307 / 306, the foot plants) and their surfaces, the board in hand, the jump off the board,
  the torso's angular velocity, the four limbs' speeds, the bail regions' slides and surfaces; the board is not airborne
  under a skater on foot.

**Checked.** Two hidden clients through a local Rust 0.3.6 server in University's free skate (the rider pushing and
ollieing, both recording their sound): the listener played the rider's push foley (73 / 74), push plants, takeoffs, wheel
hits, the wheel spin in its airs, and at the rider's bail (its first ollie wiped out) its cloth falls and body slide; the
listener's peak -2.9 dBFS. The rider's own log has the same repeated wheel hits while pushing (its trucks leave the ground
for more than five ticks), so those are this port's physics, not the network. Another skater's wheel hits use the NPC wheel
type (the opposite of the local skater's: `GetNPCWheelType`), so they are a different cue set from the rider's own (1079 /
1073 against 1057 / 1051). NOT RUN: a grind and a walk by the rider (no rail on the script's line), against the real Rust
game, by ear.

## The Rust port's 0.3.6: EA Nation sign-in, extended rounds (2026-11-24, branch ce-bugs)

User: "can we make online work too atm its on the wrong version i think to sign in so, make the sign in thing actually be like
the connected to ea nation thing too instead of some random text on the screen ... the new version number for wispps is v0.3.6
and also hes changed some packet shi read the code changes plus extended rounds stuff". Source: `../skate 2 rust rewrite`, tags
v0.3.5..v0.3.6 (read with `git show v0.3.6:<path>`: that checkout's tree is on another branch).

**Wire (protocol 17).** Release 0.3.6 (build secret), `PROTOCOL_VERSION` 17, `GAME_VERSION` unchanged (`skate2-pc/0.1.0/net2`).
New: requests 33 `SET_CHALLENGE_OPTION` (value = option | setting << 8, lobby skate only, host only) and 34 `END_CHALLENGE`;
options 1 `INFINITE_ROUNDS` (0 / 1), 2 `ROUND_LOCK` (round 1..32, 0 off); leave 11 `KICKED_FOR_IDLE` (60 s without a frame or
Busy where no round waits; 5 s stays a challenge participant's); the facts notes' bit 13 `ended` (bits from 14 refused);
client message 25 `Carry {u32 session, bytes <= 512}`; server messages 28 `ChallengeOption {u8 option, u32 value}`, 29
`ChallengeEnded`, 30 `ChallengeJoining`, 31 `ChallengeCarry(bytes)`. The carry (online_challenge.rs CARRY_VERSION 1): u8 1,
varint round (>= 1), u8 played, u8 n + n x u64 user id (turn order), u8 n + n x (u64 user id, zigzag score, u8 bonus) best
first, u8 has_vote [zigzag score, u64 user id]; decoded against the new table: players gone are left out (a gone player's
turn is not counted as played), every table player missing is appended (a joiner goes last in the round, score 0).
`online/` `encode_carry` / `decode_carry`, ctest `online_net` (protocol_17). Checked: a hidden client signs in to a local
0.3.6 server built from the tag with the release key (both print build 99dad1e6).

**EA Nation sign-in (HOST).** As the Rust port's online hub: TU3's popup 0x26 (`ID_EANATION` / `ID_ONLINE_SIGNING_IN`
"Connecting to EA Nation...", B cancels: `ID_ONLINE_SIGNIN_CANCELLED`) while a sign-in the player sees runs, closed once
signed in (after a second on screen; the Rust port closes it at once); a failed sign-in says `ID_ONLINE_SIGNIN_FAILED_EA_SERVER`
(or the Rust port's own texts for a version mismatch and a refused nickname), a lost connection `ID_ONLINE_DISCONNECT_FROM_EA_SERVER`,
each with OK. No "Signed in as" line.
- When (2026-11-27, the user: "its right after startup cause its auto connecting me to ea dont do that just connecting to ea
  nation when i click anything to do with online"): an interactive game starts signed out (`Session::wait_for_player`) and
  signs in when the player picks something online, as TU3 signs in when an online feature is picked (82700940 ->
  `StateOnlineSignIn::DoSignIn`): the Options tab's Sign in to EA Nation row, or the Online Challenge Map row. That row
  waits (the user: "wait for the ea nation popup to either work or fail, if it works go in online challenge map if it fails
  give the popup"): signed out, the crossbar stays up under the EA Nation popup (`PauseFrontEnd::online_map_ready`, action
  `OnlineChallengeMapSignIn`), and once the sign-in is over the map opens if signed in (`open_challenge_map(true)`), else the
  failure popup stays over the crossbar. A map opened signed out any other way (the test aid `online_map`) signs in and
  refills once signed in (`ChallengeMapScreen::relist`). A failed sign-in says `ID_ONLINE_SIGN_IN_FAILED_XBOX2` "Failed to
  sign in to EA Nation, please try again later." (before: `ID_ONLINE_SIGNIN_FAILED_EA_SERVER`); an unreachable server fails
  after the client's 8 s connect timeout, B cancels sooner.
  Until then it sent nothing. Before, it signed in as soon as it was in play, and the sign-in popup opened the pause menu at
  every start (the "spawned in a pause screen" of BUGFIX_NOV20.md section 6). A failed sign-in or a lost connection is
  offline until the player picks something online again (TU3's `ID_ONLINE_DISCONNECT_NO_NETWORK_CABLE`: "sign back into EA
  Nation in the pause menu"); scripted runs still retry. A game told to go straight into an online game (`--online-challenge`,
  `--online-join`, config.ini `online_challenge`) signs in at once. HOST: the profile's Game Settings > Online Settings >
  Auto Sign-In to EA Nation is stored only.
- Still called "Skater" (HOST, 2026-12-21, the user: "add a thing that says when u go to first play online that if there name is
  skater it prompts them to change it"): every sign-in the player sees goes through `Session::sign_in`, the ones at launch
  (`--online-challenge`, `--online-join`, `online_challenge`) too. A player who would be "Skater" online (no name, one the server
  does not take, or Skater in any case: `net::own_nickname`) is asked first: `name_wanted`, `PauseMenuHost::open_online_name`,
  the menu search's text entry over the pause menu, "Pick a name other than Skater (type or D-pad)". The pad spells as the
  lobby code's does: up / down change the last character, right adds one, left takes it away. A keeps the entry up for a name
  that is not the player's own, else saves it as Edit Skaters' Change Name does (`rename_online`, config.ini `online_name`)
  and signs in. B: offline with the sign-in's own cancelled popup; the next online row asks again. A run with no popups
  (hidden, no popup movie) signs in as Skater as before.
- Sign out (2026-11-27, the user: "make the sign out of ea nation actually do summit"): the Options tab's `SignIn` row reads
  `ID_GAMESETTINGS_SIGNOUT` "Sign out of EA Nation" while signed in (`CrossbarFacts::online_signed_in`,
  `CrossbarMenuModel::option_name`; redrawn in place when the state changes, `CrossbarScreen::refresh_row_labels`) and is
  enabled in the online modes too. Picked: TU3's popup `ID_ONLINESETTINGS_SIGNOUT_CONFIRM_TITLE` "SIGN OUT" /
  `ID_ONLINESETTINGS_SIGNOUT_CONFIRM_MESSAGE` (in a session `ID_ONLINE_GAME_SIGNOUT_MESSAGE`, and the pause stack closes first
  so the menu left up is the offline one), No / Yes opening on No; Yes = `Session::sign_out` (out of the session, the
  connection closed, offline until asked) and `ID_ONLINE_DISCONNECT_BY_USER` "You have signed out of EA Nation." with OK.
  INFERRED: when TU3's row shows which label (the strings are the game's own; found by decoding english-global.bin against
  the ID names in the TU3 image).
- Session `wait_for_player` / `sign_in` / `cancel_sign_in` / `sign_out` / `signing_in` / `take_sign_in_notice`, main.cpp's
  online block. Test hook: `SKATE3_TEST_SIGNIN_POPUP=1` makes a hidden run wait for the player and show the popups.

**Extended rounds** (the Rust port's online_challenge.rs, runtime.rs, script_fixes.rs, system.rs; its evidence notes
spot-battle-infinite-rounds / spot-battle-joining / one-up-round-lock):
- Infinite Rounds (a Spot Battle shared over Skate 2's script): the battle's `NumRounds` reads infinity
  (`online_challenge::EndlessRounds` over `self`, the Rust port's `field_override`), so no round is the last.
- End Challenge: the host asks (request 34), the server tells every member (`ChallengeEnded`), each console playing carries
  it in its facts' notes until a tick counts it, and every console takes it at the tick of the first facts naming it
  (`Host::next_tick`, after the leaves, before the presentation events and the flush, as OC:2019-2025): Lua
  `pc_end_spot_battle_now` = the Rust END_SOURCE verbatim (`pc_end_spot_battle`: the turn in play ends as a leave ends it)
  and then `rawset(self, "NumRounds", 0)` (this runtime's `self` table caches a field once read, so the 0 is written into it),
  and the script's own last-round end runs (challenge complete, highlight reel, leaderboard). Before the first turn the
  end waits, tick by tick.
- Join in play: `ChallengeJoining` to the participants; at the next `countdown` stateenter that would start a turn the
  battle holds instead, its state (Lua `pc_spot_battle_capture` = runtime.rs capture_spot_battle) goes to the server as
  `Carry` under the round's session, and the server loads the battle again for everyone with `ChallengeCarry` ahead of
  `GameReset(LoadChallenge)`. Every console then runs `setup` without its flythrough and ends `reset` with the carried state
  (JOIN_SOURCE verbatim: `pc_spot_battle_setup` / `pc_spot_battle_restore`). Wrappers `h_join_<countdown / setup / reset>`
  (missions/skate2_challenge.cpp `kSpotBattleJoinSource`; the Skate 3 rules' countdown wrapper runs inside), natives
  `Online.SpotBattleHold / SpotBattleCarry / HasCarry / TakeCarry` (`Host::begin`).
- Round Lock (a 1-Up on Skate 3's own graph): `h_lock_3A771A0DE883277C` over `setup_round`'s stateenter (the Rust port's
  `h_fix_C00A2C1293F4FB42`, verbatim but for the key) sets `CurrentStartIndex` (and `CurrentWaitIndex` where the 1-Up has
  that wait) to the locked round, native `Online.RoundLock`; `sm::one_up_online_graph` (until 2026-12-07 `one_up_round_lock_graph`). Reset when the challenge changes.
- The host's rows (crossbar, Multiplayer tab): **Challenge Options** in the lobby (a popup: Infinite Rounds Off / On for a
  Spot Battle, Round Lock Off / Round 1..N for a 1-Up, N its round starts) and **End Challenge**, the first row while an
  Infinite Rounds battle plays (No / Yes, opening on No). HOST: Quit Session's icon, as Leave Challenge.
- A battle loaded again for a joiner comes with no lobby in between, so the replaced round's events (its Ended) were still
  queued when the new round's host was made, and ended it ("cannot start ...: not loaded"): `take_round_load` drops them
  (main.cpp ends the old host itself before it makes the new one).
- Checked: the lab runs a two-player online Spot Battle with the new wrappers state for state as main's build (29 of 29
  state changes, nothing joining or ending). Two hidden padless clients through a local Rust 0.3.6 server (scratchpad
  two_clients.ps1; test aids `SKATE3_ONLINE_TEST_OPTION=1:1`, `SKATE3_ONLINE_TEST_END=<seconds>`): A hosts
  `ots_univ_01_ol` alone with Infinite Rounds (server: "host turned infinite rounds on"), ends it (tick 2726, state
  challenge_running, results); B joins the next battle in play: A holds at its countdown and sends 24 bytes, the server
  loads "the battle before it with 1 more, 2 in all", both go on "from round 1, 0 of 2 turns played"; four host ends
  after it, each taken on both games at the same tick and state; B's 74 state changes are A's last 74, tick for tick.
  Not checked: the Rust game as a peer (its Skate 2 script is the same one; the carry and the end are its own sources), a
  carry with scores (the test pads score nothing), Round Lock in a 1-Up, the host's rows by hand.
- **Every Spot Battle since 2026-12-04** (user: "custom maps need the infinite rounds thing too", then "add infinite rounds to
  skate 3 maps too and in party play"): the Spot Battles that run TU3's OWN graph (a custom map's box, Skate 1's San Van, a
  Skate 3 spot without the Skate 2 script) get the same three: Challenge Options > Infinite Rounds (`challenge_option_kind`:
  every OWN_THE_SPOT game), End Challenge, the join in play. `sm::spot_battle_online_graph` grafts the same JOIN / END sources
  onto TU3's `spot_battle` graph: it has Skate 2's handler keys for countdown / setup / reset stateenter and the same vars
  (its handlers' constants: LockOut, NumPlayers, CurrentRound, CurrentPlayerIndex, RoundNumberChanged, PlayerOrderMap,
  PlayerRankMap, PlayerData[..].Score / Rank / IsBonusObjectiveComplete / IsDisconnected, HighestVote, ActivePlayerID,
  MainTimerID, CountdownTimerID). One difference: TU3's countdown keeps the round count in `vars.NumRounds`, a copy of
  `self.NumRounds` taken at the start (logic bytecode 5595a9d0: `LastRound = vars.CurrentRound == vars.NumRounds`, "All rounds
  completed" when `vars.NumRounds < vars.CurrentRound`), so its end (`kTu3SpotBattleEndSource`, after the shared source) sets
  the copy to 0 too; with `self` alone a battle went on (seen in Party Play). Endless, the copy reads infinity like `self`.
  The Skate 2 script's games are unchanged (same sources, no TU3 end), so play with the Rust port's players is as before.
- RUN (two hidden clients, local skate2-server, notes `ce-online-map	wo_clients_ir.ps1`): ExamplePlaza's Spot Battle
  (`cm_exampleplaza_ownthespot_ledge`, clients started on the .blend so it is exported) and `ots_univ_01_ol` with
  `--online-skate2 none`: server "host turned infinite rounds on"; B waits, A "holds at round 2 for a player joining it (24
  bytes)", both "go on from round 2, 1 of 2 turns played" (same seed); the host's end taken on both at one tick in
  challenge_running, then countdown -> challenge_finished and the leaderboard at the same ticks; 53 / 47 state changes after
  the join equal tick for tick. A first run ended before B joined: an ended battle does not hold for a joiner (as there).

## Spawn points and Skate 2 intros (2026-11-27, branch online-fixes)

User: "the spawn locations for skate 2 starts are incorrect too ... i was in a online match spot battle and just spawning in the
wrong spot", "skate 2 missing custcenes" (the intro flythrough). Read in the Rust port v0.3.6 (`git show v0.3.6:...`).

- **The posID's spawn point.** The Rust port places a teleported player at `LocationManager::online_spawn_location(hash(location),
  posID)` (selected_session_career.rs Output::TeleportPlayer, selected_location_manager.rs: the location's sub-location of that
  index; out of range the first's (or the location's) translation - 5 m z per index; online, a player past the sixth without a
  point of its own takes the sixth's). The port put players at the locator + 1.2 m along its x axis a posID (HOST). Now
  `online_challenge.hpp online_spawn` (`sa::spawn_location` + the sixth rule) for both teleport paths.
- **The sync point's teleport.** `Online.OnlineChallengeRoundSyncPoint(round, location)`: at the release every console moves its
  own skater to the location's spawn point for its index, off the board (Rust online_sync_point_complete -> online_sync_teleport,
  StateOnlineGame 0x8276b9cc's cMsgTeleport). The port ignored the location and moved nobody: a round after a sync point
  started wherever the skater was. Now the native passes the location (`locator_of`) and `resume_sync` teleports the local skater
  (`teleport(spot, false)`) before onlinesynccomplete. Seen in the custom map's TU3 Spot Battle: "sync point 1: local skater to
  ots_dwtn_02_startlocator_01 spawn 0".
- **A San Vanelona arrival.** The Rust port's `online_spawn`: the challenge's Location among the global locators, its spawn point
  for the player; else the BAM_Sim.loc transform. The port used the BAM_Sim.loc place + 1.2 m a slot. Now
  `skate2_online_places.hpp Catalog::spawn` (globallocators.big kept by name). f_1a_02_ots_wf01_artstructure_ol: before
  (713.24, -56.11, 1257.04), now (706.33, -51.70, 1248.55) = its challengelocatornew (11 m away and 4.4 m higher).
- **San Vanelona intros on show.** A `skate2_own` round already counted Skate 2's own scenes (2026-11-23), but `nis_show` read
  the take from Skate 3's scene.big: "scene 2760975666 not in ice_000.bin, not shown". It now reads Skate 2's data/big
  (miscboot.big + scene.big, BIG4) for those rounds: "ownspot_f_1a_02_artstructure_intro (7.0 s take, 9 overlay intervals)",
  the art structure flythrough on screen. Test aid `SKATE3_ONLINE_SCENE_SHOT=<png>`: a screenshot halfway through the first scene.
- The local server for these runs: `skate2-server` built from the v0.3.6
  tag with the release key (never printed). Not checked: a sync point with real players / the Rust game as a peer after the
  change, Skate 3 places' arrivals (still the locator + 1.2 m a slot).

## Custom maps online (2026-11-27)

A custom map's Party Play boxes (S.K.A.T.E., Spot Battle, 1-Up, Hall of Meat) are online games between Community Edition
players with the same map: research/CUSTOM_MAPS.md "Party Play and online" (keys, Custom Maps tab, travel, `load_custom`).

- Found while recording the demo: a custom game's HUD showed the retail template's title ("Wrong Hole"); the template's
  `title_id` is now `"#" + s3_title` (party_play_host.hpp `custom_template`), so the HUD and the leaderboard read "Ledge Lord".
- Test aids (deck viewer, hidden runs): `SKATE3_CAPTURE_VIDEO=<file.mp4>` writes the run as video (the offline renderer at a
  fixed 1/30 s step, software H.264; each later scene a "-2", "-3" file), `SKATE3_CAPTURE_REALTIME=1` paces it to the clock (for
  online runs, where the other game and the server run in real time). `--menu-input` action `online_map` opens the pause
  menu's online Challenge Map (`PauseFrontEnd::open_challenge_map(true)`, as the Multiplayer tab's row) whatever tab the pause menu starts on.

## The challenge leaderboard: names, "you", a kick mid-round (2026-11-27, branch online-fixes)

The user: "sometimes id end up getting other players points listed in the thing as mine and vise versa", "when i was in a lobby
and go kicked it showed another person as kicked", then "The kick bug was in a challenge when in a challenge the username just
gets like darkened". Three causes, all on the challenge leaderboard (hud2/leaderboardhud), all reproduced in hidden runs through
the local 0.3.6 server (University `ots_univ_01_ol`, a Spot Battle on SKATE 2's graph, two and three clients):
- **Names stuck to their lines.** The movie's RefreshAll (offsets 0x8F0D..0x9030) draws data row i (sent in rank order) on clip
  `player_<position>` with the name `mNameArray[i]`, which only SetupScreen reads. The port ran SetupScreen only when the player
  count or layout changed, so once the ranks moved every row's score went under the name of whoever had held that rank. A kick
  mid-round: the kicked TestB went to rank 3 with score -1 ("--", dimmed), and the board showed TestC's name dimmed with "--"
  and TestB's name with TestC's 0, on the host's and on the third player's screen. A player overtaking another swaps their
  points the same way. Fix: `HudLeaderboardScreen::set` runs SetupScreen again when the names by rank change. After: TestB last
  and dimmed under its own name, TestC second.
- **"You" followed the turn.** SKATE 2's graphs highlight the turn's player (Skate 2's board has no turn arrow); Skate 3's online
  board draws the highlight as this player's own row. Both games showed whoever was skating as "you" (logged: the highlight
  moved A, B, A, B on both). Fix (main.cpp, the online board): on a SKATE 2 graph the highlight is this game's player; the
  turn keeps its arrow. Also `HUD2.LeaderboardHUDInit` (challenge_natives.cpp) highlights `network_local_player()`
  (Simulation::GetLocalPlayerID, as its comment said) instead of `local_player()`, which follows `Online.SwitchCamera`.
- **The results row.** `Online.OnlineChallengeComplete`'s table form (Skate 3's own graphs) now reports the row of this game's
  own player (`local_`), not of `Online.GetLocalPlayerID` (the camera's player, as the Rust port). Not seen wrong in a run
  (every completion logged `GetLocalPlayerID` = this game's player); the log line now says both.
- The kick itself was right everywhere: the Player List kicks the chosen row, and the host, the kicked player and a third
  player all name the right one (lobby and mid-round). Diagnostic: `ONLINE_CHALLENGE leaderboard rows [...]` (name, rank,
  score, not counted, you, turn) whenever the board's rows change. Test scripts: scratchpad `kick3.ps1` (3 clients, host kicks
  through the Player List) and `duo.ps1`.

## Skate 2 and Skate 1 items online (2026-12-01, branch cosmetics-filter)

User: "make sure all these work with the swap skater thing, and online, including with skate 2 items visible to skate 2 client".
Edit Skater offers the player's own Skate 2 and Skate 1 items (research/CREATE_A_SKATER.md "Items from Skate 2 and Skate 1"); a merged
model's id carries its game's marker in the top 16 bits (0x5332 Skate 2, 0x5331 Skate 1), its LOD, arena, material and texture ids are
the other game's own. What each kind of receiver gets (RECOVERED from the code; the Rust side from `recipe.rs` `asset_requests`,
`edit_skater_character.rs` `fill_missing_parts`, `remote_skater.rs` `decode`):
- **A Skate 2 game** finds a recipe component's files by the schema, the component name and the LOD's arena id
  (`data\content\createacharacter\model\cas_db\<component>\0x<arena>.rx2`) and its textures by id, never by the model id (that one
  only binds the customization colours inside the recipe, the marked id consistently). Skate 2's createacharacter.big has the same
  cas_db layout, so a Skate 2 item names files the Skate 2 game has in its own archive: it goes as it is and the Skate 2 player sees
  the real Skate 2 part (as with the rest of this skater, the Skate 2 game needs Skate 3's data linked for this port's Skate 3 parts).
  A Skate 1 item names `model/big_cac/...` files no Skate 2 game has; one missing file and the whole remote skater is its default
  ("parts this console lacks"). Before this change the look was not even built ("no part file cas_db/OuterTorso/..."), so Skate 2
  players saw their default skater. Now each Skate 1 item goes as its slot's default part (Skate 3's, GetDefaultPartID), the skater
  corrected again (the arms the default top asks for ...): `CasSession::record_text_without(record, 2)` gives the text,
  `build_skate2_look` rebuilds the recipe from it (log "its Skate 1 items as their slots' default parts").
- **Another player of this port** builds the created skater from its own part data (S3LOOK1 text). One without that game set up
  left the part out (a bare torso where a Skate 1 tee was). Now the sender adds `without <mask> <slot> <model> <material>` lines
  (DESIGN, this port's own; mask bits 1 Skate 2, 2 Skate 1): the select lines of `CasSession::profile_text_without(mask)` for every
  non-empty set of the games it wears. The receiver finds which of those games' models its database lacks and draws the sender's
  lines for that set (`remote_look.hpp profile_text_for`, main.cpp `online_drawable_text`; log "its items of Skate 1 are not set up
  here: drawn as its player's game draws it without them"). An older build of this port refuses a text with `without` lines (its
  check knows no such line) and shows the stock skater; a skater without foreign items sends none, as before.
- **Swap Skater** (research/SKATER_SETUPS.md): a setup stores the CAC record with the marked ids (skater_setups_tests); its preview
  (`record_text`) and the swap (`swap_in`) now give an item of a game that is not set up its slot's default part, as the saved
  skater's load did already (log "CAS_RECORD ... is an item of another game that is not set up"). After a swap the next scene sends
  the new look (as after Edit Skater).
- Tests: `online_net` (the without lines checked, refused when malformed, `profile_text_for` for every mask and for an older
  sender), `skater_setups_tests` (a setup keeps the marked ids), `custom_cosmetics` (the cache stamp of a foreign item).
- **RUN** (hidden muted clients, a local server of the Rust port 0.3.6 built from its tag with the release key, scratchpad
  `online_foreign.ps1`; A wears a Skate 2 cap 5332ffffa858b94a and a Skate 1 tee 5331455ff0d839a5, saved with Finish):
  - A: the look goes with 31 without lines; the Skate 2 look 36,087 bytes, "its Skate 1 items as their slots' default parts", the
    recipe's OuterTorso the default tank top (a3a732c5dd7e7e2c) in place of the Skate 1 tee, the cap kept with its red tint.
  - B, this port without Skate 1 (SKATE1_DATA unset): "its items of Skate 1 are not set up here: drawn as its player's game draws it
    without them", A's puppet built (7,195 vertices). A was off B's camera: the log only.
  - The real Skate 2 game (Skate 3's data linked, spectating A through its hub): "character building (36087 bytes)", "built in 132.3 ms",
    "shows"; its window (PrintWindow capture) shows A in the red Skate 2 cap, the tank top and dark jeans, beside B's stock skater
    (session notes `skate2-game-sees-skate2-cap.png`).
  - Swap Skater (scratchpad `survey_swap.py`): Save Current Skater wrote the setup; its preview shows the cap and the tee; swapped in;
    without Skate 1 the preview and the swap log the default part and the preview shows the cap over the default tank top, its arms
    matching (session notes `swap-skater-foreign-setup-with-and-without-skate1.png`).
  - NOT RUN: an older build of this port as a receiver (by the code: the stock skater), a receiver without Skate 2 (same code path,
    mask 1), Party Play's turn swaps with a foreign item.
- **The body base** (2026-12-01 night; research/CREATE_A_SKATER.md "the body base"): the body is the head's game, so it travels as the
  Rostral select line (and the arms / legs / eyes / bare torso Correct derived from it). `profile_text_without` gives a receiver without
  that game the NEAREST Skate 3 head (`body_head`: tone, beard and its colour, brows, hairline) rather than the slot's default, its arms,
  legs and eyes then Correct's of Skate 3; a Skate 2 game is sent a Skate 2 body as itself (Skate 2's own head_mesh / arms) and a Skate 1
  body as that Skate 3 head. RUN (`online_foreign.ps1 -Tag ob3 -Profile bodysave`, A saved with Skate 1's body through Body Mods > Body
  Shape > Body + Finish): A "wears items of Skate 1; it goes with how it is drawn without them (9 lines)", its Skate 2 look 33,631 bytes
  ("recipe's Rostral 533133043b707c2c, drawn 9461df2eb3d482dc": the Skate 3 head_mesh, the skin tint 0.8,0.68,0.64 on it); B without
  Skate 1 "drawn as its player's game draws it without them", puppet built; the real Skate 2 game "character building (33631 bytes)",
  "built in 130.4 ms", "shows" (its spectate view: A in the tank top and jeans).

## Online Challenge Map: retail's look, New San Van and San Van parts (2026-12-04, branch party-play-ui)

User: "its time the our games online challenge map looked a little more like retail plus some tabs including skate 2 /1
challenges moved to there respective san van and new san van parts". Retail seen in the user's RPCS3 video of every menu
(`M:\videos\Videos\2026-12-04 15-01-58.mp4`); TU3's list read from db.big (both kept in the CE main session's notes folder,
`ce-online-map\`: online_list.txt = every challenge with AvailableOnline by type with its English title, spot_fields.txt,
ml_online.txt = the `online` map listing).

- **Retail (TU3) tabs**: Team (map_listing order 0) | Career (online_coop, 1) | Freeskate (2) | Versus (online_competitive, 3).
  Versus: header Versus: Ranked (Quick Match, Custom Match), header Versus: Unranked (Quick Match, then Spot Battle 5, Hall Of
  Meat Battle 6, Street Contests 7, Tranny Contests 8, Deathrace 9, Domination 10, S.K.A.T.E. 11, 1-Up 12, each "(count)").
  A type's listing: the title, header Versus Options > Quick Match, then the challenges under their map_category headings
  (Spot Battles / Session Spots, Hall of Meat, Races, Street Contests, Tranny Contests, Domination, S.K.A.T.E., 1-Up; a DLC park's
  own heading, e.g. "Danny Way's Hawaiian Dream"), each sorted by title. Session Spots = the Spot Battles with CumulativeScoring
  (all 17 base-game ones match the video). The type filters (map_filter spotbattle / 1up_online ...) test only
  GlobalData.ChallengeType; which challenges are online is the challenge's AvailableOnline.
- **TU3's online challenges** (db.big + the user's 9 DLC packs): Spot Battle 43 (32 base: 15 Spot Battles + 17 Session Spots;
  11 DLC), Hall of Meat battle 17 (16 + Danny Way), S.K.A.T.E. 11 (9 + 2), 1-Up 16 (11 + 5), Deathrace 11, Domination 18, Street
  12, Tranny 13. The RPCS3 copy's DLC set differs a little from the user's packs (it has no Mega Compound 1-Up; extra Session
  Spots such as Snow Sesh / 10.12.02).
- **This build** (HOST): the tabs this port's servers can play, Freeskate | Versus, then this port's own Sessions and Custom Maps.
  Versus is retail's Unranked block: Quick Match, Spot Battle, Hall Of Meat Battle, Deathrace (TU3's races on retail's race_shared
  since 2026-12-21, research/ONLINE_HOM_DEATHRACE.md), S.K.A.T.E., 1-Up. A type: Versus Options > Quick Match, TU3's headings (Spot Battles, Session Spots, Hall of
  Meat, Races, S.K.A.T.E., 1-Up; retail's sort, a title starting with a digit last), then **New San Van** (Skate 2's own
  challenges of that type, from the old Skate 2 tab) and, for Spot Battle, **San Van** (Skate 1's Spot Battles). Freeskate
  Locations ends with **New San Van (17)** (San Vanelona's free skates). The Skate 2 tab is gone. A spot shared with the Skate 2
  port (its game replaced by the Skate 2-script one) keeps its TU3 heading (`ChallengeInfo::session_spot` carried over).
- **Left out, as before** (the servers have no teams, co-op, ranked play or those game types): Team and Career tabs, Versus:
  Ranked, Street / Tranny Contests, Domination; and every DLC world's challenges (online travels only to the three
  districts, San Vanelona, Skate 1's San Van and custom maps). Since 2026-12-21 the Hall of Meat list
  keeps TU3's battles (Bone Tower Bash ...) first and puts the spots shared with Skate 2 (type 31, Balcony Bailing ...) under a
  heading of their own (research/ONLINE_HOM_DEATHRACE.md); from 2026-11-15 the shared spots had replaced the battles.
- **Skate 1 online** (`ChallengeInfo::skate1`): Skate 1's Spot Battles that Party Play runs (26 with the user's Skate_1.iso), titles
  in Title Case ("Are You Nuts?"), map Skate 1's world stem in lower case, key `challenge_wire_key("skate1_<id>")` (this port's
  own: only Community Edition players with Skate 1). Travel: the world `SanVanelonaSkate1` (main.cpp's online travel); arrival: the
  battle's waiting locator (its Location), the slot by `spawn_location`; round host: `Host::load_skate1` = Party Play's set-up
  (the retail Spot Battle ots_dwtn_10_ol, `skate1::SpotData` over its data, `skate1::spatial`), no flythrough wait.
- RUN (hidden, a local skate2-server, notes `ce-online-map\online_map_run.ps1`; screenshots `ce-online-map\shots\`): the tabs,
  New San Van free skates, Spot Battle (91 = 32 + 33 New San Van + 26 San Van) with every heading, Hall Of Meat Battle (37), S.K.A.T.E.
  (19), 1-Up (10). `SKATE3_TEST_TELEPORT=600:online:skate1_mp_fp_u1_ownspot_18@0`: travel to SanVanelonaSkate1, a new game as
  host, arrival at fp_u1_ownspot18_ObserverLocator1, "runs on the retail Spot Battle: 3 rounds, 14 seconds a turn", initial ->
  wait_for_players -> nis_flythrough -> countdown -> challenge_running -> end_turn -> countdown. Not tried: two players in a
  San Van game, a real pad.
- 2026-12-12 (user: "are you nuts challenge - player 1 falls through the ground when its transitioning to there round", online):
  RUN two hidden games on a local 0.3.7 server built with the release key (scratchpad tools nuts_duo.ps1, build_server.ps1; the
  server in %TEMP%\s2srv037build, outside every repo): the Spot Battle graph's sync point (OnlineChallengeRoundSyncPoint) names
  TurnBasedAttemptSpawnPoint, fp_u1_ownspot08_challengelocator, which has ONE spawn point in Skate 1's data. Slot 0 went to it;
  slot 1 took GetSpawnLocation's fallback, 5 m along -Z: (1272.51, -6.80, 567.56), off the spot's ledge (the ground ray missed,
  the locator's y kept) and fell (STATE 100 -> 200) until the turn's teleport; at every turn's sync. The game in slot 1 had the
  first turn ("Player 1"). Now `Host::resume_sync` sends a Skate 1 battle's sync to its waiting locator (eight spawn points)
  when the sync names the attempt locator (`skate1_waiting_`); the turn's AI.RepositionAI then moves the turn player as before.
- Test gotcha: the online block of the frame loop runs inside the skinning block (`lab.skater()` with a character), so a hidden
  run without a skater ("ONLINE 0 puppet slots ... no skinned character") never acts on a picked row or `--online-challenge`:
  pass `--physical-skater --character <a .s3skater>` (e.g. skate 3 cpp's private\cas\marquee\ai_skater_03.s3skater).

## Other players' motion: one clock, the tick's camera (2026-12-05, branch online-sync)

User: "the player character still looks unsmooth". Earlier rounds ported the Rust port's playout (2026-11-24) and sent the tick's
pose (2026-11-27); every check ran hidden at 30 frames a second, where the faults below do not show.

**Measured** (two hidden clients on a local server; the watcher uncapped with `SKATE3_HIDDEN_UNCAPPED=1 --max-frame-rate 144 / 300`;
`SKATE3_ONLINE_FRAME_LOG=1`, whose new lines are `ONLINE_SENT` = every tick the rider sends with its root, hips, board and camera in
the world, and `ONLINE_DRAW` = every frame the watcher draws: frame clock, wall clock, ticks + alpha, the moment shown, the root /
hips / board and the camera on show).

1. **Two clocks (the main fault).** The playout's local time was `steady_clock::now()` read inside `Session::update()`, after the
   frame's own ticks, sound and pose; this game's skater and camera are drawn on the frame clock (`frame_seconds`, read at the top of
   the frame, fed to the accumulator). A frame that ran a tick reached `update()` a few milliseconds later than one that ran none,
   so above the tick rate, where only some frames run a tick, the other players' moment ran ahead and fell back against this game's
   every few frames. The wall clock's steps at 144 fps alternated about 0.26 / 0.57 ticks against 0.42. The Rust port has one clock
   (it steps its remotes once a local tick). Fix: `Session::frame_time(frame_seconds)` (main.cpp, beside the accumulator) sums the
   frame clock, and `playout_ticks()` gives it to `Playout::arrived / next`. `SKATE3_ONLINE_WALL_CLOCK=1` is the old clock (A/B).
   How far a frame's step of the moment shown is from the frame's own length, while the rider moves:
   | watcher | old clock | frame clock |
   |---|---|---|
   | 144 fps | RMS 1.85 ms = 26.7% of a frame, 95th 2.8 ms, worst 13.9 ms | RMS 0.019 ms = 0.3%, worst 0.07 ms |
   | 300 fps | RMS 1.06 ms = 31.9% of a frame, worst 6.6 ms | RMS 0.010 ms = 0.3%, worst 0.12 ms |
2. **The camera in the frames was the drawn one.** `online_own_camera` was the camera as drawn (alpha between two ticks) and went
   out labelled as the tick's, the fault the pose had before 2026-11-27. A game watching this player (a round's turn, Spectate) saw
   the skater slide against its camera by up to a tick of travel (13 cm at 8 m/s), at the beat of the sender's frame rate against
   its tick rate. Fix: the frames carry `camera_current` (the tick's), as the replay records it. `SKATE3_ONLINE_DRAWN_CAMERA=1`: as
   before (A/B).
3. **The watched player's camera came a frame late.** The camera chain set the spectate camera computed in the frame before, while
   the puppet was posed for this frame. Fix: when the spectate camera is the one on show, the frame that poses the skater also sets
   that moment's camera (main.cpp, where `online_spectate_camera` is made). `SKATE3_ONLINE_LATE_CAMERA=1`: as before (A/B).
   Watching a rider (test aid `SKATE3_ONLINE_TEST_SPECTATE=1`: spectate the first player that can be watched), 144 fps, rider at
   60 fps, 6 m/s: the camera-to-skater distance changed by RMS 19.3 mm a frame (95th 34.8, worst 80.6) and flipped direction in
   69.7% of frames; with the three fixes RMS 3.95 mm (95th 9.2, worst 20.0), 1.1% of frames, which is the rider's own game (9.4 mm a
   tick = 4.0 mm a watcher frame).

**Not faults of the link** (measured, left alone): the root as drawn is within 0.4 mm RMS of the rider's own root at that moment
(the wire's millimetre grid). The hips and board as drawn are 6.5 / 3.6 mm RMS off the rider's own, because the rider's own body
moves unevenly tick to tick (its physical skater: 3 to 5 mm a tick on a smooth root and board), which the 20 Hz pose samples leave
out; the puppet is the smoother of the two.

Test: `online_play_pose` (`playout_tests`: a rider at 61.5 ticks a second in runs of three, watched at 144 fps with frame times
35% uneven: every frame's step is the frame's length at the sender's pace within 3%, none stopped or back).

## Other players' sound: the rest of Contacts, Class_rolling, Class_Seams (2026-12-05, branch online-sync)

User: "fix online audio client to client" (before: 2026-11-17, 11-24, 11-28, 11-30 above; BUGFIX_NOV30.md 6 listed what was left).

**Measured.** A rider and a watcher on a local server, both writing their sound to a WAV (`--audio-out wav:`), both from a COPY of
the user's sound save (SFX 10%). The watcher spectates the rider (`SKATE3_ONLINE_TEST_SPECTATE=1`), so the rider is the local player
for the sound (SetLocalIndex) and the watcher's capture should be the rider's own. The two WAVs are lined up (file times, then their
envelopes) and compared a second at a time; the logs' `CONTACTS_ENGINE` / `COLLISION_AUDIO` / `AEMS_*` lines count what played.

**Before** (CE main 7b3e6254): the watcher played none of the rider's foot scrapes (71 on the rider), foot catches (17), board
knocks or bail impacts, no Class_rolling and no Class_Seams. Where the rider's own sound was over -72 dBFS the watcher was 5.2 dB
quieter (median), from -21.8 to +6.0 dB a second (sd 5.9), 7 of 28 seconds within 3 dB. On the surfaces Class_rolling plays
(rolling ids 7, 8, 10..13) the other skater's board made no sound at all (the grain player has no voice there: volume 0).

**Cause.** This game's own skater runs ten Contacts routines; the heard skater ran four (`update_landing`, `update_grind_contacts`,
`update_offboard_foley`, `update_push_foley`). Class_rolling and Class_Seams were made for the local board only. And this game's
record left what the missing routines read empty or wrong, so no game (a Skate 2 game's contacts.rs either) could play them.
TU3 and the Skate 2 port run all of Contacts and Cracks for every attached skater (contacts.rs `update_params`, cracks.rs: none of
them asks for the local player; only the score and the L4 sweeteners do).

**The record** (main.cpp, the record fill; Skate 2's field meanings, presentation.rs `fill_skater_data`):
- `is_left / right_foot_on_deck`: the foot's toe in the deck box (FillPhysOut_FeetDeckInteraction; left = part 15). It was "riding",
  so no foot ever left the board. `foot_l / r_vel_deck_space`: the toe's velocity in the deck's space (Y = the catch's speed,
  X / Z = the scrape's).
- `is_grabbing_left / right`: the IK hand inside the padded deck box (the local hand grabs' test). INFERRED: limb 2 = left.
- `averaged_deck_contact_force`, `deck_audio_surface_type`, `is_deck_in_contact`: the deck's knock (the four-tick maximum the local
  sound reads) and its surface.
- `averaged_skeleton_collision_info.contact_force[0..5]`: the six body regions' impacts of a bail, each the maximum of the last
  three ticks (the record's floats travel on sample ticks, every third; an impact lasts one tick).

**The heard skater** (main.cpp, the remote block):
- `update_body`, `update_hands`, `update_deck`, `update_foot_taps`, `update_foot_scuffs` on the second Contacts, each from its
  record field (a game that sends none plays none, as before). `update_hands` read the LOCAL Contacts object (a hard-coded
  obj(1, 1, 0)): now the instance's own. `reset()` clears the body ring, the hands and the deck tag for the next skater.
- Class_rolling: a second `AemsRollingAudio` on the second SkateBoard (`BoardRollingAudio::remote_class_rolling_updates` /
  `remote_class_rolling_layers`, obj(1, 0, 1)): the trucks on surfaces 7, 8, 10..13 and the held layers 0 / 3 / 5.
- Class_Seams: a second `AemsSeamsAudio` on the second Cracks (obj(1, 4, 1)): each wheel's surface (held off the ground), seam
  pattern and world position from the record.

**After**, the same run: foot catches 39 / 39, foot scrapes 102 (rider 111), hand grabs 8 / 8, deck knocks 7 / 7, body impacts 9
(rider 11), seams playing. The watcher is 0.5 dB quieter (median; mean -0.3), from -4.3 to +3.3 dB a second (sd 2.1), 31 of 35
seconds within 3 dB; per band (20-150, 150-600, 600-2500, 2500-8000, 8000+ Hz) +0.3 / -1.8 / -1.1 / -0.7 / -0.8 dB (before
+0.8 / -2.8 / -4.9 / -4.2 / -5.6).

**Left** (not done): not spectating, another skater keeps TU3's distance mix (the MixMap's second state: its high-pass rises to
1.1 kHz by 10 m and the rolling fades out near there; measured, not changed); only one other skater is heard at a time (TU3's
second CSTATE_Player); the foot-drag loop (`foot_drag_audio`), the board rattle / squeaks / wheel skid classes, Treatments and
the dark-landing flag stay the local skater's; against a real Skate 2 game (does it now play this port's catches and impacts)
was not run; nobody has listened yet.

## Flip sounds between players (2026-12-06, branch online-sync)

User, after a session with another player on the first Online Sync build: "nope still very off, im not sending flip trick sounds
either, and his flip trick sounds sound like almost compressed".

**Found** (a rider doing kickflips, a watcher; both writing WAVs from a copy of the user's sound save; counts from the logs'
`AEMS_FLIPS post` lines):
1. **The watched skater's whoosh restarted on every bounce after a landing.** The remote Tricks took any air with a trick still on
   the HUD record as a trick in the air: 7 starts for the rider's 4 kickflips.
2. **Its spin was a guess.** The deck's spin was rebuilt from the record's deck axes between two samples (20 a second, small-angle):
   at the start it read the clamp (1000) on the deck's X where the rider's own whoosh had 0.
3. **Its level came from a private mixer.** The second Class_Flips ran on a private copy of the MixMap with the SFX slider applied by
   hand: about 7 dB over the same flips in the rider's own game (a rider flipping in place, ten flip seconds: watcher median +6.7 dB,
   up to +8.6).
4. **A Skate 2 game got nothing to play a flip with.** Its tricks.rs takes the trick from `raw_scorable_id` (Skate 2's scorable
   number) and the whoosh's strength from `deck_local_xyz_angular_speed`; this port sent -1 and zero.
5. **Not watching, nobody's flips are played**: TU3 and the Skate 2 port run Tricks for the local player only (a watched skater is
   the local one), so two players in a free skate never hear each other's flips.
6. Every float of the record stood still for three ticks (they travel on sample ticks), then jumped.

**Changed.**
- The record: `deck_local_xyz_angular_speed` = the deck's spin about its own X (side), Y (up), Z (nose), the local whoosh's
  `project_spin`; `raw_scorable_id` = the Skate 2 number of the trick under way while the audio's trick flag is on
  (`online/skate2_scorables.hpp`: Skate 2's 269 scorable names in id order, from the Rust port's scorables.rs; Skate 3 names the
  tricks both games have the same way). A Skate 3 trick Skate 2 lacks goes as -1, as before.
- `Session::sample`: the record's floats are blended between the two samples around the moment on show, as the pose is; the tick's
  integers and flags stay the frame's; the one-tick values (wheel landing strength, body and deck impacts, grind impact) stay the
  held sample's. `SKATE3_ONLINE_STEPPED_AUDIO=1`: as before.
- The heard skater's Tricks (main.cpp, the remote flips block):
  - the spin is the sender's once it has sent one (the axes' estimate only for a game that sends none);
  - the trick is the record's scorable by name (else the HUD record's key), on the record's trick flag, latched as the local one;
  - one whoosh a trick: after it ends on the ground the next waits for the flag to drop, another trick, or 0.3 s on the ground;
  - its levels come from the game's MixMap, the second state's Tricks (obj(1, 5, 1), `use_shared_mixer`), as that skater's other
    objects. `SKATE3_REMOTE_PRIVATE_FLIPS=1`: the private mixer again;
  - HOST: it plays for the heard skater whether or not this game watches it (`AemsTrickFrame::heard`; unwatched the class's local
    flags and flange stay off). `SKATE3_REMOTE_RETAIL_FLIPS=1`: only while watched, as retail.

**After** (the rider flipping in place, ten flips):
- watching: 9 whooshes for the rider's 10 (the first came before the watcher heard the rider), none on a bounce; the spin word at the
  start "0,0,1000" against the rider's "0,0,931"; the mixer's levels at the start 2375 / 1454 / 32754 against the rider's 2497 /
  1454 / 32765; the flip seconds in the watcher's capture -0.4 dB (median) against the rider's own, from -3.2 to +0.1 (was +6.7,
  up to +8.6);
- not watching, standing beside the rider: 9 of the 10 flips play (none before), -1.2 dB (median), 19 of 20 seconds within 3 dB.

**Both players need this build.** A game on an older build neither plays the new fields nor sends them: against it this build
falls back to the axes' estimate and the HUD key, and that player hears no flip outside a watched turn.

**Not run:** a real Skate 2 game (does it now play this port's flips; does this port read its scorable numbers by name: a Skate 2
trick whose name Skate 3's tuning lacks plays no whoosh); a grind between two flips with the trick flag held; nobody has listened.

## Hearing a Skate 2 player, dark catches, Skate 3-only tricks (2026-12-06, branch online-sync)

User, after playing the flip build with a Skate 2 (Rust) client: "hearing/spectating someone still sounds like off ... like the
sound is the being started from the wrong position or echoing weirdly", "skate 2 clients arent recieve dark catch flick out
sounds from the skate 3 client", "our footplants sounds are wrong client side".

**The real Skate 2 game as the other player** (scratchpad rust_duo.ps1, as rust_interop.ps1 of 2026-11-24: the Rust port's
skate2-pc.exe on the local server, its window in the background, its sound to a file with `SKATE2_AUDIO_DUMP`, joined with
`SKATE2_DIAGNOSTIC_ONLINE=join:8`, pushing and ollieing with `SKATE2_DIAGNOSTIC_PUSH_OLLIE`; this port hosts San Vanelona's free
skate with `SKATE2_DATA`, its sound to a WAV).

**Wind bursts (the "echoing").** A Skate 2 game's record gives its skater's `centre_of_mass_velocity` instants of 18 to 108 m/s,
standing still included (the board at 0.03 m/s) and after every landing. Its own wind reads the board's speed
(sense_of_speed.rs `physics.board_speed`); this port's wind and rattle (SenseOfSpeed), cloth, the impacts' speed graph and the
board's acceleration follow the body's speed, as TU3's do. Watching the Skate 2 player: 33 wind starts in 75 s, at up to 342 km/h.
HOST guard (main.cpp, where the heard skater's frame is made): its body speed may not rise faster than 36 m/s2 (a hard pop;
a fall is 9.8) and drops at once. After: 12 wind starts (its ollies), the highest 17 km/h. `--online-trace` logs each held instant
("body speed ... held to").

**Checked and left** (not the cause): another skater's sounds sit on the side the skater is drawn on (a watcher standing beside a
rider on its left: 68 to 72% of the energy in the left channel; a screenshot of the same frame); watching, the watcher's left /
right balance follows the rider's own within about 1 dB a second; no doubled starts between the two captures. The mixer helpers
hard-wired to the local player's objects (touchdown / landing / offboard mix outputs) are only reached by the old, non-engine
renderer.

**Dark catch.** The Skate 2 port has Skate 3's dark-catch sounds (contacts.rs: the inverted foot catch, the flick-out scrape
`skate3_inverted_scrape`, `land_skate3_dark_catch`), keyed off `skate3_dark_catch` / `skate3_physics`. Neither is a field of the
record, so no game can make a Skate 2 game play them for a remote skater: that needs a change in the Skate 2 port. One was
written and tested on 2026-12-06 and then REMOVED the same day on the user's word ("get rid of the code you wrote for wispp
repo we dont need that do we"): the branch, its worktree and its test build are gone, nothing was sent to Wispp. For the
record, it was about 15 lines in `crates/skate2-core/src/online/audio_record.rs`: `flatten` set the bit below from its own
Skate 3 physics, `unflatten` gave it back as `skate3_dark_catch` with `skate3_physics` on while set; beside this port
dark-catching (Skate 3 linked in that game) it took a 0.3.6 game from 0 inverted foot catches / 0 flick-out scrapes to 30 / 15
for 15 dark catches. So a Skate 2 game plays no dark cue for another player, this port's or a Skate 2 one (it does not between
two Skate 2 games either). This port does play them for a Skate 2 player (below: the dark board from its tricks). My runs
before that test (rust1 .. rust4) had no Skate 3 data linked in the Skate 2 game, so they could not show this either way.
What this port did not send and now does:
- `raw_scorable_id` of a trick Skate 2 lacks: 269 + TU3's EScorableID, the Skate 2 port's own numbering of Skate 3 tricks
  (skate3_catalog.rs `host_id`). Every dark catch (`*_darkcatch`), flick-out (`darktolight*`, `darkslideout_*`) and darkslide went
  out as -1, "no trick": no pop and, watched, no flip on a Skate 2 game. It plays them from linked Skate 3 data.
- `jump_fraction`: the pop's strength as the local take-off normalizes the launch speed (1 above 2.65 m/s, else x 0.3774), kept
  from the last launch. It was 0, the lowest pop, always.
- `time_in_known_air` (the board's air time), `off_board_jump_landing` (the shoe's landing bucket), `foot_left / right_vel`.
- This port's own flag: the board dark side up (`SkaterAudioRecord::ce_board_dark`, the graph's IsDark), in the top bit of the
  last flag word, which Skate 2's 43 flags leave free and its unflatten never reads. The heard skater's Contacts takes it
  (`set_dark`), with the record's trick name and launch strength for its pop (a boneless / no comply pops at level 0, as locally).
- The heard skater's trick name: Skate 2's number by its list, a number from 269 on by TU3's scorable table.

**RUN.**
- This port to this port, the rider dark-catching and flicking out eight times beside the watcher (input: a flip with R1 held, a
  second flick): the watcher's log has the rider's own counts: dark on / off 8 / 8, inverted foot catches 16, flick-out scrapes 8,
  flips 24, take-offs 8 (before: none of the dark ones). The record's trick during the flick-out: 592 (darktolightheelflip).
- The real Skate 2 game beside this port doing 22 dark catches: it stays in the game, nothing refused or logged as an error (the
  extra bit and the numbers past 268 are accepted). Whether it PLAYED anything for them was not judged (its own skater's sound is
  in the same dump).
- Tests: `online_net` (the dark flag: no value added, the last flag word's top bit, a round trip, absent = false).

**Footplants (corrected 2026-12-06, TU3 read: research/SOUND_PROGRESS.md "footplant sounds").** A boneless / no comply
(LT + A, state 103 -> 602 -> air) posts a level 0 pop and its landing, no foot step and no jump cloth: that IS TU3's rule (the
plant publications are the aerial FootPlant manager's, 600..602 are not off board), so nothing was changed there. The aerial
footplant (601) was wrong in this port and is fixed: its step played as the largest landing, and the jump cloth of the plant's
end (sk8_foley 67 / 69 / 71, then 68 / 70 / 72 at the apex) was missing, as was the hippy jump's. The heard skater gets the same
from its record, and the record now carries `hippy_jump_strength`.

## A Skate 2 player's skater against this port's, as a Skate 2 game plays them (2026-12-06, measured)

User: "skate 2 - skate 2 has the dark catch sound works so clearly our client is missing something". Right, and what I had said
("the same gap applies between two Skate 2 players") came from reading code, not from a run. Measured with two REAL Skate 2 games
(0.3.6) on the local server (notes folder `ce-online-sync-tools/rust_pair.ps1`: the rider on `SKATE2_DIAGNOSTIC_PHYSICS=Skate3:Easy`
with `SKATE2_DIAGNOSTIC_RIGHT_STICK` / `SKATE2_DIAGNOSTIC_HOLD` playing this port's test input, a heelflip dark catch and its flick
out every 300 frames; the listener's `SKATE2_TRACE_AUDIO=1` lists every splice and AEMS start; `evlist.py` counts them; area
`freeskate_waterfront`, where the two stay in earshot) against this port's rider beside the same listener.

What a 0.3.6 game plays for another player's dark catch (splice banks: 12 ollies, 5 collisions, 10 soft landings, 16 foot
catch, 17 foot scrapes, 28 / 29 Skate 3's):

| per trick | Skate 2 rider (11 tricks) | this port's rider before (15) | after (9) |
|---|---|---|---|
| pop (12) | 11 | 15 | 9 |
| board hit at the pop (5, index 681) | 11 | 0 | 0 |
| wheel landing (10) | 10 | 7 | 9 |
| foot scrapes (17) | 43 | 58 | 32 |
| foot catch (16), Skate 3 dark cues (28 / 29) | 0 | 0 | 0 |

- No foot catch and no dark-catch cue plays Skate 2 to Skate 2 either. The feet's deck-box flags, their times off the deck
  (0.067 / 0.2 / 0.133 / 0.167 s) and speeds are the SAME numbers from both riders; Skate 2's catch needs more than 0.29 s
  off the deck (its `FOOTCATCH` 6BFB6A3F22AAF797), so all four catches of a dark catch are refused. The dark cues would need the change
  in the Skate 2 port (above).
- FOUND, FIXED: the wheels' landing. `PhysOutConditioner_Audio::UpdateWheelLanding` (skate2-core
  physical_player_conditioner_audio_update.rs, Skate 2 0x827C6848's child) publishes `wheel_landed` as a LATCH (set when a wheel
  that was off the ground for more than kMinAirFrames 5 touches, cleared once it has been off that long again) and
  `wheel_impact_strength` as the wheel's speed into its contact normal (its velocity of the tick before) over aud_contacts
  3D399FE04952B425 (9 in TU3's db.big), capped at 1 and kept. This port sent a one-tick pulse and the deck's speed in m/s:
  CheckForWheelHits counts the wheels landed and not played, so pulses never added up, and the strength (a float, every third
  tick) was usually the sample's 0. Ported into the sender.
- FIXED: `is_skateboard_airborne` is TU3's Air 438 (Update5_ProcessOutput 82DB7604..766C): state 200..299 and no wheel in
  contact. It was "no wheel and not grinding", true in a bail and a foot plant.
- FIXED: the body impacts are the most of the last FOUR frames (UpdateAveragedCollisionInfo); it was three.
- OPEN, the board hit at the pop. The record's `averaged_deck_contact_force` is right (the four-frame maximum of the deck's
  acceleration along its contact normal x 0.00125, as the conditioner makes it), but this port's physics reports no deck
  contact at a standing pop: `SKATE3_DECK_TRACE=1` (the deck part's contact per tick) shows none in 16 standing ollies and 9
  standing heelflips, with the user's board and with the default skater, at a take-off tilt of 0.62 .. 0.69; a rolling ollie at
  the same tilt (0.691) has it for one tick (and plays locally). Wispp's Skate 3 physics has it at every standing heelflip. So
  the solved rows of the hard-hooked board at the pop differ (BoardGround 82C07D20's input): this port's own game misses that
  board hit too. Not looked into further.
- This port to this port after the change (rider flipping in place): the watcher has 7 of 8 take-offs, 8 of 9 landings, 17 of 19
  foot catches.

## A Skate 2 player's dark catch heard on this port: the dark board from its tricks (2026-12-06)

User, after the merge: "your missing a high pitched, sound that plays right at the end of a darkcatch", and asked which player:
"Only other player". That is the foot scraping the board back over at the flick-out (sk8_foley 97 through effect
0D73DB849EC8E2B2, whose EQ lifts 1650 Hz). The local skater had it and so had another player on this port (the record's dark
bit); a Skate 2 game (0.3.6) sends no dark flag, so its dark catches played none of the dark cues here.

HOST (main.cpp, the heard skater's Contacts): while the sender has never set the bit, the board's dark side is worked out from
the record's tricks (Skate 3's go as 269 + TU3's id, names from the scorable table): a `*_darkcatch` or a darkslide puts it
dark side up, a `darktolight*` / `darkslideout_*` is the flick out, and a bail, stepping off or half a second on the wheels
ends it too. A sender that has set the bit (this port; a Skate 2 game with the dark-catch change) is taken at its word.

RUN (the real Skate 2 game on Skate 3 physics dark-catching and flicking out beside this port, local server; notes folder
`rust_duo.ps1` with `SKATE2_DIAGNOSTIC_PHYSICS=Skate3:Easy`, `SKATE2_DIAGNOSTIC_RIGHT_STICK`, `SKATE2_DIAGNOSTIC_HOLD` in
`-RustEnv`): before, dark on 0, inverted foot catches 0, flick-out scrapes 0 (11 take-offs, 47 plain catches); after, dark
on / off 11 / 11, inverted catches 22, flick-out scrapes 11 for the 11 dark catches it was there for.

Also since the merge:
- RECOVERED: the darkcatch landing plays while the board is dark OR was within the last five updates (the audio PlayerPhysics
  fill sub_824B0DA8: +0x301 dark, +0x304 a count, +0x308 the kept flag; LandGround 824BAC14..2C tests +0x301 then +0x308). This
  port tested "dark now" only. `CollisionAudioOutput::set_dark` keeps it. Not reached by a scripted run (the flick-out has to
  end within five ticks of the landing); a landing on the dark board plays cue 861 as before.
- Class_Treatment's w9, the jump height, is KnownAir's Air +200 (the state's max y 188 - start y 184; skate-core
  air/known/output.rs); it went as 0 (HOST, "not published"). A rolling ollie's capture shows no measurable change before the
  landing: not confirmed audible.
- What Wispp's game plays LOCALLY through a dark catch (its own `SKATE2_TRACE_AUDIO`): scrapes, cloth_trick, the board hit
  (collisions 683 + 763), pop + L4, Class_Flips per trick part, inverted catches 1163 / 1159, Treatments.abk samples 17 / 16
  (Skate 2's pre-land whoosh), the flick-out scrape 97, catches 1115 / 1112, the wheel hit, L4 land.

## Revert maps stay Community Edition only (2026-12-06, branch online-revert-maps)

User: Wispp's Skate 2 port keeps Library Exit and the spots like it as manual maps; "force it to be revert map and mark it as a
different map code or whatever so the skate 2 client cant see and so only skate 3 to skate 3 can see it". A "revert map" is the
competition players' word for a spot whose trick banks at its landing even if you roll into a manual: the challenge's manuals
rule off (research/SCORING_1TO1.md "manuals_are_connectors"; Library Exit and the base game's other plain Spot Battles).

- Before: with the Skate 2 data (online_skate2 "all", the default) every Spot Battle the Skate 2 port also offers was replaced by
  the shared game (the retail key, Skate 2's script). The script starts the round with manuals connecting and never turns them
  off, so online Library Exit was a manual map here too (found by the demo-playback branch: its demo's `score_rules 1 0`).
- Now: a Spot Battle whose Skate 3 record turns manuals off is not shared. It stays this port's own game: the "skate3-native/<name>"
  key (`challenge_wire_key`), which the Skate 2 port does not know and does not list, so only Community Edition players meet in it;
  the round runs TU3's graph with the record's rule (online_challenge.hpp begin: `manuals_connect_ = manuals_rule_`). The game log
  names them: "ONLINE revert maps kept Community Edition only ...". Session Spots, the DLC spots, S.K.A.T.E. and Hall of Meat set no
  rule and stay shared.
- The turn's "blackscreen drop" (TU3's spot_battle: a 2.0 s timer after the turn's time, then a 0.5 s fade, end_turn) comes with
  TU3's graph: a revert map has it online as in Party Play (end_turn ~2 s before the next countdown). The shared games on Skate 2's
  script go from end_turn to the next countdown in one tick (as before; changing that alone would part from the Skate 2 players).
- Hall of Meat's bail visuals in an online round on TU3's graph: on only in a Hall of Meat (types 31 / 33), as Party Play starts
  them. They were on for every TU3 game, so a revert map's Spot Battle (and a custom map's boxes, Skate 1's battles) showed a Hall
  of Meat score on each bail (seen in the first revert-map run's render).

## The join freeze: a swapped skater replaces the model's part alone (2026-12-06, branch online-sync)

User: "when joining a game or someone else join while your playing the game essentially freezes for a sec".

**Cause (MEASURED).** A player's skater is built on a worker; handing it to the viewer (`DebugViewer::replace_extra_actors` ->
`rebuild_live_upload`) rebuilt and uploaded the WHOLE scene on the game thread. University, one swap, two runs: 531 / 547 ms
(model merge 20, `build_visual_map` 107, cull islands 79, texture list 9, `upload_visual_map` 312 with 4224 of 4292 textures
from the texture cache, world texture restream 4). Joining a game is the same swap for the players already there. Nothing else
stalls at a join: the watcher's `--frame-timing` shows that one frame only.

**Fix (HOST; all of it this port's own renderer design).** Every draw of the skater model (the board, the character, the extra
actors: the living world's 57 instances / 29 bundles in University, the 7 puppets among them) takes its index range by
first / count, so the new model does not have to sit inside the map's lists.
- `render::build_visual_model(VisualModelBase, model)` (renderer/visual_map): the model's part alone, as `build_visual_map`
  appends it (the shared `append_skater`), its lists placed at a given position: `VisualModelUpdate`. `rendering_tests`
  `test_visual_model_update` holds it to the whole build's model part (ranges, triangles in order, cull runs, instance runs).
- `VulkanRenderer::upload_visual_map` keeps room when `VisualMapData::reserve_model_*` ask for it (indices after the uploaded
  lists, vertices and materials after the model's); `update_visual_model` then, after one wait for the GPU: writes the new
  lists into that room (the old model's indices stay, undrawn) and the materials over the old ones, sets the model's ranges /
  cull runs / instance runs / player shadow runs, and puts the textures into the slots after the map's. Nothing of the map
  (4292 textures, 2.7 M vertices, clusters, shadow blocks) is touched. It refuses (the whole upload again, as before) when the
  model does not fit the room or the texture slots.
- Textures by serial (`VisualMapData::model_texture_serials`): a texture whose serial the uploaded model holds keeps its image,
  whatever its slot is now; only new ones are uploaded. A bundle's textures never change: (bundle number, index), checked at
  load against the uploaded list by name and size. The board's and the character's are named by their PIXELS (a hash of name,
  size, bytes: all of them up to 64 KB, 4096 samples above; plus a generation `replace_character` moves on), because their
  list is not the same from the load to a rebuild: `assets::attach_material_maps` appends, the load attaches once, a rebuild
  attaches again after the kept board's maps, and a bank's words are texture ids. (FOUND the hard way: naming them by
  position kept wrong images in the player's slots; a bank read as texture ids indexed outside the texture array and the GPU
  was lost four frames later, `vkWaitForFences` -4.)
- The model's still (unposed) vertices are not uploaded at the swap: the game draws the model from the posed stream
  (`FrameParams::board_vertices`). `flush_live_vertices` writes them when a frame draws the model without the stream.
- `DebugViewer`: `keep_live_room` (only `options.live_actor_looks`, i.e. online play), `live_upload_base`, the fast path in
  `rebuild_live_upload` (bundle textures stay in their bundles, passed by pointer); it is used only while the upload's counts
  are the kept map's. `SKATE3_LIVE_UPLOAD=full`: the old whole upload (A/B).
- Also on the CPU side: `append_skater` picks each triangle's list from a per-material table (it compared material names per
  triangle), `attach_actor_instances` makes runs without sorting 620 000 positions, the actors loop reserves.
- FOUND and fixed: `DebugViewer::replace_extra_actors` did not wait for the render thread's draw in flight
  (`replace_character` does): the swap changed what that draw reads. It joins it now.

**RUN** (two hidden games on the local skate2-server, University, the joiner as a pro: notes folder `duo.ps1 -RiderArgs
--character private/npcs/pros_f/chris_cole.s3skater -WatcherArgs --frame-timing`; `joinseq.ps1` for two joins in a row):
- Before, the old route in the same build (`SKATE3_LIVE_UPLOAD=full`): swaps 463 / 450 ms, the frames they ran in 477 / 464 ms.
- After, the watcher (144 fps): two joins in a row (Chris Cole, then Danny Way after the first left) 35 / 42 ms, frames 46 /
  53 ms. First swap by step: actors 6.1, serials 1.4, lists 12.4, instances 1.8, update 12.7 (textures 9.4, copies 1.4);
  79 textures uploaded (the new skater's 64 and the 15 bank strips a rebuild re-attaches), 1126 kept; the second uploads the
  new skater's 52 only, 1141 kept. The joiners (60 fps): 35 / 34 ms, frames 54 / 53 ms.
- Every game ran to its end (`SHUTDOWN clean`, validation_messages 0). The watcher's screenshots: Chris Cole, then Danny Way in
  the same slot, each with his board and shadow, the local skater unchanged, the same picture as the old route's.
- ctest 244/244.
- Kept textures changing slots is exercised by every first swap: the rebuild's list has the 15 re-attached bank strips at 18..32,
  so the 1108 kept textures after them (the character's, every bundle's) sit 15 slots further than the load put them.
- The watcher with every built-in mod on (`joinseq.ps1 -Mods on`; the other runs pass `--mods off`): 38 / 44 ms, frames 48 /
  55 ms, clean, the same picture.
- NOT RUN: three games at once (a bundle leaving the middle of the list while another player's follows it; the rule of two
  hidden games at a time), a created skater with a playing Edit Skater video graphic, the real server, a judged frame on the
  user's own PC and settings.

Left (not done): the swap still rebuilds the whole model on the game thread (University: the actors' 375 000 vertices and
1.9 M indices, ~20 ms of the above); a first swap after a load uploads the player's own textures once more (the load's are the
game's stored originals, the kept sources are RGBA: different bytes). A worker could prepare both.

## Protocol 19: the Skate 2 Rust port's 0.3.7 (2026-12-06, branch protocol-19)

The 0.3.7 release raised `PROTOCOL_VERSION` 17 -> 19 (skate2-net transport.rs); a 17 client is refused (`refuse::VERSION`) before
the build secret matters. Wire changes taken: a lobby listing's game carries its members' nicknames (`LobbyInfo::names`, a varint
count of at most `players`, then each nickname), server message 32 `LobbyCode` (u32, six digits, to the host), client messages 26
`EnterChallenge` and 27 `JoinByCode` (u32), PlayNowResult codes 5..7 for Join By Code and the custom items kick (leave 12).
Behaviour of a 0.3.7 server this game did not take part in at first: a 1-Up in play takes joiners from a participant's carry (taken
since 2026-12-07: "Joining a 1-Up in play" below), and the host may end any challenge (ChallengeEnded then GameReset(LobbySkate)).
RUN: two hidden clients on a local 0.3.7 server built from the tag with the release key: signed in, the items extension granted,
the host told its lobby code, the second client's listing decoded and joined (HANDOFF.md).

### Custom Physics (2026-12-21, branch custom-physics)

- User: "add a host option where people can allow custom physics, still force physics modes in party play, so people that want to
  play with realistic mod on online can but host has to allow it"; then "add it to wispps server" and "Stock in Party Play".
- The server (Rust port, branch `custom-physics` from upstream 0.3.9 3fdf82a, worktree `.CLAUDE WORKSPACES\skate2-custom-physics`):
  challenge option `CUSTOM_PHYSICS` = 3, 0 / 1, the game's (not its challenge's): set by the host in any phase, kept when the
  challenge changes, told to every member (`ChallengeOption`) and to every joiner after `GameJoined`, off too. A Skate 2 game ignores
  the option (its handler returns on an unknown one); so does an older build of this port. User: "make it so this still works with
  the current server version and will just show up when the server updates and allows it": the line shows only once the server has
  said the option's state (`Session::custom_physics_offered`); an upstream server never does, so there is no line and play is stock. The same branch adds the moderation panel's Client column: Skate 3 for a connection whose connect asked
  for the custom items extension (only this port does), else Skate 2.
- HOST: Host Actions' second line on such a server, Allow Custom Physics / Disable Custom Physics (what it does next, as the privacy
  line), then the lobby code line (`CrossbarFacts::online_custom_physics`: -1 no line, 0, 1). A sends the option (main.cpp `HostCustomPhysics`) and closes the menu; the label follows the server's answer
  (`CrossbarFacts::online_custom_physics`, set while the menu is down). Every member's event log reads "The host has allowed custom
  physics." / "The host has turned custom physics off."
- `realistic_sync`: in a game, the Realistic Mod's request when `Session::custom_physics()`, else stock; signed in out of a game:
  stock; Party Play: stock. Demos keep recording the tuning in force (`set realistic` / `realistic_changes`), so an online run made with
  the mod plays back with it.
- Test aid: env `SKATE3_ONLINE_TEST_CUSTOM_PHYSICS=<seconds>` (the host asks for it that long into a game).

### Lobby codes and the session list (2026-12-08, branch claude/epic-khayyam-1402ff)

- The server gives every game a six-digit code (100000 to 999999), told to its host only. `JoinByCode` joins private games too; five
  tries, then one per 5 s per address.
- HOST: Host Actions' second line "Lobby Code: NNNNNN" (only there: a line on screen would give a private game away on a stream).
- HOST: Sessions tab > Join By Code opens the search's `TextEntryPopup` over the map (`PauseMenuHost::open_lobby_code`). Keyboard, or
  pad: up / down change the last digit, right adds one, left erases, A joins once there are six, B goes back.
- A session's description names its players and says when a Spot Battle or 1-Up takes joiners in.
- The Sessions tab used to be filled only as the map opened, so a list that came in later showed at the next opening. Now the open map
  swaps in its new Sessions tab (`Session::sessions_heard`), the cursor kept on its row; not under details, a search or a typed entry.
- Test aids: the map row id `online:code:<digits>` (SKATE3_TEST_TELEPORT), `skate3_online_probe --code <n>`.
- RUN on a local 0.3.7 server (a397ddc, throwaway key): the probe joins by code, a wrong code answers NO_MATCH, the listing has the
  names; two games share a private free skate by its code.
- NOT RUN in a game: the entry over the map, its pad digits, the tab filling again; the official server; a Rust game as a peer.
- HOST (2026-12-15, branch `host-options-anywhere`; user: "when you click lobby code in host options copy it to clipboard, also make
  it so host options is always available even in a challenge cause it's useful to change lobby to public while being in infinite
  rounds"): A on the lobby code line copies the six digits to the system clipboard (main.cpp action `CopyLobbyCode`); the menu stays
  up and the line reads "Lobby Code: NNNNNN - Copied" until the menu closes (not " (Copied)": `CrossbarMenuModel::localize` cuts a
  "##" literal at " (", TU3's "(Need Loc TODO)" notes). In a round the host's Multiplayer column gets Host Actions too, above Leave
  Challenge / Quit Session (`CrossbarMenuModel::rows`); the server takes CHANGE_PRIVATE_STATUS in any state.
  RUN (local server, HostTest + ClientTest, ots_univ_01_ol in its second turn): the column read Player List, PBs, Host Actions, Leave
  Challenge, Quit Session; A copied the code (the clipboard held it, the test put the old text back); Make Session Private worked
  mid-round (both games heard it, the turns went on). NOT RUN: an Infinite Rounds battle (the same rows), a guest's column (no row,
  `online_row_enabled`).
- Read in the Rust port, not ported (user: the rest is on purpose or already there): its host's End Challenge for every type and Enter
  Challenge. INFERRED from both sources: a Rust host ending a Spot Battle without Infinite Rounds leaves this game playing on
  (`online_challenge::Host` takes ChallengeEnded with Infinite Rounds only).

## Custom items between players (2026-12-05, branch item-streaming)

User (2026-12-04): "can we modify the server so that it allows the custom cosmetics to load between clients including streaming
meshes and textures if the client doesnt have it when its a skate 3, but it knows that and works perfectly normal for skate 2 so
we dont effect the skate 2 client ... make sure the streaming of custom items are safe as theres real chance for buffer exploits".
Before this a player of this port wearing a pack item showed without it to any player lacking the pack (the select line names a
`0xCE5C...` material the receiver's database does not have; `build_for_puppet` leaves the part out).

DESIGN, this port's own, with a server change in the Rust port (worktree `.CLAUDE WORKSPACES\skate2-ce-item-streaming`, branch
`ce-item-streaming` from upstream 0.3.6; its spec `docs/online/ce-items.md`, code `crates/skate2-net/src/ce_items.rs`,
`server/items.rs`). It works only on a server running that change (upstream's, or one the user hosts); against any other server
this game plays as before.
- **Skate 2 untouched.** This game asks for the extension with 9 bytes after its connect's proof (`"S3CE"`, version 1, features);
  a server that has it answers with a grant after the accept's proof. A Skate 2 game asks for nothing, so its connection is
  byte-for-byte what it was: no grant, no item message to or from it. A server without the change reads up to the proof and
  ignores the rest (this game then has no grant). Item messages use tags 0xC0..0xC3, decoded only on a granted connection.
- **What goes.** `ItemManifest` (each worn pack item: the id the look names, the SHA-256 and size of its container), `ItemRequest`
  (by hash), `ItemUpload` (the server asks the owner), `ItemChunk` (16 KiB pieces, in order), `ItemUnavailable`. The server asks
  the owner once, checks the SHA-256 and the container's structure, caches it (256 MiB, least recently used out;
  `--item-cache-mb`, 0 = off), and sends it only to members of the same game whose other member announced it.
- **The container (S3CI v1, `online/ce_items.hpp`).** The pack entry's fields and its files already decoded: BC1 / BC3 blocks
  (mip 0, power-of-two sides 4..1024), plain vertex / UV / skin / index arrays. Every count is checked against the bytes left before
  anything is allocated, every float for range, every index for bounds, every string for its characters; one failure refuses the
  item whole. The receiver runs no PNG, JPEG, glTF or decompression code on received bytes: it writes the item out as a pack of one
  item from the checked values (PNGs it encodes from the decoded blocks, a glTF binary it writes from the arrays, an info.json of
  checked strings), and the pack reader takes that as an installed pack (`tools/deck_viewer/online_items.hpp`).
- **Sending** (`online_items_wear` / `online_items_frame`, main.cpp): the created skater's select lines name its pack items;
  each is made once on a worker (`make_item`: its images scaled to at most 1024, the maps 512, BC-compressed; its meshes as
  `read_custom_cosmetic_mesh` reads them; smaller pictures until it fits 8 MiB) and announced after the look (`Session`, never within
  2 s of the last manifest). Uploads are paced at 1 MiB/s and only while under 96 reliable fragments are in flight
  (`ClientCore::send_uploads`), so the game's own messages never wait behind item data. Only this game's installed packs go.
- **Receiving.** A manifest's item this game lacks (`known`: its database, own packs or received) is read from `<gamedata or
  local>\online_items\<sha256>.s3ci` (checked again) or asked for; the chunks are assembled in order up to the announced size,
  the SHA-256 compared, `decode_item` run, the file kept. Then, on a worker, a copy of the part database gets the items
  (`assets::apply_streamed_custom_cosmetics`: a registry of their own, never Edit Skater's lists, never replacing an id this game
  has), each item must come out as the id it was worn as (`key_is_item`), and the wearers' skaters are built again from that copy
  (`CasLiveSkater::build_for_puppet(..., db)`, a thread-local database for that build only; the look's key carries the received
  items so the puppet is rebuilt).
- **A pack item the receiver lacks** (not yet come, or a server without the extension): an item moved to another list (a prop, belt,
  piercing, wrist item) is left off, any other is drawn as its model's retail variant (`online_without_missing_items`, main.cpp).
  Before, its select line built the model with a material the database lacked: a prop on the head model stood as a second,
  untextured head (RUN: a white collar on the puppet while the lip ring had not come; gone with this, and the finished puppet's
  22,114 vertices are the installed pack's).
- **Skate 2 players** (`skate2_without_pack_items`, main.cpp): no Skate 2 game has a pack item's files, and this game could not even
  build its Skate 2 look ("no part file .../cas_db/belt/..."), so a Skate 2 player saw the Skate 2 default skater. The Skate 2 look now
  carries each pack item as the retail variant it was made from (a mesh top or pants as its base), a prop, belt, piercing or other
  item with its own mesh left off; this port's own look inside it keeps the items for this port's players.
- **RUN** (local server from the branch, hidden clients; scratchpad e2e\items_e2e.ps1, items_s2.ps1):
  - A wears 5 ce_props items; B without packs receives and checks all 5 (one after a retry) and rebuilds A's skater (gloves, wire,
    chain on B's screen); C not asking (SKATE3_ONLINE_NO_ITEMS) stays in the game and is sent no item message.
  - A sends bytes that are not their hash / a broken container (SKATE3_ONLINE_TEST_BAD_ITEM=hash / container): the server refuses each
    ("its SHA-256 is not the announced one", "item version"); B never gets them, asks three more times, draws A without them.
  - The real Skate 2 game (the Rust port 0.3.6, unchanged) in the same game as A (dressed in 3 props + the example PBR tee,
    SKATE3_ONLINE_LOOK_DRESS) and B: connected throughout, sent no item message, "character building (33695 bytes)", "shows": A in the
    tee's retail variant and jeans (before the stand-ins: "character format 83", "shows as the default skater"); B received all 4 items.
- Test aids: `SKATE3_ONLINE_NO_ITEMS=1` (do not ask: a connection as before), `SKATE3_ONLINE_TEST_LOOK` (a created look's bytes),
  `SKATE3_ONLINE_TEST_BAD_ITEM=hash|container`, `SKATE3_ONLINE_LOOK_DRESS` (now this port's own look and items too).
- Tests: `online_net` (`custom_items`: round trips, every rule refused on both sides, 20,000 corrupted containers each refused or
  read back exactly; `custom_items_client`: the connect without / with the ask, no grant from an older server, item messages only
  when granted, an upload in order and paced); the Rust port's `cargo test -p skate2-net` (155: the extension, every limit, a
  plain connection never sent an item message, a bad upload refused and its owner ignored, the cache).

## Protocol 20: the Skate 2 Rust port's 0.3.8, hardware IDs (2026-12-16, branch online-038)

User: Wispp's server update needs a new release so players keep playing online. The 0.3.8 code (skate6743/skate2-rust-port
0d9c701, pushed 2026-12-16, no tag or GitHub release yet) raises `PROTOCOL_VERSION` 19 -> 20 (transport.rs). The one wire change
for clients: `Hello` (client message 0) ends with the machine's hardware IDs, a varint count (at most 16), then each `kind` (u8,
1..5) and its 32-byte digest. A 0.3.8 server refuses a sign-in with none, an unknown kind, a digest twice, or a digest of fewer than
16 different bytes (`hardware::flaw`), and refuses hardware-banned machines silently (the connection times out).
- `online/src/hardware.cpp` ports hardware.rs for Windows: HMAC-SHA-256 under the Rust game's key `skate2-pc hardware id v1` over the
  kind byte and the value (NULs dropped, white space runs one space, trimmed, uppercase), so a machine has the same IDs as in the
  Rust game and one hardware ban covers both. Read once: `HKLM\SOFTWARE\Microsoft\Cryptography` MachineGuid (kind 1) and the
  SMBIOS table in `HKLM\SYSTEM\CurrentControlSet\Services\mssmbios\Data` SMBiosData: type 1's serial (3) and UUID (2, its text
  little-endian from SMBIOS 2.6), the first type 2's serial (4); placeholders ("To be filled by O.E.M.", counting UUIDs, ...) skipped.
  Disks (5) are read on Linux only there. The server only ever sees digests.
- Not taken: the server's moderation panel, ban lists and JSON (server side only); the Rust game's own UI changes.
- The build secret is SHA-256 of the release key and Cargo.toml's version. At 0d9c701 that version still reads 0.3.7, so check the
  v0.3.8 tag's Cargo.toml when Wispp releases: if it says 0.3.8, raise `_online_release_default` (online/CMakeLists.txt) to match.
- Checks: online_net_tests (digests against Python's hmac, the Rust port's placeholder / SMBIOS cases, this machine's IDs pass
  `flaw`, Hello's bytes with IDs). RUN on a local server built from 0d9c701 with the release key: see HANDOFF.md.

## The 1-Up's turn player and its fresh facts: the Rust port's 0.3.5 rules (2026-12-07, branch online-sync)

User: "when playing online, other peoples games lagging make its so you just cant start your round, it will freeze and then
either lose you time or just not start. seems to only be 1 up round selection only but not sure".

**Cause (read from both ports, then MEASURED).** A round's ticks wait for the facts of every player who paces it ("Pacing"
above). A turn-based round names its turn player with `AI.RepositionAI`'s setCamera; Skate 3's own `1up` graph never passes
it (FOUND 2026-11-15, above), so this port's 1-Up had no turn player and **every player paced every tick of the whole 1-Up**.
One player's game lagging held every other game's round. And what the turn player's own game sent while the round waited was
sent standing pinned (the round, not the game, unpins the skater), so when the round came back it ran those ticks off, four a
tick, against the countdown or the run timer: the turn started late, short, or was over before the skater was let go.
That was the Skate 2 Rust port's own behaviour up to 0.3.4, which this port's round was written against. Its 0.3.5
(`git diff v0.3.4 v0.3.5 -- crates/skate2-core/src/session/online/online_challenge.rs crates/skate2-core/src/challenge/`)
changed it for a game that runs Skate 3's own graph (`skate3_natives::own_graph`: the 1-Up, the one game both ports run on
that graph), and this port never took the change; against a Rust port player (the public server is 0.3.7) the two games then
paced different players with different runs of facts, which no round survives.

**The rules, as there (HOST in the sense that the Rust port made them; ported exactly, since every game of a round must agree):**
- `HUD2.LeaderboardSetTurn(group, player, isTurn = true, exclusive = true)` names the turn player
  (leaderboard_hud.rs `leaderboard_set_turn`: `turn_player = player`, `turn_restart = true`).
- `HUD2.StartCountdown` and `HUD2.StartTimer` set `turn_restart` (`restart_skate3_turn`; before the group is looked up).
- After the tick, `Round::set_contributors(next, restart)`: the turn player, where it paces the next tick, begins a NEW RUN of
  facts (its stint + 1) even though it paced already. On its own game `produced = processed`, what it sent ahead is dropped and
  what those facts announced is announced again; on the other games the old run's ticks no longer count.
- Every `AI.RepositionAI` marks its player teleporting and moves it (natives.rs `ai_reposition`, teleport.rs: no "already
  there"). This port's TU3 path skips a player teleported again to the same locator in the same state entry (Party Play's
  INFERRED rule); while every player paced that made no difference to a 1-Up, now a 1-Up takes every call.
- Since 0.3.5 too (script_fixes.rs `h_fix_82798540E62D81B7`): the 1-Up's `end_run` timerexpired, on `ShowLettersTimerID`, leaves
  out the "Failed to 1-Up. You're out for this round!" / "... is out for the Round." central message and makes the three
  seconds under it one second. The wait is in the round's ticks, so a game without it was 120 ticks behind a Rust game after
  each such run.
- The run timer on the HUD is shown where this game's own play stands (timers.rs `display_time`: the challenge's time less
  `produced - processed`); the 3-2-1 shows the challenge's own time.

**Here.**
- `missions/`: `ChallengeGame::hud_turn_named(int)` / `hud_clock_started()` (defaults do nothing), called by the three HUD2
  natives (challenge_natives.cpp); `sm::one_up_online_graph` (was `one_up_round_lock_graph`) wraps `end_run`'s timerexpired
  (`h_run_D6052B5C5FF8304A` = the Rust source, this runtime's key) and `setup_round` (the Round Lock: `Online.RoundLock()` 0
  leaves it as shipped), for every online 1-Up.
- `online_challenge::Host` (`own_turn_rules()`: TU3's graph and type 32 only; a Skate 2 graph's round is as that port has it,
  this port's own other TU3 graphs are unchanged): the hooks set `turn_` / `turn_restart_`; `set_contributors` starts the new
  run ("tick N: player P's facts start afresh, K sent ahead"); `display_lead()` for the timer HUD (main.cpp; turn-based rounds);
  the "local skater pinned" line says how far the game's facts ran ahead of the round while it was unpinned.
- `online_play.hpp` GameChange: the Round Lock is dropped only when the challenge changes (the server's RequestChange and the
  Rust port's `online_game_change`); it was dropped at every GameChange.
- Diagnostics (HOST): `SKATE3_ONLINE_1UP_OLD_PACING=1` (every game of the round) = the 1-Up as before; `SKATE3_TEST_LAG=
  <frame ms>[:<every seconds>:<hitch ms>]` makes a game lag; `skate3_challenge_lab <db.big> <1-Up> --party 3 --one-up-online`
  (ctest `online_one_up_turn`): both handlers are in the graph, a turn is named and a clock started before every run, the online
  graph ends two seconds sooner per failed run that leaves two players in the round, locked to round 2 every run starts there.
- **Every CE player needs this build to play a 1-Up together**: an older build paces every player and waits for facts the new
  one no longer sends.

**RUN (2026-12-07; two hidden games, 60 fps, `--online-speed`, on a local 0.3.7 `skate2-server`, `1up_univ_02`; notes folder
`ce-online-sync-tools/oneup.ps1`, report `oneup_report.py`).** A run is 1200 round ticks = 1171 frames at 61.5 Hz.
- No lag: every player paces up to tick 183 (the intro's teleports), then one player at a time ("pacing players 2 from tick 183
  (turn player 2)" ... "1 from tick 1884 (turn player 1)"), both for the three ticks of a turn's teleports. "player N's facts
  start afresh, 0 sent ahead" at each countdown and each run. Each game's own runs: unpinned 1171 / 1172 frames. The two games'
  74 state lines are the same tick for tick; both `SHUTDOWN clean`.
- Player B's game hitching 1.5 s every 4 s (`SKATE3_TEST_LAG=0:4:1500`), the old pacing on both (`SKATE3_ONLINE_1UP_OLD_PACING=1`):
  player A's facts ran **up to 104 ticks (1.7 s) ahead of the round** in each of its runs (the timer it saw was that far behind
  its own time), its runs were unpinned 1225 / 1201 frames with the round stopping and catching up under it; B's own runs were
  844 / 822 frames.
- The same lag, the new pacing: A's runs **1172 / 1171 frames, nothing ahead of the round**, "0 sent ahead" at its starts; B's own
  runs 1103 / 1117 frames (its own hitches still cost it its own time, and it dropped 11 ticks it had sent ahead at its first
  turn). Same state lines on both games, both `SHUTDOWN clean`.
- A Spot Battle with the same lag (`ots_univ_01_ol`, TU3's graph here; its rules are unchanged): the turn player already paced
  alone there, and A's runs had nothing ahead of the round (13 ticks once, before the first sync point); same state lines on
  both games, both `SHUTDOWN clean`.
- The host's Round Lock in a real round (first run of it: `SKATE3_ONLINE_TEST_OPTION=2:2` on the host): the server "host set
  the round lock to 2", both games "The host has locked every round to round 2." and "the 1-Up's rounds are locked to round 2",
  every run starts at `_1up_univ_02_startlocator_round_2` with the other player at `_waitlocator_rnd2`; 59 state lines the same
  on both games. NOT reproduced: the user's "round select seems to be broken if you have come from a different session" (both
  games here were fresh ones; a session change cannot be scripted in a hidden run yet).
- ctest -E world_query_candidate 246/246 (two new: `online_one_up_turn`, `party_play_tweaks`).
- NOT RUN: a Rust port game as the other player (the rules are its own sources' and its unit test
  `a_turn_that_begins_starts_its_players_facts_afresh` describes the same stints; no tick-for-tick run against it since
  2026-11-15), three or more players in a real round (the lab's `--one-up-online` plays three, headless), a failed run's
  shorter wait in a real round (the test pads score nothing), the public server.

**Also from 0.3.7:** a 1-Up joined in play is the next section. Still missing: a host may end any Spot Battle (`host_endable`),
here only one under Infinite Rounds.

## Joining a 1-Up in play: the Rust port's 0.3.7 (2026-12-07, branch online-sync)

User: "round select seems to be broken if you have come from a different session too", then, to the offer to port this: "Yes,
port it". (Whether this is what he saw is NOT confirmed: his run log of that session was gone and he did not say more. It was
the one part of a 0.3.7 1-Up this game did not take part in.)

**What 0.3.7 does** (its docs/evidence/one-up-joining-2026-12-06.md; server.rs `announce_joiners` / `restart_with`; the game's
runtime.rs `one_up_join`, script_fixes.rs `ONE_UP_JOIN_SOURCE`, online_challenge.rs `encode_one_up_carry` /
`decode_one_up_carry`). A member who joins a game while its 1-Up plays no longer waits for the 1-Up's end:
1. The server tells the 1-Up's players (`ChallengeJoining`, as for a Spot Battle; `Game::takes_joiners`).
2. Each player's game holds the 1-Up where the next run is set up (`setup_run`'s stateenter sets none up) and the first to get
   there sends the 1-Up's state (`ClientMessage::Carry`). A 1-Up that is over or between rounds (`ChallengeOver`, `RoundOver`)
   or a team 1-Up gives none and goes on.
3. The server loads the challenge again for the players and the joiners: `ChallengeCarry(data)`, then `GameReset(LoadChallenge)`.
4. Every game reads the state by user id for the new table, and the 1-Up it loads skips its intro (`nis_overview` goes to
   `setup_challenge`) and ends its first `setup_round` with the state in place (`pc_one_up_restore`): each carried player's
   letters, elimination, best score and attempt; a joiner on the most letters of the players still in, not eliminated; the
   round's start and wait; the players still in the 1-Up; the round's order from the next run's player on, a joiner just before
   the round's leader (it runs in this round, against the leader's score; with no leader yet, last); the leader and the score
   to beat. Where the leader left, or fewer than two of the round's players are left, the round starts again.
- The carry (`ONE_UP_CARRY_VERSION` 2; its first byte tells it from a Spot Battle's 1): u8 2, varint start, varint wait, u8
  restarted, u8 n + n x (u64 user id, u8 letters, u8 eliminated, zigzag best, u8 attempted), u8 n + n x u64 (the players still
  in), u8 n + n x u64 (the round from the next run), u8 has_leader [u64 user id, zigzag score].

**Before this port** this game took part in none of it for a 1-Up: it sent no state (among CE players the joiner waited for
the 1-Up's end), and when a Rust port player's game sent one it read it as a Spot Battle's, dropped it and started the 1-Up
at round 1 with nobody's letters, while that player's game went on from the carried round: two different 1-Ups under one
round.

**Here (ported exactly; every game of the round must agree).**
- `online/` `OneUpCarry`, `encode_one_up_carry`, `decode_one_up_carry` (protocol.hpp / .cpp); ctest `online_net` has the Rust
  port's three tests of them (the same table, a joiner before the leader / with no leader / the leader gone, bytes that are no
  such state) and the bytes of one carry.
- `missions/src/skate2_challenge.cpp` `kOneUpJoinSource`: `ONE_UP_JOIN_SOURCE` verbatim (`pc_one_up_setup_round`,
  `pc_one_up_restore`), `pc_one_up_capture` (= runtime.rs `capture_one_up`), `pc_one_up_table` (= `one_up_table`) and the three
  wrappers `h_join_<setup_run CDDBC4FEB37B7AB5 / nis_overview 05E32F9BB8DEF2DD / setup_round 3A771A0DE883277C>`;
  `sm::one_up_online_graph` adds them after the Round Lock's (setup_round's handler is then the join's wrapper, which runs the
  lock's inside). Natives the game provides: `Online.OneUpHold` (1 held, 2 a player waits, 0 go on), `Online.OneUpCarry(table)`
  (true when it was a state and is taken), `Online.HasCarry`, `Online.TakeCarry`.
- `tools/deck_viewer/online_one_up_carry.hpp`: the capture's table to an `OneUpCarry` (a row for every player of the round,
  every listed player one of them) and a decoded one to the table `pc_one_up_table` reads.
- `online_challenge::Host`: `one_up_join_` (a 1-Up on TU3's graph that has the three handlers); `joining()` arms it as it does a
  Spot Battle's; `one_up_carry` (the 1-Up holds, "the 1-Up holds at start N for a player joining it (B bytes)", the state goes
  out through `take_carry`); `begin` reads a carried state with `decode_one_up_carry` ("the 1-Up goes on from start N, A players
  in it, R in the round, J joined"). The session's `ChallengeJoining` / `ChallengeCarry` / `Carry` path was already the Spot
  Battle's and needed nothing.

**RUN.**
- Headless (`skate3_challenge_lab <db.big> 1up_univ_01 --one-up-join`, ctest `online_one_up_join`): three players (users 10,
  20, 30); the fifth run's `setup_run` hands over a state with three rows (letters 0 1 1, start 2, the round from the next run
  1 2 0, leader 0 on 5000) and the 1-Up then stays in `setup_run` (600 updates, no state change); 103 bytes; for the table
  10, 20, 30, 40: joined 3, the round 1 2 3 0. The 1-Up loaded again with it: `... nis_overview -> setup_challenge ->
  setup_round -> setup_run`, letters 0 1 1 1, the players in it 1 2 3 4, the round 2 3 4 1, start 2, leader 1 on 5000; it
  plays to its end, 2 of its 7 runs the joiner's. `ONE_UP_JOIN OK`.
- A real round (notes folder `ce-online-sync-tools/onejoin.ps1`: two hidden games on a local 0.3.7 `skate2-server` in
  `1up_univ_02`, and `skate3_online_probe --join 1 --frames --load` as the member who joins: never three games at once, the
  user's limit is two). The server: "a player waits to join challenge 1113137609", "challenge 1113137610 loading, the challenge
  before it with 1 more, 3 in all", "started". Both games: "TurnC has joined pre-game lobby.", "a player waits to join the
  challenge in play"; game A at its third run's `setup_run`: "tick 3445: the 1-Up holds at start 1 for a player joining it (64
  bytes)", "sent the challenge's state"; both: "the next challenge starts from a carried state (64 bytes)", "the 1-Up goes on
  from start 1, 3 players in it, 3 in the round, 1 joined", "started ... with 3 players". The probe sends no facts, so the new
  1-Up waited at tick 0 until the probe left ("player 3 disconnected at tick 0"; a real joiner's game paces), then went on
  from the carried round with the two: `nis_overview -> setup_challenge -> setup_round -> setup_run`, the next run the player's
  whose run was next before the hold. The two games' lines of the restarted 1-Up are the same tick for tick; both
  `SHUTDOWN clean`, 0 validation messages.
- ctest -E world_query_candidate 247/247.
- NOT RUN: a third real game as the joiner (so the joiner's own side, a game that loads the 1-Up with the state and takes its
  runs, ran only headless), a Rust port game as a player or as the joiner (its sources are the ones ported; no 0.3.7 build of
  that game is on this PC), a join while a run is being skated by hand, the public server.
- Seen in that run and left: while a round waits at a tick for a player who sends none (here 72 s), a game that paces goes
  on sending its facts, and when the round runs again it works through them four a tick (4476 ticks here, about 18 s); the
  Rust port does the same.

## Not done / open

- How a Skate 2 Rust game DRAWS this port's skater was not seen (its capture mode cannot be used online): it takes
  the frames and shows its default skater on them; bone frames, twist bones and the board's truck and wheel bones at
  bind are INFERRED from the identical bind poses.
- No protocol field says which physics a player uses (the Rust port's `skate3_physics` flag is local only), so
  nothing is reported.
- Remote looks: done 2026-11-17 ("Other players' skaters" above; its own open items are listed there). Remote
  sound: done 2026-11-24 for the objects TU3 runs for another skater ("The other player's whole sound" below); the flip
  whoosh, hand grabs and treatments are the local skater's only, in TU3 as in the Rust port. Chat entry, freeskate activities (Skate 3's `freeskate_ol_*` type 42 graphs), Death Race
  (`race_shared`), 1-Up's score-to-beat bar and Hall of Meat's scoring HUD, the results screen of Spot Battle and Hall
  of Meat (the rows show as central messages). Done since this list was first written: the trick HUD record, spectating
  cameras, the online menus and the session browser, the voting HUD, the versus results screen (sections above).
- Against a Rust-port game: 1-Up with three or more players and a Rust player leaving mid-round were not run; the
  round screens of 2026-11-16 (the trick record, the vote, the spectating camera) were only run port to port.
- The puppet board is the rigid retail board on the SKATEBOARD_ROOT bone (trucks and wheels do not turn).

## Skate School and San Van free skates (2026-12-07, branch online-skate-school)

User: "there is no skate school location in online", then "also add the skate 1 freeskate locations aswell".

- **Why it was missing.** The online free skate locations are a typed list (`online_play.hpp` `districts`): the places the Skate 2 port
  offers too. Skate School is a world of its own (DIST_SkateSchool) with a TU3 free skate (`freeskate_sksc_hub`, type 22); it was left
  out because that port has the three districts only.
- **Now.** Freeskate Locations has a Skate School row (picked directly: one location) and, with the player's Skate 1, San Van (22): the
  Spots of the offline Locations tab (BAM.loc's Z_ locators, `skate1_free_skate.hpp`), named "skate1_free_<locator>".
- **Keys.** `District::own_key`: "skate3-native/<name>" (`free_skate_key`). The server offers a player only the keys in its Content, so
  Skate 2 port players and older Community Edition builds never see these games; no server change. A host who moves a session there
  with such a player in it loses that player (the Rust port leaves with its DLC-required notice, an older build leaves the game), as
  with every game of this port's own.
- **Arrival.** Skate School: the retail start, 1.2 m a slot. San Van: slot 0 on the locator, the others on level, unobstructed ground on a
  1.2 m grid around it (`skate1_free_spawn`, HOST; a fixed step put slot 1 into Zen's wall and onto Joel's bench). Skate School keeps its retail play area
  (data/boundary/freeskate_sksc_hub.xml): the "Back to the top" teleporters at the bottom of its runs lie at or past its edge. San Van has none.
- **Tried and dropped:** the locators of Skate 1's own `freeskate` challenges (`skate1_free_skate_starts`). Elementary School's has no
  ground under it and X Games' hangs over an out-of-bounds surface: both sent the skater back to the previous place.
- **Server version.** The Rust port's 0.3.7 raised PROTOCOL_VERSION to 19; this branch sent 17 before it took GitHub main 35adf9f9 (protocol 19), so a 0.3.7 server refused it
  (refuse code 1, "Your game doesn't match the server's version"; RUN against a local build of a397ddc). The runs
  below used a local server built from that repository's c241022 (protocol 17 with the item extension) and a throwaway key.
- RUN (hidden, University start): the Freeskate tab with both rows, in and out of a session; Skate School joined by two players, each
  drawn for the other, panel "Skate School"; a host alone moved the session Skate School -> San Van (Zen Plaza) -> Downtown; two
  players in San Van followed the host between places. Those San Van runs were on the dropped locators.
- RUN (hidden, two players, the spots as they are now): all 22 San Van spots, no bail or fall, both players computing the same slots; then
  Skate School, where host and guest each left with Quit Session (env SKATE3_ONLINE_TEST_QUIT=skateschool). All 8 slots have a point
  at every spot but Dyrdek, whose eighth player shares the locator.
- NOT RUN: more than two players, Quit Session in San Van, the official server, a Skate 2 port player, a real pad.
- Tests: `online_places`, `online_places_retail` (tools/deck_viewer/online_places_tests.cpp).

## The marker sets itself in the lobby (2026-12-08)

User: "markers don t set when joining a lobby or no after a challenge (they shouldnt set while in a actual challenge) fix"; asked, they
want it automatic.

- **Cause.** Placing by hand already worked in the lobby (the user's 7 December log). Nothing set a marker on arriving or after a round:
  the only automatic marks were the challenge starts' of 02763387, dropped by c7aeaa44.
- **Now** (HOST; `session_marker.hpp` `LobbyMark`, main.cpp `lobby_mark`). `request()` at every arrival (`take_arrival`: the join, the
  host moving the session) and at `online_round_over` (every way out of a round). marker_step sets the marker where the player is after
  3 settled steps in a row (no teleport, no bail, on the ground). Held while a round loads or runs, in the character-creator set and
  while spectating; dropped on leaving the online game or when the player places one by hand first.
- It replaces the marker from before the challenge. It is a forced set: no sound, the marker's objects stay, no career objective hears it.
- In a challenge nothing changed: set and use stay refused. Another map is another scene, so its marker never carries over.
- No network change: each game sets its own marker.

## The other players' wheels roll (2026-12-09, CE branch `ce-bugs-dec09`)

User: "other clients wheels dont roll in online". A remote board is the retail board bundle as an extra actor, seven rigid bodies
(0..3 wheels, 4 / 5 trucks, 6 deck), and every body took the board's one matrix (online_play::to_puppet's SKATEBOARD_ROOT): the
wire has no wheel angle (frames.hpp: the root, the pose, the board's speed). `board_wheel_spin.hpp` turns each wheel about its own
axle by how far the board moved along its length since the last drawn frame (angle += d / r; a jump over 3 m turns nothing); the
axes and the radius come from the bundle's per-body bounds (`DebugViewer::extra_actor_body_bounds`). The log says
`ONLINE remote boards' wheels: roll (radius ...)` once. The puppets' board is the skinned retail board (its joints by name:
Right_WheelFront .. Left_WheelBack, Skateboard_Root; `board_wheel_spin::slots_of`, each vertex in its heaviest joint's bounds), a rigid
one its bodies 0..3 / 6. ctest `board_wheel_spin` (axes, d / r, the contact point stays, teleport, the skinned slots, no rig).
Checked online (two hidden clients on the local 0.3.7 server, the watcher spectating with SKATE3_ONLINE_TEST_SPECTATE=1):
`roll (radius 0.031887)`, the remote wheels' shading turns frame to frame. Living-world skaters and NIS boards still draw one matrix
for the board.

The other players' floor shade (same day; user: "other players online dont get AO on there on the floor n shi it renderes weird"):
the deck occlusion (map.frag s3_deck_occlusion, TU3's postfx_deck_AO) took the player's board only. The frame block now carries up to 8
other boards' f_Deck_Matrix rows (`host_other_decks`, `host_other_deck_count`; DeckOcclusionParams::others; DebugViewer::set_other_decks,
used for the frame they are set in and the next); main.cpp hands over the drawn puppets' boards; each shades the floor as the player's
does (multiplied). Only with the deck occlusion itself on (the same setting). Checked online: the floor darkens under the remote deck.

## 1-Up time limits: a stalled player, an unanswered hold (2026-12-09, CE branch `ce-bugs-dec09`)

User: "when a player joins a 1up it stalls the lobby on a black screen", "the 1up needs to be started and frozen on a round and
infinite rounds on", then "Yes, add it" to a time limit (no run log of the stall: it was not reproduced, see below). HOST: TU3
has no online 1-Up join, and the Rust port's 0.3.7 has no limit for a 1-Up either (its `ClientMessage::Stalled` is sent and
counted for S.K.A.T.E. alone: online_challenge.rs `stall_reports = game_type == Some(SKATE)`, server.rs `stalled` returns for
any other type). A host kick (`request::KICK_PLAYER`) is no way out: the 0.3.7 server then takes no one from that player's
address into the game again.

**Why it can stay black.** A round runs a tick only once every pacing player's facts for it are in (`next_tick`). Where a
player's facts stop after the restart's teleports have faded the screen out ("All teleports not yet complete"), every game
of the round waits at that tick, faded out, for as long as that player's game is connected (the server drops a connection
that sends nothing at all after 2 s, but a game whose connection still says Busy or sends free-skate frames stays). A
probe that loads the 1-Up and never sends facts (`skate3_online_probe --join 1 --frames --load`) held both games at tick 0 for
80 s, until it quit (2026-12-09 run `lock2`; at tick 0 the world still shows, nothing has faded yet).

**Here.**
- Stall limit (`online_challenge::Host`, `kStallLimitTicks` = 15 s of simulation ticks): a 1-Up (type 32) round that has run no
  tick for that long while one pacing player's facts for its next tick are missing (`awaited()`, as `next_tick` looks; never
  at a sync point) takes that player as gone: the seat is marked left, so the next tick disconnects it (`playerdisconnected`,
  as for a player who left the game) and the 1-Up goes on. Not written into this game's facts' notes: every game of the
  round waits at the same tick for the same missing facts, so each one drops the player at that tick on its own. The game
  shows "<name> stopped responding: the 1-Up goes on without them". The player stays in the game (no kick); its later
  facts are ignored (disconnected), and the server's own round barriers time out for it (results 60 s).
- Hold limit (`kHoldLimitTicks` = 600 round ticks): a 1-Up held for a joiner (`Online.OneUpHold` 1) that the server has not
  loaded again by then sets its run up (`pc_one_up_unhold` in `kOneUpJoinSource` runs setup_run's original stateenter);
  the hold reads 0 from then on and the joiner waits for the 1-Up's end. Round ticks, not seconds: the games that held at
  the same tick go on at the same tick.
- A 1-Up whose state cannot be encoded for the server (a player its table has not) no longer holds: it held before with
  nothing sent, so nothing could load it again (`one_up_carry` returns false and the run is set up).

**RUN.**
- Headless (ctest `online_one_up_join`): after the 1-Up held in setup_run for 600 updates, `pc_one_up_unhold` sets the run up:
  `ONE_UP_JOIN unheld: taken, setup_run -> countdown`.
- Two hidden games on the local 0.3.7 `skate2-server` (`1up_univ_02`, Round Lock 2) and `skate3_online_probe --join 1 --frames
  --load` joining 30 s into the 1-Up (it loads the 1-Up and never sends facts; scratch run `limit1`): the hold, the restart with 3
  players ("goes on from start 2, 3 players in it, 1 joined"), then on both games "the round waited 15 s at tick 0 for player 3's
  facts: it goes on without them" and "player 3 disconnected at tick 0"; the 1-Up played on to the end of the run, both games
  at the same ticks (setup_run at 2593, 4294, 5995, 7696, 9397 on each). The notice showed over the restart's fade, then "It's
  TurnB's turn." (screenshots). Before this change the same probe held both games at tick 0 for 80 s, until it quit.
- Not run: the hold limit in a real round (the server answered every hold at once); a real joiner that stops mid-fade.

**Open.** The stall itself was not reproduced with real games (same-map joiners with Round Lock 1 and 2 worked, three hidden
games, 2026-12-09); a joiner travelling from another map was not run. Spot Battles (the other join in play) have no such
limit yet.

## Custom maps on the Online Challenge Map; the Game filter (2026-12-09, branch online-sync)

User: "allow on the online challenge map/spot battle to do filter by game like eg filter by like skate 1 skate 2 skate 3 or custom
maps, also dont have a seperate tab for custom maps just put whatever challenge in its catagory and when a custom map is made make a
freeskate for it that is the entire map". HOST throughout (retail has none of it).

- **No Custom Maps tab.** A custom map's boxes (`OnlineMap::custom`) are parts of their type's Versus list, after San Van: a heading
  a map (its own title), its Session Spots under "<map> Session Spots" (mission_host.hpp `populate_online_map`). Tabs now:
  Freeskate | Versus | Sessions.
- **A whole-map free skate a custom map** (custom_free_skate.hpp): place "custom_free_<the .blend's stem>", map that stem, title the
  map's. main.cpp builds them where it lists the custom maps' boxes (`set_custom_free_skates`), then `Session::refresh_locations`
  (configure read the map's places before). `each_location` visits them after the fixed districts (`custom_free_districts`, a
  District of one location each), so the server's Content, the key lookups, a lobby's title and Move to Challenge all know them.
  Key: `StringHash64("skate3-native/" + name + "/map=" + the map's gameplay hash)` (District::key_suffix): only Community Edition
  players with the same map. No play area (miscload.big has no boundary of that name). Arrival: the map's default spawn marker,
  the other slots on free ground around it (skate1_free_spawn); no marker: where the map put the skater. Rows: Freeskate Locations
  > Custom Maps > <map title>.
- **The Game filter** (`MissionHost::online_game_filter`, 0 All Games, 1 Skate 1 = San Van, 2 Skate 2 = New San Van, 3 Skate 3 =
  the districts, Skate School and TU3's challenges with the DLC ones, 4 Custom Maps, 5 Custom Challenges = the challenge packs' games
  but Smokey's, 6 Smokey's Challenges; 5 and 6 from 2026-12-19, user: "add the filter options on filtering by game for custom
  challenges and smokeys challenges (only add that if its installed)": offered only while such games are listed, a pack's game is
  in its world's game too; the Party Play map's Game row the same): a "Game: <name>" row in Freeskate Options and
  in each Versus type's Versus Options (after Quick Match), only with two games or more. A on it ("online:filter", main.cpp) goes to
  the next game this map has places of, fills the map again and puts the cursor back on the same tab, list and row
  (`ChallengeMapScreen::relist` honours `open_child` now; `top_selected`). One filter for both tabs. A type keeps its row whatever
  the filter ("(0)" and "No <game> games of this type" when the game has none). Quick Match is not filtered.
- **The Party Play map** (pause_menu_host.hpp `fill_party_map`) the same: its Custom Maps tab gone (boxes in their type's list),
  a Game row in each list ("party:filter", `take_party_pick` fills it again in place; `party_game_filter_`).
- Checked (hidden runs, local 0.3.7 server, notes `ce-online-sync-tools\map_filter_run.ps1`): on University the Game row cycles
  All Games -> Skate 1 -> Skate 2 -> Skate 3 -> All (no custom map exported in the worktree yet), the Freeskate tab's places
  follow it (Skate 1: San Van (22) only), inside the Spot Battle list too (San Van's battles under Skate 1, TU3's under Skate 3),
  the cursor stays on the Game row. On ExamplePlaza (exported by that run): "5 custom map challenges", "1 custom map free
  skate(s)"; Freeskate Locations ends "Custom Maps (1)" > Example Plaza; Versus under Custom Maps: Spot Battle (2), Hall Of Meat
  Battle (1), S.K.A.T.E. (1), 1-Up (1); the Spot Battle list "Example Plaza: Ledge Lord", "Example Plaza Session Spots: Bank
  Session". SKATE3_TEST_TELEPORT online:free:custom_free_exampleplaza@1: server "game 1 created: type 8", "ONLINE arrival at
  custom_free_exampleplaza slot 0 (0, 0, 8)", "ONLINE_BOUNDARY custom_free_exampleplaza: no play area", lobby HUD "Freeskate /
  Example Plaza". Party Play map: one Versus tab, 181 challenges; the Game row: Skate 1 26, Skate 2 63, Skate 3 87, Custom
  Maps 5. ctest online_places_tests checks the custom places' keys, map, title and removal. ctest -E world_query_candidate 255/255.
- NOT RUN: a second player joining a custom map's free skate (two games), travelling to it from another map, by hand on a pad.

## Select Random on the Online Challenge Map (2026-12-12, branch online-random)

User: "the random shi should also be online challenge map too" (after the Party Play map's Select Random). HOST (retail has none).

- **The row.** Each Versus type's Versus Options: Quick Match, **Select Random**, the Game row ("online:random:<type id>",
  mission_host.hpp `populate_online_map`). Out of a session, or in one for its host (a place's details offer the others nothing:
  TU3 lets only the host move the session). In a session the Versus Options header shows for the host now (Select Random alone
  when there is no Game row).
- **The places.** `MissionHost::online_random_places_` (by type id, filled with the map): every game's places of the type whatever
  the Game filter lists, each with its kind (a Spot Battle list's "Spot Battles" / "Session Spots": TU3's CumulativeScoring
  ones, a custom map's or a pack's session flag; empty in the other types) and its game ("Skate 3", "Skate 2" with its DLC worlds,
  "Skate 1", "Custom Maps", "Challenge Packs").
- **The popup** (pause_menu_host.hpp `open_online_random`, host screen core:online/random over the map by
  `PauseFrontEnd::push_map_popup`, the Party Play popup's own builder `register_random_screen`): the row details' choices as
  action rows (Join Public Game 0 / Create Private Game 1 out of a session, Move to Challenge for the host; the retail strings),
  an On / Off row for each kind and game when there are two or more (the last one on stays on), "N challenges to pick from". An
  action puts "online:<a random matching place>" and its option in the map's request, and main.cpp plays it as that row's pick
  (closes the menu; joins, creates or moves). B closes the popup. The kinds / games switched off stay off for the process, apart
  from the Party Play popup's.
- 2026-12-12 (user: "make it remeber the preferences i pick for randomise"): both popups' Off choices are kept between sessions in
  local/select-random.txt ("party" / "online" TAB the kind or game, a line each; `random_choices` reads it before a popup's rows
  are made, `save_random_choices` writes it at each change).
- 2026-12-12 (user: "make it so all skate 2 challenges show up as session spots as they are what skate 3 would call session
  spots"): a Spot Battle list's Skate 2 games (New San Van and the DLC worlds) are headed "<world> Session Spots" on both maps and
  count as Session Spots in the popups. Listing only: their rules are Skate 2's own as before.
- Checked (hidden runs, local 0.3.7 server, scratchpad pb\online_random_run.ps1: menu-input online_map, tab_next to Versus): Spot
  Battle popup "208 challenges" with Spot Battles / Session Spots / Skate 3 / Skate 2 / Skate 1 / Challenge Packs (Smokey's on);
  Session Spots off -> 94; Join Public Game picked f_1a_08_ots_ot12_outskirts_ol (Skate 2), "ONLINE map row ... option 0", the
  game travelled to New San Van and joined game 1 as its host. B closed the popup. Hosting the district free skate (--online-join):
  the popup's one action Move to Challenge; each pick moved the session (New San Van, cc_s3c_big_ass_wall at AGPark, Rob Fantasy
  Plaza). Hall of Meat in a session: 41 places, Skate 3 / Skate 2.
- NOT RUN: a real pad, a second player following the moved session, custom maps' rows (no custom map in the test config).

## Skate 2 games: skating after your run, leaving a session (2026-12-12, branch ce-bugs-dec12)

- User: "make so still be able to control player in skate 2 finished, still dont count points tho". A Skate 2 graph pins the local
  skater (AI.PinAI) when its run is over; main.cpp held a pinned skater (force brake, neutral pad). HOST now: online_challenge::Host
  `finished_free()` is true for a Skate 2 round's local skater pinned again after it was unpinned in that round (not in a
  turn-based game: its next turn moves the skater). main.cpp does not hold it, and local_frame sends `net::standing_frame` of the
  first frame since the pin every tick, so every game's script hears it stand where it finished: no trick, bail or trigger of the
  free skating reaches the round. Ends when it is unpinned (a new run) or the round moves it (teleport_player_skate2: its facts must
  report the teleport). NOT checked online (no two-game round run).
- User (not for the changelog): leaving an online session shows half a second of a loading screen (the load's black and wheel,
  PauseMenuHost::fake_loading) over the cut to free skate, at the Quit Session consumer.

## Skate 3 DLC free skates (2026-12-12, branch dlc-free-skate)

User: "freeskate locations for skate 3 dlc location dont show up in online freeskate". HOST list, RETAIL data: the bank's type 22
collections `freeskate_dlc_*` / `freeskate_afterdark_*` (skate3_challenge_lab db.big --challenges [--dlc <pack>]): db.big has
freeskate_dlc_maloof (dist_maloofmoneycup) and freeskate_dlc_blackbox (dist_blackboxpark); the packs add maloof_nyc (Maloof pack),
artgallery + zenplaza_full / _empty (play), afterdark_sanitarium (player1p), backlotpark / _empty and dtpark_night / _empty
(creator), dannyway + dwmc (dway_park). `freeskate_park_*` (the skate.Park worlds) and the test ones are left out.

- main.cpp reads them where it lists the online challenges (online_db: db.big + the packs), keeps the ones whose world this install
  has a map of (WorldDirectory; here 12, not freeskate_dlc_dannyway), and sets `online_play::set_skate3_dlc_free_skates`: a district
  per world map (a park's Full and Empty places share one map), keys of this port's own (Community Edition only, as Skate School),
  `world_of` finds the world for travel, `free_skate_title` the world's English title (one still an ID, Maloof Money Cup's
  ID_WORLD_MALOOFMONEYCUP, becomes the stream's words).
- Travel enters the place's own world (`MapTravelRequest::world` = the world record, `--world`): Zen Plaza - Empty loads
  skatepark/ZenPlaza_Empty.park, Full its full park (Session::heading_place: the game joined, the host's move or the pick).
  NOT handled: switching Full <-> Empty while already on that map (same map stem: no reload, the loaded variant stays).
- Play area: online_bounds_load reads data/boundary/<place>.xml from miscload.big, else from the DLC packs (freeskate_dlc_dwmc,
  maloof_nyc, artgallery, afterdark_sanitarium are only in their packs; miscload.big has freeskate_dlc_blackbox; Maloof Money Cup, Zen
  Plaza, Back Lot, Downtown Night Park have none: no play area, as the data).
- The Online Challenge Map's Freeskate tab: a "Skate 3 DLC" list after Skate School, rows by title (Game filter: Skate 3). The
  Sessions tab names the world ("Zen Plaza - Empty (Skate 3 DLC)").
- 2026-12-12 (user: "remove the skate 3 DLC from there own category make it list in online challenge maps like it does in normal
  challenge map"): no "Skate 3 DLC" list any more; each DLC world is a list of its own after Skate School, titled and ordered as the
  Challenge Map's Locations tab lists it (catalog_.map_districts, found by the place's world record, else its stream; a world it
  does not list comes after, by the place's title). OnlineMap::DlcFree carries `world` / `variant`.
- Checked: ctest online_places (a DLC place's district, own key, world, title; the list's rows sorted); two hidden clients on the
  local server (scratchpad dlc_free_duo.ps1): both start in University and pick freeskate_dlc_dwmc on the map (SKATE3_TEST_TELEPORT
  online:free:...@0): A travels to DLC_DW_MegaCompund, makes game 1 (type 8), arrives at (66.69, 9.14, -11.01); B finds it, travels,
  joins in slot 1 1.2 m along; play area of 8 points from dway_park's pack. freeskate_dlc_zenplaza_empty: both travel "as
  dist_zenplazapark_empty" (ZenPlaza_Empty.park, 0 pieces), arrive side by side, no play area.

## Challenge packs online (2026-12-10, branch smokey-online)

User: "the smokey challenges, make em work online". Every installed challenge pack's games (Smokey's Challenges: 97 Session Spots)
are online games of this port's own key, holding the pack's id, version and each challenge's data: only Community Edition players
with the same pack meet. In their type's Versus list under their pack group's header, the Game filter by their world, hidden while
the Custom Challenges mod is off. research/modding/CUSTOM_CHALLENGES.md "Online".

## Whole-map free skates: "All of ..." (2026-12-09, branch online-sync)

User: "can you add a option as well in the freeskates to allow full maps/districts eg like skate 2 is a full map you can skate around
all of it online same with like industrial district". HOST (retail's online free skates are areas of a district, each with a play
area: miscload.big data/boundary/<location>.xml).

- online_play.hpp `District::whole`: whole_university, whole_downtown, whole_industrial, whole_sanvanelona (Skate 2's world, with
  the user's Skate 2), whole_sanvanelonaskate1 (San Van, with the user's Skate 1); none for Skate School (one place already).
  `each_location` visits a map's whole place after its locations, when the install has one of them. Key: this port's own
  (`free_skate_key`: "skate3-native/whole_<stem>"), so only Community Edition players meet in it (not the Skate 2 PC port's,
  for New San Van too). No play area (no boundary of that name). Players arrive at the map's first location
  (`whole_anchor`: University Central, Downtown Central, Industrial Docks, Waterfront, San Van's first), the slots as that place
  lays them out. Titles "All of University" ... "All of New San Van", "All of San Van" (free_skate_title: the lobby line too).
- mission_host.hpp: the row first in its district's list (Freeskate Locations > University District > All of University ...,
  New San Van > All of New San Van, San Van > All of San Van); the Game filter treats it as its map's game.
- Checked (hidden run, local 0.3.7 server): "All of University" first in University District's list; SKATE3_TEST_TELEPORT
  online:free:whole_industrial@1 from University: "ONLINE travelling to DIST_Industrial", server "game 1 created: type 8",
  "ONLINE arrival at whole_industrial slot 0 (-762.161, 1.89819, -216.535)" (the Docks), "ONLINE_BOUNDARY whole_industrial: no
  play area". ctest online_places_tests (each whole place: own key, its map, an anchor, a title), -E world_query_candidate 255/255.
- NOT RUN: a second player, All of New San Van / All of San Van, by hand.

## Custom pictures between players; GIFs and AV1 MP4s on every custom picture (2026-12-10, branch online-sync)

User: "Also the streaming for custom item 2 things add support for GIFs and mp4s including av1 on all custom like logos tattoos n
all that, and secondly the clients aren't streaming the custom images just the custom textures attempt to do this without
modifyibg wispps server".

- **Before.** A created skater's picture of the player's own (Custom Logos: a shirt / hat / deck graphic, a tattoo, the grip) is a
  `stamp_png` line of its profile text, naming a file of `custom-graphics/` ("local-png:<file>") and its revision. No other game has
  that file, so `checked_profile_text` dropped the line on both sides: other players saw the part without it. Pack items (custom
  textures and meshes) already travelled as S3CI items ("Custom items between players" above).
- **The server is not changed.** The Rust port's 0.3.7 has the custom items extension (upstream #43: `ce_items.rs` check_item).
  A picture goes as an ordinary S3CI version 1 item that check_item takes (DESIGN, this port's own; `tools/deck_viewer/online_items.hpp`
  "custom pictures"): slot `CustomPicture`, model = its key `0xCE63...` (FNV-1a of the line's reference + tab + revision, low 48
  bits), pack `custom-pictures`, key = the file's name, location `still` / `moving`. A still: one image texture, the sheet as this
  game fits the picture (clear border), 1024 a side (BC3 with that border: 1 MiB). A moving one: its frames sampled at one interval
  (512 px at 24 fps for up to 1 s; 256 px at 12+ fps up to 8 s; else 128 px at 8+ fps, cut at 384 frames), laid out in rows on up
  to six 1024 x 1024 pages, the six texture roles in turn (the server only checks that roles are distinct and below 6);
  material = the frame count, base_under_material = frame_ms | side << 16 | pages << 32. At most 6 MiB an item. The manifest's
  limits (24 items, 32 MiB a player) are kept by the sender: the character's and pack items first, pictures while they fit.
- **Sending.** `online_items_wear` reads the look's `stamp_png` lines (`worn_pictures`, the player's own `local-png:` names only),
  the make job builds each picture once (`make_picture_item`: `load_local_cas_graphic` at 1024, or `local_cas_movie_ms` +
  `sample_local_cas_movie`), `set_local` announces them after the look.
- **The look.** `checked_profile_text` keeps a `stamp_png` line when every field reads: 10 fields, the slot's name, a hex material,
  four numbers, a zone digit, `local-png:` + a picture name (letters, digits, `. _ - space`, 5..120, a PNG / JPEG / GIF / MP4
  extension: no path) and a revision (letters, digits, `: . -`); a line that does not read is dropped, never a refusal. An older
  receiver still drops them all.
- **Receiving.** A picture key is always asked for (by hash: once; the cache `online_items\<sha256>.s3ci` as for pack items).
  `picture_frames` checks the item (its slot, model = the key it was worn as, still: one image; moving: interval 20..1000 ms, side
  128 / 256 / 512, 1..6 pages of 1024 square with roles 0..pages-1, a frame count that fits exactly those pages) and cuts the
  frames on a worker; `assets::set_streamed_cas_graphic` keeps them in memory under `<first 24 hex of the hash>.png` / `.gif`.
  `online_pictures_text` rewrites the player's look before it is built: each `stamp_png` line whose key the player's manifest has
  and whose picture is here gets `net-png:<that name>` and revision `net`; any other `stamp_png` line is dropped. So a receiver
  never opens a file the look names (a stranger's `local-png:x.png` could otherwise draw the receiver's own `x.png`). The look's key
  gains `#pictures+<names>`, so the puppet is built again as they come.
- **Drawing.** `net-png:` references are pictures to `is_local_cas_graphic` everywhere; `load_local_cas_graphic` gives the first
  frame at its own size, `LocalCasVideo` plays the frames (`.gif` name: `is_local_cas_video`), so a received moving logo plays on
  a shirt, hat, tattoo or deck exactly as the sender's own does.
- **Their own board** (user, same day: "Deck and grip pictures should be sent bro"). A puppet rode the shared stock board, so a
  deck graphic or grip picture was never drawn for anyone. Now a created skater's look also builds the player's own board on
  the look worker (`CasLiveSkater::board_for_puppet`: the look's SkateBoard / SkateTruck / SkateWheel parts and their banks, the
  deck's graphic and the grip painted as `build()` gives the player's own; `marquee_board_model` makes the seven-body board, the
  stock board's settings), swapped onto the puppet's board instance (skater instance + 1) in the same rebuild
  (`DebugViewer::replace_extra_actors` takes a board on a board instance: board materials only, a body per vertex, the same seven
  bodies by name). A puppet whose next look has no board of its own (a pro, a Skate 2 player, the stock skater) gets the stock
  board again (the default skater's recipe, `online_looks::Slot::own_board`). Deck and grip pictures are sent like the rest.

GIFs and AV1 (assets/local_cas_graphics.cpp, local_cas_video.cpp):
- **GIF** (DESIGN): Custom Logos takes `.gif` (dropped on the window: builtin_mods CustomLogos::file_drop; listed, picked, deleted as
  the others). Read by Windows' own decoder (WIC `GifReader`): each frame drawn on the logical screen at `/imgdesc/Left,Top`, the
  previous frame disposed of by `/grctlext/Disposal` (2 clear, 3 restore), shown for `/grctlext/Delay` (under 20 ms as 100 ms, as
  browsers play them), looped. A GIF is a moving picture like an MP4 (`is_local_cas_video`): its first frame is its poster, the
  renderer's animated decal path plays it (`LocalCasVideo::play_gif`).
- **AV1**: an MP4 is read by Media Foundation's source reader with video processing, which decodes AV1 when Windows has the AV1
  Video Extension (free in the Microsoft Store; on this PC: Microsoft.AV1VideoExtension 2.0.35.0). Checked with an SVT-AV1 clip.
  Without the extension the file does not import and the drop message says why (`local_cas_graphic_problem`: the MP4's sample
  entry names av01 / hvc1 / hev1 / vp09).
- **Everywhere a picture goes** (user: "on all custom like logos tattoos n all that"): the custom tattoo list no longer leaves
  moving pictures out, and a picture dropped in the tattoo screens becomes a tattoo whatever it is; a zone's tattoo is the part's
  `i_decal` and plays. A zone's other tattoos (the multi-tattoo chart, `cas_tattoo_chart`) and the grip (painted into the deck's
  map, `paint_griptape`) show the first frame: animating those means re-painting a whole map each frame (not done).
- **Checked** (two hidden clients on the local 0.3.7 server, its own release: `ce-online-sync-tools\pictures_e2e.ps1`, A sends a
  look of `pictures_look.py` naming pictures in the worktree's custom-graphics, B spectates A: SKATE3_ONLINE_TEST_SPECTATE):
  A "ONLINE custom items: this server carries them"; a PNG still 1,048,671 bytes, the GIF (2 s at 10 fps) 48 frames x 256 px,
  3,145,836 bytes, an SVT-AV1 MP4 (3 s) 72 frames x 256 px, 5,242,999 bytes, made in 25 / 93 / 164 ms; the server asked for each,
  B "received and checked" all three, cut them ("48 frames, 42 ms each"), rebuilt A's puppet as each came ("1 / 2 / 3 picture(s)
  ... drawn"), "CAS_GRAPHIC Arm loaded net-png:...gif", "video playing"; B's screenshots show the GIF as A's arm tattoo, its bars
  moving between shots 4 frames apart. A second run took all three "from this game's cache". ctest -E world_query_candidate
  256/256 (online_net: picture lines kept / dropped; griptape: moving pictures on the grip).
- Board run (lookD: a PNG arm tattoo, a GIF deck graphic, an AV1 MP4 on the grip; A flipping in place, B spectating, 30 shots):
  "ONLINE look for puppet 0 built: created skater + their own board", "CAS_GRAPHIC SkateBoard loaded net-png:...gif", "CAS_GRIP
  graphic net-png:...gif net loaded", "1 puppet(s) swapped", "video playing" for the deck; the shots show the GIF's bars under
  the deck mid-flip, the MP4's first frame on the grip and the player's own wheels.
- NOT RUN: a GIF / MP4 dropped in Edit Skater and played on the player's own skater, by hand; an AV1 drop without the extension
  (the message); against the public server; an older build in the same game (it asks for the picture items and refuses them as
  not the pack item it expected: bandwidth only). The test tank top takes no logo (a retail item without i_decal), so a shirt logo
  was not seen on screen (its sheet was loaded: "CAS_GRAPHIC OuterTorso loaded net-png:...png").

## Downtown NorthWest has a key of its own (2026-12-11, CE main session)

User: "Yes, fix it" (after the main checkout's `online_places` / `online_places_retail` failed "freeskate_downtown_west: a key of its
own"; the worktrees passed because they cannot see `..\skate 2 data`, so San Vanelona is not listed there).

- **The clash.** Skate 3's Downtown NorthWest and one of San Vanelona's Skate 2 free skates are both the collection
  `freeskate_downtown_west`, and both used the retail key (StringHash64 of the name). With the player's Skate 2 world the server could
  put a Skate 3 Downtown player and a San Vanelona player in one game, on different maps (`map_of` gave the last district: San
  Vanelona). In the data since San Vanelona went online (2026-11-17).
- **Now.** `shares_san_vanelona_name` (online_play.hpp): a place of the three Skate 3 districts whose name is also one of San
  Vanelona's takes this port's own key, "skate3-native/freeskate_downtown_west" (`free_skate_key`). San Vanelona keeps the Skate 2
  port's key, so Skate 2 port players still meet Community Edition players there. Every other Skate 3 place keeps its retail key.
- **Older builds.** A Community Edition build from before this lists the old key for Downtown NorthWest: its players meet new builds'
  players in San Vanelona's place, not in Downtown NorthWest, until they update.
- Checked: `online_places` / `online_places_retail` in the main checkout (San Vanelona listed) and a new check that runs without the
  Skate 2 world too; full ctest.

## LB + B spectating in free skate (2026-12-14, branch `spectate-lb-b`)

User: "online to spectate it should be lb and b to scroll though and spectate people". HOST (TU3 has no free-skate
spectating). In an online game outside a round LB + B watches the first player that can be watched, again: the next one, in
user id order, wrapping (`skate3/online/spectate_cycle.hpp`); B alone still stops. It takes the same path as Player List >
Spectate (`online_free_watch`). The shortcut was free online: the object dropper and park editor are refused there.

- The combo is read where the frame's pad is built, not in the dropper's block further down: the sim ticks run in between.
  Its B is removed from `pad_state`, `frame_pads` and the test pad until let go, so it is never a bail, get-off-board, menu
  back or "stop watching".
- Not while a screen has the pad (menu, crossbar, chat, lamp editor, debug camera, demo, cutscene), nor in a round: there
  `can_spectate` refuses and LB + B does what it did (the "DROPPER not available" line).
- Nobody to watch: "Nobody to watch right now". Each switch: "Watching <name>: B to stop, LB + B for the next" (replaces a
  "Watching" line still queued or on screen).
- Keyboard: no key of its own; a Keyboard pad in the input config gives LB and B like any pad (as for the dropper).
- Test aid: `--menu-input F:padbtn=LB+B:N`.
- RUN (three hidden clients, local 0.3.7 `skate2-server` with a throwaway key; `--character` a .s3skater, else the dev
  viewer draws and watches nobody): alone "nobody to watch"; then TestC, TestB, TestC (wrap), B stops, LB + B again, B
  stops; notices and views seen in screenshots. Offline `--record --script-input` (LB, then B) with `--menu-open 0` still
  opens the dropper.
- Not checked: a real pad (so not the B reaching the skater on a real press, only the code path and the unit test), a
  running round, an online park, the watched player leaving after a switch, the official server.

## Online Free Roam (2026-12-14, branch `online-free-roam`)

User: "can u get rid of the online bounds on the skate 3 map so u can go anywhere in said district". HOST, Mods > Other,
`online_free_roam` / `--online-free-roam`, default off. One test (`online_free_roaming`, main.cpp): the switch, in an online
game, no round loading or running (`Session::round_busy`, no round host), not a played demo.

- While it holds: the play area is inactive (no static, no send-back, no breadcrumb gate), and Skate Out of Bounds and No
  Invisible Walls, each by its own switch, work as offline.
- Hand-over to a round (`online_roam_hold`): breadcrumbs recorded outside are not gated, so a round loading while the skater is
  out there would have the send-back (and, with Skate Out of Bounds, the ground under them) fire before the round places them.
  Both wait until the round is running and has the skater inside its area; then they apply as ever. In free skate the hold
  clears at once, so switching off outside is the ordinary send-back: once, to the newest breadcrumb still inside (if none is
  left in the 32, the history's fallback, and the existing guard stops after two sends: no loop).
- Other players far away: frame positions are 32-bit at 1/1024 m; streaming follows the local skater (or the watched one).
  Seen live at about 140 m from the arrival spot, both ways. A spot 40 m past the free skate corner nearest the arrival has its
  ground 55 m lower: going off there is an ordinary long fall respawn.
- Test aids: `--menu-input F:put=x;y;z`, `F:where`, `F:freeroam=on|off`.
- RUN (hidden, local 0.3.7 `skate2-server`, throwaway key): off, put outside University Central = sent back; on, stays, no
  static, a second client watching sees the skater there; switched off = sent back once; on again = stays. 1-Up
  (`1up_univ_02`, two clients): round started from outside twice, no send-back and no counted respawn, placed at the start; left
  the round, free roam again. In a turn the area is active; `SKATE3_ONLINE_TEST_OOB=400:bounds` behaved the same with the
  switch on and off.
- Not checked: a real pad, skating out (only the test teleport), Downtown's walls or out-of-bounds ground online, DLC /
  custom / Skate 2 places, the official server.

## Skate 2 places: the turn that never ended (2026-12-15, branch claude/s2-turn-stall-0139cc)

User: a turn on a Skate 2 map "can get stalled at the end of a players run and not switch to the next player leaving everyone
looking at a player with no timer left but infinate time", on a few Skate 2 maps.

- RETAIL (Skate 2 db.big ChallengeCore.bin, the Own the Spot handlers read with the Rust repo's tools/career luadump): in
  `challenge_running`, `timerexpired` ends the turn at once; `wipeout` (the turn player, not a physics teleport) hides the timer,
  removes MainTimerID, sets IsWipedOut; `wipeoutover` of the turn player removes the indicators and changes to `end_turn`.
- Cause: the Skate 2 timer cut (online_challenge.hpp local_frame, 060c0abf) took a removed timer for a run out
  (`party_play::run_timer_ran_out`), so a bail started the cut, and the cut sent `standing_frame` of its first frame every tick
  until the skater was pinned. That frame says "wiping out" forever and never `hom_bail_completed`, so no game posted
  `wipeoutover`: the turn stayed in `challenge_running` with the timer gone. Every `skate2_own` round (all Skate 2 places).
- Fix: during the cut the local skater's facts are live minus what scores (`net::scoreless_frame`: finished air / grind /
  manual / powerslide, ended tricks, gesture, begun or landed line, banked points); the bail's end, teleports and a bailed line's
  end go through. All games run on the sent facts, so they agree on the turn's end. No script timeout added: the rounds are shared
  with the Skate 2 port's players, who would not run it.
- Test: online_net_tests facts() "Skate 2 timer cut" block (the held frames never end the bail; the cut frames do, through
  type 9's FactsCoder; a cut line scores nothing). - RUN (hidden, local 0.3.7 server, throwaway key, a test bail at round tick 1500 in turn 1): before, f_1a_01_ots_pj01_books
  stalled in that turn until the bailing game quit; after, f_1a_01_ots_pj01_books and f_1a_02_ots_wf01_artstructure_ol end the
  turn at @1770 and play 6 turns over 3 rounds to "Challenge Complete!", both games on the same ticks.

## The (Manual) Spot Battles online (2026-12-15, branch manual-maps-online)

User: "if you add a challenge to party play add it to online bro" (about Rock Blocks (Manual), which was Party Play only). Each
Party Play `"<game>~manual"` row (party_play_host.hpp `kManualVariants`: Rock Blocks only since "only do rock blocks the planter
madness and grinds of destiny dont need adding remove those"; research/PARTY_PLAY.md sections 33-34) is an online game too. The
checks below ran with all three; the two removed rows are gone from both Party Play and the online list (not rerun: user "dont
test").

- The list (main.cpp, after the retail bank's games): beside its game, a `ChallengeInfo` named `<game>~manual`, titled
  "#<title> (Manual)", key `challenge_wire_key` = this port's own ("skate3-native/<game>~manual"): Community Edition players only.
  The game's own row is titled "#<title> (Revert)"; its key is unchanged (5d3e61479c93ca9c for Rock Blocks), so older builds still
  meet in it. Log: "ONLINE <game>~manual listed (...)".
- The map (mission_host.hpp `populate_online_map`): a `~manual` row reads its game's record (description, map place) and both rows
  read "<title> (Manual)" / "<title> (Revert)", sorted together. Select Random lists them too.
- The round (online_challenge.hpp `load`): `~manual` loads its game, keeps its own name (PB key, demo label) and sets the manuals rule
  on, as party_play::Host does. The arrival is its game's start (`challenge_start(base_challenge(...))`). The round's start line now
  says the rule ("manuals keep a combo going" / "manuals do not keep").
- Checked (hidden, local 0.3.7 server, HostTest + ClientTest on Industrial): `--online-challenge ots_indu_02_ol~manual`: server
  "game 1 created: type 0 challenge 072098eb2d1f8d2d", both joined game 1, arrival 374.578, 69.590, -40.929 (Rock Blocks' marker,
  slot 1 1.2 m aside), "ONLINE_CHALLENGE started ots_indu_02_ol~manual ... manuals keep a combo going" in both, turns passed
  between the two, demo "spot online|ots_indu_02_ol~manual|Spot Battle|Rock Blocks (Manual)|", PB key
  online|ots_indu_02_ol~manual|Industrial. `ots_indu_02_ol`: key 5d3e61479c93ca9c, "manuals do not keep", demo "... Rock Blocks
  (Revert)|revert". Online Challenge Map (1280x720 shots, Versus > Spot Battle): Grinds of Destiny (Manual) / (Revert), Planter
  Madness (Manual) / (Revert), Rock Blocks (Manual) / (Revert), each pair together in the title order.
- NOT RUN: a real pad, a Move to Challenge onto the Manual row, any run after the two rows were removed.


## Skate 3 DLC games online; manual boxes online (2026-12-16, branch online-dlc-maps)

User: "skate 3 dlc maps are not on online and the map park this that has a manual zone isnt there so idk if any other maps with
manual zones have it set the same".

- **Why the DLC maps were missing (HOST).** main.cpp's online list took only the challenges whose world is dist_university /
  dist_downtown / dist_industrial. RETAIL data (skate3_challenge_lab <db.big> --challenges --dlc <pack>, then --fields
  AvailableOnline): the packs hold 19 online games of the four online types, every one AvailableOnline: Maloof 2010 NYC
  (dist_maloofmoneycupdlc) 1up_mmcn_01, ots_mmcn_01_ol, ots_mmcn_02_ol; The Art Gallery (dist_artgallerydlc) skate_artg_01,
  1up_artg_01, ots_artg_01..04_ol; After Dark (dist_sanitariumdlc) ots_dark_01_ol, ots_dark_02_ol, 1up_dark_01; Danny Way's Mega
  Compound (dlc_dw_megacompound) 1up_dwmc_01, ots_dwmc_01_ol, ots_dwmc_02_ol; Danny Way's park (dist_dannywaydlc) 1up_dwgh_01,
  ots_dwgh_01_ol, hom_dwgh_01_ol, skate_dwgh_01. Their Dominations and Own the Lots are not online types here.
- **Now.** A pack's game (Challenge::source != 0) in another world is listed when this install has that world's map, on the map stem
  its free skate places use (WorldDirectory: the world's stream, lower case: agpark, sanitariumdlc, maloofmoneycupdlc,
  dlc_dw_megacompund), so travel (`world_of` through the DLC free skates) and the session's map match. Keys as the base game's
  (`challenge_wire_key`). The Versus rows come from the catalogue like the base game's, in the type's list by title. Here 15 (Danny
  Way's park has no map here). Log: "ONLINE Skate 3 DLC games: <name> [<stem>] ...". The join prompt names the world.
- **Manual boxes online.** online_challenge.hpp loads the challenge's manual boxes (sm::ChallengeDatabase::manual_boxes; research/
  PARTY_PLAY.md section 35) and tests the local player's tester base against them each tick: inside one, manuals keep the combo
  going, outside, the record's rule (off). Not Rock Blocks' two rows, not custom maps / Skate 1 / Skate 2 games. Log:
  "ONLINE_CHALLENGE @<tick> in a manual box ..." / "... left the manual boxes ...".
- Checked: ctest online_places_retail (The Art Gallery's ots_artg_01_ol is a Spot Battle row beside ots_univ_01_ol, the catalogue
  read with the packs); two hidden clients on the local 0.3.8 server (scratchpad dlc_game_duo.ps1 -Game ots_artg_01_ol, both from
  University via SKATE3_TEST_TELEPORT "300:online:ots_artg_01_ol@0"): both "travelling to DIST_AGPark", game 1 slots 0 / 1,
  arrivals (72.61, 44.82, 62.39) / (71.76, 44.82, 63.24), play area of 4 points from the play pack, "ONLINE_CHALLENGE started
  ots_artg_01_ol ... manuals keep a combo going" (a DLC spot sets no rule), the same seed, four turns on the same ticks on both,
  clean shutdowns.
  Splitter online (dlc_game_duo.ps1 -Game ots_indu_04_ol: both travel to Industrial, game 1, "manuals do not keep"): each client's
  own player "in a manual box: manuals keep a combo going" on its turn, "left the manual boxes: manuals do not keep" as it rolled
  out; three turns in the run's two minutes, clean shutdowns. NOT checked: a real pad holding a manual across a box's edge.

## Select Random: Smokey's Challenges back in a session; Custom Selection (2026-12-16, branch random-custom-select)

User: "add smokeys challenges back to the random map selection, also allow the user to pick out a "custom selection" where your able
to disable specific maps". HOST (retail has no Select Random).

- **Challenge Packs back.** 241fde4d (2026-12-14) left the packs' and custom maps' games out of the host's Select Random while
  others are in the session (a player without them is put out). The packs' games are in again (main.cpp, the "online:random:"
  request): Smokey's Challenges ships with every Community Edition build. Custom maps stay out while others are in the session.
  A player who switched the Custom Challenges mod off (or who lacks another pack) is put out as before 241fde4d.
- **Custom Selection** (pause_menu_host.hpp `register_random_screen`, `RandomPicker`; user, after a first version of nested
  Game Settings pages: "dont do it in the list make a custom UI element try and follow the skate 3 style", then "dont have on or
  off have it glow if its enabled and not if its not"): both popups (Online Challenge Map and Party Play map) get a "Custom
  Selection" row before the count. A opens a card of its own over the popup: the house settings card (`render_settings_grid`,
  the Party Play setup page's and Mods > Other's: the user's card art, the Futura menu font, the game's list colours, the game's
  button pictures), titled with a game and how many of its challenges are enabled ("Skate 3 Session Spots: 24 of 24 Enabled").
  The game's challenges two to a line, sorted by title (case ignored), fifteen tight lines shown (32 UI units a line, half the card's own 62 that holds a value too; user: "make the
  space between rows alot tighter", "they still could be packed tighter on the listing"), scrolling a line at a time. An enabled
  challenge is drawn lit and glowing (the game's cursor look); a disabled one plain, with no On / Off words. The cursor is the
  game's chevrons round its title (SettingsGridCell::marked, new: the retail arrow bitmaps the setup page draws round a value).
- The card's pad (random_picker_input; the pad and --menu-input both reach it before the front end): up / down a line, left /
  right a side, A enable / disable, X the whole game (Enable All while any is disabled, else Disable All), LB / RB the
  previous / next game (button_L_Bumper / button_R_Bumper in the hints), B back to the popup, whose count follows. Games: a
  game, and a kind in a game that has both ("Skate 3 Spot Battles", "Skate 3 Session Spots", "Skate 2", "Challenge Packs").
  (The first version, nested Game Settings pages, showed why a card: the popup draws every row of its page and shrinks to fit
  them, it does not scroll; a page of ~200 rows was a thin bar.)
- A challenge switched off is "map:<key>" in the popup's Off set, kept in local/select-random.txt with the kinds / games
  ("online<TAB>map:ots_dwtn_05_ol"); `online_random_matches` / `party_random_matches` skip it. The last challenge left on stays on
  (a switch, or Disable All, that would leave 0 is refused). Keys: online, the place's row name (MissionHost::OnlineRandomPlace now
  carries its row `title`: the catalogue's, " (Manual)" / " (Revert)" for Rock Blocks' two rows); Party Play, the location's
  challenge id (a challenge listed twice is one row).
- Checked (two hidden games on a local server built from the Rust port's 0.3.8 source, made-up names, both in the district free
  skate, A its host; menu-input online_map, tab_next, Spot Battle, Select Random): with B in the session A's popup lists Challenge
  Packs and offers 193 games; a blind run's Move to Challenge picked cc_s3c_ale_outskirts (Challenge Packs) and moved the session.
  The card: RANDOM_PICKER open (193 challenges, 4 games); A on two Skate 3 Spot Battles, RB to Skate 3 Session Spots, X ("0 of 24"),
  down past the eighth line (the card scrolled to The Ditch), B: the popup read "167 challenges to pick from" (193 - 2 - 24);
  select-random.txt held the 26 "map:" lines (the real file put back). The glow
  look in a later run: enabled challenges lit and glowing, disabled ones plain, the chevrons on the cursor's (a disabled one too);
  X Disable All / Enable All on Skate 3 Session Spots (0, then 24 of 24); the bumpers' hint pictures spaced by their own width
  (render_settings_grid's game_button returns it: they are wider than a button and ran into "Game").
- 2026-12-17 (user: "flip the arrows arround so they point in and add a search bar at the top thats clickable, and lets you type";
  "have a way to save the preset to a name, so the user can make multi presets of random stuff"):
  - The cursor's chevrons point in at its title ("> Bump Riser <"; a marked cell only, a selector's value keeps them pointing out).
  - A search bar across the top of the card (SettingsGrid::search; "Search" in the list's blue while empty). A click on it, Y, or
    Tab opens the menu search's own entry ("Search", the house text entry: typing never happens on the card itself); Enter lists
    every game's challenges whose title has the words ("Search Results: 2 of 3 Enabled", LB / RB idle), X then acts on the
    results; Backspace clears it. Opening Custom Selection starts with no search.
  - The mouse (main.cpp's mods_mouse feed; render_settings_grid records the cells' and the bar's boxes, GridLayout): over a cell
    highlights it, a click acts as A, a click on the bar opens the search, the wheel moves a line a notch.
  - Presets: the popup's "Presets" row (after Custom Selection) opens the same card on the saved presets (RandomPresets: a name ->
    the popup's Off set, kinds / games / "map:" challenges). A loads one (refused when it leaves this type nothing to pick), X
    deletes it, Y saves the current choices under a name typed in the same entry titled "Save Preset As", with the first free
    "Preset N" in it (a pad saves without a keyboard; a name in use is replaced). The preset that matches the current choices
    glows. Each popup (party / online) has its own: local/select-random-presets.txt, "<party|online><TAB><name><TAB>" and a
    "<party|online><TAB><name><TAB><entry>" line for each of its entries.
  - Checked (the same two hidden games): click on the bar -> "Search" entry, type rock, Enter: 3 shown; A on Rock Blocks (Manual);
    Backspace; back, Presets (0 saved), Y, Enter: "Preset 1" saved (1 off) and glowing; a map switched off; Presets: Preset 1 loaded
    (glowing again), X deleted it. The real select-random(-presets).txt put back (the presets file did not exist).
- NOT checked: the Party Play map's Custom Selection in a run (same builder, its keys are the list's challenge ids); a real pad;
  a real mouse (only the scripted pointer).

## Spectate notice: off by default (2026-12-19, branch spectate-notice)

User: "turn off "you are spectating" text by default add it as a config only edit" (the line when spectating starts). HOST.

- `online_watch_notice` (main.cpp, free-skate spectating: Player List > Spectate and LB + B) put "Watching <name>: B to stop,
  LB + B for the next" in the online notices (Player List > Spectate pushed the same line itself). Both now skip it unless
  config.ini has `spectate_notice = on`
  (playtest_config.hpp `spectate_notice`; the shipped file has it `off` with its comment; a file without the key: off). Config only:
  no Mods > Other row, no session override. Spectating itself, B to stop and LB + B are unchanged, and so are the end lines
  ("Stopped watching", "Your round started: no longer watching", "The player you watched is gone", "Nobody to watch right now").

## LB + X: spawn on the player you watch (2026-12-19, branch spectate-spawn)

User: "lb X to spawn on player when on spectate (add the button in the rb menu too, when teleporting take the player out of the
spectate too)". HOST.

- LB + X while spectating someone in an online free skate (`online_free_watch`) puts this game's skater on that player: on its
  board, at his root, facing the way his camera looks (flattened), through the Challenge Map's location teleport
  (`location_teleport`: the AdjustSpawnPosition ground ray, Actor::Teleport). The spectating ends with it. The combo is read
  next to LB + B (a second `SpectateCombo` on X), and its X is kept from the other readers until let go.
- The Player List (the Multiplayer column, RB in the pause menu) lists "Spawn on Player" (action 21) under Spectate for anyone
  who can be spectated; it spawns on him next frame, ending any spectating.
- Refused ("Can't spawn on that player right now") while this game plays a round, or when his frames stopped.
- The Watching line (config.ini `spectate_notice = on`) names LB + X. Test aid: `--menu-input F:padbtn=LB+X:N`.
- RUN (two hidden clients, local 0.3.8 `skate2-server`, `--character` default.s3skater, test names in each run's config.ini):
  HostTest hosts University's free skate at 169.7, 64.0, -199.1; ClientTest joins, spectates him (SKATE3_ONLINE_TEST_SPECTATE),
  is put at 185, 64, -185, then LB + X: "ONLINE spawn on HostTest", ClientTest at 169.72, 64.03, -199.12 (HostTest 169.72, 64.03,
  -199.12).
- Not checked: a real pad, the Player List row picked in the movie (its code path is the action handler's), a moving player
  (spawned where his frame on show has him), an online park.
