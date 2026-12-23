HANDOFF.md: READ THIS FIRST. Shared by Codex and Claude (format version 1). Trimmed 2026-11-29: old, finished entries are one-line footnotes at the bottom.

HOW THIS FILE WORKS
- One root HANDOFF.md for every agent; no Claude-only copy. New entries go at the TOP of "ENTRIES, NEWEST FIRST" below: a CAPS heading line

  (WHAT, then date, branch, worktree, session and the user's words in brackets), then "- " bullets: what was done, what was checked, what is
  NOT checked or open, and the commit / merged / pushed state. Link research/ and docs/ instead of copying proof in here.
- Keep an entry in full only while it is current: open or unfinished work, something waiting on the user, or the latest state of a live area.
  When it is finished and merged, cut it to ONE footnote line at the bottom (title, date, commit + line range, doc path, "open:" if anything is
  left) and remove the full text. Never remove an entry without that pointer. Leave other sessions' entries as they wrote them.
- Old text: a footnote's `<hash> L<from>-<to>` is a line range of HANDOFF.md at that commit:
  `git show <hash>:HANDOFF.md | sed -n '<from>,<to>p'` (PowerShell: `git show <hash>:HANDOFF.md | Select-Object -Skip <from-1> -First <count>`).
  8c13399c is the file before the first trim (2026-11-29, 10459 lines, every entry back to 2026-10-27). A later trim adds footnotes with its own hash.
- A full hand-over (stopping a task, or running out of context) uses the v1 shape: a header block `Format version: 1` / `Updated:` / `Updated by:` /
  `Checkpoint:`, then 1 Active task and user instructions, 2 Repository and working tree, 3 Implemented state and evidence, 4 Validation and
  reproduction, 5 Open problems and failed checks, 6 Next actions in order. Replace stale state with the real current state; do not copy an old
  chat prompt over newer work. Stable preferences go in PROJECT_MEMORY.md, findings and proof in research/. The rules for every session: AGENTS.md.

CURRENT STATE (2026-12-16; trimmed by the CE main session, user: "clean up the codebases notes")
- The full entries below are the current ones: today's merges (not in a playtest yet), held / unmerged branches and the latest
  playtest. Everything else is a footnote at the bottom. The 2026-11-30 LIVE AREAS list is a footnote too.
- Releases: v.0.3.1 = playtest 280748 (GitHub release by the user, 2026-12-15); tag V.0.3.2 on 3a60ee2d. Tag V.0.3.4 on f27379b2. Playtest 671478 (2026-12-18). `shader-rewrite` merged 2026-12-17 (entry below); no held branch.

ENTRIES, NEWEST FIRST
FULL PS4 ENGINE PORT REQUEST (2026-12-22, branch `ps4-port`, work in progress; user: "make the ps4 port for the entire engine and platform code, so we can make a build that uses the ISO and update file, porting it correctly to PS4 and allowing me to playtest the game on PS4 and the engine").
- Architecture survey confirms no PS4 target in root CMake: `ps4/build.bat` links only `ps4/port_probe.cpp` plus `src/native_body.cpp`; `skate3_core` and CPU scene preparation are separate from the Windows Vulkan renderer, Win32 window, Windows controller manager, and WinMM audio output. No current PS4 game entrypoint, renderer, audio or controller backend exists; the later core probe adds only a diagnostic external data-root check. Game files stay in the ignored folder and must be read unchanged at runtime.
- First OpenOrbis syntax probe for `src/collision_asset.cpp` failed on shared I/O portability (`long_path.hpp`'s non-Windows virtual-path comparison used `std::wstring`; directory_entry ordering delegated to unsupported `filesystem::path <=>`) and OpenOrbis libc++ missing `std::bit_cast` used by core/asset code. Added conditional native-string comparison and a manual `std::strong_ordering` path in `platform/include/skate3/io/long_path.hpp`; Added a Clang `__builtin_bit_cast` / standard `std::bit_cast` / same-size `memcpy` compatibility helper at `include/skate3/bit_cast.hpp`, rewired all current `src/` and public-header `std::bit_cast` uses to `skate3::bit_cast`, and added `bit_cast_contracts` to CTest. OpenOrbis syntax checks now pass for `src/collision_asset.cpp`, `src/world_query.cpp`, and `src/triangle_feature.cpp`; the Windows/MSVC `skate3_core` target builds and 15 targeted core tests pass (including `bit_cast_contracts`). A 37-translation-unit OpenOrbis syntax-only sweep passed after fixing float-math portability (`std::fma`/`std::pow`/`std::sqrt` overloads) and environment access; this does not prove code generation or linking. Added `ps4/build_core.bat` to compile/archive the CPU core. Its first real object build compiled 18 translation units then failed at `src/joint_solver.cpp` because the MSVC-only FMA3/SSE4.1 fast solver was emitted for the OpenOrbis baseline. Guarded that optimized path behind `_MSC_VER`, leaving the portable scalar solver on PS4; the Windows/MSVC core rebuild and 15 focused CTests pass afterward. After the user renewed approval, `ps4/build_core.bat` compiled all 38 current CMake `skate3_core` translation units, including `src/deck_lab.cpp`, and produced `ps4/out/core/libskate3_core.a` (9,920,780 bytes). Programmatic comparison found no missing or extra sources versus CMake; archive inspection confirmed 38 unique members. `llvm-readobj` identified `joint_solver.o` as ELF64 x86-64 FreeBSD relocatable. `ps4/build_core_link_probe.bat` then compiled `assets/src/zlib_inflate.cpp` and `assets/src/big_archive.cpp` for OpenOrbis into `ps4/out/core/libskate3_big_archive.a` (533,894 bytes; members verified as those two objects), and force-linked every core archive member plus the BIG parser into `ps4/out/core/core_link_probe.elf` (5,459,856 bytes). `llvm-readobj` reports ELF64 x86-64 PIE/SharedObject, entry `0x20`, with `libkernel.so` as its only dynamic dependency; its ABI metadata matches the existing diagnostic ELF. `ps4/build_core_probe_pkg.bat` produced and validated diagnostic PKG `ps4/out/core_pkg/IV0000-BUMB00002_00-BUMFCORELINK0001.pkg` (6,619,136 bytes; SHA-256 `52752cfea615719c390661dd9228080cddfe7b89db2d0f71a4c1afe51fa1162a`), title `Bumfuckistan PS4 Core Link Probe`, TITLE_ID `BUMB00002`, version `0.2.1`. Extracted `/uroot/eboot.bin` matches the staged eboot byte-for-byte (SHA-256 `d8d528bdcfb65405c00117023009ff69c8b4573caa0722d765826dc6252dfb0d`); extracted package contents include no retail assets. The app executes one synthetic joint iteration and logs to `/data/bumfuckistan-core-link-probe.log`; with `/data/bumfuckistan-game-root.txt` configured, it checks one-byte reads from unchanged `default.xex` and TU3 `default.xexp`, then parses the `db.big` header/index with the existing `BigArchive` reader. On the prepared PC data, that reader found 1,530 entries; PS4 runtime remains unverified. It does not render gameplay. This proves compile/link/package structure only, not execution or a playable game. The syntax-only sweep covered 37 translation units; the successful object build covered all 38 current core units, including `deck_lab.cpp`. No package was installed or sent to a console.
PS4 PORT STATUS: CORE + WORLD-ASSET DATA PATH (2026-12-23, branch `ps4-port`, implementation commit `20a8be39` pushed to `origin/ps4-port`, not merged; latest user approval: "ill approve and you keep going").
- Added `assets/src/rx2_world.cpp` to the OpenOrbis asset-reader build and extended diagnostic package v0.3.0 to use `WorldArchive` and `parse_rx2` on one real University `Pres` cell (`cPres_-350_-1050_high`) when the external root file is configured. The Windows `skate3_rx2_inspect.exe` parsed that prepared ISO/TU3-derived cell: 232 `Pres` cells / 2,665 ATOC records; selected cell has 2 assets, 3 meshes and 1 texture. This is host-side parser evidence only; the same path is compiled and linked for PS4 but not run on hardware.
- OpenOrbis link initially failed on `__cxa_thread_atexit_impl` from RX2's host async/thread-local range-reader path. Added `SKATE3_SINGLE_THREADED_ASSETS` branches that use ordered synchronous cell reads and a local range reader; the OpenOrbis object then compiled, and the whole core plus asset readers linked successfully. This is an initial compatibility path, not a performance-tested streaming backend.
- Rebuilt the ELF and diagnostic-only PKG v0.3.0. `PkgTool.Core` package creation/validation succeeded; extracted `eboot.bin` matches staged content byte-for-byte. PKG is 6,619,136 bytes (SHA-256 `1e55013fa8124987e1d8050bc791f6a3f6f7d963193c67f398183ca0c7a8bb8f`); eboot is 3,696,336 bytes (SHA-256 `15fbc9c0dfb822e28209785f3324a069e8e1750dcde458ea6d2e898ec3cd8e40`). Extracted SFO reports title `Bumfuckistan PS4 Core Link Probe`, title ID `BUMB00002`, version `0.3.0`. No retail files are packaged; no console install or launch occurred.
- The shell PATH lacks `ctest`; running the Visual Studio CMake `ctest.exe` by its cached absolute path with `-C Release -R 'rx2|big_archive|bit_cast'` passed `bit_cast_contracts` (1/1; no RX2/BIG test matched). The existing full suite status remains 265/268, with `no_new_private_reads`, `game_volume` (no DLC supplied), and `playtest_config_exposure` still unresolved as described above. This remains a diagnostic package, not a playable port: PS4 renderer, controller/audio backends and full game entrypoint are still absent.

PS4 PORT DIAGNOSTIC PKG BUILT AND VALIDATED (2026-12-22, branch `ps4-port`, uncommitted; user: "compile and ill approve if needed").
- `ps4/build.bat` now completes with OpenOrbis/LLVM 18.1.8 and PkgTool. The initial builds exposed libc++ requiring `_GNU_SOURCE` for POSIX declarations and the bundled libc++ lacking C++20 `std::bit_cast`; added `_GNU_SOURCE` and replaced bit reinterpretation in `src/native_body.cpp` with `std::memcpy` (same object-representation semantics under the existing 32-bit IEEE-754 assertion). Port probe uses `memcpy` too.
- Built ELF 758,808 bytes, OELF 797,272 bytes, eboot 517,392 bytes; PKG `ps4/out/IV0000-BUMB00001_00-BUMFUCKISTAN0001.pkg` 6,619,136 bytes. `PkgTool.Core.exe pkg_validate --verbose` passed all reported checks. Extracted package; `cmp` of staged and extracted `/uroot/eboot.bin` returned 0. Extracted SFO reports TITLE `Bumfuckistan PS4 Port Probe`, TITLE_ID `BUMB00001`, VERSION `0.1.0`. Package SHA256 `b5374e1f0c9e99c27fdd3f1953037048b18e1787e1b70896f7e106c15a8cb3cd`; eboot SHA256 `97b0a85be2500e382cc7930dd6cbbda2a81fbd64f88bba527b42020191bb07d2`.
- User then supplied `C:\\Users\\Angel\\Documents\\PS4\\Skate_3` and clarified the setup inputs. Hard-linked (no 6.4 GB duplicate) `Skate_3.iso` and TU3 package into the repo's ignored `skate 3 files\\ISO` and `Title Update` folders. `python -B tools/setup/setup.py --no-build` identified media ID `5C087C2C`, confirmed known edition/version 3 and TU3 verified, extracted 101 game files (6.0 GB) unchanged and mapped update to `default.xexp`; ReXGlue v0.10.0 download/preparation succeeded. No DLC was provided.
- The original `SETUP.cmd` attempt failed because `py -3` resolved to a missing Python executable; patched its launcher check to use `py` only if `py -3 --version` succeeds, otherwise falling back to `python`. Full setup then stopped because Vulkan SDK tools were missing. User approved installation; winget installed pinned `KhronosGroup.VulkanSDK` 1.4.370.0 from LunarG (installer hash verified by winget). Confirmed all four required tools in `C:\\VulkanSDK\\1.4.370.0\\Bin`. A fresh Release CTest run after the portability and solver changes reports 265/268 passing. `no_new_private_reads` found four unallowlisted literals in `tools/deck_viewer/main.cpp`, `skate1_marquee_skater.hpp`, and `skate2_marquee_skater.hpp` (`private/cas/skate1_marquee`, `private/cas/skate2_marquee`) plus one obsolete allowlist entry; do not suppress/whitelist without resolving the source reads. `game_volume` passed all 101 ISO extraction comparisons and found 1,530 db.big entries; its only failure was 0 optional DLC packages / 0 DLC files. `playtest_config_exposure` remains stale: current default config exposes `living_world off` while the test says it was removed on 2026-12-11 (README already documents re-added Living World). The built `build/game/tools/deck_viewer/Release/skate3_deck_viewer.exe` launched via `VIEW_SKATER.cmd` and rendered the in-game plaza/skater; shader compilation was still in progress on the last capture, and controls were not tested. This is a Windows/Vulkan native build, not a PS4 game PKG. Existing diagnostic PKG remains the only PS4 artifact.
- ELF inspection via `llvm-readobj` reports ELF64 x86-64, PIE, PT_LOAD segments, NEEDED `libkernel.so`; stdlib/libc linked statically. No actual hardware launch or runtime smoke result. This remains a diagnostic-only PKG, not a playable port. On console, test install/launch and retrieve `/data/bumfuckistan-ps4.log`; then use firmware/HEN and exact log to progress platform work. Do not claim console success.
SKATE 1 PALETTE-SPLIT DRAWS FIXED (2026-12-22, branch main, deployed to the test folder, NOT committed; user: "skate 1's dem
  bonez is missing most of his legs and feet except for the upper part of his left leg" / "hes also missing a singular top
  part of his right thumb").
- Root cause (probe --tri survey of all 42 Skate 1 marquee recipes, 184 components): a recipe's material instances map to
  the part's DISTINCT VERTEX BUFFERS, not to its mesh descriptors (184/184 components: instances == distinct VB count, no
  exception). Descriptors sharing a VB are ONE geometry split into draw calls by Skate 1's bone-palette limit (dem_bones
  Torso: 68 joints over palettes of 60 + 12, shared VB, separate IBs). The old builder read only min(descriptors,
  instances) descriptors, on the theory that extra descriptors re-drew the same vertices (ip_eric's Leg: identical position
  hashes) — that compared vertices, not triangles. dem_bones' second draw is 2859 triangles in no other descriptor (lower
  legs, feet, right thumb, y 0.013..1.032); ip_eric's and ip_mike1's second draws are their SHOES (~1000 unique triangles
  each, y -0.008..0.32) — all three recipes were missing geometry, only dem_bones made it obvious.
- Fix: CasPartGeometry gains vertex_buffer_key (the raw VB section's file offset, set in read_cas_part_geometry,
  assets/src/cas_part_geometry.cpp); tools/deck_viewer/skate1_skater.hpp now reads EVERY mesh descriptor, groups them by
  vertex_buffer_key (first-appearance order) and takes the material from instances[group] (clamp to the last instance =
  PROVISIONAL, unobserved — every recipe has exactly as many instances as distinct buffers). Behavior identical for all
  2-VB files (group order == descriptor order there), so Big_black & co. are unchanged. Cache key v5 -> v6 in
  skate1_marquee_skater.hpp: old caches fail the key and rebuild on next selection, no manual clearing. Probe
  online/tools/skate1_probe.cpp gained a --tri mode (per-descriptor section table, vdesc/ibd/vbd/palette ids, raw section
  offsets, triangle-set comparison between descriptors sharing a vbd). Survey proof: /tmp/tri_survey.txt +
  /tmp/tri_summary.txt (184 OK, 0 mismatch).
- Built (cmake --build build/game --target skate3_deck_viewer --config Release, exit 0, fresh exe 70,487,040 bytes) and
  deployed: .TESTING BUILDS/Skate 3 Community Edition/skate 3.exe = build/game/tools/deck_viewer/Release/
  skate3_deck_viewer.exe, sha256 C58F7E79A2B96A54B09B5B53D7F0BA06BDF4C88F006C542B5356CDC79B55D3ED, gamedata/sce-build.json
  build_id "skate1-palette-split-draws". NOT yet playtested by the user; commit/push only on the user's word.
- Expected confirmation in gamedata/last_run.log when dem_bones is selected: "SKATE1_MARQUEE dem_bones built: 2 parts"
  (was 1) plus the note "2 mesh descriptors share 1 vertex buffers (a bone-palette split): every descriptor drawn".
  ip_eric and ip_mike1 gain their shoes from the same fix.
- Environment gotcha: Git Bash `find` resolves to C:\WINDOWS\system32\find.exe (Windows FIND, not GNU) — every `find`
  command silently fails (2>/dev/null hides it); use /usr/bin/find. This caused false "file not found" negatives earlier
  in the session.
- Open follow-ups (not done, no user reports): the Skate 2 marquee path (tools/deck_viewer/skate2_skater.hpp:87) and the
  Skate 1 CAS-parts path (assets/src/foreign_cosmetics.cpp:472,525) call read_cas_part_geometry WITHOUT mesh_index, so a
  multi-descriptor part file there throws (caught -> note) instead of silently dropping draws; descriptor counts not
  surveyed for those archives.
