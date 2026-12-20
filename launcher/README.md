# Skate 3 Community Edition

A portable Windows launcher and community mod-library foundation for the fixed Skate 3 native PC build. **SCE** means **Skate 3 Community Edition**, and `.sce` is the Community Edition mod-package format. The project provides a PyQt5 desktop application, a fully headless CLI, profile-aware package management, dependency/conflict resolution, executable verification, local activity/logging, and a developer packager.

The launcher copies the Community Edition game's mod packs (cosmetics, Replay Editor FX, TAS, weather, decorations, signed plugins) beside the game. It deliberately does **not** execute WASM, overlay arbitrary files, detect controllers, or invent undocumented game settings. Those unsupported areas remain visibly marked unavailable in the UI.

## Development setup

Requires Windows and Python 3.10 or newer.

```powershell
py -3.10 -m venv .venv
.venv\Scripts\Activate.ps1
python -m pip install -r requirements.txt
compile_ui.bat
python main.py
```

The checked-in `ui/*.ui` files are the editable Qt Designer sources. `ui/main.ui` owns the primary window and its `QStackedWidget`; `gui/main_window.py` only binds behavior. Run `compile_ui.bat` after any Designer change. Never hand-edit `generated/*ui.py`.

## Supported executables

The launcher lives in the Skate 3 Community Edition repository (`launcher/`, brought in from
github.com/l-S4M-l/skate-3-community-launcher at 2536657) and accepts two kinds of build:

- **A Community Edition build** (the C++ game of this repository, `skate 3.exe`). It changes with every build, so it is
  verified against its build stamp: `sce-build.json` beside the exe, holding the exe's SHA-256 and build id, written by
  `tools/make_test_folder.py` when it puts the game folder together. A stamp that no longer matches the exe fails. The game
  carries its own mods (`config.ini` `[mods]`); the launcher copies the enabled mod packs beside it.
- **The recomp build** (`Skate3Recomp-Windows\skate3.exe`), the one exact build:
  `7AC30ABCFDA538112BB051BDDEC5F4E69DF3F8E1FA06E5034EB9A6D94F1BBFDB`. It is only started, with no mods. (The `.cea`
  memory-patch mods written against it, and their `SCEPatchRuntime.dll` + `XInput1_4.dll` proxy, were removed on
  2026-12-09; a patch package is refused.)

