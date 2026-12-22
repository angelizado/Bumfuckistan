# The mods of Skate 3 Community Edition

The Community Edition mods are part of the game: they are C++ code in the exe, not files beside it. There is no `mods/`
folder, no script loader and nothing to install. Each mod can be switched on or off, from the launcher or in the game.
The one kind of mod you install is a cosmetics pack: your own textures as Edit Skater items ([Custom cosmetics](#custom-cosmetics)).

Until 2026-11-23 the same three mods were Lua scripts loaded from a `mods/` folder (a sandboxed `game` API, zip
installs). That loader is gone. The mods kept their names, menus, saved settings and log lines, so a player's settings
carry over.

## Built-in mods

| Mod | Id | config.ini key | What it does |
| --- | --- | --- | --- |
| Christmas | `christmas` | `christmas` | Christmas trees and strings of hanging lights around the world, from the Christmas pack (`Christmas.sce`): its models and where each decoration stands. On or off. See [Christmas](#christmas). |
| Clean Replays | `clean-replays` | `clean_replays` | Hides the Show LS prompt and the optional FPS counter while the replay controls are hidden. Click the left stick again to show the controls. |
| Custom Challenges | `custom-challenges` | `custom_challenges` | The challenges of the challenge packs you install (a `challenges` .sce in the launcher, e.g. `Smokeys Challenges.sce`: the comp menu's sessions by Smokey and Wispp) in SinglePlayer > Party Play, each pack's games under its name, played on the game's own rules at their spots with their turn times. Off: Party Play lists only the game's own challenges. See [Custom Challenges](#custom-challenges). |
| Custom Font | `custom-font` | `custom_font` | Any font for the game's text: menus, the HUD, popups and the names over skaters. Drop a `.ttf`, `.otf`, `.ttc`, `.otc`, `.woff` or `.woff2` file on the game window (it is copied into the fonts folder and becomes the body font) or put it in `gamedata\fonts`. Its page picks a Body Font, a Title Font (the big headings: Same as Body, Game Font or another font) and the HUD and menu text sizes (50 % to 150 %). With the Game Font and 100 % it changes nothing. See [Custom Font](#custom-font). |
| Custom Logos | `custom-logos` | `custom_logos` | Your own PNG, JPEG, GIF and MP4 graphics in Edit Skater (Merchandise > Add Team Logo > Custom Logos): drop them on the game window while Edit Skater is open. GIFs and MP4s play (an AV1 MP4 needs Windows' free AV1 Video Extension); the grip and a zone's extra tattoos show their first frame. The pictures are also tattoos (Body Modification > Upper / Lower Body Tattoo > Custom Tattoos; a picture dropped there opens that list), and other Community Edition players online see them on your clothes, tattoos, deck and grip (sent as custom items; other players ride their own board). Adds Control Settings > Mouse Lock. |
| Graphics Overhaul | `graphics-overhaul` | `graphics_overhaul` | Dynamic lighting and shadows, live reflections (with a real sea at the harbours: waves, sun glitter, foam along the walls and round the pilings, light rippling on the pier's underside), skin that scatters light, challenge arrows as glowing neon tubes, custom HDRI skies (drop an `.hdr` or `.exr` on the window), street lamps that light up at night with a lamp and spotlight editor, fog and light bloom. Its Water page can turn its water off entirely (Water Shader) for the game's own. Its Presets page comes with eight looks built in (Sunny Day, Golden Hour, Overcast, Moonlit Night, Red Night, Big Sky, Bright Morning, Driiftys Look: Poly Haven CC0 skies, credits in `docs/licenses/PolyHaven-HDRIs-CC0.txt`); loading one copies its sky into your skies folder. |
| HUD Colours | `hud-colours` | `hud_colours` | Customizes HUD and menu text colour, glow colour, and glow strength. Pause-menu icons and trick metric strips use the glow swatch, and so do the SWITCH / FAKIE word beside the trick-score badge, the arrows either side of a setting's value and the segments of the sliders (Audio Settings, Edit Skater's Trucks and Wheels). The Mods > Other page follows both swatches too (its text, glow and arrows). The blue challenge arrows and race markers in the world take the glow colour (or the text colour when only that is picked). The online and Party Play HUD (the leaderboard's frame, the score-to-beat bars, the S.K.A.T.E. panels), the Hall of Meat bail score and the replay editor (its button chips, bottom bar and playhead) turn their blue artwork into the glow colour; player and team colours, button pictures and the replay editor's camera colours stay as they are. Press A on HUD Text Colour or HUD Glow Colour to type a hex code (#RRGGBB or #RGB) instead of a preset; Left / Right still step the presets. **Online Name Colour Boxes** opens a page with Player 1 to Player 8 (the online lobby's eight slots) and, beside it, the online leaderboard with all eight players: each player's colour box beside their name is Retail (the game's colour), Transparent (no box) or a colour (A types a hex code), shown on the leaderboard as you change it. Only on your screen, online only (Party Play keeps the game's colours). |
| HUD Style | `hud-style` | `hud_style` | Skate 3's, Skate 2's or Skate 1's HUD while you skate (Game Settings > Mods > HUD Options > HUD Style, the HUD row). Skate 2's and Skate 1's are read from your own Skate 2 / Skate 1 game files (`skate2_data` / `skate1_data` in the launcher's settings); the pause menu and every other menu stay Skate 3's. With Skate 3 picked it changes nothing. See [HUD Style](#hud-style). |
| Media Controls | `media-controls` | `media_controls` | Off by default. The game's music controls play your own music: whatever plays in Windows (Spotify, a browser, any app your keyboard's media keys reach). In the LB quick menu, D-pad Left goes back a track and D-pad Right skips to the next, and LB + A plays or pauses. The now-playing popup shows the Windows track. Its rows: Now Playing (what Windows plays), Game Music (the game's own soundtrack: Muted, When Paused, On) and Now Playing Popup. See below. |
| Movable HUD | `movable-hud` | `movable_hud` | Move and size every part of the gameplay HUD: the trick display (trick names, score ring and stance tag, as one block), trick analyser, manual meter, timer, score to beat, leaderboard, 3-2-1 countdown, centre messages, S.K.A.T.E. trick column, Hall of Meat score, online event log and voting, FPS counter, save icon and controller cam. Layouts: Retail (where it starts: the game's own), Minimal, Streamer and three of your own. See [Movable HUD](#movable-hud). |
| Better Party Play (was Party Play+) | `party-play-plus` | `party_play_plus` | Party Play for 1 to 4 players (1 to start with) with The Legend (your own skater) first in every player's list. The Party Play settings page (after the Challenge Map pick) also has Difficulty (Easy / Normal / Hardcore physics for the whole party, saved), for a 1-Up Round (All Rounds or one of its rounds, as many as the event has), for a Spot Battle Infinite Rounds (no last round; the pause menu's End Challenge ends the battle after the turn in play), Cutscenes (On / Off, saved) and each player's name (A on a player, saved); the mod's own page (Game Settings > Mods > Better Party Play) has the saved ones on one page too, and Scoring Boxes (On / Off, saved, off to start with: the outline of a Spot Battle's own scoring box drawn in the world, in Party Play and in online rounds; scoring is the same; 1-Ups have no box), Bounding Box Walls (On / Off, saved, off to start with: the box's faces drawn too, see-through in the outline's colour) and Wall Opacity (10% to 90% in steps of 10, saved, 30% to start with). Solo 1-Up plays 1-Up's own rules; no 3-2-1 before a run; LB + D-pad Up resets the round (1-Up: the run again; other events: the event again); one spawn per turn setup; alone, no ready screen between turns. The id and config key are unchanged. With your Skate 1 disc image set (`skate1_data`), Skate 1's local Spot Battles are on Party Play's Challenge Map too (the Spot Battle tab, under San Van), played on Skate 3's Spot Battle rules with Skate 1's spots, turn times and rounds (Drifty). A skips a Party Play cutscene. |
| PB Leaderboard | `pb-leaderboard` | `pb_leaderboard` | Every score you get in Party Play and online, kept for each session (a challenge on a map: its runs, the best first, a PB tag on the best, who skated it and when), with the demos of your runs: F10 right after a run saves its demo beside its score (a DEMO tag), and A on it plays the run in the Replay Editor (a demo of another map loads that map after a question). Opens with Tab while you skate, the PBs row (its own trophy icon) of the pause menu (free skate: under Party Play; Party Play: above Exit Party Play; online: under the Player List), the Party Play map's PBs list or Game Settings > Mods > PB Leaderboard > Open PB Leaderboard. A see-through panel over the game: up / down (D-pad, left stick, arrows, mouse wheel) move the outlined row, A opens a session (B goes back to every session), B or Esc closes (the pad is the list's while it is up). The mod's page has two switches, both on: PB Ghost (your best run with a demo that began where your Party Play run or online turn begins skates beside you, only for you, see-through and wearing the skater the demo was recorded with, "PB <score>" over it) and Auto Save PB Demos (a new PB saves its run as a demo named after the game and the score, in the demos' `PBs` folder: Load Demo lists the folder as a row and opens it). The launcher's PB Leaderboard card switches the mod and has the same two switches. The scores are in `mod-data/pb-leaderboard/pbs.txt`. |
| Realistic Mod | `realistic-mod` | `realistic_mod` | Off by default. Skater XL-style physics for your own skater with the Flick-It controls kept (one stick does the tricks, never two): gravity, pop height, push strength, top speed, rolling friction, carve, air spin, board weight, landing tolerance, powerslide friction and manual wobble sliders; trick speed, or the speed of your flick setting the trick's speed; Manual Catch; grind magnetism; the auto revert, air auto-align, grind air assist and auto push assists; the follow camera's height, distance and field of view; built-in presets (Realistic, where the mod starts, Skate 3 Default and Krinsher Realistic) and your own saved as preset files; Krinsher's Tunables (the sliders and switches of his realistic mod, the Reflipped table, credited). Demos and TAS runs keep their own settings; online play is stock unless the game's host allows custom physics (Host Actions > Allow Custom Physics); Party Play is always stock. See [Realistic Mod](#realistic-mod). |
| Trick Packs | `trick-packs` | `trick_packs` | New flick tricks from the trick packs you install (a `tricks` .sce in the launcher). Flick a trick's pattern with the right stick; a game flick the pattern starts with still works when you let go early. With no pack installed every flick is the game's own. Offline only. Off: the game's tricks only. See [Trick packs](#trick-packs-tricks). |
| Weather | `weather` | `weather` | Snow, rain and thunderstorms, cloudy and sunny days, or Random Weather (another weather every few minutes, snow only now and then). Needs the Graphics Overhaul on: without it its entry in Game Settings > Mods is greyed out (Weather (Needs Graphics Overhaul)) and nothing is drawn. The overhaul can be on with the weather off. See [Weather](#weather). |

With a mod off, the part of the game it touches is as the original.

**Debug Camera** is not a mod (it was the Graphics Overhaul's until 2026-12-03): Game Settings > Control Settings > Debug
Camera, with every mod on or off. When On, F2 or D-pad Left + right stick click (pressed together) flies the free camera: left
stick flies, hold RT to go faster, right stick looks, D-pad Up / Down rises and sinks, D-pad Left / Right zooms; B or Esc puts
you on your board there, F2 again goes back without moving you. It is `debug_camera` in `config.ini`. An On saved by the
Graphics Overhaul's old row carries over the first time the mod starts.

## Switching a mod on or off

**From the launcher.** The launchers (`.bat`) start the game with `--config <config.ini>`. That file has a `[mods]` block:

```ini
[mods]
graphics_overhaul = on
hud_colours = on
custom_logos = on
clean_replays = on
party_play_plus = on
media_controls = off
realistic_mod = off
weather = on
christmas = on
movable_hud = on
custom_font = on
hud_style = on
custom_challenges = on
pb_leaderboard = on
```

`off` stops that mod for the next start. A key that is not in the file leaves the choice that is saved in the game. The
same from the command line, for a launcher that wants to force it: `--mod graphics-overhaul=off` (the id or the config
key; several `--mod` are fine) and `--mods off` / `--mods on` for all of them. The command line wins over the file.

**In the game.** Options > Mods lists the mods. Select one, then `Enabled`: On / Off. It takes effect at once
(switching off puts the retail look back; switching on brings the mod's saved settings back). The choice is saved in
`local/mods.txt` and written back to the launcher's `config.ini`, so the two always agree.

The list shows each mod as a card: its icon (the launcher's: a tile with the name's initials), its name and a line on what it
does; a mod that is off says Off beside its name. **Y** switches to the icon view (a grid of the icons, the highlighted mod's line
in a box under them) and back; the game remembers the view (`config.ini` `mods_view = list` or `icons`). The mouse works too:
point at a mod to highlight it, click to open it, roll the wheel to scroll, click the buttons at the bottom.
HUD Colours and Movable HUD share one entry, **HUD Options**, whose page opens either one. Clean Replays is not listed: it is
always there (its `clean_replays` key still switches it).

Every mod is on unless it was switched off, except Media Controls and the Realistic Mod, which are off until they are switched on.
Regular Board Catch and the Skater Trail were taken out (2026-12-08): the game removes their `regular_board_catch` / `skater_trail`
switches from an older `config.ini`.

## Other: the game's own settings

Options > Mods ends with **Other**, which holds the settings that used to need `config.ini` and a restart. A row changes the
game at once where it can and writes its key back to `config.ini` (the keys are the ones the file always had), so the
launcher and the game agree. A row for something the game reads when a map loads says `(next map)` until the map you go to
next has it.

The page is two columns of settings with a faint line between them; with more settings than fit the screen its lines close up
(text and all) until the whole card shows. Up and down walk the settings (the left column, then the
right one) and the highlighted one glows; left and right change its value, as in the game's own settings lists (its chevrons
show it), **A** steps to the next value, **B** goes back.

| Row | `config.ini` key | Takes effect |
| --- | --- | --- |
| Frame Rate Cap | `max_fps` | at once (Off = no cap; F3 still switches a cap off and on) |
| Input Delay | `input_delay_ms` | at once: the game reads every controller this many ms late, in 1 ms steps (Off, 1, 2 ... 500 ms); the game reads the pad once a tick (about 17 ms), so it plays as the nearest whole tick |
| Online Speed | `online_speed` | at once |
| Online Physics | `online_physics` | at once: in an online game or Party Play your skater uses the real game's online physics (25 solver passes instead of 50, your own arms and legs never hit each other, skaters and riding boards pass through each other, off your board you pass through a loose board, at most 80 ground contacts); off = the offline physics there too. On by default |
| Custom Meshes | `online_custom_meshes` | the next look a player sends: off, other players' full characters show as the default skater (their files are not even fetched) and their custom items with a mesh of their own as the game's own item; custom pictures still show |
| 1.0 Bounce Pop | `v10_bounce_pop` | at once (F5 does the same in play) |
| Barrier Break | `skate_barrier_break` | at once (the next challenge) |
| Skate Out of Bounds | `skate_out_of_bounds` | at once: out-of-bounds ground no longer teleports you back and grass no longer makes you bail; online only with Online Free Roam, in free skate |
| No Invisible Walls | `no_invisible_walls` | at once: the walls you cannot see at the edges of Downtown are gone; online only with Online Free Roam, in free skate |
| Instant Marker Teleport | `instant_marker_teleport` | at once: LB + D-pad up (or Go To Marker) takes you back to your marker straight away, with no hold and no static. Still once per press, never during a challenge |
| No Board Magnetism | `no_board_magnetism` | at once: a jump on foot is no longer pulled onto your board (the game's own landing assist); you land on it only if the jump already comes down on the deck. Y still gets you on. Offline only, not in a played demo |
| Online Free Roam | `online_free_roam` | at once: no play area in an online free skate; rounds keep theirs |
| Brightness | `exposure_ev` | at once (the Up / Down keys do the same) |
| Button Prompts | `button_prompts` | at once (Automatic, Xbox, PlayStation; from Xbox to PlayStation: next map) |
| World Objects | `world_dmos` | next map |
| Speed Wobble | `speed_wobble_strength` | next map |
| Speed Camera Shake | `speed_camera_shake` | next map |

**Verbose logging** is for bug reports. Its switch is in the launcher alone (Settings > Game; `verbose_log` in `config.ini`) and
the game reads it when it starts. With it on, `gamedata\last_run.log` also holds every shader library and
pipeline as its compile begins and ends, a `VERBOSE` line every 10 seconds (the time of day, the frame rate, the memory left) and
the frame statistics (`RENDER_STATS`, `GPU_PASSES`); the log is written to disk every second, so a game you have to close still
leaves it.
Turn it on, play until the problem shows, close the game and send that file before you start the game again (the next start
empties it). Without the switch the log still says which shader set started compiling and, every 30 seconds, which ones are
still running (`SHADER_COMPILE` lines).

Anti-Aliasing (`msaa`: Off, 2x, 4x or 8x, only the levels your GPU takes) is in **Game Settings > Video Settings**, after
Resolution Scale (it was on this page until 2026-12-11). It builds the next map's renderer with the level you chose, so its value
says "(next map)" until then and the next map load takes a little longer than usual once. `--msaa N` / `--no-aa` on the command
line still win over `config.ini` at start-up, but not over a change made in the game.

## Where a mod keeps its things

All under `local/` (the player's own folder, next to the profile and the caches; git ignores it):

| Path | What |
| --- | --- |
| `local/mods.txt` | the mods switched off in the game (`off <id>` lines) |
| `local/mod-data/<id>/storage.txt` | the mod's saved settings, one `key<TAB>value` per line (`n:5` a number, `b:1` a switch, `s:text`) |
| `local/mod-data/graphics-overhaul/skies/` | the skies you dropped on the game |
| `local/mod-data/graphics-overhaul/lamps/<District>.txt` | your own street lamp list for a district (the Lamp Editor writes it) |
| `local/mod-data/realistic-mod/presets/<name>.txt` | the Realistic Mod's saved presets (plain text, to share or edit) |

## Media Controls

Windows keeps one media session for the app that plays (the one its volume flyout shows and the keyboard's play / next /
previous keys reach). With Media Controls on, the game's music controls drive that session instead of the game's own
music:

| Controller | Does |
| --- | --- |
| Hold LB (the quick menu), D-pad Left (Restart Song) | Previous track, one a press. Most apps first go back to the start of the song when it is a few seconds in, as their media key does. |
| Hold LB, D-pad Right (Next Track) | Next track, one a press |
| Hold LB, A (Pause Music / Play Music) | Play / pause. While LB is held the skater does not push on A. |

The quick menu's music rows show while an app has a media session, with a third row for A that says Pause Music or Play
Music (not in a skate park, where the menu's last row is Reset All Props; LB + A still plays and pauses there). Each new
track, and the music starting again after a pause, raises the game's now-playing popup with the track's title, artist and
album, and its album cover in place of the EA logo when the app gives one (a video's picture is cut to a square). Game
Settings > Mods > Media Controls:

- Now Playing: what Windows plays now (Nothing Playing, or Paused: ... when it is paused).
- Game Music: the game's own soundtrack while the mod is on. Muted (the default), When Paused (it plays while nothing plays
  in Windows, and fades out when your music starts), On (both).
- Now Playing Popup: On / Off.

It works with any app that registers with Windows' media controls (Windows 10 1809 or later). LB + A keeps its other jobs:
the Lamp Editor's paste and the Park Editor's and object dropper's duplicate, and it does nothing to your music there.

## Realistic Mod

Skater XL-style physics for your own skater. The controls stay Skate 3's: Flick-It on the right stick does the tricks, the left
stick steers and spins. There is no two-stick control scheme. Open **Game Settings > Mods > Realistic Mod**, set **Enabled** to
On, then pick **Open Settings Window** (or press **F12** while you skate). It starts on the Realistic preset (below); every value at
100 % and every assist On is the stock game (the Skate 3 Default preset). Each change takes effect on the next game tick.
The sliders scale whichever difficulty you play (Easy, Normal or Hardcore keep their own differences underneath).

**The settings window** sits on the right of the screen, over the game, in the style of the Advanced Replay Editor and the TAS
tools. The game keeps running while it is open, so you can skate with the pad and change values with the mouse and feel each change
straight away.

- At the top: **On / Off** switches the whole mod, and **X** (or **F12** / **Esc**) closes the window.
- Tabs: **Physics**, **Tricks**, **Grinds**, **Assists**, **Camera** (the rows below).
- A slider for each value: drag it, or roll the mouse wheel over it for one step. Right click or double click puts back Skate 3's
  own value, which is the mark on the track. A value that differs from Skate 3's is shown in orange.
- A switch for each on/off setting: click the row.
- **Presets**: the built-in Realistic, Skate 3 Default and Krinsher Realistic, then your saved presets. The one your settings match is marked
  "current". **Load** uses the preset you picked (a double click does too). **Save** writes your settings under the name typed in
  the box (Enter saves too). With the box empty, Save writes over the saved preset you picked. If the name is taken, the button
  turns into **Replace**: click it again to write over it. **Delete** removes the picked saved preset's file (click twice).
  **Folder** opens the presets folder.
- The bottom line says what the row under the mouse does.

Without a mouse, **Pad Settings** on the mod's page has the same settings as list pages (one page per tab, plus Presets).

**Physics**

| Row | Range | What it does |
| --- | --- | --- |
| Gravity | 50-200 % | How hard the world pulls you and the board down. Your pop still reaches the same height, but higher gravity gets you there and back faster: shorter, snappier air. |
| Pop Height | 50-200 % | How high an ollie or nollie takes you. |
| Push Strength | 25-300 % | How much speed each push adds. |
| Top Speed | 50-200 % | The speed your pushes stop adding to. |
| Rolling Friction | 0-300 % | How fast the board slows down while you roll. At 0 % it keeps rolling. |
| Carve Response | 25-200 % | How far the trucks turn for a stick angle. |
| Air Spin Speed | 25-200 % | How fast the left stick spins your body in the air. |
| Board Weight | 50-200 % | A heavier board flips more slowly. |
| Landing Tolerance | 25-200 % | How far off a landing can be (board angle, impact) before you bail. Below 100 % the bad-landing check runs in every difficulty. |
| Manual Wobble | 0-300 % | How much the board wobbles by itself in a manual. Higher: you correct it with the stick or it drops; 0 %: dead steady. |
| Powerslide Friction | 25-300 % | The wheels' grip in a powerslide. Lower: longer, slippier slides that lose less speed. Higher: grippier wheels; well above 100 % the slide catches almost at once and you roll on. |

**Tricks & Catch**

| Row | What it does |
| --- | --- |
| Trick Speed | How fast flips and other trick animations play in the air, the board's flip with them (25-200 %). |
| Flick Sets Trick Speed | On: the speed of your flick sets the trick's speed, measured the way Flick-It measures it (how long the stick took over the trick's shape). A full-speed flick spins the board a little faster than Skate 3 (1.15x), a lazy one slower, down to 0.4x. |
| Flick Sensitivity | How much the flick's speed changes the trick's speed (0-200 %). |
| Manual Catch | On: the board is caught when you let the right stick go back to the middle. Hold the flick and the board keeps flipping (double, triple, quad); still holding when you land means landing on a flipping board, and you bail. Off: Skate 3 catches the board for you just before you land. Kickflips and heelflips, and their nollie versions, can be held. The other flips catch as they always do. |

**Grinds**: **Grind Magnetism**, 0-200 %. This is how far a grind reaches out for your board in the air and how far the game steers you onto it. At 0 % you have to land on the rail yourself. Above 100 % grinds reach further, but the game never pulls you onto them faster than Skate 3 does.

**Assists** (On = Skate 3)

| Row | Off means |
| --- | --- |
| Auto Revert | A board landed off-line is not turned back to the way you are going: it slides until you sort it out. |
| Air Auto-Align | Your body is not spun round to line up with the landing: only the left stick turns you. |
| Grind Air Assist | No steering onto the grind in the air. |
| Auto Push | No automatic pushing (Easy has it; Normal and Hardcore do not). |

**Camera**: Camera Height, Camera Distance and Field of View for the follow camera (a lower, wider camera like Skater XL's).

**Presets**:

- **Realistic** is the mod's starting point: switching the mod on with nothing saved gives you this. It is tuned towards real
  skating: lower, quicker ollies (75 % pop, 110 % gravity), gentler pushes and top speed, wheels that roll on, slower spins,
  cleaner landings, a manual you have to hold, Manual Catch, the flick setting the trick's speed, less grind snap, no auto revert or
  auto push, and a lower, wider camera. Grinds need a truer line than in Skate 3 (an ollie that only just reaches a rail no longer
  snaps onto it): raise Grind Magnetism if you want Skate 3's reach back.
- **Skate 3 Default** sets every value back to the game's own (the mod stays on).
- **Krinsher Realistic** is Krinsher's own Realistic set from his table: his tunables at his values, the percentage sliders at
  100 % (see [Krinsher's Tunables](#krinshers-tunables)).
- In the window: pick one and press **Load**. In Pad Settings > Presets: press A on it. You can change any row afterwards.
- Saving: the window's **Save** (above), or in Pad Settings > Presets **Save New Preset** (a name you type: letters, digits and
  spaces). There, **Saved Preset** picks one of your saved presets and **Load Preset** uses it.

Preset files are plain text in `local/mod-data/realistic-mod/presets/` (one `.txt` each), so you can share them, edit them by hand, or
drop in someone else's. The game lists the folder when the mod starts, so switch the mod off and on to pick up a file you just added.
A preset file looks like this:

```
format	1
name	My Setup
gravity	115
pop	80
manual_catch	on
```

Numbers are percentages of Skate 3's own value (100 = the game's). Switches are `on` or `off`. `key = value` works as well as a tab.
A setting the file leaves out is the game's own value. The keys are the ones a saved preset lists (gravity, pop, push, top_speed,
rolling_friction, carve, air_spin, board_weight, landing_tolerance, powerslide_friction, manual_wobble, trick_speed, flick_sensitivity,
grind_magnet, camera_height, camera_distance, camera_fov, flick_speed, manual_catch, auto_revert, air_align, grind_assist, auto_push).

Recordings and online:

- **Demos and TAS runs.** A demo, a clip you save (F9 / F10) and a TAS run all record the mod's settings. This includes every change
  you made during the run, with the moment you made it. Playback always uses the recorded settings, never yours. So a run made with
  the mod replays exactly, and so does one made without it, wherever it is played.
- **Online.** Online play uses stock Skate 3 physics unless the game's host allows custom physics: pause menu > Host Actions >
  **Allow Custom Physics** (the row then reads Disable Custom Physics). Each player's game simulates only its own skater, so with
  it on every player who runs the mod skates with their own settings and everyone else stays stock; every player in the game sees
  "The host has allowed custom physics." and the same when it goes off. The host can change it at any time, in a round too, and it
  stays when the game moves to another challenge. The row shows only on a server with the Custom Physics option (the Skate 2 Rust
  port's server from its `custom-physics` branch on); on any other server there is no row and play stays stock.
- **Party Play.** Party Play is always stock: its Difficulty (Easy / Normal / Hardcore) sets the physics for the whole party.

### Krinsher's Tunables

The **Tunables** tab of the settings window (and **Pad Settings > Krinsher's Tunables** on a pad) holds Krinsher's sliders and switches.
They come from his Skate 3 realistic mod: every slider and switch in the Tunables group of his Cheat Engine table *Reflipped*
(made by Krinsher & matt for the PS3 game under RPCS3) that this port has a value for. Thanks, Krinsher.

- **The groups:** Pop & Plants, Grind, Riding, Gravity, On Foot, Ragdoll, Hall of Meat, Animation, Camera, and Look & Misc. A group's
  rows keep his names and his sub-groups (Pop height, Footplant, Hippy jump, the five Hall of Meat poses and so on).
- **How the numbers read:** each slider shows the game's own number, not a percentage. For example, High pop height reads 1.71 and
  Fall damage reads 11.2. The mark on the track is the game's value, and right click or a double click puts it back.
- **Sliders that read 1.00:** these multiply the game's own value. This is used where his table has no number for the setting, or where
  it covers a curve or a set of numbers (Grind friction 1 and 2, Jump Forward Amount, Far Cam, the clip speeds).
- **They work with the percentage sliders:** Krinsher's Gravity, Push force and Push top speed multiply with the Gravity, Push Strength
  and Top Speed percentages, and his Spin speed multiplies with Air Spin Speed.
- **Presets:** a preset file lists the tunables you changed as `k.<key>` lines, in the game's numbers, with his name as a comment.
  For example `k.high_pop	2.1	# High pop height`.
- **Krinsher Realistic** (a built-in preset, under Presets in the window and on the pad page): his own Realistic set, the values his
  table's Ctrl+R hotkeys write and the switches Ctrl+R turns on. The percentage sliders stay at 100 %. Most numbers are his as they are
  (Gravity -12.5, Push top speed 15, Fall damage 4.5, Jump Height 12.5 ...). Where this port's slider measures something other than his
  number, it holds the same change: his Pinch amount goes 0.25 -> 0.4 (x1.6), so here 40 -> 64. Three are stand-ins: **Bail timer** 120
  (his 9999 means "never by itself"; his Hall of Meat Bail Timer, 100 s, puts you back either way), **Camera Shake Multiplier** 5 (his
  change is x75, past the slider; his set turns the speed shake off anyway) and **Jog Speed** 4 (his walk is 1 and his own jog-button
  script raises it to 4; this port has no jog button). General friction slow stays the game's own: his Vanilla number for it is 0, so
  his change cannot be read as one of this port's.
- **Demos and TAS runs** record them like everything else. Online play is stock unless the host allows custom physics; Party Play is stock.

What his table has that this port does not: the readouts (Current speed, the Ground Detections times), the switches that only turn his
own scripts on (Movement Speeds, Jog), the Replay zoom limits (Community Edition already unlocks the zoom), the loading-symbol colours,
Difficulty, Hall Of Meat Mode and Camera Angle (Game Settings has them), the dropper camera ids, Skate 2 Ragdoll, and settings for the
Hall of Meat screen effects (bone x-ray, its colours and brightness): the port draws those as Skate 3 does. It does not draw the open-world
depth of field or the x-ray fade, and its water has no normal size. The research notes list each one: research/modding/REALISTIC_MOD.md.

## Graphics Overhaul's menus

Open **Options > Mods > Graphics Overhaul**. Enabled controls the whole mod. Its settings are grouped by purpose.
Its pages open as a side bar at the left edge, with the game behind them neither blurred nor darkened, so each change shows
at once (the Weather mod's page does the same).

While **Game Settings > Video Settings > Performance Mode** is on, Enabled reads **Paused**: the game is drawn for speed, with
its own lighting and none of the overhaul's. Your Graphics Overhaul settings are kept and come back when Performance Mode is
off. Performance Mode also uses simpler shading (no shine or reflections; the sky and water keep theirs), and draws without
shadows, bloom or anti-aliasing (from the next start), with the world's detail only within 300 m; the resolution stays the
window's. It is `performance_mode` in `config.ini` and the launcher's game settings.

- **Lighting & Shadows** holds Dynamic Lighting, Dynamic Shadows, Sun Temperature, Street Lamps, Lamp Brightness, Lamp Temperature and Light Bloom.
  - Dynamic Lighting lights the scene from the active sun and sky. Turn it on to see Sun Temperature on terrain with baked lightmaps.
  - Street Lamps can be Auto, On or Off. Auto turns them on under a dark custom sky. Lamp Brightness sets their output and Lamp Temperature sets their colour, including the glow. Hold A on Lamp Temperature to pick any colour for every lamp instead (the Lamp Editor's colour page: Apply keeps it, Use Kelvin goes back to the Kelvin, Cancel leaves it as it was); the row then reads Custom Colour, and left/right go back to the Kelvin steps. The colour is saved beside the Kelvin as `lamp_colour_hue`, `lamp_colour_saturation` and `lamp_colour_value` (a hue below 0, or none saved, uses the Kelvin). Light Bloom controls the halos around lamps and neon markers.
  - Both temperatures go from 2000 K to 12000 K in 500 K steps and offer the original colour as Default. [Colour temperature approximation](https://tannerhelland.com/2012/09/18/convert-temperature-rgb-algorithm-code.html)
- **Sky & Fog** holds Sky, Sky Lighting, Sky Rotation, Sky Brightness and Fog (the weather is its own mod since 2026-12-05: [Weather](#weather)).
  - Sky lists Retail and the panoramas you imported. It accepts `.hdr` and scanline `.exr` with no compression or RLE, ZIP, ZIPS, PIZ, DWAA or DWAB. The game shrinks panoramas over 8192 x 4096 while loading. A file it cannot read falls back to the retail sky, says why in a popup and logs `HOST_SKY ... could not be read`.
- **Water** sets how the sea looks (the harbour at Industrial, the reservoir at University, the sea on the horizon). It needs
  **Reflections** on **Live**, which this page repeats (with the other two sources every water is the game's own).
  - **Water Shader** Off gives every water its retail look while the rest of the overhaul (its live reflections included) stays on:
    no mirrored reflections, ripples or sea shader on the pools, rivers, fountains or the sea, the retail sea's own reflections
    back, and the water reflecting the game's own environment maps instead of the live reflections. The settings below are
    kept for when it is on again.
  - **Water Quality** picks Off (the same as Water Shader Off), Low, Medium, High (the default) or Ultra and sets everything
    below to match. Change any of them after and Water Quality reads Custom.
  - **Ocean** gives the sea its own surface: waves, reflections of the harbour, ships and cliffs, the sun's highlight. Off, the
    sea gets the same ripples as pools and fountains.
  - **Reflection Detail** is the size of the mirrored picture on the water: Low, Medium, High or Ultra. It costs the most of
    any water setting; Low is a quarter of High.
  - **Fine Waves** adds the smaller waves and the chop. Off keeps half the waves.
  - **Shore Foam** laps along seawalls and banks and round pier pilings.
  - **Caustics** ripple the sun's light reflected by the water over pier undersides, pilings and walls just above it.
  - **Sun Glitter** sparkles where the sun reflects.
  - **Whitecaps** break on the tallest waves.
  - **Crest Light** lets the sun shine through the waves' crests.

| Water Quality | Reflection Detail | Fine Waves | Shore Foam | Caustics | Sun Glitter | Whitecaps | Crest Light |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Off | the game's own water (the other settings are left as they are) | | | | | | |
| Low | Low (640 x 360) | Off | Off | Off | Off | Off | Off |
| Medium | Medium (960 x 540) | Off | On | Off | On | Off | On |
| High | High (1280 x 720) | On | On | On | On | On | On |
| Ultra | Ultra (1920 x 1080) | On | On | On | On | On | On |

- **Enhancements**
  - **Scene Refinements** reduce shimmer on distant foliage and help scenery keep its detail as you move across streaming boundaries. They also soften cloth shine, tame distant truck highlights, vary window reflections with viewing angle, and add subtle haze, night sky fill and ripples along translucent water. They use the existing render passes.
  - **Reflections** picks what reflective surfaces show, from the best looking to the cheapest:
    - **Live** reflects nearby scenery in water and other reflective surfaces. Ripples follow spillways and waterfalls. The two closest visible water levels can show mirrored scenery, while steep and distant water use the live environment cube. Water remains visible when surrounding scenery switches to low detail.
    - **Baked Cube Maps** draws nothing extra each frame: glass, shiny props and wet ground show pictures of the map taken ahead of time, relit by the light now, where the map has them (otherwise the game's own cube maps). The water is the game's own.
    - **Game Cube Maps** is for slower computers: the game's own cube maps everywhere, and in rain the wet ground reflects the sky alone instead of the scene. The water is the game's own.
  - **Foliage Season** recolours retail foliage with Original, Spring, Summer, Autumn, Winter or Cherry Blossom palettes (Cherry Blossom: pale-to-mid pink canopies that vary from tree to tree; trunks keep their colour). Winter gives foliage a muted colour. The same trees and leaf animation carry through each season.
  - **Subsurface Skin** softens the transitions from light to shadow on skin. Thin edges such as ears and fingers pick up a reddish tint from backlighting.
  - **Neon signs** keep their glow at night: the retail lit signs (every `incandescent` material: neon, backlit signs, the stadium
    ticker, video screens) are drawn at their own brightness whatever the sky, and the neon tubes of the two sign pages drawn as
    plain walls (University's OPEN / LUNCH / GATE page, DownTown's BREWERY) show at their own colour. Not a setting.
  - **Neon Indicators** give challenge arrows, race markers and other location guides a tube glow. Nearby surfaces and characters catch their colour. The indicators follow the HUD glow colour where applicable. Light Bloom sets the halo strength.
- **Editing Tools** holds Lamp Editor and Glow Painter. Lamp Editor works with placed lights. Glow Painter adds emission to textures.
- **Presets** starts with **Save New Preset**. Give the current look a name to add it to the saved list. Choose a saved name and press A on **Load Preset** to restore it. Presets store the sky, lighting, shadows, fog, bloom, foliage, water and enhancement settings. Saved fixtures and painted glow stay in the district. Presets that use an imported sky need that sky to stay in the profile.

**Street lamp lists.** Since 2026-11-30 the game no longer finds street lamps by their shape: a map has only the lights its
list, its custom-map lights or your painted bulbs give it (the Skate 1 and Skate 2 maps have no list, so no lamps). A list gives
one district its lights. The lists that come with the game are in `modding/data/lamps/<District>.txt` and are compiled into the exe;
your own list in `local/mod-data/graphics-overhaul/lamps/` wins over them. One light per line:

```
# a comment
x y z                 a lamp (world metres: the light just under the lamp's head, shining all round)
x y z size            the same with a size: 0.5 Small, 1 Medium, 2 Large
x y z dx dy dz        a spotlight shining along (dx, dy, dz): a 35 degree cone, about 70 m
x y z dx dy dz size
auto                  alone in the file: no lamps (it used to mean the lamps found by shape)
```

A list with no lights (only comments) means no street lamps at all. Since 2026-11-30 the built-in lists have no street lamps,
so you can paint the bulbs instead: University keeps only its 8 floodlights (spotlights), and DownTown and Industrial are
empty (they had no floodlights). The old lists are backed up in `G:\Skate 3 recomp\Lamp Backups\<District> 2026-11-30`
(local, not in Git).

**Lamp Editor.** Turn it on in Options > Mods > Graphics Overhaul > Editing Tools to enter freecam. The editor lights the scene during the session and restores Street Lamps when you leave.

| Controller | Keyboard or mouse | Action |
| --- | --- | --- |
| Sticks | WASD and IJKL | Fly and aim the camera |
| D-pad up/down, RT | Space/Ctrl, Shift | Raise/lower and boost the camera |
| A | Enter or click Place light | Place the active fixture at the crosshair |
| RB | Tab or click Fixtures | Open the fixture library |
| Hold LB, then tap A to paste | Hold F and tap Enter, or click Hold to copy and then Paste | Paste copies of a light at the crosshair |
| X | G or drag the light in the scene | Move the selected light |
| Y | Y or click Edit light | Inspect the light at the crosshair |
| Y, then Aim | Click Aim in the inspector | Aim a spotlight, flood, softbox, or tube |
| Click the right stick | Delete or click Delete nearest | Delete the light closest to the free camera |
| B | Esc or click Back/Cancel | Cancel the edit, close the panel, or leave the editor |

Fly and aim with the regular freecam controls while placing, moving, duplicating, or aiming a light. Press A or Enter to accept the crosshair target. A surface placement sits just above the surface. With clear space ahead, the light sits six metres in front of the camera. A new beam faces out from the surface. To redirect an existing beam, use Aim, point at the subject, and press A or Enter. Hold LB while looking at a light, or with a light already selected. Each tap of A places another copy at the crosshair while you fly around. Releasing LB ends the paste session. With the mouse, click Hold to copy to start, then click Paste or drag and release for each copy. Use B, Esc, or Done to finish. Placed copies keep the source's colour, intensity, size, reach and direction.

The library offers five fixtures. Point lights spread evenly. Spotlights give a circular beam. Floodlights wash a wider horizontal area. Softboxes illuminate from the front with broad, soft falloff. Tubes light from along a line, and Size changes its length. Softbox and Tube are fill lights. Their renderer approximation skips hard character shadows. Spot and Flood have an adjustable Spread. Each fixture has separate Reach, Size and Intensity controls.

Click or drag on the colour wheel, use a swatch, or adjust the Hue, Saturation and Brightness sliders. On controller, use up/down to select a slider and left/right for small changes, or hold the right stick horizontally for continuous adjustment. Apply to keep the preview, Cancel to restore the previous colour, or Use Kelvin to use the global Lamp Temperature again.

Each placement and paste saves immediately to the playtest profile's district file. Deletions and accepted edits save immediately too. If the main file is locked, the editor writes a recovery copy beside it and retries the main save. A saved light can have a trailing style suffix: `| hue saturation value intensity cone [form range]`. The original numeric coordinates and directions still load. Hue, saturation and value are fractions from 0 to 1 (`-1` hue inherits Lamp Temperature), cone is a half-angle in degrees, and range is the reach in metres. Form values are 0 for radial or circular spot, 1 for flood, 2 for softbox, and 3 for tube. Zero range preserves the original size-based reach.

### Glow Painter

In the district, open Options > Mods > Graphics Overhaul > Editing Tools and turn on Glow Painter. The game opens freecam. Click a world texture to select it, then hold the left mouse button and paint directly on the surface. Brush radius starts at four mask texels and goes down to one for thin strokes. Glow sets the strength, from 2 % to 100 % (the left half of the slider is for subtle glows). Painting moves the glow toward the brush's Glow, so painting over a stroke with a lower Glow tones it down. Use Pick texture to switch targets, Erase to remove paint, and Undo to reverse the last stroke. Done or Esc closes the painter.

Click **Colour** to choose a swatch or drag Hue, Saturation and Brightness for a custom colour. The preview shows the colour of your next stroke. You can paint different colours on one texture. The brush paints a bright core and a halo that spreads around the visible stroke, including when the game's regular bloom is off. The upper end of the Glow slider gives a stronger halo.

**With a controller** the painter aims at the centre of the screen: fly with the usual freecam sticks, A picks the texture you aim at, then hold A to paint (or erase) while you look across the surface. LB / RB make the brush smaller / bigger, X switches Paint / Erase, Y picks another texture, Back undoes, the left stick click changes Light, the right stick click twice clears the texture, B closes. Moving or clicking the mouse goes back to mouse painting.

**Lamp bulbs (Light).** Each painted texture has a Light setting: Off, Small, Medium (the default for a new texture) or Large. With Light on, the texture is a street lamp: paint the bulbs on one lamp post and every post in the district that uses that texture gets them. The painted bulbs glow only when the street lamps are lit (Street Lamps Auto / On / Off, in the Lamp Temperature's colour), and each painted bulb on every placed post is a street lamp light with the Street Lamps settings: Lamp Brightness, Lamp Temperature, the skater's lamp shadows and Light Bloom. Light sets its size (reach), as the Lamp Editor's Small / Medium / Large, and the paint's Glow sets how bright the light is (Glow squared: 50 % gives a quarter of the light). Bulbs painted in a saturated colour light in that colour; white or warm paint follows Lamp Temperature. All the bulbs of one lamp (within 2.2 m across and 1 m in height) are one light, as the old street lamps were, so more lamps stay lit at once. While either editor is open the street lamps stay lit, so you can see the bulbs by day. Light Off keeps the original behaviour: the paint glows day and night and lights nothing. Painted lamps join the district's lamp list, if it has one. Clear removes the selected texture's paint (press it twice; Undo brings it back).

Materials that share the same texture within the district share the paint. Finishing a stroke saves it locally to `local/mod-data/graphics-overhaul/glow-paint/<District>.s3glow` (version 3 stores each texture's Light; version 1 and 2 files still load, with Light Off). The paint persists after closing the editor or travelling away and back. Original intensity-only saves open as light blue and keep their saved brush shapes. Use the Lamp Editor for separate light cast onto nearby walls or the skater.

All Mart uses sharpened, upscaled copies of its storefront atlases, shop neon and mall banners. Their colored lettering and graphics glow automatically when the district loads. Large filled panels emit less bloom so their graphics stay readable. The sign faces also cast short-range colored light onto nearby surfaces and skaters. Hand-painted strokes can still override the automatic glow where they overlap.

## Custom cosmetics

Your own textures on the game's decks, shirts, pants, hats, shoes and socks, as new items in Edit Skater. To model your own clothes,
props, piercings and accessories in Blender, on the game's own skaters, use the cosmetic kit (docs/COSMETIC_KIT.md): its Export button
makes the whole pack. A cosmetics pack is a
launcher mod of type `cosmetics_texture`:

```text
info.json
thumb.png              the launcher's picture of the pack (and a one-item pack's picture in Edit Skater)
mod/
  my_deck.png          the item images (PNG or JPEG), and any thumbnails
```

```json
{
  "id": "my_decks", "name": "My Decks", "version": "1.0.0", "author": "you",
  "type": "cosmetics_texture",
  "cosmetic_data": [
    { "image_file": "my_deck.png", "model": "skateboard", "name": "Skull Deck",
      "cosmetic_category": "skateboard", "thumbnail": "my_deck_thumb.png" }
  ]
}
```

One entry per item:

| Field | |
| --- | --- |
| `image_file` | The texture, under `mod/`. It replaces the model's diffuse map, so it uses the same layout: a deck is the grip on the top half, the graphic on the bottom half and the ply edge in a strip down the right. Any size (it is scaled to at most 2048 a side); the game's own are 512 x 512. Only its colour is used: with the game's shading the item keeps the retail item's gloss (the game keeps that in the diffuse map's alpha), so a deck stays matte wood and grip; for your own gloss use PBR maps. |
| `model` | What it goes on: an alias (below), the game's model name (e.g. `windbreaker_closed_male`) or its id (`0x9ca4448c26d404ce`). Skate 2, Skate 1 and marquee items work too, by the code Edit Skater copies (Ctrl+C on the item): `0x<model>:0x<variant>`, the model and its `material` in one. |
| `name` | The name in Edit Skater (default: the image's file name). |
| `thumbnail` | Optional: the picture in Edit Skater's grid. Default: the pack's `thumb.png` when the pack has one item, else the image itself (so the items of a bigger pack stay told apart); any item can name `thumb.png` too. |
| `cosmetic_category` | Optional: a check that the model is that kind of item (`skateboard`, `shirt`, `pants`, `hat`, `shoes`, `socks` ...). `comsetic_category` is read too. |
| `material` | Optional: which of the model's own variants gives the other maps and the fit (an id from `skate3_cosmetics_tool list`). |
| `id` | Optional: keeps the item the same when you rename its image (a saved skater wearing it finds it by pack id + this). |
| `normal_file`, `roughness_file`, `metallic_file`, `ao_file`, `emissive_file` | Optional PBR maps (below). |
| `normal_format` | `directx` (default: green points down) or `opengl` (green up). |
| `shading` | `pbr` or `game`. Default: `pbr` when the item has any PBR map, else `game`. |

**PBR maps.** Give an item the maps a PBR texture set comes with (Substance Painter, Blender, Quixel ...) and it is drawn with
the game's PBR material instead of the retail character shader: physically based metal / roughness shading with your normal map,
under the scene's sun, shadow and sky, then the game's own exposure and tone curve, so it sits with the rest of the skater.
Name them after the image and they are picked up without listing them in info.json: for `tee_basecolor.png` (or `tee.png`):
`tee_normal.png` (also `_normal_dx`, `_nrm`; `_normal_gl` / `_normal_opengl` = OpenGL green), `tee_roughness.png` (`_rough`),
`tee_metallic.png` (`_metalness`, `_metal`), `tee_ao.png` (`_occlusion`), `tee_emissive.png` (`_emission`). The colour suffix
(`_basecolor`, `_base_color`, `_albedo`, `_diffuse`, `_color`, `_col`) is dropped from the name. Grey maps (roughness, metallic,
ao) are read from their red channel. A missing map means: flat (no normal map), roughness 0.8, not metallic, no occlusion, no
glow. The emissive map glows with its own light (night and sky do not dim it). The base colour's alpha cuts the item out where
it is under half opaque. `"shading": "game"` keeps the retail shader with your image as its colour instead.

The aliases: `skateboard` (or `deck`), `wheels`, `trucks`; tops `shortsleeve_*`, `longsleeve_*`, `tanktop_*`, `polo_*`,
`buttonshirt_*`, `longsleeve_buttonshirt_*`, `hoodie_*`, `zip_hoodie_*`, `sweater_*`, `jacket_*`, `windbreaker_male`; pants
`jeans_*`, `skinny_jeans_*`, `baggy_jeans_male`, `cargo_pants_male`, `sweatpants_female`, `shorts_*`, `cargo_shorts_*`; hats
`cap_*`, `cap_backwards_*`, `snapback_*`, `trucker_hat_*`, `beanie_*`, `bucket_hat_*`, `helmet_*`; `shoes`, `hightops`; socks
`socks_*`, `knee_socks_*` (`*` = `male` or `female`: Edit Skater shows an item only to that gender); props `cigarette` (at the
lips) and `backpack` (Accessories > Props, `"cosmetic_category": "props"`); wrist items `wristband`, `watch_*`,
`bracelet_female`; rings `ring_*`; necklaces `necklace_*`, `chain_*`, `pendant_*`; `glasses_*`, `sunglasses_*`; the tee under an
open top `undershirt_*`. The table with each one's model is in `research/modding/CUSTOM_COSMETICS.md`. A variant's id alone works
as `model` too (the model that offers it, with that variant).

**Item codes.** Edit Skater shows a Ctrl+C key at the top left over
its item lists: Ctrl+C copies the code of the item the highlight is on (not the one worn), `0x<model>:0x<variant>`, and shows it
for a few seconds. Paste it into the Cosmetic Builder's Model box (it fills Variant too) or a pack's `model`: any item works,
Skate 3's own, Skate 2's, Skate 1's and the marquee characters' (a Skate 2 / Skate 1 item needs that game's files set up, as in
Edit Skater). A pack item on one of those is fitted to the skater as the item itself is and is listed under Custom Cosmetics in
the Y filter. `skate3_cosmetics_tool template <code> OUT.png` writes that item's own texture to paint over (its layout), and
`skate3_cosmetics_tool list <text or id>` names it, its gender and its variants (marquee items always, Skate 2 / Skate 1 ones when
those games are set up).

**Export Assets.** In the launcher's sidebar: type an alias (`skateboard`,
`cigarette`, `backpack` ...) or paste an item code, pick GLB or OBJ, and Export... asks where to save it. The game writes the item's
model out of your own game data (its LOD 0 in the bind pose, in metres, y up) with the variant's texture: inside the `.glb`, or a
`.mtl` and a `_diffuse.png` beside the `.obj`. The same from a command line: `skate 3.exe --hidden --export-asset ITEM glb|obj OUT`.

**Installing.** In the launcher's Mods page: Import SCE (an `.sce`, a `.zip` of the same layout, or drop the pack's folder on
the window), then tick it. At the next launch the launcher copies the enabled cosmetics mods into the `cosmetics` folder beside
`skate 3.exe`, and takes out the ones you switched off or uninstalled. The items are in Edit Skater > Merchandise, first in the grid
of their kind (Decks, T-Shirts, Pants, Hats ...), with their own name and thumbnail; they are never tinted or locked. An
item on a model the game has wear styles for gets them with the same image (the styles are other models with the same UVs):
a tee's low hem, sleeves pushed up, a shirt or jacket open, a hood up, a cap or snapback backwards, 45 degrees left or right,
pulled down or with headphones. Pick the item, then Edit Clothing's wear style row. A tee goes under an open jacket, a zip
hoodie or an open shirt too: with one of those on, Edit Clothing has an Undershirt row that opens the T-Shirts list. Every custom item can be recoloured,
shoes and decks too: Edit Clothing's colour rows multiply the whole image by the colour (draw an item in white or grey where
you want the colour to come through; until a colour is picked the item keeps its own colours). The game's own items can be
recoloured the same way (hats, tops, pants, socks, shoes, decks, trucks, wheels, glasses, wrist items, necklaces, rings and
piercings); items the original game already colours keep its two-tone colours.

An item can also bring its own shape: `"mesh_file": "skirt.glb"`, a glTF binary exported from Blender, skinned to the game's
skeleton. Its `model` is then the game item it stands in for (which menu, which gender, and which arms and legs show with it:
a skirt on `retro_shorts_female` shows the legs from the thigh down). `tools/blender/cosmetic_garments.py` sets up a Blender file
with your game's body to model against and weights and exports the garment for you. A top shows the skater's own skin wherever
it leaves the torso bare (an off-shoulder neckline, a cropped hem); `"skin_mesh_file"` gives it your own torso skin mesh. Where
that skin meets the head's lower edge it is tied to whichever head the skater has, so no gap opens along the neck when she moves.
`"base_under": true` draws the game item it stands in for underneath it as well, in its colour: a skirt on `retro_shorts_female`
wears the game's short shorts under it, so a low camera sees shorts, not the gap between the legs and the torso (the parts of
the shorts the skirt hugs are left out so they never poke through). `"base_under_material": "0x..."` picks another of the
item's variants for it. `"cloth": true` makes an item's own mesh sway like the game's loose clothes (the game's own cloth
system: the top 3.5 cm stays put, the hem may swing up to 4 cm from where the skeleton puts it, never into the body behind it);
a number instead of `true` is that sway in metres (`"cloth": 0.06`).

**Props.** An item with its own mesh can go in another Edit Skater list than its model's: `"slot"` is `props` (Accessories >
Props), `belt` (Accessories > Belts), `piercing` (Back Alley Pete's > Piercings), `wrist`, `ring`, `necklace` or `glasses`. Its
`model` then only lends the skeleton binds, the body-shape sliders and the gender: a head for what the head wears (piercings
follow the face sliders), jeans for something on the hips. A piercing names its place with `"location"`: `ear_left`,
`ear_right`, `brow_left`, `brow_right`, `nose_left`, `nose_middle`, `nose_right` or `lip` (its row under Piercings; left is the
skater's left). Piercings, props, rings, necklaces and wrist items can be worn several at once. `"style_of"` makes an entry a
wear style of another entry of the pack (its `id`): the grid shows that item once and Edit Clothing's wear style row (X in a
multi-select list) switches between them, e.g. headphones on the head or round the neck. `"rope": true` makes the cloth a chain's
or a wire's: every point keeps its place in its link or the wire's round, the pieces hold each other, and it is stiff (2.5 cm
unless `"cloth"` says). `"over_clothes": true` lays the item over whatever top and trousers are worn: the parts of it a top
or trousers would cover are moved out through them (an earbud wire over a T-shirt or a hoodie, a wallet chain over baggy jeans),
and stay on the skin when nothing covers them. Gloves (a wrist item with its own mesh) hide the hand under them. The game's skeleton is the same for men
and women, so one mesh per gender is enough: `tools/blender/cosmetic_props.py` exports a workspace's items for both, fitting the
other gender's copy to that body (see its header), with `info.json` for the pack.

A shape made from a game item that keeps its UV layout (a crop cut from the female tee) can be a new wear style of that item
instead: `{"model": "shortsleeve_tshirt_female", "wear_style": true, "mesh_file": "crop.glb", "name": "Crop"}` (no `image_file`).
Every print of the tee, and every pack item made on it, then has the crop in Edit Clothing's wear style row beside the game's
own styles, each drawn with its own textures. Export it with `finish YOUR.blend OUT --style-of shortsleeve_tshirt_female` (no
weights needed: the game gives each vertex the tee's own). A skater saved in a wear style whose pack is gone wears the same
print in the game's shape.

A pack with shapes installs like any other (Import SCE, or `sce_tool.py pack` below): the launcher checks each `mesh_file` and
`skin_mesh_file` is a `.glb` in the package, and the `wear_style`, `base_under`, `cloth`, `slot`, `location`, `style_of`, `rope`, `over_clothes`
fields, by the game's own rules.

A pack folder you put in `cosmetics` yourself (without the launcher) is read too, and the launcher leaves it alone. A skater saved
wearing an item whose pack is gone wears that slot's default part instead.

**Online.** Other Community Edition players see the pack items you wear even without your pack, on a server that carries custom
items (the Skate 2 Rust port's server with the custom items extension; research/ONLINE.md "Custom items between players"): your game
sends each item once through the server (its pictures at most 1024 pixels a side, its meshes as they are, at most 8 MiB an item), and
theirs checks it and builds it onto your skater. They are not added to their Edit Skater. Skate 2 players and servers without the
extension see you as before.

**Full characters.** A pack entry with `"character": true` is a whole skater in one `.glb`: its own body, clothes and hair, on a
skeleton you may reshape. Pick one in Edit Skater under **Body Mods > Characters** (the first row once a pack brings one; **None** gives
you your own skater back, dressed as you left them). Your board stays yours, and the Merchandise and Body Mods rows say "hidden under
your character" while one is picked.

```json
{"id": "robot", "name": "Robot", "character": true, "gender": "male", "mesh_file": "robot.glb", "thumbnail": "robot_thumb.png"}
```

The `.glb` has one armature with every mesh skinned to it (or parented to one of its bones), UVs on every mesh, glTF PBR materials
with their pictures in the file (at most 16 materials, 250,000 points and 255 bones). Bones named as the game's (Hips, Spine, LeftArm
... as the Blender kit's skeleton names them) are animated by the game. You may move them, which makes the character taller, shorter or
longer-armed: the game turns each bone as it turns its own and places it from your bone positions, and the hips are raised or
lowered by your difference, so longer legs still stand on the board. Bones of other names (a tail, ears, a chain) must hang under a
game bone and follow it. `gender` is the game skeleton it was made on. The Blender kit makes these: its **Full Character** panel
(docs/COSMETIC_KIT.md) starts from the game's skater, checks the rules above and exports the pack.

Online, other Community Edition players see your character on a server that carries custom items: it goes as items the server
already takes (its skeleton, then each material). Over 50,000 points it is not sent and others see the default skater, and so does
anyone who turns **Custom Meshes** off in Mods > Other.

**Cosmetic Builder.** The launcher makes packs for you (the
Cosmetic Builder button in the sidebar): name the pack, add items, pick each item's model from the alias list, drop its images
on the Base colour / Normal / Roughness / Metallic / Ambient occlusion / Emissive / Edit Skater picture slots and the pack picture
on its slot. The form is checked as you type (the launcher's own pack checks). Render Preview has the game draw the item: it
starts `skate 3.exe` hidden in Edit Skater's set, puts the item on a new skater of its gender under the camera of its Edit Skater
grid and saves eight views as the skater turns (about ten seconds; the slider turns the skater). Make Edit Skater Picture has the
game make the item's grid picture as its own are made: the item worn by the skater, cut out on a transparent background and close
on the item (arms hanging, no board; a hat with the head bowed so the crown shows; shoes from the front left; a deck on its own,
turned diagonal), 256 x 256, into the item's Edit Skater picture slot (and the pack picture when that is empty). Each kind
of item has its own camera, set up in Blender against the game's own pictures (`tools/blender/cosmetic_picture_cameras.py`). In Edit
Skater's grid a custom item's tile shows the S3CE badge where a DLC item's shows the DLC icon (the tick once it is worn).
Install & Enable installs the
pack in the launcher and ticks it; Export .sce writes the file to share; Save Project keeps the form with your images where they
are; Open Pack loads an `.sce`, `.zip` or pack folder to change it (its items keep their ids, so skaters wearing them still find
them). The game side is `skate 3.exe --cosmetic-preview OUT [--cosmetic-preview-angles N] --cosmetics-dir DIR`: every item of
the packs in DIR as `OUT/item<i>_<k>.png`, with `OUT/preview.log`; `--cosmetic-thumbnail OUT` instead writes each item's picture
as `OUT/item<i>_thumb.png`.

**Making one.** `skate3_cosmetics_tool` (built with the game) works on your own game files:
`aliases` (each alias's model), `list [text]` (every model, its id and its variants), `template <model> out.png` (the texture an
item of that model replaces, to paint over), `check <pack folder>` (what the game makes of a pack). Packing:
`python launcher/tools/sce_tool.py pack <folder> my_pack.sce`. The examples: `launcher/examples/example_texture_asset_mod` (a
deck) and `launcher/examples/example_pbr_cosmetics` (a test-pattern tee with PBR maps found by name).

The game reads `local/cosmetics` when started from a checkout, the `cosmetics` folder beside the exe in a game folder, or
`--cosmetics-dir DIR`; `--no-cosmetics` reads none. The game log says what each pack gave (`CUSTOM_COSMETICS ...`).

**CFSS Importer.** The launcher's CFSS Importer tab takes a `.cfss`, the RPCS3 skater package format: a zip of `config.json`,
`skater.png`, `ALIAS_SKATER/SKATER.P` (a PS3 profile save) and `CHARACTER_TEXTURES/0x<id>.psg` (PS3 textures, DXT1 / DXT3 / DXT5 or
linear A8R8G8B8, each standing in for the game's Create-A-Skater texture `<id>`). Each texture becomes a pack item on the item it is
the texture of (the one the save's skater wears, else the first the game lists), in a pack `cfss_<file name>` that is installed and
enabled; `skater.png` is the pack's picture and `config.json`'s `desc` its description. Player 1 of the save becomes a Swap Skater
setup named after the file, wearing those items (Career > Edit Skaters > Swap Skater). Importing the same file again replaces the
pack and that setup. A painted face (a head's texture) and normal maps are skipped and listed in the result; the rest still
imports. The game does the work: `skate 3.exe --import-cfss FOLDER NAME PACK_OUT` (an unpacked `.cfss`; the log line
is `IMPORT_CFSS ...`).

## Replay FX packs

Looks and cameras for the Replay Editor, like Skater XL's graphics / camera presets: a pack is an `.sce` mod of type `replay_fx`
(or the same folder put in the game's FX folder by hand). Its **presets** appear in the editor's FX tab (a click lays one over the
timeline as a clip with an intensity and fades); its **cameras** in the Cameras tab (a click keys that camera at the playhead, with
its shake and the preset it brings).

```json
{
  "id": "my-looks", "name": "My Looks", "version": "1.0.0", "type": "replay_fx", "author": "me",
  "presets": [
    {"id": "teal-orange", "name": "Teal Orange", "category": "Colour",
     "lut": "luts/teal_orange.cube", "lut_strength": 1.0, "look": {"contrast": 1.05, "vignette": 0.2}},
    {"id": "camcorder", "name": "Camcorder", "category": "Film", "overlay": "overlays/rec.png", "overlay_opacity": 0.9,
     "look": {"letterbox": 1.3333, "scanlines": 0.5, "chromatic": 0.3, "grain": 0.3}}
  ],
  "cameras": [
    {"id": "vx-low", "name": "VX Low Follow", "mode": "follow", "offset": [0.25, -0.35, -1.3], "aim": [0, 0.1, 0],
     "pitch": 4, "fov": 105, "smoothing": 0.1, "shake": {"amount": 0.3, "speed": 1.5}, "fx": "camcorder"}
  ]
}
```

- **look** values (each optional; anything left out is left as the timeline has it): `exposure` (-3..3 EV), `contrast` (0.5..2),
  `saturation` (0..2), `temperature` (-1 cool..1 warm), `tint` (-1 green..1 magenta), `vignette`, `grain`, `chromatic`, `fisheye`,
  `sharpen`, `scanlines` (each 0..1), `letterbox` (the frame's width / height, e.g. 1.3333 or 2.39; 0 = the screen's), `bloom`
  (0..3 times the game's), `lut_strength`, `overlay_opacity` (0..1).
- **lut**: a `.cube` 3D LUT (Resolve / Photoshop / OBS), or a LUT picture 1024 x 32, 256 x 16 or 512 x 512. **overlay**: a PNG or
  JPEG with transparency, stretched over the frame (inside its letterbox).
- **cameras**: `mode` is `free`, `orbit`, `follow`, `tripod`, `game` or `head`. `offset` (metres): orbit = from the aim point in
  world axes; follow / head = in the skater's travel frame (x right, y up, z forward: behind is negative z); free / tripod keep where
  the camera is. `aim` is added to the skater's hips; `yaw` / `pitch` / `roll` in degrees; `fov` vertical degrees; `smoothing` the lag
  in seconds; `fx` a preset of this pack (or `"<pack>/<preset>"`).
- Files go under `mod/` in an `.sce` (`info.json`, `thumb.png` and `mod/` at its root); paths are relative to `mod/` (or the pack
  folder) and may not leave it. Ids use a-z, 0-9, `-`, `_`, `.`.

The launcher copies enabled `replay_fx` mods into `gamedata\replay_fx` at each launch (a pack placed there by hand is left alone);
the game also reads `local/replay-fx` and `replay_fx` beside the exe when started from a checkout, or `--replay-fx-dir DIR`
(repeatable). A pack the game cannot read is listed in the FX tab with its reason. The example: `launcher/examples/example_replay_fx`.
## TAS mods (`tas`)

The TAS tools (docs/TAS.md) are built into the game but locked: a `tas` mod carries the key that opens them, `mod/tas.s3taskey`
("S3TASKEY 1", then the key as 64 hex digits). The launcher checks the key file, shows its id (never the key) and copies enabled `tas`
mods into `gamedata\tas` at each launch (a folder placed there by hand is left alone); a checkout's game also reads `local\tas` and
`--tas-key FILE`. The one TAS mod is made with `python tools/make_tas_mod.py KEY OUT.sce` from the private key; its output holds the
key, so it is never committed.

## Weather

Game Settings > Mods > Weather (`weather`, on by default). It draws only while the Graphics Overhaul is on: with the overhaul off
(or paused by Performance Mode) its entry in the Mods list is greyed out, reads Weather (Needs Graphics Overhaul), and nothing is
drawn, heard or left drying. With the Weather mod off the overhaul stays as it is, with no weather.

- **Weather** is Clear, Sunny, Cloudy, After Rain, Rain, Thunderstorm or Snow, and **Weather Intensity** goes from 1 to 10 (with After
  Rain picked that row is **Wetness** instead, 1 to 10, 3 by default).
  - Sunny is a bright clear day: a stronger sun with deeper shadows and a deeper blue sky (none at night).
  - Cloudy is clouds without anything falling: scattered white clouds with the sun mostly out when light, one grey deck that takes
    the sun away when heavy.
  - Rain, Thunderstorm and Snow cloud the sky over and dim the sun.
  - Snow falls and lies on the ground, ledges and roofs, and gets under thin things such as rails. The board's wheels leave tracks in it and your feet leave shoe prints when you walk, each where and when that foot lands (the same moment as its footstep sound). Heavy snow lies a few centimetres deep: the wheels and feet cut grooves into it. It never lies on the skater or the board.
  - Rain falls and leaves the ground wet, darker and shiny, with reflections of the world and the skater, and puddles with rain rings in them. Slopes are wet in patches, more so the steeper they are, and the wheels throw spray off wet ground, more the faster you go. Walking or running splashes too: each foot that lands throws drops round it and kicks a few back as it pushes off.
  - After Rain: the rain has gone and so have the clouds. The ground has dried, but puddles are left here and there on flat open ground,
    each with a damp edge, still as mirrors. **Wetness** sets how many: a few small ones at 1, more and bigger up to 10. Only a wheel or a
    foot in a puddle splashes. After Rain straight after Rain dries the ground over about a minute and a half, leaving the puddles.
  - Thunderstorm is rain with lightning, and each strike's thunder comes later the further away it was.
  - Nothing falls, lies or gets wet under roofs and bridges.
  - A change made in the game builds up and clears over a few seconds (**Weather Fade**, below). It is the same in every world, it is only looks, and it never changes how the board rides. See research/modding/WEATHER.md.
  - The falling rain and snow, the lightning bolt and the thunder and rain sounds come from the Weather pack (`Weather.sce`, see "Weather pack" below). Without it the sky, the snow cover, the wet ground and the flashes still show, but nothing falls, no bolt is drawn and it is silent.
- **Random Weather** (Off by default) picks another weather every few minutes, at a random intensity within 3 of Weather
  Intensity: Clear 21 %, Cloudy 21 %, Sunny 20 %, Rain 15 %, After Rain 10 %, Thunderstorm 8 %, Snow 5 %. **Random Every** (2, 5, 10 or 20
  minutes) sets how often; each change comes after 0.6 to 1.4 times it. While it is on, Weather shows the weather now, and picking
  another one there keeps it until the next change. It carries on across map loads. Turning it off keeps the weather it is on.
- **Weather Fade** (On by default): a change of the weather, picked or random, comes in and clears over some seconds. Off: the
  new weather is there at once, snow cover and wet ground included.

## Movable HUD

Game Settings > Mods > Movable HUD (`movable-hud`, on by default; on the Retail layout it changes nothing).

- **Layout**: Retail (the game's own places), Minimal (everything at 80 %), Streamer (the leaderboard and the score to beat up in
  the top right, so the bottom-right corner is free for a facecam), Custom 1, Custom 2 and Custom 3 (your own).
- **Edit Layout** closes the pause menu and holds the game (an online game runs on, with your skater's pad neutral). Every element
  gets a box with its name: bright for the one you are moving, faint for one that is not on screen right now. A card at the top
  (at the bottom while the element is up there) shows the element, how far it is moved and its size.
  - LB / RB (or F / Tab): pick the previous / next element. A click on a box picks it.
  - Left stick, D-pad (or the arrow keys) or dragging with the mouse: move it.
  - LT / RT (or - / +): smaller / bigger (40 % to 250 %, about its middle).
  - Y: put it back where the game draws it. X (or G): Snap to Edges on / off.
  - A (or Enter): save. On a Custom layout it saves there; on a built-in one (Retail, Minimal, Streamer) it saves to Custom 1,
    starting from that layout. B (or Esc): leave without saving.
- **Snap to Edges** (On by default): while you move an element its edges and middle snap to the screen edges, the game's safe frame
  (7.5 % in from each edge, where the retail HUD sits) and the middle of the screen; a yellow line shows the one in use. An element
  always keeps 24 units on screen.
- **16:9 HUD Area** (On by default): on a screen or window wider than 16:9 (an ultrawide, a maximised window) the HUD stays in the
  middle 16:9 of it, as the menus do, the FPS counter and controller cam in that frame's corners. Off: the HUD reaches out to the
  screen edges (the widescreen fix), and HUD parts built at different window shapes can disagree. Edit Layout snaps to that frame and
  dims the sides outside it. A 16:9 screen looks the same either way; below 16:9 the HUD keeps the game's own 4:3 rule.
- **Reset Layout** puts every element of the Custom layout back; on a built-in layout it goes back to Retail.

The elements move as a whole, after the game has drawn them, so their own animation (the trick names sliding up, the leaderboard
growing) plays as before. The KILLED IT / OWNED crests, the photo challenge's viewfinder and the Spot Battle banner stay where the
game puts them. Saved in `local/mod-data/movable-hud/storage.txt` (`custom1` .. `custom3`: `element=x,y,scale;...`). See
`research/modding/MOVABLE_HUD.md`.

## Custom Font

Game Settings > Mods > Custom Font (`custom-font`, on by default; with Game Font and 100 % it changes nothing).

- **Add a font**: drop a font file on the game window (anywhere, any screen) or copy it into the fonts folder: `gamedata\fonts` in a
  release (a checkout's game: `local\fonts`, or `--fonts-dir DIR`). TrueType (`.ttf`), OpenType (`.otf`, CFF outlines too), font
  collections (`.ttc`, `.otc`: the first font in the file) and web fonts (`.woff`, `.woff2`) are read. A dropped font is copied there,
  picked as the Body Font at once, and an open Custom Font page shows it. The lists name each font by its family name.
- **Body Font**: Game Font (the game's Futura) or a font from the folder: every text but the big titles, the glow and shadow styles
  included (they draw a blurred copy of the font).
- **Title Font**: Same as Body, Game Font, or another font: the text the game draws in its title face (Futura Overprint: page headings,
  the big centre messages).
- **HUD Text Size** and **Menu Text Size**: 50 % to 150 % in steps of 5. The HUD size is for the gameplay HUD's movies (the trick
  display, challenge HUD, scores, leaderboards); the menu size for the rest (pause and front-end menus, popups, the names over
  skaters).

The letters are drawn to the game's size: a custom font's capitals are as tall as the game font's, and text sits on the same baseline
with the same line spacing, so a layout built for Futura still fits. A wide font can still run past a box made for Futura's widths.
The game's own picture characters stay: the **skate.** logo (skate.Feed, skate.Profile ...) and the lightning bolt are copied from
the game's font into the custom one.

The HUD's words that the game draws as pictures follow the Body Font too: the trick display's x2 / x3 multiplier and its SWITCH /
FAKIE word (curved along the ring as before), the 3-2-1-Go! countdown (and its other languages' words), and the leaderboard's
S.K.A.T.E. and 1UP letter strips (earned letters still light up). Each is drawn where its picture was, in its colours. The big
S.K.A.T.E. / 1-Up intro letters and the KILLED IT / OWNED crests stay the game's art.
A character the font does not have, or one outside the set the game draws (ASCII, Latin-1, curly quotes, dashes, the euro, the
trademark sign and the Latin-1 extras), is left out. A file that cannot be read leaves the game's font in place, and the game's log says
why. Saved in `local/mod-data/custom-font/storage.txt` (`body` / `title`: file names in the fonts folder, title `game` = the game's;
`hud_size` / `menu_size`). See `research/modding/CUSTOM_FONT.md`.

## HUD Style

Game Settings > Mods > HUD Options > HUD Style (`hud-style`, on by default; with Skate 3 picked it changes nothing).

- **HUD**: Skate 3, Skate 2 or Skate 1. The gameplay HUD becomes that game's own HUD, read in place from your Skate 2 / Skate 1
  game files (the launcher's settings: `skate2_data` = your Skate 2 disc image or data folder, `skate1_data` = your Skate 1 disc
  image). Nothing is copied or converted. It takes effect at once (the HUD shows again when you leave the menu).
- **Skate 2**: Skate 3's HUD grew out of Skate 2's, so every part of it switches: the trick display (the white score ring, the score
  panel and LINE score, SWITCH / FAKIE), centre messages, the timer and 3-2-1, the leaderboard, score to beat, S.K.A.T.E. column and
  letters, Hall of Meat score, the online event log and voting, the objective and distance boxes, Spot Found, KILLED IT and OWNED.
- **Skate 1**: Skate 1's trick display (the ink splat with the trick names and running score, the film-strip line bar with x1.5 /
  x2 / x3, the score and LINE in orange at the landing, the Fakie / Switch tag) and its timer (the ink blob at the bottom, red in
  the last five seconds). Skate 1's other HUD parts were built differently (its `hudbase` draws them), so the centre messages,
  leaderboard and challenge boxes stay Skate 3's.
- The pause menu and every other menu always stay Skate 3's. Parts the picked game did not have (the trick analyser and manual
  meter, the now-playing card) stay Skate 3's. Without the picked game's files the page says what is missing and the HUD stays
  Skate 3's. Movable HUD and HUD Colours still work on the other games' HUD; Custom Font's pictures of words are Skate 3's only.

Saved in `local/mod-data/hud-style/storage.txt` (`game` = `skate3`, `skate2` or `skate1`). See `research/modding/HUD_STYLE.md`.

## Weather pack (`weather`)

The weather's falling rain and snow, lightning bolt and recordings are not in the exe: they are `Weather.sce`, a plain `weather` mod (no
encryption). Install it in the launcher and keep it enabled; at each launch the launcher copies it into `gamedata\weather` (a folder
placed there by hand is left alone). The game uses the first folder there whose info.json says `"type": "weather"`. A checkout's game
reads `weather` beside the exe (the build puts the pack there) and `local\weather`, or `--weather-dir DIR`.

    info.json, thumb.png
    mod/shaders/weather_fall.vert.spv, weather_fall.frag.spv, weather_bolt.vert.spv, weather_bolt.frag.spv   (SPIR-V)
                weather_splash.vert.spv, weather_splash.frag.spv   (1.1.0 on, optional: the spray off the wheels)
    mod/textures/footprint.png   (1.2.0 on, optional: the shoe print left in snow; R = how deep it presses, the left sole seen from above,
                                  heel at the top, its inside on the right, covering 11 x 29 cm; tools/weather/make_footprint.py)
    mod/sounds/thunder_near_1..16.ogg, thunder_far_1..16.ogg, rain_loop.ogg, LICENSE.txt

The build makes it (`<build>/Weather.sce`, target `skate3_weather_pack`) from `assets/mods/weather`, the shaders in `renderer/shaders`
and the CC0 recordings in `assets/audio/weather`. The launcher refuses a pack with neither shaders nor sounds, or a shader that is not
SPIR-V, and warns when either half is missing.

## Christmas

Game Settings > Mods > Christmas (`christmas`, on by default) draws Christmas trees and strings of hanging lights around Port Carverton
(University, DownTown, Industrial and the Skate School); switch it off there (or `christmas = off` in config.ini) and they are gone. The
models and where they stand come from the Christmas pack (`Christmas.sce`, below): without it nothing is drawn. The trees are lit by the
sun and cast shadows; each bulb is a glowing card that always faces you (a bright bulb in a soft halo, in its string's colour,
added to the picture), so thousands of lights cost next to nothing.

A wire hangs as a real one would, a catenary between its two pins with a little more length than the straight line, worked out once
when the world loads: it never swings. Bulbs hang from it every 30 cm. Where everything stands is the pack's `mod/placements.txt`.

The file is plain text, one decoration per line:

```
format 1
world University                 the district the lines below are in
tree X Y Z YAW SCALE             a tree standing at X Y Z (metres), turned YAW degrees, SCALE x its size (1 = 2.9 m)
lights multi                     a string of lights: multi, warm, cool, red, green, blue or gold
pin X Y Z                        its first pin
pin X Y Z 1.02                   the next pin; the wire to it is 1.02 x the straight line long (1.02 = Natural)
```

## Christmas pack (`christmas`)

The decorations' models and where they stand are `Christmas.sce`, a plain `christmas` mod (no encryption). Install it in the launcher
and keep it enabled; at each launch the launcher copies it into `gamedata\christmas` (a folder placed there by hand is left alone). The
game uses the first folder there whose info.json says `"type": "christmas"`. A checkout's game reads `christmas` beside the exe (the
build puts the pack there) and `local\christmas`, or `--christmas-dir DIR`.

    info.json, thumb.png
    mod/models/christmas_tree.glb   the spare tree (a static glTF binary: y up, metres, standing on its origin; empty nodes named
                                    light... are its fairy lights, drawn as small bulb cards in the multicolour palette)
    mod/textures/bulb_card.png      optional: the bulb's card (white or grey on black: the bulb's colour tints it and it is ADDED to
                                    the picture; the card is 32 cm, the bulb hangs 4.5 cm under the wire); without it the game's own
    mod/placements.txt              where every tree and string of lights stands (the format above; the pack's: 196 trees and
                                    374 strings of lights in four districts)

The trees are built the way the game builds University's pine trees: a bark trunk and branch cards cut out by the alpha of the
pines' own texture, which the game reads from your Skate 3 files when a world loads (so it looks and lights like the map's trees, in
every district). The pack's `christmas_tree.glb` is drawn only when that texture cannot be read.

The game reads a model's triangles, normals, first UV set, each material's base colour (factor and embedded PNG / JPEG), alpha mode (a
BLEND material is drawn as a cut-out) and emission (an emissive material glows, as a custom map's emission does). The build makes the
pack (`<build>/Christmas.sce`, target `skate3_christmas_pack`) from `assets/mods/christmas`; `tools/christmas/make_tree_glb.py` makes the
spare low-poly tree (about 400 triangles, 34 fairy lights), `tools/christmas/make_bulb_card.py` draws the card, and
`tools/christmas/convert_tree_glb.py` trims a downloaded glTF tree to what the game reads, for your own. The launcher
refuses a pack without the tree, a model that is not a glTF binary or a card that is not a PNG, and warns when its placements place
nothing.

## Custom Challenges

Game Settings > Mods > Custom Challenges (`custom-challenges`, on by default; without a challenge pack it changes nothing). Each installed
challenge pack's games are in SinglePlayer > Party Play, in their event's list (the Spot Battles and Session Spots in Spot Battle) under the pack's group
headings ("Smokey's Challenges: Skate 3 Custom Spots" ...), and the Game row's filter sorts them by world (Skate 2's worlds or Skate 3's). Picking one
travels to its world at its spot; the game is the game's own of its kind (its rules, scoring and HUD) with the pack's spot for every
round, the pack's waiting spot for the players not skating, and the pack's turn time. The mod's page lists the installed packs.

**Smokey's Challenges** (`Smokeys Challenges.sce`) is the comp menu's sessions (S3Native by Smokey and Wispp; the sessions are the Skate 3 comp
community's): its 1-Up Replacer's 97 sessions (Skate 2 Custom, Skate 3 Custom, Skate 2 Custom Vert and Skate 3 Custom Vert), each a
Session Spot at its spot with its turn time: every line of the turn adds up, scored wherever it is landed (they were 1-Ups, which have no
spot). Left out: its Skate 2
Official sessions (Skate 2's own spots are in Party Play), its Skate It sessions (left out when the pack was made, before Skate It's maps were in the game) and its Round
Loader's rounds of the retail 1-Ups. The Skate 2 sessions need your Skate 2 game files and its DLC worlds (the launcher's settings); the Danny Way, Sanitarium and Art
Gallery spots need those Skate 3 packs.

**Skate It's score attacks** join the list by themselves when the game has your Skate It disc (config.ini `skate_it_data`): a pack "Skate
It" read from the disc each time the game starts (nothing is copied out of it), with Skate It's 19 Best Trick and 13 Best Line challenges
as Session Spots and its 7 Hall of Meat challenges as Hall of Meats, under "Skate It: Best Trick" / "Best Line" / "Hall of Meat", with
their own titles, starts and round times (15 to 45 s); the Game row's "Skate It" lists only them (in Party Play's map and the Online Challenge Map). They are scored anywhere, as Smokey's sessions are; the
players waiting their turn stand at the level's nearest sign-up, observer or crowd spot (Skate It has no waiting spot for these),
and, unlike the other packs' games, a run keeps Skate 3's 2 seconds after the timer.

## Challenge packs (`challenges`)

A plain .sce mod of type `challenges`. Install it in the launcher and keep it enabled; at each launch the launcher copies it into
`gamedata\challenges` (a folder placed there by hand is left alone: every folder there whose info.json says `"type": "challenges"` is
read). A checkout's game reads `challenges` beside the exe (the build puts Smokey's Challenges there) and `local\challenges`, or
`--challenges-dir DIR`.

    info.json ("type": "challenges"), thumb.png
    mod/challenges.json     the challenges (format 1, below)

```json
{"format": 1, "groups": [
  {"title": "Skate 3 Custom Spots", "challenges": [
    {"id": "s3c_car_park", "title": "Car Park", "type": "session_spot", "world": "DIST_DownTown", "time_limit": 20,
     "start": {"position": [276.369, 49.831, 50.964], "heading": 91.65},
     "wait":  {"position": [267.312, 49.351, 57.492], "heading": 91.65},
     "area": "anywhere"}]}]}
```

- `id`: lower-case letters, digits, `_` or `-` (at most 64), unique across the installed packs (the first pack keeps it).
- `type`: `1up` (the default), `spot_battle`, `session_spot`, `manual_spot`, `skate` or `hall_of_meat`. A Spot Battle's turn is one line
  and a manual ends it (a "revert map", as Library Exit); a `manual_spot` is the same with manuals keeping the line going (a "manual
  map", as Rock Blocks (Manual)); a Session Spot's turn runs its whole time and adds its lines up (the game's Session Spots, as Megapark).
- `world`: the world's stream, as the game's own Party Play rows name it (`DIST_University`, `DIST_DownTown`, `DIST_Industrial`,
  `DIST_SkateSchool`, `DIST_BlackBoxPark`, `DIST_AGPark` (the Art Gallery), `DLC_DW_MegaCompund` (sic), `DIST_SanitariumDLC`,
  `DIST_MaloofMoneyCupDLC`, Skate 2's `SanVanelona` and DLC worlds `DLC_Community_Center`, `DLC_School`, `DLC_Parkade`,
  `DLC_Rob_Fantasy_Plaza`, `DLC_MaloofMoneyCup`, ...). A world's record name (`dist_artgallerydlc`) is found too.
- `start` / `wait`: a position in the world (metres) and a heading in degrees (0 faces +z, 90 faces +x); `wait` is optional (the start).
- `waits`: up to four spots, each waiting player's own (player 1 at the first, ...; optional). Without it every waiting player stands
  beside `wait`. The Challenge Editor writes `wait` as the first of them too, for older builds.
- `time_limit`: seconds a turn (optional: the game's own for its kind).
- `area`: the spot round the start (optional): `[x, y, z]` half sizes in metres, or `"anywhere"` (a line scores wherever it is landed and
  nothing is out of bounds, as in a 1-Up). Without it, a 16 x 12 x 16 m box. A Spot Battle's line must touch it to score; S.K.A.T.E.'s
  trick must be set in it; leaving it is out of bounds. A 1-Up has no spot.
- `spot`: the area's centre and facing (`{"position", "heading"}`, optional: the start).

### Challenge Maker (in the game)

Game Settings > Mods > Custom Challenges > Challenge Maker makes these files in the game. Its page: Challenge (New Challenge or a saved
one to edit), Open Editor (below: the name, type, spots, size and time are all set there), Delete (A twice) and Pack as .sce. They are
saved as the pack "My Challenges" (`my-challenges` in the packs' first folder: `gamedata\challenges` from the launcher), so they are in
Party Play under My Challenges right away and on the Challenge Map and online after the next launch. Types: 1 Up, Session Spot, Many
(Manual Map), Revert Map, S.K.A.T.E. and Hall of Meat.

Pack as .sce opens a card of your saved challenges, the same card as Select Random's Custom Selection: the chosen ones glow (all of them
at first). A or a click chooses one or leaves it out, X chooses all / clears all, Tab or the bar at the top searches. Y (Pack, or a click
on it) asks for a name and writes `<name>.sce` with the chosen ones beside the packs' folder (`gamedata\<name>.sce` from the launcher; the
page shows the path): a pack other players add with the launcher's Import SCE. Its challenges are named after the pack, so they never
clash with the other player's own My Challenges.

Open Editor is the mouse and keyboard editor. Your skater is hidden and the camera is free:

- Hold the right mouse button to look, with W A S D to fly, Q / E down / up and Shift faster; the wheel moves closer. The key set's
  orbit, pan and zoom drags move round the picked item.
- Left, top: the challenge's type. Switching keeps everything you placed (switch back and it is all there); Reset Options (click it
  twice) clears the placements and the time.
- Left, under it: Keys. Blender, Substance, Maya or Custom. Blender: middle mouse orbits (Shift pans, Ctrl zooms), G / R / S move /
  rotate / scale, Numpad . frames the picked item, X clears it. Substance and Maya: Alt + left / middle / right mouse orbit / pan / zoom, F
  frames, Delete clears; Maya's tools are W / E / R, Substance's 1 / 2 / 3. All three: T drops the picked item at the mouse, Ctrl + S
  saves. Click an action's row, click the box in the popup and press the new key or mouse button (with Ctrl / Shift / Alt if you like):
  that makes it Custom (kept for next time). Esc keeps the old key.
- Right: what the type needs: the Start, Waiting Spot 1 to 4 (each player's own spot while he waits; the ones you leave out stand
  beside the first) and the Scoring Boundary (not for a 1 Up). Click one to pick it. One not placed yet follows the mouse in white;
  click the world to put it there. A placed one carries a gizmo: drag an arrow to move it along that axis, a square between two arrows
  to move it across both, the ball in the middle to drag it onto whatever is under the mouse (the ground, a ledge, a roof: Blender's
  Snap to Face; over the sky it stays put), the ring to turn it, and (the boundary only, with the scale tool) an end handle to size
  the box along one side, a square to size it along two at once, or the circle round the middle to size it all over (the bottom stays
  on the ground). Clicking a marker in the world picks it too.
- Right, under it: the name (click it and type), the turn time (< > step through the usual times; click the box between them and type
  seconds, `90`, or minutes:seconds, `1:30`, then Enter; `0` is the game's own), Save and Exit.
- A double click does not switch fullscreen while the editor is up.
- Bottom left: Test saves it and starts Party Play with your Party Play page's players and settings. In the game, Return to Edit (bottom
  left) or Esc ends it and puts you back in the editor where you were.
- Esc closes a popup, stops typing or cancels a drag, else goes back to the Challenge Maker page.

The launcher refuses a pack without `mod/challenges.json` or with a file that is not format-1 JSON, and warns about entries the game
leaves out (the game's log says the same). See `research/modding/CUSTOM_CHALLENGES.md`.

## Trick packs (`tricks`)

New flick tricks, as a plain .sce mod of type `tricks` (no encryption). Install it in the launcher and keep it enabled; at each launch
the launcher copies it into `gamedata\tricks` (a folder placed there by hand is left alone); disabled, it is taken out again and every
flick is the game's own. The game reads every pack there at launch while Game Settings > Mods > Trick Packs (`trick_packs`) is on.
A checkout's game reads `tricks` beside the exe and `local\tricks`, or `--tricks-dir DIR`.

    info.json ("type": "tricks"), thumb.png
    mod/tricks.json      the tricks (format 1, below)
    mod/<bank>.abin      the animation clips: "<TAG>_<a stock clip>", the stock clip's twin (same frame count, events and hand poses)

```json
{"format": 1, "bank": "ExampleFlip.abin", "speed": {"B_LASERFLIP_A": 0.8}, "tricks": [
  {"tag": "EXFL", "name": "Example Flip", "word": "Example Flip", "flick": "Kickflip", "route": "Laserflip", "tolerance": 0.4,
   "pattern": [[0, 0.95], [-0.95, 0], [0, -0.95], [0.95, 0], [0, 0.95]]}]}
```

- A game flick the pattern runs through (a circle's first quarter may be a shuvit) waits while the stick goes on along the
  pattern: completing it is the pack's trick, letting go is the game's flick (a few frames late).
- `speed` (optional): `{"B_LASERFLIP_A": 0.75}`: an animation (name prefix) plays at that rate while one of the pack's tricks plays.
- `pattern`: the right stick's points in order, as in the game's `.pat` files (+y = the stick pulled down); the game turns them for the
  rotated stances. `tolerance`: how near the stick must pass each point (0.4 = the stock flicks').
- `flick`: the stock flick the trick is selected as (Kickflip, Heelflip, N_Kickflip, N_Heelflip ...): the game's mapping then picks it,
  so mirroring (goofy) and the nose / tail rules work as for that flick.
- `route`: the stock trick it plays (its motion graph, physics and score); the bank's twins of that trick's clips play instead of the
  stock ones; a pack trick never underflips. `tag`: the twins' prefix. `word`: the trick's word in the HUD names in place of the
  route's ("Nollie Laser Flip" -> "Nollie Example Flip").

Making the bank: `tools/trick_mod` reads your own stock bank (`stock_bank.py`: a clip's frames through
`skate3_clip_bank_list --dump`, and `twin_record` writes a twin with new frames), writes the bank (`abin_write.py`) and packs the .sce
through the launcher's validator (`pack.py`). `example_pack.py` builds `ExampleFlip.sce`, the stock laserflip on a full circle of the
right stick from down round the left: the whole path with no new animation. A pack is built from your own game files: keep it out of
the repository.

## Plugin mods (`plugin`)

Some mods are code that comes in their own `.sce` instead of in the game: without the pack the mod is not in the game at all (no entry on
Game Settings > Mods). Install the `.sce` in the launcher (Import SCE) and keep it enabled; at each launch the launcher copies it into
`gamedata\plugins` (a folder placed there by hand is left alone). The game lists each one on Game Settings > Mods like the other mods: its
own page with Enabled, its settings, Version and By.

A plugin runs code on your PC, so the launcher installs only plugins signed by the Community Edition (`mod/plugin.dll.sig`); a changed or
unsigned one is refused. A checkout's game reads `plugins` beside the exe (the build puts its plugins there) and `local\plugins`, or
`--plugins-dir DIR`. Making one: research/modding/PLUGINS.md.

    info.json ("type": "plugin"), thumb.png
    mod/plugin.dll, mod/plugin.dll.sig   the code and its signature
    mod/...                               the plugin's own files

## First Person Bhop (`first-person-bhop`, Bhop.sce)

A fun mod, a plugin (above): with `Bhop.sce` installed, Game Settings > Mods > First Person Bhop. Switch it on and you leave your board and
play on foot in first person, moving like a Source game, with bunny hopping. Switch it off and your skater is back, standing where you are.
It works in free roam, an online free skate too (the other players see your skater T-posing where you are, no board, hopping about with you): a
challenge (online too), the Replay Editor or Edit Skater gives you your skater back.

- **Movement**: **Half-Life 2**, **CS:GO** (the default) or **Portal**.
  - Half-Life 2: Half-Life 2's movement. Run backwards and jump, then keep jumping as you land while facing away from where you are going,
    holding nothing (or forward): every jump adds the speed you have over the limit again (Accelerated Back Hopping). Hopping forward is
    held to the limit; a tap of S at each jump turns it into a boost (AFH), but S held in the air brakes you hard.
  - Portal: Half-Life 2's jumping for Portal's player (150 u/s, no sprint) with Portal's low air control. Back hop to build speed, then
    turn round and keep hopping forward just holding S (AFH): you keep speeding up. Air strafing gains a little, and with S at each jump
    the gains stay.
  - CS:GO: CS:GO's movement as a bhop server runs it (sv_airaccelerate 150). In the air hold A or D and turn the view the same way,
    smoothly: each hop gains speed. Jumping the moment you land keeps your speed.
- **Auto Hop** (On): hold jump to hop on every landing. Off: press jump as you land (the mouse wheel works, one notch a jump).
- **Air Accelerate**: the movement's own (Half-Life 2 10, CS:GO 150, Portal 3), or 10, 12, 100, 150 or 1000 (bhop and surf servers).
- **Mouse Sensitivity** (Source's numbers: 0.022 degrees a count), **Stick Sensitivity**, **Field of View** (Source's: horizontal at 4:3,
  70 to 110), **Speedometer** (units a second at the bottom), **Crosshair**, **Player Height** (40 % to
  100 % of a Source player's size; 50 % to start: your speed and jumps stay the same).

Keys: W A S D move, the mouse looks, Space or the mouse wheel jumps, Ctrl (or C) ducks, Shift sprints (Half-Life 2) or walks (CS:GO), Alt
walks (Half-Life 2). Pad: left stick moves, right stick looks, A (or RB) jumps, B (or the right stick) ducks, LB sprints / walks. Start
pauses as usual. Each movement's numbers are in the pack's `mod/styles/hl2.cfg` and `csgo.cfg` (Source cvar names: `sv_airaccelerate 12`):
edit them to try your own. The movement is a port of Valve's public Source SDK 2013. See research/modding/FIRST_PERSON_BHOP.md.

## Skate 2 and Skate 1 items, and the Y filter in Edit Skater

If you set up your own Skate 2 (`skate2_data`) and / or Skate 1 (`skate1_data`) in the launcher's settings (or `config.ini`), Edit Skater also
lists their clothes and wearables: Skate 2's tops, pants, shoes, hats, hair, glasses, necklaces, rings, wrist items, socks and board parts, Skate 1's
tops, pants, shoes, hats, hair, glasses, wrist bands, belts and board parts (Skate 1's belts get a **Belts** list in Accessories, which Skate 3 has no list for).
Their hair is in Body Mods > Hair's Style row, after Skate 3's cuts (named "Afro (Skate 1)" and so on), and the Color row colours it like any Skate 3 cut; under a
hat the game's own cut for hats is worn. They are read from your own copy while you play (nothing is converted or copied),
wear and save like any other item, and keep their own wear styles. A saved skater that wears one still loads without that game set up: the slot
then wears its default item. Skate 2's items have the pictures and names Skate 2 gave them. Skate 1 has no pictures for its items, so the game carries
its own: pictures of Skate 1's tops, pants, hats, glasses, shoes and decks as they look worn in this game (shown only when your Skate 1 is set up);
belts, wrist items, trucks and wheels show their texture. Skate 1's clothes follow the body-shape slider, and Skate 1 and Skate 2 tops are fitted
over Skate 3's body (undershirt, arms, jeans) at every body shape, bend with the arms under them, and the arm under a sleeve is cut away, so skin
no longer shows at the collar or through a sleeve. Skate 2's women were built broader in the shoulder than Skate 3's, so a Skate 2 women's
top is first reshaped from Skate 2's body to Skate 3's (it no longer sits high on the shoulders).

**Body Mods > Body Shape > Body** picks the body your skater wears: **Skate 3**, **Skate 2** or **Skate 1** (the games you set up; Skate 1 had no
women). It swaps the head, arms, legs, eyes and skin for that game's: the nearest head to yours (skin tone, beard, brows, hair colour; Skate 1 paints
eight skin tones into its skins, picked from your skin colour). The face sliders, Body Shape and the beard / brow lists work on it, Skate 3's hair and
hats sit down onto Skate 1's smaller head, and the body is saved with your skater. Online, a player who has not set up that game sees the nearest
Skate 3 head on you, and a Skate 2 player sees a Skate 1 body as Skate 3's.

Online, Skate 2 players see your Skate 2 items as Skate 2's own (their game has
them) and your Skate 1 items as the slot's default item; another Community Edition player who has not set up that game sees the default item in
its place too. A saved skater in Swap Skater keeps its Skate 2 / Skate 1 items the same way. Each of their tiles carries a small **S2** or **S1** badge (where a DLC item's icon is, as a custom item's tile has its S3CE mark) so you can tell them apart.

**Y on an item list that mixes sources** (clothes, accessories, board parts; Body Mods' lists are Skate 3's only and are never filtered) opens the Filter: the Game Settings look with a row for each source of items, **Skate 3, Skate 2, Skate 1 and Custom
Cosmetics**. Left / Right or A turns a source On or Off and the list behind it changes at once; a source you have no items of says Not found, and the
last source that has items stays on. B closes it. Show only Skate 2's shoes, only Skate 1's tops, or only your own cosmetics. The choice is kept in
`config.ini` (`cosmetics_sources = skate3,skate2,skate1,custom,marquee`, the sources that are on).

**Both Genders** (the Filter's last row, Off by default and Off again each time Edit Skater opens): the clothes, accessories and board lists
also show the other gender's items, so a man can wear women's clothes and the other way round. Y opens the Filter on every Merchandise list
for this. A top of the other gender is fitted over your skater's own body (it no longer shows skin at the collar) and keeps your skater's own
arms where your gender has that cut. Body Mods (hair, face, tattoos) stay your gender's.

**Marquee items for women.** A female skater's lists always hold every marquee item, the men's too (Sammy's or Shingo's hair, the pros'
shirts, hats): each is moved onto her skeleton and head, and a man's top is fitted over her body with her own arms. No switch.

**Marquee items.** Edit Skater also lists everything Skate 3's own marquee characters wear: the pros' shirts, pants, shoes, hats, hair, rings,
watches and boards, and Cuz's, Seb's, Mike's, Sammy's, Coach Frank's and the challenge skaters'. They come from your Skate 3 itself (nothing to set
up), carry an **MQ** badge and the Filter's **Marquee** row. **Accessories > Props** has their props: Andrew Reynolds' cell phone, Attiba's DSLR
camera, Reda's video camera, Cuz's pop can, Dan Drehobl's cigarette (at the lips), Dennis Busenitz's coffee cup, Josh Kalis' water bottle, the Lizard
King's pen, Mike's backpack and crowbar, Sammy's bolt cutter, Seb's bullhorn and more. Pick several at once (picking one again takes it off). A held
prop sits in your skater's right hand. Mike's backpack sits against your skater's back with its strap on the shoulder over whatever top is worn, and
is drawn as cloth (the original game draws it with Mike's skin material, which made it shiny). Each item has a picture taken in this game. Online, a
Skate 2 player sees the slot's default item in place of a marquee one.

**Wrist items** can be worn several at once too (a wristband on each wrist, a watch with them), as rings, necklaces and props are.

## For developers

- Replay FX packs: `replay/studio/include/skate3/replay/studio/fx.hpp` (the game: load_fx_packs, the look), `pictures.hpp`
  (LUTs / overlays), `launcher/backend/replay_fx.py` (the launcher), ctest `replay_studio_tests`, launcher `tests/test_replay_fx.py`,
  `research/REPLAY_STUDIO.md`. A new look value goes in `kLookFields`, `replay_fx.frag`, `FrameParams::ReplayFx` and the launcher's
  `LOOK_FIELDS`.
- Weather pack: `tools/deck_viewer/weather_pack.hpp` (the game), `launcher/backend/weather.py` (the launcher), launcher
  `tests/test_weather.py`, `research/modding/WEATHER.md` "The Weather pack".
- Christmas: `modding/include/skate3/modding/christmas.hpp` (the placements file, the hanging wire), `modding/src/builtin_mods.cpp`
  class `Christmas` (on / off), `tools/deck_viewer/christmas_pack.hpp` (the pack, its glTF reader, the decorations' geometry),
  `render::VulkanRenderer::upload_decorations` (their own buffer), `launcher/backend/christmas.py` (the launcher), ctest `mods_builtin`,
  launcher `tests/test_christmas.py`, `research/modding/CHRISTMAS.md`.
- Trick packs: `tools/deck_viewer/trick_pack.hpp` (the game), `AnimationBanks::set_extra_banks`, `GestureInput::set_pack`,
  `ActionHost::host_pack_flicks`, `MotionHost::host_clip_tag` / `use_twin_clips`, `launcher/backend/tricks.py` (the launcher), ctest
  `anim_input_unit` (the flicks), launcher `tests/test_tricks.py`, `tools/trick_mod` (bank tools and the example pack).
- Plugin mods: the ABI `modding/include/skate3/modding/plugin_abi.h`, the game's host `tools/deck_viewer/plugin_host.hpp` (and its hooks in
  main.cpp, `ModManager::add_pack_mod`), `launcher/backend/plugins.py` + `plugin_signing.py`, `tools/sign_plugin.py`, launcher
  `tests/test_plugins.py`, ctest `mods_builtin`, `research/modding/PLUGINS.md`. First Person Bhop: `plugins/bhop` (ctest `bhop_movement`),
  `research/modding/FIRST_PERSON_BHOP.md`.
- Custom cosmetics: `assets/include/skate3/assets/custom_cosmetics.hpp` (the game), `launcher/backend/cosmetics.py` (the
  launcher), ctest `custom_cosmetics`, launcher `tests/test_cosmetics.py`, `research/modding/CUSTOM_COSMETICS.md`. A new alias
  goes in both alias lists (a launcher test keeps them equal) and the table in the research note.
- The code lives in `modding/src/builtin_mods.cpp` and `modding/include/skate3/modding/mod_manager.hpp`. Media Controls'
  connection to Windows is `modding/src/windows_media.cpp` (`windows_media.hpp`, research/modding/MEDIA_CONTROLS.md).
  The engine side they drive is where it always was: `assets/host_graphics`, `render/host_sky.hpp`, `assets/local_cas_graphics`,
  `assets/apt_renderer` (the HUD palette), `assets/host_settings.hpp` (the Game Settings rows).
- A mod is a class derived from `Mod`: `start()` reads its saved settings, applies them and builds its menu rows;
  `stop()` puts back what it changed; `frame()` and `file_drop()` are optional. Rows are made with `toggle_row`,
  `selector_row`, `slider_row` and `submenu_row` (the game's own widgets).
- To add a mod: write the class, add it to `entries()` with its id, config key, name, version and description, add the
  key to `playtest_config::mod_keys` and to the default `config.ini` text (`tools/deck_viewer/playtest_config.hpp`).
- To change a lamp list that ships with the game: edit `modding/data/lamps/<District>.txt` (or copy the one the Lamp
  Editor wrote) and build; `modding/cmake/embed_lamps.cmake` turns the lists into a source file in the build folder.
- The check: `skate3_mods_check` (ctest `mods_builtin`): the mods against the real front end with no window. It covers
  the defaults, every menu, the saved settings, the sky drop, the lamp lists, Enabled on / off and the launcher's word.
  `skate3_playtest_config_tests` covers the `[mods]` keys and their write-back.
- `third_party/lua-5.1.5` stays in the repository: the career story runs the retail challenge scripts with it. The mods
  no longer use it.
