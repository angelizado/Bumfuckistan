# Bug fixes, 2026-11-30 (branch `bugfix-nov30`)

The user's list, one line each ("this session is now bug fixes"):

1. "leave should have a confirm on it"
2. "challenge options needs a new icon (make yourself)"
3. "player character just doenst work"
4. "lods dont work when spectating"
5. "spectating in freeplay doesnt work"
6. "other skate 3 clients audio sounds off"
7. "player can open replay editor while in a challenge"

## 1. Quit Session asks first

Leave Challenge and End Challenge already asked (the No / Yes popup over the crossbar, `PauseMenuHost::confirm_crossbar_row`);
Quit Session ("leave" the online session) left at once, which research/ONLINE.md had kept on purpose because TU3 does (and an
earlier Yes / No with No as the default read as "A does nothing"). Now it asks the same way: "Are you sure you want to leave the
online session?", opening on No, down + A is Yes (main.cpp, `online_action=="QuitSession"`). The test aid
`SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE=1` walks that popup (quit_popup.png).

## 2. Challenge Options icon

The row borrowed Quit Session's icon. It now has its own: `viewer/examples/ce_challenge_options_icon.hpp`, a chequered flag on a
pole over a cog, drawn as a cut-out in the same dark rounded tile the Mods row uses (`ce_mods_icon`: the row's themed accent and
glow show through the symbol; the row sits on the Game Settings label like Mods). `CrossbarScreen::challenge_options_icon`
(`image_override` for the row named ChallengeOptions), built in `PauseMenuHost`. Previewed as a PNG over a plain accent
(Pillow replica of the same geometry); not yet seen inside the crossbar movie itself.

## 7. No replay editor in an online game

The Replay Editor row of the Create tab is already off in the online crossbar, but Back (the PS Select / Xbox Back button, TU3's
FE pre-handler 0x825EB998) opened it from play: `back_replay_refusal` now refuses it in any online game (lobby, free skate, round).
TU3 refuses the same in an online session (MP type 22); the port had not ported that check.

## 4. LODs while spectating

Cause (traced, not run): the stream focus (`viewer.set_stream_focus`, main.cpp "world streaming" block) is always this game's own
skater, which stands waiting at the start while another player is watched. The spectate camera moved the view but the full-detail
cells (5 x 5 block, about 195 m) and the high-resolution textures stayed round the waiting skater, so a watched skater further than
that showed the district proxy (white, low-poly ground). The camera-based LODs (frustum cull, custom-map LOD islands, pedestrians,
shadow cascades) already followed the camera; skater models have no LOD in this port. Fix: `online_spectate_focus` (the watched
puppet's root, set where the spectate camera is) is the stream focus while spectating, with the local skater the fallback the frame
spectating ends. Risk noted: a switch between a local and a far watched skater is a focus jump over 100 m, which
`DebugViewer` answers with one blocking texture load (up to 3 s); it lands on the round's own fade.

## 5. Spectating in free skate

Before: spectating existed only inside a round, and only for a participant (`online_host`'s `view_player`). A free-skater had no
way to watch anyone (the lobby text "A challenge started without you: watching" only meant the puppets were drawn). The Skate 2
Rust port has it as a PC addition (Player List > Spectate, B to stop; `session/online/spectate.rs`); the server already relays
every player's frames, camera, trick HUD and audio record to every member. Now (main.cpp `online_free_watch`):
- Player List: a player's menu has **Spectate** (guest or host) when this game shows his view (`can_spectate`: frames arriving with
  a pose and a camera, and this game is not in a round itself). Any player with frames can be watched, a round's players included,
  so a lobby player can watch a round.
- The camera, trick display, sound and stream focus are the watched player's (the same paths a round's spectating uses:
  `online_is_watched`), this game's skater stands with a foot down (`online_free_pinned`, as a pinned round player).
- Ends on B or Backspace, when he has gone (1.5 s with no view), when this game's own round starts, or when the session ends.
  Notices: "Watching <name>: B to stop" / "Stopped watching".
Not done (the Rust port has them): "Watching: <name>" as a permanent label, hiding a far target behind a fade. LB + B
cycling came 2026-12-14 (research/ONLINE.md "LB + B spectating").

## 6. Other clients' audio

