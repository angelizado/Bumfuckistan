# Plugin mods (HOST, Community Edition)

2026-12-08, branch `first-person-bhop`. A plugin mod is code that ships in its own `.sce` instead of in the game. User (via the CE main
session): "make it a sce mod file so it doesnt show up for people if they dont got the sce file dont gotta be encrypted just dont wanna
croud the mod page"; then "pack as much code into the sce btw instead of putting it into the [exe] just so were not wasting compile time on
fun code". The first one is First Person Bhop (research/modding/FIRST_PERSON_BHOP.md). Not retail behaviour.

## The pack

A plain `.sce` (zip) of type `plugin`:

    info.json          "type": "plugin", "id", "name", "version", "author", "description", optional "default_on" (false)
    thumb.png
    mod/plugin.dll     the code: an x64 DLL with one export, s3_plugin_api (the ABI below)
    mod/plugin.dll.sig its signature (below)
    mod/...            anything else the plugin reads (First Person Bhop: mod/styles/*.cfg)

No encryption (unlike the TAS mod, which carries a key). The launcher installs it like any pack (Import SCE) and at each launch copies
the enabled plugin packs into `gamedata\plugins\<id>` (launcher/backend/plugins.py, sync_pack_folder: a folder there without the launcher's
marker is the player's own and left alone). The playtest layout passes that folder as `--plugins-dir`; a dev run reads `plugins` beside
the exe (the build copies each plugin's pack there) and `local\plugins`.

## Signed code only

A plugin runs with the player's rights, and packs are shared between players, so the launcher only installs and copies a plugin whose DLL
is signed with the Community Edition release key (the same Ed25519 key as release builds: launcher/backend/release_signing.py).
`mod/plugin.dll.sig`:

    sce-plugin-signature 1
    plugin.dll <sha256 of the DLL, lowercase hex>
    sig <base64 Ed25519 signature of the two lines above, joined with LF>

`tools/sign_plugin.py DLL` writes it with the private key (local\release-signing\sce-release-signing-key.txt, or --signing-key / the env
SCE_RELEASE_SIGNING_KEY; never printed). The build signs each plugin when it finds the key (`--if-key`: without it the pack is built
unsigned and the build says so). The launcher checks: an x64 PE, the signature good for those exact bytes against its built-in public key
(backend/plugin_signing.py); refused otherwise, at import and again at every launch (a changed DLL is left out and logged). The env
`SCE_ALLOW_UNSIGNED_PLUGINS=1` lets a developer install their own unsigned build (with a warning). The game itself does not check
signatures: it loads what is in the folders it is given (a folder put there by hand is the player's own choice, like any exe).
The DLL is built with its own static C runtime (no Visual C++ redistributable needed) and `/Brepro`, so the same source gives the same
bytes and a rebuild does not need a new signature.

## The game's side (tools/deck_viewer/plugin_host.hpp / .cpp)

- Found once a process: every folder of the given roots (and a root that is itself a pack) whose info.json says `plugin`, in folder
  order; a second pack with an id already loaded is skipped. `LoadLibraryExW` with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR |
  LOAD_LIBRARY_SEARCH_SYSTEM32` (no DLL from the working folder); `s3_plugin_api(S3PLUGIN_ABI_VERSION)` must return a table of that ABI.
  Log lines: `PLUGIN "<name>" <version> (<id>) from <folder>, N settings`, `PLUGIN pack <folder> not loaded: <why>`, `PLUGIN none installed`,
  and the plugin's own `PLUGIN <id>: ...`.
- Each one becomes a mod on Game Settings > Mods: `ModManager::add_pack_mod` (modding/include/skate3/modding/mod_manager.hpp), listed
  with the built-in mods in id order only while added. Its page: Enabled, the plugin's rows (each a choice between named values; the pick
  saved in local\mod-data\<id>\storage.txt under the row's key as a 0-based index and handed to the plugin at the start and on every
  change), Version, By. Its on / off is saved in local\mods.txt like a built-in mod's; it has no config.ini key (the launcher's own pack
  switch is the outside one). `--mod <id>=on|off` takes a plugin's id too.
- Every presented frame main.cpp calls each plugin's `frame()` (after the frame's held gate, before the ticks' results are drawn) with
  the pad, the keyboard (when the window is in front), the mouse motion while the plugin holds the mouse, the wheel, where the skater and
  the game camera are, whether the mod is on, whether the game is held, and whether the plugin may take the player now ("allowed": free
  roam only, not in a challenge, a cutscene, the Replay Editor, Edit Skater, the object dropper / park editor, a demo or TAS run, an online
  challenge's round; an online free skate is free roam since 2026-12-11, and while a plugin has the player the other games get him as a
  T-pose at the plugin's `focus`, facing its view's horizontal way, the board at scale 0, which new games do not draw: online_play::tpose_wire).
- What a plugin can do (S3PluginOutput):
  - `possess`: it has the player. His skater gets neutral pads and is pinned (graph->set_pinned: the ForceBrake a pinned actor gets), is
    not drawn (viewer.set_player_hidden: his board at zero scale, the people and props in the same stream stay; his character's joint
    poses empty, as in the park editor), the view is the plugin's eye / direction / field of view (before the debug camera, which still
    wins), and the world streams round the plugin's focus point. Leaving possession resets the game camera behind the skater.
  - `place`: the skater put somewhere on foot (main.cpp location_teleport: Actor::Teleport -> Teleporting 702 -> 500), only while
    allowed (a challenge's own start teleport is never overridden).
  - `capture_mouse`: the cursor hidden, clipped to the window and held in its middle; its motion comes back next frame
    (plugin_host.cpp MouseCapture; let go while held / not in front / in hidden runs).
  - `hud` (a line at the bottom middle) and `crosshair` (a cross in the middle), drawn by PauseMenuHost::render_plugin_overlay in the HUD
    font, never over a menu.
- The world for sweeps: `set_world(&viewer.collision())` each frame; a sweep is TU3's rounded-triangle sphere sweep (camera_sweep.hpp
  triangle_segment) over `query_bounds`, every triangle (water too), keeping the first contact the sphere moves INTO (a contact it moves
  away from or along is passed: a body resting on the ground must be free to slide along it).

## The ABI (modding/include/skate3/modding/plugin_abi.h, version 1)

C only (the plugin has its own runtime and heap). `S3PluginHost` (log, sweep, pack_dir, data_dir, test = env SKATE3_PLUGIN_TEST),
`S3PluginSetting` (key, title, values '\n'-separated, default_index), `S3PluginFrame`, `S3PluginOutput`, `S3PluginApi` (abi_version,
size, version, setting_count / settings, create, destroy, set_setting, frame). The instance lives for the process; `S3PluginFrame::scene`
changes on every map load / travel (start over). A new capability means a new ABI version (or new fields at the end, with `size`).

## Building one

`plugins/<name>/CMakeLists.txt`: a SHARED library named `plugin` with MSVC_RUNTIME_LIBRARY MultiThreaded and /Brepro, its tests, and a
custom target that assembles the pack (info.json, thumb.png, mod/...), signs mod/plugin.dll (tools/sign_plugin.py --if-key), zips
`<build>/<Name>.sce` and copies the pack beside the exe (`plugins\<id>`). `plugins/CMakeLists.txt` adds each; nothing in the exe depends
on them (the playtest preset builds only the exe). See plugins/bhop.

## Checks

- ctest `mods_builtin` (tests/rendering/mods_check.cpp "plugins"): without its pack a plugin mod is not listed; with it, listed once in
  id order, off until switched on, its rows and saved picks handed to it, the next start switched on again with its pick.
- launcher `tests/test_plugins.py`: a signed pack installs; unsigned / another key / changed DLL / not a DLL / 32-bit refused; the dev
  override; a launch copies only signed enabled plugins and takes a disabled one out again.
- Hidden runs: `PLUGIN "First Person Bhop" 1.0.0 (first-person-bhop) from ...build\game\tools\deck_viewer\Release\plugins\first-person-bhop, 8 settings`;
  with `--plugins-dir <empty folder>`: `PLUGIN none installed` and no Mods entry.