In a Community Edition game folder the launcher sits in `launcher\` and takes the stamped `..\skate 3.exe` by itself when
no game is chosen yet or the chosen one is gone (the folder was moved): no wizard. Instead the **Set up Skate 3 Community
Edition** window (`gui/first_launch.py`, `backend/game_files.py`) opens on the first start and whenever Skate 3's disc image
or Title Update 3 is missing: it picks the Skate 3 ISO (remembered in `gamedata\iso.txt`, read in place), Title Update 3 and
DLC (linked or copied into `gamedata\` / `gamedata\DLC\`), the Skate 2 ISO or folder (`config.ini` `skate2_data`), Skate 2
DLC (kept in `gamedata\skate2\DLC\` for later) and the Skate 1 ISO (`config.ini` `skate1_data`; Skate 1 had no DLC, the game
reads the disc image where it is), and sets the online name, Discord status and online speed. Settings > Game > Game files and setup... opens it again.
With the Discord status on (`config.ini` `discord_status`), the launcher shows "Playing Skate 3 Community Edition" / "In the launcher" (and the
playtest build with the playtest Discord button) on the player's Discord while the game is closed, and lets the game show its own while it
runs (`backend/discord_presence.py`: Discord's local pipe, no library; `tests/test_discord_presence.py`). Verification is repeated before every
launch and cannot be bypassed. Hashing is streamed in chunks. The selected absolute executable path and safely parsed launch arguments are portable settings.

## Updates

On start the launcher asks the Community Edition's GitHub releases for a newer build (Settings > Launch > Automatic updates; test
folders have it off) and offers it: Update / Later / Skip this version, with the release notes. Settings > Launch also has Check now
and, after an update, Roll back to the build before it (`backend/updater.py`, `gui/update_dialog.py`; tests `test_updater.py`,
`test_update_dialog.py`).
- A release is two exes, `launcher.exe` and `skate 3.exe` (GitHub shows `skate.3.exe`), and its signature `sce-release-<build>.sig`
  (or the same text in an HTML comment in its notes), written by `tools/sign_release.py` with the release signing key, which is never in
  the repository. The launcher carries only the public key (`backend/release_signing.py`, `backend/ed25519.py`: RFC 8032, pure Python)
  and installs a file only when the signature verifies and the file has the signed SHA-256. A release whose signature is not up yet is
  not offered: Settings shows it as "on GitHub but not signed yet".
- Downloaded by hand from the release page, the game is `skate.3.exe`: the launcher renames it to `skate 3.exe` when it starts, and
  puts it over an older `skate 3.exe` it was copied beside (`backend/game_folder.py` take_github_game_name).
- Build ids are random, so the folder's exes are matched to a release by SHA-256: a folder on an older release is offered the latest;
  a build that is no release (a test or dev build) is never prompted at start, only told on Check now.
- Only `launcher.exe`, `skate 3.exe`, `gamedata\sce-build.json` and `gamedata\launcher\update\` are written (never `config.ini`, the
  profile, mods, maps or the game files). The replaced exes are kept in `gamedata\launcher\update\previous\` for Roll back. If the
  launcher ever fails to start after an update, copy `previous\launcher.exe` back by hand.
- The running launcher.exe is renamed (Windows allows that, not overwriting it), the new one put in place and started with
  `--after-update <pid>`: it waits for the old one to end, then takes the single-instance lock.

## CLI

The CLI never imports PyQt or creates a window:

```powershell
python cli.py verify
python cli.py launch --profile default
python cli.py mods list
python cli.py mods install my_mod.sce
python cli.py mods enable example_mod --profile default --yes
python cli.py mods remove example_mod --yes
python cli.py profiles create "Vanilla"
python cli.py profiles duplicate default "Testing"
python cli.py profiles export default default.json
python cli.py config get game.executable
python cli.py config set game.executable "C:\Games\Skate3.exe"
python cli.py activity list
python cli.py logs --follow
python cli.py snapshot --profile default
python cli.py console
```

Put global `--json` or `--verbose` before the command. Exit code `0` means success, `2` means validation/operation failure, and `3` means explicit confirmation was required. Destructive or secondary dependency changes need `--yes`; automation is never prompted unexpectedly.

The interactive console uses the same parser and services, with persistent history and completion. `snapshot` is the stable boundary intended for a future runtime: it returns the selected profile and immutable metadata for enabled installed mods.

## Skate 3 Community Edition packages

An `.sce` (Skate 3 Community Edition) package is a ZIP with no enclosing root directory:

```text
info.json
thumb.png
mod/
  ...
