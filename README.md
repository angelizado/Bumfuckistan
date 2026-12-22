# Bumfuckistan

**Bumfuckistan** is a fork of [Skate 3 Community Edition](https://github.com/l-S4M-l/Skate-3-Community-Edition) with some
personal changes, additions and fixes. CE is a native PC rewrite of **Skate 3** (Xbox 360, Title Update 3), written in C++
with a Vulkan renderer. It is not an emulator: it reads the game data from **your own copy of Skate 3** and runs it
natively on Windows. On top of the original game CE adds online play, Skate 1 and Skate 2 worlds, clothes and skaters, a
mod system with a launcher, a Replay Editor with video export, and a long list of quality-of-life options; this fork adds
its own changes on top (see [Features](#features)).

> **You need your own legitimate copy of Skate 3** (an Xbox 360 disc image plus Title Update 3). This project contains no
> game code or assets and does not download them for you. See the [disclaimer](#disclaimer).

- [Features](#features)
- [Installing (from a release)](#installing-from-a-release)
- [Building it yourself](#building-it-yourself)
- [Credits](#credits)
- [Disclaimer](#disclaimer)

---

## Features

### Gameplay and physics
- **The Title Update 3 physics, ported natively**: Easy, Normal and Hardcore, from the retail game's own data.
- **Online Speed**: the game running 2.5% faster, as it does online (on by default, can be turned off).
- **Realistic Mod**: Skater XL-style sliders (with Flick-It kept), Manual Catch, grind magnetism, assist and camera
  options, presets (Realistic, Skate 3 Default, Krinsher Realistic) and Krinsher's 126 Tunables. Press **F12** while
  skating to open its window.
- **Gameplay options**: 1.0 Bounce Pop, retail or strict clean landings, score multiplier on/off, skating out of bounds,
  the Skate 2 S.K.A.T.E. barrier break, speed wobble and speed camera shake sliders.
- **Input Delay** setting (0–500 ms) and the controller read once per game tick like the original.
- **Free camera** (F2, or D-pad Left + right stick click) to fly anywhere and drop back in.
- **Cloth and hair** simulated like the original game.
- **Career**: no story mode; all progression rewards are unlocked and board sales are maxed, so everything is available
  from the start.

### Worlds and maps
- **Port Carverton** and the Skate 3 DLC worlds.
- **Skate 2's San Vanelona** and the Skate 2 DLC locations (Community Center, Oliver Elementary, The Parkade, Rob Dyrdek's
  Fantasy Plaza, Maloof Money Cup), from your own copy of Skate 2.
- **Skate 1's San Vanelona**, from your own copy of Skate 1.
- **Custom maps** made in Blender (`.blend`), with S.K.A.T.E., Spot Battle, Session Spot, 1-Up and Hall of Meat
  challenges, shareable as map packs. See [docs/CUSTOM_MAPS.md](docs/CUSTOM_MAPS.md).
- **Skater XL maps** read straight from your own Skater XL maps folder.
- **skate.Park editor**, with the Object Dropper.
- **Living world** (pedestrians, traffic and AI skaters, including Skate 1 and Skate 2 peds and cars): optional, off by
  default — this fork re-adds the toggle: `living_world = on` in `gamedata\config.ini` or the launcher's
  **Settings > Game** switch (how many of each follows **Start > Free Play > X Settings**).

### Free Play characters and unlocks
- **More Free Play characters**: the picker gains **Special Skaters:** (Skate 3's own marquee characters that never made
  the retail roster — Big Black, Dem Bones, The Deerman, Lizard King, Coach Frank, Cuz, Seb, Shingo and more),
  **Custom Skaters:** (any `.s3skater` bundle dropped in `private/npcs/pros_f` or `private/npcs/pros` is picked up
  automatically, named from its file), **Skate 2 Skaters:** and **Skate 1 Skaters:** (those games' own marquee rosters —
  Terry Kennedy, Mark Gonzales, Danny Way and the rest).
- **Skate 2 / Skate 1 skaters are built at run time from your own copies** of those games, the same way their worlds and
  clothes are: recipes, meshes, textures and skeletons read straight from the disc images and rebound onto Skate 3's
  skeleton — no converted assets shipped. Set `skate2_data` / `skate1_data` in `gamedata\config.ini` to your disc images
  (the same files their worlds and clothes use). Without them those two categories simply do not appear. They ride the
  stock board for now.
- **Unlock everything**: every unlock check in the game returns granted — CAS items (including the hidden promo packs
  like the Dr Pepper pack and the PS3 invite), Free Play characters, park pieces and career rewards. Runtime only: the
  save file is never written, so your legitimate unlocks are untouched.

### Online
- Sign in from the pause menu or Options and skate with others on the Skate 2 PC port community servers.
- Public and private free skates, whole-map "All of" free skates, Skate School and Skate 1 San Van free skates.
- 1-Up, S.K.A.T.E., Spot Battle and Hall of Meat, shared with Skate 2 PC port players when you have Skate 2 set up.
- Lobby codes: the host gets a 6-digit code and friends use **Join By Code**.
- Custom maps, custom challenges, custom pictures and custom items work between CE players.
- Name colour boxes.

### Party Play and challenges
- **Better Party Play**: 1–4 players on your own skaters, your own difficulty, 1-Up rounds, Infinite Rounds, a cutscene
  toggle, scoring boxes and Skate 1 Spot Battles.
- **Custom Challenges**, with the **Smokey's Challenges** pack (97 comp scene sessions as Session Spots).
- All DLC career challenges open.

### Create-a-Skater and customisation
- **Skate 1 and Skate 2 clothes, hair and board parts**, marked S1 / S2, plus a Body picker (Skate 3, 2 or 1) and a
  filter (Y) by game.
- **Pro (marquee) items** and props (phone, camera, backpack and more).
- Undershirts under open jackets, several rings, necklaces and wrist items at once, griptape colour and graphic, eyebrow
  colour, 24 more facial hair styles.
- Switching gender keeps the other gender's outfit.
- **Custom Logos**: your own PNG, JPEG, GIF or MP4 pictures (GIFs and MP4s play) on your clothes, deck and grip, and
  as tattoos. Other CE players online see them, and see you riding your own board.
- **Custom cosmetics packs** (`.sce`) with full PBR materials, made with the Blender add-on and the launcher's Cosmetic
  Builder. See [docs/COSMETIC_KIT.md](docs/COSMETIC_KIT.md).

### Graphics and HUD
- **Graphics Overhaul**: dynamic lighting and shadows, live reflections, a new sea shader, skin shading, neon signs and
  Neon Indicators, custom HDR skies, street lamps (with a Lamp Editor and Glow Painter), fog, bloom, seasonal foliage
  and presets.
- **Weather**: Clear, Sunny, Cloudy, After Rain, Rain, Thunderstorm and Snow, with intensity and Random Weather.
- **Christmas** decorations across the city.
- **HUD Style** (Skate 3, Skate 2 or Skate 1), **HUD Colours**, **Movable HUD** (Retail, Minimal, Streamer and three
  custom layouts, plus a 16:9 HUD area for wide screens) and **Custom Font**.
- Any resolution with resolution scale, FPS cap, VSync, MSAA, FOV 70–130, colour grade and brightness options,
  Performance Mode and an FPS counter.
- **Media Controls**: the game's music controls drive the music app you have playing in Windows.
- **Custom billboards**: your own art on the city's ad billboards. The launcher's **Settings > Game > Billboards** copies
  your pictures into `gamedata\` as `ce_billboard_wide.png` (wide boards, 2:1) and `ce_billboard_tall.png` (tall boards,
  1:2); the game loads them at startup, falling back to the built-in pictures.

### Replays and video
- **F9** records a clip, **F10** saves your last run (or the last two minutes); name it as you save it.
- The **Replay Editor** loads, checks and plays demos, shows the inputs, and has a controller cam.
- **Advanced Replay Editor**: keyframes, free cameras, mouse and keyboard, FX packs, graphics overrides, projects and Quick
  Export.
- **Render Video** straight to H.264, from the game or the command line. See [docs/DEMOS.md](docs/DEMOS.md).

### Launcher and mods
- One-click **launcher** with Home, Mods, Profiles, Settings and Controllers pages.
- Built-in mods switch on and off from the launcher or in game (Options > Mods); `.sce` mod packs install with
  **Import mod** or by dropping them on the window.
- **Signed plugin mods** (`.sce`), such as First Person Bhop (Half-Life 2, CS:GO and Portal movement).
- **Profiles** with import and export, mod dependency and conflict checks, and play-time tracking.
- **Controllers** page for Xbox and PlayStation controllers and keyboard (also **F8** in game); button prompts can be
  Xbox or PlayStation.
- **Automatic updates** that only install releases signed by the CE team, with rollback.
- **Discord status** from the launcher and the game.

---

## Installing (from a release)

### What you need
- **Windows 10 or 11** (64-bit).
- A **graphics card with Vulkan 1.3**.
- **Your own Skate 3** for Xbox 360:
  - the disc image (`.iso`);
  - **Title Update 3**: the package `TU_12K2276_000000C000000.00000000000O3`, or its `default.xexp`. Other title
    updates are not accepted.
- Optional: your Skate 3 DLC packages, your own **Skate 2** (disc image or extracted folder, plus its DLC) and your own
  **Skate 1** (disc image or extracted folder) for their worlds, clothes and Free Play skaters.
- A controller (Xbox or PlayStation) is recommended; keyboard works too.

### Steps
1. Go to the [Releases page](https://github.com/driifty/Skate-3-Community-Edition/releases) and download
   **`launcher.exe`** and **`skate.3.exe`** from the latest release.
2. Put both files in **one empty folder** (for example `C:\Games\Skate 3 CE`). Keep them together.
3. Run **`launcher.exe`**. It renames `skate.3.exe` to `skate 3.exe` and makes the `gamedata` folder next to it.
4. The **Set up Skate 3 Community Edition** window opens. Pick:
   - your **Skate 3 disc image**: it is read where it is, never copied;
   - **Title Update 3**;
   - optionally your **Skate 3 DLC**, **Skate 2** (and its DLC) and **Skate 1**.

   Choose your **online name** (up to 16 characters) and whether to show your Discord status. You can reopen this window
   later from **Settings > Game > Game files and setup...**
5. Press **PLAY SKATE 3** on the Home page.

Your saves, settings and mods live in the `gamedata` folder next to the game. To move or back up your install, copy the
whole folder.

### Updating
The launcher checks for updates itself (**Settings > Launch > Automatic updates**, with **Check now** and **Roll back**).
It only installs a release whose signature checks out against the CE team's key, so an update can't be swapped for
something else. You can also update by hand: download the new `launcher.exe` and `skate.3.exe` into the same folder.

### Mods
- Built-in mods (Graphics Overhaul, Realistic Mod, HUD Style, Movable HUD and the rest) are on the launcher's **Mods**
  page and in game under **Options > Mods**.
- Mod packs come as **`.sce`** files (for example Weather, Christmas, Smokey's Challenges, First Person Bhop and
  cosmetics packs). Install one with **Mods > Import mod**, or drag it onto the launcher window.
- Making mods: [docs/MODDING.md](docs/MODDING.md), [docs/CUSTOM_MAPS.md](docs/CUSTOM_MAPS.md) and
  [docs/COSMETIC_KIT.md](docs/COSMETIC_KIT.md).

### Handy keys
| Key | What it does |
| --- | --- |
| F2 | Free camera (when Debug Camera is on) |
| F5 | 1.0 Bounce Pop on/off |
| F8 | Controller setup |
| F9 / F10 | Record a clip / save your last run |
| F12 | Realistic Mod settings window |

---

## Building it yourself

You build the same game the releases ship, from your own game files. You still need your own Skate 3: nothing
game-made is in this repository, and the build reads and converts your files locally.

> Online play needs the release key that only official builds carry. A build you make yourself plays everything
> offline but can't join the public servers.

### Tools
- **Visual Studio 2022** (or its Build Tools) with **Desktop development with C++**.
- The **[Vulkan SDK](https://vulkan.lunarg.com/sdk/home)** 1.3 or newer.
- **[Python](https://www.python.org/downloads/)** 3.10 or newer.
- Optional: `ffmpeg.exe` on your PATH, for the intro movies and video renders.

### Steps
1. Clone this repository.
2. Put your own game files in `skate 3 files\` (see [its README](skate%203%20files/README.md)):
   - `ISO\`: your Skate 3 disc image (`.iso`), or an extracted disc folder with `default.xex`;
   - `Title Update\`: the Title Update 3 package `TU_12K2276_000000C000000.00000000000O3`, or a bare `default.xexp`;
   - `DLC\` (optional): your DLC packages, or extracted DLC `.big` folders.
3. Run **`SETUP.cmd`**. It:
   - checks your files against the retail hashes;
   - takes them out of the disc image, title update and DLC containers unchanged into `skate 3 files\prepared\`;
   - downloads the pinned ReXGlue SDK source into `.deps\`;
   - configures, builds and tests the `game` preset.
4. Play with **`VIEW_SKATER.cmd`**.

To rebuild after changes:

```powershell
cmake --preset game
cmake --build --preset game
ctest --preset game
```

### Presets
| Preset | What it builds |
| --- | --- |
| `game` | The game and its tests in `build\game` (needs your game files) |
| `playtest` | The single packed `skate 3.exe`, as released, in `build\playtest` |
| `lab` | The physics core and its tests only: no game files or Vulkan SDK needed |

### A complete folder with the launcher
`MAKE_TEST_FOLDER.cmd` builds the `playtest` preset and the launcher, and puts both in a ready-to-play folder. The
launcher needs its own Python environment once:

```powershell
py -3 -m venv launcher\.venv
launcher\.venv\Scripts\pip install -r launcher\requirements.txt
```

See [launcher/README.md](launcher/README.md) and [docs/TEST_FOLDER.md](docs/TEST_FOLDER.md).

### Good to know
- Your own files (saves, profile, `config.ini`, keys) live in `local\`, which git ignores.
- Several checkouts can share one copy of the game files: set the environment variable `SKATE3_FILES` to your
  `skate 3 files` folder.
- A few things are still made from converted files and are not yet part of a clean clone; see
  [research/DEV_SETUP.md](research/DEV_SETUP.md) and [docs/TEAM_SETUP.md](docs/TEAM_SETUP.md).
- Working on the code (or with an AI agent)? Start with [AGENTS.md](AGENTS.md), [PROJECT_MEMORY.md](PROJECT_MEMORY.md)
  and [HANDOFF.md](HANDOFF.md). How the game works is written up in [research/](research/).

---

## Credits

### Skate 2 and Skate 1
- **Wispp**, for **Skate 2**. Wispp's Skate 2 PC port is the base for this project's Skate 2 world and wardrobe, the
  sound engine, physics fixes and online play, and the online servers we skate on are Wispp's.
- **tukkas** and **Gavin**, for **Skate 1**. Their Skate 1 work was our guide to how the engine is built and made the
  Skate 1 side of this project possible.

### Early playtesters
**Wispp**, **pmoc**, **vari**, **shxsta**, **fate** and **Kenny**: thank you for playing the rough builds and telling
us what was wrong.

### Projects that made this possible
- **[Skate 3 Community Edition](https://github.com/l-S4M-l/Skate-3-Community-Edition)**: this fork's parent project — the
  native PC rewrite of Skate 3 that everything here builds on.
- **Skate 2 PC port** (Wispp and contributors, GPL-3.0): the sound engine (`skate2-audio`), the XMA audio decoder
  (`skate2-xma`, based on FFmpeg, LGPL-2.1), the online protocol and servers.
- **[Skate 3 Rust Engine](https://github.com/SK8-ENGINE/skate-3-rust-engine)** (dumbad and contributors, GPL-3.0): an
  earlier engine that parts of this port were checked against.
- **[ReXGlue SDK](https://rexglue.org)** (Tom Clay, BSD-3-Clause), built on **[Xenia](https://xenia.jp)** (Ben Vanik
  and the Xenia contributors): its PowerPC disassembler (from GNU binutils, GPL) turns the game's code into the listings
  our physics is ported from, and its estimate maths is reused.
- **[Skate 3 Community Launcher](https://github.com/l-S4M-l/skate-3-community-launcher)** by **S4M**: where our
  launcher started.
- **S3RecipeHandler** by **S4M**, from Wispp's original reversing: skater recipe data.
- **Krinsher** and **matt**: the *Reflipped* table, whose Tunables and Realistic values are in the Realistic Mod.
- **Smokey** and the Skate 3 comp community: the Smokey's Challenges sessions.
- **Valve's Source SDK 2013**: the First Person Bhop movement.
- **[RPCS3](https://rpcs3.net)**: the layout of our controller settings.
- **[GamePad Viewer](https://gamepadviewer.com)**: the Replay Editor's controller cam art.
- **Skater XL**: its map and grind formats, and the inspiration for the Realistic Mod's sliders.

### Libraries and tools
- **[Lua 5.1.5](https://www.lua.org)** (MIT): the career challenge scripts.
- **[crunch](https://github.com/Unity-Technologies/crunch)** (Richard Geldreich, Binomial and Unity, zlib): Skater XL
  texture decoding.
- **[stb_vorbis](https://github.com/nothings/stb)** (Sean Barrett, MIT / public domain): Ogg Vorbis audio.
- **[OpenEXR](https://openexr.com)** (BSD-3-Clause): EXR sky images.
- **[BigSoundBank](https://bigsoundbank.com)** (Joseph Sardin, CC0): rain and thunder sounds.
- **[FFmpeg](https://ffmpeg.org)**: the XMA decoder's origins and optional video encoding.
- **[Vulkan](https://www.vulkan.org)** and the **LunarG Vulkan SDK**: rendering.
- **[PyQt5](https://riverbankcomputing.com/software/pyqt/)** and **[PyInstaller](https://pyinstaller.org)**: the
  launcher.
- **[Blender](https://www.blender.org)**: custom maps and cosmetics.

The licence texts are in [docs/licenses](docs/licenses) and [third_party](third_party).

### And
Everyone in the Skate 3 community who tested, reported bugs, made content and kept the game alive.
[Support the project on Ko-fi](https://ko-fi.com/skate3community).

---

## Disclaimer

Bumfuckistan (a fork of Skate 3 Community Edition) is an unofficial, non-commercial fan project. **We have no affiliation with Electronic Arts
(EA)** or EA Black Box, and the project is not endorsed or sponsored by them. *skate.*, Skate 2 and Skate 3 are
trademarks of Electronic Arts Inc.; all other trademarks belong to their owners.

This repository and its releases contain **no game code or assets** from EA's games. **Every use of this rewrite needs
legitimate copies of the games to work**: Skate 3 (and Skate 2 or Skate 1 for their content) must come from discs or
downloads you own. Please don't ask for, or share, game files.
