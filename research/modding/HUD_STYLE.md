# HUD Style (CE mod `hud-style`, config `hud_style`)

User, 2026-12-09: "insode hud mods add a section to switch between skate 3/2/1 uis, keep the pause menu skate 3 just the HUD".

Game Settings > Mods > HUD Options > HUD Style: one row, **HUD**: Skate 3 (the game's own), Skate 2 or Skate 1. The gameplay HUD is
then that game's own HUD movies, read in place from the player's Skate 2 / Skate 1 game files (the launcher's settings, `config.ini`
`skate2_data` / `skate1_data`; nothing is converted or copied). The pause menu and every other menu stay Skate 3's. A HUD element
the picked game had no movie for stays Skate 3's. Without that game's files the row still picks it, the page says what is missing
and the HUD stays Skate 3's.

## Code

- `assets/hud_style.hpp` / `hud_style.cpp`: the request (game + revision), `hud_game_available` (find_skate2_data /
  find_skate1_data, looked up once), names.
- `modding/src/builtin_mods.cpp` `HudStyle`: the page (HUD row + a status line), storage `game` = skate3 / skate2 / skate1. It is
  one of HUD Options' mods (with HUD Colours and Movable HUD).
- `viewer/examples/pause_menu_host.hpp`:
  - `build()` keeps Skate 3's HUD movies by key (`skate3_hud_movies_`) and calls `build_hud_screens()`, which builds every
    switchable HUD screen (the code that used to sit inline in `build()`).
  - `update_hud_style()` (each `frame()`, `update_for_test()`): a new game from the mod builds the screens again; true when the UI
    texture table grew (the caller uploads it, as Custom Font's atlases).
  - `foreign_fe_movie(game, key)`: a movie of Skate 2's / Skate 1's `data/fe/screens.big` (BIG4, RefPack entries; Skate 1's from
    the disc image), as `load_movie` reads Skate 3's: the game's Futura bindings, Skate 3's strings with Skate 2's and Skate 1's
    after them (build_localization already chains them), its textures appended to the UI table, its imports from the same front
    end. Its source is `[Skate 2] data/fe/...`: Movable HUD and HUD Colours still find the element by the path's end; Custom
    Font's pictures of words (Skate 3's texture ids) skip it.
  - `hud_screen(key, label, make)`: the picked game's movie first; if it is missing or its screen class throws, Skate 3's.
  - The replaced screens are kept (`retired_hud_`) until the host goes: a pointer the frame took before a switch stays good.
- Switchable elements (Skate 3 key = Skate 2's key): trick display (`hud2/trickdisplay2`), centre messages (`hudcentral`), tutorial
  (`hudtutorial`), objective (`hudobjective2`), distance (`huddistance`), leaderboard (`leaderboardhud`, the Party Play / online one
  and the career one), S.K.A.T.E. column (`hudabd`), throw-down letters (`hudthrowmes`), score to beat (`dpo`, both), Hall of Meat
  score (`homscoring`), online voting and event log, 3-2-1 (`hudcountdown`), timer (`hudtimer`), Spot found banner
  (`challenge/spotfound`), KILLED IT / OWNED crests (`challenge/killedit`, `ownthespot`).
- Not switched: the trick analyser and manual meter (Skate 3 only), the now-playing card, the end-of-challenge screens and every
  menu; the demo recording marker and the online name colour box preview stay Skate 3's.

## Skate 2

Skate 3's HUD is Skate 2's carried on: the same `hud2/*` movie names and the same screen controllers (trickdisplay2: ScreenShow,
UpdateMultiplier, UpdateTrickScoring, UpdateLineDisplay, UpdateStance, RefreshTrickName, CurrentTrickModified, ContextTrickDone).
The natives differ a little: Skate 2's trickdisplay2 reads Tricks.GetCurrentSequenceScore / GetFormattedCurrentSequenceScore /
GetLineScore / GetFormatLineScore / IsSketchyLanding (Skate 3 folds them into Tricks.GetGeneralInfo) and
HUDComponents.TrickDisplay_GetFormatDistance; TrickDisplayScreen answers both sets from the same published state.
Skate 2's leaderboardhud asks for Leaderboard_GetNumPlayers / GetLayoutType / GetLeaderboardVariantName one by one (Skate 3:
Leaderboard_GetSetupDataBlock; the eLeaderBoardHUD numbers are the same names, taken as the same values), takes 5 items a player
(its structItems: rank, value, text, highlight, turn; Skate 3 has 8), and Mission.GetIsOnlineMission,
FELanguage.GetLocalizedFormatString; both leaderboard classes answer them. Skate 2's dpo asks for Leaderboard_GetNumPlayers (its high
/ low place) and Game.GetActiveChallengeIconName ("nochallenge"). The other screens (hudcentral, hudtimer, hudcountdown, hudabd,
hudthrowmes, homscoring, voting, event log, spotfound, killedit) ask for natives the classes already answer.
- Event log / chat (2026-12-12; user: "when person switches there hud to skate 1/2 ui on they cant see chat"): Skate 2's
  `hud2/hud_online_eventlog2` constructor (InitAction 0x1ea4) only runs RegisterScreen (ScreenManager.OnLoaded), sets
  OnlineEventHooks.Update and runs Refresh: its Initialise (keeping mcEventLine0..4 in mLogEntries, mScreen._visible = true) is
  left to Skate 2's ScreenManager. Skate 3's constructor calls Initialise itself. The port never called it for Skate 2's movie,
  so Refresh found no lines: the five labels kept their authored empty text and every chat line / notice was blank (only the
  movie's faint backing showed). HudEventLogScreen now calls Initialise, then Refresh, when the controller has no mLogEntries
  after its constructor. Skate 1's HUD keeps Skate 3's event log (no Skate 1 movie for it), so it was never affected.
  `HudEventLogScreen::describe()` (test aid) gives each line's text / shown state; the online chat test
  (SKATE3_ONLINE_TEST_CHAT) prints it.
- Big-trick popups (2026-12-15; user: "when it has like the tricks in a sequence it just says undefined"): Skate 2's
  ContextTrickDone reads `Tricks.TrickDisplay_GetAllTrickData` as [count, then 9 facts an entry: on, kind (0 big trick, 1 context),
  threshold type, achievement, measurement, entity type / group, is entity, objects, context type] and writes the text itself
  (UpdateBigTrickDisplay: `FELanguage.GetLocalizedFormatString(ID_SCORETHRESHOLDTYPE_<type>, 0)` + " " + the value, the type and
  achievement compared with `_global.eScoreThresholdType_*` / `eScoreThreshold_Big|Huge`; UpdateEntityTricks: "#" +
  `GetLocaleText` of "Over:" and the `eContextEntityGroup_*` name). Skate 3's movie takes [count, on, text ...] with the text made by
  the host, and the port gave Skate 2's movie that, so the labels came out "undefined". Now `TrickDisplayInput::context_tricks_skate2`
  (score_feed.hpp) carries the facts and TrickDisplayScreen answers the enums (the port's numbering) and both word natives. Skate 3's
  strings are Skate 2's with the value slot ("Tricks in Sequence {0:d}" / Skate 2 "Tricks in Sequence"): the slot is dropped. The
  movie drops the first character of `TrickDisplay_GetFormatDistance` (Skate 2's '#'), so that answer now starts with '#' ("58.9 ft",
  not "8.9 ft"). Context entries are entity groups ("Over: Pedestrian"; Skate 3's port shows the group name only).
Seen in hidden runs: free skate (ring, x1.5, SWITCH / FAKIE, score panel and LINE), Party Play 1-Up (the leaderboard with its
S.K.A.T.E. letter strips, the throw-down score box, the red turn timer, 3-2-1, centre messages) and S.K.A.T.E. (its column, timer,
leaderboard, "Time Expired").

## Skate 1

Skate 1's HUD is other movies: `hud/hudbase` loads components (`hudComponents/trickdisplay`, `centralhud`, `hud_minimap`) and routes
the game's calls through `_global.HUDHooks` (Skate 1 source `fe/hud/hudmanager.cpp`, `trickdisplaymanager.cpp`; hudbase's
HUDHooks: RefreshTrickDisplay -> TrickDisplay.UpdateDisplay, UpdateStance -> UpdateStance, CloseTrickDisplay -> Show(false),
ActivateTrickScoring -> ActivateTrickScoring). The trick display component is hosted alone, as Skate 3's is: its root `screen`
(new trickdisplay(this)) driven the way TrickDisplayManager drives it, its Update (onEnterFrame) polling the scores, the natives of
Skate 1's TrickDisplayCmdTranslator ("Tricks") answered from the published state.

- APT format: Skate 1's compiler pushes registers through the constant table (`Push [(4, n)]`, const kind 4). The reader had no
  kind 4 (it pushed ""), so every Skate 1 method read `_global` as undefined and did nothing. `AptConstant::Kind::reg` fixes it;
  Skate 2's and Skate 3's movies have no kind-4 constants (they use PushRegister), so their behaviour is unchanged.
- Trick display (TrickDisplayScreen skate1 mode): Show(true / false) when the HUD comes and goes; UpdateDisplay on a new or changed
  trick (GetCurrentTrickMetrics = [#name, switch, fakie, wiped out, new trick]); UpdateStance on a stance change; ActivateTrickScoring
  when a scored sequence ends (Skate 3's published sequence score goes to 0 then, Skate 1 banks with it still up, so the ended score
  is held 1.5 s, its 90-frame show). Line bar = GetLineTimerPoints / GetLineTimerMaxPoints (the published line timer); thresholds
  27 / 50 / 75 % of the capacity (INFERRED from its bar floors); no momentum score; no bail animation (no bail in the published state).
- Timer (HudTimerScreen skate1 mode, hudComponents/timerhud): Show(visible, false); its UpdateTimerHUD polls Mission.GetTimerHUDText
  = [text, whole seconds] (5 .. 0 flash red). Its sounds are not played.
- Not hosted: centralhud (no script of its own: hudbase's ShowCentralMessage etc. drive its clips), Skate 1's leaderboard,
  objective, race and S.K.A.T.E. components: those stay Skate 3's.
- Limits: the film strip's fill uses a clip-depth mask, which the APT renderer does not do (it logs "clip-depth masks are not
  implemented").

## Checks

- `mods_builtin` (tests/rendering/mods_check.cpp, HUD Style block): the page, Right through Skate 2 / Skate 1 / Skate 3, storage,
  the trick display's movie and drawing for each game, a chat line in the event log for each game (2026-12-12), off / on. Skate 2's data is found up the tree; Skate 1's needs SKATE1_DATA
  (else those checks are skipped).
- Hidden runs (notes ce-new-mods\hs_shot.ps1; scratchpad hudstyle\run_pp.ps1): free skate tricks and Party Play 1-Up / S.K.A.T.E.
  with each game's HUD. `SKATE3_HUD_STYLE_TRACE=1` prints a foreign trick display's calls and natives; any native a Skate 2 / 1
  movie asks for that is not answered is logged once as "HUD_STYLE ... asks for ... (not answered)".