```

Required metadata fields are `id`, `name`, `version`, and `type`. Dependency expressions use a lowercase mod ID followed by an optional PEP 440 constraint, for example `physics_core>=1.2,<2`. Unknown metadata fields are preserved. Classification names include `wasm`, `files` and `cosmetics_texture`; `cosmetics_texture` runs on the Community Edition game, while `wasm` and `files` remain managed but unavailable. `patch` packages (the old recomp `.cea` memory patches) are refused.

The validator rejects malformed archives, duplicate case-insensitive names, absolute/traversal paths, symlinks, invalid metadata/versions, non-PNG thumbnails, more than 10,000 entries, compressed packages over 512 MiB, and expanded packages over 1 GiB. Cosmetics packages must name a present PNG / JPEG image and a model (an alias, a model name or a `0x` id) for every `cosmetic_data` item. Extraction occurs in staging and installation/replacement is transactional. A `.zip` of the same layout and an unpacked mod folder (Import, drag and drop, or `cli.py mods install FOLDER`) install the same way.

## Custom cosmetics

A `cosmetics_texture` mod adds Edit Skater items: your own textures on the game's decks, shirts, pants, hats, shoes and socks (format, aliases and the modder's tool: `docs/MODDING.md` "Custom cosmetics" at the repository root; example: `examples/example_texture_asset_mod`). When the Community Edition game is launched, the launcher makes the `cosmetics` folder beside `skate 3.exe` hold exactly the active profile's enabled cosmetics mods (`backend/cosmetics.py` `sync_cosmetics`): new or changed ones are copied, switched-off or uninstalled ones removed. Each pack it copies carries `.sce-launcher.json`; a pack folder without it is the player's own and is never changed. The recomp build has no Edit Skater items, so its launches skip them (logged).

**Cosmetic Builder.** Always in the sidebar (no developer mode toggle since 2026-12-20; a new item's Shading is the game's own shader). The page (`gui/cosmetic_builder_page.py`, logic in `backend/cosmetic_builder.py`) makes a `cosmetics_texture` pack from a form and image slots (base colour, the five PBR maps, the Edit Skater picture, the pack's thumb.png), checks it with the package checks above as you edit, installs and enables it, exports it as an `.sce`, saves the form as a `.cosmetic.json` project and opens existing packs (their items keep their ids). Render Preview runs the configured Community Edition `skate 3.exe` hidden with `--cosmetic-preview` on the selected item alone (a scratch cosmetics folder and an empty scratch profile under `data/cosmetic_builder`, so the player's save is never opened) and shows the game's eight views with a slider. Make Edit Skater Picture runs it with `--cosmetic-thumbnail` instead: the game's cut-out of the item (transparent background, as the retail Edit Skater pictures) goes into the item's picture slot, kept under `data/cosmetic_builder/thumbnails`, and into the pack picture when that is empty. Tests: `tests/test_cosmetic_builder.py`.

Developer utility:

```powershell
python tools/sce_tool.py pack examples\example_mod example.sce
python tools/sce_tool.py validate example.sce
python tools/sce_tool.py inspect example.sce
python tools/sce_tool.py pack examples\example_texture_asset_mod example_cosmetics.sce
python tools/sce_tool.py pack examples\example_pbr_cosmetics example_pbr_cosmetics.sce
```

The example thumbnail is a generated license-free placeholder. Run `python tools/generate_placeholders.py` if it is absent.

## Profiles and dependencies

Profiles contain only enabled mod IDs and a reserved `load_order` field for forward compatibility. Display, controller, and launch settings are global. `default` always exists and cannot be deleted. Imports receive a unique local ID and retain references to currently missing mods.

Enabling recursively enables installed dependencies and disables declared conflicts after confirmation. Missing/version-incompatible dependencies and circular graphs block the operation. Disabling recursively identifies enabled dependents. Removal evaluates indirect dependents in every profile and applies accepted changes consistently.

Changes made while the game runs are persisted immediately and staged on the next launch. There is no hot reload.

## Portable data and concurrency

Writable state lives beside the source tree or frozen executable:

```text
data/settings.json
data/mods.json
data/activity.json
data/profiles/*.json
data/logs/launcher.log
data/logs/crash.log
mods/<mod-id>/
```

JSON schemas carry `schema_version`. Writes use a same-directory temporary file, flush/fsync, and atomic replacement. Corrupt JSON raises a visible error and is copied to `*.corrupt`. File locks protect read-modify-write operations across concurrent CLI processes and the GUI. The GUI watches state directories and refreshes after external changes. One GUI instance is allowed; multiple CLI instances are allowed.

## GUI behavior

The window is frameless with smooth rounded corners and a thin outline (square when maximised). The sidebar runs its full height; a slim strip above the page (`gui/titlebar.py`) has minimise, maximise / restore and close, drags the window (as does the sidebar's empty space) and double-clicks maximise; the window's edges and corners resize it. Geometry is restored and clamped to a visible screen. The mouse wheel scrolls whatever scroll area is under it, smoothly (`gui/widgets.py` WheelGuard: an eased slide per notch, notches add up; an inner list at its end hands on to the page), and changes a number box, drop-down or slider only after it was clicked into. The Home page presents readiness, profile/mod counts, play time, activity, and launch controls. Play time (`backend/play_time.py`, `data/play_time.json`) counts how long a game the launcher started runs: the monitor thread credits it every minute while the game runs and the rest when it exits (a launcher closed mid-game loses at most a minute; time the PC slept with the game open counts as at most two minutes), per profile. Home shows the total, the last session and this profile's share; the Profiles page shows each profile's hours. A game started without the launcher, or from `launcher launch` on the command line, is not counted past its start. Profiles support full lifecycle and import/export.

**Mods** shows every mod as a card (`gui/mod_cards.py`): its picture (`thumb.png`, or a tile with its initials), a type badge (BUILT IN, COSMETICS, ...), its name, version and author, and an on / off switch that works without opening the card. The game's own mods (config.ini `[mods]`) come first; All / Enabled / Built in / Installed and the search narrow the list, Grid / List change the view (the list adds a line of each description). Clicking a card opens its details beside the list: picture, description, tags, dependencies, website, a cosmetics pack's items, Enable / Disable and Uninstall. Import mod (or a drop on the window) installs `.sce` / `.zip` packages and mod folders.

**Settings** has a search box over three tabs (every row's name, description, config key and choices; tabs without a match hide). **Game** shows the game's own `config.ini` (in `gamedata\`, or beside `skate 3.exe`): every key as a row with its name, the comment the game wrote and a switch (on / off), a number (with the range its comment gives), a choice or a text box, in a card per section; the `[mods]` switches are the Mods page's cards and are not repeated, and Game files and setup... reopens the first-launch window. **Launch** has the game executable (Browse, Verify), launch options and the logs folder. **Developer** has the `[dev]` testing settings. A change is written at once, only that value's line, onto the file as it is on disk (backend/game_settings.py, gui/game_settings_panel.py); the file is watched, so changes the game makes show too.

**Errors.** An error no code catches (in a button, a box, a timer) is written into `data/logs/launcher.log` with its traceback and shown as "Something went wrong" (the same one at most once in 10 s); the launcher keeps running (`gui/error_report.py`, installed first thing in `main.py`). Before 2026-12-08 PyQt ended the launcher on such an error with nothing logged. A native crash still ends it, but `faulthandler` writes the stacks into `data/logs/crash.log` (a line per launcher start; started again past 1 MB).

Only the **Controllers** page scales itself down to fit a small window (`gui/ui_scale.py`); the sidebar and the other pages stay full size and scroll.

**Controllers** is RPCS3's Gamepad Settings for the game's `gamedata\input_configs` (it replaces the game's separate controller window): players 1-7, handler (Keyboard, DualShock 3 / 4, DualSense, XInput, MMJoystick), device, configuration file (Add New / Remove), a binding per button (click and press the input on the pad, hold several for a combo; Shift+click adds an alternative; right-click clears; Esc cancels), the live stick / trigger preview with what the game gets, deadzones, anti-deadzones, trigger thresholds, multipliers, squircling, vibration, lightbar, analog limiter and pressure mode; Save writes the RPCS3 file and a running game reloads it within 2 seconds. Pads are read only while the page shows (backend/controllers: a Python port of the game's src/input, tests/test_controllers.py on its RPCS3 fixtures). `Skate3CommunityEdition.exe --controllers [--input-configs DIR]` opens on it (also into a launcher that is already open).

On launch the app hides to `QSystemTrayIcon` when available, monitors the directly launched process asynchronously, and restores when it exits. Hashing and package work are service-isolated; production UI integration can move those calls to `QThreadPool` without changing backend APIs.

## Tests

```powershell
python -m pytest
```

Tests cover hashing, missing executables, portable paths, atomic/concurrent settings writes, profile lifecycle/import/export, metadata and archive validation, traversal defense, transactional replacement rollback, dependency/conflict/cycle handling, multi-profile removal impact, CLI parsing, and JSON output. No real game executable is needed.

For a GUI smoke test on Windows: install dependencies, compile UI, run `python main.py`, cancel the wizard if the supported executable is unavailable, and verify resizing/title-bar behavior. Full launch/tray behavior requires the exact supported executable.

## Build

`build.bat` compiles UI files, runs the Python tests, and invokes the PyInstaller spec. It produces one canonical `dist` folder containing console-free `Skate3CommunityEdition.exe`, console-enabled `Skate3CommunityEditionConsole.exe`, shared collected dependencies, `_internal`, and assets. Copy the generated folder as a unit; do not move either executable away from its portable data directory.

## Architecture and future runtime

- `backend/`: Qt-free storage, models, validation, profiles, dependencies, launching, and snapshots.
- `console/`: shared parser/dispatcher, output, and interactive shell.
- `ui/` and `generated/`: Designer source and compiled UI modules.
- `gui/`: presentation/controllers, custom title bar, tray, and first-run flow.
- `tools/sce_tool.py`: uses the launcher's exact package validator.

A future native host can consume `Services.launch_snapshot()` and expose tightly controlled functions to WASM modules. Executing WASM or arbitrary scripting would require a separate permissions model, lifecycle, compatibility checks, and sandbox policy.

