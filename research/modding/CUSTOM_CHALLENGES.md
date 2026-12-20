# Custom Challenges and the Smokey's Challenges pack

User, 2026-12-09: "so back in the day smokey made a mod where custom session mods were a thing in this menu ... find them and add them as
a optional mod thats packed a sce file, build the logic for custom challenges into the game as i think well make it possible for a user
to make a custom challenge ingame".

## The source: the comp menu (S3Native)

`Native build\comp menu fixed maybe\S3Native` (C#, by Smokey and Wispp; credits list The Mad Man, Tally Mark, tuukkas, LAVA, Wanted) is
a trainer for retail Skate 3 on an emulator: it reads and writes the game's memory. Its "1-Up Replacer" and "Round Loader" pages run
custom 1-Ups ("sessions") on Joey Brezinski's 1-Up in Party Play: when that 1-Up is picked and the game paused, it writes

- the district name (0x340DB75D0, e.g. `DIST_NewSanVan`; the community's maps DIST_Center / School / Parkade / Factory / Maloof are
  Skate 2's DLC worlds ported to Skate 3) and its proxy (0x340DB75BB);
- the turn time (float at 0x33098B858: 12 to 45 s, 20 by default);
- a start-locator record (0x3018DE570: two 64-bit hashes and the locator's name, e.g. `Z_DT_Mall`): on `DIST_University` this is what
  chose the Skate 3 world (Downtown, Industrial, the DLC parks);
- three spawns of 28 bytes each, found by the 1-Up's own locator positions and written 0x10 before them: the locator matrix's forward
  row (x, y, z, 0) then its position. [0] is the attempt spot, [1] and [2] the waiting spots (always equal in the data).

Positions are the worlds' own: the Round Loader's John Cardiel round 1 (162.084, 21.205, 263.997) is where CE's Party Play puts the
retail round (162.09, 21.07, 264.01). The heading is atan2(forward.x, forward.z) of that row (-64.8 degrees there, the retail locator's
deck heading -62.3: the row's pitch). Some copied rows are the locator's up row or zero (the trainer wrote what it had): those keep
whatever heading the row gives, as the game did (zero = 0 degrees); a few are garbage (1.2e26), and take the start's heading.

`tools/comp_sessions/import_comp_menu.py` reads Program.cs (the cases) and Values.cs (the menu's lists and order) and writes
`assets/mods/smokeys-challenges/mod/challenges.json`. Worlds: the district (Skate 2's map and DLC worlds by stream), else the locator's
world (the global_locators folder that holds it, or the retail 1-Ups' worlds from `challenge_lab --challenges`).

### The clean-up (2026-12-10, pack 1.1.0)

User: "all the round loading ones can go like hawaii round 1/2/3/4/5 can go and etc / all the 1 round 1ups needs changing into normal
spot battles / and all the ones that are like rio ... that are skate it maps we dont have in ours".

- Left out: the Round Loader's 61 rounds (the retail 1-Ups' rounds one at a time) and the Skate It pages (Rio Riot Street, Rio Riot Mega:
  Skate It's Rio is not in the game; the menu put them at Black Box's locator). Then (user: "all skate 2 official spots including vert
  can go they are in our build now") the Skate 2 Official (8) and Official Vert (11) pages: Skate 2's own spots are Party Play games.
  Pack 1.0.0 had 179 (118 sessions + 61 rounds).
- The 97 sessions left (Skate 2 Custom 35, Skate 3 Custom 37, Skate 2 Custom Vert 18, Skate 3 Custom Vert 7; Super Eight 1-Up is in
  the menu but has no case) are Spot Battles (`"type": "spot_battle"`) with the 1-Up's turn
  time as the turn's TimeLimit. Titles and ids lose "1-Up" (`s2_alphabet`, "Alphabet"), the groups are "... Spots".
- A 1-Up has no spot (`1up_sequence_anywhere`), and a Spot Battle's line scores only when it touches the SpotVolumes (research/PARTY_PLAY.md
  31), with ChallengeBoundary out of bounds: the pack's default 16 x 12 x 16 m box round the start would leave most sessions' lines
  (pushes to a megaramp, Mega Marathon's 600 s) unscored or out of bounds. So the format has `"area"`: `"anywhere"` (a box of 20 x 10 x
  20 km half sizes round the start: every volume the record names, so a line scores wherever it lands and nothing is out of bounds, as
  in the 1-Up) or `[x, y, z]` half sizes; the importer writes `"anywhere"` for every session.

### Session Spots (2026-12-10, pack 1.2.0)

User, after playing 1.1.0: "they are fucked up it only runs for 3 seconds before like blackscreening and going to the next round it only
started doing this with switching em to spot battle", then "make em all session spots". The importer writes `"type": "session_spot"`
for every session (still 97, still `"area": "anywhere"`). The format's `session_spot` is the game's own Session Spot, as a custom map's
box (research/CUSTOM_MAPS.md "Session Spots"): type 53 (the Spot Battle record and graph) with `CumulativeScoring = true` over the
template's record (challenge_packs_party.hpp `custom_of`; `Challenge::session`), so the turn runs its whole TimeLimit and its lines add
up (the points bar's turn score over the best, the leaderboard's Session Spot line). The launcher's type list (backend/challenges.py
TYPES) has it too.

## In the game

- `tools/deck_viewer/challenge_packs.hpp`: the format (docs/MODDING.md "Challenge packs"), the folders (--challenges-dir, else
  `challenges` beside the exe and `local\challenges`), every pack read (each challenge's id becomes `cc_<id>`; an id an earlier pack
  has is left out), a spot as level locator rows (right, up, forward, position).
- `tools/deck_viewer/challenge_packs_party.hpp`: a challenge as a Party Play game (`party_play::Host::Custom`, the custom maps' path:
  the first placed retail game of its type, with the challenge's start over every round's StartLocationRotation / StartLocation /
  TurnBasedAttemptSpawnPoint locator, its waiting spot over WaitLocationRotation / TurnBasedWaitingLocation, its turn time over
  TimeLimit), and as rows of the setup's lists (world, start, arrival heading, the group as its heading).
- main.cpp: the Party Play lists get the packs' rows while the Custom Challenges mod is on (custom_challenges_on); a `cc_` party gets
  the packs' games as the host's customs. The Party Play map (pause_menu_host.hpp fill_party_map) lists them in their event's
  category under each group's heading (Kind::pack), the Game filter by their world.
- modding: the built-in mod `custom-challenges` (config key custom_challenges, on); its page lists the installed packs
  (ModHost::challenge_packs).
- launcher: `challenges` mods (backend/challenges.py): checked (mod/challenges.json, format 1; entries the game leaves out are
  warnings), copied into gamedata\challenges at each launch (a folder without the launcher's marker is left alone).
- build: `Smokeys Challenges.sce` (target skate3_smokeys_challenges_pack) and `challenges\smokeys-challenges` beside the exe.

### Online (2026-12-10)

User: "the smokey challenges, make em work online". HOST throughout (retail has no packs).

- **Games of their own key.** main.cpp lists every installed pack's games where it lists the custom maps' boxes
  (online_play.hpp ChallengeInfo::pack): name `cc_<id>`, key `challenge_wire_key(id + online_rules)` ("skate3-native/" + ...), where
  `online_rules` (challenge_packs_party.hpp) is the turn time (Host::custom_rules_key), `/pack=<pack id>@<version>` and the challenge
  as it runs (type, world, start, waiting spot, area). Only Community Edition players with the same pack meet; a pack edited or another
  version is another game.
- **Map.** The challenge's world's map stem as the Party Play row travels to it (WorldDirectory: SanVanelona -> `sanvanelona`,
  DIST_University -> `university`, DIST_AGPark -> `agpark`, DLC_Community_Center -> `dlc_community_center`). A world this install has
  no map of (no Skate 2 data, a DLC park not installed) leaves its games out (logged). Worlds no other online place has (the Skate 3 DLC
  parks) are `online_play::pack_worlds()`, so `world_of` finds them for travel and the Sessions tab names them.
- **The round.** As Party Play runs it: `online_challenge.hpp load_custom` with `challenge_packs::custom_of` (the first placed retail
  game of its type, the pack's start and waiting spot over its locators, its area, its turn time over TimeLimit). Arrival: the start,
  the slots 1.2 m apart along its right axis (as a custom map's box).
- **The Online Challenge Map** (mission_host.hpp populate_online_map, OnlineMap::packs): in their type's Versus list, each pack group
  under its own header ("Smokey's Challenges: Skate 2 Custom Spots"), after the custom maps; the Game filter by their world (Skate 2
  and its DLC worlds under Skate 2, San Van under Skate 1, the rest Skate 3), and (2026-12-19) by pack: "Smokey's Challenges" (a
  group that starts with it) and "Custom Challenges" (every other pack), each offered only while it has games (both maps).
- **The Custom Challenges mod.** The games are always registered (the mod can be switched in the game); while it is off the map does
  not list them, the Sessions tab does not show their games and Quick Match does not join them.

- **No 2 s after the timer (2026-12-14).** A pack's Spot Battles and Session Spots end each run when its timer runs out (a plain
  battle: when its line lands), with no 2.0 s window, in Party Play and online (research/PARTY_PLAY.md section 29, `cut_at_timer`).

A 1-Up record has no volumes (no ChallengeBoundary): the area is only the custom path's placeholder. The watch cameras
(CameraLocations) stay the retail ones: the Party Play host does not use them.

## For an in-game editor

The format is meant to be written by the game too: an editor can save its challenges as a pack folder of its own in
`gamedata\challenges` (info.json `"type": "challenges"`, mod/challenges.json) with the same JSON writer
(replay/studio/json.hpp); the launcher never touches a folder it did not put there. A spot is the skater's position and heading where
the player stands; the other kinds (Spot Battle, S.K.A.T.E., Hall of Meat) already run through the same path but their spot volume is
a fixed 16 x 12 x 16 m box round the start for now (a size field would be the editor's to add).

## The in-game Challenge Maker (2026-12-17, branch `challenge-maker`)

User: "a in game challenge maker that i can make my own session spots 1ups and many and revert maps if i want in game". HOST.

- **Where:** Game Settings > Mods > Custom Challenges > Challenge Maker (modding/src/builtin_mods.cpp CustomChallenges::maker_screen,
  host rows only: nothing runs until a row is used). Rows: Challenge (New Challenge or a saved one to edit), Open Editor, Delete (A
  twice), Pack as .sce. (2026-12-20, user: "remove all of these except open editor ... also remove save and play and save": the Name,
  Type, Set Start / Waiting Spot / Spot Centre Here, Spot Size, Time Limit, Save and Save and Play rows went; the editor sets them all.
  "Anywhere" for a boundary type is only in files written before: the editor always places a box.)
- **Spots** are placed in the editor (below); the world is `WorldDirectory::district_of` the map. `ModHost::maker_here` (the
  skater's deck position and heading, main.cpp: lab.body() position, atan2(forward.x, forward.z)) is now only where Return to Edit
  puts you back.
- **Types** are the comp players' words on the game's own rules: 1 Up (type 32), Session Spot (53 + CumulativeScoring), Many = a
  "manual map" (`manual_spot`: 53 + SetManualAndWalkAsConnector true, so Host::custom_manuals_rule gives manuals keep the line, as
  Rock Blocks (Manual), research/PARTY_PLAY.md 33), Revert Map (`spot_battle`: the plain Spot Battle, manuals do not keep, as Library
  Exit). `manual_spot` and the optional `"spot"` (the area's centre) are new in the format; the online key adds `/spot=` only when a
  spot is set, so every existing pack keeps its key.
- **Saved** as the pack `my-challenges` ("My Challenges") in the packs' first folder (tools/deck_viewer/challenge_maker.hpp; written to
  a `.new` file, then renamed over the old one). Party Play lists it at once (its lists are read at each opening); the Challenge Map /
  online registration read the packs at launch, so there after a restart.
- **Place in World** (2026-12-17, pad: the debug camera, a Lamp Editor panel, a Place list on the left) was replaced on 2026-12-20 by
  the Challenge Editor below (git show c680a75b / b4abdccc for the old code).

### The Challenge Editor (2026-12-20)

User: "were gonna make this a proper gui, firstly hide the player character completly and put the user in freecam with WASD controls,
have a side bar on the right that shows like the items needed for that specific thing eg its a session spot it needs 4 waiting spots and
1 start plus a scoring boundary ... allow me to move around on a gimbal it needs to have scale only when selecting the scoring
boundaries, have a keybind set in the top left ... blender style, substance style, maya style, custom ... at the top above everything on
the left is the type of challenge, if someone changes challenge type, remember what they had before ... add a reset options button ...
right at the very bottom left add a button that says test, it will load you in with your PP settings ... return to edit and have
pressing escape do the same thing ... allow you to pack your challenges into a SCE for distribution to other clients". HOST throughout
(retail has no challenge editor).

- **Code:** `modding/src/challenge_editor.hpp` (ChallengeEditor; the page's Open Editor row in builtin_mods.cpp CustomChallenges runs
  it). Drawn through the Lamp Editor panel's new free layout (assets/host_graphics.hpp LampEditorPanel: `free_layout` + `shapes` boxes
  and text, drawn by PauseMenuHost::render_lamp_editor; `lines` drawn in the world by main.cpp; `camera` = the debug camera's pose,
  main.cpp applies it in place of the Manual Cam step; `hide_player` = set_player_hidden + no joint poses, as a plugin's possess;
  `lock_cursor` = the cursor hidden and held still while a look / orbit drag runs). Input: ModPad's new `keys` (virtual-key codes held,
  mouse buttons as VK 1 / 2 / 4), `mouse_dx / dy` (window pixels), `wheel`, `typed`, filled by main.cpp while a panel is up.
- **Camera:** look = the view turned toward the mouse's move along the rendered camera's own right / up (camera_lens), so no handedness
  is assumed; fly keys work only while Look is held (Unreal / Unity style), so a set's tool letters (Blender S, Maya W E) never clash
  with them. Orbit / pan / zoom drags move round the picked item (else 10 m ahead).
- **Key sets:** an action matches its key with exactly its modifiers (a modifier key's own bit aside); camera drags take the press whose
  modifiers are all held, the most modifiers winning (Alt + right zooms where right alone looks). Custom = the set in use copied at the
  first rebind, saved in the mod's storage (`editor_preset`, `editor_keys` "key.mods" per action).
- **Items:** Start, Waiting Spot 1-4 (ModChallenge::waits by seat), Scoring Boundary (ModChallenge::spot + area_half; not for a 1 Up).
  The type is only a field of one draft: switching never clears anything. Gizmo: move along world X / Y / Z (closest point of the axis
  to the mouse ray), the ring turns the heading (the mouse ray on the level plane), the boundary's scale handles size its half sizes
  along its own axes (height keeps the bottom). Placing: the collision hit under the mouse (ModHost::raycast, 500 m; else 10 m out),
  heading = the camera's; the boundary stands on the ground 1 m into it. (2026-12-20, user: "inbetween the arrows in the gimble render a
  square where you can move it along those directions and a ball in the centre that moves around all, make the gimble lines thicker
  maybe like 3px wide") Move squares (handles 7-9: .22-.42 of the gizmo's size across the two other world axes, filled with lines,
  the colour of the axis they are not on) drag the item across their plane (the mouse ray against it, the move = hit - first hit); the
  ball (handle 10: a disc facing the camera, filled with rings) drags it onto the collision under the mouse, ModHost::raycast as
  placing does, the boundary raised as placed (same day, user: "make it so the dot to move shi in the gimble is to the plane kinda how
  blender has the snap base thing to faces other wise its extremely hared to tell where they are cause the gimble has no depth cues";
  it was the plane facing the camera; nothing hit: it stays). Scale (same day, user: "also the scale gimble is missing the squares and
  centre circle too"): squares across the box's own axes (handles 11-13, two axes) and a circle round the centre facing the camera
  (handle 14, all three) scale the half sizes by the mouse's screen distance from the centre against the grab's (Blender's way; at
  least 4 UI units, so a grab near the centre does not jump); the bottom stays. Hover
  order: ball, square, arrow. The gizmo's lines are three lines side by side across the screen, .6 UI units apart (render's debug
  lines are 1 px; about 3 px at 1080 / 1440 p).
- **Time Limit typed** (2026-12-20, user: "have it so i can type the in there alongside the arrows"): the box between < > takes
  digits and ":" ("90" or "1:30"; nothing typed keeps the time, 0 = the game's own, at most an hour); Enter or a click elsewhere takes
  it, Esc drops it. < > go to the listed time under / over the current one, so a typed time steps on from where it is.
- **No double-click fullscreen** (2026-12-20, user: "disable that while in the editor"): main.cpp's
  set_double_click_fullscreen is off while any Lamp Editor panel is up (the Challenge Editor, its Test button, the Lamp Editor, the
  Glow Painter), as it is under a menu.
- **Several waiting spots (format):** `"waits"` (up to 4 spots); `"wait"` is still written as the first. challenge_packs.hpp
  Challenge::waits -> party_play::Host::Custom::waits -> custom_location's spawn slots for the waiting fields (TurnBasedWaitingLocation,
  WaitLocationRotation), seat k = player k; missing seats keep the side-by-side slots. The online key adds `/waits=` only when a pack has
  them, so every existing pack keeps its key. Types S.K.A.T.E. (4) and Hall of Meat (33) are on the maker's list now too (the format
  had them).
- **Test:** saved, then Party Play with the Party Play page's picks (PartyPlaySetupScreen::start_at: its players, their skaters, Better
  Party Play's difficulty / cutscenes; PauseMenuHost::test_party_play; take_party_play_request toggles
  the pause stack only when it is open). The world reloads, so the mods start again: the draft and the editor are static in
  CustomChallenges, a scene counter tells the game's scene (Return to Edit at the bottom left, Esc too: ModHost::maker_leave_test,
  main.cpp leaves as Exit Party Play does, back at the skater's spot from when the editor opened) from the scene after it (the editor
  opens again with its camera where it was).
- **Pack as .sce** (page row): challenge_maker.hpp pack_sce writes a stored ZIP (info.json, thumb.png - the launcher's validator
  needs one: a plain 64 x 64 tile, render::encode_png_rgba - and mod/challenges.json) as `<name>.sce` beside the packs' folder; pack
  id and challenge ids from the name (my_gap -> rail_spots_gap). Which ones (2026-12-20, user: "allow me to select multiple custom
  challenges that ive made, use the same kinda UI thats use for custom random selections"): the row opens Select Random's Custom
  Selection card (ModHost::maker_pick_pack -> PauseMenuHost::open_pack_picker; RandomPicker::pack set = the pack card) on the saved
  ones, all chosen at first, the left-out ones kept for the process (pack_off_); none chosen is allowed while choosing. Y (Pack)
  opens the menu search's entry as "Name the Pack" ("My Challenges" in it); its accepted words give the mod the name and the chosen
  ids (ModHost::maker_pack's `ids`). Pad Y on the card was not read before (its Search / Save Current hints did nothing on a pad);
  it is now, for all three.

## Checks

- `challenge_packs` (tools/deck_viewer/challenge_packs_tests.cpp): the format's rules, the folders, shared ids, the locator rows, and
  the Smokey's Challenges pack (97 Session Spots with turn times, scored anywhere, 53 in Skate 2's worlds; no round, no Skate It map, no
  Skate 2 Official spot, no "1-Up" title), the "area" field, `session_spot` = type 53 with the session flag.
- launcher `tests/test_challenges.py`.
- `mods_builtin`: thirteen built-in mods, Custom Challenges among them.
- Hidden Party Play runs (`--party-play cc_<id>:player,mike_carroll` on the session's map): Mini-Mega Redux in New San Van runs on the
  retail 1-Up 1up_sksc_01 with TimeLimit 15, the skater placed at its spot (1165.27, 86.90, -372.43, heading -45), its title on the
  leaderboard.
