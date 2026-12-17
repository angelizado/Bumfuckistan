# Menus by mouse and keyboard (CE, 2026-12-17)

User: "make every UI mouse and keyboard navigatable", then "naw let the mouse actually select items too".

## Keyboard (tools/deck_viewer/main.cpp, `==== keyboard ====`)

The keyboard is a pad stand-in (src/input/pad_config.cpp: X = A, C = B, Z = X, V = Y, Q / E = LB / RB, R / T = LT / RT,
arrows = D-pad, Return = Start, WASD = left stick). On top of it:

- Over a menu (PauseMenuHost::active()): Enter is A (and not Start: Return no longer closes the menu), Esc is B. B on the
  crossbar closes the pause menu (PauseFrontEnd::input, StartHub case 3).
- In play: Esc opens the pause menu (a Start press). Not while a text entry, the chat, the PB overlay, the TAS / Realistic Mod
  windows, the Lamp / HUD editors, Edit Skater, the Replay Editor, the debug camera or the scene picker has the keys.
- Presses only: a key still down from before a menu opened does nothing there.

## Mouse (viewer/examples/menu_mouse.hpp, PauseMenuHost::menu_mouse)

The APT player notes, while the menus draw, where each named instance drew (assets::apt_record_drawn / apt_drawn: dotted
path, frame, clip-space box, first texture slot). MenuMouse reads last frame's list:

| Pattern | Seen in | Lit one | Mouse |
|---|---|---|---|
| `<parent>.Item<n>` / `mSubcat<n>` / `mItem<n>` with a `.mText` or `.mTitle` label (controls/menu_part_text_hilite) | menu_picker lists (Extras, Edit Skaters, Challenge Map, Free Play picker), the crossbar column, Game Settings, Edit Skater | label frame 1-9 (10-19 not lit) | hover moves the highlight there (up / down presses, left / right for a row across); click selects (after the highlight gets there) |
| `player_<n>` | Edit Skaters' teammate cards | the one frame that differs | as a list |
| `tab<n>` with `.mSelected` | controls/tabs (Profile, Music Player) | draws `mSelected` | click: tab_next / tab_previous |
| `cat<n>` with `.mIconSelected` | the crossbar's categories | draws `mIconSelected` | click: left / right |
| `mButton<n>` (+ `mText<n>`) | controls/button_menu prompts | - | click presses the pictured button (texture slot -> fe_images `button_<name>.Texture`) |
| `mArrowleft` / `mArrowright` | controls/menu_part_arrow (values, sliders) | - | click: left / right |

The cursor's order is the instances' numbers (not screen position); the axis is where item 1 sits from item 0. The host's
settings grid (Mods > Other, Party Play setup) reports its cells, chevrons and prompts the same way (note_host_drawn).
Anywhere: the wheel steps up / down, the right button is B. A still cursor never acts (only movement or a press).

Screens that read the pad themselves (a challenge's start card, results, rewards, Party Play ready / popups, Free Play
options opened alone) get the clicks as pad presses (take_mouse_pad, one every other frame) at the pad source.
Not here: the Mods list and the PB overlay (their own mouse), Edit Skater's colour bars (their own drag), the Replay Editor
(reads the pad itself; its Studio has its own mouse), typed entries.

## Test aids

- `SKATE3_MENU_BOXES=1`: logs the menus' named boxes (UI units) and frames when they change (MENU_BOX lines).
- `--menu-input F:mouse=x/y/b` (window 0..1; b 1 = left held, 2 = right held, 0 up), `wheel=N`. MENU_MOUSE lines log each act.
- Keys in hidden runs: the ce-new-mods notes' `nm_keys.ps1` posts WM_KEYDOWN / UP to the test game's own windows.
- Checked 2026-12-17 (hidden, 1280x720): crossbar hover / click / categories, Profile's B prompt, wheel, right button; Mods >
  Other grid across both columns; Edit Skater rows; Esc opens the pause menu, Enter picks, Esc backs out twice.
- Not checked in a run: the pad-press screens (start card, results, rewards, Party Play), a slider's notches (no click-to-set).
