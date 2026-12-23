# PS4 port work

`build.bat` currently builds a **diagnostic-only OpenOrbis PS4 PKG**, not a playable port. It links the existing `src/native_body.cpp` physics kernel and runs a deterministic displacement smoke test. The full PC app remains Windows/Vulkan-specific; renderer, game-data loading, audio, menus, and controller input are not ported yet.

## Build

Run `ps4\build.bat` from Explorer, Command Prompt, or PowerShell. It uses the OpenOrbis toolchain under `C:\Users\Angel\Documents\PS4DevKitETC\OpenOrbis\PS4Toolchain` unless `OO_PS4_TOOLCHAIN` is set, and clang 18 from `C:\Program Files\LLVM\bin`. Output is in `ps4\out\`.

The build compiles the diagnostic entrypoint plus the existing project physics source, creates an eboot, writes SFO/GP4 metadata, builds a PKG, and runs package validation. The package is an unsigned homebrew/fake package; console installation requires a compatible homebrew-enabled PS4. No console install or runtime test is performed by the build.

## Core compile and link checks

Run `ps4/build_core.bat` after `SETUP.cmd` has generated the TU3 code. It compiles all 38 current `skate3_core` translation units for OpenOrbis and writes `ps4/out/core/libskate3_core.a`. Run `ps4/build_core_link_probe.bat` next: it compiles the existing BIG and RX2 world readers (`assets/src/big_archive.cpp`, `zlib_inflate.cpp`, and `rx2_world.cpp`) into `libskate3_big_archive.a`, then force-links that archive and every core member into `core_link_probe.elf`. The RX2 object uses `SKATE3_SINGLE_THREADED_ASSETS=1` because the bundled PS4 C++ runtime lacks the thread/TLS support required by the host's async/range-reader path; the PS4 build uses the equivalent sequential cell path. Finally, `ps4/build_core_probe_pkg.bat` produces and validates the diagnostic-only package `ps4/out/core_pkg/IV0000-BUMB00002_00-BUMFCORELINK0001.pkg` (version 0.3.0). If configured, the app checks one-byte reads from unchanged `default.xex`/TU3 `default.xexp`, parses the `db.big` index, opens the retail `worldDIST_University.big`, and reads/parses one `Pres` cell through `WorldArchive` and `parse_rx2`. The existing Windows tool parsed the prepared retail cell `cPres_-350_-1050_high` as 2 assets, 3 meshes and 1 texture; the corresponding PS4 runtime path is built but not exercised. The app also runs one synthetic joint iteration; it does not render gameplay. No retail data is included in the package, and it has not been installed or run on a PS4.

For the optional external-data read check, copy the complete PC `skate 3 files` directory (including `prepared/setup.json`) to a PS4-readable location such as `/data/skate3-files`. Create `/data/bumfuckistan-game-root.txt` with one line containing that absolute folder path. With `/data/skate3-files` as the example, the file contains `/data/skate3-files`. On launch, the probe reports `GAME_FILES_ROOT_READY`, `RETAIL_READ_PASS ...`, `BIG_INDEX_PASS entries=...`, and `WORLD_CELL_PASS cells=... atoc=... assets=... meshes=... textures=...` if the files and one University cell parse successfully. If the config is absent or invalid, it reports `GAME_FILES_ROOT_MISSING` and still runs the synthetic joint smoke.

## Playtest log

The original `ps4/build.bat` port probe appends its stage markers and physics result to `/data/bumfuckistan-ps4.log` and also prints them to the console output stream. Retrieve that file from the console's `/data` directory (for example with your existing FTP/file-transfer workflow) and send it back with the exact firmware and GoldHEN version if startup fails. That diagnostic exits after its smoke test.

Expected log tail:

```text
BOOT app=Bumfuckistan_PS4_Port_Probe version=0.1.0
STAGE logger_initialized
PHYSICS_SMOKE position_x=12.000000 displacement_x=2.000000
RESULT PASS stage=physics_smoke
LIMITATION diagnostic_only=no_renderer_no_gameplay_no_controller_input
```

The Core Link Probe writes `/data/bumfuckistan-core-link-probe.log`; its `BIG_INDEX_PASS entries=...` line is only a PS4 result after that package has actually been run there. The current PC checks validate OpenOrbis compilation/linking and the shared parser against the prepared game data, not PS4 filesystem or runtime behavior.

This is only a first toolchain/integration slice. A real game port still needs a PS4 renderer backend, controller/audio/platform layers, asset/data path adaptation, and iterative console validation. Existing game assets are not copied or converted by this target.