The audit (code only, no listening) found the heard skater still on TU3's NPC rules in places: its wheel type was the opposite of
this game's (TU3 `CSTATEMGR_Player::GetNPCWheelType`: with the same wheels on both games the other skater rolled on the other
grain set and landed on the other cue set), and a watched skater still got the non-local bail and relative-speed inputs.
Fix (`BoardRollingAudio::remote_physics` / `remote_write_inputs`, main.cpp's remote landing and flip frames): the heard skater
uses the sender's own wheel type (`RemoteBoardAudioFrame::wheel_soft`, its record's wheel_hardness between 0 and 0.5; 0 = not sent,
the default hard); a watched skater (local in TU3's SetLocalIndex terms) writes 0 for inputs 11 / 13 like the local board.
`SKATE3_REMOTE_RETAIL_FILTER=1` gives all of it back (the NPC wheel type too). Still open from the audit, in the order of its
ranking: whole sound families are local-only for the remote (wheel-surface seams / cracks, AEMS rolling on surfaces 7, 8, 10..13,
foot-drag, board / body impacts), the flip whoosh runs on a private mixer, and reverb / ambience follow the local skater while
watching. The user's ear has the last word on whether the wheel-type change is the "off".

## Video of the fixes (2026-11-30, "Do a video showing this fixes")

Recorded with `SKATE3_CAPTURE_VIDEO` (hidden, muted, no pad) against a local `skate2-server`; clips of items 1, 2, 5 and 7, title cards
for 3, 4 and 6. Seen live in those runs: Quit Session's No / Yes popup (No default, A on No stays, Down + A leaves), the Challenge Options
icon in the real crossbar, Player List > Spectate (the host's menu lists Kick, Make Host, Spectate; the camera, name label and trick
display "Ollie" became the rider's, B on the pad ended it: "ONLINE spectate (free skate): ended (Stopped watching)"), and
"BACK_REPLAY refused: online game" for Back in an online free skate (offline the same press opens the Replay Editor, 179 recorded frames).
Test hook added for this: `--menu-input "F:padbtn=<A|B|X|Y|BACK|START|LB|RB>[:frames]"` holds a pad button as if a pad pressed it
(the pause host's Back / Start / A / B and spectating's B); a hidden run has no controller, so nothing else can press them.
Not recorded: a skater far from the watcher's start (item 4), two Custom Cosmetics clients (item 3), sound (item 6).

## F10 saves a challenge's whole last run (2026-11-30, "not really a bug but you can work on it")

The user: "the demo thing if your in a challenge either online or party play and you click f10 after its your round make it save the full
last run instead of saving the flashback length". F10 saved the last two minutes of the run's history; in a challenge it now saves this
player's last run, whatever its length (`replay/demo/include/skate3/replay/challenge_run.hpp`, test `challenge_run_tests`; main.cpp F10
block and `demo_recorded_tick`; docs/DEMOS.md "Record"; research/DEMO_FILES.md "F10 IN A CHALLENGE").
- A run = a stretch of ticks with the same player on the turn: Party Play `party->shown()` (a run a turn), online
  `online_host->view_player()==local()` (a round everyone skates at once is one run). < 2 s is no run; a run < 10 s old does not replace an
  earlier one as "the last" (Party Play passes the turn on the moment a round ends); kept while the challenge goes on and 20 s after.
- Party Play had no history at all ("Demos record in Free Skate"): `history_allowed` no longer needs an empty `party_play_arg`, and every
  Party Play clip is tainted "Party Play" (unverifiable; it plays in the Replay Editor from its recorded frames). F9 works there too.
- The recorder's capacity grows to hold the run's frames (steps of 10 s, five-minute cap); all the run's inputs are kept whatever its length.
- Checked in hidden runs: Party Play S.K.A.T.E. (Industrial, two pros, flick every 120 ticks): F10 241 ticks into the next player's turn saved
  the round that had just ended (2050 to 3519), F10 well into a turn saved that turn up to now (3516 to 4668); online S.K.A.T.E. on a local
  server, two clients: F10 during the other player's turn saved this game's last turn (4229 to 5646, 23 s) not two minutes. Not opened in
  the Replay Editor (Load Demo) afterwards. A test hook was needed for the pad: `--menu-input "F:padbtn=BACK:3"` (see the video section).

### F10 follow-up (2026-11-30, "saving a demo in a run online should say saved your last run not saved xx seconds also it just didnt save a demo for me?")

- The notice is now "Saved your last run" (the clip's length is no longer in it); F10 outside a run keeps "Saved the last 2 min 0 s".
- The user's log (`gamedata\last_run.log` of the test folder): one online solo round, F10 saved `SanVanelona-...-run.s3demo` (50 s of a 1 min 55 s
  game, it loaded in the Replay Editor: 3014 frames). Then a two-player game (driifty joined, turns 36430 .. 45382): the challenge-run
  tracker followed the turns (`DEMO challenge run: ... actor 0 -> -2`) but NO F10 line, no `DEMO track`, no `DEMO not saved`: the F10
  block never saw the key (history was on; every other outcome logs). So the press was lost between the keyboard and the block.
  NOT reproduced: posting WM_SYSKEYDOWN / WM_SYSKEYUP for F10 to a hidden run's window pressed it fine every time (old exe too).
  Likely causes, both closed now: (1) F10 is a system key: its WM_SYSKEYDOWN / UP went on to DefWindowProc (the window's menu key), which
  can keep the key-up and leave `down_[F10]` true, after which `pressed_` (set only when the key was up) never fired again; plain F10 is now
  swallowed by the window procedure; (2) `key_pressed` lasts one pump(): a frame that skips the F9 / F10 block, or a second pump, loses the
  press. F9 / F10 now read `DebugViewer::take_key_press` (`Win32Window::latched_`: set by every non-repeat key-down, kept until taken, cleared
  when the window loses focus).
- LENGTH (user, same day: "should only save the length of the run, atm it saves the last like 50 s when the run was 35"): a run began when
  the challenge started (`actor -1 -> 0`), so it held the intro scene, "Round 1" and the 3-2-1 (about 15 s before a 35 s Spot Battle round;
  and with infinite rounds it ran on into the next intro). Now `actor` is 0 only while the skater is FREE: the scripts pin it through the
  intro (`pin_player`, log `ONLINE_CHALLENGE local skater pinned / unpinned`; Party Play: `party->pinned()`), and it ends when the round's
  timer runs out (the timer HUD counting -> not: `run_timer_counting`; a Spot Battle also ends when the spot is owned, before the timer) or
  the skater is pinned again. `ChallengeRun` joins a run the skater leaves and returns to within five seconds (a respawn may pin it for a
  moment) and has tests for the intro, the respawn and a long gap. Checked in a hidden solo Spot Battle (`ots_univ_01_ol`, local
  skate2-server, `--online-start-alone --script-realtime`): runs 1058 -> 1860, 2342 -> 3243, 3725 -> 4380 (the timer's 15 s, or less when
  the spot was owned); F10 in the gap after round three saved 3725 to 4380 (10 s), not the whole stretch since the challenge began.
  Not checked: S.K.A.T.E. / other types with these boundaries, Party Play.
- Diagnostic: every F9 / F10 press logs `DEMO F10 pressed: history on|OFF, N ticks` (and "a demo is playing" / "a scene is open"), so a
  press that saved nothing says why. If it happens again, send last_run.log.
- Checked: a hidden run, F10 posted three times through the window procedure at 8 s: three saves (`DEMO F10 pressed` x3, three `.s3demo`).

## Game Settings > Mods > Other (2026-11-30, "make the toggles ... togglable in game" and "add a setting for levels of msaa")

The user: "can we make the toggles like online speed, fps cap, v10 bounce and any other game altering shi togglable in game instead of
having to leave game put in the mods section under other. add a setting for levels of msaa so it can be turned off and shit".
- `ModManager::set_other_rows(rows)` (modding/): one more entry, "Other", after the last mod in Game Settings > Mods, opening a page of
  the rows main.cpp builds (`other_settings.hpp`: `toggle_row` / `choice_row`, the value lists and labels; test `other_settings_tests`).
  main.cpp's block before `mod_manager.load_all()` wires each row to the running game, to config.ini (`playtest_config::save_setting`,
  the same keys the file always had; a file without the key gets it above its first section) and to `g_session_config`.
- Why `g_session_config`: every map travel runs `run_viewer` again and parses the arguments again, so a value changed in the game has to
  win over config.ini / the command line for the maps that follow, as `g_session_exposure_ev` / `g_session_mods` already do (it also
  covers a launch with no config.ini). It is applied right after the argument loop, before anything reads the variables.
- Rows: Frame Rate Cap (`max_fps`; `DebugViewer::set_max_frame_rate`, Off = 0 = no cap; a hand-edited value such as 75 joins the list),
  Online Speed, 1.0 Bounce Pop (ignored while a demo plays, as F5), Barrier Break, Brightness (`exposure_ev`, the Up / Down grid),
  Button Prompts (Automatic / Xbox / PlayStation; the PlayStation art loads with a map when the launch started on Xbox) act at once.
  Anti-Aliasing (`msaa`), World Objects, Living World, Speed Wobble, Speed Camera Shake are read when a map loads and say "(next map)".
- Anti-Aliasing: a scene's MSAA is baked into the renderer's render targets and ~30 scene pipelines (`rasterizationSamples`), and the
  renderer is CARRIED from map to map (`carried_renderer`), so changing the level while a renderer runs would mean rebuilding all of
  them. Instead the next map builds a new renderer: right after the argument loop `DebugViewer::renderer_has_msaa(carried, wanted)`
  (the renderer's `effective_msaa(request) == msaa_samples()`, so a request the GPU cannot give does not rebuild every map) decides
  whether the carried renderer is dropped (`carried_renderer.reset()`; the window stays, a fresh VulkanRenderer is made on it, the loading
  screen uploads its UI again as for a first start). The levels listed are Off and 2x / 4x / 8x up to what the GPU takes for colour and
  depth (`VulkanRenderer::max_msaa_samples`, from `framebufferColorSampleCounts & framebufferDepthSampleCounts`). `msaa = off|2|4|8|16`
  in config.ini (default 4); `--msaa N` / `--no-aa` on the command line win over the file, not over a change made in the game.
- Layout (user, same day: "list em as row of 2" / "two sides per line but then have a faint like line between em"): the retail list is
  one column from the options movie, so the page is a host-drawn grid. `HostSettingsScreen::columns = 2` (host_settings.hpp) makes
  `OptionsScreen` skip the movie's list (`grid_screen()`), run its own cursor (`grid_input`: up / down / left / right over the cells,
  A = next value, X = previous value, B = the screen's own back; sounds are the list's left / right cues) and expose `grid()`; the
  host draws it (`PauseMenuHost::render_options_grid` in pause_menu_host.hpp: cream frame, dark body, Futura menu font, blue text, the
  cursor's cell in the game's own list style (user: "dont glow like a box round it glow the text so if its 2 lines glow each line
  individually"; "for things that have different options ... do it as the arrows that the game uses"): the cursor's text bright (193, 225, 254)
  and each line (name, value) glows on its own (the letters drawn again in three faint rings of 8, 1.5 / 3 / 4.6 px, blue), no box or
  highlight behind (the game's "Futura Glow" face is a thin outline set for the overprint, not a soft halo, so it was not used); the other text dim blue (56, 85, 112), values (15, 70, 112) / selected (55, 165, 255): all read off the game's
  Mods / Game Settings screenshots; text sizes match the list's (title 26.5, value 21.5 in the 720-high space). A setting that steps through
  values shows the game's chevrons round its value while the cursor is on it (the movie's own are vector shapes, not textures: drawn as two
  slanted bars with a halo, 9 x 16 px, the value's blue). Controls follow the game's lists: left / right change the value, up / down walk
  the cells (left column, then right), A steps to the next value, B back; the cells are in COLUMN order (the first six down the left, the
  rest down the right: instant settings left, anti-aliasing and the next-map ones right). ONE faint vertical line between the sides (the user: "I said one vertical divider": no horizontal rules), and the game's own A / X / B
  button pictures at the bottom (`fe_images` "button_A.Texture" ..., cut to their drawn pixels; the PlayStation set when the pad shown is one;
  flat discs only if a picture is missing; the user: "the game already had button textures"). There are
  TWO OptionsScreen instances ("GameSettings" = options_, "Mods" = mods_): the host asks both. The retail card is a composite of ~20 small
  slice textures (not one image), so a flat-quad copy was only an approximation: the user took the empty card (below) and drew a wide one
  (2000 x 1301: torn-edge title band on top, dark body, cream footer). It is `assets/art/other_panel/other_panel.png` (outer corners made
  transparent), embedded by cmake/embed_files.cmake into generated/other_panel_art.cpp (`other_panel_file()`, other_panel_art.hpp), decoded
  from memory (`assets::decode_image_memory`, WIC) and added to the host's UI textures (`other_panel_`). `render_options_grid` draws it as
  three bands across the width (top 0..150 and bottom 1180..1301 of the art keep their size, the middle stretches to the rows; 820 px
  wide in the 720-high UI space); without the texture the flat-quad card is the fallback (log `OTHER_PANEL art did not load`).
  Feedback kept in memory: when a menu cannot be matched to the game's art, send the user the images to edit (send-images-when-menu-cant-match).
- Test aids added: `SKATE3_TEST_BLANK_MODS=<rows>` (modding/: the Mods list with N blank rows and no title: the card's art with nothing on
  it) and `SKATE3_DUMP_UI_TEXTURES=<folder>` (pause_menu_host.hpp: the UI textures on screen while the Mods screen is open, PNG by slot and
  fe key). The user asked for the empty card to edit: `local/ui-art/mods_panel_empty_4k.png` (906x1326, a 4K capture cropped, the first
  row's glow healed from a second capture with the cursor lower) and `_1x.png`. A bigger panel made from it can replace the flat quads.
  (2026-12-15, user: "remove these stars and send me the bg and ill edit it", "remove this lighter bar too where the stars normally
  sit") The dump also runs on Edit Skaters (`--menu-screen MyCareerTeam`; every 60 frames up to 400), and
  `SKATE3_HIDE_UI_TEXTURES=<a,b,...>` leaves out the menus' triangles whose texture name holds one of them ("none": the untextured
  fills). The Edit Skaters card's art (team_management.swf): its body, cream and the lighter bar under the menu are untextured
  fills, the stars `team_management_textures 47` (one star drawn several times). Sent: the card from a 4K capture with
  `team_management_textures,futura,button_,menu_part_glow,portrait` hidden, the bar (rows 1410 to the torn edge, +5.7 / +7.3 / +8.1
  over the body) and the four team-slot fills (-4.1 / -5.0 / -5.5) put back to the body colour, outer corners transparent (2181 x
  1506; side-session notes `edit-skaters-card-bg-4k.png`). Not yet used in game: waiting for the user's edit.
- Left out on purpose: Discord status (started once per process), input delay and pad poll rate (`[dev]` test settings), the debug camera,
  the startup sequence, online name / server / challenge, folders and Blender (not game-altering switches), and the speed wobble's start
  speed (`speed_wobble_start`, a second wobble knob; still in config.ini).

## Wrapped rows in the Online Challenge Map (2026-11-30, "the wordwrap you did is half assed you can select the next line down of the wrap")

The Sessions tab wraps a long row over the next rows (mission_host.hpp `wrap_row_text`, the later lines are text-only Items with
`selectable = false`), but the retail list script only skips HEADER rows, so up / down still put the cursor on a later line. Fix:
`ChallengeMapModel::Item::continuation` (set for those lines) and, in `ChallengeMapScreen::input` for up / down, after the movie's
`UpdateInput`: while the cursor is on a continuation line, press the same key again (a wrapped row is one row); at the end of the
listing come back the other way; a listing of nothing but such lines ("No sessions right now ...") has nothing to select, so one press
the other way undoes the movie's step. Checked in a hidden run on the empty Sessions tab (`--menu-input "100:online_map,160:tab_next,
220:tab_next,..."` with down / up presses: the cursor stays on the first line; before the fix it walked down the three lines). Not
checked with real sessions in the list (needs a server game with a long name): the same code, a row's own line stays the target.

## HUD Colours: the SWITCH / FAKIE word and the option arrows (2026-11-30, "driftys recolor mod, it's missing UI elements like the fakie and switch text plus those arrows")

Drifty's HUD Colours mod (`assets/src/apt_renderer.cpp`, `AptPlayer::emit`, `PaletteLayer`) only tinted FONT text (text swatch) and clips on
the accent / glow layers; every other authored bitmap stayed retail blue. Found with `tests/rendering/hud_colour_dump` (now also walks the
stance word, and writes the textures of the stance word and of the option arrows when `SKATE3_DUMP_UI_TEXTURES=<folder>` is set):
- the stance word is `root.mcSwitch.mcTextSwitch` in trickdisplay2: a 32x64 light-blue bitmap of the word (+ a 64x64 arc) with a dark-blue
  outline; the arrows are `mArrowleft` / `mArrowright` on every row with options (Video Settings ...): a 16x16 blue chevron bitmap (93,176,253)
  plus glow blobs that were already on the glow layer.
- Fix: both subtrees go on the ACCENT layer (the glow swatch, hue swap with `always`, authored opacity), like the multiplier badge the word
  sits beside and the rows' own glow. White art stays white (no chroma). Retail (-1) leaves them as authored.
- Follow-up the same day (user's screenshots of Edit Skater: Trucks / Wheels sliders still blue, and the Edit Style gestures' right arrow blue
  next to a red left one): the instance-name match was case-sensitive and the Edit Style rows (controls/highlight_category) place
  `mArrowRight` where the Options rows place `mArrowright`; matching is without case now (`same_name_nocase`, as `AptInstance::child` does).
  The slider's segments are `mNotchHolder.barN` in controls/highlight_slider.apt (solid fills 9FD2FF selected / 22435C filled / 303744
  empty + a 0E6078 bitmap glow): `mNotchHolder` is on the accent layer too (Audio Settings sliders, Edit Skater's Trucks / Wheels). The
  old test line "slider artwork keeps its authored colour" (22435C) now says they turn a dark cyan. Found with a new test aid,
  `SKATE3_APT_TRACE=1` (main.cpp): from each `--menu-input` `shot=` on, the movie shapes / texts drawn are listed once as `APT_TRACE ...`
  (colour, texture, instance path, movie); recipe: `--scene-picker --cas`, menu-input `230:down,236:down,260:select` = Edit Style, three
  downs = Trucks. The white arrows beside the D-pad icons of the gesture rows are the D-pad's own pictures (neutral), left as they are.
- Mods > Other (host-drawn, `render_options_grid`) follows the palette as well: text = text swatch, the per-line halo and the chevrons =
  glow swatch, glow strength scales the halo. Checked in a hidden run with Red text / Cyan glow (red text, cyan halo and chevrons).
- Checks: `skate3_hud_colour_check` (needs the game files; run by hand) gained "the option arrows use the glow swatch at authored opacity",
  "the SWITCH / FAKIE word takes the glow swatch ...", and fails on the arrows without the fix (verified by disabling the rule).
- RELATED BUG FOUND: the score feed published stance flags `{sw, sw || fk, ...}` from the doc's truth table, but run in the port the movie's
  own `UpdateStance` gives: (A,B,C) = (1,0,0) SWITCH, (0,1,0) FAKIE, (1,0,1) FAKIE, (0,1,1) SWITCH, (1,1,_) and (0,0,_) nothing. So riding
  switch (1,1) showed NOTHING and only FAKIE ever showed. `tools/deck_viewer/score_feed.hpp` (both feeds) now publishes `{sw, fk, false,
  false}`; `hud_colour_check` asserts each word and "both / none = nothing". research/TRICKDISPLAY2_HUD.md's UpdateStance table was
  wrong (it had the `A && B` and `A && !B` branches swapped): corrected there. Not checked in play (a real switch ride): needs a run.

## HUD Colours: the online / Party Play / Hall of Meat HUD and the replay editor; hex codes (2026-12-06, "some ui elements missing from recolor, mostly the online shi, replay editor ... also the hall of meat screen ... allow the user to pick the hex code if they click it instead of picking presets")

The user's two screenshots (the replay editor over Fun Track, Party Play Fun Track's Session Spot HUD) were taken with the TEXT swatch on
White and the GLOW on Red: the replay text came out neutral 242,242,242 = retail cream F3EDD2 through the text rule (max(c) x White),
not unrecoloured. So "the colour" = the glow swatch, and what stayed blue is authored ARTWORK, which the text / glow / accent rules never
reached. Found with `tests/rendering/hud_colour_dump` (now also dumps the party leaderboard with and without teams, the bail score, the
vote, the event log, the 3-2-1, the score to beat, the S.K.A.T.E. letters and trick list, the spot banner; each bitmap's mean texel
colour, "BLUE" when ui.frag's blue family) and `SKATE3_APT_TRACE=1` game runs (the replay editor):
- hud2/leaderboardhud: mHolder (132D4A / 153252 / 28425A, the dark panel) and mBacker (7FADDE / 92C0EB, the light frame) bitmaps;
  tintBox (the rows' tint, white x black a0.2), mTurn (yellow F3D95C) not blue.
- hud2/homscoring (the bail score card): mScore.mThrasher_bg bitmaps, one with vertex colour B6EAFE over white, one 96BBE4.
- hud2/dpo (score to beat / Session Spot's score, the "Score 0 / 0" box): mDPO.mPrimary bitmaps 709AD0 / 86B4D9.
- replay2/replay_editor3 (Skate.Create; 2 without it): mReplay.mBottomLine solid 3B4E66 (the bottom bar), the button chips
  (mcPlay, mcRewind, ... slots 529 / 530 under every chip), mPlayhead; the camera list mEffects (Default / Follow / Tripod / Free cam)
  matches the timeline's camera bands (EditorScreen::custom_control: yellow follow, blue tripod, green free, grey game).
- The menus' panels are neutral (the Options panel 1B1F22 / 24292D / 252A2E, cream FEEAC0), so they were never the problem.
Fix (`assets/src/apt_renderer.cpp`): `PaletteLayer::theme`, the start layer of the movies in `kThemeMovies` (leaderboardhud, homscoring,
dpo, hudabd, hudthrowmes, hudonlinevoting, hud_online_eventlog2, hudcountdown, challenge/spotfound, challenge/throwdownresults,
partyplay/partyplay_start, online/friends, replay2/replay_editor2 / 3) while the glow swatch is set. Theme art gets
`ui_recolour | ui_recolour_glow` without `always`: only blue-family colours are swapped (lo + chroma x glow), so neutral art, the yellow
turn marker, player / team colours and button pictures keep theirs. Text in those movies keeps the text rule; a host picture
(image_override) is never swapped; `tintBox` and `mEffects` subtrees stay authored (team tint, camera colours). Glow at Retail: no change.
Not checked: replay_help / replay_help2 (not in the list: unknown art, a controller picture would turn), the S.K.A.T.E. letters' art
(nothing drawn in the dump), throwdownresults / partyplay_start / friends (in the list by folder, not traced).
2026-12-08 (user: HUD Colours with the music display, "the media overlay"): `main/chyron` (the now-playing card: navy panel, light-blue
rim; the tan EA logo is not blue, and the Media Controls album cover is host art drawn through `AptHost::shape_override`, before any
tint) and `hud2/hudphonelist` (the LB quick menu with the Media Controls rows: the same navy panel and rim; its button glyphs keep their
colours, the blue PlayStation Cross included) joined `kThemeMovies`. Captures (hidden, text Yellow / glow Red, the fake SMTC session):
card, Windows-track popup with its cover and quick menu take the red; retail colours unchanged. The pause menu's Music Player screen
(musicplayer/musicplayertest: light-blue tab outlines) is NOT in the list (tried, then left out: not asked for).
Check: tests/rendering/hud_colour_check.cpp "the now-playing card's artwork takes the glow swatch" (an executable, not in ctest).

Hex codes (`modding/src/builtin_mods.cpp` HudColours): A on HUD Text Colour / HUD Glow Colour opens the text entry popup (the typed-row
framework, `HostSettingRow::typed`) with the colour's code ("#" for Retail); #RRGGBB, RRGGBB, #RGB or RGB in any case; a code equal to a
swatch's colour picks that swatch; an empty entry is Retail; anything else is refused (logged). Left / Right still step the swatches (from
a typed colour: from its nearest swatch). Storage: "text" / "glow" = the swatch number, 0 = typed, the code in "text_hex" / "glow_hex"
(an older build reads 0 as Retail). `OptionsScreen` (pause_submenus.cpp): a typed row that also has `change` takes left / right (before,
typed rows ignored them; the other typed rows have no `change`, unchanged).
Checked: `skate3_hud_colour_check` (by hand: the leaderboard's frame takes the theme flags, Retail glow leaves it, the yellow turn marker
and the text rule kept), `mods_builtin` (A on HUD Text Colour opens the entry with #FFFFFF; #12ab9f is applied and saved as text 0 +
text_hex #12AB9F; letters that are not hex are refused; Right from it steps Teal -> Cyan and drops the code; #FFF is the White swatch),
ctest -E world_query_candidate 244/244. Hidden runs (White text / Red glow, the user's screenshots' setting): the replay editor's chips,
bottom bar and playhead red, its text white, the A / X / B pictures as they are; Party Play Fun Track (Session Spot; Better Party
Play's Press A to Start off for the run: A presses do not reach the ready screen in a hidden run) leaderboard and Score box red, the
player's yellow row kept; free skate Hall of Meat (SKATE3_TEST_HOM_MODE, `0 launch 2 90 22`, --physical-skater) the THRASHER card red
where Retail glow leaves it light blue. Not seen in a run: the vote, the event log, the S.K.A.T.E. panels, online sessions.
Test-run trap (scratchpad script, not the game): a PowerShell `-Store` parameter and a `$store` path variable are the SAME variable
(names ignore case): the script wrote the file's own path into storage.txt, so those runs read no HUD settings.

## A challenge's start sets the session marker (2026-12-01, "challenges dont set marker on spawn, including online")

TU3 (RECOVERED): TeleportPlayerNow sets a forced session marker when the RepositionAI's `repositionMarker` is set; Lua
`SessionMarker.SetSessionMarker` / `ClearSessionMarker` set / clear it the same way; CompleteChallenge clears it. HOST rule (the user,
2026-12-01): every challenge spawn sets the marker, so Y-back goes to the start of the line.
- `online_challenge.hpp` / `party_play_host.hpp`: `teleport_player(..., reposition_marker)` and the round-start moves (the Skate 3 and the
  Skate 2 move lambdas; Party Play's `set_active_player`) raise `marker_spawn_request_`; `session_marker(set)` raises set / clear requests;
  `take_marker_spawn/set/clear()` hand them to main.cpp once.
- `main.cpp` marker step: a career mission's accept (`challenge_start_mark`) or a round's request waits 3 frames (the skater settled on the
  spawn), then places the marker as a forced set (no Y-back with it). A marker the round placed is `marker_from_round`; the round's end
  (CompleteChallenge) clears it. The 2026-11-29 rule stays: in an online / Party Play round the player cannot set a marker, and Y-back
  only works on the marker the round set.
- Checked: hidden solo Spot Battle on a local skate2-server (`ots_univ_01_ol`): "MARKER the online round's start asked for", then
  "placed at -268.15,196.165,-740.338 (on board)" at every round start, "the round's marker cleared: the round ended (CompleteChallenge)".
  NOT run: Party Play and a career mission (same code path, different callers).

## Confirmation menus act at once (2026-12-01, "the interaction of the leave menu should be able to be interacted with instantly")

The Leave / Quit Session / End Challenge confirmations (and every other No / Yes or option popup: `assets::ChoicePopup`, the ParkPopup
over the crossbar, Party Play's end popups, the boot warnings, Call Skater / Swap Skater limits) ignored A / B / up / down until the
popup movie's intro had called `Game.IntroComplete` (`RetailScreen::ready`). Now `ChoicePopup` sets `waits_for_intro_ = false`: A / B act
on the open frame; up / down during the intro move the option at once and are replayed to the movie's picker (`pending_moves_`,
`ChoicePopup::update`) once it is up, so the highlight shows the option A picks; the picker's own start-up `OnMenuHilight` does not undo a
move made before it. Rule written down for every session: AGENTS.md "Project rules" and PROJECT_MEMORY.md "Confirmation menus".
- The boot's autosave warning is a ChoicePopup too: it now ignores the A that took Press Start in the same pass (`b.ms>0.`), so the
  warning still shows on every boot.
- Test aid: `SKATE3_ONLINE_TEST_LEAVE_AT_ONCE=1` (with `SKATE3_ONLINE_TEST_LEAVE=<round tick>`) answers down + A on the confirmation's
  first frame; `=2` presses only down there, then shoots the popup 40 frames on and answers A. A mods_check unit test was tried and
  dropped: opening the pause crossbar in that test host fails ("ActionScript call depth exceeded") before any popup.
- Checked (hidden solo Spot Battle, local skate2-server, `build\game` Release): `=1` "down + A on the confirmation's first frame (402)",
  then "ONLINE left the challenge for the lobby" and the lobby on screen; `=2` the popup shot shows Yes lit (the early down replayed to
  the picker), then A left the challenge. NOT run: the boot sequence by hand, Party Play's end popups, the park editor's popups.
- Follow-up (2026-12-01 later, user with a screenshot of the online pause menu: "it takes the input but it doesnt like update the UI to
  say yes but it has it selected make it change immidiatly too also when like canceling the quit overlay it removes the darkening thing"):
  - The highlight waited for the movie's intro (the replay ran at IntroComplete). `ChoicePopup::update` now runs the intro to
    IntroComplete on the popup's first update, as Edit Skater's ConfirmPopup does (retail shows the popup whole on its first frame), so
    the picker is up on the first frame drawn and an early move is replayed in that same update.
  - Quit Session still closed the crossbar when chosen (from before it asked): its confirmation then opened as a screen of its own and
    No / B brought the crossbar back without its dark blur. It is now one of the rows that ask over the crossbar (PauseFrontEnd::input,
    with Leave / End Challenge): the crossbar and its blur stay under the popup.
  - Test aids: `SKATE3_ONLINE_TEST_LEAVE_AT_ONCE=2` also shoots the frame after the early down (leave_popup_first.png);
    `SKATE3_ONLINE_TEST_QUIT_CANCEL=1` (with SKATE3_ONLINE_TEST_QUIT_AFTER_LEAVE=1) answers Quit Session's confirmation with B and shoots
    the menu before (quit_row.png) and after (quit_cancelled.png).

## Pictures without the custom renderer (2026-12-01, "rendering a preview should turn off the custom renderer same with the edit skater photo")

"The custom renderer" = the Graphics Overhaul (its lighting, sky, lamps, skin scatter, fog, reflections). Two kinds of picture:
- The Edit Skater card photo and the Cosmetic Builder's Edit Skater pictures (`--cosmetic-thumbnail`) are drawn off screen through
  `DebugViewer::PhotoFrame`. That draw now holds a `render::GameRendererScope` (render/host_sky.hpp): while it lives `host_lighting()`
  is the defaults (the water reflection's size kept), `host_lamps()` is none and `host_performance_mode()` is false, whatever the mods
  published (kept, back on the next frame). The draw runs on the viewer's thread with the render thread joined. A frame feature variant
  the picture needs that is not compiled draws with the base pipelines (all features, branched), so nothing waits.
- The Cosmetic Builder's turning previews (`--cosmetic-preview`) capture the set's own frames: their runs now start with
  `--mod graphics-overhaul=off --mod skater-trail=off --performance-mode off` after the playtest's `--config`, so config.ini's [mods]
  is overridden for that run only (the launcher's word is not saved; the player's settings stay).

## Cosmetic Builder: a female item showed the default male skater (2026-12-01, "the edit skater/ preview doesnt work if its a female peice of clothing")

Reproduced with the test folder's build and the `ce_women` pack's Pleated Mini (hidden `--cosmetic-preview`): the pictures showed the
default male skater in his own clothes. Edit Skater's entry submits a live build of the skater it opens with (revision 0); the
Cosmetic Builder dresses a new skater of the item's gender on the next frame (revision 1). A female item is the other gender, so the set
reloads with her at once (built synchronously, "CAS showing revision 1 (gender: the set reloads)"), and the entry's revision-0 build,
still running, then landed in the reloaded set: "CAS showing revision 0 in place" put the male default back. In play the entry's build
is long done before anyone changes gender. Fix (main.cpp CAS block): `cas_reload_revision` = the revision a gender reload put on show; a
live build of an older revision is dropped ("CAS dropped revision N: built before the set reloaded with revision M").

## Closing the game hung (2026-12-01, "the game when closing just freezes, make sure the game actually handles its closes so it doesnt just hang when you click close")

Evidence: Windows' Application log has "skate 3.exe stopped interacting with Windows and was closed" (event 1002) at 17:48, 18:46,
19:29 and 19:40 today (and on 28 and 30 Nov). The playtest's last_run.log ends with "SHUTDOWN clean" followed, many seconds later, by a
frame feature variant's compile finishing (`MAP_VARIANT off=0x170 workers=2`: 27 / 44 / 46 s per pipeline in the driver) and the
pipeline cache save. The renderer's teardown (`destroy_visual_map` -> `drop_map_variants`, and `~Impl`'s start-up compile) waits for a
compile still running on its worker threads, with the window still on screen and no messages pumped: "not responding". A close during
the first load (a cold cache's ~70 s start-up compile) also threw "Window closed while loading" and ended as an ERROR, exit 1: the
playtest's "The game closed with an error" box.
Fix (render/game_closing.hpp):
- The player's close (WM_CLOSE not from `Win32Window::close()`) hides the window at once and arms a watchdog: anything still holding
  the process 30 s later is ended (TerminateProcess, exit 0), held while the game shows its own message box after the run.
- Any close marks the game as closing: a `VulkanRenderer` destroyed then with a map pipeline compile still running (the start-up
  compile, a variant, a given-up load's per-map compile, now kept in `load_compile_left`) is kept for the process's end instead of waiting
  ("SHUTDOWN renderer kept for the process's end ..."); main ends the process with TerminateProcess once its output is flushed
  (`end_process_if_compiles_left`), so no DLL unload or static destructor runs under the compile's threads. The pipeline cache is written
  to a temp file and renamed, so an ended compile cannot leave a broken cache.
- The game's own closes (a `--frames` run's end, a finished Cosmetic Builder run, a rendered demo) keep their window and arm no
  watchdog (a video may still be finishing), but do not wait for a compile either.
- A close during a load ends the run as a quit ("SHUTDOWN the window was closed during a load"), exit 0, no error box.

## Stuck sounds after a map switch (2026-12-01, "the audio bug still exists with stuck sounds it happens when switching maps")

Cause (code-proved, and seen in a run): every AEMS sound class of the player and the world (aems_flip_audio.hpp `AemsFlipPatch`:
sense of speed's wind and rattle, Class_rolling's layers, Class_Seams, grinds, board slides, wheel skids, squeaks, foot drag, clothing,
treatment, footsteps, the world emitters' c_emitter loops, the remote skaters' ...) plays as a Csis object on the process-wide
`AudioEngine::aems`, created by `post()` and let go only by an explicit `release()`. The classes live in one `run_viewer` call and none
of them released at a map switch: `AemsFlipPatch` had no destructor (its `ClassObject` is a plain struct). A loop posted when the map
changed kept playing in the engine with no owner, silent through the load (`WorldSoundGate` closes the world gate) and back as soon as
the next scene opened the gate, until the game was closed. The 2026-11-28 "wind that never goes away" (HANDOFF OPEN 10) fits: sense
of speed's wind is posted above its speed threshold and released only when the speed drops.
Seen (test folder build 971373, hidden University -> Edit Skater set -> University with `--audio-out null` and SKATE2_TRACE_AUDIO=1):
University ran 16 AEMS instances (3 engine utilities + treatment, 4 seams, wind, 2 rolling, an emitter, 2 footsteps, skid); the Edit
Skater set's first create reported 14 live, the set itself needing the utilities and a treatment.
Fix: `AemsEngineObject` (aems_flip_audio.hpp) holds the patch's object, move-only, and releases it (Class::Release: its authored
envelope / destructor ends it, inaudible behind the closed gate) when the patch is destroyed; `post()` / `release()` use it under the
lock they already hold. Diagnostics: "AUDIO_ENGINE scene ended: N AEMS instances live" (WorldSoundGate, after every owner of the run is
gone) and "AUDIO_ENGINE 2 s into the scene: N AEMS instances live".

## New exes in an old folder: "Unsupported executable build." (2026-12-02, "we need to make it where if a person like drops the new exes in the old folder it doesnt shout incorrect build")

Seen in the user's `build-dist\My version`: the 644296 `skate 3.exe` beside the 19:01 launcher.exe, no `gamedata\sce-build.json`.
The launcher accepted a Community Edition exe only through a stamp naming its SHA-256: `gamedata\sce-build.json` (written by
make_test_folder.py), or the copy launcher.exe carries (bundled_game.restore, only when it names the exe there). A newer exe
dropped into an older folder matched neither: "Unsupported executable build." (no readable stamp) or "The game changed since its
build stamp was written" (a stamp for the older exe).
Fix (launcher/backend/verification.py `read_pack_build`): a playtest exe names its own build in the pack make_playtest.py appends
(trailer S3PLYPK1 + index offset / size, index header `S3PACK <v> <build id> <pack id>`, as playtest_layout.hpp read_pack). The
launcher accepts it when that pack is intact (index inside the file, S3PACK 1 / 2, pack id = BLAKE2b-64 of the index lines + build
id), with the pack's build id, and `GameLauncher._restamp` writes the folder's stamp for it (on Play and when it adopts the game
beside it), so the stamp follows the exe. A dev build (no pack) still needs its stamp; a damaged pack or a plain exe still fails.
Checks: launcher pytest 161 (test_new_exes_in_an_older_folder, test_a_damaged_pack_does_not_verify); the real 644296 exe with no
stamp and with the 127340 stamp verifies as build 644296; the built launcher.exe run off screen (QT_QPA_PLATFORM=offscreen) in a
copy of an old folder adopted the exe and rewrote the stamp. A folder keeps the old behaviour until its launcher.exe is the new one.

## Edit Skater light, no story, max board sales (2026-12-02)

User: "right rendering of the skater when you exit edit skater should be rendered withe graphics mod off / also when the graphics mod
when on there should be a light in edit skater, / also seeing as this is the community edition, remove the story completely dont make
it togglable on, just keep it gone, keep the references tho cause some thing online wise rely on career challenges but no story to
play / make everyone allways be at max board sales".

**Exit photo.** Already the game's own renderer (GameRendererScope, above). Re-checked with the user's own Overhaul set-up (copied from
the Performance Mode test folder: belfast_sunset_4k.exr, Sky Brightness -4, Sky Lighting on, Street Lamps auto): Edit Skater itself
is very dark (scratchpad cas_before_on/shots/cas_on.png), the Finish photo is the retail look. Read as the rule for the new light: the
photo must not take it. host_lamps() is none under the scope, so it does not.

**Edit Skater light.** With a dusk / night HDRI (or Sky Brightness turned down) the Overhaul's sky light (map.frag host_sky_tint x
host_sky_level, down to 0.02) leaves the skater a dark figure in the set. GraphicsOverhaul::frame (modding/src/builtin_mods.cpp) sets
`render::set_host_studio_light(cas_open)`; vk_renderer.cpp `with_studio_light` then adds one light to the frame's lamp list: 1 m
above the camera, 0.9 m to its side, 0.3 m behind it (it rides with the camera: the side the camera sees is lit, the skater turns
under it), a day light (HostLampStyle::day: lit whatever Street Lamps says and whatever the time), soft warm white, size 1.5 (a
close-up is ~1.3 x a full-length view), weight from 2 (a night sky) down to 0.7 (a day / the retail sky: a fill). It goes through the
street lamps' own paths (map.frag host_lamp_dynamic on the skater, host_lamp_light on the set's walls, lamp shadows). Off when the
Overhaul stops; off in pictures (host_studio_light false under GameRendererScope).

**Edit Skater spotlight (same day).** User: "can we tone the light down in edit skater it doesnt need to look like skate 3 edit
skater aim for like a cool looking spotlight that just shows the player, make it follow the lighting temp of the lamps". The light
above lit the whole set (wall and floor as bright as the retail studio, scratchpad cas_after_on). Now `with_studio_light` adds one
spot instead (HostLamps::spots, HostLampStyle::physical: map.frag's Blender-light path, the inverse square softened by its 0.3 m
radius, no glow): 4.2 m over the skater, 1.8 m out toward the camera, 0.6 m to its right, aimed 0.35 m below his centre; the cone's
half angle is atan((radius + 0.4) / distance) (about 16 degrees, 11 .. 26) with Spot Blend 0.45, so he and a pool round his feet are
lit and the set beyond is left to the sky. Power 500 W under a night sky down to 200 W by day / the retail sky (style.intensity =
P / 1000, debug_viewer.cpp custom_map_lamp's calibration: his face about 0.5 of the day's full light, the floor 0.25). Colour: no
custom colour, so map.frag's lamp_base, the street lamps' colour or the Lamp Temperature setting; Lamp Brightness scales it as it
does the lamps. The skater's place: debug_viewer.cpp sets FrameParams::host_studio_target (the posed character's bounds, not the
board; only in the "cas" render location, else zero and the spot aims 3 m ahead of the camera).

**No story.** tools/deck_viewer/main.cpp `kCareerStory = false` (a constant, not a setting):
- `retail_career` is never made (`if constexpr`), so no starting action / Coach Frank / story scenes, movies, popups, milestone,
  teammate or reward screens; every `retail_career&&` branch is dead.
- every MissionHost is made in its no-career state (`freeplay = session.active || !kCareerStory`): no sign-up characters,
  indicators, posters, walk-up / auto sign-ups, Own the Spot discovery, Anywhere photos, no challenge can run through it; the
  Challenge Map shows its Locations tab only (travel, worlds, DLC, custom maps, Skate 1 / 2 kept).
- kept: the catalogue, ChallengeDb, ChallengeBridge, the career code. Online games never used the career (MissionHost::set_online_game
  shut it during one; the round runs on the online host); the Online Challenge Map is MissionHost::populate_online_map (no freeplay
  check). Party Play scenes had no MissionHost already.
- `--mission-inspect <challenge>` no longer teleports to a challenge (no story: not a destination); fe: / park: rows still do.
  SKATE3_CUSTOM_CAREER only adds custom-map boxes to the catalogue now (no sign-up); `--legacy-challenge-flow` / `--career-*` are inert.
- what the story would have unlocked is granted to every profile at each load (`Progression::all_rewards`: every leaf
  progression_rewards record of the progression banks; categories other than ENTITLEMENTS 8, CHALLENGES 10, DLC_PRODUCT 12), as a
  profile grant into SKATER.P: Free Play's pro roster and the skate.Park sets were only reachable through the story.

**Max board sales.** save_components.hpp `kMaxBoardSales = 1,000,000` (the last milestone) and `shown_board_sales(saved)` (at least
that): the profile's Progression tab (every milestone row unlocked) and the crossbar's board-sales panel (PauseMenuOptions
career_progress: "finish" with 1,000,000; it was the new career's "welcome" because nothing ever set it). The save's own counts are
not written.

## 3. "player character just doesn't work": two clients each saw their own skater twice

The user explained: two Skate 3 clients connected, each wearing Custom Cosmetics (both had the pack installed); on his screen he
saw two of himself, on theirs two of themselves; after leaving and joining again the other's skater showed, "but something is
clearly wrong".

Cause (code-proved, not run with two clients): each player's look goes to the others as the profile text of the created skater,
passed through `checked_profile_text` (online/src/remote_look.cpp), which kept only the line types it knew and REFUSED THE WHOLE TEXT
at the first it did not. Features added after that check was written write more line types into the profile text: `tint ... whole`
(an item tinted whole: Custom Cosmetics items, hex colours), `skin` (the bare torso under a custom top with its own shape), and
`stamp_png` (a graphic from the player's own folder). A skater wearing any of them was refused, so the game sent the *stock* look.
The puppets start as copies of this game's own character with the look key of that look ("default" for an unsendable one), and a
received look whose key equals the slot's key is "already shown": both games' keys were "default", so no puppet was ever rebuilt
and every puppet stayed a copy of its own game's skater (`online_looks.hpp`, main.cpp "its puppet already shows it").
Fixes:
- `checked_profile_text` keeps a `tint` ending in `whole` and `skin` lines (ids checked as hex), drops `stamp_png` lines (the file
  is the sender's own; nobody else has it) instead of refusing, and says which line it refused (`problem`; the log line
  "ONLINE this game's look: the created skater's profile text was not sent (line N (type))"). Tests in online_net_tests.
- The slot key of the bundle the puppets start from is `bundle:<file>` when this game's own character is not the stock skater but
  its look had to go as the stock one, so another player's stock look never matches it and the puppet is rebuilt as the stock skater
  rather than staying a copy of this game's own skater.
Not understood: what was "clearly wrong" after leaving and joining again (the other's skater showed): with both games' texts passing
now the whole look should be built from the sent text on both sides; a custom top / pants / accessory the other player's pack lacks
would still show its fallback. Needs the user's retest, with the log lines "ONLINE look of <name>: created skater" and "ONLINE look
for puppet N built: created skater".