README REBRAND (2026-12-22, user: "u forgot to update the readme with bumfuckistan branding" / "no just rename the Skate 3
  Community Edition stuff with Bumfuckistan, mention its a fork... and add the Skate 3 Community Edition repo url to
  Projects that made this possible"). README.md: title now "# Bumfuckistan", intro says it is a fork of S3CE
  (https://github.com/l-S4M-l/Skate-3-Community-Edition — same repo as the old driifty URL, renamed/transferred) with
  personal changes/additions/fixes; Features gains the Custom billboards bullet (launcher Settings > Game > Billboards
  copies ce_billboard_wide.png 2:1 / ce_billboard_tall.png 1:2 into gamedata, game loads them at startup) and the Living
  world bullet now documents the re-added living_world toggle (config.ini / launcher Settings > Game); Projects that made
  this possible leads with the S3CE repo link; disclaimer rebranded. Committed and pushed to origin/main (Bumfuckistan).
  Left as-is deliberately: the releases link still points at upstream CE releases (the fork has no releases yet) and the
  "Set up Skate 3 Community Edition" window name (actual launcher UI text).
PUSHED TO THE FORK (2026-12-22, user: "setup the two git remotes now then commit all ur changes and push to bumfuckistan").
- Remotes: origin = https://github.com/milliethompson/Bumfuckistan (push target), upstream =
  https://github.com/l-S4M-l/Skate-3-Community-Edition (fetch/merge target). One working copy, standard fork workflow.
- Commit e4d535fb (31 files, +2183/-36, author milliethompson <283304524+milliethompson@users.noreply.github.com>,
  repo-local identity set per the user's choice; the previous repo-local identity was a joke config) with the full
  feature set + README + HANDOFF + diagnostic tools + .gitignore /share/. Merge d29de37b brings in upstream's
  8a8a4a7f (preset spelling). Pushed: origin/main = d29de37b (fast-forward from the fork's 8a8a4a7f). Verified via
  git ls-remote.
- Excluded from the commit per the user's choices: /share/ (now gitignored — another session's delivery staging with a
  69 MB built skate3.exe that carries the derived online secret; never commit it) and the two skate 3 files placeholder
  README.txt deletions (left as uncommitted working-tree deletions; .gitignore documents the placeholders as
  intentionally tracked). Secrets scan of all committed files: clean; /private/, /local/, /research/private/,
  /.TESTING BUILDS/, /build/ all gitignored.
- Known issue carried into the push (stated in the commit message): the launcher's own tests fail on the uncommitted-
  then-committed game_settings_panel.py WIP (2 failed / 296 passed) — the fork's launcher build is broken until that
  WIP is fixed. Future workflow: git fetch upstream && git merge upstream/main to take S3CE changes, git push origin
  main to publish.
ALly PORT + FORK README (2026-12-22, branch `main`, uncommitted; user: "can i send the launcher.exe and skate 3.exe to my
  asus rog" / "i already have the ... isos installed on my rog ally" / "make the readme reflect what is new in Bumfuckistan").
- README.md updated (uncommitted): intro now says "worlds, clothes and skaters"; new Features subsection "Free Play
  characters and unlocks" documenting Special Skaters / Custom Skaters / Skate 2 Skaters / Skate 1 Skaters categories,
  the run-time builds from the player's own ISOs (skate2_data / skate1_data), and UNLOCK EVERYTHING (g_unlock_everything
  = true in cas_unlock_policy.hpp: every unlock check granted — Dr Pepper promo pack, PS3 invite, hidden items, park
  pieces, career rewards; runtime only, save never written); "What you need" now says "worlds, clothes and Free Play
  skaters".
- Ally folder built at `.TESTING BUILDS/Skate 3 CE - Ally` via `python tools/make_test_folder.py OUT --no-game-files`
  (config.ini pre-seeded with the user's settings). Game exe built+packed OK (80,230,355 bytes, 71 MB program + 9 MB
  packed / 32 files, S3PLYPK1 trailer present, sha256 matches sce-build.json, build_id 127747). The LAUNCHER step
  FAILED: launcher/build.bat's tests fail against the uncommitted launcher/gui/game_settings_panel.py WIP (another
  session's; the GAME_KEYS_ADDED tuple ("world_dmos", "exposure_ev", "verbose_log") looks malformed) — 2 failed,
  296 passed. Worked around by copying the known-good launcher.exe from the current test folder. Caveats for the
  user: turn launcher automatic updates OFF on the Ally (no gamedata/launcher settings there yet); the copied
  launcher carries the older build's self-stamp (affects its update channel, not exe verification).
- Other uncommitted WIP in the tree NOT from this session (flagged to the user, not documented in the README):
  living_world re-added as a config switch (playtest_config.hpp, game_settings_panel.py — today), CE billboards
  picker in the launcher settings panel (game_settings_panel.py), small hooks (create_skater.cpp, cas_sources.cpp,
  pause_submenus.cpp, park_editor_host.hpp, progression_rewards.cpp — these support unlock-everything).
- Git question answered in chat (not acted on): multiple remotes in one working copy is the standard fork workflow —
  rename origin to upstream (l-S4M-l/Skate-3-Community-Edition), add the user's new repo as origin; fetch+merge
  upstream/main to take in S3CE changes, push origin to publish. No second copy needed, metadata preserved. NOT done:
  no remote changes, no commits, no pushes (repo rules: only on the user's word; the fork's uncommitted work needs
  committing first, on its own branch per AGENTS.md).
SKATE 1 MARQUEE FIXES ROUND 2 — MULTI-MESH, BOARD SKIP, HAIR CUT-OUT, BUILD FAILURE (2026-12-22, branch `main`, uncommitted;
  user: "wtf even ingame the old and new board zclip together why is the old board even still loaded" / "u probably need to
  get the game to read more mesh descriptors cause i think its a missing mesh issue" / "big blacks arms are still twisted").
- DIAGNOSTIC TOOL: online/tools/skate1_probe.cpp (target skate3_skate1_probe, registered in online/CMakeLists.txt because
  assets is processed before online). Dumps a recipe's components, per-part mesh descriptor counts, per-mesh vertices/
  bounds/position-hash, material instances and classes (from the recipe XML), texture channel stats. Run with
  SKATE1_DATA=<Skate1.iso>. Ground truth established (all RECOVERED from the ISO this session):
  * Instance m drives mesh descriptor m with its FIRST material. Big_black's "Leg" file = his bare ARMS (mesh 0, x +-0.66,
    skin class) + his PANTS (mesh 1, y 0..1, cloth class); reading only mesh 0 lost his legs. Chris_Cole's = clothed body
    + bare arms. When instances < descriptors the extra descriptors re-use the SAME vertices for a subset pass (ip_eric
    Leg, dem_bones Torso: identical position hashes) — not drawn twice. Rule implemented: read meshes
    [0, min(descriptor count, instance count)); no instances -> mesh 0 only.
  * The board z-clip: marquee recipes carry the pro's own skateboard as a component ("Equipment" on most pros,
    "SkateBoard" on some; terry_kennedy's Equipment is a deck, z +-0.45 m, class normalSpecMapBoardMaterialClass). It was
    baked into the character model AND the game adds the stock board = two boards. One pro's Equipment is cloth (wrist
    items), so the skip is by material CLASS name containing "board" (parsed from the recipe XML <mat> entries), not by
    slot name. Their own boards are NOT built yet (stock board ridden) — open follow-up.
  * Hair: marquee hair materials carry only "transparency" + "detail" channels, NO diffuse. The old code erased
    "transparency" then looked for "diffuse", found nothing, and fell back to a flat opaque grey = solid white beards.
    The transparency map is the strand cards' map: colour where it carries one (gonzales, slappy), always the alpha
    cut-out (Big_black/terry_kennedy are RGB 0). PROVISIONAL: the colour source of an RGB-0 map is unidentified (the
    recipe XML's FE.hairColor is identical boilerplate on all 46 recipes; no vertex colours; no colour stream in the
    vertex declarations) — those hairs render dark until identified.
  * "bad function call" build failures: marquee_character was called without its banks std::function at three game-thread
    sites (map load, Call Skater, Party Play ghosts); the empty function threw std::bad_function_call, the build failed,
    and the STALE cache file loaded instead. Big_black.key was still "skate1_marquee_skater 3" (pre-rebind) because every
    v4 rebuild failed this way — his twisted arms were the stale cache, not a failed rebind.
  * THE CACHE LIVES AT <game CWD>/private/cas/skate1_marquee = ".TESTING BUILDS/Skate 3 Community Edition/gamedata/cache/
    files/private/cas/skate1_marquee" — earlier sessions cleared the REPO-ROOT private/cas/skate1_marquee, which is not
    the game's working directory, so the stale cache was never actually cleared.
- Fixes implemented (uncommitted):
  * skate1_skater.hpp: multi-mesh loop (per-mesh part with suffixed material name "Retail_<slot>_<m>", instance m's first
    material), board-component skip by XML class, hair treatment uses the transparency map as the diffuse (authored colour
    kept, no greying — no tint mechanism on marquee skaters) with the alpha cut-out mask x2.5 and masked-list entry.
  * skate1_marquee_skater.hpp: parses the recipe XML <mat> id->class map and passes it to build_skate1_skater; cache key
    v5 records "rebind 1/0" so a build without the rebind never satisfies one with it.
  * main.cpp: the three game-thread marquee_character call sites now pass marquee_worker_banks; new
    skate3_male_binds_from_disk() reads Skate 3's male inverse binds from local/cache/skaters/default.s3skater (else a
    checkout's converted skater) so the rebind works on any thread without CAS live; marquee_character's skate1 branch
    falls back to it.
- USER CONFIRMED 2026-12-22 16:50 (screenshot): Big Black in game with straight arms, both legs, ONE board (no z-clip),
  shaped beard — "LETS GOOOO YOURE THE GOOOAT". The multi-mesh read, board skip, rebind-from-disk and build-failure fixes
  are verified working. Still open (honest caveats): RGB-0 hair maps (Big_black, terry_kennedy) render dark — their
  colour source is unidentified (PROVISIONAL); the pros ride the stock board, their own boards are not built yet.
- DEPLOYED 2026-12-22 16:43: skate 3.exe 70,487,040 bytes, build stamp 'skate1-multimesh-boardskip-hair', build clean
  (0 errors/warnings, build/game Release). The REAL cache (gamedata/cache/files/private/cas/skate1_marquee) cleared;
  skate2_marquee kept (no Skate 2 build-logic change; the call-site banks fix also covers its latent same bug).
- NOT yet checked: user test pending at the time of this entry. Open follow-ups: the pros' own boards
  (build <stem>.board.s3skater from the skipped board component), RGB-0 hair colour source, per-material-class shader
  variants (skin meshes currently get the file's first variant, 'cloth'), Colin_Mckay's Hair component has models=2
  (only the first is built).
SKATE 1 IBM REBIND — TWISTED LIMBS FIX (2026-12-22, branch `main`, uncommitted; user: "big black is missing his legs and
  its like all the bones in his arms have been twisted 360 degrees making his arms look like christmas crackers" / "weird
  twisty arms" / "backwards bent broken fingers" / "white non-alpha beards/eyebrows" / board z-clip on picker swap).
- Root cause (twisted limbs): build_skate1_skater composed parts with their OWN inverse bind matrices. Research
  (CREATE_A_SKATER.md): "a Skate 1 part is bound with Skate 3's joints (skate3_binds: its own inverse binds turn the arm
  twist joints up to 180 degrees apart)". CasLiveSkater replaces Skate 1 CAS parts' IBs with Skate 3's by upper-case joint
  name (cas_live_skater.hpp:444); the marquee build path did not.
- Fix: added public CasLiveSkater::skate3_joint_binds(female) wrapper over private skate3_binds(); build_skate1_skater
  takes an optional `skate3_binds` map parameter and replaces each part's inverse_bind[j] with Skate 3's by upper-case
  joint name before compose_cas_skater; marquee_character (main.cpp) passes &cas_live_skater().skate3_joint_binds(false)
  when open_cas_live() && ready() (male: Skate 1 has no women). Cache key v4, cache cleared.
- Deployed: skate 3.exe (70,476,288 bytes, build stamp 'skate1-ib-rebind'). NOT YET TESTED by the user.
- STILL OPEN (not addressed in this build):
  * White non-alpha beards/eyebrows: research says Skate 1 skin maps are pale and need tinting ("Skate 1's maps are pale,
    its own skin program tints them"); the CAS path tints via profile text, the marquee path has no tint. May also be a
    shader-variant issue for the Rostral part.
  * Missing hands/legs on some characters: may be fixed by the IBM rebind (collapsed bones) or may need multi-mesh part
    reading (Big Black's Leg has 2 mesh descriptors; mesh_index=0 reads only the first).
  * Board z-clip when swapping picker previews: picker model-swap issue, not yet investigated; may be pre-existing.
SKATE 1 BIG BLACK CRASH FIX — MISSING DIFFUSE (2026-12-22, branch `main`, uncommitted; user: "big black still has this
  error: Missing native character texture").
- Root cause: cas_part_missing_channels (cas_part_material.cpp:491) only checks roles 1-3 (normal/specular/alpha), never
  role 0 (diffuse). build_cas_part_material exempts role 0 from its build-time channel check but still sets bit 0 in the
  bank's required-texture mask (word 10). Skate 1 marquee Hair parts carry no diffuse texture in their recipes — so no
  kind-5 map is produced, material.albedo stays 0, and attach_maps (skater_model.cpp:272) throws "Missing native character
  texture" when bit 0 is set but native_textures[0]==0. Big Black's Hair triggered this.
- Fix: explicit diffuse fallback in build_skate1_skater (skate1_skater.hpp) — if no "diffuse" channel exists in
  in.textures after the recipe load + Skate 1 material fixes + cas_part_missing_channels stand-ins, add a 1x1 grey flat
  diffuse. Cache key bumped to v3, cache cleared.
- Deployed: skate 3.exe (70,475,264 bytes, build stamp 'skate1-diffuse-fallback'). NOT YET TESTED by the user.
- Note: if other Skate 1 skaters also crash on hover, they have the same missing-diffuse hair; this fix covers all of them.
SKATE 1 MATERIAL + CRASH FIXES (2026-12-22, branch `main`, uncommitted; user: "All the skate 1 characters look oiled up,
  why is that" / Big Black crash "Missing native character texture" / "what is (IP)").
- "Oiled up" look: Skate 1's diffuse alpha is 255, which Skate 3's cloth shader reads as maximum gloss. Fixed in
  tools/deck_viewer/skate1_skater.hpp by porting cas_live_skater.hpp's foreign-parts material path: normal maps repacked
  via assets::skate1_normal_to_skate3 (RGB→.ag); cloth gloss via assets::skate1_gloss_to_diffuse_alpha (specular red→
  diffuse alpha, else alpha=34); hair gets the full cut-out treatment (diffuse alpha→alpha map mask x2.5, diffuse greyed,
  gloss masked by cut-out). Added foreign_cosmetics.hpp include.
- Big Black crash: his Leg part has 2 mesh descriptors; read_cas_part_geometry threw "expected one mesh descriptor,
  found 2" and the part was skipped, leaving the model incomplete → "Missing native character texture" at render. Fixed
  by passing mesh_index=0 to read_cas_part_geometry for all Skate 1 parts.
- "(IP)" suffix removed from display names (user didn't know what it meant). ip_eric→"Eric", ip_mike1→"Mike" (trailing
  digit stripped). Updated in pause_menu_host.hpp and skate1_marquee_skater.hpp.
- Cache key bumped to "skate1_marquee_skater 2" + private/cas/skate1_marquee/ deleted so stale builds are rebuilt.
- Deployed: skate 3.exe (70,474,752 bytes, build stamp 'skate1-material-fixes'). NOT YET TESTED by the user.
SKATE 1 SKATERS IN FREE PLAY + SKATE 2 NAME FIXES (2026-12-22, branch `main`, uncommitted; user: "Rename these Skate 2
  Skaters... Then work on Skate 1 Skaters" / "ok continue the plan").
- Skate 2 name fixes (pause_menu_host.hpp): "security_03" displays as "Security Guard"; all *_prop recipes and cuz_can
  filtered out; ai_skater_NN displays as "AI Skater NN". Also updated skate2_marquee_skater.hpp for consistency.
- Skate 1 investigation (tools skate3_skate1_dump + skate3_skate1_marquee): Skate 1's marquee.big (84.5MB, EB BIG v3
  container read by BigArchive) holds 46 .recipe files in binary v4 format — same field layout as Skate 2's v7, only the
  version number differs. 46 matching .xml files (schema 5.5). 583 model files at data/content/marquee/model/<skater>/
  <Component>/0x<id>.rx2 (same path pattern as Skate 2). Roster: 19 pros (Alex_chalmers, ali_boulala, Chris_Cole,
  danny_way, jason_dill, mark_gonzales, mike_carroll, pj_ladd, rob_dyrdek, terry_kennedy...), specials (Big_black,
  dem_bones, ip_eric, ip_fabio, ip_freeway, IP_joel, ip_mike1, ip_sammy, ip_seb, IP_shingo, ip_slappy), 12 Ambient_Skaters.
- New files: assets/include/skate3/assets/skate1_data.hpp + assets/src/skate1_data.cpp (Skate1Big wraps BigArchive with
  the Skate2Big interface; Skate1Characters opens createacharacter.big + marquee.big). tools/deck_viewer/skate1_skater.hpp
  (build_skate1_skater — simplified from build_skate2_skater, no morphs/colours needed for marquee). tools/deck_viewer/
  skate1_marquee_skater.hpp (recipe listing, build, cache to private/cas/skate1_marquee/, display names).
- recipe_components() (online/src/remote_look.cpp): version check extended to accept v4 as well as v7 — the field layout
  is identical, only the version u32 differs.
- UI (pause_menu_host.hpp): "Skate 1 Skaters:" category after "Skate 2 Skaters:". Rows use "s1:" prefix. Display names:
  Ambient_Skater_NN -> "AI Skater NN", ip_* -> "Name (IP)", else prettified. Non-skater recipes (hand, photographer_mike,
  tutorial_skater, a_hero_skater) filtered out.
- Routing (main.cpp): freeplay_row_model() maps "s1:" to private/cas/skate1_marquee/; freeplay_model_available() checks
  Skate 1 marquee.big; marquee_character() routes folder=="skate1_marquee" to skate1_marquee_skater_cached().
- read_cas_part_geometry() auto-detects Skate 1 meshes (0x00EB0000 tRMeshData vs Skate 3's 0x00EB0023) — no changes needed.
- Deployed: .TESTING BUILDS/Skate 3 Community Edition/skate 3.exe (70,473,728 bytes, Release from build/game, build stamp
  'skate1-skaters'). NOT YET TESTED IN-GAME by the user.
- Open / untested: whether Skate 1 v4 recipes parse correctly through the v7 code path (field layout assumed identical —
  verified only at the header level, not the full LOD/material structure). Whether Skate 1 material classes shade correctly
  through Skate 3's effects. Whether the built models animate correctly as the player character. Skate 1 skeleton
  compatibility with Skate 3's animation system is assumed from research/CREATE_A_SKATER.md:655 but not verified in-game.
SKATE 2 SKATERS IN FREE PLAY SELECTION (2026-12-22, branch `main`, uncommitted; user: "ok do phase 2" / "ok now skate 2 skater time").
- Phase 1 investigation (read-only tool `skate3_skate2_marquee_dump`): Skate 2's marquee.big holds 63 .recipe files in binary v7
  format — the SAME format `recipe_components()` (online/src/remote_look.cpp:322) already parses for online play. Both .recipe
  (binary) and .xml versions exist per skater. Roster: 20+ pros (tony_hawk, bam_margera, chris_cole, danny_way, eric_koston,
  pj_ladd, rob_dyrdek, terry_kennedy...), specials (big_black, cuz, dem_bones, sammy, seb, shingo, slappy, freeway, mike,
  security_03, tutorial_male), 9 AI skaters (ai_skater_01..09). Props (z_*) filtered out.
- New header `tools/deck_viewer/skate2_marquee_skater.hpp`: `skate2_marquee_recipes()` lists .recipe entries from Skate 2's
  marquee.big via the new `Skate2Big::entries_with_prefix()` / `Skate2Characters::big()` accessors (added to
  assets/include/skate3/assets/skate2_data.hpp + assets/src/skate2_data.cpp). `build_skate2_marquee_skater()` reads a .recipe,
  parses with `recipe_components()`, constructs a Skate2Look (category="marquee", no morphs/colours), calls the existing
  `build_skate2_skater()`. `skate2_marquee_skater_cached()` caches to private/cas/skate2_marquee/<recipe>.s3skater (same
  .key-sidecar pattern as marquee_skater_cached()).
- UI (viewer/examples/pause_menu_host.hpp ~line 4545): new "Skate 2 Skaters:" category after "Special Skaters:". Rows use
  recipe prefix "s2:" (e.g. "s2:tony_hawk"). Added skate2_data.hpp / skate2_world.hpp includes.
- Model routing (tools/deck_viewer/main.cpp): `freeplay_row_model()` returns private/cas/skate2_marquee/<name>.s3skater for
  "s2:"-prefixed recipes; `freeplay_model_available()` checks Skate 2 marquee.big for the .recipe; `marquee_character()`
  routes folder=="skate2_marquee" to `skate2_marquee_skater_cached()`.
- Build fixes (pre-existing breaks on main, NOT from this session's feature code):
  1. assets/src/object_dropper.cpp: MSVC C4702 false positive (unreachable code) on the diffuse-texture for loop at ~line 478,
     from the world-dmos merge fc148646. Fixed with file-scope `#pragma warning(disable : 4702)` guarded by `#if defined(_MSC_VER)
     && !defined(__clang__)`.
  2. viewer/CMakeLists.txt: added `/bigobj` to skate3_debug_viewer (debug_viewer.cpp exceeded section limit from the previous
     session's billboard PNG changes).
- Deployed: .TESTING BUILDS/Skate 3 Community Edition/skate 3.exe (70,445,056 bytes, Release from build/game, build stamp
  'skate2-skaters'). NOT YET TESTED IN-GAME by the user.
- Open / untested: whether the built Skate 2 skater models animate and play correctly as the player character (build_skate2_skater
  was designed for online puppets — "no cloth; board parts skipped"). Whether the skeleton retargeting works for player use.
  Skate 1 skaters not started (no builder exists).
STUMBLES AND BAILS AS SKATE 3: DARK CATCHES NO LONGER TWIST THE SKATER, BAILS OUT OF A STUMBLE NO LONGER LAUNCH (2026-12-22, branch
  `bail-physics2`, side session of Core: S3CE; user: "do a deep dive and repair on the bailing physics and the tripping when landing in a dark
  catch like it feels like wrong and sometimes in bails your far more likely to shoot off instead of just bailing normally"). research/BAILS.md
  section 9 has the TU3 code addresses, the recordings and the before / after tables.
- Dark catch: a stumble's direction was measured from the board's sideways axis in animation space, so it hung on the compass direction the
  skater rode in (clips 85-179 deg off, some turned into full bails). It is the skater's own forward now, as TU3: 3-5 deg in every direction,
  the same as the real game on the same pad line (8 landings). The 2026-12-12 exception for dark landings (`dark_runout`) is gone.
- Launches: a stumble steps up a ledge with its whole speed turned upward (TU3 too). When it became a bail there, the rag doll kept that
  speed. TU3 starts such a bail within 2 m/s of the walking velocity (82D3B748 -> 82BE75B0); the port never passed that velocity on. Rise
  1.9-2.5 m before, 0.2-0.4 now, 0.2 in TU3.
- Also live now: the run-out's off-board launch (Update5) and its publication 82DB6E18, which the jump-out choice reads.
- Checked: ctest -E world_query_candidate 266 / 266 plus online_play_pose run directly; wipeout_rust_tests has three recorded TU3 bails, the
  off-board test 48 headings. Until the first on-foot tick eleven scripts match the old build tick for tick (landings, grinds, dark
  slides, bails while riding, so their Hall of Meat scores). The user's mods change nothing.
- NOT checked: by hand; Hall of Meat rounds bailed out of a stumble (they start slower now); TU3's bails out of grinds, plants and
  movable objects. The Rust port has the same wrong axis.
- State: pushed to main.
ONLINE ASKS A PLAYER STILL CALLED "SKATER" FOR A NAME (2026-12-21, branch `online-name-prompt` rebased on da8ba46f, side session of
  Core: S3CE; user: "add a thing that says when u go to first play online that if there name is skater it prompts them to change it")
- Going online with no name of your own (empty, not valid, or Skater in any case) opens the game's text entry first: "Pick a name
  other than Skater (type or D-pad)". Keyboard types it, the D-pad spells it. A saves it (config.ini online_name, as Edit Skaters'
  Change Name) and signs in with it; an empty name or Skater keeps the prompt up. B = signed out, back at the menu with the
  sign-in's own cancelled popup; the next online pick asks again. research/ONLINE.md "Still called "Skater"".
- One gate, Session::sign_in (online_play.hpp): the Online Challenge Map row, a map opened signed out, and the straight-online launch
  options. The rule is net::own_nickname (online/src/protocol.cpp). Test aid: --menu-input padbtn= takes UP / DOWN / LEFT / RIGHT.
- Checked: build\game Release (worktree) clean; ctest -E world_query_candidate 267 / 267 (online_net has the name rule). Hidden games
  with scratch profiles against a dead local address: typed, pad, B and again, launch with online_challenge, a 16-letter name, a
  player called Rob (never asked), a run without popups (Skater, as before).
- NOT checked: by hand with a real keyboard / controller; another player seeing the name on a live server (the connect line has it).
- State: pushed to main.
ONLINE DEATH RACE ON SKATE 3'S OWN SCRIPT, HALL OF MEAT'S RETAIL BATTLES (2026-12-21, CE main; side session of Core: S3CE; user: "i want you
  to do a full sweep and implementation of both the hall of meet and deathrace game modes online pls ask any clarifying questiosn").
  research/ONLINE_HOM_DEATHRACE.md has the sweep, the user's answers (retail's script; both Hall of Meat lists, retail first; retail
  rules only; up to 8 players) and what was built.
- Death Race: retail's 11 online races (race_univ_01..04, race_indu_01..03, race_dwtn_01_ol / 02 / 03_ol, Danny Way's) run on TU3's
  race_shared under this port's own key, so Community Edition players only: grid, gates, places, rematch and the race times table.
  The Skate 2-graph race stays behind `--online-skate2 ...race`.
- Hall of Meat: with Skate 2 data the retail battles no longer leave the list; the spots shared with Skate 2 PC follow under their own
  heading. The round scores bone + bonus, as Party Play and the HUD (it sent the bone score alone).
- Scoring and HUD check (user: "can u pls overlook the scoring system and hud for hall of meat and deathrace pls"; section 7 of the note,
  from TU3's code): the race's places and gaps are live and follow Skate 3's rules (leader "--", others "+gap", a finisher's time; they
  stood at 0:00.00); race times in hundredths, DNF without one (online); all 8 players get a board row in every online mode (was 6);
  the online Hall of Meat bail screen has its bonus rows (speed, drop, air, duration, rotation). Hall of Meat's scoring was right.
- Death Race gates after the user's own test race ("some of the gates for the deathrace are floating"; section 8 of the note): a gate
  now fills its trigger box as Skate 3 (and the career race here) does, in the ribbon and colour the script gives it (finish red); a
  landed trick no longer stops the race script's handler (missing StartTick); a deleted group's gates go with it.
- Hall of Meat's screen effect and bones x-ray (user: "u need to add the hom screen effects and the blones xray effect"; section 9 of the
  note, from TU3's code and data): on a bail the picture goes blue with the score or the seconds, pinches at its edges and flashes red
  when a bone breaks; the hurt bones show through the skater (white sprained, red broken) with Skate 3's sound for each. On in every
  Hall of Meat game (online, Party Play, career, custom maps) and free skate's Hall of Meat mode; the broken-bone slow-motion camera
  now follows the same rule online and in the career.
- Checked: build/game Release clean on the merged tree (origin a758ca09); ctest -E world_query_candidate 267 / 267 (new:
  online_death_race_eight, online_hall_of_meat; online_challenges_lab now plays the races too). Two hidden games on a local 0.3.8 server
  (throwaway key): race_univ_01 to the race times table, both games on the same round ticks, places 1 / 2; hom_univ_01 three rounds, a
  scored bail every turn, the same results on both, rematch. Both run again after the HUD fixes, screenshots looked at; the race board of
  eight by skate3_hud_colour_check (run by hand).
- Checked, the screen effect and the bones (2026-12-22): two-game battles for the picture; the bones, the red flash and the switch-off on a
  replayed copy of the user's own 81,521 bail (--demo-play, SKATE3_TEST_HOM_MODE=1; the score came out the same), all 58 joints found with
  no bind difference; --validation: only the older 3D image layerCount message; about 0.3 ms a frame. hom_bail_bonus also loads the
  bones and finds every bone's sound record. The scripted throw (SKATE3_ONLINE_TEST_BAIL) hurts no bones, whatever its speed.
- Fixed after the first push (d3a858e5): the bone sounds were silent. Their records' sound is in the Hall of Meat bank (HOMTrigger), which
  the port's menu sounds did not read (pause_menu_host.hpp dispatch_sound); the bank is one of Skate 3's five sets at random now, not
  always HOM_Set_1. Checked on the same replay with its sound recorded (--audio-out wav:): one crack, at the first bone; all five sets'
  sounds 24..26 are audible through the same path. ctest 267 / 267.
- Played by the user (2026-12-22, online against a test client, an 83,322 bail with the bones, the flash and the crack): "brilliant".
- NOT checked, the same: career / Party Play / custom map bails on screen, a side by side with the console.
- Open: the Replay Editor on a Hall of Meat demo shows the bonus rows' points beside the wrong labels (the file is right: all rows appear in
  one frame there, one by one in play); the career's Hall of Meat challenges still have no bail score screen (main.cpp, hud_homscoring).
- NOT checked: by hand beyond one race the user rode against a test client; more than two games at once (eight racers only in the lab); a player leaving mid-race; the list with Skate 2 data
  (shared heading) on screen; the official server. Not drawn: the race finish camera.
- Open: the Rust port is at 0.3.9 upstream, this client speaks 0.3.8 (not looked into).
- State: pushed to main.
DEMOS CARRY WHO RECORDED THEM, SEALED; A PRIVATE READER (2026-12-21, branch `demo-owner-id` from CE main 3f69096e, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "make demo files include id that is sent off to servers normally get
  so we can catch people who are cheating in party play, make a local exe file drag it on gives the hwid and username ... private tool")
- Every run's history header gets `owner <hex>` (main.cpp before history.begin): the online name and the machine's hardware IDs
  (online::hardware::local(), the digests the sign-in sends and hwid-bans.json holds), sealed to the moderators' public key
  (online/demo_owner.hpp: X25519 + HKDF + ChaCha20-Poly1305, the online library's own code; fresh per run). Every clip of the run carries
  it; a re-saved demo keeps its recorder's line; the seal covers it; older builds skip it.
- Reader: online/tools/demo_id.cpp -> skate3_demo_id.exe, copied with its secret key (demo-id.key, made with --new-key; NEVER in the repo)
  and a README into CE main's build-dist\demo-id (private)\ (ignored). Drag demos on: name, IDs, ban match if hwid-bans.json is beside
  it, a paste-ready ban entry. research/DEMO_FILES.md "Owner line".
- Checked: online_net_tests, demo_file_tests; a hidden Party Play 1-Up (--online-name DemoIdTest) saved a PB demo whose owner line the
  tool read (DemoIdTest + 2 IDs); a ban file holding one ID read "BANNED already". ctest 265 / 265 (build\game Release).
- NOT checked: an online-session demo (same header path); the server's real hwid-bans.json (the tool reads the format moderation.rs
  writes). docs/DEMOS.md does not tell players demos carry this (the user's call).
STREET LAMPS FROM A VOLUME, THE SKATER'S LAMPS; SKATE 2 AND SKATE IT UNDER DYNAMIC LIGHTING (2026-12-21, branch `lights-perf` from CE main 9998c581,
  worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance bugs session; user: "the lights driiftys added drop your fps
  by near 100-200fps depending on the area theres gotta be a better way", "skate 2 ... rendering is like so much worse after the
  shader rewrite", "so measure before and after with skate 2 lights as thats where its heavyest", "Do the skater with a
  comparison photo")
- Skate 2: with Dynamic Lighting on its programs kept the baked light's colour (the chromaticity map), the shade's blue under
  any sky. They read a neutral colour while Dynamic Lighting lights the pixel (tools/generate_world_shader.py bridge, map.frag
  s3_world_s2chroma_*): the spawn's ground 65 / 77 / 98 -> 72 / 72 / 73 (66 / 66 / 65 before the rewrite). research/SKATE2_WORLD.md 3g.
- Skate It (found on the way): with Dynamic Lighting on every level drew grey; it keeps its colour table's colour now.
  research/SKATE_IT_WORLD.md 7.
- Street lamps: their light on the world comes from a volume drawn once a frame (lamp_volume.vert / .frag; map.frag
  host_lamp_volume) where each pixel looped over every lamp in reach. It is read per cell of the lamp grid, in the cells in view
  with 6 lamps or more, and only in frames where that saves more than filling it costs. 1440p, lamps on, GPU ms a frame, old
  loop -> as built: University spawn 3.15 -> 2.87 (317 -> 348 fps); Skate 2's densest places (user: "measure before and after with
  skate 2 lights as thats where its heavyest") 2.46 -> 2.21 (407 -> 453 fps) at (236, 361); DownTown's and Skate 2's spawns keep
  the loop (no change). (The place first reported as Skate 2's densest, (418, 319), has no ground: the skater fell in a loop
  there with nothing else in the picture, so "the whole lamp cost is the skater" was not of real play.) The
  frame block and the lamp functions moved into renderer/shaders/frame_block.glsl and host_lamp_reach.glsl (both shaders include
  them). research/PERFORMANCE.md 23 has the measurements, what was tried and dropped, and what is left.
- The skater's lamps (map.frag host_dynamic_lamps / host_lamp_far, lamp_volume.frag parts 4 .. 6, vk_renderer.cpp build_lamp_grid
  / fit_lamp_volume): his pixels walk only the lamps that can reach his bounds, read no highlight inputs where none does (both
  exact: same file as before), and while 8 or more lamps beyond his 4 strongest reach him they keep per-lamp light for those 4
  and take the rest from the volume (a slight tint on him at the University's densest lamps, 2.8 % of the frame's pixels over
  2 of 255, the most 37; next to nothing at DownTown's and Skate 2's). Old way -> new in one run, the skater on the ground:
  University's densest lamps 3.20 -> 2.90 ms (313 -> 344 fps), DownTown's 3.31 -> 2.91 (302 -> 344), Skate 2 (298, 897) 3.11 ->
  3.00, Skate 2 (236, 361) 2.17 -> 2.04 (461 -> 490), University spawn 2.92 -> 2.81, DownTown spawn unchanged.
- Switches: SKATE3_LAMP_VOLUME=0 / ab / all / world, SKATE3_FORCE_OFF_AB=<hex>, SKATE3_LAMP_PARTS_AB=<bits> (4 / 8 / 40 the
  skater's three changes the old way, + 100 in every window); SKATE3_LAMP_STATS=1 also lists where a map's lamps stand closest
  and how many reach the skater. A spawn for a measurement is a place only if the log's `WORLD arrival grounded at` changed
  its y and no ROUND_RESPAWN follows.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265 (CE main c16e5627 merged in). Tick-paced stills against
  the builds before: University by day on the user's settings, Skate 2 with the mods off and DownTown's spawn by night are the
  SAME FILE; the University spawn by night differs by at most 2 of 255 in a few pixels (the world's lookups regrouped). The
  world's volume against the old loop at night: University 0.2 .. 0.27 of 255 a channel on average (2.7 % of the pixels over 2),
  from 22 m up 0.2 .. 0.34, Skate 2 (236, 361) 0.03. The skater's lamps old way against new: research/PERFORMANCE.md 23. No
  validation message in any run. Pictures for the user: side-session notes `skater-lamps-before-after-*.jpg`.
- Not checked: by hand with a pad, so nothing in motion (the skater's far lamps ease in over 30 frames; his 4 per-lamp lamps
  change as he moves); the launcher's tests (untouched); AMD / Intel GPUs (the fill draws a 3D image's layers from one draw, six
  ranges of them as six targets: a device without shaderOutputLayer or with under 6 colour targets keeps the loop); the
  volume's look on a custom map and in a skate.Park; other dense places than the ones measured.
- State: merged into CE main 2026-12-21 (the user: "Merge it"), not pushed. Test folder (made before the merge): `.TESTING BUILDS\Skate 3 Community Edition - Lamps and
  Skate 2 Lighting`, build 912234 (the user's game data copied in, updates off; its hidden smoke run exited clean).
SKATE 2 MAP NO LONGER CRASHES ON INTEL / AMD GPUS (2026-12-21, branch `skate2-bank-width` from CE main 3b938d21, worktree
  `.CLAUDE WORKSPACES\skate3-ce-online-hardening`, CE main session; user: "ive got reports from 2 users now that loading into skate 2
  crashes there game", tester log on an Intel N95 / UHD Graphics: `vkCreateImage(texture) failed (VkResult -1)` in the map's textures)
- Cause: the world material bank (`__native_world_inputs`, 96 words a material) was 256 texels wide, so San Vanelona's 43,725 materials
  made it 16,397 rows tall: past the 16384 that Intel and AMD take (maxImageDimension2D; NVIDIA takes 32768). Now 1024 wide
  (viewer/src/retail_world.cpp both banks, renderer/shaders/map.vert's 7 texelFetch reads); the words are linear, so nothing else moves.
- vk_renderer.cpp: a texture bigger than the GPU takes now fails naming it and its size, instead of the driver's out-of-memory.
  The NATIVE_WORLD line prints the bank's size.
- Checked (hidden, scratch profile, build/game Release on NVIDIA): San Vanelona loads, `input_bank=14816 (1024x4084)` (4100 rows after
  the visual map's copies), SHUTDOWN clean, validation_messages=0. ctest 264 / 264 (worktree tree, configured before local / private).
- NOT checked: on an Intel or AMD GPU (none here).
- MERGED into CE main bee1e5d1 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
EDIT SKATER: A MARQUEE CUT UNDER A HAT (2026-12-21, branch `marquee-hat-hair` from CE main 25260063, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "is it possible to use the same deforming target the backpack uses to
  stick the mesh to the body to get like the skate 1/2 MQ hair to always go under the hat", "build it get screenshots of loads of
  different ones")
- A marquee cut has no hat cut, so under a hat that asks for hat hair the skater lost it (Correct's fallback). Now Correct keeps it
  (create_skater.cpp CorrectHair) and the live skater presses it in under the hat as worn (`assets::fit_hair_under_hat`, run in
  cas_live_skater.hpp after the backpack fit; by hair + hat + head): squeezed along directions from the skull's middle into the room
  under the hat less 4 mm, layers in order; over the band's 15 degrees the squeeze fades to none at the edge, under the band the cut is as
  it is (user, of a fringe left with skin bare under a beanie: "by the edge smooth it through ... as long as it's clipping on the
  underside"). Hats asking for no hair (Skate 3's folded and bobble beanies) still take every cut off, as retail does.
  research/CREATE_A_SKATER.md "A marquee cut under a hat".
- The cosmetic picture tool waits for a shader set to finish compiling before a picture (user: "its cause the shader aint compiled");
  new HOST diagnostics SKATE3_PREVIEW_HAT=<picture name>, SKATE3_PREVIEW_LIST=1, SKATE3_NO_HAT_HAIR_FIT=1, SKATE3_HAT_HAIR_EDGE=<bins>.
- Checked: foreign_cosmetics_tests (synthetic cap with an opening). Pictures: the 33 men's marquee cuts under 14 hats (Skate 3 fitted
  cap, backward, New Era, two beanies, bucket, helmet, fedora, five panel, castro; a Skate 2 cap; three marquee hats), front and back,
  and the 2 women's under the women's cap (session notes hat-hair\). ctest 265 / 265 (build\game Release).
- NOT checked: in a real game session / online (the same build path); Skate 1 / 2 cuts are unchanged (they have their own hat cuts).
  Known look: very dark short cuts (ai skater 08, Ray Barbee) show as a flat dark band at the nape under a cap.
- MERGED into CE main 3b938d21 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
CUSTOM PHYSICS: THE HOST LETS REALISTIC MOD PLAY ONLINE; PARTY PLAY STOCK (2026-12-21, branch `custom-physics` from CE main c16e5627,
  worktree `.CLAUDE WORKSPACES\skate3-ce-custom-physics`, side session of CE main; user: "add a host option where people can allow custom
  physics, still force physics modes in party play, so people that want to play with realistic mod on online can but host has to allow
  it", "add it to wispps server", "Stock in Party Play", "make it so this still works with the current server version and will just
  show up when the server updates and allows it")
- Server side (needs Wispp): Rust port branch `custom-physics` (34d5355 + 9e6d11c on upstream 0.3.9 3fdf82a, worktree
  `.CLAUDE WORKSPACES\skate2-custom-physics`, not pushed): challenge option CUSTOM_PHYSICS = 3, the game's, any phase, told to every
  joiner (off too); the moderation panel's new Client column (Skate 3 / Skate 2). cargo test -p skate2-net --lib 180 / 180.
- CE: Host Actions gets Allow / Disable Custom Physics (between Make Session Private and the lobby code) only once the server has said
  the option's state; on today's server there is no line and play is stock. realistic_sync: in a game the Realistic Mod's request when
  the host allows it, else stock; Party Play: always stock (the scene, from its first tick). research/ONLINE.md "Custom Physics",
  research/modding/REALISTIC_MOD.md, docs/MODDING.md "Recordings and online". Test aid env SKATE3_ONLINE_TEST_CUSTOM_PHYSICS=<s>.
- Checked (hidden runs, local servers, test names): two games on the custom-physics server: the host stock until it allowed (its
  --realistic tuning on at tick 623), a later joiner heard it on joining (on at tick 11); the menu line read Allow, A sent it, then it
  read Disable; on the 0.3.8 server Host Actions had no such line; a Party Play run with --realistic had no tuning at all.
  Build clean, ctest 265 / 265 (this fresh tree has no online_skate2_grafts; nothing here touches it). Shots: session notes
  custom-physics-*.png.
- NOT checked: play by hand; a change mid-round; the panel page in a browser (its unit test renders the column).
- MERGED into CE main 44f38860 (user: "ye merge and push to my fork then do the PR"; build clean, ctest 266 / 266), not pushed. The
  server branch is pushed to the user's fork (l-S4M-l/skate2-rust-port `custom-physics`); the user opens the PR to skate6743/skate2-rust-port
  themselves (a suggested body: session notes custom-physics-pr-body.md). The line shows for nobody until Wispp merges and deploys it.
PB LEADERBOARD: A 1-UP'S ROUNDS ARE SESSIONS OF THEIR OWN (2026-12-21, branch `pb-1up-rounds` from CE main 22ed79b0, worktree
  `.CLAUDE WORKSPACES\skate3-ce-pb-rounds`, bug shi session; user: "for 1ups, pbs should do by round")
- tools/deck_viewer/main.cpp pb_frame: a 1-Up's run goes into the session "<mode>|<challenge>|<map>|round N", titled "<title> Round N".
  N is the 1up script's `vars.CurrentStartIndex` (the round's start spot, from 1; online's Round Lock pins it); a Better Party Play
  round choice plays its spot as the only one, so N is the choice. The ghost and the pause menu's PBs follow the round's session.
  research/modding/PB_LEADERBOARD.md "What a session and a run are".
- Checked: lab `--one-up-online` (1up_univ_01, 1up_dwtn_04): CurrentStartIndex 1 1 1 2 2 2 3 3 3, locked 2 throughout. Hidden solo
  Party Play 1up_univ_01, All Rounds, kickflip pad: "Round 1" 165 / 165, "Round 2" 754 / 930 / 562, "Round 3" 887 / 946 / 797, each
  ranked in its round, the ghost's run start in the round's session; `--party-round 2`: both runs in "Round 2" at round 2's spot. The
  overlay's sessions list shows the three rounds (notes pb-1up-rounds.png). ctest 263 / 264 in a fresh build tree (mods_builtin's random-weather odds check, then it passed alone twice; pb_book_units passes).
- NOT checked: an online 1-Up (same code path, round from the same variable); 1-Up runs saved before this stay in their old all-rounds
  session (no migration).
- MERGED into CE main 57ad4e29 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
ONLINE HARDENING: TWO INPUT CHECKS (2026-12-20, branch `online-hardening`, worktree `..\.CLAUDE WORKSPACES\skate3-ce-online-hardening`, side session
of CE main; user: "look over all our netcode and wispps")
- A review of the online code and of the files players share. Two changes: a `.blend` map is exported with Blender's `--disable-autoexec`
  (viewer/src/custom_map_world.cpp `custom_map_export_command`), and a glb's counts, offsets and strides are whole numbers of at most 2^32 - 1
  (assets/src/custom_cosmetics.cpp `whole`). Nothing in `online/` changed.
- Checked: build\game Release, `cmake --build build\game --config Release --target skate3_full_character_tests skate3_map_pack_tests -- /m:8`
  (BelowNormal); both pass with their new cases (full_character test 6, the `.blend` command in map_pack_tests). maps\ExamplePlaza exported by
  hand with Blender 5.2 and the new flag: "S3MAP OK", 476 triangles, as without it.
- NOT checked: the game exe was not built or run from this worktree; skate3_custom_cosmetics_tests (needs game data) not run; Blender 4.2 not tried.
- The findings and their reasons are in the session notes (online-security-audit-2026-12-20.md), kept out of the repo until a fixed build ships.
- State: MERGED into CE main ac91c07b (user: "merge it"; build clean, ctest 266 / 266), not pushed. Not in playtest 125727.
DRIFTY'S GITHUB MAIN MERGED; HIS SHIPPED GRAPHICS PRESETS LOAD (2026-12-20, CE main session, on main; user: "Merge and rebuild")
- origin/main 87d60b45 (Drifty's 10 commits since our push 6d5fc71e: shipped sky presets + Red Night + Driiftys Look, Glow Painter
  paint for Skate It / Rob's Fantasy Plaza / Parkade / Community Center / San Van, Instant Marker Teleport, the replay editor's
  retail lens + Other Fisheye row, pooled map texture memory for Intel Arc, Scoring Box walls) merged as 9998c581. Conflicts:
  HANDOFF.md (both kept); docs/MODDING.md (his Better Party Play row with Bounding Box Walls, our PB Leaderboard row without Y).
- Fix after it (modding/src/builtin_mods.cpp load_preset): `go-reflection-source` writes a `reflections` key that his shipped
  presets (and any preset saved before it) lack, so "every written key present" refused them ("Invalid preset"; mods_builtin
  "Loading the shipped Big Sky ..." failed). A preset with `live_reflections` now passes; read_appearance already maps it.
  mods_builtin passes (twice alone).
- State: on main, not pushed.
REPLAY EDITOR: OPENS ON THE GAME CAMERA (2026-12-20, branch `replay-game-camera` from CE main 2bca374e, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "make game camera the default when you open replay editor
  instead of follow camera even when youve not selected the camera type like when its like this before you edit the time line")
- replay/editor/src/editor_screen.cpp open(): TU3's OnLoaded SetupOrbitCam (a Follow Camera over the take) is left out, so the
  instant replay and a fresh edit timeline show the take's default camera, the game's. The sticks in the instant replay still
  bring up the follow camera, and the camera menu is unchanged. An unedited Game Camera clip is replaced without asking (TU3's
  check_camera_overwrite), so replay_editor_camera_tests now starts its Advanced Free key from the Game Camera.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 265 with only replay_editor_camera_tests failing (written for
  the Follow start), which passes after its update; hidden demo run: the editor's REPLAY_FRAME reads cam 3 (game), was cam 0
  (follow).
- State: MERGED into CE main 2e74b376 (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
THE OBJECT HUD (SESSION MARKER PROPS) IS DRAWN (2026-12-20, branch `marker-props` from CE main d53f4f8d, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "adding props to your session marker doesnt work at all, even
  the ui doesnt popup for it")
- Off the board holding RB on a prop, the object HUD (hud2/actionoverlay2 state 4: Upright Object / Reset Objects / Add to or
  Remove from Session-Marker) was never drawn: mission_host->fill clears the entry model every frame before the menu draws,
  and the HUD set its view after the draw (main.cpp), so the overlay only ever saw `hidden`. The D-pad actions themselves worked.
  Now its params are kept (`dmo_hud_view`) and put back after the fill while it is up (a sign-up's own view wins).
- Unchanged, as TU3: the HUD shows only while a prop is grabbed / qualified (RB); Add does nothing for an Object Dropper spawn
  (null asset id, 82899F64), only its sound plays.
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (with `location-tabs-flat` on a throwaway merge); the
  old marker_bin.txt script (University bin, hidden): before, mid-grab picture with no overlay
  while the log said `DMO_HUD up`; after, the overlay drawn (Upright Object / Reset Objects / Remove from Session-Marker), the
  bin saved to the marker and back on Go To Marker (pictures: session notes marker-hud-before.png / -after.png).
- State: MERGED into CE main 47d5f630 (user: "Merge both"; build clean, ctest 266 / 266), not pushed.
CHALLENGE MAP: THE SKATE 1 AND SKATE IT TABS LIST THEIR TELEPORTS DIRECTLY (2026-12-20, branch `location-tabs-flat` from CE main
  8aaf7c7c, worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "for skate 1 and skate it you dont gotta
  list it like this where its a sub option you can just list the teleports on the challenge map list directly leave skate 2/3
  like it is tho")
- mission_host.hpp populate_map (==== location tabs ====): the Skate 1 tab lists San Van's places under its section headers
  (Spots ...) and the Skate It tab its levels, instead of one "San Van (34)" / "Skate It (14)" row to open. Skate 3, Skate 2 and
  Custom Maps tabs, and a map with one game only, as before.
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (with `marker-props` on a throwaway merge); hidden
  University runs with SKATE1_DATA / SKATE_IT_DATA on the user's ISOs (read only): the Skate 1
  tab opens on Spots / Art Gallery, Cathedral, City Hall ...; the Skate It tab on Barcelona, Community Center, Danny Way's Mega
  Park ... (pictures: session notes map-tab-skate1-flat.png / map-tab-skateit-flat.png); A, A on Barcelona travels to Skate It's
  Barcelona.
- State: MERGED into CE main 6792c1cc (user: "Merge both"; build clean, ctest 266 / 266), not pushed.
DISCORD STATUS: THE INVITE BUTTON GOES TO THE NEW SERVER LINK (2026-12-20, branch `discord-invite` from CE main e14fee6f,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "update the discord link in the RPC to link to this
  https://discord.gg/6TwX3RkGuw")
- The Discord status's button (the game's tools/deck_viewer/discord_presence.hpp playtest_invite_url and the launcher's
  launcher/backend/discord_presence.py PLAYTEST_URL) now opens https://discord.gg/6TwX3RkGuw (was discord.gg/CKrTgvYRrY); the
  game's test expectation too. The button's label is unchanged.
- Checked: skate3_discord_presence_tests passes; launcher tests/test_discord_presence.py 5 passed. The game exe itself was not
  rebuilt here (the main build after the merge picks it up).
- State: MERGED into CE main ab4d5d27 (user: "merge discord invite"; build clean, ctest 266 / 266, launcher discord tests 5 / 5), not pushed.
PARTY PLAY: THE CHALLENGE MAP IN THE PAUSE MENU SWAPS THE GAME (2026-12-20, branch `pp-challenge-map` from CE main 888e5638,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "make it so while in party play you can access
  challenge map too to swap the challenge without having to leave PP")
- The "#Party Play" pause menu's challenge column has a Challenge Map row under Restart Challenge (crossbar_menu.cpp rows()).
  In a party it opens Party Play's own map (PauseFrontEnd::open_party_map, as the Party Play row and Change Settings do;
  challenge_map.cpp): a pick opens the setup page with the party's players and settings kept, and Start Party Play travels to the
  new game and starts it there. B on the map goes back to the party's pause menu. Nothing else changed.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 265 (video_writer_tests crashed once beside the others, then
  passed alone twice); hidden University party of ots_univ_01_ol: pause, Challenge Map ("FE FE push party map"), Spot Battle,
  Arbor Ledge, its confirm, the setup page (Challenge: Spot Battle: Arbor Ledge), Start Party Play: "PARTY_PLAY travelling to
  ots_dwtn_06_ol (DownTown ...)" and the new party started there. Test aid note: while a party's ready screen is up, --menu-input
  presses go to it, not the menu (the run used --party-flag press_a=0).
- State: MERGED into CE main e14fee6f (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
OBJECT DROPPER OPENS WITHOUT THE BOARD, AND WITH ITS SOUND (2026-12-20, branch `dropper-open` from CE main 56d3a645, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "if you dont got your board in your hand or on it you cant open
  object dropper also theres a sound when you open object dropper thats missing")
- Off the board without it (a kickout, a runout, a board left behind), LB + B did nothing: flow 122's stop check and start ring
  read the board's body (main.cpp world_spawner::tick's Frame), which rolled on (no stop within 4 s) or, 30 m away, is hidden 1000 m
  up (no start spot). TU3 reads the local Actor (vt+0x10 / +0x14 / +0x18, Actor::GetVelocity 82592940). Now the Frame is
  local_skater (the board while on it or beside it, else the skater's body; LocalSkater gained `away`) and, when away, the facing
  is the skater's own animation root At axis.
- The edit entry's sound (PhonelistHUD::ReceiveInput 826682B0 mask 64: GlobalFEPlaySound 0xF338B735 before flow 121 / 122, as the
  Reset All Props row already played it) now plays on LB + B in the open world and in a park: the record is sp_object_dropper.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265; hidden University runs: the scripted kickout (ollie_kickout.txt, the skater ends standing NoBoard 5.7 m from the board)
  then LB + B (--dropper-open-at): flow 122 speed^2 0.00004, start spot, PushState(55), the dropper opens at the skater; with sound
  (--audio-out null) FE_SOUND_PLAY sp_object_dropper sample 303; standing on the board still opens at once.
- State: MERGED into CE main 352346d9 (user: "Merge it"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
CHALLENGE EDITOR: MOUSE + KEYBOARD GUI, WAITING SPOTS BY SEAT, TEST / RETURN TO EDIT, PACK AS .SCE (2026-12-20, branch `challenge-maker`
  from CE main 56d3a645, worktree `.CLAUDE WORKSPACES\skate3-ce-challenge-maker`; user: "right so were gonna make this a proper gui,
  firstly hide the player character completly and put the user in freecam with WASD controls ... in the menu that currently pops up for
  challenge maker, have that allow you to pack your challenges into a SCE for distribution to other clients"). Builds on Drifty's
  Challenge Maker (73582c66, c680a75b, 7f27b511, b4abdccc). Details: research/modding/CUSTOM_CHALLENGES.md "The Challenge Editor";
  docs/MODDING.md "Challenge Maker (in the game)".
- Game Settings > Mods > Custom Challenges > Challenge Maker > Open Editor (replaces Place in World): skater hidden, free camera (hold
  right mouse: look + WASD / Q E / Shift), left the type (switching keeps what is placed; Reset Options clears it) and the key set
  (Blender / Substance / Maya / Custom: click a row, click the box, press the key; saved in the mod's storage), right what the type needs
  (Start, Waiting Spot 1-4, Scoring Boundary but for a 1 Up) with name / turn time / Save / Exit under it, gizmo on the picked one (move
  arrows, rotate ring, scale handles for the boundary only), Test bottom left (saves, Party Play with the Party Play page's picks; in
  the game Return to Edit or Esc ends it and reopens the editor where it was). S.K.A.T.E. and Hall of Meat are on the type lists now.
- Format: optional `"waits"` (up to 4, by seat; `"wait"` still written as the first) -> Host::Custom::waits -> the waiting locators'
  spawn slots. Online key adds `/waits=` only when a pack has them (existing packs keep their keys).
- Page (user, same day: "remove all of these except open editor ... also remove save and play and save"): Challenge, Open Editor,
  Delete (kept: the only way to delete one), Pack as .sce. Pack as .sce (user: "allow me to select multiple custom challenges that ive
  made, use the same kinda UI thats use for custom random selections") opens Select Random's Custom Selection card on the saved ones
  (all chosen at first; A / click choose, X all / none, Tab search); Y (Pack) names it and writes `<name>.sce` with the chosen ones beside
  the packs' folder (stored ZIP: info.json, thumb.png, mod/challenges.json; pack and challenge ids from the name). Pad Y on that card
  was not read before (its Search / Save Current did nothing on a pad); it is now.
- Editor, later the same day (user: "for the time limit in the editor, have it so i can type the in there alongside the arrows ...
  double clicking makes it change from fullscreen disable that while in the editor ... inbetween the arrows in the gimble render a
  square ... and a ball in the centre that moves around all, make the gimble lines thicker maybe like 3px wide"): the Time Limit box
  between < > takes seconds or m:ss (Enter; Esc drops it); move squares (two axes) and a centre ball (the camera's plane) on the
  gizmo, its lines drawn three wide (~3 px); main.cpp turns double-click fullscreen off while any Lamp Editor panel is up.
- Engine hooks (HOST): LampEditorPanel free_layout / shapes / lines / camera / hide_player / lock_cursor; ModPad keys / mouse_dx / dy /
  wheel / typed; ModHost party_running / maker_leave_test / maker_pack (with ids) / maker_pick_pack (maker_show gone);
  PartyPlaySetupScreen::start_at; PauseMenuHost::test_party_play / open_pack_picker (request_party_play gone).
- Checked: build/game Release clean (/W4 /WX); ctest -E world_query_candidate 264 / 265 (mods_builtin's random-weather odds check
  failed once under -j 6, passed alone twice); challenge_packs (seats written / read back, Pack as .sce's ZIP). Hidden University runs
  (--challenges-dir scratch): the editor opens (debug camera, skater hidden), Reset Options, type switch, start + 2 waiting spots +
  boundary placed by clicks, saved (file: wait + waits + spot), screenshot looked at; Test: saved, Party Play with the page's picks (1
  player, Better Party Play), travelled, the box and 3 start / wait locations placed, its ready screen came up. After the page trim
  and the Pack card: build clean, ctest -R "challenge|mods" 22 / 22 (challenge_packs: packing only the chosen ids); after the time box /
  gizmo squares and ball / fullscreen switch: build clean, the same 22 / 22. Not seen in a game: the gizmo's new handles, line width
  and the typed time.
- NOT checked: Return to Edit / Esc back into the editor (the user's game started before that run); by hand: WASD / mouse look,
  orbit / pan / zoom drags, gizmo drags, key capture (hidden runs have no real keyboard or mouse); a packed .sce through the launcher's
  Import SCE (only the unit test's ZIP checks); four players on four seats; online with seats.
- Pack card in a game (hidden University run, dev exe, two scratch challenges): the trimmed page's Pack row opened the card (2
  challenges), A left one out, pad Y opened "Name the Pack", accepted -> the .sce held only the chosen one; screenshot of the card
  looked at ("Pack as .sce: 1 of 2 Chosen", the left-out one dim, A Choose / X Choose All / Y Pack / B Back). Its "Packed: <whole
  path>" note ran past the page's edge: now "Packed: <file> (in <folder>)" (follow-up commit on `challenge-maker`).
- Follow-up (user: "make it so the dot to move shi in the gimble is to the plane kinda how blender has the snap base thing to faces
  other wise its extremely hared to tell where they are cause the gimble has no depth cues"): the gizmo's centre ball snaps the item
  onto the collision under the mouse (ModHost::raycast, as placing; the boundary stands on it; over the sky it stays), was the plane
  facing the camera. Then (user: "also the scale gimble is missing the squares and centre circle too"): the scale gizmo has squares
  (two of the box's axes) and a circle round the centre (all three), sized by the mouse's screen distance from the centre. On
  `challenge-maker`, merged in 62f548f0.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Challenge Editor` (CE main checkout), build 851481 = `challenge-maker`
  f9631a16 (CE main 8aaf7c7c + the Packed note fix + the ball snap / scale squares and circle; refreshed in place: 642146, 487344,
  851481; the user's own state there - challenges made while testing, profile, PBs, config.ini, mod-data - checked byte-identical
  after each; My version's data NOT copied over it again). sce-release-851481.sig beside it. No hidden run of its exe.
- Hidden runs (dev exe, after f9631a16): the ball drag took the Start to the ground under the mouse (301.1, 75.0 -> 295.9, 74.0);
  the move gizmo's squares / ball drawn; with vk=S on a placed boundary the scale gizmo's circle and squares drawn (screenshots looked
  at). Not dragged in a run: the scale squares / circle (the measure is the mouse's screen distance from the centre).
- State: MERGED into CE main d53f4f8d (user: "Merge it"; build clean, ctest 266 / 266), not pushed. Not yet seen in a game: the typed time, the fullscreen switch, Return to Edit, a launcher import of a packed .sce. The Packed note fix and the gizmo follow-up (c2375821) MERGED into CE main 62f548f0 (user: "Merge it"; build clean, ctest 266 / 266), not pushed.
PB LEADERBOARD: ALWAYS EVERY SESSION; NO Y SWITCH, NO VIEW LABEL (2026-12-20, CE main session, on main; user: "remove the this session
  for PB, just have it be all sessions constantly and remove the text saying all sessions")
- viewer/examples/pb_overlay.hpp: open() with no key shows every session (it no longer picks the session being played); a key (the
  Party Play map's session rows) shows that session's runs with B back to every session. Action::switch_view, its Y hint / mouse
  button and the "ALL SESSIONS" / "THIS SESSION" header label are gone; Links::session too (pause_menu_host.hpp no longer sets it;
  set_pb_state still keeps pb_session_, now unused). The --pb test command "y" is gone (main.cpp). Crossbar PBs helper: "every score
  of each session". docs/MODDING.md PB Leaderboard row updated.
- Checked: main build clean, ctest -E world_query_candidate 266 / 266. Not looked at in a run.
- State: committed on CE main, not pushed. No playtest has it yet.
ONLINE: A CE SKATER'S POSE GOES OUT AS OFTEN AS THE SKATE 2 PORT'S (2026-12-20, branch `online-pose-rate` from CE main ea256717,
  worktree `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "write up from wispp make online look better",
  Wispp's SKATE3_ONLINE_POSE_RATE_FIX.md)
- Change 1 (the main one, as the Rust port's online_tick_frame): while this game's skater plays a round a run spans
  PLAYING_INTERVAL (2) ticks, not 3; while the others watch it (Online.SwitchCamera last named this game's player: a turn
  game's own turn) every tick carries the pose and camera, 60 a second instead of 20. online_challenge.hpp Host:
  local_plays() / local_followed(), camera_player_ starts at -1 (none until SwitchCamera); online_play.hpp Session:
  set_local_round, `sample` in send_local (pose, twist, camera, still frame), the port's rule that a watched run's later
  samples carry its first tick's audio floats; main.cpp sets it each frame. No protocol, wire or server change.
- Change 2: a drawn frame that ran two or more ticks sent only its last; the live tick loop now sends each tick that another
  tick follows in the frame (online_send_between: the tick's pose from build_character_pose(1, false), its bodies and camera,
  as tas_keep_tick reads them there). The camera matrix code is one lambda (online_set_camera) for both sends.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265. Online (local server, test names, hidden): SKATE3_ONLINE_FRAME_LOG on a hidden run at ~30 fps (two ticks a frame): 4871
  ticks sent 1..4871 with no gap (before: one a frame); free roam 1 tick in 3 a sample; a solo Spot Battle: from its start
  1 in 2 (runs of 2).
  Two hidden games on the local server in a 1-Up (A hosts, B joins, turn based), each: on its own turn EVERY tick a sample,
  on the other's turn 1 in 3, 1 in 2 for a moment as a turn starts (before its SwitchCamera); 8122 / 8119 ticks, no gap.
  Not checked: by eye from another game, a Skate 2 port client watching, a real frame rate under 60 by hand.
- State: MERGED into CE main 732a3545 (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
HAWAII FIVE-UP NO LONGER LOADS TO A BLACK SCREEN (2026-12-20, branch `hawaii-five-up` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "hawaii 5 up as a 1 up is broken asf online and on pp it just
  loads to a black screen?")
- Cause: Hawaii Five-Up (1up_dwmc_01, Danny Way's Hawaiian Dream) keeps its round spots `_1up_dwmc_01_startlocator_round_1..5` /
  `waitlocator_round_1..5` only in the DLC world's own Sim stream (DLC_DW_MegaCompund's cSim cells), not in a mission group. The
  locator index Party Play and online read (assets park_world_data.cpp load_mission_spatial_index) held mission groups only, so the
  round's teleport found nothing ("PARTY_PLAY teleport: no location ...") and setup_run waited for good under the fade.
- Fix: the index also reads each DLC pack's world streams' Sim locators, after every mission group (a group's copy of a name wins).
  +58 locators, the index load 0.94 -> 1.09 s (on the party's / online round's loading worker, as before).
- Checked: full build exit 0 and ctest -E world_query_candidate 265 / 265 (merged with `replay-sound` on a throwaway branch);
  skate3_challenge_lab --spatial: the 10 round locators were MISSING, now found; a hidden Party Play run of 1up_dwmc_01
  (2 players): both placed, the round's "Player 1 ready! Press A" over the world (was black with the HUD). Not checked: an online
  round of it (same index: online_challenge.hpp load()), the later rounds by hand.
- State: MERGED into CE main 9e140bd2 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
THE REPLAY EDITOR PLAYS THE GAME'S SOUND (2026-12-20, branch `replay-sound` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-edit-skaters`, bug shi session; user: "also replays dont play audio")
- It never had any: the editor drew the recorded poses only (research/REPLAY_EDITOR.md listed audio replay as not ported).
- Now (viewer/src/replay_sound.hpp): while the game records replay frames, the audio engine's voices (rwac/audio_engine.hpp,
  before the host sources: music and the world ambience are not recorded) and the other continuous streams
  (AudioCapture::stream: AEMS / contacts / grain when they run apart) go into a ring on the recording's clock (it only runs
  while frames are captured), each captured frame's history tick marked on it. Each stream's block goes in at the time of the
  state it was rendered from (its queue's lead learnt as it goes).
- In the editor on this game's own recording (its live run, or a played demo's run; not a demo / replay loaded from its file,
  which keeps no sound): while the playhead runs at 1x forward, a stream of its own (replay_sound_output.hpp) plays the ring
  from the playhead's place, re-placed when the playhead jumps. Paused, scrubbing, slow motion, reverse: silence. Meanwhile
  the held game's world voices are gated off (main.cpp set_world_open), so the held loops no longer play under the editor;
  music and ambience play on live.
- Memory: the ring is 5 min 10 s of stereo PCM16 (~60 MB), allocated when the game first records (`shortcut:` in the header).
- Test aid: a demo launch (--demo-play) now hands the rest of a --menu-input script after "|" to the demo's scene, as a map
  travel does.
- Checked: full build exit 0, ctest -E world_query_candidate 265 / 265 (new replay_sound_tests: placement within a block of the rendered time, holds, a new scene, silence outside);
  hidden demo run (University buffer demo, 22 s, music off) into a WAV: the editor scrubbed to the start and played shows the
  ride's sound again, onset correlation 0.73 / 0.83 for the two halves at the same lag (43.68 / 43.66 s: 1x, no drift); the
  editor paused is quiet. Not checked: by ear, the picture's sync measured in game, a live (not demo) ride, the Advanced
  Editor (it plays through the same playhead), online.
- State: MERGED into CE main ea256717 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
VERBOSE LOGGING'S SWITCH ON THE LAUNCHER'S GAME TAB (2026-12-20, branch `verbose-game-tab` from CE main 5a0c3fe4, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "move verbose out the dev tab as if you look at bug
  reports branch thats actually gone now")
- `verbose_log` is one of config.ini's own settings now (after `fullscreen`), not a `[dev]` key: the launcher sorts a key into Settings >
  Game or > Developer by its section. The game writes the key into a file without it at its start (as vsync and fullscreen); the
  launcher adds it to an older file too (game_settings_panel.py GAME_KEYS_ADDED), never a second line of it.
- Checked: the launcher's tests 297 passed; full build exit 0, ctest -E world_query_candidate 264 / 264; a hidden run on an older
  config: the key and its comment written above the first [section]. Not checked: the launcher window by hand, the launcher exe
  (not rebuilt). `launcher-settings-search` (in test-dec20, not in main) also edits game_settings_panel.py and its test: expect a
  small merge there.
- State: MERGED into CE main 6212307b (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet.
MODS > OTHER: LINES CLOSED UP; VERBOSE LOGGING IN THE LAUNCHER ALONE (2026-12-20, branch `other-page-tidy` from CE main 746c4d0c,
  worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "verbose logging have it as a toggle in the
  launcher only also make the spacing on the other thing closer please as its getting a bit filled")
- The Verbose Logging row is out of Mods > Other (tools/deck_viewer/main.cpp); the launcher's switch, config.ini `verbose_log` and
  `--verbose-log` stay, read at the game's start (the switch then moved to Settings > Game: the entry above).
- A settings grid taller than the screen closes its lines up to fit, text with them (pause_menu_host.hpp render_settings_grid,
  "closer lines"): Mods > Other's eleven lines a side ran about 100 units past a 720-high screen (title cut off, buttons at the
  edge); now 12 units spare above and below (lines 62 -> 51, text 0.82). A card that fits, and a page with its own line height, as before.
- Checked: full build exit 0, ctest -E world_query_candidate 264 / 264; a hidden run's picture of the page before / after (the
  session notes folder: other-page-before-after.jpg). Not checked: the mouse on the closer lines by hand, the Party Play setup page
  (it fits, so it should be unchanged).
- State: MERGED into CE main (fast-forward from 746c4d0c; user 2026-12-20: "Merge it"). Not pushed; no playtest has it yet, and
  the launcher exe was not rebuilt.
VERBOSE LOGGING AND THE SHADER COMPILE TRACE (2026-12-20, branch `verbose-log` from CE main bc94102a, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "im getting reports from people of there shader
  compile just getting stuck can you add verbose logging option in the settings and it adds like alot of debug shi we might need
  but also add in there shader compilation messages so i know what causes it")
- Always in the log: `SHADER_COMPILE` lines (the system, each set's start, what still runs every 30 s), flushed at once.
- Verbose Logging (config.ini `[dev] verbose_log`, `--verbose-log`, the launcher's Settings > Developer; its Mods > Other row was
  taken out again: the entry above): every
  library and pipeline as it begins and ends, RENDER_STATS / GPU_PASSES, a VERBOSE line every 10 s, the log flushed every second.
  research/SHADER_LEAN.md 34 (how to read a stuck log); docs/MODDING.md "Other".
- Checked: Full build exit 0, ctest -E world_query_candidate 264 / 264 (the config key's round trip is in other_settings_tests; the VERBOSE line then moved out of the controllers' block, main.cpp only, and the dev exe was rebuilt); the launcher's test_game_settings 5 passed. Cold hidden runs at University (640 x 360, mods off, a shader salt each): the plain log has 6 SHADER_COMPILE lines (the system, four starts, one still-running at 30 s) and no VERBOSE or RENDER_STATS line; with --verbose-log 189 SHADER_COMPILE lines, 5 VERBOSE, 15 RENDER_STATS; a third run switched the row on through the menu (OTHER verbose logging on, a VERBOSE line 10 s later, verbose_log = on written into its config.ini). All exit 0, validation 0.
- Not found: why testers' compiles stick (none reproduced here). Next: a tester's log with Verbose Logging on.
- State: MERGED into CE main (fast-forward from bc94102a; user 2026-12-20: "Merge it"). Not pushed; no playtest has it yet: the
  testers get it with the next playtest build.
SKATE.PARK STYLE "APPLY TO ALL" NO LONGER SOFTLOCKS (2026-12-20, branch `park-material-all` from CE main bc94102a, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "choosing an objects material and selecting "apply to all" softlocks the game"). MERGED into CE main 5d42a364 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- The quick menu's Style list: X applied the style, then returned true. For a RetailScreen that means "leave", but TU3's ReceiveInput 1
  only means "handled", so the host popped the screen without closed(). The editor stayed in mode 6 and ignored every key. Now X applies
  to every held or grouped piece and the list stays up, like the colour grid's X; B keeps the applied style (pause_submenus.cpp).
- Checked: a hidden StartPark run (catalogue, hold a quarter pipe, Properties, Style, preview Industrial, X, B, B, X). Before the fix,
  "FE pop overlay" came at X and every later key read mode 6. After it, the menu stays until B and the editor answers the last X (mode 2).
LAUNCHER SETTINGS SEARCH; COSMETIC BUILDER AND DEVELOPER MODE ALWAYS ON; BUILDER DEFAULTS TO THE GAME SHADER (2026-12-20, branch
  `launcher-settings-search` from CE main bc94102a, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "in settings in the launcher add
  a search make it index everything also make the cosmetic builder and remove devoloper mode toggle and just have it on always like dont
  even put in the config just force it always to true in the code", "ye always have the cosmetic builder there also have the default
  cosmetic builder be the game shader not the pbr one"). MERGED into CE main e1324c92 (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- Settings: a "Search settings" box over the tabs (main_window.py _search_settings, widgets.py filter_setting_rows). It matches a row's
  name, description, config key and choices, hides emptied cards, section titles and tabs, and switches to the first tab with a match.
  GameSettingsPanel applies it again after a config.ini reload.
- Developer mode is gone from the launcher (no toggle, no settings.json ui.developer_mode, no --developer-mode passed). Cosmetic Builder
  and Export Assets are always in the sidebar; the Developer tab keeps the [dev] settings. The game's PauseMenuHost::developer_mode() is
  true in code (Ctrl+C item codes in Edit Skater); --developer-mode is still accepted (a no-op).
- Cosmetic Builder: a new item's Shading is "Game's own shader" (BuilderItem.shading = "game"). Packs and projects made before keep theirs.
- Checked: launcher pytest 297 passed offscreen plus the window-size test on the real platform (it fails offscreen on CE main too: no
  fonts). New tests cover the search and the default; the developer-mode tests are now "always there". Picture: the "fps" search leaves
  Game with its four rows. NOT checked: the launcher exe rebuilt (build.bat), or the game run with the new flag.
"SAVED YOUR PB" SHOWS OFFLINE TOO (2026-12-20, branch `pb-notice-offline` from CE main bc94102a, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "saved pb text thing only works in online you need to render the chat box to show it just dont allow the user to type in it while
  you in party play"). MERGED into CE main 9d7e7e3b (user: "Merge all five"; build clean, ctest 266 / 266), not pushed.
- The PB auto-demo's line went to the chat box only in an online game, otherwise to the event log movie, which never showed. It now goes to
  the chat box everywhere (main.cpp finish_saves). The chat box is drawn offline too; typing still needs the online server's chat, so
  nobody can type in it in Party Play. The online code cleared the chat box every frame while online was on and no game was running; it
  now clears only when a game is left, so an offline line stays.
- Checked: a hidden University run with SKATE3_TEST_PB_DEMO=300 shows "Saved your PB: Test PB" at the top left (its demo was deleted
  after). NOT checked: an online session left and rejoined (the clear on leaving).
GRAPHICS OVERHAUL: THREE REFLECTION SOURCES, SIDE BAR; WEATHER: SIDE BAR, WEATHER FADE (2026-12-20, branch `go-reflection-source`
  from CE main bc94102a, worktree `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user: "pick between our
  new cubemaps the games old ass cubemaps and live reflections", "make it so the graphics overhaul shows up as a side bar and hides
  the overlays so you can see the game when changing it", "do the same with weather please, and allow the user to toggle fade
  between weathers in the weather settings")
- Reflections row (Enhancements, Water): Live / Baked Cube Maps / Game Cube Maps. Baked: no live cube, the baked probes over the
  game's cube maps where the map has a pack. Game: the game's cube maps alone, no probes, wet ground reflects the sky without the
  screen trace. research/modding/LIVE_REFLECTIONS.md "The three sources"; docs/MODDING.md.
- Side bar: `HostSettingsScreen::side_bar` (Graphics Overhaul's and Weather's pages): the retail list at the left edge at three
  quarters of its size, the pause blur and dim left out (pause_menu_host.hpp), the mouse's boxes moved with it (apt_move_drawn).
- Weather Fade (Weather page, On by default): Off settles a changed weather at once (WeatherSystem::update).
- Checked: Full build exit 0, ctest -E world_query_candidate 264 / 264 on the final sources (the Reflections row, Weather Fade and the side bar are in mods_check, the fade in weather_tests). Pictures of the three sources dry and in rain and of both side bars: the session notes folder (reflection-sources-glass.jpg, reflection-sources-rain.jpg, side-bar-before-after.jpg).
- Not checked: the cost of each source (not measured), the mouse on the side bar by hand, a controller run of the pages, the
  Weather page's side bar with the mod switched off (built, no picture: the user's game came up), AMD / Intel. CE main's own
  tree counts 265 tests, this worktree 264.
- State: MERGED into CE main c4481b02 (user: "yes merge all that"; build clean, ctest 266 / 266), not pushed. No playtest has it yet. Test folder
  `.TESTING BUILDS\Skate 3 Community Edition - Reflections and Side Bar`, build 507826 (2026-12-20, user: "just make a test
  folder"): the user's game data copied in, launcher repointed, updates off; launcher pytest 297 passed; smoke SHUTDOWN clean
  presented=900, validation 0 (its first start compiles the shaders once: the map shader changed).
SLOW WALK STEP ONTO THE BOARD: NO FAKIE FLIP / BAIL FOR REGULAR (2026-12-21, branch `rollin-mount` from origin/main 87d60b45,
  worktree .CLAUDE WORKSPACES\skate3-ce-rollin; user: "when in reg and sometimes pretty rarely in goofy when doing a slow walk to a roll
  in ... throws u in fakie or makes u glitch out and bonce a little"; their demo `broken roll ins.s3demo`).
- Cause: the 500 -> 100 ground mount (StepIntoMount) placed the root on the Biped's reckoning, not the ground reckoning TU3's
  PhysicsGround Update completes first; a regular skater's root came out 180 deg off, GroundAnimation spun the deck round: fakie or a
  bail. Fix: main.cpp `ground_entry_root` (shared with the air landing); `--host-mount-reckoning` = the old order.
  research/MOUNT_STANCE.md "The slow walk's step onto the board".
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263; the user's demo (goofy and regular headers) and
  scripts/offboard_step_mount.txt x3 timings in both stances (regular: bail -> rides forward; goofy unchanged); per-tick state hashes
  equal to origin/main on clip_ride / walk remount / air mount / drop pickup (Nate pops and landings untouched).
- Not checked: by hand; no TU3 recording has a step-on.
- State: pushed to main 86364510 after 14:00 (user: "dont push anything untill 2pm"), rebased on e2c9cfbb.

EDIT SKATER: SKATE 1 DECKS LISTED ONCE, CLEAN IN THE MENU, WORN IN GAME (2026-12-21, branch `skate1-board-dedupe` from origin/main 87d60b45,
  worktree .CLAUDE WORKSPACES\skate3-ce-s1boards, side session of local_64223dc8; user: "make sure there arent dirty and clean copies of the
  same board in the skate 1 board tab just show the dirty in game and clean in edit skater"). research/CREATE_A_SKATER.md "Skate 1's worn decks".
- Skate 1's big_cac.xml pairs 75 decks (FE.inGameMatVar on the clean `board_<x>c_material` names the worn `board_<x>_material`); CE listed both.
  pair_skate1_twins (foreign_cosmetics.cpp) puts them in Skate 3's words (worn one IsUsedInGame, each the other's AlternateMaterialName), so the
  retail list filter and Correct (GetInGamePart / GetDisplayOnlyPart) do the rest. display_twins (create_skater.cpp): a saved worn copy loads as
  its clean twin. Skate 2 and Skate 3 decks already carry those fields (no copies there; nothing changed).
- Checked: build/game Release clean (no warnings), ctest -E world_query_candidate 263 / 263 (foreign_cosmetics: the pair, the list count, a saved
  worn deck); hidden runs (scratch profile, cosmetics_sources skate1): Decks list 158 entries before, 83 after; picked Alienworkshop Bk02c,
  record.txt holds 807b (clean), the in-game profile 807a (worn); a tick-paced kickflip on University shows the worn graphic. Pictures: notes
  folder skate1-boards-dedupe.jpg.
- Not checked: a real old save holding a worn copy (unit test only); online with a second client; replays. The Edit Skater preview does not swap
  in hidden runs ("could not swap the skater in place", same on the old build).
- State: pushed to main after 14:00 (user: "dont push till 2" pm), rebased on 997c5a99.

GRAPHICS OVERHAUL: MENU TIDY, PRESETS FIRST (2026-12-21, branch `go-presets-top` from origin/main 87d60b45, worktree
  .claude/worktrees/go-presets-top; asked through the CE main session, user: "in the graphics overhaul could u put presets at the top
  pls dont push anything yet tho till 2", "clean up the menus a little re arrange things and make sure the tabs dont get too bloated").
- Graphics Overhaul's page: Presets, Sun & Shadows (Dynamic Lighting / Shadows, Sun Temperature), Light Rays (the 2026-12-14 rays page,
  renamed from "Lighting"), Street Lamps (lamps, Lamp Brightness / Temperature, Light Bloom), Sky, Fog (its six rows), Water (Live
  Reflections no longer repeated there: Enhancements has it), Depth of Field, Enhancements, Editing Tools. Rows themselves unchanged.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263 (mods_check walks every page in the new order).
  A hidden screenshot of the page was not possible: the Mods panel opens (host= menu input) but is not in the --screenshot capture;
  mods_check's visible-text dump of the page is the evidence. Not checked: by hand.
- State: committed on the branch; not pushed before 14:00 (user's word).
MP3/MAX PAYNE REMOVED — REVERTED TO UNLOCKABLES + DIFFICULTIES ONLY (2026-12-21, branch `main`, uncommitted; user: "fuck it remove all the max payne shit get it back to when it only had the extra unlockables and extra difficulties").
- REVERTED all MP3/Max Payne work: C++ retargeting changes (world-space delta, driven-ancestor, rest_orient/bind_orient,
  S3RST02 format) in full_character.cpp/hpp, skater_model.cpp/hpp, cas_part_geometry.cpp, custom_cosmetics.cpp — all
  git-checkout reverted to commit dec293bf (the original full-character system). Converter scripts, extracted files,
  deployed GLBs, TEST_MP3.cmd all deleted. research/private/ emptied of MP3 files.
- KEPT (uncommitted, on main): UNLOCK EVERYTHING (cas_unlock_policy.hpp g_unlock_everything + checks in cas_sources.cpp,
  create_skater.cpp, pause_submenus.cpp, progression_rewards.cpp, park_editor_host.hpp, pause_menu_host.hpp) and
  extra difficulties (motorized + test physics modes in main.cpp, pause_submenus.cpp "#Test" label).
- MP3 retargeting was never solved: 90-180° per-bone bind orientation differences between MP3's rig and the game's.
  Tried: local-space retargeting, world-space retargeting, orientation alignment in converter (tears mesh), position
  alignment + vertex re-binding (folds character in half). None fully worked. Full character system (dec293bf) remains
  for future use.
- State: uncommitted, on main. Exe rebuilt without MP3 changes.

GRAPHICS OVERHAUL: DRIIFTYS LOOK PRESET (2026-12-20, branch `hdri-presets`; asked through the CE main session, user: "can u add my current
  graphics overhaul settings as a preset"). research/modding/SKY_FILES.md "Shipped looks".
- His gamedata mod-data storage.txt (read only) as a shipped preset; his 16k Qwantani sky is the shipped Moonlit Night.exr (same HDRI).
  Depth of Field, Surface Detail and Ambient Occlusion are not part of presets.
- Checked: build/game Release clean, ctest -E world_query_candidate 264/264, hidden University shot. State: pushed to main.

GRAPHICS OVERHAUL: RED NIGHT PRESET (2026-12-20, branch `hdri-presets`; user: "make a red night preset where all the lights are red and the
  sky is dark as fuck", "more red"). research/modding/SKY_FILES.md "Shipped looks".
- Skies re-saved as DWAA (15.5 -> 7.8 MB, visually the same, the game's reader checked); Red Night stays ZIP.
- Seventh shipped look: red street lamps at full, a very dark red-tinted copy of the Qwantani night sky (Red Night.exr, 1.3 MB), heavy fog.
- Checked: ctest mods_builtin; hidden University shot. Not checked: other maps, by hand. State: pushed to main.

INSTANT MARKER TELEPORT (2026-12-20, branch `hdri-presets`, worktree .claude/worktrees/hdri-presets; user: "add instant marker teleport
  to other mods pls too", "Skip the marker hold", "and none of the static stuff when teleporting just make it instant"). research/SESSION_MARKER.md.
- Game Settings > Mods > Other: Instant Marker Teleport (off by default; config.ini instant_marker_teleport, --instant-marker-teleport).
  On: the first held tick of LB + D-pad up returns (SessionMarker::host_instant), progress 0 so no static; once per hold, safe / 0.5 m /
  challenge rules unchanged. Off = retail.
- Checked: build/game Release (but tools/neon_dump, broken on origin/main); ctest -E world_query_candidate 264/264 (session_marker_tests
  and playtest_config_tests cover it); hidden University runs, a 3-frame LB + up tap: teleports with the option, nothing without.
- Not checked: by hand, the static's absence on screen, demo playback (the option is not in a demo's header), online.
- State: pushed to main.

REPLAY EDITOR: RETAIL 10 MM, "OTHER FISHEYE" ROW (2026-12-20, branch `replay-10mm-retail` from origin/main e243d531, worktree
  .claude/worktrees/replay-10mm; asked through another session, user: "add back the original 10mm camera in replay not the current one
  but have the one in the game now be a toggle called other fisheye", "i mean in replay editor").
- The normal editor's lens under 24 mm is retail's again: a plain perspective, FOV 2 atan(15.96 / lens) (10 mm = 115.8 deg vertical),
  no lens pass (evidence: research/REPLAY_EDITOR.md, the lens paragraph). The CE fisheye is now the menu's "Other Fisheye: On / Off" row
  (after HUD, default Off, session only like Fisheye Border; Fisheye Border shows only while it is On). Render Video: --render-other-fisheye.
- Test hook: SKATE3_TEST_EDITOR_OTHER_FISHEYE=0|1 (beside SKATE3_TEST_EDITOR_LENS / _BORDER). The dev exe needs --physical-skater for
  a hidden demo's editor to get recorded frames.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263; hidden --demo-play University at 10 mm, Other Fisheye off
  (straight lines, full frame) and on (the round fisheye as before). Not checked: by hand with a pad (the row itself), Render Video.

GRAPHICS OVERHAUL: SIX SHIPPED SKY PRESETS (2026-12-20, branch `hdri-presets` from origin/main, worktree .claude/worktrees/hdri-presets;
  asked through another session, user: "make some graphics overhaul presets to ship using the hdris i got in my downloads").
  Details: research/modding/SKY_FILES.md "Shipped looks".
- Game Settings > Mods > Graphics Overhaul > Presets lists Sunny Day, Golden Hour, Overcast, Moonlit Night, Big Sky, Bright Morning
  beside the player's own (modding/data/graphics-overhaul: Poly Haven CC0 skies at 2k half EXR, 14 MB; docs/licenses/PolyHaven-HDRIs-CC0.txt).
- Checked: build/game Release (all but tools/neon_dump, already broken on origin/main: missing world_district.hpp); ctest -E world_query_candidate
  264/264 after the mods_builtin fix; hidden University shots of each look.
- Not checked: other maps, by hand, a packed playtest build. Left out: hdri-skies.com 751 / 763 / 809 (redistribution unconfirmed).
- State: pushed to main.

SCORING BOXES: BOUNDING BOX WALLS (2026-12-20, branch `scoring-box-walls` from origin/main 6d5fc71e, worktree
  .claude/worktrees/box-walls; asked through another session, user: "make a thing for the scoring boxes so there are like walls u can
  see ... same colour as the box ... a toggle called like bounding box walls ... change the oppacity"). research/PARTY_PLAY.md 31.
- Game Settings > Mods > Better Party Play: Bounding Box Walls (off by default) and Wall Opacity (10-90 %, 30 to start with), under
  Scoring Boxes. The box's faces in the outline's colour; off = as before.
- Checked: build/game Release clean; ctest -E world_query_candidate 263/263 (mods_builtin checks the new rows); hidden Party Play at
  The Kink with walls at 30 % and 70 % (pictures in the shared notes folder), SHUTDOWN clean, validation 0.
- Not checked: by hand, online rounds (same draw call), the view from inside a box.
- State: pushed to main.

PLAYTEST 665924 (2026-12-19, CE main 170687ff; user: "right as long as everything is in main, par the pi thing rebuild playtest please").
  Rebuilt in place from everything in CE main (all but pi-equals-1) plus GitHub main 73e7d8b5 (Driifty: every marquee item for
  female skaters, research notes), merged as 170687ff. A first rebuild (441757, 9072f869) came before that merge and was replaced.
- Checked: build/game Release clean, ctest -E world_query_candidate 265 / 265; launcher pytest 297 passed; .sig valid, both exe
  hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-665924.md (two messages), since V.0.3.4; 671478's and 441757's notes / .sig moved to the shared notes
  folder. On a playtest build, Check for Updates offers the newest GitHub release (as the launcher's Check does).
- State: PUSHED to GitHub main 6d5fc71e (user: "Push it"; GitHub had nothing new; key / md scans clean). Not published.
GO TO MARKER AFTER A HAND PLANT LAUNCH NO LONGER FLINGS YOU BACK (2026-12-19, branch `handplant-teleport` from CE main b6ce297c, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "he handplants then goes to his marker then it like spawns him back to the hand plant"). MERGED into CE main 51a029dc (user: "Merge both"; build clean, ctest 265 / 265), not pushed.
- A hand plant launched on the ground kept its launch bit and anchor through a bail (the HandPlant state never entered, so its exit reset
  never ran); the first ground tick after Go To Marker's teleport entered HandPlant toward the old coping. Teleporting's Enter now drops it.
- Checked: the user's "Hand Plant bug" demo (Skate It test folder 276649) replays bit for bit on its own commit f496a831; with the fix on
  that commit the respawn at the marker stays put and the run departs from the recording at tick 51867 (where it used to enter HandPlant).
  skate3_deck_viewer Release builds on this branch (CE main). Not checked: by hand, other plant types (FootPlant / Boneless) through a teleport.
SKATE IT MAPS: SKATE IT'S 14 LEVELS (WII) FROM THE PLAYER'S DECRYPTED DISC OR DOLPHIN EXTRACT (2026-12-19, branch `skate-it-maps` from
  CE main c59f59e4, worktree .CLAUDE WORKSPACES\skate3-ce-skate-it, side session of the CE main session; user: "were gonna add skate it
  support i manged to get a copy off my Wii so we can add the maps", "add just the maps from the game"). MERGED into CE main 2fad43ae, 2a5e13c1 (main.cpp LF again) and 7ec4e2be (user: "right make sure everything is in main"; build clean, ctest 265 / 265 with skate-reel), not pushed.
- CE main 22fef132 merged into the branch (2026-12-19, for the CE main session: "right make sure everything is in main"): conflicts in
  main.cpp, playtest_config.hpp (both: skate_it_data + main's safe_mode), mission_host.hpp / pause_menu_host.hpp (main's Game row
  now sorts pack games by pack, 5 Custom Challenges / 6 Smokey's Challenges, keyed on the pack group: Skate It is game 7 the same way,
  group "Skate It", after Skate 3), HANDOFF.md (every entry kept). Main's location tabs already give Skate It its own Locations tab
  (fe:skateit_ ids / group "Skate It" / DIST_Sk8it_). Main's PB rollaway tail (2 s more demo for cc_ games, which end at the timer)
  skips cc_skateit_ (they have the 2 s window). Checked: build/game Release clean, ctest -E world_query_candidate 263 / 263 (+ an
  online_places_tests case: Game 7 lists only Skate It's games, not under Custom Challenges or Skate 3); hidden runs: Party Play map
  Game row All -> Skate 2 -> Skate 3 -> Skate It -> Smokey's Challenges; online the same; the offline map's tabs Skate 3 / Skate 2 /
  Skate It (14) / Custom Maps. Open: main's last position does not keep a Skate It level (last_position_map).
- config.ini [maps] `skate_it_data` (env SKATE_IT_DATA): a decrypted Skate It Wii disc image or the folder Dolphin's "Extract Entire
  Disc" writes (the user picked "Decrypted ISO or folder"). CE holds no Wii key and decrypts nothing; an encrypted image is refused
  with a Dolphin hint (game, launcher). The 14 levels (Skate It's own names: Barcelona, Community Center, DIY Park, Library, London,
  Matrix Plaza, Danny Way's Mega Park, Paris, Plan B Warehouse, Rio, Elementary School, Shanghai, Spillway, X Games) join the world
  directory and the Challenge Map's Locations list as a category "Skate It" (one entry a level, one row at its own
  freeskate_spawn_locator, MapDistrict::group as the Skater XL maps); a row travels there. Formats, TEV findings and what is drawn:
  research/SKATE_IT_WORLD.md; the TEV notes with code addresses: CE side-session notes skate-it/tev.md.
- Code: assets/skate_it_world.{hpp,cpp} (new: data lookup, world table, stream reader, GX meshes / textures / materials, collision
  header move, DMO objects), game_volume.cpp (a decrypted Wii image mounts as a disc image), world_district.cpp
  load_skate_it_district (+ process_sim: the Wii collision header, 132-byte rail segments; rails kept once), viewer
  DistrictStream::skate_it / find_district_stream / load_native_district (+ the start put on the ground by TU3's arrival ray),
  world_directory.hpp, deck viewer playtest_config + env + Locations, renderer visual_map.cpp (the cull flag of a material without a
  retail block), launcher Skate It row and pickers, tools/installer_manifest.json, tests/rendering/skate_it_world_tests.cpp.
- Made for the user, outside the repo: `ISOs\skate_it_decrypted.iso`, renamed `ISOs\skate_it.iso` by the user (the encrypted dump
  is no longer in ISOs; the test folder's config follows the new name) (the user's own DolphinTool `extract -g` + a script putting the files back
  at their FST offsets; Dolphin reads all 4,029 files back byte-identical). Temporary: `.CLAUDE WORKSPACES\skate-it-extract` (the
  extract; can be deleted).
- Checked: build/game Release clean (`cmake --build build\game --config Release -- /m:8`, BelowNormal); `ctest -E
  world_query_candidate` 262 / 262 pass; skate3_skate_it_world_tests 36 checks (synthetic) and 78 with SKATE_IT_DATA = the decrypted
  ISO (all 14 levels read whole, 0..1 of 52..227 diffuse / lightmap references unresolved); launcher pytest 289 pass. Hidden runs
  (--hidden --mute-audio, scratch profile and config, the decrypted ISO): every level loads at its spawn (contact sheet in the CE
  side-session notes, skate-it/skate-it-14-levels-spawns.jpg) and a 360-tick scripted ride (3 pushes, turns, an ollie) rides with no
  bail and no fall on 13; Shanghai's ollie lands against the rock ledge 7 m ahead of its spawn (no ollie: clean). University ->
  Paris by its Locations row travels and arrives.
- Shading (2026-12-19, second commit; user: "make a test build then do the shading so i can play this"): Skate It's TEV colour,
  clamp(map7[lightmap] x diffuse x 2), with map7 the level's own lightmap colour table: RECOVERED from main.dol (512 x 4, the CPU fill
  0x802810C4 from colours B / C / D and a level read from the level's collection of db/skater.vlt) and read at run time
  (assets/skate_it_world read_skate_it_lightmap_lut / texels, SkateMaterial::host_lightmap_ramp, visual_map.cpp, map.frag's foreign-
  lightmap ramp path: a 512-wide ramp = Skate It, one lightmap tap, blue byte v -> texel 2v, x 2, / 1.41). The sunlit ground no
  longer washes out and each level carries its own tint (CE notes skate-it/shading-before-after.jpg). research/SKATE_IT_WORLD.md 5.
- Test folder: `.TESTING BUILDS\Skate 3 Community Edition - Skate It`, build 525244 = 55c8ad28 (+ CE main, Select Random's Skate It, online Skate It free skates; 276649 = 58b5e4f5 the 2 s and waiting spots; 721643 = b1c15ea7 the first-launch buttons; 609845 = e8db3b5a the Game rows; 458685 = d68e9744; 973699 = 82ddc165 score attacks; before: 104236 = 03c72c79 water + screens, 790407 = a604cf8f)
  (tools/make_test_folder.py, the user's
  game data copied from My version, its config.ini skate_it_data = ISOs\skate_it.iso, launcher updates off). Its exe,
  hidden on scratch copies of that config and profile: University start -> the Rio row -> Rio drawn through dist_sk8it_rio's table.
  After the shading: build/game Release clean, ctest -E world_query_candidate 262 / 262, skate3_skate_it_world_tests 43 (synthetic) /
  98 (the ISO: every level's table read), all 14 spawns re-shot (CE notes skate-it/skate-it-14-levels-shaded.jpg).
- Water and video screens (2026-12-19, third commit; user: "add the water and the video screens"): RECOVERED from main.dol (CE
  notes skate-it/tev.md "Water, jumbotron, flash"; research/SKATE_IT_WORLD.md 5 "Water and video screens"). Water (waterfx: Rio's
  sea; waterfx_lm: Shanghai, London): common.rg2's water.Texture / water_light1.Texture (GX RGBA8, now decoded) read by name, the
  level's water inputs (C0..C2, the screen-projection scale, scroll scales and speeds: class 0xE1C7D7C8FE27D9DF, the level's
  collection) in the colour table's second row; HOST family 44, map.frag skate_it_water runs the three TEV stages (screen-projected
  highlight, indirect-warped scrolling ripples). Jumbotrons (X Games, Plan B, Rio): the frame before, as the Wii's EFB copy (the map
  texture "__video_screen" that record_video_screen refills; HOST family 45 takes bloom's gain back). `flash` stays out: not a class
  main.dol knows, it is the X Games mission arrows.
- Checked (water / screens): build/game Release clean; ctest -E world_query_candidate 262 / 262; skate3_skate_it_world_tests 46 (synthetic, + RGBA8, the water row) / 124 (the
  ISO: every level's water inputs, common.rg2's two textures, London's own river colour); hidden shots one at a time (CE notes
  skate-it/water-and-screens.jpg): Rio's sea drawn blue with moving ripples, the Rio / X Games / Plan B screens show the live frame the
  right way up. NOT seen in a shot: London's and Shanghai's water (waterfx_lm: the same stages + the dif_lm lightmap path; every
  spawn tried was walled off or off the map).
- Challenges (user: "are there any challenges that are in skate it that we can port", then "just do the score attacks do them as
  session spots"): CE notes skate-it/challenges.md (169 playable). Ported: the 39 score attacks, read from the disc at run time
  (assets/skate_it_world read_skate_it_score_attacks) into an in-memory pack "Skate It" (challenge_packs.hpp skate_it_pack, added by
  load: Party Play lists, games, online): 19 Best Trick + 13 Best Line as Session Spots, 7 Hall of Meat as Hall of Meats, their own
  titles / starts / round times, scored anywhere, waiting at the start. research/SKATE_IT_WORLD.md 5; docs/MODDING.md. Checked:
  skate3_skate_it_world_tests 127 with the disc (39 read, each placed / timed / titled); hidden Party Play runs: Paris "Flying High"
  on ots_dwtn_02_ol with TimeLimit 20 + CumulativeScoring (Round 1 ready in Paris), Rio "A Real Treat" on hom_univ_03 (Round 1 ready).
  ctest -E world_query_candidate 262 / 262. The Party Play map's Game row has "Skate It" (user: "add the filter for skate it challenges so
  i dont have to scroll for eternity"; pause_menu_host.hpp fill_party_map: a pack row in a Skate It world; hidden run: All Games -> Skate 2
  -> Skate 3 -> Skate It lists only the Skate It rows); the Online Challenge Map's Game row too (mission_host.hpp kOnlineGames 5, main.cpp
  the pack's game; hidden run on the local server: 136 pack games, Skate 2 -> Skate 3 -> Skate It -> All Games). Not played through a turn; photo / film / race challenges not ported (need ~25 objective functions or new mechanics).
- Waiting spot + 2 s (user: "add the 2 second thing skate 3 has at the end of challenges", "the other players in a online
  session ... start the spawn move them out the way"): Skate It games keep Skate 3's 2 s after the timer (Party Play and online
  cut_at_timer off for cc_skateit_); the waiting players stand at the level's nearest sign-up / observer / crowd locator 4 m+ from
  the start. Checked hidden: Party Play (2 players) and online (local server): RUN_END 2.03 s, waiting skater 21 m off in Paris.
- Select Random + online free skate (user: "select random needs skate it", then the Skate It levels in the online Freeskate tab,
  "only have 1 spawn per map"): the Select Random popups (Party Play and online) have a Skate It game (cc_skateit_ / the Skate It
  pack group); the online map's Freeskate tab lists the 14 levels under "Skate It", one free skate each (online_play.hpp
  skate_it_free_skate: "skateit_free_<map stem>", a key of this port's own, players at the level's freeskate_spawn_locator and round
  it), in the Game row's Skate It too. Checked: online_places tests (+ the free skate's key / title / world and its row by filter);
  hidden runs: both popups list Skate It; on the local server a Paris free skate travels there, makes a game, arrives at its start.
- Last position keeps Skate It levels (user: "make last position keep skate it levels too"): main.cpp last_position_map takes
  assets::find_skate_it_world of the map's stem; the shipped safe_mode text names Skate It. Checked: hidden University start with a
  last-position.txt naming Sk8it_Paris.skate: "LAST_POSITION start map Sk8it_Paris.skate", started at the saved spot.
- Launcher fix (4cdac23a, a tester's launcher.log on build 609845: KeyError 'skate_it_iso' / 'skate_it_folder'): the first-launch
  window's CHOOSERS had no Skate It entries; added, and test_every_row_button_opens_a_chooser checks every row button has one
  (launcher pytest 290 pass). Testers need a build made after it.
- PROVISIONAL / open: the TEV clamp sits before CE's tone chain; the unlit classes (dif, skybox) use CE's stand-in at exposure 1; the
  specular / environment / detail terms and the shadow variant are not drawn; the water's scroll speed assumes 30 frames a second
  (the game's cadence not traced) and its indirect component order is INFERRED; the DMO objects (player-placed in Skate It) are left
  out; no location photos for the rows; not hand-played with a pad. Two hidden games at once lost the GPU device twice
  (vkQueueSubmit2 -4): one at a time they pass.

SKATE.REEL: MY REPLAYS LISTS DEMOS AND SAVED REPLAYS (WITH PICTURES); THE LAUNCHER'S REEL PAGE (2026-12-19, branch `skate-reel` from CE main c59f59e4,
  main 22fef132 merged in; worktree .CLAUDE WORKSPACES\skate3-ce-skate-reel; side session of the CE main session; user: "make skate
  reel work have it show demos and replays with demos having a little icon next to them and then also show all replays in the
  launcher under a seperate tab, that also lets you export demo, delete rename or render from the launcher"). MERGED into CE main b6ce297c (user: "right make sure everything is in main"; build clean, ctest 265 / 265), not pushed.
- In game: Create > skate.Reel > My Replays (the retail browser) lists the demos (demos\ and its folders, PBs too) and the saved
  replays (.s3replay, replay-edits\), newest first (replay/studio reel.hpp). Each thumbnail is a card
  (mod_icons reel_card_texture: name, map, length; a red dot in a white ring before a demo's name; the UI grain). The panel shows
  Uploaded = date, Location = map, Tags = Demo / Replay + length (retail leaves a local replay's panel "-": research/PAUSE_SUBMENUS.md).
  A opens it: a demo as the PB list does (main.cpp watch_demo, now shared: this map's in the editor at once, another map's after
  "Go there and watch it?"), a replay as Load Replay (StudioScreen::open_project_file, this map's only); the pause stack closes first.
  Y: ID_MEMCARD_PROMPT_DELETE_REPLAY [No, Yes], then to the Recycle Bin. Fixed on the way: CommonBrowserScreen::refresh() set the
  window index 8x too large past 8 items (My Parks' delete too).
- Launcher: a Reel page (sidebar, after Saved Skaters; gui/reel_page.py, backend/reel.py): the same list with the same dot, map,
  length, date; Export Demo (a replay's ride as .s3demo), Rename (the game's Rename Demo rule), Delete (asked, Recycle Bin), Render
  (skate 3.exe --hidden --audio-out null --demo-child --demo-play ... --render 1920x1080 --fps 60 into gamedata\videos; progress
  from its lines, Cancel Render writes "cancel"; a replay's ride unpacked, with its Advanced edit + trim or its take + trim).
  docs/DEMOS.md "skate.Reel and the launcher's Reel page".
- Checked: build/game Release clean (merged tree); ctest -E world_query_candidate 262 / 262 (replay_reel_tests new); launcher pytest
  294 passed, 1 failed: test_the_builder_fits_the_window_at_full_size, which fails on CE main too. Hidden runs (University, scratch
  folder, crossbar route Create > skate.Reel > My Replays): 3-4 items listed with the dots, the panel filled, A on a demo -> the
  Replay Editor alone on it (944 recorded frames), A on a replay -> its ride in the editor, Y -> the question, Yes -> deleted and the
  list re-read. The launcher's render command run for real (dev viewer in place of skate 3.exe, 640x360): a 32 s mp4 in
  gamedata\videos, progress lines read; cancel -> "nothing was kept". Screenshots in the shared notes folder (skate-reel-*.png).
- NOT checked: by hand with a pad / in the playtest exe; the launcher page by hand (its tests + an offscreen screenshot only; a
  render from the page itself); a demo of another map (the travel question) from My Replays; more than 8 items (the window step).
- Pictures (user: "Add thumbnails"): a frame drawn without the HUD (request_capture; that one frame shows no HUD) as a 320 x 180 JPEG
  (main.cpp reel_thumbnail, ~15 KB): F9's first frame (kept until the clip saves), F10 / a challenge's last run / an auto-saved PB at
  the moment they save (the writing worker waits for it, 3 s at most), Save Replay's editor frame (put into the manifest on a worker,
  the file written again). Kept in the file: demo header line "thumb <hex>" (older builds skip it; the seal covers it), project
  manifest "thumb". My Replays draws it behind the card's text (darkened under it, a 1 px shadow); the launcher's rows show it 96 x 54
  with the dot in the corner. Files from before keep the plain card / a dark tile. Checked (hidden): F9 and F10 demos saved with
  their pictures (no HUD), My Replays showing them, the F9 one opened in the editor; Ctrl+S in the Advanced Editor (SKATE3_STUDIO_INPUT)
  saved a replay whose manifest picture is the scene without the editor's panels; ctest 262 / 262, launcher pytest 294 (+ the same
  pre-existing failure). After merging main baea7baa (pb-notice: save_clip's top_left): build clean, hidden F9 / F10 / auto PB
  (SKATE3_TEST_PB_DEMO) all saved with pictures (~15 KB). Not checked: by hand (the one-frame HUD blink at F9 / F10 / Save Replay); a seal on a file with a picture
  (dev builds cannot seal: by construction it covers the line).
- Open: older files have no picture (a hidden copy per map could make them: not done). Renaming or deleting a demo in demos\PBs
  from the launcher leaves its PB without the demo. One capture at a time: a capture another feature asks for in the same frame
  leaves that save without a picture.
- Main 22fef132 merged in (replay-names: Name Replay renames the .s3replay after Save Replay). My Replays and the launcher list a
  replay by its file's name (not the manifest's saved name), so a named replay shows that name (replay_reel_tests / test_reel.py
  already list a file whose manifest name differs). Save Replay's picture is written into the file on a worker; Name Replay's rename
  now waits for it (main.cpp replay_picture), so the old name is not written back beside the renamed file. After this merge: build/game
  Release clean, ctest -E world_query_candidate 263 / 263, launcher pytest 294 passed + test_the_builder_fits_the_window_at_full_size
  (fails on main 22fef132 too). Not checked: a hidden or hand run of Save Replay > Name Replay with the picture.
PB DEMO WATCHED DURING PARTY PLAY SHOWS ITS OWN SCORE (2026-12-19, branch `pb-demo-score` from CE main 22fef132, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "when a demo is played back from the pb leaderboard the score doest show up on the party play it works in normal replay editor"). MERGED into CE main ad2abae0 (user: "Merge both"; build clean, ctest 265 / 265), not pushed.
- The Replay Editor kept a live Party Play round's HUD (Score 0 / 0, its leaderboard) over a demo file; now the demo's HUD notes play
  and the round's HUD waits until the editor is left. The Back replay of the live run keeps the live HUD as before.
- Checked: skate3_deck_viewer Release clean; hidden Party Play run (The Kink), Back, Load Demo of a test PB demo whose leaderboard note
  says 5,672: the editor shows "S4M 5,672" (shared notes pb-demo-score.png). Not checked: by hand from the PB list, an online round.
QUICK CHANGE: STYLE / POSTURE TAKE EFFECT IN PLACE (2026-12-19, branch `quick-change-style` from CE main e82bd1df, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "with the quick change shi it didnt update the style inplace, it works when going into edit skater but not in quick change"). MERGED into CE main 562e4c26 (user: "Merge it"; build clean, ctest 263 / 263), not pushed.
- The riding style (the animation's skater name, read by IsProSkater on the graph's transitions) and the posture (latched at Play Begin)
  showed only after a spawn, which Edit Skater's return gives. A Quick Change that changed Style or Posture now puts the skater back on
  its board in place once the menu closes. Style back to Normal also clears the old style now (GraphSkater::set_customisation).
- Checked: skate3_deck_viewer Release clean; anim_skater_animation_smoke (new style 0 check) passes; hidden run: pause > Edit Skaters >
  Quick Change > Style right (0 -> 1), out: "QUICK_CHANGE applied ... style 1", "WORLD location teleport to 308.615,74.15,-438.935 on board",
  "back on its board in place" (private\cas record.txt put back after). Not checked: by hand, the look of each style.
POP PARITY ON DRIIFTY'S RPCS3 CLIPS: FIXES MERGED, WORK INCOMPLETE (2026-12-19, side session of the CE main session; user: "merge
  the fixes in, mark as incomplete tho in the notes theres still stuff off"). Notes + videos: side-session-notes/<CE main>/
  pop-recordings-rpcs3.md (d3 / d4 side-by-sides). The three fix entries below are merged (ca4b8cb4); nothing left on `truck-drive-lag`.
- Method (needed to compare at all): sample Driifty's logs at 60.94 ticks a second (Smokey's comp menu v4 online speed on RPCS3 =
  16410 us, research/ONLINE_SPEED.md), not 62; try pad phases 0 and 8 ms; pin the skater (SKATE3_TEST_STYLE=0 standard style,
  SKATE3_TEST_POSTURE=2): test scripts that copy the user's live save picked up their style change mid-session and looked like
  nondeterminism. CE is deterministic (--state-hash bit-identical across runs, uncapped and capped).
- Where it stands (his inputs, Skate School): his No Comply + 360 Flip Dark Catch Nate pop clip plays through in CE main and in
  playtest 671478 (Nate pop 89 / 90 ticks); his N1 Nate pop happens only with the fixes (playtest 671478: an ordinary pop).
- STILL OFF (open):
  - N1: the landing tick into the nose manual (line 194) comes out of the step 0.3 deg flatter and 0.06 m/s faster than TU3's
    (RestoreVelocity equal), carried into a nose manual ~1 deg steeper and a revert that loses 0.17-0.23 m/s less; the manual target's
    noise term differs on a manual's entry tick (-0.019 rad, one tick). After the Nate pop CE does not do his second Nate pop.
  - The new clip's Nate pop lands ~14 ticks later than Driifty's (CE 414 vs ~400).
  - The TU3 recomp bails his No Comply where his console, CE and the playtest land it (54 vs 57 ticks): the recomp is not a reliable
    reference for knife-edge pops.
  - Scoring names: CE calls N1's dark-catch air "FS Shifty Tail Grab FS Half-Cab", his HUD "Dark Late Heelflip FS Half-Cab".
  - Not checked: a feel check by hand, online, old demos / TAS files after the physics changes.

GAME FILTER: CUSTOM CHALLENGES AND SMOKEY'S CHALLENGES (2026-12-19, branch `game-filter-packs` from CE main 7e07cb46, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "add the filter options on filtering by game for custom challenges and smokeys
  challenges (only add that if its installed)"). MERGED into CE main cebd692f (user: "Yes, merge it"; build clean, ctest 262 / 262), not pushed. research/ONLINE.md (The Game filter), research/modding/CUSTOM_CHALLENGES.md.
- The "Game: <name>" row of the Online Challenge Map (mission_host.hpp) and the Party Play map (pause_menu_host.hpp fill_party_map)
  now also offers Custom Challenges (5: every challenge pack's games but Smokey's) and Smokey's Challenges (6: a pack group that
  starts with "Smokey's Challenges"), each only while the map lists such games. A pack's game still shows under its world's game too.
- Checked: build clean, ctest 261 / 261 (online_places_retail: Custom Challenges offered without Smokey's, Smokey's only with its
  pack, each lists only its own, a Smokey's game still under Skate 2). Hidden online run (local 0.3.8 server, Custom Challenges mod
  on): A on Versus > Spot Battle > Game goes All Games, Skate 2, Skate 3, Custom Maps, Smokey's Challenges, All Games (no other
  pack installed: no Custom Challenges); Smokey's lists only "Smokey's Challenges: Skate 2 Custom Spots" (shared notes
  game-filter-smokeys.png).
- Not checked: the Party Play map's Game row in a run (no menu-input way there; the same logic); a real second pack in a run.
TAKE-OFF KEEPS TU3'S LAST GROUND HEADING (A TICK OLDER) (2026-12-19, branch `truck-drive-lag`, worktree .CLAUDE WORKSPACES\
  skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "keep going on the revert and dark
  catch gap"). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md; proof: research/NOCOMPLY_SPEED.md (last Fix paragraph).
- Driifty's revert into a dark catch: CE's board spun up 2.4 deg late on the first GroundAnimation 103 tick and 6 deg by the launch.
  The animation (local board frame, heading alignment) was identical; the world hook target was 5.66 deg off on every 103 tick
  because CE's frozen reckoning heading was the deck after the last ground tick's step, TU3's the one before it (TU3 runs the
  ground reckoning in the state's Update on the previous PhysOut, so CE's last ground update is TU3's first 103 update, which keeps
  the heading). `GraphSkater::undo_takeoff_heading_step` at the 103 selection (main.cpp root redo) and on the graph's first takeoff
  tick (NPC leaders); `--host-reckoning-order` = old. Diagnostic lines KNOWN_AIR_EXIT / GROUND_ENTER (one per landing).
- Checked (hidden, Skate School online speed): 103 targets within 0.33 deg (was 5.66), yaw through 228-232 within 0.06 deg (was up to
  6.5); N3 equal to TU3; N4's last air 46 / 0.86 (TU3 47 / 0.88; was 45 / 0.84); University lines unchanged (loop 2 with its no
  comply too). N1 phase 8 still bails the Nate pop (air 66 vs 68): next cause = the landing tick 194 into the nose manual (CE 0.3 deg
  flatter, 0.06 m/s faster out of the step; RestoreVelocity equal), carried through the nose manual (1 deg steeper) and revert (+0.17
  m/s), so the dark catch launches faster and its air drifts 1-4 deg in yaw. Also seen: the manual target differs on a manual's
  entry tick (noise term, -0.019 rad at 204), one tick only.
- NOT checked: ctest (graph_skater.cpp is only in the viewer), a playtest feel check, online. Old demos / TAS can play back differently.
  Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed; the Driifty test build 707023 does NOT have this.

TWO FLICKS IN ONE TICK: THE FIRST ONE'S GESTURESPEED STAYS, AS TU3 (2026-12-19, branch `truck-drive-lag`, worktree
  .CLAUDE WORKSPACES\skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "Yes, keep going"
  on the pop out of the nose manual). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md.
- Driifty's pop out of a nose manual launched 0.07 m/s higher in CE: its jump strength was 0.27 vs the real game's 0.1426415 (Processed
  +2624) = the manual JumpHeightOverride (GestureSpeed x 0.27) with GestureSpeed 1.00 vs 0.528. That tick two right-stick patterns
  completed: N_360InwardHeelflip (0.528, skater.pat) then Fingerflip (1.00, skater_fingerflip.pat).
- TU3 listings: the manager 826962D8 posts every hit, the listener 8259B878 queues them, the Fill (8259B0B8..8259B7D4) inserts Trick /
  name / GestureSpeed with 82455030 -> 82472CD0 = hash_map::insert, which leaves a present key alone. CE's IntentMap::insert overwrote.
  Fix: animation/input/src/gesture.cpp keeps the first GestureSpeed; unit check "two flicks in one tick" (anim_input_unit PASS 817).
- It is common (4-7 ticks a run in Driifty's lines: a flick plus a Fingerflip or late flip). Checked, Skate School, online speed: N1's
  first air now equals the real game (41 ticks, rise 0.51, lands 194; was 42 / a tick late) and every state matches up to the Nate pop
  at 296; N3 equals the real game in all three airs (was 48 / 0.69 and 0.47). University lines unchanged from the steering fix.
- Still open: N1 phase 8 Nate pop air 64 vs 68 and bails (the revert from 215: deck 1 deg, speed -0.16 m/s; dark-catch takeoff yaw up to
  +6 deg at 229-235); N4's last air 45 vs 47. Not changed: the Realistic Mod's flick-speed reader (graph_skater.cpp ~1730, last event).
- NOT checked: full ctest, a playtest feel check, online. Old demos / TAS files can play back differently. Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed.
- Test build for Driifty (user: "make a test build to send to driifty please"): main baea7baa merged into the branch (2592ac2a), test
  folder `.TESTING BUILDS\Skate 3 Community Edition - Driifty Pop Fixes`, build 707023 (sce-release-707023.sig), clean gamedata (not
  the user's save). Hidden smoke from the folder alone on Driifty's N1 line: nose-manual pop strength 0.142641 / vy 3.196 = TU3. Not zipped.

STEERING ONE TICK EARLY: TRUCKS NOW DRIVEN BY THE PREVIOUS TICK'S TARGETS (2026-12-19, branch `truck-drive-lag` from CE main 6c1b4d0e,
  worktree .CLAUDE WORKSPACES\skate3-ce-truck-lag; side session of the CE main session on Driifty's RPCS3 pop recordings, user: "Yes, dig in"
  to why CE's Nate pop launches lower). Notes: side-session-notes/<CE main>/pop-recordings-rpcs3.md.
- Found with the real game (recomp trace mod, blocks) and CE on the same pad scripts: CE's truck targets are equal to TU3's value for
  value and on the same tick, but CE's board yawed one tick earlier (onset and release; ~1.2 deg heading lead per turn, ~5 % on long
  holds). TU3's truck drive frames are rebuilt after the engine step, so its step uses the previous tick's targets.
- Fix: main.cpp hands the lab the previous tick's graph truck targets (`truck_targets_applied`), same in physical_leader.hpp;
  `--host-truck-same-tick` = old. README (truck steering paragraph).
- Checked (hidden, University default-save spot, posture 2): a held left stick now matches TU3's yaw rate tick for tick (0.06 0.21 0.41
  0.62 0.79 0.92 vs 0.05 0.22 0.41 0.62 0.79 0.92; release decays on the same ticks); powerslide + carve, ollie into a nose manual,
  pop out of a nose manual: 0 state differences; the friend's N1 line (60 Hz) 1 tick off on one landing (was 0), loop 2 unchanged (1).
  Driifty's N1 at Skate School, online speed: phase 0 now gives TU3's ordinary pop (was a board-first pop + bail); phase 8 still bails the
  Nate pop's landing: next cause = the board launch of the pop out of the nose manual (0.07 m/s more vy in CE, lands a tick late:
  research/NATE_POP_TIMING.md 18.2).
- NOT checked: ctest (no test runs the viewer; physical_leader.hpp is only in main.cpp), a playtest feel check, online sync.
  Merged into CE main 2026-12-19 (user: "put the corrections youve made into main"); not pushed.

ONLINE PHYSICS: THE 0.1 ANIMATION BLEND CUT-OFF (2026-12-19, branch `online-blend-cutoff` from CE main 13eb3300, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "wispp has got some changes for online physics we should add"). MERGED into CE main
  2d70bc11 (user: "Yes, merge it"; build clean, ctest 262 / 262), not pushed.
  research/ONLINE_PHYSICS.md (row 5).
- Wispp's Skate 2 Rust row "Online animation blend cut-off": TU3 drops a blend child under 0.1 weight for every skater in a network
  game (0.01 for the local player offline), from the pose mix and from the tags. CE already had both uses (PhaseBlend) and the switch
  (SkaterAnim bit 27, AnimationState::cull_threshold) but always set it to local. Now GraphSkater::set_online_blend (main.cpp, each
  tick, from DeckLab::online(): Online Physics on and in an online game or Party Play) sets the bit before each advance. The
  ONLINE_PHYSICS log line names it.
- Demos (user: "make it mark new demos from this point on so old demos can still be verified and rendered"): a recording notes
  `online_blend 1`; a playback (verify or render) takes the cut-off from that note only, so older online demos keep 0.01.
- Checked: build clean, ctest 261 / 261. An online free skate on the local 0.3.8 server (research/demo/clip_long.txt, demo recorded):
  `ONLINE_PHYSICS on at tick 10 ... the 0.1 animation blend cut-off`; the branch's demo verified bit for bit on the branch (2521 ticks)
  and differed from tick 12 on the CE main build (13eb3300), so the cut-off changes the online run. Offline is unchanged by construction
  (bit 27 set as before).
- Old demos: an online demo recorded on CE main 13eb3300 (only `online_physics 1`) verifies bit for bit on this build (2521 ticks);
  a new one carries `online_blend 1` and verifies too. The old one renders (--render 640x360, 15 s) with the 0.01 cut-off.
- Not checked: by hand online; a fastplant / ground dismount on screen; Party Play.
ONLINE SPECTATE: LB + X SPAWNS YOU ON THE PLAYER YOU WATCH; PLAYER LIST > SPAWN ON PLAYER (2026-12-19, branch `spectate-spawn` from CE main
  632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "lb X to spawn on player when on spectate (add the button in the rb
  menu too, when teleporting take the player out of the spectate too)"). MERGED into CE main 1b91b50e (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/ONLINE.md (LB + X).
- LB + X while spectating in an online free skate: your skater goes to that player (on board, his camera's heading, the location
  teleport's ground ray) and the spectating ends. Player List (Multiplayer column) > a player > "Spawn on Player" (under Spectate) does
  the same. Refused during your own round.
- Checked: skate3_deck_viewer Release clean; two hidden clients on a local 0.3.8 server: the client, spectating the host and moved 20 m
  away, lands on the host's spot (169.72, 64.03, -199.12) after LB + X. Not checked: a real pad, the Player List row in the movie.
NAME REPLAY AFTER SAVE REPLAY (2026-12-19, branch `replay-names` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "being able to name replays like you can demos"). MERGED into CE main dd7fe267 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/REPLAY_EDITOR.md (Name Replay).
- The replay editor's Save Replay now opens "Name Replay" on the saved file's date name: A / Enter renames it, B / Esc keeps it, then
  the "Saved <name>" line. Checks as a demo name (no \ / : * ? " < > |; an existing replay's name refused).
- Checked: skate3_deck_viewer Release clean (built with pb-rollaway and fullscreen-launch merged in a local test branch); hidden run
  (Skate.Create editor: X menu, Down, A): "REPLAY renamed replay-2026-12-19_15-45-26.s3replay to My Kickflip.s3replay", pictures of the
  entry and of "Saved My Kickflip"; a second save left with B kept its date name. Not checked: by hand, the Advanced Editor's Ctrl+S.
PB DEMOS OF SKATE 2 WORLDS AND CHALLENGE PACKS RUN 2 S PAST THE RUN (2026-12-19, branch `pb-rollaway` from CE main 632dd4ed, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make skate 2/ smokey demos extend demo into the 2s so you can see the rollaway when auto demos are recorded").
  MERGED into CE main 10e727dd (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/modding/PB_LEADERBOARD.md (Rollaway tail).
- Auto Save PB Demos: a run in San Vanelona (or a Skate 2 DLC world) or a challenge pack's game (Smokey's: cc_) saves its demo 2 s after
  the run ends, so the rollaway is in it. A scene that ends first saves what it has.
- Checked: skate3_deck_viewer Release clean; hidden runs with SKATE3_TEST_PB_DEMO: San Vanelona 4 s clip (1758 to 1998), University 2 s.
  Not checked: a real PB run of a Smokey challenge or a Skate 2 challenge.
CONFIG.INI FULLSCREEN: START IN WINDOWED BORDERLESS FULLSCREEN (2026-12-19, branch `fullscreen-launch` from CE main 632dd4ed, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "add fullscreen launch option in the launcher where the game always launchest windowed borderless").
  MERGED into CE main 1fd79f11 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed.
- `fullscreen = off` in config.ini (after resolution; the launcher's game settings page lists it as Fullscreen). On: the first window
  (the loading screen's, carried into the game) starts borderless over its monitor, as Alt+Enter makes it; Alt+Enter still switches.
  A config.ini without the key gets it written once at start. Hidden runs never.
- Checked: skate3_deck_viewer Release clean; a hidden run's older config.ini gained `fullscreen = off` with its comment. Not checked: a
  visible window with it on (hidden runs only here).
LAST POSITION IN ANY MAP; SAFE MODE (2026-12-19, branch `resume-maps` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it save
  position for like custom maps and skate 1/2 maps so closing the game puts you back in the map, add a safe mode in the launcher settings
  thats off by default ..."). MERGED into CE main bbcffe85 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/SPAWN_FIXES.md (Last position in any map).
- The game starts back where you last skated in custom maps and Skate 1 / Skate 2's San Vanelona too. config.ini [maps] safe_mode = off
  (launcher: Safe mode): on = only Skate 3 maps are reloaded. A last map that is not installed any more starts at University's start.
- Checked: ALL_BUILD Release clean with location-tabs, update-check and marker-through-cas merged (local test branch), ctest 262 / 262; hidden starts of University with a last-position.txt naming San Vanelona: "LAST_POSITION start map SanVanelona.skate", the skater at 786.14, -59.34, 882.69; with safe_mode = on: "not reloaded (safe mode: Skate 3 maps only)", the University start; naming C:\gone\Old Park.blend: "is not installed any more", the University start. Not checked: a real custom map or Skate 1 start, the launcher's page.
CHALLENGE MAP: LOCATIONS IN ONE TAB PER GAME (2026-12-19, branch `location-tabs` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "split
  map locations by game into different tabs (tell the skate it session about this too), only on normal challenge map not online").
  MERGED into CE main 0e137627 (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/CHALLENGE_MAP_PANEL.md (Locations split by game). The skate-it-maps session was told (its group
  "Skate It" gets the Skate It tab).
- Offline map only: tabs Skate 3 / Skate 2 / Skate 1 / Skate It / Custom Maps for the games that have locations; one game: the retail tab.
- Checked: ALL_BUILD Release clean with the other batch branches merged (local test branch), ctest 262 / 262 (the mission_map_catalog test with its new tabs check is not built in this worktree: no private/missions/University.s3mission); a hidden free skate run (Skate 1 / Skate 2 data and Skater XL maps configured), pause > Challenge Map: tabs Skate 3 (districts and DLC parks) | Skate 2 (New San Van 37) | Skate 1 (San Van 34) | Custom Maps (Skater XL Maps 97), shared notes location-tabs.png. Not checked: a teleport from the new tabs (the rows are the same), the career map's Active / Completed tabs with them.
OPTIONS > CHECK FOR UPDATES IN PLACE OF SIGN IN TO EA NATION (2026-12-19, branch `update-check` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "check updates in the game replace sign in/out of ea nation display the version number as the subtext, if there is a update ask
  the user if they want to update with skate 3s yes/no modal then if they say yes restart and load back into the game"). MERGED into CE main 6a73aceb (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. tools/deck_viewer/update_check.hpp (header comment).
- The Options row reads Check for Updates; subtext "Version <tag> (build N)" (or "Version: build N"). Picking it asks GitHub (the
  launcher's release list) and answers in Skate 3's popup; Yes runs launcher.exe --update-and-play <pid> and closes the game: the launcher
  waits, installs (no second question), starts the game again, which resumes at the last position. Online sign-in stays automatic.
- NEEDS a launcher build with this branch's launcher/ changes for Yes to work (the game's side alone only checks).
- Checked: skate3_deck_viewer Release clean (with marker-through-cas, local test branch); ALL_BUILD + ctest 262 / 262 with the batch's other branches, update_check unit test passes; launcher pytest test_updater + test_update_dialog 13 passed, main.update_and_play parses; a hidden run (SKATE3_TEST_UPDATE_CHECK=1, --build-id 123456) asked GitHub: "V.0.3.4 (build 372339) is out (this build is not a release). Update now? ..." in Skate 3's No / Yes popup (shared notes update-check-popup.png). Not checked: Yes end to end (a launcher build with this branch, a real update and the restart into the game), the row and its subtext in the Options tab by hand.
SESSION MARKER KEPT THROUGH EDIT SKATER (2026-12-19, branch `marker-through-cas` from CE main 632dd4ed, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "going in
  and out of edit skater gets rid of your marker btyw"). MERGED into CE main e82bd1df (user: "Merge all eight"; build clean, ctest 263 / 263), not pushed. research/SESSION_MARKER.md (Kept through Edit Skater).
- The marker is carried across the map reload after Edit Skater (and Play Mode / Call Skater reloads of the same map).
- Checked: skate3_deck_viewer Release clean (with update-check, local test branch); a hidden run: marker placed at 308.60, 74.29, -438.92 (--marker-test), pause > Edit Skaters > Edit Skater (SKATE3_SCENE_INPUT), Finish, back on University: "MARKER kept from the last run of this map at 308.603,74.2875,-438.923 on board" (private\cas put back after). Not checked: by hand, Play Mode / Call Skater reloads, Go To Marker after the return.
PBs ROW IN EVERY PAUSE MENU (2026-12-19, branch `pbs-row-always` from CE main baea7baa, worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters;
  user: "make the pb leaderboard always be in the menu"). MERGED into CE main 9f28fb18 (user: "Merge both"; build clean, ctest 262 / 262), not pushed. research/modding/PB_LEADERBOARD.md (Opening it).
- The crossbar's PBs row (while the PB Leaderboard mod is on) now also in every offline mode: right under the Party Play row (free
  skate's Career > Main, 8 rows: the movie's most), else at the end of the first column. Party Play / online placement unchanged.
  With no session going (free skate) it opens on the list of all sessions. Mod page, config.ini comment and docs/MODDING.md say so.
- Checked: skate3_asset_tests + skate3_deck_viewer Release clean; asset_loading passes with the crossbar retail flow run (Career 8
  rows, CareerPark 7, FreePlay 6, FreePlayPark 6, PBs under Party Play); a hidden free skate run's pause menu shows "PBs" under Party
  Play with its trophy icon (shared notes pbs-row-free-skate.png). To run the crossbar retail flow in this worktree: work\retail-ui
  (a junction to skate 3 cpp\work\retail-ui) and build\game\generated\tu3\tu3-mapped.bin (from skate 3 cpp\build-main).
- Not checked: by hand; picking the row in free skate (the same request the Party Play row sends).
REPLAY EDITOR: TRIGGER SCRUB AT MOST 3 S OF FOOTAGE A SECOND (2026-12-19, branch `replay-scrub-speed` from CE main baea7baa, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it so the triggers scrubbing in replay editor is based on tickspeed as if you
  on higher fps the the scrubbing is really fast"). MERGED into CE main f77a478c (user: "Merge both"; build clean, ctest 262 / 262), not pushed. research/REPLAY_EDITOR.md (Timeline keys).
- Not the frame rate (measured, hidden runs holding LT with the editor's rpad= test pad): the normal editor 0.295 of the take a second
  at 30 fps, 0.279 at 710 fps; the Advanced Editor 1.483 / 1.498 s a second. TU3's scrub is 0.005 of the TAKE a tick whatever its
  length, so the kept recordings (replay-keep-footage: up to the 2-minute buffer) scrubbed up to 36 s of footage a second.
- Now the normal editor's LT / RT go at most 3 s of footage a second at full pull (3 / 60 / length a tick, editor_screen.cpp tick):
  a take under 10 s scrubs as TU3. The heads' stick moves (LB + sticks) keep TU3's 0.005 of the take (not asked).
- Checked: skate3_replay_editor_camera_tests (new check_trigger_scrub: 120 s take 5.87 s in 2 s at 30 fps, 5.81 at 240; 5 s take
  2.94 / 2.91) and skate3_deck_viewer Release clean; hidden run (a 20.8 s take, 30 fps): 0.1418 of the take a second = 2.95 s a
  second (0.2952 = 6.1 s before). Not checked: by hand with a pad.

"SAVED YOUR PB" AT THE TOP LEFT; DEMO NOTICES NO LONGER STICK IN PARTY PLAY (2026-12-19, branch `pb-notice` from CE main 4b18645a,
  worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "saved your pb sometimes gets stuck on the screen and can we make it show
  up like where the old chat thing was"). MERGED into CE main baea7baa (fast-forward, user: "Merge it"; build clean, ctest 262 / 262), not
  pushed. research/modding/PB_LEADERBOARD.md (Auto Save PB Demos).
  up like where the old chat thing was"). Merged into CE main (fast-forward to baea7baa), not pushed. research/modding/PB_LEADERBOARD.md (Auto Save PB Demos).
- Stuck: Party Play has no challenge host (main.cpp `if(!party_play_arg.empty())mission_entries_enabled=false`), and the central
  text's 3 s hide lived in the challenge block, so a demo notice (PB, F9 / F10, Rename Demo, the HUD tape's) never left there. A
  scene without a challenge host now hides it itself at central_hide_at (not over a Party Play message: party_central_hide).
- Auto Save PB Demos: one line "Saved your PB: <name>" once the file is on disk (no "Saving your PB ..."), at the top left where
  the online event log was: the chat box (grey) in an online game, else the event log movie (hud2/hud_online_eventlog2, 20 s).
  save_clip / PendingSave `top_left`. Test hook SKATE3_TEST_PB_DEMO=<presented frame> (Auto Save PB Demos over the last 2 s).
- Checked: skate3_deck_viewer Release clean; hidden Party Play runs (University Spot Battle, --party-play ots_univ_01_ol:player):
  F10's notice "HUD_CENTRAL hidden (no challenge host)"; the test PB's line at the top left, still there after the round reset.
  Pictures: shared notes pb-notice-top-left.png. ctest not run (only main.cpp changed).
- Not checked: online (the chat box line); by hand with a real PB; the line under the Movable HUD's moved event log.

SPECTATE NOTICE OFF BY DEFAULT, A CONFIG.INI KEY (2026-12-19, branch `spectate-notice` from CE main c59f59e4, worktree
  .CLAUDE WORKSPACES\skate3-ce-random-select; user: "turn off "you are spectating" text by default add it as a config only edit";
  the text: "when you start spectating someone, it says summit like you are spectating PERSON"). Details: research/ONLINE.md
  "Spectate notice: off by default".
- The "Watching <name>: B to stop, LB + B for the next" line when online spectating starts (Player List > Spectate, LB + B) is
  off unless config.ini says `spectate_notice = on` (playtest_config.hpp: the key, its comment in the shipped file, the reader;
  main.cpp: online_watch_notice returns early, and Player List > Spectate's own push of the line checks it too). No menu row. The end lines ("Stopped watching", "The player you watched is gone",
  "Nobody to watch right now") are unchanged.
- Checked: build/game Release clean; ctest -E world_query_candidate 261/261 (playtest_config_tests: the default file has it off,
  "on" reads).
- Also checked: two hidden games on a local server, A pressing LB + B: "watching RandomUiB", A's shots after it show no line.
- NOT checked: Player List > Spectate in a run (same flag); spectate_notice = on in a run.
- State: merged into CE main 84ad58ce (user: "Yes, merge it"); main builds clean (a first try hit a missing .obj while other
  builds ran in the same tree; the rebuild was clean), ctest 262/262; not pushed; playtest not rebuilt.
REPLAY EDITOR KEEPS ITS FOOTAGE; LOADED REPLAYS SHOW THEIR SKATER (2026-12-19, branch `replay-keep-footage` from CE main c59f59e4,
  worktree .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "footage should go back in replays after closing and reopening not like
  clear the line so to speak", "make replays save skaters", "the skater gets swapped in demos tho"). MERGED into CE main 6c1b4d0e
  (user: "Merge it"; build clean, ctest 262 / 262), not pushed.
- Leaving the editor no longer clears the recording (TU3: DataSysMan::ResetSystem): reopening shows the footage from before plus what
  was played since. A demo / saved replay shown in place (Load Demo, Load Replay, the Advanced Editor's projects) now puts the game's
  own recording aside and leaving the editor gives it back (Recorder::load / restore, capture.hpp; EditorHost's two exits).
- Such a demo draws the skater it was recorded with (its header's profile, built as a played demo builds him: main.cpp
  demo_skater_model, now shared by launch_player_skater and demo_recorded_joint_names), swapped in place (swap_drawn_skater:
  DebugViewer::replace_character, as the Free Play picker swaps); leaving the editor puts the player's (character_model) back. Not in
  Party Play. Needs the scene's live data: every game that can go online keeps it (online puppet slots); with online off the swap is
  refused and the player's skater shows, as before. The board stays the player's. research/REPLAY_EDITOR.md (R Exit).
- Checked: build/game Release clean; ctest -E world_query_candidate 261 / 261 (recorder_tests: load / restore); hidden run (University,
  --online with the run's config on 127.0.0.1:9): Back at frame 600 opened 599 recorded frames, Load Demo "Zerm broken" showed its
  own skater, leaving the editor put this game's back, Back at frame 1500 opened 1371 recorded frames (kept). Pictures in the shared
  notes (replay-keep-footage.png).
- Not checked: by hand; Load Replay of a .s3replay (same path as Load Demo in place); a demo of another map (travel, then the same
  path); Skate 1 / 2 worlds. Seen, not from this change: the movie's "Estimated Video Length" shows the value of the previous query.

FIRST VISIT TO A MAP: THE QUICK SET BEHIND THE WHOLE BASE SET (2026-12-19, branch `shader-groups`, worktree
  `.CLAUDE WORKSPACES\skate3-ce-shader-census`, performance-bugs session; user 2026-12-18: "loading into map, like skate 1 the fps is
  horrible, and then you reload the map in some kinda way and it like almost doubles the frame rate")
- Cause (their log): since the program census each map compiles its own set on its first visit, and the whole base set (every
  block in) drew for that long: 52.5 s in Skate 1. They went through Edit Skater and came back to the finished set.
- Change, `renderer/src/vk_renderer.cpp` only: the quick set also behind the whole base set and drawn in its place (or an earlier
  map's set of the mask that holds the quick programs); the "Compiling shaders" notice then too; the character library shared
  across the game bits. research/SHADER_LEAN.md 33.
- Checked: Skate 1 with the base set cached and the mask's sets cold: the base set draws 12.7 s instead of 45.1 s (GPU 5.72 ms
  a frame on it, 3.5 to 3.8 on the quick set, 3.5 to 4.3 on the own set); final stills the same file as CE main's dev exe at
  Skate 1 and University; full build exit 0, ctest -E world_query_candidate 261 / 261 (this worktree; CE main's own tree counts 262).
- Not checked: travel between maps in one run, a Skate 2 map, the quick set in motion, AMD / Intel. Open: an NVIDIA driver thread
  busy for the first 17 minutes of their run (SHADER_LEAN.md 33, "seen on the way").
- State: MERGED into CE main 4b18645a (user: "Merge it"; build clean, ctest 262 / 262), not pushed. Before: committed on
  `shader-groups` (68f7fe83, then main c66b9530 merged in: 261 / 261 again), waited for
  the user's word. Test folder `.TESTING BUILDS\Skate 3 Community Edition - First Visit Fix`, build 373761 (2026-12-19, user:
  "Build it"): the user's game data copied in, launcher repointed, updates off; smoke SHUTDOWN clean presented=900, validation 0.
  Their copied shader cache already holds Industrial's and Skate 1's sets: the change shows on a map not visited since 671478.
REPLAY EDITOR: FISHEYE BORDER ROW, SHARPER FISHEYE (2026-12-18/19, branch `replay-fisheye-border` from CE main 92bd61fb, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters; user: "make it so the black area around this is togglable also, the rendering of the
  character looks low res"). Merged into CE main (c66b9530, user: "Ye merge ir"), not pushed.
- The editor menu's new "Fisheye Border: On / Off" row (HOST, after HUD; EditorModel fisheye_border, EditorHost::fisheye_border,
  session only). Off: a full-frame fisheye (camera_rig.hpp full_frame_half: the field narrowed until the corners are 70 degrees off
  the middle). Render Video passes it on (--render-fisheye-border-off). The HUD row's popup is now on_off_popup (both rows).
- Sharper: a fisheye frame whose middle is stretched past 1.25x is drawn at twice the size (DebugViewer lens_supersample ->
  FrameParams::replay_fx.supersample -> ensure_render_targets; at most the 200% scale, 8K at most); a video frame drawn at twice
  its size is halved before it is written. 10 mm: 3.4x stretch -> 1.7x (border on), 1.1x (off). The Advanced Editor's Fisheye
  gets it too. research/REPLAY_EDITOR.md (the lens paragraph).
- Test hook: SKATE3_TEST_EDITOR_LENS=<mm> / SKATE3_TEST_EDITOR_BORDER=0|1 (beside SKATE3_TEST_EDITOR_HUD).
- Checked: build/game Release clean; replay studio tests (full_frame_half); hidden --demo-play runs at 10 mm, border on (2560x1440
  internal, round edge as before) and off (full frame); Render Video 1280x720 at 10 mm border off: a 1280x720 file, full frame.
  Not checked: by hand with a pad (the row, the zoom crossing 24 mm: one resize hitch each way); a before / after of the blur
  (no old exe with the hook); the Advanced Editor's Fisheye; Render Video with the border on or with render supersampling.
EDIT SKATER: EVERY MARQUEE ITEM FOR WOMEN (2026-12-19, branch `cas-hair-both-genders` from origin/main 715fee2d, worktree
  .claude/worktrees/cas-both-genders; user: "can u make it so the hair that works on the guys like sammys and shingos hair is also able to
  but put onto female skaters", then "i dont want any filters i just want all the marque items for women too").
- update_parts_list: a female skater's lists keep every marquee part (source marquee) whatever its gender, always; men unchanged.
- Hair: the host already moves marquee hair onto the female skeleton and head (marquee_rebind, "onto Skate 3's female head").
- A man's marquee top on her: her own arms (CorrectTorso) and the Both Genders fit over her undershirt (cas_live_skater cross_gender).
- Checked: build/game Release clean; ctest -E world_query_candidate 261/261; hidden female runs: Body Mods > Hair "Sammy Hair Sammy"
  and Shingo's hair on her head (no clipping seen), Chris Cole Shirt with arms_female_bicept.
- Not checked: marquee pants / hats / shoes on her, by hand, online.
- State: pushed to main.

PLAYTEST 671478 (2026-12-18, CE main 409208d8; user: "rebuild playtest"). Rebuilt in place: 904809 plus Play Mode in place
  (7cbcf004) and the Skate 1 decals / Dynamic Lighting fix (merge 409208d8). GitHub had nothing new.
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262 (the merged tree's first build); launcher pytest 288
  passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-671478.md, since V.0.3.4; 904809's notes / .sig moved to the shared notes folder.
- State: PUSHED to GitHub main 3c524698 (user: "Push it"; GitHub had nothing new). Not published.

PLAY MODE CHANGES IN PLACE (2026-12-18, CE main session, in CE main; user: "small bug do it here", "changing difficulty reloads the world")
- Game Settings > Play Mode no longer reloads the district: physics_mode changes once the menu closes and the mode-keyed settings the
  load read are read again (GraphSkater::set_physics_mode: ground / pumping / push limits / height override, the Realistic Mod's
  mode-keyed stock; main.cpp: KnownAir mode, grind lock, the surface profiles and ground stock, the deck force offset, the speed
  wobble). Later loads keep it (g_play_mode_chosen -> --physics-mode). The run's history is tainted from that tick (its header has
  the start's mode). Party Play keeps the reload (its physics are the party's).
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262; hidden University run (--menu-screen GameSettings,
  select, right): "PLAY_MODE normal (in place ...)", no travel, 900 frames, SHUTDOWN clean. Not checked: by hand; riding feel
  against a fresh Normal load (the same loaders and keys); a map travel after the change.
SKATE 1: DECALS WRAP, DYNAMIC LIGHTING NO LONGER BLACK (2026-12-18, branch `skate1-dark-decals` from CE main fe02d29b, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters, session local_381e03af; user on build 904809: "skate 1 map is extremenly dark", "also skate 1
  these decals get fucked up royally", "also lamps dont light the ground now").
- Not today's changes: the old exe (CE main before a25e36d7) and 904809's code draw the same at the same spots; both came with the
  shader rewrite (Skate 1 on its own programs, in 372339 too).
- Decals: tools/generate_world_shader.py: a Skate 1 program's `decal` sampler is repeat or clamp by the material's FLAG_DECAL_CLAMP (the
  effect's wrap, Skate1MaterialRule::decal_wrap), not clamp for all. research/SKATE1_WORLD.md 6.
- Dark: map.frag Dynamic Lighting decodes a Skate 1 / 2 program pixel's lightmap itself (it read 0 = deep shade), and a Skate 1 program
  takes the live light as light^0.66 (measured to meet Dynamic Lighting off). research/SKATE1_WORLD.md 6, numbers there.
- Checked: hidden runs with a snapshot of the user's settings (Aurora night sky -2, exposure -1, fog medium, Dynamic Lighting on):
  Library night / day and Warehouse, against Dynamic Lighting off; the mural mound by day (notes: skate1-mural-before-after.png,
  skate1-night-before-after.png). tests/rendering/host_graphics_check.cpp's map.frag text check updated.
- NOT checked: the user's lamp post (no position; painted lamps light the Warehouse street's ground after the fix); the long graffiti
  bank in their screenshot (same fix as the mound); Skate 2's programs under Dynamic Lighting (they take the decode fix, not the 0.66).

PLAYTEST 904809 (2026-12-18, CE main e89892bf; user, through the performance bugs session: "if it's got all branches in and GitHub
  pulled down make playtest", then here: "Merge both"). Rebuilt in place from e89892bf: today's shader compile change, baked
  reflections and compile split part A (dd11a533; no reflection packs shipped: only University / DownTown are baked, dev cache),
  Drifty's 4 GitHub commits (merge 5ed35b5c: Challenge Maker Place in World + Place list, research script cleanup; HANDOFF.md
  conflict, both kept), ce-bugs-dec18 (merge 8148a219), demo-blend-export (merge 2dfced34; renderer declarations conflicted, both
  kept) and e89892bf (blend_export's opens through skate3::io: long_paths_runtime_opens failed after the merge).
- Checked: build/game Release clean, ctest -E world_query_candidate 262 / 262; probe signed in to a local 0.3.8 server; launcher
  pytest 288 passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean presented=600, validation 0.
- Notes build-dist\discord-904809.md, since V.0.3.4 (GitHub tag on f27379b2, the 2026-12-17 push). 372339's notes / .sig moved to
  the shared notes folder. First start of this build compiles the map shaders once (the map shader changed).
- Not checked: Export to Blender, the Weather / Christmas lock and the Place in World by hand; Wispp's official server.
- State: PUSHED to GitHub main 78b1239c (user: "Push it"; GitHub had nothing new). Not published.

SHADER COMPILE SPLIT, PART A: THE CHARACTERS' HALF, THE PARK CENSUS, THE QUICK SET (2026-12-18, branch shader-groups, worktree
  .CLAUDE WORKSPACES\skate3-ce-shader-census, side session "performance bugs"; user: "start on splitting the pipelines so we can
  compile really fast").
- Done (research/SHADER_LEAN.md 32): a frame's set holds the characters' `skatepark` programs or their `default` twins, not both
  (mask bits 30 / 31 from park_flags.x); the world census follows the same flag; behind the stand-in a quick set (the few
  programs that shade nine tenths of the world's triangles) compiles beside the whole one and draws until it is ready.
- Checked (cold, this PC, hidden runs): University's whole set 41 s -> 21 s; San Vanelona's 35 s -> 32 s with 93 % of the world
  right after 16 s; MegaPark 13 s. tick-paced stills with the frame's whole set in use, this build against CE main a067f4de's, at University, MegaPark (a park frame) and San Vanelona, the skater in view: the PNG files are byte-identical in all three. The stand-in, the quick set and the whole set side by side: the session notes folder, shader-quick-set-stages.jpg. Full build, ctest -E world_query_candidate 260 / 260.
- Not built: per-group pipelines (the world's opaque clusters and the characters drawn by program group). A set's three
  libraries are level now (20 / 21 / 20 s at University), so that is what going lower takes: about 12 to 15 s, for a rework of
  the world and character draw loops. The user's call.
- State: merged into CE main 2026-12-18 (user: "Ye merge that"; fast-forward, first commit aaaa818a). Not pushed. No playtest or
  test folder holds it yet: the first start of a build with it compiles its shaders once from scratch.
SHADER COMPILES: SHORTER, SIDE BY SIDE, KEPT ACROSS A QUIT (2026-12-18, branch shader-census, worktree .CLAUDE WORKSPACES\skate3-ce-shader-census,
  side session "performance bugs"; user: "compilation seems to take a while even on my cpu", then "shader compilation doesnt save so
  you have to redo sometimes and it should not take as long as it does, make it use like as much cpu as you got").
- Done (research/SHADER_LEAN.md 31): a frame's shader set is compiled with the world programs the loaded map's materials name
  (map.frag s3_programs words, the generator's guarded cases, vk_renderer.cpp map_programs); the frame's set, the whole base set and
  a new mask's set compile side by side (map_pending, map_compile_slots) instead of one at a time; the cache file is written as
  each shader ends and when the game closes mid-compile.
- Checked (cold, this PC, hidden runs): University's frame set 74 s -> 41 s, everything 192 s -> 117 s; San Vanelona's frame set
  over 200 s (269 s in the user's log) -> 35 s; a restart after a close mid-compile had the frame's set in 68 ms; stills with the
  census on and off byte-identical; full build exit 0, ctest -E world_query_candidate 258 / 258.
- Not checked / open: the priority change in real play; AMD / Intel; Skate 1 maps. One shader is still one driver thread (a set
  uses 3 threads): using more means splitting the world shader into program groups with their own pipelines, a change of the
  world draw loops, not made. After a merge every PC compiles once more (the map shader changed).
- State: merged into CE main 2026-12-18 (user: "Merge it"; fast-forward, first commit a25e36d7). Not pushed. No playtest or test
  folder holds it yet.
REPO CLEANUP: OLD ONE-OFF SCRIPTS REMOVED (2026-12-18, branch `cleanup-unused`, worktree .claude/worktrees/cleanup-unused; user: "can u go through and clean up all the old unused stuff in the project")
- Removed 49 one-off research/ scripts that patched HANDOFF.md / MISSION_SYSTEM_AUDIT.md once during the 2026-11-08/09 mission audit (append_*, finalize_*, repair_*, refine_*, fix_*, restore_append_handoff, final_audit_checkpoint); nothing referenced them. The build_*.py index builders and the CSVs stay (cited by research/MISSION_SYSTEM_AUDIT.md). Removed docs/rendering/ROOT_INTEGRATION.patch (already applied to the root CMakeLists.txt). Old text: git history.
- Kept on purpose: compare_*_reference tools (made the research/*-native.json parity evidence), tools/private_build_bundle.py (docs keep it for old checkouts), SETUP_NATIVE_SHADERS.cmd (still the character-shader path), snapshot_audit / verify_audit_preservation (PROJECT_MEMORY rule), tools/test_*.py not wired into ctest.
PACKS LOCK THEIR MODS, [maps] KEYS ADDED, STICK IN THE REPLAY X MENU (2026-12-18, branch `ce-bugs-dec18` from CE main 9e65cb4f, worktree
  .CLAUDE WORKSPACES\skate3-ce-edit-skaters, session local_381e03af; user: "packs like the xmas pack and weather pack dont let you use then
  until youve downloaded the relavant packs" / "the launcher still doesnt add the skate2_data/skate1_data things into the config if they are
  not there" / "replay editor navigation the anagalog stick doesnt work to move only the dpad does specifically the like replay settings where
  you press X").
- Packs: ModHost::pack_missing (main.cpp: no Weather pack / no Christmas pack found at launch). Game Settings > Mods greys the entry out
  ("Weather (Needs Weather Pack)", "Christmas (Needs Christmas Pack)", before the Graphics Overhaul check) and ModManager::Impl::start
  never starts it, whatever config.ini / mods.txt say. Launcher (gui/main_window.py _builtin_blocked, now a reason string): the same cards
  greyed, switch disabled, unless the profile has an enabled pack of that type or gamedata\weather|christmas holds a folder of the
  player's own (no .sce-launcher.json).
- [maps] keys: bundled_game.restore adds the defaults' missing [maps] lines (skate2_data, skate1_data, ...) as it did [mods];
  GameSettings.add_missing skips a key any section already has (older files kept skate2_data above [maps]). Runs at launcher start in
  a bundled game folder only.
- Replay X menu: EditorScreen::pad gives an open popup / the help FE keys 12..15 from the editor's own records: D-pad OR left stick,
  repeating while held (was D-pad edges only).
- Checked: launcher pytest test_bundled_game / test_game_settings / test_game_files / test_mods_ui 40 / 40; mods_check (packless
  manager) and editor_camera_tests (spy help screen) extended.
- NOT checked: in game by hand (the greyed cards, the stick in the X menu); a config.ini with no [maps] section at all gets nothing.

PLAYTEST 372339 (2026-12-17, CE main 516572e1; user: "once the edit skater thing looks good merge and rebuild playtest", then on
  GitHub's commits: "Merge, then build"). Rebuilt in place from 516572e1: Edit Skaters card (ad95c2fd, narrow card merge 516572e1), the
  0.3.7 fallback removed (532e50b8: builds join the 0.3.8 server only), flat hair / skin after a load (fd0a1a4e), Drifty's 8 GitHub
  commits (merge c4e92d79: Challenge Maker, Both Genders filter, lamp colour, God Rays at night, double click fullscreen; only
  HANDOFF.md conflicted, both sides kept).
- Checked: build/game Release clean, ctest -E world_query_candidate 260 / 260 (fd0a1a4e and again at 516572e1); probe signed in to a
  local 0.3.8 server (build 5144b12a); launcher pytest 286 passed; .sig valid, both exe hashes match; smoke SHUTDOWN clean
  presented=600, validation 0, "online: release 0.3.8".
- Notes build-dist\discord-372339.md, since V.0.3.2 (GitHub tag on 3a60ee2d, the 2026-12-16 push). 997639's notes / .sig moved to the
  shared notes folder.
- Not checked: Wispp's official server on 0.3.8 (local server only); Drifty's features by hand; the user's edited card art (pending).
- State: PUSHED to GitHub main f27379b2 (user: "Push it"), with Drifty's a5019f48 (Hawaii Five-Up in Party Play, DLC worlds
  find their challenges) merged first: build clean, ctest 260 / 260. a5019f48 is not in playtest 372339. Not published.

BAKED REFLECTIONS: PROBES OF THE WORLD, READ BY THE WET GROUND AND THE SHINY MATERIALS (2026-12-17 / 18, branch
  `baked-rain-reflections` from CE main a72e2125 with main fd0a1a4e merged in, worktree .CLAUDE WORKSPACES\skate3-ce-shader-rewrite
  (the folder keeps the shader rewrite's name), session "performance bugs"; user: "scope time needed for you to generated nice
  high quality baked reflections for the rain, it would get packed into the games file, you could make it work with the dynamic
  lighting by sampling the word brightness hdri average color and sun color multipied by the reflections", "Build the trial",
  "we also wanna add these reflections to the shiny items when graphics overhaul is on"). MERGED into CE main 2026-12-18 on
  the user's word ("eh seems good merge it"); not pushed, in no playtest. Details: research/modding/WEATHER.md "Baked reflections".
- What it is: probes (the world seen from points 24 m apart over the ground: its lit picture, its lightmap view, its distances)
  baked by the game itself from its Live Reflections cube (SKATE3_BAKE_REFLECTIONS, tools/bake_reflections.py) and read at run
  time (map binding 26, the 7 x 7 probes round the camera). With Live Reflections (the default with the Graphics Overhaul) the
  live cube is read toward the point the probes' distances give, for the wet ground's off-screen part and every shiny
  material's cube lookup; without it the wet ground shows the probes' own pictures, relit, where it showed the clouds.
- The packs are NOT in the repository. 2026-12-18: probes are 128 a side now (31 KB, was 511 KB; stills at 512 / 256 / 128 show
  no difference) and a bake covers the whole connected ground: University 2,381 probes 74 MB, DownTown 3,267 probes 102 MB, both
  in the main checkout's `local/cache/reflections/` (a test folder: `gamedata\cache\files\local\cache\reflections`). The other
  23 maps are NOT baked (the bake was stopped: it ran on the GPU while the user played). No pack: no change anywhere.
- Checked: ctest reflection_probes; stills old / new at the University spawn in rain (the game camera, looking down, with and
  without the on-screen reflection), with Live Reflections off, with Dynamic Lighting on, and the glass building in clear
  weather; `--validation` 0 messages; cost about +0.05 ms in rain and +0.1 ms facing glass at 1440p (one quiet pair).
- Checked 2026-12-18: a walk across probe borders in rain (2 x 60 stills, no seam), `--validation` 0 messages, full build, ctest
  260 / 260. No clean cost number for Live Reflections on / off yet (the one taken ran beside the user's game).
- Open, the user's calls: where the packs ship (with the game: about 0.5 to 0.8 GB for all worlds; or baked on each PC), lamps
  at night in the probes' own pictures. Not done: the other maps' packs (bake only while the user is not playing), AMD / Intel.
SHADER SETS AFTER A LOAD: THE NEAREST KEPT SET DRAWS, AND "COMPILING SHADERS" WITH A BAR (2026-12-17, branch `standin-nearest-set`
  from CE main 532e50b8, worktree .CLAUDE WORKSPACES\skate3-ce-standin-fix, session "performance bugs"; user, on the merged shader
  rewrite: "the hair and skin on shader rewrite works fine on first boot but when loading in after its like it defaults to
  performance mode looking hair almost", "after playing for a bit it fixed itself", "if it was just shader compilation thats fine
  but you need to report that to the user maybe add a loading bar when shaders are compiling"). In CE main (fast-forward) on the
  user's word of the same day, on the before / after picture: "cool put ts in main". Not pushed; not in a playtest yet. Details:
  research/SHADER_LEAN.md 30.
- What it was: the stand-in shader set (the simple start-up shaders) drawing after loads, for as long as the new place's or
  setting's own set compiled: 40 s to 4.5 minutes each time in the user's run (their test folder's last_run.log), because no kept
  set covered the new frame mask and the whole base set (370 s there) was not in yet.
- Now: (1) where nothing covers the mask and the base is still the stand-in, the kept set nearest the mask draws meanwhile (the
  blocks it lacks are not drawn until the mask's own set is in; another game's kept set lends its skater alone); (2) while a frame
  draws with less than its own shaders, "Compiling shaders" and a bar show under the FPS counter's place (an estimate by the last
  compile's time; not in rendered videos). Diagnostics SKATE3_HOLD_BASE_SET=1, SKATE3_NEAREST_SET=0.
- Checked: this branch's own dev build; before / after stills inside the compile window after a load (MegaPark -> University,
  University -> Skate 2's San Vanelona), the log lines of each, no notice at a normal start nor once the set is in; full build,
  ctest 258 / 258 (-E world_query_candidate). Not checked: AMD / Intel; the bar is an estimate, not a measured progress.
EDIT SKATERS: ONE CARD, ONLINE NAME (2026-12-17, branch `edit-skaters-card` from CE main 2515b1ea, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-edit-skaters; user, on a photo: "remove the stars in yellow and the brighter bit outlined in red", "also
  remove team skaters we dont need em and remove team name", "name of the skater should be your online name too, pull it from the online
  name and then changing name changes that").
- TeamManagementScreen::fit_edit_menu (assets/src/pause_submenus.cpp): mPlayerCards' player_1..4 hidden and player_0 moved to player_2's x;
  the six faint stars (mPlayerCards' unnamed children, one symbol) hidden; the lighter bar under the menu is mColor.mBacker: hidden, and
  mColor's other shape stretched down to the bar's bottom so the card is one colour to the footer; the bar's X New Team Name hidden. X does
  nothing now, left / right too (they moved onto the teammate cards).
- Narrow card (user, a photo of the middle column: "squish the ui too so its only like this send the bg if you need and ill edit it"):
  assets/art/other_panel/edit_skaters_card.png (720 x 1506 = 240 x 502 UI units at 3 px a unit; cut from the full card's 4K capture,
  the left 200 px + the right 520 px joined where the torn edges match; the user may send an edited one) is embedded with other_panel.png,
  loaded by PauseMenuHost into TeamManagementScreen::card_art and drawn as panelParts' image_override, squeezed to 240 units around the
  stage's middle; panelShadow / panelGakBlue / panelGakYellow / panelPatternFill and mColor hidden; buttonHelp right-aligned in its footer.
  Without the art the full-width card above is kept.
- Online name: TeamManagementScreen::online_name / rename_online (PauseMenuHost members, set in main.cpp at each load). The player's name
  shows config.ini online_name when set; Change Name takes only the server's characters, and an accepted name goes to online_settings,
  Session::rename (the next sign-in uses it; a session signed in now keeps the old name) and config.ini online_name (save_setting).
- Checked: hidden runs (--menu-screen MyCareerTeam, scratch config.ini online_name = ClientTest): one card in the middle named ClientTest,
  no stars / bar / team cards / X; right, right, left change nothing, down goes to Change Name; the narrow card at load, after B (gone,
  the crossbar back) and reopened from the crossbar (fades in narrow from its first frame). NOT checked: typing a new name (no typing
  test aid); the player's real portrait in the card.
MENUS BY MOUSE AND KEYBOARD (2026-12-17, branch `ui-mouse-keys` from CE main 4e4b8db2, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods;
  user: "make every UI mouse and keyboard navigatable", then "naw let the mouse actually select items too"). Details: research/MENU_MOUSE.md.
- Mouse on the game's own menus: the APT player records where each named part drew (apt_record_drawn); viewer/examples/menu_mouse.hpp
  maps the shared controls (menu_picker / crossbar / Game Settings / Edit Skater rows, teammate cards, tabs, button prompts, value
  arrows). Hover moves the highlight, a click selects, the wheel steps, the right button is B. The host's settings grid (Mods > Other,
  Party Play setup) reports its cells the same way. Screens that read the pad themselves get clicks as pad presses.
- Keyboard: over a menu Enter is A (no longer Start) and Esc is B; in play Esc opens the pause menu.
- Checked: build/game clean; menu_mouse_units (new); ctest 259 / 259; hidden runs: crossbar rows / categories / Profile's B prompt /
  wheel / right button, Mods > Other across both columns, Edit Skater rows, Esc / Enter / Esc / Esc by posted keys.
- 2026-12-17 (user, on the test build: "i should be able to click here and it select it"): Edit Skater's thumbnail grids (T-Shirts and
  the rest: mThumbnails.mThumb<n>) take hover and click, moving by rows and columns; the colour swatches (Skin / Hair / Edit Clothing,
  controls/highlight_color) move one step a frame and never press A there (A is the screen's Accept); those screens' rows light the row
  itself, not its label. Checked in hidden runs (T-Shirts bottom right tile -> Edit Clothing; Skin: Hue, then a swatch).
- Main's Custom Selection card keeps its own mouse (random_picker_mouse): the menus' mouse is off while it is open.
- Not checked: the pad-press screens (a challenge's start card, results, rewards, Party Play) in a run; slider notches have no
  click-to-set; the Replay Editor is left to its own input.
- State: merged into CE main 93ea3310 (user: "Merge it"); merged tree builds clean, ctest 259/259 (the @file test aid now opens through
  skate3::io for long_paths_runtime_opens); not pushed; playtest not rebuilt.

TAS HUD: A VIEWED TICK KEEPS ITS PARTY PLAY UI, THE LOWER HUD ABOVE THE EDITOR, A DEBUG READOUT (2026-12-17, branch `tas-hud` from CE
  main a72e2125, worktree .CLAUDE WORKSPACES\skate3-ce-tas, TAS session; the user: "i still dont got the skate 3 party play UI when i
  change inputs, or rerunning also i want some debug info, like have i landed the speed im going ... where the FPS counter normally goes").
  docs/TAS.md (Going back, Debug info).
- Why the UI went: a kept picture on screen (scrubbing, editing, after Re-run) cleared the whole HUD (PauseMenuHost host_overlay_only),
  and over the game the editor (y 328..720) covers the Party Play HUD's lower half (timer, score bar, leaderboard, trick display).
- Each tick's picture (tas_host.hpp ViewFrame) keeps the trick display's record, the party's ChallengeHud (shared while equal: the struct
  has a defaulted ==) and timer, and a Readout. A viewed tick puts them on the HUD movies (main.cpp party block, demo_hud::trick_feed);
  PauseMenuHost keeps the HUD layer (host_overlay_hud) and drops the live menus / end cards; seeks still show no HUD.
- assets::set_hud_lift(editor top): with the editor over the game, every HUD element whose centre is below it is drawn the same height
  higher. Readout: PauseMenuHost::set_tas_readout at the FPS counter's place under the TAS bar; Ctrl+D / right-click View > Debug info.
- Checked (hidden, the user's Industrial 1-Up file, filmed): the HUD lifted over the editor live; tick 1143 viewed: its timer 17, 680 pts,
  the trick display's "Dark Late Heelflip 180 935"; tick 874 after Re-run: its own HUD; Ctrl+D off / on; TAS tests pass.
- Found, NOT this branch: the user's Industrial file (build 675736) desyncs at tick 111 on current main too (it then bails at 1537, 0 pts).
- MERGED into CE main on the user's "looks good put it in main" (main merged into the branch first: demo-seal 835b1e63; the
  merged tree rebuilt and checked hidden). Not pushed; not in a playtest yet. Not checked: real mouse / keyboard, Beside /
  Pop out with the new HUD. Worktree .CLAUDE WORKSPACES\skate3-ce-tas kept for more TAS work.

DEMO SEALS MERGED: OFFICIAL BUILDS SEAL LIVE DEMOS (2026-12-17, branch `demo-seal` from CE main a72e2125, worktree
  .CLAUDE WORKSPACES\skate3-ce-demo-seal, CE main session; the user: "they should be sealed, with checksums so if someone makes a custom
  build it cant be verified on ours"). Players' text: docs/DEMOS.md "Seals"; format: replay/demo demo_file.hpp "seals".
- Save: a clip ends with `seal <hex>` = HMAC-SHA256 (BCrypt) of every byte before that line, keyed with online::demo_seal_secret()
  (release_gen: SHA-256 of "skate3 community edition demo seal\0" + the release key, as the map pack key; all zero without the key).
  Only the clips of a run begun sealable (main.cpp history_seal): not --hidden / --frames / --screenshot / --menu-input /
  --script-input / --record / --virtual-pad-input / --tas, nor with any SKATE3_TEST_ variable set. TAS exports are never sealed.
- Play / verify: check_seal at load (DEMO SEALED / DEMO NOT SEALED). A seal that does not match (an edited file, another build's
  key) makes the demo "not verifiable" everywhere the re-run's verdict shows (demo_report, the end notice, --demo-verify's exit
  code 2 and closing message, the Replay Editor's Validate). NO seal still verifies, with a warning ("verified, but not sealed",
  could be suspicious; exit code 0): the user, 2026-12-17: "allow old demos to still be verified atm just warn the user that it
  was before seals and so could be suspicous" (a `shortcut:` in main.cpp demo_seal_warning: make no seal block once old demos
  are gone). A build without the key gives the same warning. Old builds skip the seal line (a newer build's line).
- Checked: demo_file_tests (a seal holds; one byte changed, another key, the line removed and a non-sealable history fail),
  ctest 258/258, 0 warnings. End-to-end, hidden: a scripted 12 s recording is saved unsealed ("clips not sealed (a scripted /
  test / TAS run)"); --demo-verify of it: VERIFIED + the NOT SEALED warning, exit 0; the same file sealed by Python's own hmac
  (key from the build's generated online_release.inc, never printed): DEMO SEALED + VERIFIED, exit 0 (the BCrypt seal matches an
  independent HMAC); that copy with one header byte changed: NOT VERIFIABLE ("the seal does not match"), exit 2.
- NOT checked: a live pad recording in a visible game (hidden runs never seal, by design); the playtest exe.
- Limits (told to the user): the key is inside the official exe; an input tool outside the game feeding a virtual pad is sealed;
  plugin mods (signed) can place the skater (recorded as teleports).
- MERGED into CE main 835b1e63 on the user's "Merge it" (main had not moved: the merged tree is the tested branch tree,
  ctest 258/258 there). Not pushed; not in a playtest yet. Worktree .CLAUDE WORKSPACES\skate3-ce-demo-seal can go.
DEMO TO .BLEND EXPORT: --export-blend BUILT, FIRST VERSION (2026-12-17, branch `demo-blend-export` from CE main a72e2125, worktree
  .CLAUDE WORKSPACES\skate3-ce-demo-blend, side session of the CE main session; the user: "start research for making it demos can be
  exported to .blend file where all the camera settings transfer and the rendered mesh, use the frustum culling ...", then "Start building").
- What: `skate 3.exe -demo-play clip.s3demo --export-blend DIR` renders the demo (the video too) and writes DIR\clip.blend through Blender
  in the background: the camera keyed every frame, the world triangles the view cull drew (by retail model; far proxy and sky apart),
  lightmapped emission materials, the best streamed textures, the player as mesh + PC2 vertex cache (CPU skinning + cloth), the sun.
  research/DEMO_BLEND_EXPORT.md section 0 (what is in, code map, checks, sizes); docs/DEMOS.md "Export a demo to Blender".
- Checked: ctest blend_export_tests (9); assembler on Blender 5.2 + 4.2; a hidden University export (22 s clip: 219 objects, 260 k
  triangles, 618 textures, 655 camera keys, ~300 MB) and frames 100 / 300 / 500 rendered in Blender beside the game's video.
- Then (user: "dont worry about other skaters however the character rendering it looks shiny try and make bsdf setup look like skate 3s,
  also test skate 1 and 2 very important"): the skater shaded by the game's own character lighting (`S3 Character Shading`, matte, the
  game's tone curve); each game's world light (Skate 2 chromaticity x 4.5 + its per-area fog, Skate 1 colour ramp + distance haze, no
  tone), the world exposure keyed per frame (`S3 Exposure`: Skate 1 / 2 meter theirs). Skate 1 + Skate 2 demos exported and compared
  with the game's video: within ~3-8 % brightness (research/DEMO_BLEND_EXPORT.md 0 "Checked"; shared notes demo-blend-skate1-skate2.png).
- Then (user: "Add the button"): the Replay Editor's Export to Blender row (after Render Video in a demo's editor menu): Render Video's
  job with --export-blend into blender\<name>\ beside videos\, cover "Exporting to Blender", its own message. Checked in a hidden run
  (SKATE3_TEST_DEMO_RENDER + SKATE3_TEST_DEMO_RENDER_BLEND=1): the copy rendered 116 frames, Blender built the scene, the editor left.
- NOT done: other skaters / peds / traffic (user: not needed), props, tree sway, UV scroll, lens FX, weather, bloom;
  --render-take and DLC maps not tried. main.cpp touched in 6 places (flag, sink, render end): merge after `demo-seal`. Not merged, not pushed.
SHADER REWRITE MERGED: EVERY WORLD MATERIAL OF SKATE 1 / 2 / 3 ON ITS GAME'S OWN SHADER PROGRAM (2026-12-17, branch `shader-rewrite`
  from CE main 0a484e0e, worktree .CLAUDE WORKSPACES\skate3-ce-shader-rewrite, session "performance bugs"; held from 2026-12-14, the
  user: "start a permanent separate branch with it marked as do not merg until explicitly said"; merged on the user's word of
  2026-12-17: "after youve fixed that looks good to me merge it into main"). Details: research/SHADER_LEAN.md (1 to 28),
  research/PERFORMANCE.md (17 to 22). The branch's own full entry: `git show 2087d671:HANDOFF.md | sed -n '1,148p'`.
- What it is: the translated Xenos pixel programs of all three games (61 Skate 3 + 28 Skate 2 + 42 Skate 1) draw every world
  material (each load prints `WORLD_PROGRAMS <n> materials run a game's own program; without one: none`); the translator's dead
  fetch cases folded (tools/shader_fold.py); the world material bank as a storage buffer; the five shader modules with translated
  programs sealed in the exe, opened with the player's own big/shaders_final.big (renderer/src/sealed_shaders.*); first boot on a
  stand-in set and per-game shader sets; Skate 2's and Skate 1's auto exposure, sky and water; the arena video screens; tree /
  alpha performance (the leaves' depth pre-pass, the frame cull halved).
- Build inputs: CMake SKATE2_RENDER_BIG / SKATE1_RENDER_BIG (defaults `Native build\skate 2 data\data\big\render.big` and `Native
  build\skate 1 data\data\big\render.big`, found from SKATE3_FILES); without one, that game's world keeps map.frag's stand-in paths.
- Last fixes before the merge (2087d671; user 2026-12-17): University's entrance sign (the one mesh there without a TEXCOORD1 drew
  a strip of its lightmap page in the letters, the same on main before; it takes no lightmap now: white letters where the console
  draws them black, the user's choice, "keep it white like you have") and Skate 1's glare cards
  and light cones, blended as their effect's blend state says (the X Games lights were cut out at half alpha).
- Checked at the merge: the merged tree (main 35e2a1d1 + the branch) builds whole, ctest 258 / 258; University, San Vanelona and Skate 1's
  world load with `WORLD_PROGRAMS ... without one: none`; `--validation` 0 messages with a warm cache (1 on the first start of a
  new build: the stand-in set's depth pre-pass, known, "not invalid"); stills of the sign and of the X Games lights on the real
  set (notes folder of local_21432801: sign-and-xgames-lights-before-after.jpg).
- Open: nothing compared with real-game pictures; AMD / Intel untested; the first start after a new build compiles the real shader
  set for 1 to 5 minutes (the start-up set draws meanwhile); the HOST simplifications of SHADER_LEAN.md 25 / 26; not in a playtest
  build yet (test folder "Skate 2 Shaders" = build 495809); not pushed. Decided by the user 2026-12-17, not open: Skate 1's glass
  and fence families (blend state ..._NoBloom) stay cut out at half alpha ("fine cutouts ... the glasses look cool blacked out").
SELECT RANDOM: SMOKEY'S CHALLENGES BACK IN A SESSION; CUSTOM SELECTION OF THE MAPS (2026-12-16, branch `random-custom-select` from CE
  main 3a60ee2d, worktree .CLAUDE WORKSPACES\skate3-ce-random-select; user: "add smokeys challenges back to the random map selection,
  also allow the user to pick out a "custom selection" where your able to disable specific maps"). Details: research/ONLINE.md
  "Select Random: Smokey's Challenges back in a session; Custom Selection".
- The host's Select Random keeps the challenge packs' games (Smokey's Challenges) with others in the session again; only custom maps
  stay out (241fde4d had dropped both).
- Both Select Random popups (Online Challenge Map, Party Play map) have a Custom Selection row: A opens a card of its own (the
  house settings card, the game's list look; user: "make a custom UI element try and follow the skate 3 style"): a game's
  challenges two to a line, enabled ones glowing, disabled ones plain (no On / Off words), the cursor the game's chevrons; A one,
  X all of the game, LB / RB the game, B back. Off maps are kept in local/select-random.txt.
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (this fresh build tree); two hidden games on a local
  server: the host's popup with a second player lists Challenge Packs (193 games); the card toggled 2 maps + a game of 24 -> 167;
  shots: enabled ones glow, disabled ones plain, the chevron cursor, the LB / RB hint pictures.
- 2026-12-17: the cursor's chevrons point in; 15 tight lines (32 units); a search bar at the top (click / Y / Tab -> the house
  "Search" entry; results across every game); the mouse on the card; a Presets row: the current choices saved under a typed name
  (A load, X delete, Y save; local/select-random-presets.txt). Checked in the hidden duo (search, save / load / delete a preset).
- NOT checked: the Party Play popup's Custom Selection in a run; a real pad; a real mouse (scripted pointer only).
- State: merged into CE main 4ad45579 (user: "Yes, merge it"); main builds clean, ctest 259/259; not pushed; playtest not rebuilt.

CS:GO CHAT BOX (2026-12-17, branch `chat-box` from CE main 3a60ee2d, worktree ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user:
  "change chats, so its a proper chat with chat history, and a chat box the gold standard looks wise in my opinion is csgo", then
  "still do top left btw").
- The online chat is a host-drawn box at the top left (viewer/examples/chat_box.hpp, drawn with the PB overlay's CeListKit; the
  Movable HUD moves it as the Online Event Log element). Closed: the newest lines over the game, shadowed, each 12 s then fading
  (CS:GO's hud_saytext_time). Open (T): a see-through dark box with the history (last 200 lines; mouse wheel / Page Up / Down) and a
  "Say:" line under it. Enter sends, Esc closes, the pad keeps playing.
- Typing stays on assets::TextEdit (caret, Shift selection, key repeat, Ctrl+A / C / X / V) fed from the window's key queue; the
  sk8popup "Lobby Chat" prompt is gone (the user's ask overrides the popup rule for chat only).
- Names take the player's slot colour: HUD Colours > Online Name Colour Boxes when picked, else CS:GO's yellow, purple, green, blue,
  orange, then pink, teal, red. Joins, leaves, host and location changes are grey lines in the same feed; the retail event log movie
  is no longer fed online (cleared as before). online_play Event gains `slot`; a chat Event's text is the bare line.
- Checked: build/game clean; chat_box_units (new: wrapping, sending, the 200-line cap, the fade); ctest 258 / 258; two hidden clients on
  the local server (nm_chat.ps1 in the ce-new-mods notes): join line, B's line, A types a 110-character line in the box and sends it,
  both feeds show it wrapped, names yellow / purple.
- Not checked: by hand with a real keyboard (mouse wheel, Page Up / Down, selection drawing), a 21:9 screen, the Movable HUD editor
  with the box, HUD Style Skate 1 / 2.
- State: merged into CE main ceb85235 (user: "Merge it"); not pushed.
IN-GAME CHALLENGE MAKER: 1 UP, SESSION SPOT, MANY, REVERT (2026-12-17, branch `challenge-maker`, worktree .claude/worktrees/challenge-maker;
  user: "a in game challenge maker that i can make my own session spots 1ups and many and revert maps if i want in game").
  Details: research/modding/CUSTOM_CHALLENGES.md "The in-game Challenge Maker"; docs/MODDING.md "Challenge Maker (in the game)".
- Game Settings > Mods > Custom Challenges > Challenge Maker: name, type, start / waiting spot / spot centre (where the skater stands on
  A), spot size, time limit, Save, Save and Play (Party Play at once), Delete (A twice), edit a saved one. Saved as the challenge pack
  `my-challenges` in the packs' first folder (gamedata\challenges from the launcher), the format every pack has.
- Format: new type `manual_spot` (Many = manual map, SetManualAndWalkAsConnector true) and optional `spot`; online keys of existing packs
  unchanged. Party Play's lists are read again after a save / delete; the Challenge Map and online lists at the next launch.
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (a first run had mods_builtin's "Sun Temperature warms
  sunlight independently of the lamps" fail once; not seen again); challenge_packs (save / read back / edit / delete);
  launcher test_challenges 8 passed; hidden University runs: made + saved + reloaded + played a 1 Up (20 s runs), a Session Spot
  (cumulative, three turns, leaderboard), a Many (manuals keep a combo going) and a Revert (manuals do not keep); Party Play's list
  shows a challenge saved after it was opened (SKATE3_PARTY_TRACE). Delete: unit test only.
- Not checked: by hand with a pad; online with another player; the Challenge Map listing after a restart; custom (.blend) maps' worlds.
- Place in World (same day; user: "more like the glow painter tho where i can move the camera arround placing things"): a maker row
  flies the debug camera (its controls unchanged) with a Lamp Editor panel; A drops the picked Start / Waiting Spot / Spot Box at
  the crosshair (camera heading); Y opens the Place list on the left (camera still: D-pad picks, left / right sizes the box), B back to the page; markers drawn in the world (ModHost::maker_show, main.cpp DebugDraw). A mod's camera
  request now opens the debug camera even with Control Settings > Debug Camera off. Checked: hidden University runs (camera opens,
  three drops logged, box sized to 28 x 24 x 28 m, markers seen in shots, B reopens the page). Not checked: by hand with a pad.
EDIT SKATER: BOTH GENDERS FILTER (2026-12-17, branch `cas-both-genders` from main 3e469af2, worktree .claude/worktrees/cas-both-genders;
  user: "add an option in the clothing filters to show the opposite gender's items too"). Details: research/CREATE_A_SKATER.md "Both Genders filter".
- The Y Filter popup (core:cas/filter) gains a last row, Both Genders (Off; off again at every Edit Skater start). On: Merchandise lists
  also list the other gender's items; Body Mods never. Y now opens the Filter on every Merchandise list. Off = retail's lists.
- Retail's own Filters menu (31) is unreachable in TU3's option table, so the row is on the host popup.
- A Skate 3 top of the other gender takes the skater's own arms of its cut (CorrectTorso) and is fitted like a Skate 2 top (fit_garment
  over the skater's gender's undershirt / arms / jeans). Pants bring their own gender's legs (retail GetLegForPants), unchanged.
- Checked: build/game Release (clean); ctest -E world_query_candidate 257/257; hidden runs: male T-Shirts 274 -> 322, female 237 -> 322,
  women's long-sleeve tee worn on the man (no skin through the collar after the fit), men's White Tank on the woman with her own arms.
- Not checked: hats / glasses / pants / shoes of the other gender, by hand with a pad, online, in game after Finish.
- State: committed on the branch, merged into main, pushed.

GOD RAYS AT NIGHT: SHAFTS UNDER THE STREET LAMPS (2026-12-16, branch `claude/god-rays-trees-32e3d2`; asked through the CE main session,
  user: "i also want the godrays to effect the lamps at night"). Details: research/modding/ATMOSPHERE.md "At night".
- Under the God Rays toggle: a dark custom sky with Street Lamps on draws lamp_rays.frag shafts instead of the sun's.
- Checks: build/game Release clean, ctest -E world_query_candidate all passed, hidden night captures at University (LAMP_RAYS, 11 lamps).
- Not checked: played by hand / in motion (the set of 16 changes as you move), custom maps' lights, a custom lamp colour in game.

GRAPHICS OVERHAUL: CHERRY BLOSSOM FOLIAGE SEASON (2026-12-16, branch `claude/cherry-blossom-57d5f4` from main 426b88fc; user:
  "i want cherry blossom trees like in where the tree season changes are"). Details: research/modding/FOLIAGE_SEASON.md.
- Foliage Season (Graphics Overhaul > Enhancements, and Replay Studio) gains Cherry Blossom (`foliage_season` cherry_blossom = 5):
  map.frag's season tint, pale-to-mid pink varying smoothly by world position, trunks untouched. Other seasons unchanged.
- Tint only: pines turn pink too. A real look needs blossom textures for broadleaf leaf cards; no leaf-fall effect to reuse (no petals).
- Checked: build/game Release clean; ctest -E world_query_candidate 257/257 (mods_check: Cherry Blossom reaches the renderer and
  persists); hidden University / DownTown / Industrial shots, heavy fog, Christmas lights on; GPU cost within noise.
- Not checked: a night sky (no night HDRI here), by hand in the menu.
- State: committed on the branch; merged into main locally 2026-12-16, not pushed (user: "dont push anything").

LOCATION PHOTOS FOR EVERY TELEPORT (2026-12-16, branch `location-photos` from CE main 88a18cf5, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-new-mods; user: "generate a photo for every teleport location on skate 1/2/3 and it's dlcs if it
  doesn't have one", "dont do the parks", "do it at skate 3s res", then took the photos in a photo-mode test build: "ok photos done,
  pack them in"). Details: research/CHALLENGE_MAP_PANEL.md section 6.
- Skate 2 rows (New San Van and its DLC worlds) show Skate 2's own photos where it has one.
- The 60 rows with no photo in any game (23 Skate 1, 35 Skate 2 DLC, 2 Danny Way; not skate.Park, custom or Skater XL rows) show
  the user's photos: assets/art/location_photos, 512 x 256 JPEGs packed as RCDATA LP_<name>. The exe grows by 1.81 MB.
- More later: the photo mode lists only rows with no photo (SKATE3_LOCATION_PHOTOS + SKATE3_LOCATION_PHOTOS_MANUAL=1, the test
  folder's Location Photos.bat), then tools/render_location_photos.py --from-renders <folder>.
- Checked: build clean; ctest 258 / 258; hidden runs: the Cathedral (Skate 1) and Poolside Kill (Community Center) panels show the
  photos; photo mode with --physical-skater: no skater, overhaul off, the row's name at the top left.
- State: merged into CE main (user: "Add the photos"); not pushed.

PLAYTEST 997639 (2026-12-16, CE main a6534e7b; user: "can we make a playtest that will work on the old and the new server", then "Add the
  photos"): 927735 plus location-photos (merge a6534e7b, ctest 258 / 258). Rebuilt in place; launcher pytest 288 passed; .sig valid (both
  exes); smoke SHUTDOWN clean presented=600, validation 0; release 0.3.8 with the 0.3.7 fallback secret (927735's probe signed in to a
  local 0.3.7 and 0.3.8 server; the online code is unchanged since). Notes build-dist\discord-997639.md (since 280748 = v.0.3.1);
  927735's notes / .sig moved to the shared notes folder. Not published, nothing pushed.

ONLINE SWITCH-OVER BUILD: 0.3.8 FIRST, 0.3.7 WHEN REFUSED (2026-12-16, CE main session; user: "can we make a playtest that will work on
  the old and the new server as he hasnt updated atm, well only do this this build and next well be on the new server")
- Wispp's 67a8d98 raised the Rust port to 0.3.8 (Cargo.toml): the build secret is the 0.3.8 one now, so _online_release_default is 0.3.8.
- shortcut, THIS BUILD ONLY: SKATE3_ONLINE_FALLBACK_RELEASE_VERSION 0.3.7 (online/CMakeLists.txt) puts that release's secret in too; a
  server that refuses protocol 20 (refuse::VERSION, before sign-in) gets one more connect as protocol 19 with that secret and a Hello
  without hardware IDs (run_client, set_wire_version, release.hpp fallback_build). Remove all `shortcut:` lines naming it once the
  official server runs 0.3.8 (next build).
- Checked: ctest 258 / 258; skate3_online_probe signed in to a local 0.3.7 server (s2srv037build, build baa9205a: "signed in as
  ProbeOld", no hardware IDs) and a local 0.3.8 server built from 67a8d98 (build 5144b12a: "2 hardware IDs").
- NOT checked: the official server (not probed as the user), a real game online through the fallback.

CLEANUP 2026-12-16 (branch `cleanup-1216` from CE main a18c5a79, CE main session; user: "clean up test builds and anything else
  thats not in use, also clean up the codebases notes/unused code")
- This file: every finished, merged entry is now a footnote (1b91b13f; 641 KB -> 70 KB; pointers checked). HANDOFF_NEW_CAREER.md removed.
- Code (504da29a): 23 unused functions and 24 unreferenced files removed (list in the commit). ctest 257 / 257 in the worktree, 0 warnings.
- Career story + living-world test paths (user: "Remove both"; branch `cleanup-features`): RetailCareer, kCareerStory, the story's
  milestone / teammate / Preset Skaters screens' drivers, story teleports / movies / cutscene cast, --career-*, --play-movie,
  --test-milestone / --test-teammate, wrap_career, dlc_link (+ its ctest dlc_link_challenges; config.ini dlc_challenges_all is a retired
  key now) removed. KEPT (the challenge bridge and online use them): the catalogue, ChallengeBridge, high scores, story_nis / scene
  info, restore_career, grant_story_rewards (user 2026-12-02: "keep the references ... online wise rely on career challenges").
  Living world: --lw-test-ai/cars/peds/walk, --lw-camera-ai/car, --lw-list-clips, SKATE3_LW_CLIP_PROBE / _LINKS and the test actor
  vectors removed; --living-world, the ambient population and Call Skater stay (old demos with `living_world 1` still replay).
  Checked: Release build 0 warnings, ctest 257 / 257 in the worktree, hidden University run with --lw-skate-with danny_way (clean
  SHUTDOWN, LIVING_WORLD bound, log kinds as CE main's). Left for later: pause_menu_host's now-unreached milestone / teammate screens
  and the story_movie / map_tutorial_wait leftovers in main.cpp.
- Outside the repo: CE .TESTING BUILDS kept only Location Photos (waits for the user) and Skate 2 Shaders (shader-rewrite, HELD);
  every merged worktree and 58 merged branches deleted; only main, location-photos, shader-rewrite (+ this branch) remain.

CHALLENGE MAP REOPEN FIX (2026-12-16, branch `map-reopen` from CE main dcf3e53a, worktree ..\.CLAUDE WORKSPACES\skate3-ce-grip;
  user: "teleporting to a place the challenge map doesnt reset its selection so going back into the menu sometimes gets you stuck
  on the challenge"). The career map's model is not filled again on open, so a map closed inside a district's list (Teleport,
  Start) or a search came back in that list with no list above it: B could not reach the districts until a district load. Fix:
  ChallengeMapScreen::close() puts the model back on its top list at that row. Checks: hidden run before / after (old: reopened in
  Downtown District's list, B dropped only the title; fixed: the districts, Downtown highlighted, one B leaves); a crossbar_tests
  check, run with the cpp checkout's work\retail-ui + tu3-mapped.bin linked in (CE has neither, so ctest skips it): 1753 passed.
- State: merged into CE main (user: "Merge it"); not pushed.

SKATE 3 DLC GAMES ONLINE; TU3'S MANUAL BOXES (2026-12-16, branch `online-dlc-maps` from CE main dcf3e53a, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-picture-edges; user: "skate 3 dlc maps are not on online and the map park this that has a manual
  zone isnt there so idk if any other maps with manual zones have it set the same"). Details: research/ONLINE.md "Skate 3 DLC games
  online; manual boxes online", research/PARTY_PLAY.md section 35.
- DLC maps: the online list kept only the three districts' games. Now a pack's online game (Spot Battle, 1-Up, S.K.A.T.E., Hall of
  Meat) is listed when this install has its world's map: 15 here (Maloof 2010 NYC 3, The Art Gallery 6, After Dark 3, Danny Way's
  Mega Compound 3; Danny Way's park has no map here), on the map stem its free skate places use, keys as the base game's.
- Manual zones: CE never ran TU3's manual boxes (ManualWalkConnectInSpotVolumes). sm::ChallengeDatabase::manual_boxes; Party Play,
  online and the career host now let manuals keep the combo going inside them (Park This / Splitter / Concrete Playground: their
  scoring boundary; Planter Madness / Grinds of Destiny: the spot box; the career's Own the Spots at indu_01..05 too). Rock Blocks
  kept as the user's two rows (Revert / Manual), no box.
- Checked: build clean, ctest 258/258 (party_play_tweaks: the boxes; online_places_retail: a DLC Spot Battle row with the packs);
  hidden Party Play of Splitter (enter / leave the box per player); two hidden clients on the local 0.3.8 server at The Art Gallery
  (ots_artg_01_ol: travel, game 1, same seed, four turns on the same ticks) and at Splitter (each client's box lines on its turn).
  NOT checked: a real pad holding a manual across a box's edge; a career Own the Spot in game; the Versus rows on screen.
- State: merged into CE main as c3d44d6e (user: "yes"; main ctest 259 / 259); not pushed.

PARTY PLAY CHANGE SETTINGS FIX (2026-12-16, branch `pp-change-settings` from CE main ec4a3870, worktree
  ..\.CLAUDE WORKSPACES\skate3-ce-grip; a player's report: "Complete a game of party play, go to settings, hit play. Better party
  play doesn't work and now play as a pro skater"). Change Settings reloads the district and opens the setup page at load, before
  the first frame told the new menu Better Party Play is on: the page dropped The Legend and 1 player, and kept those picks for
  the launch. Fix: main.cpp sets the switch before the load's --menu-screen (as PB Leaderboard). Built; not run (user playtests). Merged into CE main (user: "Merge it"); not pushed.

ONLINE 0.3.8 / PROTOCOL 20 (2026-12-16, branch `online-038` from CE main ec4a3870, worktree ..\.CLAUDE WORKSPACES\skate3-ce-online-038;
  user: Wispp's server update needs a new release so people keep playing online). Details: research/ONLINE.md "Protocol 20".
- PROTOCOL_VERSION 19 -> 20; Hello carries the machine's hardware IDs (online/src/hardware.cpp, a port of the Rust port's
  hardware.rs for Windows: HMAC-SHA-256 digests of MachineGuid and SMBIOS system UUID / serial / board serial, the Rust key, so
  the same IDs as the Rust game). A 0.3.8 server refuses a sign-in without them.
- Release version left at 0.3.7: Wispp's 0d9c701 still has Cargo.toml 0.3.7 (the secret's version). Check the v0.3.8 tag when
  it is released; if Cargo.toml says 0.3.8, raise _online_release_default in online/CMakeLists.txt before the release build.
- Checks: ctest 258 / 258 (online_net_tests: digests vs Python hmac, the Rust SMBIOS / placeholder cases, this PC's 2 IDs pass the
  server's flaw check, Hello bytes). RUN: local skate2-server from 0d9c701 with the release key: the new probe signs in ("signed in
  as ProbeNew ... 2 hardware IDs"); main's protocol-19 probe is refused (code 1). Not run: a game (hidden or real) online on it.
- State: merged into CE main (fast-forward to 7e061d4f; main ctest 259 / 259), not pushed; release playtest on hold for the user's
  additions (2026-12-16). A protocol-20 build cannot join the CURRENT official server (19) until
  Wispp updates it, so release it when the server switches.

GITHUB MAIN 426b88fc MERGED (2026-12-16, CE main 128ae54a; user: "Pull them in"): Drifty's No Board Magnetism (Mods > Other) and
  Trick Packs (tricks .sce) + Impossibles converter. HANDOFF conflict only, both sides kept. Main-checkout ctest 259 / 259. GitHub
  release v.0.3.1 = build 280748 (the user, 2026-12-15): the next Discord notes start from 280748. Not in a playtest; not pushed.

PLAYTEST 280748 (2026-12-15, CE main 9d49bad4; asked by bug shi on the user's word "merge into main then tell main to rebuild
  playtest"): adds skate2-hud-popups (b9bf781e, CE New Mods, user: "Merge it") and manual-maps-online (9d49bad4, Rock Blocks
  (Manual) online; Planter Madness / Grinds of Destiny (Manual) removed) to 433026. Main-checkout ctest 259 / 259 at 9d49bad4 (the
  first compile of the removal); make_test_folder build 280748 (launcher pytest 276 passed); .sig valid (both exes match);
  hidden smoke exit 0, SHUTDOWN clean presented=600, validation_messages=0. Discord notes build-dist\discord-280748.md (since
  844859 = v.0.3.0); 433026's notes / .sig removed from build-dist (copies in the shared notes folder). Not pushed.

FOOTNOTES: OLDER ENTRIES, FULL TEXT IN GIT (newest first)
- IMPOSSIBLES TRICK PACK (2026-12-16) - f9362f96 L129-143; research/TRICK_MOD.md; GitHub 3d67e428 reverted it (the Impossibles
  converter stays off main), 1d21070e put Trick Packs back generic (no pack in the repo); merged into CE main 2026-12-16
- TRIM 2026-12-16: every entry below down to the 2026-11-29 trim's lines is from a18c5a79 (HANDOFF.md before this trim).
- HANDOFF_NEW_CAREER.md, the separate new-career / profile-setup handoff (Codex, 2026-11-01; CE has no story): removed in the
  2026-12-16 trim, full text `git show a18c5a79:HANDOFF_NEW_CAREER.md`; research/NEW_CAREER_PROFILE_SETUP.md
- MANUAL MAPS ONLINE (2026-12-15) - a18c5a79 L58-70; research/ONLINE.md
- PLAYTEST 433026 (2026-12-15) - a18c5a79 L72-79
- PLAYTEST 880260 (2026-12-15) - a18c5a79 L81-87
- MANUAL MAP SPOTS (2026-12-15) - a18c5a79 L89-97; research/PARTY_PLAY.md
- HOST OPTIONS ANYWHERE + COPY LOBBY CODE (2026-12-15) - a18c5a79 L98-105; research/ONLINE.md
- SKATE 2 HUD BIG-TRICK POPUPS (2026-12-15) - a18c5a79 L106-114; research/modding/HUD_STYLE.md
- SAVED SKATERS IN THE LAUNCHER (2026-12-15) - a18c5a79 L115-128; research/SKATER_SETUPS.md
- QUICK CHANGE (2026-12-15) - a18c5a79 L129-154
- RENDER VIDEO: NO FPS COUNTER / NOW-PLAYING CARD; THE REPLAYED TIMER NO LONGER SEE-THROUGH (2026-12-15) - a18c5a79 L156-163; research/DEMO_FILES.md
- ONLINE: A LOBBY MOVE OR A ROUND'S LOAD PULLS THE PLAYER OUT OF EDIT SKATER (2026-12-15) - a18c5a79 L165-175; research/ONLINE.md
- ROCK BLOCKS (2026-12-15) - a18c5a79 L177-189; research/PARTY_PLAY.md
- PLAYTEST 844859 (2026-12-14) - a18c5a79 L191-194
- SMOKEY'S CHALLENGES END AT THE TIMER, NO 2 S (2026-12-14) - a18c5a79 L196-206; research/PARTY_PLAY.md
- CFSS IMPORTER: A PAINTED FACE NO LONGER FAILS THE WHOLE IMPORT (2026-12-14) - a18c5a79 L208-218
- PLAYTEST 245557 (2026-12-14) - a18c5a79 L220-222
- EDIT SKATER: THE OTHER GENDER'S SKATER NO LONGER LOST; TWO SAVED-SKATER (2026-12-14) - a18c5a79 L224-250; research/CREATE_A_SKATER.md
- PERFORMANCE MODE: EDIT SKATER'S COLOURS ON THE PLAIN PATH, THE CHEAP WAY (2026-12-14) - a18c5a79 L251-264; research/PERFORMANCE.md
- LAUNCHER: IMPORT SEVERAL .SCE FILES; DROP THEM ON THE WINDOW WITH AN OVERLAY (2026-12-14) - a18c5a79 L266-277
- CFSS IMPORTER (2026-12-14) - a18c5a79 L278-308
- DEC14 FIXES: SKATE 2 ROUND NEVER ENDS; RANDOM MAP "SOMEWHERE THIS GAME DOES NOT HAVE"; BACKPACK CRASH (2026-12-14) - a18c5a79 L310-335
- PLAYTEST 875419 (2026-12-13) - a18c5a79 L337-339
- SKATE 2 DLC: SCHOOL AND PARKADE SPOT BATTLES HAD NO SCORING BOUNDARIES (2026-12-13) - a18c5a79 L341-356
- WATER SHADER OFF: THE SEA WHITE AFTER A MAP SWITCH; CLOTH AND PROPS AFTER A JUMP (2026-12-13) - a18c5a79 L358-380
- SPRAY, SPLASHES, TRACKS AND PRINTS IN THE REPLAY EDITOR (2026-12-14) - a18c5a79 L382-393; research/modding/WEATHER.md
- LIGHTNING IN REPLAYS: THE STRIKES FOLLOW THE TICK ON SCREEN TOO (2026-12-13) - a18c5a79 L395-405; research/modding/WEATHER.md
- NO OBJECT DROPPER IN PARTY PLAY (2026-12-13) - a18c5a79 L407-415
- NO BOARD MAGNETISM TOGGLE (2026-12-15) - a18c5a79 L432-443; research/MOUNT_STANCE.md
- SKATE 2 PLACES ONLINE: A TURN NEVER ENDED AFTER A BAIL (2026-12-15) - a18c5a79 L445-467; research/ONLINE.md
- ONLINE FREE ROAM TOGGLE: NO PLAY AREA IN ONLINE FREE SKATE (2026-12-14) - a18c5a79 L469-477; research/ONLINE.md
- ONLINE SPECTATING: LB + B WATCHES THE NEXT PLAYER (2026-12-14) - a18c5a79 L479-487; research/ONLINE.md
- NO INVISIBLE WALLS TOGGLE (2026-12-14) - a18c5a79 L489-507
- GRAPHICS OVERHAUL: GOD RAYS (2026-12-14) - a18c5a79 L509-519; research/modding/ATMOSPHERE.md
- GRAPHICS OVERHAUL: SUN RAYS (2026-12-14) - a18c5a79 L521-539; research/modding/ATMOSPHERE.md
- DLC: DANNY WAY'S HAWAIIAN DREAM DID NOT LOAD FOR SOME PLAYERS (?) - a18c5a79 L541-557
- WATER SHADER OFF: SAN VANELONA'S SEA DREW WHITE IN PLACES (2026-12-13) - a18c5a79 L559-569
- STRETCHED LIMBS (2026-12-13) - a18c5a79 L571-591
- SKATE 2 CHALLENGES: POINTS STOP AT THE END OF THE RUN TIMER (2026-12-13) - a18c5a79 L593-605
- GRIP: A GIF GRIP PLAYS FROM THE GAME'S START; UNLIMITED FREES A CUSTOM LOGO ON THE GRIP (2026-12-13) - a18c5a79 L607-621
- A DARK CATCH LANDED WITHOUT A FLICK-OUT OFTEN BAILED FULLY; NOW IT STUMBLES (2026-12-12) - a18c5a79 L623-637 (its exception replaced by the real cause, 2026-12-22 entry)
- LOAD DEMO OF ANOTHER MAP: A TRAVEL THERE AND ITS RECORDED FRAMES, NOT A FULL RELOAD AND A RE-RUN (2026-12-13) - a18c5a79 L639-654; research/DEMO_FILES.md
- WEATHER IN REPLAYS: THE DROPS, RIPPLES AND CLOUDS FOLLOW THE TICK ON SCREEN (2026-12-13) - a18c5a79 L655-669; research/modding/WEATHER.md
- TAS TOOLS: RIGHT-CLICK MENU WITH KEYS, NAMED MARKERS, SAVED INPUTS, RE-RUN OF THE WHOLE TAKE, CONTROLLER CAM, CTRL+SHIFT+X, AND THE BAR (?) - a18c5a79 L671-693; research/TAS.md
- F10 "SAVE YOUR LAST RUN" SAVED THE WRONG ROUND OF A SOLO PARTY PLAY: A ROUND GOING ON BEAT THE ONE THAT ENDED, LB + UP ATTEMPTS (?) - a18c5a79 L695-711; research/DEMO_FILES.md
- POP RECORDER FOR OTHER PLAYERS: THE TU3 TRACE MOD RECORDS THE PAD AS THE GAME READ IT, EVERY FRAME, THE CAMERA, AND KEEPS FULL (?) - a18c5a79 L712-742; research/SESSION_MARKER.md
- THE GAME FAST-FORWARDED WHEN A SLOW PC'S FRAME RATE ROSE: THE TICK LOOP OWED THE TIME PAST ITS 8 TICKS A FRAME; NOW DROPPED (?) - a18c5a79 L744-753; research/ONLINE_SPEED.md
- USER'S LIST 2026-12-12: DELETE PBS, GRIP GIF HELD STILL WHILE MOVED, LOOSER BOARD GRAPHIC LIMITS, SKATE 2 DLC ON THE CHALLENGE MAP, (2026-12-12) - a18c5a79 L755-784; research/modding/PB_LEADERBOARD.md
- CHAIN AND EARBUD WIRES WENT BUBBLY WHEN WIGGLED: A ROPE'S TUBE POINTS EACH HELD BEHIND THEIR OWN DRIVER PLANE; ROPES NOW MOVE BY (?) - a18c5a79 L786-800; research/CLOTH_HAIR.md
- SKATE 3 DLC FREE SKATES ONLINE: THE DLC WORLDS' FREE SKATE PLACES ARE ON THE ONLINE CHALLENGE MAP (2026-12-12) - a18c5a79 L802-821; research/ONLINE.md
- GRIPTAPE GIFS / VIDEOS PLAY (?) - a18c5a79 L823-835; research/CREATE_A_SKATER.md
- CHAT INVISIBLE WITH THE SKATE 2 HUD (?) - a18c5a79 L837-850; research/modding/HUD_STYLE.md
- SELECT RANDOM ON THE ONLINE CHALLENGE MAP (2026-12-12) - a18c5a79 L852-882; research/ONLINE.md
- DRIFTY'S GITHUB MAIN MERGED INTO CE MAIN (2026-12-12) - a18c5a79 L884-892; research/REPLAY_EDITOR.md
- PARTY PLAY SELECT RANDOM; FIRST PERSON BHOP ONLINE AS A T-POSE (2026-12-11) - a18c5a79 L894-915
- FOLIAGE: THE EARLY ALPHA TEST AND THE ALPHA-TESTED DEPTH PRE-PASS (?) - a18c5a79 L917-940; research/PERFORMANCE.md
- EDIT SKATER ITEM SWITCHES: ONE ~40 MS FRAME EACH, NOW THE SKATER'S PART OF THE UPLOAD ALONE, ONLY CHANGED TEXTURES UPLOADED, THE MAPS (?) - a18c5a79 L942-960; research/CREATE_A_SKATER.md
- PB LEADERBOARD: EVERY SCORE OF A PARTY PLAY / ONLINE SESSION, BEST FIRST, WITH THE RUNS' DEMOS, IN A SEE-THROUGH OVERLAY (2026-12-11) - a18c5a79 L962-1019; research/modding/PB_LEADERBOARD.md
- OLD SHADER CACHES ARE DELETED AT START-UP (2026-12-11) - a18c5a79 L1021-1028; docs/rendering/WORLD_MATERIALS.md
- ONLINE: SKATE 3'S DOWNTOWN NORTHWEST HAS A KEY OF ITS OWN (2026-12-11) - a18c5a79 L1030-1037; research/ONLINE.md
- PERFORMANCE PASS: THE WORLD SHADER'S UNUSED CODE OUT OF ITS REGISTERS (?) - a18c5a79 L1039-1058; research/PERFORMANCE.md
- REPLAY EDITOR IN ONLINE FREE SKATE (2026-12-11) - a18c5a79 L1060-1070; research/REPLAY_EDITOR.md
- SWAP SKATER / EDIT SKATER: THE SKATER BUILDER'S CACHES HAVE A MEMORY LIMIT (2026-12-11) - a18c5a79 L1072-1087; research/SKATER_SETUPS.md
- THE LIVING WORLD IS REMOVED: NO PEDS, TRAFFIC OR AI SKATERS IN THE OPEN WORLD (?) - a18c5a79 L1089-1116; research/LIVING_WORLD.md
- ONLINE PHYSICS: TU3'S NETWORK-GAME PHYSICS IN ONLINE GAMES AND PARTY PLAY, A TOGGLE IN MODS > OTHER; ANTI-ALIASING MOVED TO VIDEO (?) - a18c5a79 L1118-1141; research/ONLINE_PHYSICS.md
- SCORING BOXES TAKE THE HUD COLOUR (2026-12-11) - a18c5a79 L1143-1152; research/PARTY_PLAY.md
- GRAPHICS OVERHAUL: DEPTH OF FIELD AND MORE FOG SETTINGS (2026-12-11) - a18c5a79 L1154-1166; research/modding/ATMOSPHERE.md
- REPLAY EDITOR IN FREE PLAY AND ONLINE FREE ROAM (2026-12-11) - a18c5a79 L1168-1182; research/REPLAY_EDITOR.md
- PENCIL STACHE GOATEE: A NEW FACIAL HAIR STYLE FROM THE USER'S REFERENCE PHOTO (2026-12-11) - a18c5a79 L1184-1202; research/CREATE_A_SKATER.md
- SMOKEY'S CHALLENGES ONLINE: THE PACKS' SESSION SPOTS ARE ONLINE GAMES BETWEEN CE PLAYERS WITH THE SAME PACK (2026-12-10) - a18c5a79 L1204-1225; research/modding/CUSTOM_CHALLENGES.md
- SMOKEY'S CHALLENGES ARE SESSION SPOTS (2026-12-10) - a18c5a79 L1227-1243; research/modding/CUSTOM_CHALLENGES.md
- SKATE 1 MAP RAN UP TO ~100 FPS BELOW SKATE 2: THE FAR CITY IS SKATE 1'S OWN PROXY WORLD NOW (2026-12-10) - a18c5a79 L1245-1265; research/SKATE1_WORLD.md
- SKATE 1 CHALLENGE TITLES: "THE WALRUS" -> "The Walrus" (2026-12-10) - a18c5a79 L1267-1274
- CUSTOM PICTURES NO LONGER SMEAR ACROSS CLOTHES AT SHALLOW ANGLES OR SMALL SIZES (2026-12-10) - a18c5a79 L1276-1291; research/CREATE_A_SKATER.md
- BETTER PARTY PLAY'S SCORING BOXES IN ONLINE ROUNDS TOO (2026-12-10) - a18c5a79 L1292-1299; research/PARTY_PLAY.md
- SMOKEY'S CHALLENGES CLEAN-UP: NO ROUNDS, NO SKATE IT MAPS, NO SKATE 2 OFFICIAL SPOTS, THE SESSIONS AS SPOT BATTLES (2026-12-10) - a18c5a79 L1301-1315; research/modding/CUSTOM_CHALLENGES.md
- BEARD COLOUR OF ITS OWN; A HAIR COLOUR LEAVES BROWS AND BEARD ALONE (2026-12-10) - a18c5a79 L1317-1331; research/CREATE_A_SKATER.md
- PEDS / CARS: SKATE 1 / 2 MAPS RUN THEIR OWN PEDS AND TRAFFIC WITH THE LIVING WORLD OFF; MODS > OTHER > PEDS / CARS (2026-12-10) - a18c5a79 L1333-1345
- COLOURED GRIPTAPE KEEPS THE TAPE'S SCRATCHES (2026-12-10) - a18c5a79 L1347-1360; research/CREATE_A_SKATER.md
- CUSTOM PICTURES BETWEEN PLAYERS; GIF AND AV1 ON EVERY CUSTOM PICTURE (2026-12-10) - a18c5a79 L1362-1381; research/ONLINE.md
- SKATE 2 DLC FROM THE LAUNCHER'S PACKAGES (2026-12-10) - a18c5a79 L1383-1394; research/SKATE2_WORLD.md
- EDIT SKATER: THE OTHER GENDER'S OUTFIT IS KEPT BETWEEN RUNS (2026-12-10) - a18c5a79 L1396-1405; research/CREATE_A_SKATER.md
- SCORING: STATIONARY TAKE-OFF READS THE DAMPED COM VELOCITY (2026-12-10) - a18c5a79 L1407-1416; research/SCORING_1TO1.md
- SHADER SAFETY: LIBRARIES ON NVIDIA ONLY, A CRASH GUARD (2026-12-10) - a18c5a79 L1418-1428; research/PERFORMANCE.md
- DEMOS: RENAME DEMO AFTER A SAVE (2026-12-09) - a18c5a79 L1430-1440
- MOVABLE HUD: 16:9 HUD AREA (2026-12-09) - a18c5a79 L1442-1456; research/modding/MOVABLE_HUD.md
- LAUNCHER: SUPPORT US BUTTON (2026-12-09) - a18c5a79 L1458-1462
- LAUNCHER: THE .CEA PATCH RUNTIME REMOVED (2026-12-09) - a18c5a79 L1464-1483
- FIRST PUSH AFTER A MARKER RETURN WHILE ROLLING WAS UP TO 0.3 M/S FASTER (2026-12-09) - a18c5a79 L1485-1501; research/SESSION_MARKER.md
- 1-UP TIME LIMITS: A STALLED PLAYER, AN UNANSWERED HOLD (2026-12-09) - a18c5a79 L1503-1515; research/ONLINE.md
- RESOLUTION + RESOLUTION SCALE; WORLD SHADER SPLIT MEASURED (2026-12-09) - a18c5a79 L1517-1528; research/PERFORMANCE.md
- SKATE 2 DLC WORLDS AND CHALLENGES IN PARTY PLAY AND ONLINE (2026-12-09) - a18c5a79 L1530-1544; research/SKATE2_WORLD.md
- ONLINE: WHOLE-MAP FREE SKATES (2026-12-09) - a18c5a79 L1546-1560; research/ONLINE.md
- PERFORMANCE MODE HAIR: ONE ALPHA-TESTED PASS (2026-12-09) - a18c5a79 L1562-1569; research/PERFORMANCE.md
- CE BUGS 2026-12-09: GENDER SWITCH KEEPS THE BOARD, REMOTE WHEELS ROLL + FLOOR SHADE, EDIT SKATER TURNS EVERYWHERE, PRESET COLOURS DON'T (2026-12-09) - a18c5a79 L1571-1609; research/CREATE_A_SKATER.md
- WEATHER: CHEAPER RAIN, SNOW AND CLOUDY (2026-12-09) - a18c5a79 L1611-1624; research/modding/WEATHER.md
- WEATHER: THE WHEELS, TRUCKS AND SHOES ARE BURIED IN DEEP SNOW'S LAYER (2026-12-09) - a18c5a79 L1626-1641; research/modding/WEATHER.md
- ONLINE CHALLENGE MAP: A GAME FILTER, CUSTOM MAPS IN THEIR TYPES' LISTS, A WHOLE-MAP FREE SKATE A CUSTOM MAP (2026-12-09) - a18c5a79 L1643-1660; research/ONLINE.md
- SKATE 1 + SKATE 2 PEDS AND TRAFFIC ON THEIR OWN MAPS (2026-12-07) - a18c5a79 L1662-1685; research/LIVING_WORLD.md
- MODS LIST UI OVERHAUL: CARDS WITH THE LAUNCHER'S ICONS, AN ICON GRID ON Y, THE MOUSE (2026-12-08) - a18c5a79 L1687-1718
- GRAPHICS OVERHAUL: STREET LAMPS NO LONGER SHADED IN DAYLIGHT (2026-12-09) - a18c5a79 L1720-1737; research/PERFORMANCE.md
- SCHIZO SHXSTA: THE SHXSTA CHEAT RANDOMISES BOARD FLIPS AND SHOWS A LABEL OVER THE HEAD (2026-12-09) - a18c5a79 L1739-1751; research/CHEAT_CODES.md
- OBJECT DROPPER DOES NOT PAUSE TIME: THE SKATE.PARK EDITOR TICKS THE GAME TOO (2026-12-09) - a18c5a79 L1753-1767; research/OBJECT_DROPPER.md; open: the kept skater still collides while unspawned (a piece placed on his spot, a prop dropped on him); his sounds
- SKATE OUT OF BOUNDS TOGGLE (2026-12-09) - a18c5a79 L1769-1777
- BACK FOOT NO LONGER FLOATS ON BANKS (2026-12-08) - a18c5a79 L1779-1790; research/FOOT_FLOAT.md
- CHRISTMAS DECORATIONS: TREES, HANGING LIGHTS AND CHRISTMAS.SCE (2026-12-05) - a18c5a79 L1792-1817; research/modding/CHRISTMAS.md
- PARTY PLAY SKATE 2 SPOTS: THEIR OWN MARKERS (2026-12-08) - a18c5a79 L1819-1829; research/PARTY_PLAY.md
- FIRST PERSON BHOP: A FUN MOD AS A PLUGIN (2026-12-08) - a18c5a79 L1831-1864; research/modding/PLUGINS.md
- LAUNCHER: THE COSMETIC BUILDER NO LONGER CLOSES THE LAUNCHER; ANY UNEXPECTED ERROR IS LOGGED AND SHOWN (2026-12-08) - a18c5a79 L1866-1883
- PARTY PLAY 1-UP: "PRESS A TO START" NOW WORKS (2026-12-08) - a18c5a79 L1885-1896; research/PARTY_PLAY.md
- WEATHER: AFTER RAIN IS A CLEAR SKY OVER DRIED GROUND WITH PUDDLES LEFT, ITS OWN WETNESS SLIDER (2026-12-08) - a18c5a79 L1898-1918; research/modding/WEATHER.md
- RAM: THE 10 GB WAS THE MAP SHADER'S DRIVER COMPILES AND THE CHALLENGE VAULTS' SCHEMA COPIES (2026-12-08) - a18c5a79 L1920-1934; research/PERFORMANCE.md
- SKATE 2 TRUCKER CAPS: OPTION 3 (2026-12-08) - a18c5a79 L1936-1945; research/CREATE_A_SKATER.md
- FULL CHARACTERS: A WHOLE SKATER FROM A GLB, ITS OWN SKELETON, BODY MODS > CHARACTERS, STREAMED ONLINE (2026-12-08) - a18c5a79 L1947-1967; research/FULL_CHARACTERS.md
- CUSTOM CHALLENGES + SMOKEY'S CHALLENGES PACK (2026-12-09) - a18c5a79 L1969-1983; research/modding/CUSTOM_CHALLENGES.md
- HUD STYLE MOD (2026-12-09) - a18c5a79 L1985-2002; research/modding/HUD_STYLE.md
- CUSTOM FONT MOD (2026-12-08) - a18c5a79 L2004-2016; research/modding/CUSTOM_FONT.md
- EVERY SPOT BATTLE RUN GETS ITS 2 S, THE LAST ONE TOO (2026-12-07) - a18c5a79 L2018-2027; research/PARTY_PLAY.md
- MUSIC DISPLAY: LONG LINES END IN "...", AND THE CARD AND THE MEDIA QUICK MENU TAKE HUD COLOURS (2026-12-08) - a18c5a79 L2029-2041; research/SOUND_PROGRESS.md
- LAUNCHER AUTO-UPDATER FROM GITHUB RELEASES, SIGNED (2026-12-08) - a18c5a79 L2043-2068; docs/TEST_FOLDER.md
- BETTER PARTY PLAY: SCORING BOXES ON / OFF (2026-12-07) - a18c5a79 L2070-2080; research/PARTY_PLAY.md
- ONLINE: THE MARKER SETS ITSELF IN THE LOBBY (2026-12-08) - a18c5a79 L2082-2095; research/ONLINE.md
- ONLINE: LOBBY CODES, SESSION LIST (2026-12-08) - a18c5a79 L2097-2106; research/ONLINE.md
- ONLINE: SKATE SCHOOL AND SKATE 1'S SAN VAN AS FREE SKATE LOCATIONS (2026-12-07) - a18c5a79 L2108-2118; research/ONLINE.md
- CLOTH WIGGLE ON THE GAME TICK (2026-12-07) - a18c5a79 L2120-2129; research/CLOTH_HAIR.md
- PLAYER LIST: NO OVERLAP AFTER KICK / MAKE HOST / SPECTATE (2026-12-07) - a18c5a79 L2131-2140
- MOVABLE HUD: THE MUSIC DISPLAY MOVES TOO (2026-12-07) - a18c5a79 L2142-2151; research/modding/MOVABLE_HUD.md
- THE HELD BOARD'S TRUCKS NO LONGER LEAN IN EDIT SKATER (2026-12-07) - a18c5a79 L2153-2159; research/CREATE_A_SKATER.md
- ONLINE 1-UP: THE SCORE BAR SHOWS THE SCORE TO BEAT AT EACH RUN (2026-12-07) - a18c5a79 L2161-2174; research/ONLINE.md
- RENDERED CLIPS LOAD THE WORLD'S DETAIL AROUND THE CAMERA (2026-12-07) - a18c5a79 L2176-2184; research/DEMO_FILES.md
- ONLINE KICK WORKS AGAIN: THE PLAYER LIST'S KICK CONFIRMATION IS NO / YES (2026-12-07) - a18c5a79 L2186-2197
- A CONTROLLER LOST ON A BAD CONNECTION COMES BACK WITHOUT A REPLUG (2026-12-07) - a18c5a79 L2199-2211; research/RPCS3_PAD_HANDLERS.md
- SWAP SKATER HOVER CRASH (2026-12-07) - a18c5a79 L2213-2229; research/PERFORMANCE.md
- ONLINE NAME COLOUR BOXES (2026-12-07) - a18c5a79 L2231-2243; docs/MODDING.md
- CAMERAMAN IS BACK: GAME SETTINGS > CAMERAMAN DRAWS THE FISHEYE LENS IN PLAY (2026-12-07) - a18c5a79 L2245-2261
- THE END OF A RUN LASTS TWO REAL SECONDS WITH ONLINE SPEED ON; RETAIL CHECK: THE TIMERS COUNT TICKS (2026-12-07) - a18c5a79 L2263-2283; research/PARTY_PLAY.md
- ONLINE 1-UP: A PLAYER WHO JOINS A 1-UP IN PLAY IS TAKEN IN (2026-12-07) - a18c5a79 L2285-2312; research/ONLINE.md
- MOVABLE HUD (2026-12-07) - a18c5a79 L2314-2329; research/modding/MOVABLE_HUD.md
- DEERMAN BALACLAVA: A PROP, NO MORE CRASH (2026-12-07) - a18c5a79 L2331-2341; research/CREATE_A_SKATER.md
- GESTURES DURING THE 3-2-1 (2026-12-07) - a18c5a79 L2343-2350; research/PARTY_PLAY.md
- ONLINE 1-UP: A LAGGING PLAYER NO LONGER HOLDS YOUR TURN; PARTY PLAY'S 3-2-1 AFTER A RESET (2026-12-07) - a18c5a79 L2352-2391; research/ONLINE.md
- RENDER VIDEO NO LONGER ENDS STUCK (2026-12-06) - a18c5a79 L2393-2411; research/DEMO_FILES.md
- EDIT SKATER: A ON THE CIGARETTE'S SMOKE ROW CONFIRMS (2026-12-06) - a18c5a79 L2413-2421; research/CREATE_A_SKATER.md
- ONLINE PROTOCOL 19 (2026-12-06) - a18c5a79 L2423-2443
- CIGARETTE SMOKE: HALF SIZE, A SMOKE ROW IN EDIT SKATER (2026-12-06) - a18c5a79 L2445-2453; research/CREATE_A_SKATER.md
- GRIPTAPE COLOUR AND GRAPHIC IN EDIT SKATER (2026-12-07) - a18c5a79 L2455-2468; research/CREATE_A_SKATER.md
- EYEBROW COLOUR PICKER AND 24 MORE FACIAL HAIR STYLES (2026-12-07) - a18c5a79 L2470-2483; research/CREATE_A_SKATER.md
- ONLINE RELEASE 0.3.7 ON ITEM-STREAMING (2026-12-06) - a18c5a79 L2485-2492; research/ONLINE.md
- ITEM-STREAMING BROUGHT UP TO CE MAIN, READY TO MERGE CLEANLY (2026-12-06) - a18c5a79 L2494-2505; research/ONLINE.md
- COSMETIC KIT: A BLENDER ADD-ON TO MAKE CUSTOM COSMETICS (2026-12-06) - a18c5a79 L2507-2522; docs/COSMETIC_KIT.md
- HUD COLOURS: ONLINE / REPLAY / HALL OF MEAT ART + HEX CODES (2026-12-06) - a18c5a79 L2524-2536; research/BUGFIX_NOV30.md
- THE ONLINE JOIN FREEZE: ANOTHER PLAYER'S SKATER NO LONGER RE-UPLOADS THE MAP (2026-12-06) - a18c5a79 L2538-2559; research/ONLINE.md
- ONLINE REVERT MAPS ARE COMMUNITY EDITION ONLY (2026-12-06) - a18c5a79 L2561-2582; research/ONLINE.md
- DEMOS KEEP WHAT THEY WERE RECORDED IN (?) - a18c5a79 L2584-2608; research/DEMO_FILES.md
- ONLINE RUNS PLAY BACK: A ROUND'S HOLD, TELEPORTS, LIMIT, SET AND PLAY AREA ARE IN THE DEMO; RENDER PROGRESS ENDS (2026-12-06) - a18c5a79 L2610-2639; research/DEMO_FILES.md
- ONLINE: OTHER PLAYERS MOVE ON THIS GAME'S FRAME CLOCK, THE FRAMES CARRY THE TICK'S CAMERA (2026-12-05) - a18c5a79 L2641-2703; research/ONLINE.md
- CIGARETTE SMOKE (2026-12-06) - a18c5a79 L2705-2714; research/CREATE_A_SKATER.md
- ITEM-STREAMING TAKEN BACK OUT OF CE MAIN (2026-12-06) - a18c5a79 L2716-2726
- DISCORD STATUS: COMMUNITY EDITION NAME AND ICON, "IN THE LAUNCHER" (2026-12-06) - a18c5a79 L2728-2739
- WEATHER: FOOTPRINTS FROM THE GAME'S FEET, SPLASHES OFF THE FEET, AFTER RAIN (2026-12-06) - a18c5a79 L2741-2754
- A FAULTING JOYSTICK DRIVER NO LONGER KILLS THE LAUNCHER (2026-12-05) - a18c5a79 L2756-2770
- PARTY PLAY SESSION SPOTS FOR SKATE 2, TU3'S END-OF-TURN 2 S, BETTER PARTY PLAY SWITCHES (2026-12-05) - a18c5a79 L2772-2781; research/PARTY_PLAY.md
- DJ MUSIC FOLLOWS THE SCORE MULTIPLIER (2026-12-05) - a18c5a79 L2783-2792; research/SOUND_PROGRESS.md
- PARTY PLAY MAP = THE ONLINE CHALLENGE MAP'S VERSUS TAB (2026-12-05) - a18c5a79 L2794-2803; research/PARTY_PLAY.md
- OLD CONFIG.INI'S ONLINE SPEED REWRITTEN AS 2.5 (2026-12-05) - a18c5a79 L2805-2818
- INPUT DELAY IN GAME SETTINGS > MODS > OTHER (2026-12-05) - a18c5a79 L2820-2834
- ONLINE SPEED = THE SKATE 2 PORT'S 2.5% (2026-12-05) - a18c5a79 L2836-2846; research/ONLINE_SPEED.md
- CUSTOM ITEMS BETWEEN PLAYERS ONLINE (2026-12-05) - a18c5a79 L2848-2872; research/ONLINE.md
- WEATHER: SNOW, RAIN AND THUNDERSTORMS (2026-12-04) - a18c5a79 L2874-2916; research/modding/WEATHER.md
- GIVER FEST'S SLAB (2026-12-05) - a18c5a79 L2918-2939; research/WORLD_MATERIALS_DECAL2.md
- PARTY PLAY: RETAIL OPTION ARROWS; SKATE 2'S ONLINE GAMES PLAYABLE IN PARTY PLAY (2026-12-04) - a18c5a79 L2941-2966; research/PARTY_PLAY.md
- SPOT BATTLES: A ONE-TRICK SPOT BANKS THE TRICK AT ITS LANDING (2026-12-04) - a18c5a79 L2968-2988; research/SCORING_1TO1.md
- SCORING: THE HUD SHOWS THE MULTIPLIED COMBO; ONE CLEAN GRADE (2026-12-04) - a18c5a79 L2989-3007; research/SCORE_PARITY_CLIPS.md
- CUSTOM SKIES READ DWAA / DWAB .EXR FILES, AND SAY ON SCREEN WHEN A SKY CAN'T LOAD (2026-12-04) - a18c5a79 L3009-3021; research/modding/SKY_FILES.md
- INFINITE ROUNDS FOR EVERY SPOT BATTLE ONLINE (2026-12-04) - a18c5a79 L3023-3045; research/ONLINE.md
- CUSTOM MAP TITLES: THE LISTS READ THE MAP AS SAVED (2026-12-04) - a18c5a79 L3047-3069; research/CUSTOM_MAPS.md; open: two maps of one stem still share challenge ids (cm_map_...), results file and online map name; Blender's expor
- ONLINE CHALLENGE MAP: RETAIL'S LOOK, NEW SAN VAN AND SAN VAN PARTS, SKATE 1 SPOT BATTLES ONLINE (2026-12-04) - a18c5a79 L3070-3086; research/ONLINE.md
- PARTY PLAY START UI: THE CHALLENGE MAP PICK AND ONE SETTINGS PAGE (2026-12-04) - a18c5a79 L3088-3109; research/PARTY_PLAY.md
- CE PROPS: HEADPHONES, EARBUDS, A WALLET CHAIN, GLOVES AND PIERCINGS FOR BOTH GENDERS (2026-12-04) - a18c5a79 L3111-3139; research/modding/CUSTOM_COSMETICS.md
- GLOW CARDS FROZE THE GAME (2026-12-04) - a18c5a79 L3141-3152; research/PERFORMANCE.md
- BETTER PARTY PLAY: PLAYER NAMES (2026-12-03) - a18c5a79 L3154-3163; research/PARTY_PLAY.md
- TAS PLAYBACK: A PICTURE FOR EVERY TICK (2026-12-04) - a18c5a79 L3165-3179
- OBJECT DROPPER / PARK EDITOR: THE WORLD TICKS, NO PLACE HITCH, SET OBJECT TO MARKER, RESET PROPS (2026-12-04) - a18c5a79 L3181-3209; research/OBJECT_DROPPER.md
- VARI FIX: THE FLIP BEFORE A QUICK DARK CATCH NOW SCORES (2026-12-04) - a18c5a79 L3211-3223; research/SCORE_PARITY_CLIPS.md
- DEMOS VERIFY FROM THEIR REAL START SPOT (2026-12-03) - a18c5a79 L3225-3238; research/DEMO_FILES.md
- TAS TRIM + RE-RUNS THAT DO NOT LOOK STUCK (2026-12-03) - a18c5a79 L3240-3251
- TAS EDITOR BESIDE THE GAME / POPPED OUT (2026-12-03) - a18c5a79 L3253-3267
- TAS SCRUBBING WITHOUT A LOAD (2026-12-03) - a18c5a79 L3269-3278; research/TAS.md
- GRAPHICS CARDS WITH SMALL TEXTURE LIMITS (2026-12-03) - a18c5a79 L3280-3292; research/TEXTURE_LIMITS.md
- TAS PAGE CLOSE + THE MOUSE OVER HOST SCREENS (2026-12-03) - a18c5a79 L3294-3305
- SWAP SKATER KEEPS STACKED RINGS / NECKLACES / TATTOOS (2026-12-03) - a18c5a79 L3307-3321; research/SKATER_SETUPS.md
- COMMUNITY EDITION: SKATE 3 CPP SPAWN FIXES PULLED IN (2026-12-03) - a18c5a79 L3323-3364; research/SPAWN_FIXES.md
- LIGHTING FIXES: SKATE 1 / 2 DYNAMIC LIGHTING + ONE SAN VAN LIST (2026-12-04) - a18c5a79 L3421-3440; research/SKATE1_WORLD.md
- EVERYTHING MERGED + PLAYTEST (2026-12-03) - a18c5a79 L3442-3463
- REALISTIC MOD: SKATER XL-STYLE PHYSICS SLIDERS, MANUAL CATCH, FLICK-SPEED TRICKS (2026-12-03) - a18c5a79 L3465-3542; docs/MODDING.md
- TAS TOOLS MOD: SEALED CORE, TAS RUNS, GRAPH EDITOR, PARTY PLAY (2026-12-03) - a18c5a79 L3544-3577; docs/TAS.md
- WATER SHADER OFF + DEBUG CAMERA WITHOUT THE MOD (2026-12-03) - a18c5a79 L3579-3600; research/WATER.md
- PAINTED LIGHTS PACKED IN SKATE 3.EXE + NO SESSION MARKER IN CHALLENGES (2026-12-02) - a18c5a79 L3602-3617
- PLAYTEST SHIPS DRIFTY'S PAINTED LIGHTS (2026-12-02) - a18c5a79 L3619-3627
- EDIT SKATER: SEVERAL TATTOOS, CUSTOM TATTOOS (?) - a18c5a79 L3629-3644; research/CREATE_A_SKATER.md
- EDIT SKATER: MIKE'S BACKPACK DRAWN AS CLOTH AND FITTED, PROP ALIASES + ITEM CODES (?) - a18c5a79 L3646-3668; research/CREATE_A_SKATER.md
- REPLAY EDITOR REWORK: KEYFRAMES, MOUSE + KEYBOARD, CAMERAS, FX PACKS, EXPORT (2026-11-30) - a18c5a79 L3670-3760; research/REPLAY_STUDIO.md
- DLC LINK: EVERY DLC CAREER CHALLENGE OPEN, PARTY PLAY DLC LISTS CLEANED (2026-12-02) - a18c5a79 L3762-3777; research/WORLDS.md
- PARTY PLAY: 1 S SPAWN HOLD AFTER A ROUND RESET (2026-12-01) - a18c5a79 L3779-3782
- COMMUNITY EDITION: SKATE 2 + SKATE 1 ITEMS IN EDIT SKATER, AND THE Y FILTER (2026-11-30) - a18c5a79 L3784-3908; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: EDIT SKATER LIGHT, NO STORY, MAX BOARD SALES, NO IMPORT SKATER (2026-12-02) - a18c5a79 L3909-3950; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: PICTURES WITHOUT THE GRAPHICS OVERHAUL, FEMALE PREVIEWS, CLOSING NEVER HANGS, NO STUCK SOUNDS AFTER A MAP SWITCH (2026-12-01) - a18c5a79 L3952-3996; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: VSYNC SWITCH IN MODS > OTHER + NO LAUNCHER SETUP WIZARD (2026-12-01) - a18c5a79 L3998-4015
- COMMUNITY EDITION: CHALLENGE STARTS SET THE MARKER + CONFIRMATIONS ACT AT ONCE (2026-12-01) - a18c5a79 L4017-4030; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: SKATE 1 LIGHT RAMP + WRAPPED DECALS (2026-12-01) - a18c5a79 L4032-4045; research/SKATE1_WORLD.md
- CLEAN BONUS IN THE ACTIVE HUD NUMBER (2026-12-01) - a18c5a79 L4046-4058; research/SCORE_PARITY_CLIPS.md
- SCORE PARITY VS RETAIL COMP CLIPS (2026-12-01) - a18c5a79 L4060-4105; research/SCORE_PARITY_CLIPS.md; open: flick-out board ~4-7 deg off after board-flipped dark catches is now mostly inside the clean window but the ca
- GLOW CARDS ADDITIVE (2026-11-30) - a18c5a79 L4107-4115
- SKATE 1 BILLBOARDS: RETAIL DECAL PULL (2026-11-30) - a18c5a79 L4117-4127
- DYNAMIC LIGHTING AT NIGHT NO LONGER WASHED OUT IN SAN VANELONA (2026-11-30) - a18c5a79 L4129-4140
- LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30) - a18c5a79 L4142-4151; research/modding/NEON_SIGNS.md
- COMMUNITY EDITION: BUG FIXES OF 2026-11-30 (2026-11-30) - a18c5a79 L4153-4222; research/BUGFIX_NOV30.md
- COMMUNITY EDITION: MERGE OF DRIFTY'S GPU-LOAD WORK (2026-11-30) - a18c5a79 L4224-4245; research/PERFORMANCE.md
- COMMUNITY EDITION: PERFORMANCE MODE (2026-11-30) - a18c5a79 L4247-4265; research/PERFORMANCE.md; open: University short of 1,500 (alpha-tested trees' overdraw); the sky program holds the world variant at ~112 regi
- COMMUNITY EDITION: THE OCEAN: A SEA SHADER FOR THE HARBOURS (2026-11-30) - a18c5a79 L4267-4284; research/WATER.md; open: the skater is not reflected; night not looked at; the presets' costs not measured in a clean A/B. Committed on
- COMMUNITY EDITION: GPU LOAD: FRAME FEATURE VARIANTS OF THE MAP PIPELINES (2026-11-30) - a18c5a79 L4286-4300; research/PERFORMANCE.md; open: the overhaul's own costs when on (lamps ~0.5 ms, Dynamic Lighting + heavy fog ~0.5 ms, water planar reflection
- LANTERN GLOW CARDS DRAWN WITHOUT THEIR BLACK SQUARE (2026-11-30) - a18c5a79 L4301-4310; research/modding/NEON_SIGNS.md
- NEON SIGNS KEEP THEIR BRIGHTNESS AT NIGHT (2026-11-30) - a18c5a79 L4312-4340; docs/rendering/ATTRIBULATOR_MATERIALS.md
- UNIVERSITY LAMPS REMOVED + GLOW PAINTER LAMP BULBS (2026-11-30) - a18c5a79 L4342-4362; research/modding/STREET_LAMPS.md
- COMMUNITY EDITION: SKATER XL GRIND SPLINES: TOO LOW, NO COLLISION UNDER (2026-11-29) - a18c5a79 L4364-4387; research/SKATERXL_MAPS.md
- COMMUNITY EDITION: EDIT SKATER: MULTI-SELECT RINGS AND NECKLACES (2026-11-29) - a18c5a79 L4389-4408; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: CUSTOM COSMETICS MESHES: FEMALE CLOTHING, MESH WEAR STYLES, SKIRT WITH SHORTS AND CLOTH, BARE SKIN TIED TO THE (?) - a18c5a79 L4410-4410
- NECK, CE_WOMEN MOD (2026-11-29) - a18c5a79 L4411-4436; docs/MODDING.md; open: one skin triangle up to 2.8 mm through both off-shoulders' chest in the pose (research CUSTOM_COSMETICS.md "Ch
- COMMUNITY EDITION: SKATE 2 MAP: SKATE 2'S COLOUR GRADE + TERRAIN + SUN + FOG / SKY (2026-11-29) - a18c5a79 L4438-4497; research/SKATE2_WORLD.md; open: Skate 2's PostFX auto exposure + eExposure / bloom layers (retail is brighter; the port's concrete has a purpl
- COMMUNITY EDITION: SKATE 1 (2026-11-29) - a18c5a79 L4499-4605; research/SKATE1_WORLD.md
- COMMUNITY EDITION: BUG TESTING ROUND 2 (2026-11-28) - a18c5a79 L4607-4724; research/ONLINE.md
- COMMUNITY EDITION: GENERIC BUG TESTING - TO DO NEXT (2026-11-27) - a18c5a79 L4726-4781; research/AUDIO_CORE_PORT.md; open: no stuck wind reproduced (a fast ride + stepping off, an 80 m drop: SKATE3_SOS_TRACE / --audio-out wav); the w
- LAUNCHER PLAY TIME, NO "THE CITY IS YOURS" (2026-11-29) - a18c5a79 L4783-4798
- COMMUNITY EDITION: EDIT SKATER: UNDERSHIRT PICKER FOR OPEN JACKETS, TAKE A TOP OFF (2026-11-29) - a18c5a79 L4800-4850; research/CREATE_A_SKATER.md
- COMMUNITY EDITION: CHEAT CODE ONION: EVERY HAT 5X BIGGER (2026-11-29) - a18c5a79 L4852-4861
- COMMUNITY EDITION: CUSTOM MAPS DRAWN FAST: NEAREST FIRST, LEVELS OF DETAIL, MAP PICTURE CAMERA (2026-11-29) - a18c5a79 L4863-4883; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: NO BIG-AIR SLOW MOTION (2026-11-29) - a18c5a79 L4885-4893; research/PARTY_PLAY.md
- COMMUNITY EDITION: LAUNCHER: COSMETIC BUILDER FITS THE WINDOW (2026-11-29) - a18c5a79 L4895-4910
- COMMUNITY EDITION: SKATER XL MAPS: ONLY THE LINKED FOLDERS (2026-11-29) - a18c5a79 L4912-4920; docs/CUSTOM_MAPS.md
- COMMUNITY EDITION: MAP PACKS (2026-11-28) - a18c5a79 L4922-4950; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: SKATE 3.EXE ICON (2026-11-28) - a18c5a79 L4952-4959
- COMMUNITY EDITION: BLENDER LIGHTS: AREA SHAPES, POWER, NIGHT ONLY (2026-11-28) - a18c5a79 L4961-4986; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: BLENDER CHALLENGES: SESSION SPOTS + TURN TIMES (2026-11-28) - a18c5a79 L4988-5006; research/CUSTOM_MAPS.md
- COMMUNITY EDITION: LAUNCHER CLEANUP (2026-11-28) - a18c5a79 L5008-5047
- COMMUNITY EDITION: EDIT SKATER / COSMETICS WORK OF 2026-11-28: WEAR STYLES, HEX COLOURS, SLIDERS, EVERY ITEM RECOLOURABLE, MOUSE LOCK (2026-11-28) - a18c5a79 L5049-5096; research/modding/CUSTOM_COSMETICS.md
- COMMUNITY EDITION: DEBUG CAMERA TOGGLE ON D-PAD LEFT + RS (2026-11-28) - a18c5a79 L5098-5104; research/modding/STREET_LAMPS.md
- COMMUNITY EDITION: ONLINE FIXES + CUSTOM CHALLENGES ONLINE (2026-11-27) - a18c5a79 L5106-5175; research/ONLINE.md
- COMMUNITY EDITION: COSMETIC BUILDER (2026-11-26) - a18c5a79 L5177-5235; research/modding/CUSTOM_COSMETICS.md
- COMMUNITY EDITION: SKATE 3 CPP SYNC, PARTY PLAY WITHOUT MULTIPLIER, TWO-EXE GAME FOLDER (2026-11-26) - a18c5a79 L5237-5266; docs/TEST_FOLDER.md
- LIVE AREAS LIST (as of 2026-11-30) - a18c5a79 L3384-3418
Format: title (date) - commit and line range of HANDOFF.md at that commit; research / docs path; "open:" = something left when it was written.
Example: `git show 8c13399c:HANDOFF.md | sed -n '87,98p'` prints the PLAYSTATION BUTTON PICTURES entry.
- PLAYSTATION BUTTON PICTURES BUILT INTO THE GAME (2026-11-28) - 8c13399c L87-98; research/BUTTON_PROMPTS.md
- SKATER XL MAPS, READ IN PLACE (the Skater XL part; terrain, search, lightmaps, AO, load time) (2026-11-25) - 8c13399c L310-422; research/SKATERXL_MAPS.md, docs/CUSTOM_MAPS.md; open: slow LZMA / huge-collision maps, city-map texture memory, grinds not tried by hand (L409-411)
- CUSTOM COSMETICS (2026-11-26) - 8c13399c L468-494; research/modding/CUSTOM_COSMETICS.md, docs/MODDING.md
- MEDIA CONTROLS MOD (2026-11-26) - 8c13399c L496-515; research/modding/MEDIA_CONTROLS.md, docs/MODDING.md
- NEON INDICATORS (2026-11-24) - 8c13399c L517-535; research/modding/NEON_INDICATORS.md
- DEMO FILES VERSION 2, IN PROGRESS (2026-11-24) - 8c13399c L537-594; research/COMMUNITY_EDITION_SESSION.md, research/DEMO_FILES.md; open: F9/F10 rebinding in the launcher, take speed/colour in renders, presentation track, controller cam place/size (L592-594)
- DEMO FILES (2026-11-24) - 8c13399c L596-628; research/DEMO_FILES.md, docs/DEMOS.md
- THE LAUNCHER IS IN THE REPO; ONE COMMAND MAKES THE TESTING FOLDER (2026-11-23) - 8c13399c L630-652; docs/TEST_FOLDER.md
- EDIT SKATERS > SWAP SKATER, SAVED SKATER SETUPS (2026-11-23) - 8c13399c L654-667; research/SKATER_SETUPS.md
- SKATE 2 MAP CHALLENGES ONLINE WORK WITH SKATE 2 RUST PLAYERS (2026-11-23) - 8c13399c L669-682; research/SKATE2_WORLD.md
- ONLINE MERGED IN, ONE BRANCH (2026-11-23) - 8c13399c L684-706; research/ONLINE.md, research/SKATE2_WORLD.md
- BUTTON PROMPTS FOLLOW THE PAD, PLAYSTATION PICTURES FROM THE PS3 COPY (2026-11-23) - 8c13399c L708-728; research/BUTTON_PROMPTS.md
- CUSTOM MAPS FROM .BLEND FILES (2026-11-23) - 8c13399c L730-761; research/CUSTOM_MAPS.md
- UPSTREAM MAIN MERGED, THE MODS ARE BUILT IN (2026-11-23) - 8c13399c L763-801; docs/MODDING.md
- PLAYTEST BUG PASS bugfix-nov20b, round 7 (2026-11-26) - 8c13399c L803-812; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 6 (2026-11-25) - 8c13399c L814-823; research/BUGFIX_NOV20B.md
- CAREER-STORY MERGED INTO MAIN c295dda6 (2026-11-26) - 8c13399c L825-836; research/CAREER_STORY.md
- PLAYTEST 684194 = MAIN 0a5dec67 (2026-11-24) - 8c13399c L838-854
- MAIN PUSHED TO GITHUB (2026-11-23) - 8c13399c L856-860
- BUGFIX-NOV20B ROUNDS 4-5 MERGED INTO MAIN f49a9cb3 (2026-11-23) - 8c13399c L862-869
- PLAYTEST BUG PASS bugfix-nov20b, round 5 (2026-11-23) - 8c13399c L871-888; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b, round 4 (2026-11-23) - 8c13399c L890-897; research/LIVING_WORLD.md
- MAIN PUSHED TO GITHUB (2026-11-22) - 8c13399c L899-905
- NATE POP MERGED INTO MAIN (2026-11-22) - 8c13399c L907-923; research/NATE_POP_TIMING.md
- NATE POP / TOMAHAWK POP: TIMING AND HEIGHT (2026-11-22) - 8c13399c L925-1048; research/NATE_POP_TIMING.md
- NATE POP ROUND 2 (2026-11-22) - 8c13399c L1050-1112; research/NATE_POP_TIMING.md
- BUGFIX-NOV20B ROUND 3 MERGED INTO MAIN b512c310 (2026-11-22) - 8c13399c L1114-1121
- PLAYTEST BUG PASS bugfix-nov20b, round 3 (2026-11-21) - 8c13399c L1123-1143; research/BUGFIX_NOV20B.md
- CAREER-STORY PHOTO RESULT + KILL IT CARD + STAMP TIMER MERGED INTO MAIN c3735724 (2026-11-21) - 8c13399c L1145-1155; research/CAREER_STORY.md
- ONLINE: MAIN MERGED IN AGAIN (2026-11-21) - 8c13399c L1157-1165
- ONLINE: MAIN MERGED IN (2026-11-18) - 8c13399c L1167-1175
- SKATE 2 WORLD + THE ONLINE CHALLENGE MAP'S SKATE 2 TAB (2026-11-17) - 8c13399c L1177-1201; research/SKATE2_WORLD.md
- ONLINE: OTHER PLAYERS' SOUND, SCORE BAR, DROPPER, NO AUTO START (2026-11-17) - 8c13399c L1202-1211; research/ONLINE.md
- ONLINE DEATH RACE, WORK IN PROGRESS (2026-11-17) - 8c13399c L1213-1226; research/ONLINE.md; the Skate 2-graph race only (TU3's own races: top entry 2026-12-21); open: offered only with --online-skate2 ...race; no race finished in any run
- ONLINE: OTHER PLAYERS' OWN SKATERS + EDIT SKATER (2026-11-17) - 8c13399c L1227-1251; research/ONLINE.md
- ONLINE: SPAWN STANCE + LEAVE CHALLENGE (2026-11-16) - 8c13399c L1253-1262; research/ONLINE.md
- ONLINE TEXT CHAT + THE EVENT LOG (2026-11-16) - 8c13399c L1264-1275; research/ONLINE.md
- ONLINE AFTER THE USER'S EVENING PLAY (2026-11-16) - 8c13399c L1277-1291; research/ONLINE.md
- ONLINE ROUNDS: THE GAME'S OWN SCREENS (2026-11-16) - 8c13399c L1293-1327; research/ONLINE.md
- ONLINE STARTS OFFLINE; GOING ONLINE IS TU3'S ONLINE CHALLENGE MAP (2026-11-15) - 8c13399c L1329-1359; research/ONLINE.md
- S.K.A.T.E., SPOT BATTLE AND HALL OF MEAT SHARED WITH THE SKATE 2 RUST PORT: SKATE 2'S OWN SCRIPTS (2026-11-15) - 8c13399c L1361-1402; research/ONLINE.md
- ONLINE PAUSE MENU (2026-11-15) - 8c13399c L1404-1416; research/ONLINE.md
- ONLINE AGAINST THE REAL SKATE 2 RUST GAME (2026-11-15) - 8c13399c L1418-1463; research/ONLINE.md
- ONLINE CHALLENGES (2026-11-15) - 8c13399c L1465-1523; research/ONLINE.md
- ONLINE PLAY, FREE SKATE (2026-11-15) - 8c13399c L1525-1555; research/ONLINE.md
- BUGFIX-NOV20B MERGED INTO MAIN 4679716 (2026-11-21) - 8c13399c L1556-1562; research/BUGFIX_NOV20B.md
- CAREER-STORY SIGN-UP CAMERA + INDICATOR BILLBOARDS + CUTSCENE PEDESTRIANS MERGED INTO MAIN 1214b0f1 (2026-11-21) - 8c13399c L1564-1576; research/CHALLENGE_SIGNUP_CHARACTERS.md
- PLAYTEST BUG PASS bugfix-nov20b, round 2 (2026-11-21) - 8c13399c L1578-1587; research/BUGFIX_NOV20B.md
- PLAYTEST BUG PASS bugfix-nov20b (2026-11-20) - 8c13399c L1589-1603; research/BUGFIX_NOV20B.md
- CAREER-STORY CUTSCENE CAST + INVISIBLE SIGN-UP FIX MERGED INTO MAIN 20c4d3a / 04c5327 (2026-11-20) - 8c13399c L1605-1614; research/CAREER_STORY.md
- BUGFIX-NOV20 MERGED INTO MAIN 4b70a56 (2026-11-20) - 8c13399c L1616-1624; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 3 (2026-11-20) - 8c13399c L1626-1633; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20, round 2 (2026-11-20) - 8c13399c L1635-1652; research/BUGFIX_NOV20.md
- PLAYTEST BUG PASS bugfix-nov20 (2026-11-20) - 8c13399c L1654-1676; research/BUGFIX_NOV20.md
- CAREER-STORY PHYSICAL REDA MERGED INTO MAIN 9651413 (2026-11-20) - 8c13399c L1678-1686; research/CAREER_STORY.md
- CAREER-STORY MERGED INTO MAIN + PLAYTEST 903107 (2026-11-19) - 8c13399c L1688-1711
- WATER IS NOT SOLID, CAMERA IGNORES WATER (2026-11-20) - 8c13399c L1713-1725; research/WATER.md
- MAIN PUSHED TO GITHUB (2026-11-19) - 8c13399c L1727-1733
- PLAYTEST 268869 = main bdb5bac (2026-11-19) - 8c13399c L1735-1744
- OPTIMIZE (2026-11-19) - 8c13399c L1746-1785; research/PERFORMANCE.md
- PAD READS AT 60 HZ (2026-11-18) - 8c13399c L1787-1815; research/PAD_POLL_RATE.md
- SMALLER PLAYTEST EXE: 489 MB -> 88 MB (2026-11-19) - 8c13399c L1817-1830; research/ISO_PLAYTEST.md
- PLAYTEST 872852, THE FIRST ISO-LAYOUT PLAYTEST, AND INPUT DELAY (2026-11-18) - 8c13399c L1832-1869; research/ISO_PLAYTEST.md
- PARTY-PLAY MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1871-1884; research/PARTY_PLAY.md
- BUG-STUFF MERGED AND CLEANED UP (2026-11-18) - 8c13399c L1886-1893; research/OBJECT_DROPPER.md
- BUG-STUFF (2026-11-17) - 8c13399c L1895-1937; research/CHARACTER_BLEND.md
- XEX READER (2026-11-18) - 8c13399c L1939-1975; research/XEX_READER.md
- ISO PLAYTEST (2026-11-17) - 8c13399c L1977-2001; research/ISO_PLAYTEST.md
- DMO-FRAME-DROPS CLEANED UP (2026-11-17) - 8c13399c L2003-2006
- DMO-FRAME-DROPS MERGED (2026-11-17) - 8c13399c L2008-2018
- DMOs FLASH FOUND AND FIXED (2026-11-17) - 8c13399c L2020-2029; research/DMO_FRAME_DROPS.md
- DMO FRAME DROPS (2026-11-17) - 8c13399c L2031-2061; research/DMO_FRAME_DROPS.md
- DEV SETUP MERGED, MAIN CHECKOUT SET UP (2026-11-17) - 8c13399c L2063-2078
- DEV SETUP FROM YOUR OWN GAME FILES (2026-11-17) - 8c13399c L2080-2100; research/DEV_SETUP.md, docs/TEAM_SETUP.md
- WORLD STREAMING FOLLOWS THE SKATER (2026-11-17) - 8c13399c L2102-2115; research/WORLD_STREAMING_TEXTURES.md
- CAREER STORY (2026-11-14) - 8c13399c L2116-2486; research/CAREER_CHAIN.md, research/CAREER_STORY.md; open: career story items live in research/CAREER_STORY.md (skate 3 cpp keeps its career-story branch)
- PLAYTEST BUILD 269237 (2026-11-14) - 8c13399c L2488-2508
- FALLING WIND FOLLOWS THE BODY (2026-11-14) - 8c13399c L2510-2519; research/AUDIO_CORE_PORT.md
- PARTY PLAY INTRO DUTCH ROLL (2026-11-17) - 8c13399c L2520-2524; research/PARTY_PLAY.md; open: intro audio, Hall of Meat entity hit scorers
- HALL OF MEAT BODY TWEAKS, HEAVY LANDING, DROP HEIGHT FIX (2026-11-17) - 8c13399c L2526-2534; research/PARTY_PLAY.md
- GAME-TIME SLOW MOTION (2026-11-17) - 8c13399c L2536-2550; research/PARTY_PLAY.md
- PARTY PLAY HALL OF MEAT BAIL BONUS AND BROKEN-BONE SLOW-MOTION CAMERA (2026-11-17) - 8c13399c L2552-2562; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. TIMER BETWEEN TURNS, LANDED-THEN-BAILED SETS (2026-11-16) - 8c13399c L2564-2572; research/PARTY_PLAY.md
- PARTY PLAY HUD MOVIES: LETTERS, DPO BAR, HALL OF MEAT BAIL SCORE (2026-11-16) - 8c13399c L2574-2583; research/PARTY_PLAY.md
- PARTY PLAY POPUPS OVER THE CROSSBAR AND THE END OPTIONS (2026-11-16) - 8c13399c L2585-2595; research/PARTY_PLAY.md
- PARTY PLAY CONFIRMATION POPUP NAVIGATION (2026-11-15) - 8c13399c L2597-2603; research/PARTY_PLAY.md
- PARTY PLAY S.K.A.T.E. HUD, SPAWN SLOTS, ARENA LINES, LOADING STALLS (2026-11-15) - 8c13399c L2605-2621; research/PARTY_PLAY.md
- PARTY PLAY EXIT / RESTART ROWS, NEXT PLAYER'S STANCE, INTRO FISHEYE + BLOOM (2026-11-15) - 8c13399c L2623-2639; research/PARTY_PLAY.md
- PARTY PLAY WAITING PLAYERS SOLID + KNOCKED OVER, LEADERBOARD LINE (2026-11-15) - 8c13399c L2641-2658; research/PARTY_PLAY.md
- PARTY PLAY THREE ITEMS DONE (2026-11-15) - 8c13399c L2660-2666; research/PARTY_PLAY.md
- PARTY PLAY OPEN ITEMS (2026-11-14) - 8c13399c L2668-2675
- PARTY PLAY WAITING PLAYERS VISIBLE (2026-11-14) - 8c13399c L2677-2679; research/PARTY_PLAY.md
- PARTY PLAY NORMAL PHYSICS / FOOT-DOWN STANCE (2026-11-14) - 8c13399c L2681-2686; research/PARTY_PLAY.md
- PARTY PLAY INTRO / GHOSTS / ARROWS (2026-11-14) - 8c13399c L2688-2701; research/PARTY_PLAY.md
- PARTY PLAY vs RETAIL CAPTURE (2026-11-14) - 8c13399c L2703-2716; research/PARTY_PLAY.md
- PARTY PLAY LEADERBOARD (2026-11-14) - 8c13399c L2718-2725; research/PARTY_PLAY.md
- PARTY PLAY, end of the session (2026-11-14) - 8c13399c L2727-2739; research/PARTY_PLAY.md
- PARTY PLAY, later the same day (2026-11-14) - 8c13399c L2741-2745
- PARTY PLAY (2026-11-14) - 8c13399c L2747-2767; research/PARTY_PLAY.md
- PLAYTEST BUILD 296086 (2026-11-14) - 8c13399c L2769-2818
- SOUND FROM THE RETAIL FILES ALONE (2026-11-13) - 8c13399c L2820-2854
- SOUNDS (2026-11-09) - 8c13399c L2856-2903; research/AUDIO_CORE_PORT.md
- PARK EDITOR UI (2026-11-13) - 8c13399c L2905-3038; research/FE_TEXT_FIELD_RULE.md; open: TU3's authored HTML markup text, Park Setup 'undefined' outside a park (L2978)
- THE CARRIED BOARD FOLLOWS THE HAND IN BIPEDGROUND (2026-11-13) - 8c13399c L3040-3107; research/MOUNT_STANCE.md
- RETAIL DEBUG LEFTOVERS -> F2 DEBUG CAMERA = TU3's MANUAL CAM (2026-11-13) - 8c13399c L3109-3132; research/RETAIL_DEBUG_LEFTOVERS.md
- BODY SPINS / BODY FLIPS ON THE TRICK DISPLAY (2026-11-13) - 8c13399c L3134-3161; research/BODY_TRICKS.md
- PLAYTEST EXE NAME AND ICON (2026-11-13) - 8c13399c L3163-3175
- BEAN PLANT LEDGE POP (2026-11-12) - 8c13399c L3177-3202; research/BEANPLANT_LEDGE_POP.md
- CLOTH / HAIR (2026-11-12) - 8c13399c L3204-3244; research/CLOTH_HAIR.md
- LIVING WORLD / CHEAT BRANCHES REMOVED (2026-11-12) - 8c13399c L3246-3261; research/LIVING_WORLD.md
- CHEAT ENTRY POPUP MERGED (2026-11-12) - 8c13399c L3263-3277
- PLAYTEST LAUNCH.BAT: FOLDERS WITH ")" (2026-11-12) - 8c13399c L3279-3288
- LIVING WORLD MERGED (2026-11-12) - 8c13399c L3290-3311; research/LIVING_WORLD.md
- LIVING WORLD THIRD REQUEST (2026-11-12) - 8c13399c L3313-3331; research/LIVING_WORLD.md
- LIVING WORLD SECOND PASS (2026-11-12) - 8c13399c L3333-3359; research/LIVING_WORLD.md
- LIVING WORLD BUG PASS (2026-11-12) - 8c13399c L3361-3409; research/LIVING_WORLD.md
- PLAYTEST BUILD 612390 (2026-11-12) - 8c13399c L3411-3432; research/LONG_PATHS.md
- LOADING TIMES (2026-11-11) - 8c13399c L3434-3472; research/LOADING_TIMES.md
- CALL SKATER IN THE CHARACTER-CREATOR SET (2026-11-11) - 8c13399c L3474-3514; research/CALL_SKATER.md
- TREE ANIMATION (2026-11-11) - 8c13399c L3516-3537; research/TREE_ANIMATION.md
- STADIUM TICKER SCROLL (2026-11-11) - 8c13399c L3539-3567; research/UV_SCROLL_TICKER.md
- EDIT SKATER PHOTO OFF SCREEN (2026-11-11) - 8c13399c L3569-3604; research/CAS_SKATER_PHOTO.md
- PARK SETUP PICTURES (2026-11-11) - 8c13399c L3606-3636; research/PARK_SETUP_PICTURES.md
- CHALLENGE MAP PANEL + TEXT WRAP (2026-11-11) - 8c13399c L3638-3665; research/CHALLENGE_MAP_PANEL.md
- TRICK ANALYZER (2026-11-11) - 8c13399c L3667-3706; research/TRICK_ANALYZER.md
- LONG FOLDER PATHS (2026-11-11) - 8c13399c L3708-3747; research/LONG_PATHS.md
- TELEPORT / RESPAWN LANDS STANDING (2026-11-11) - 8c13399c L3749-3786; research/TELEPORT_RESPAWN.md
- TRICK GUIDE DEMONSTRATION (2026-11-11) - 8c13399c L3788-3828; research/TRICK_GUIDE.md
- FREE PLAY CHARACTERS (2026-11-11) - 8c13399c L3830-3882; research/FREEPLAY_CHARACTERS.md
- SPEED WOBBLE (2026-11-11) - 8c13399c L3884-3943; research/SPEED_WOBBLE.md
- GRIND FRICTION (2026-11-11) - 8c13399c L3945-3974; research/GRIND_FRICTION.md
- REPLAY EDITOR COLOUR EFFECTS + REPLAY SETTINGS DRAWN (2026-11-11) - 8c13399c L3976-3998; research/REPLAY_EDITOR_SKATE_CREATE.md
- REPLAY EDITOR MENUS = TU3's SKATE.CREATE EDITOR (2026-11-11) - 8c13399c L4000-4033; research/REPLAY_EDITOR_SKATE_CREATE.md
- EDIT SKATER PART TABLE FROM THE .RECIPE (2026-11-11) - 8c13399c L4035-4066; research/CAS_PART_TABLE.md
- FREE PLAY PICKER BACK -> PAUSE MENU (2026-11-11) - 8c13399c L4068-4092; research/FREEPLAY_BACK.md
- KNOWN ISSUE, NOT TO FIX NOW: BEAN PLANT LEDGE POPS (2026-11-11) - 8c13399c L4094-4099
- CAREER CHAIN + OBJECT DROPPER CHECKPOINTS: Duplicate fix, Kill It, Anywhere photos, KILLED IT stamp, Thrasher photos (2026-11-11..14) - 8c13399c L4101-4145; research/CAREER_CHAIN.md, research/RETAIL_STATS.md
- PLAYTEST BUILD 654014 (2026-11-11) - 8c13399c L4147-4159
- SKATER PHOTO ON THE EDIT SKATERS CARDS (2026-11-11) - 8c13399c L4161-4197; research/CAS_SKATER_PHOTO.md
- PLAYTEST BUILD 236133 (2026-11-11) - 8c13399c L4199-4225
- RETAIL STATS + CAREER CHAIN CHECKPOINTS (Codex goal, Claude) (2026-11-11) - 8c13399c L4227-4247; research/RETAIL_STATS.md, research/CAREER_CHAIN.md
- BAIL PHYSICS (2026-11-11) - 8c13399c L4249-4270; research/BAILS.md
- EDIT SKATER FROM THE RETAIL FILES (2026-11-11) - 8c13399c L4272-4297; research/CREATE_A_SKATER.md
- MERGES + CLEANUP (2026-11-11) - 8c13399c L4299-4311
- EXPOSURE SETTING (2026-11-11) - 8c13399c L4313-4332
- SILENT TEST RUNS (2026-11-11) - 8c13399c L4334-4348
- V10 BOUNCE POP (2026-11-11) - 8c13399c L4350-4373; research/V10_BOUNCE_POP.md
- PLAYTEST BUILD 104707 (2026-11-10) - 8c13399c L4375-4396
- BUG SCAN (2026-11-10) - 8c13399c L4398-4415; research/BUG_SCAN.md
- NEXT UP 2026-11-10 (2026-11-09) - 8c13399c L4417-4430; research/SOUND_PROGRESS.md
- PROXY WORLD / PRES CELL RESIDENCY (2026-11-10) - 8c13399c L4432-4461; research/RENDER_CULL_LOD.md
- LIVING-WORLD INSTANCE CULL (2026-11-10) - 8c13399c L4463-4470
- FRUSTUM CULLING: RETAIL DATA AT LOAD (2026-11-10) - 8c13399c L4472-4488
- FRUSTUM CULLING + LOD, DRAW SIDE (2026-11-10) - 8c13399c L4490-4532; research/RENDER_CULL_LOD.md
- WORLD STREAMING + TEXTURE GPU MEMORY (2026-11-10) - 8c13399c L4534-4605; research/WORLD_STREAMING_TEXTURES.md
- OFF-BOARD GESTURES FLAIL (2026-11-08) - 8c13399c L4607-4646; research/MISSION_SYSTEM_AUDIT.md
- MISSION AUDIT + SIGN-UP CHARACTER CHECKPOINTS (Codex, Claude Opus) (2026-11-10) - 8c13399c L4648-4840; research/MISSION_SYSTEM_AUDIT.md, research/CHALLENGE_SIGNUP_CHARACTERS.md; open: follow-mission work stopped at the user's word, open lead at L4706
- MISSION AUDIT CHECKPOINTS (Codex) (2026-11-07..08) - 8c13399c L4842-4990; research/MISSION_SYSTEM_AUDIT.md
- SAVE ICON PLACE (2026-11-09) - 8c13399c L4992-5026; research/SAVE_ICON.md
- CODE REVIEW OF THE RECENT WORK (2026-11-09) - 8c13399c L5028-5110
- REPLAY EDITOR TOP BAR (2026-11-09) - 8c13399c L5112-5136; research/REPLAY_EDITOR.md
- MANUAL PULL-DOWNS (2026-11-09) - 8c13399c L5138-5179; research/PULLDOWNS.md
- DROP INS (2026-11-09) - 8c13399c L5181-5230; research/DROP_INS.md
- MANUAL DISTANCE COUNTS UP LIVE (2026-11-09) - 8c13399c L5232-5266; research/TRICKDISPLAY2_HUD.md
- BACK OPENS THE REPLAY EDITOR (2026-11-09) - 8c13399c L5268-5307; research/REPLAY_EDITOR.md
- CYLINDER / CAPSULE / SPHERE DMO HULLS GET POOL BODIES: THE BIN FALLS OVER (2026-11-09) - 8c13399c L5309-5318; research/CYLINDER_GP.md
- RETAIL OBJECT PUSHING ON THE DMO'S OWN BODY, HANDS ON THE GRIP, NO RE-SYNC HITCH (2026-11-09) - 8c13399c L5320-5336; research/OBJECT_DROPPER.md
- WORLD DMOS: THE OPEN WORLD'S STREAMED DYNAMIC MAP OBJECTS (2026-11-09) - 8c13399c L5338-5379; research/WORLD_DMOS.md
- PARK EDITOR HELD ITEMS: COLLISION AND THE GRAB HITCH (2026-11-09) - 8c13399c L5381-5550; research/park_editor/held_items.md
- NEXT UP 2026-11-09 (2026-11-08) - 8c13399c L5552-5564
- PLAYTEST BUILD 430589 (2026-11-08) - 8c13399c L5566-5577
- CONTROLLERS (2026-11-08) - 8c13399c L5579-5619; research/RPCS3_INPUT_CONFIG.md, research/RPCS3_PAD_HANDLERS.md
- PLAYTEST BUILD 924324 (2026-11-08) - 8c13399c L5621-5631
- PLAYTEST BUILD 843260 (2026-11-08) - 8c13399c L5633-5642
- PLAYTEST BUILD 476048 (2026-11-08) - 8c13399c L5644-5655
- SPEED CAMERA = TU3'S ROAD CAMERA (2026-11-08) - 8c13399c L5657-5682; research/CAMERA.md
- NO COMPLY POP VS SPEED (2026-11-08) - 8c13399c L5684-5766; research/NOCOMPLY_SPEED.md
- WISPP ANIMATION FIXES / MONGO PUSH (2026-11-08) - 8c13399c L5769-5796; research/WISPP_ANIM_FIXES.md
- PLAYTEST BUILD 681880 (2026-11-08) - 8c13399c L5798-5805; research/ONLINE_SPEED.md
- PLAYTEST BUILD 330178 (2026-11-08) - 8c13399c L5807-5814
- PLAYTEST BUILD 700224 (2026-11-08) - 8c13399c L5816-5824
- PLAYTEST-BINDS CHECKPOINT (branch playtest-binds) (2026-11-08) - 8c13399c L5826-5857
- PULLDOWNS CHECKPOINTS (branch pulldowns; board drop, pushing skeleton) (2026-11-06..07) - 8c13399c L5859-5978; research/OBJECT_DROPPER.md
- PLAYTEST BUILD 410405 (2026-11-08) - 8c13399c L5980-5989
- PARK EDITOR PUSHED + PLAYTEST BUILD 218158 (2026-11-07) - 8c13399c L5991-6006
- PARK EDITOR + DMO PHYSICS CHECKPOINTS, rounds 1-14 (Claude park editor session) (2026-11-06..07) - 8c13399c L6008-6463; research/PARK_EDITOR.md, research/OBJECT_DROPPER.md
- REPLAY EDITOR CHECKPOINT (branch replay-editor) (2026-11-06) - 8c13399c L6465-6499; research/REPLAY_EDITOR.md
- PACK-IT-ALL / MERGE-AND-PUSH CHECKPOINT (2026-11-05) - 8c13399c L6501-6522; research/SCORING_1TO1.md, research/SKATE3_PHYS_REPORT.md
- SCORING CHECKPOINT (branch skate3-scoring) (2026-11-05) - 8c13399c L6524-6538; research/SCORING_1TO1.md
- MISSION AUDIT + CONSOLIDATED MISSION / DMO WORK (2026-11-04) - 8c13399c L6540-6549; research/MISSION_SYSTEM_AUDIT.md, research/FTL_LEADER.md
- MUST READ BEFORE ANY WORK box (build from the user's own game; now in AGENTS.md) (2026-11-03) - 8c13399c L6551-6567; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- OBJECT MOVING + OBJECT DROPPER CHECKPOINTS (retail pushing, live props, DMO Blender exports) (2026-11-03..04) - 8c13399c L6569-6649; research/OBJECT_DROPPER.md
- PCU TOUR / FOLLOW-THE-LEADER, FTL HUD, MISSIONS, SCORING CHECKPOINTS (Claude) (2026-11-02..03) - 8c13399c L6651-6822; research/FTL_LEADER.md, research/FTL_SIGNUP_MANIFESTO.md
- CE CHECKPOINTS: testing builds + district lights, Regular Board Catch mod, drop-in updates 26-28 (dynamic shadows) (2026-11-19..20) - 8c13399c L6823-6843; docs/MODDING.md
- INSTALLER STEPS + AUDIO CHECKPOINTS (retail-only audio, dark-catch, foot-board; Claude) (2026-11-02) - 8c13399c L6845-6897; research/RETAIL_BUILD_PIPELINE_AUDIT.md
- SKATE 3 PHYSICS FROM THE SKATE 2 PORT (+ the v1 header block) (2026-11-05) - 8c13399c L6900-6939; research/SKATE3_PHYS_REPORT.md
- Marker TV static (2026-11-09) - 8c13399c L6941-6957; research/SESSION_MARKER.md
- Marker return / respawn: flashes and the bugged-out skater (2026-11-04) - 8c13399c L6959-7015; research/SESSION_MARKER.md
- Uncapped frame rate (2026-11-03) - 8c13399c L7017-7067
- Back-face culling (2026-11-04) - 8c13399c L7069-7154; research/CULLING.md
- DLC world bugs (2026-11-03) - 8c13399c L7156-7201; research/WORLDS.md
- All Skate 3 worlds + DLC, DLC content, Edit Skater DLC (2026-11-03) - 8c13399c L7203-7277; research/CREATE_A_SKATER.md, research/DLC_CONTENT.md
- Six minor bugs (2026-11-02) - 8c13399c L7279-7303
- Branch merge and cleanup (2026-11-01) - 8c13399c L7305-7331
- Widescreen / any-aspect fix (2026-11-01) - 8c13399c L7333-7389
- Smooth 720p upscale (2026-11-01) - 8c13399c L7391-7418
- Save files (2026-11-01) - 8c13399c L7420-7474; research/SAVE_FORMAT.md
- AUDIO / NEW-CAREER / STARTUP / FREE PLAY MERGE CHECKPOINTS (Codex) (2026-10-31..11-01) - 8c13399c L7476-7519; research/SOUND_SYSTEM_CONTINUATION.md
- EDIT SKATER (CREATE-A-SKATER) 1:1 CHECKPOINT (2026-10-31) - 8c13399c L7521-7772; research/CREATE_A_SKATER.md
- OFF-BOARD PHYSICS CHECKPOINT (Claude) (2026-10-28) - 8c13399c L7774-7916; research/TRICK_PARITY.md
- UI / REDA / HUD + LOADING / HUD CHECKPOINTS, session summaries 0 / 0b (Claude, Codex) (2026-10-28) - 8c13399c L7918-7992; research/FREEPLAY_SYSTEMS_CATALOG.md
- v1 SECTION 1: ACTIVE TASK AND USER INSTRUCTIONS (Codex / Claude, incl. upstream 467622b) (2026-10-27..28) - 8c13399c L7994-8569; research/CHALLENGE_TYPES_AND_PROGRESSION.md
- v1 SECTIONS 2-3: REPOSITORY AND WORKING TREE, IMPLEMENTED STATE AND EVIDENCE (2026-10-28) - 8c13399c L8571-8944; research/PHYSICS_RETURN.md
- v1 SECTIONS 4-6: VALIDATION, OPEN PROBLEMS AND FAILED CHECKS, NEXT ACTIONS (2026-10-28) - 8c13399c L8946-9016; research/PAUSE_MENU_SUBMENUS.md
- USER FEEDBACK: FEET IMPROVED, STILL CLIP AND JITTER (foot IK) (2026-10-27) - 8c13399c L9018-9071; research/PAUSE_MENU_SUBMENUS.md
- CAMERA-ONLY PUBLICATION AND MAIN BUILD + long Codex checkpoint log (2026-10-27..28) - 8c13399c L9074-10000; research/LIVING_WORLD.md
- CODEX CHECKPOINTS: board sales / save trace, progression, team name, logo, catch rustle (2026-10-31..11-02) - 8c13399c L10002-10054; research/PARTIAL_DEBUG_SYMBOLS.md
- MISSION AUDIT CHECKPOINTS: spline join, result routing, merged audit + parity scope, end-challenge routing (Codex) (2026-11-07..08) - 8c13399c L10055-10184; research/MISSION_SYSTEM_AUDIT.md
- CUSTOM LOGOS IN THE LOCAL CE CLONE (Codex) (2026-11-17) - 8c13399c L10186; research/modding/CUSTOM_LOGOS_CE.md; open: deck / hat visual testing
- NATE POP LANDING INVESTIGATION + RPCS3 COMPARISONS (Community Edition, Codex) (2026-11-21) - 8c13399c L10188-10459; research/NATE_POP_TIMING.md

SKATE 1 LODS + BACK-FACE CULLING (2026-11-30, Claude side session; user: "pls make the skate 1 map use its lods and use backface culling").
- Uncommitted in this tree (on top of the neon session's uncommitted work). Built build/playtest Release (build-skate1-lods.log, 0 errors).
  NOT installed into Skate 3 CE GPU Limit. research/SKATE1_WORLD.md "Detail levels" has the rule, sources and checks.
- Files: assets/include/skate3/assets/skate1_world.hpp, assets/src/skate1_world.cpp, assets/include/skate3/assets/world_district.hpp,
  assets/src/world_district.cpp, renderer/src/visual_map.cpp (__skate1_cull), viewer/src/debug_viewer.cpp (skate1_lod_residency, Skate1Lod).
- Hidden runs from build/skate1-lod-test (hard-linked Skate_3.iso, copied config.ini, own profile): Z_Zen 12 high / 204 low, X Games
  7 high / 209 low, frames whole, validation 0. Not covered: skate3_district_check not rebuilt; no unit test for read_skate1_stream_lods.
- Installed 2026-11-30: G:\Skate 3 recomp\Skate 3 CE GPU Limit\skate 3.exe (SHA 394A2339...20F8, sce-build.json rewritten); rollback
  skate 3.exe.before-skate1-lods + gamedata\sce-build.json.before-skate1-lods.

COLOUR GRADE TOGGLE + REPLAY EDITOR GRADE (2026-11-30, Claude side session; user: "make the map colour correction thing a toggle in
video settings and make it so it appears in the replay editor"). Uncommitted, built (build-colour-grade.log, 0 errors), NOT run, NOT installed.
- Why the editor had no grade: its frames set FrameParams::ice_postfx, so the park / ICE post chain (park_postfx.frag, uber stage 4)
  replaces the fast uber (bloom.frag stage 5), and only the fast uber sampled the colour LUT.
- Now: park_postfx.frag binding 5 = the colour LUT (written by ensure_park_post_targets / update_colour_lut via write_park_post_lut);
  push w = 1 on the uber stage of an ICE frame with the grade on: the same LUT lookup as bloom.frag (HOST; park worlds without ICE unchanged).
- Toggle: VulkanRenderer::set_colour_grade_enabled masks both; DebugViewer::set_colour_grade; OptionsScreen row_colour_grade (101) after
  FPS Counter in Video Settings (screens 4 / 6) "Colour Grade On/Off"; config.ini colour_grade = on/off (playtest_config), saved on change.
- Test plan: hidden run --demo-record, then --demo-play (opens the editor at the end) with --mission-shot-every, colour_grade on vs off.
- Tested (hidden, build/skate1-lod-test): Skate 1 X Games clip via --demo-buffer-at, --demo-play opens the editor; config colour_grade on vs off: editor frames differ by mean 5 / 8 / 20 (RGB), on = the X Games cube's warm look; validation 0. University shows no difference (its cube cc_financial.rgb is missing in this build: pre-existing). The Video Settings row itself was not driven in a run.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA F0F89CF6...8221, includes the Skate 1 LOD work); rollback skate 3.exe.before-colour-grade + gamedata\sce-build.json.before-colour-grade.

OPTIMIZE PASS (2026-11-30, Claude side session; user: "optimise the shit out of the game"). Uncommitted, built (build-optimize.log), NOT installed.
- Measured (hidden, uncapped, build/skate1-lod-test, SKATE3_GPU_TIMING / GPU_PASSES / FRAME_PROFILE; scratchpad perf.ps1 / perf2.ps1).
  User config caps the GPU at gpu_limit 75 (frame ~= GPU / 0.75): GPU time is what raises fps. 1440p University GO on: GPU 4.0 ms
  (world 2.4, skater+board 1.07, reflection 0.12, post 0.12); GO off 3.4; MSAA 1 saves 0.25.
- 1. renderer/src/visual_map.cpp sort_host_runs_spatially (called in debug_viewer after attach_map_islands): maps without TU3 islands
  get each opaque material run in Morton order, so HOST cull blocks are full. Skate 1: 489,705 -> 237,117 blocks; 900p frame 3.54 -> 1.90 ms.
- 2. add_host_clusters: blocks of one material run share a ClusterGroup (0x40000000 | material): one test per off-screen / non-resident run.
  Skate 1 1440p cull_ms ~1.0 -> 0.71.
- 3. Depth pre-pass (renderer/shaders/map_depth.frag, pipeline mp_depth_prepass, map.vert `invariant gl_Position`): plain opaque world
  depth first; exact with the GREATER_OR_EQUAL world test. University 1440p world 2.40 -> 2.27 ms, GPU 4.03 -> 3.90. SKATE3_DEPTH_PREPASS=0 = off.
- Not done: character / board pass (~1 ms at 1440p, ~0.5 ms fixed), Graphics Overhaul cost (+0.6 ms), translated world uber-shader.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 96AD76A1C5563A00E66560F6CE4550B5BD0E44DC776286360F53682DE2D068F7); rollback skate 3.exe.before-optimize + gamedata\sce-build.json.before-optimize.
- 2026-11-30 later (user: "85 fps with the custom renderer is just not going to cut it", then "just keep the optimisation u got now"):
  profiled with the user's own Graphics Overhaul storage (copied into build/skate1-lod-test). Per-feature A/B at 2560x1377: street
  lamps cost 3.3 ms of 7.2 ms GPU (every other feature <= 0.3 ms). Lamp grid 16 x 16 -> 32 x 32 cells and a circle (not square) stamp
  per lamp (vk_renderer.cpp build_lamp_grid, map.frag host_lamp_mask, ShadowUniform stride 64 KB): GPU 7.2 -> 6.25 ms, 85 -> 101 fps
  at gpu_limit 75 (141 fps at gpu_limit 100). Exact: the shader's own range test decides each lamp's light. Tried and reverted: a
  subgroup-uniform lamp loop (subgroupOr of the masks): no gain. Not done: the remaining ~2.3 ms of lamp shading.
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe = 3f602641 (SHA 55CD042C...50AE, sce-build.json rewritten); rollback skate 3.exe.before-lamp-grid + gamedata\sce-build.json.before-lamp-grid.
- GPU LIMIT TOGGLE (2026-11-30, user: "make the gpu limit thing a toggle in dev settings"): config.ini [dev] gpu_limit_on = on/off (playtest_config.hpp; main.cpp: off = no limit whatever gpu_limit says). Launcher Settings > Developer shows it; game_settings_panel.py DEV_KEYS_ADDED adds the line under [dev] to an older config.ini. Game built; launcher.exe NOT rebuilt (no PyQt5 in the system Python, skate-3-community-launcher\.venv points at another PC's Python).
- Installed 2026-11-30: Skate 3 CE GPU Limit\skate 3.exe (SHA 83A439B1...0680) + launcher.exe (8B831312...3CB1, built with mod-research\launcher-build-venv) = eaa97ba0; rollback *.before-gpu-toggle (exe, launcher, sce-build.json).
