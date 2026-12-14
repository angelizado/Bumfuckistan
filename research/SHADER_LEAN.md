# Leaner translated shader programs (branch `shader-rewrite`, 2026-12-14)

HELD BRANCH: never merged until the user names it (HANDOFF.md).

User: "scope if we distribute split shaders that are encrypted with the hash of iso ... what kinda performance increases we
looking at if the shaders are rewritten", then "Yup get on it ... start a permanent separate branch".

## 1. What the translated programs are

`shaders_final.big` (Xenos microcode) -> `skate3_xenos_translate` (the vendored Xenia / ReXGlue SPIR-V translator) -> spirv-cross GLSL
-> `tools/generate_{world,character,shadow}_shader.py` (resource names only) -> included in `map.frag` -> `glslc -O` -> SPIR-V in
the exe. 49 world programs (44 distinct bodies), 28 character, 9 shadow. The translator emulates the console per texture fetch: a
sign mode per channel (four `switch` cases each, a second "signed" sample), an exponent bias, a LOD bias, all read from the fetch
constants and sign words. The port fills only each texture's size; every other word is zero.

`glslc -O` (spirv-opt) folds none of it: it has no constant folding for `bitfieldExtract`, and none for a `precise`
(NoContraction) operation on constants. So the shipped SPIR-V carried every dead case and left the folding to the driver.

## 2. The exact fold (kept: `tools/shader_fold.py`)

`fold()` runs on each program's text in the three generators: the size words become named locals (`s3_fetch_<i>_<c>`), the zero
words literals, and every SSA declaration whose operands are then all constants is replaced by its exact value (bit fields of
zero, comparisons, `float(0) * k`, `exp2(0)`, `ldexp(1, 0)`; a float only when the value is exact in a float); `x * 1.0`
becomes `x`. spirv-opt then removes the dead branches. Nothing a pixel computes changes. The self-check runs on import (so in
every build); `SKATE3_SHADER_FOLD=0` gives the old text.

| | before | fold |
|---|---|---|
| map_world.frag SPIR-V words | 977,651 | 572,830 (-41 %) |
| map_character.frag SPIR-V words | 1,226,730 | 891,201 (-27 %) |
| map_world.frag with no program at all | 76,598 | |
| game exe | 82.49 MB | 76.46 MB |
| cold compile, character fragment library | 29.5 s | 21.9 s (-26 %) |
| cold compile, world fragment library | 71.6 s | 68.9 s (-4 %) |
| GPU passes total (medians of 4 runs) | 1.94-1.95 ms | 1.94-1.95 ms |
| picture (tick-paced still, 3,686,400 px) | 0 px between two runs | 0 px against before |

RTX 4070 Ti SUPER, DownTown spawn, 2560x1440 hidden uncapped, `--mods off --no-aa`, base pipeline set (`SKATE3_MAP_VARIANTS=0`),
`SKATE3_GPU_PASSES` medians, a scratch working folder with its own pipeline cache. The driver already folded the dead cases: no
frame time changes. The world library's compile time does not follow its size: 41 % fewer words, 4 % less time. It follows the
49 programs inlined into one function behind one switch (a set with no program compiles in ~3 s, PERFORMANCE.md 13).

## 3. What a rewrite could gain (experiments, not kept in the source)

| build | passes total | world pass (5-6) | characters (11-12) | picture against before |
|---|---|---|---|---|
| before / fold | 1.945 ms | 1.245 / 1.26 ms | 0.547 / 0.535 ms | 0 px |
| no `precise`, plain min / clamp (`SKATE3_SHADER_LOOSE=1`) | 1.902 ms (-2.3 %) | 1.222 ms | 0.531 ms | not taken |
| that + implicit-derivative `texture()` for the `*_grad` fetch macros | 1.83 ms (-5.8 %; 3 runs) | 1.18 ms | 0.493 ms | 102 px, <= 2 levels |
| the world bank reads doubled (measurement) | 2.182 ms | 1.558 ms (+0.307) | | |

- The programs' own arithmetic is not where the time is: giving the compiler every freedom saves 2.3 %; cheaper sampling another
  3.5 %. A hand rewrite of all 86 programs cannot do much better than this (~6 % of GPU time at the default settings, less with
  the Graphics Overhaul blocks on) unless it changes what a program computes.
- **The material bank reads are.** A world program reads its constants and texture ids through `s3_world_word`: one
  `texelFetch` of the RGBA8 bank texture a word, four a `vec4` (`s3_world_four`), through `textures[nonuniformEXT(profile)]`.
  `defaultenvironment_defaultPS`: 12 for its three constant rows, 5 texture ids, the program id, plus map.frag's own. Reading
  each word a second time (another material's row, masked by a runtime zero so the picture is the same) costs **+0.307 ms** on
  a 1.25 ms world pass. Reading the same words from a storage buffer (`Materials` is already one) or from a four-words-a-texel
  integer texture is host code, exact, and needs no rewritten game shader. Estimate: 0.15-0.3 ms of the world pass (8-15 % of
  the GPU frame here); the characters' `s3_native_word` is the same pattern.

The experiment edits (scripts in the session notes folder, `shader-rewrite-tools\`): `apply_loose.py` (the six `*_grad` macros of
map.frag to `texture()`, the world one with `log2(s3_world_footprint)` as bias), `apply_bankx2.py`, `perf_run.ps1`, `pxdiff.py`.

## 4. Sealing with the player's game files (scope, not built)

- Today the exe embeds the translated programs' SPIR-V in the clear (and the physics transcriptions).
- `tas/seal.cpp` is AES-256-GCM + SHA-256 (BCrypt) with a key id in the header: reusable as it is. Key = SHA-256 of a domain
  string + `shaders_final.big` (the file the programs come from; the game already reads it), not the whole ISO (dumps differ,
  extracted folders, gigabytes to hash). Not known: whether that file is the same in every region / version; one sealed blob a
  known hash if not.
- Without the file: Performance Mode's shading (OFF_PROGRAMS). ~1-2 days. No frame time change.
- Sealing only matters for hand-written derived shaders. Everything above is made by the build from the builder's own game
  files, as before.

## 5. The world bank as a buffer (built 2026-12-14; user: "do the table fix too do it on this branch")

- `vk_renderer.cpp upload_visual_map`: each material that names a `__native_world_inputs` texture gets its 96-word row copied
  into `map_world_bank` (a storage buffer, row = GPU material - 1 as in the texture; set 0 binding 25 of the map set layout). A
  material that names the bank without a row in it throws at upload. `map.frag`: `s3_world_word` and `s2_bank_word` (Skate 2's
  terrain rows) read `world_bank[]`. The bank texture stays: `map.vert` (UV scroll), `map_depth.frag` and
  `shadow_caster_alpha.frag` still fetch it, and the characters' `s3_native_word` strips are untouched.
- Measured as section 2 (DownTown spawn, default settings, base set): passes total 1.945 -> **1.801 ms (-7.4 %)**, world pass
  1.25 -> 1.122 ms; cold compile character / world library 21.2 / 67.5 s. Less than the doubling suggested (a load is not free,
  and the doubled reads were of another row).
- Picture (tick-paced stills, 3,686,400 px): DownTown spawn 0 px, University spawn 0 px against the first build. Skate 2's city
  (its terrain reads the bank): 6.0-8.6 % of the pixels at <= 3 levels, inside that world's own noise (the same exe twice:
  8.1 % and 10.4 %, <= 3 levels). Skate 1's city: loads and exits clean (no picture compared). `--validation`: 0 messages.
- Left: the characters' strips (`s3_native_word`, a texel a word, 0.53 ms pass) and the three small shaders above.

## 6. Every game's compiled programs (inventory 2026-12-14; notes `shader-rewrite-skate12-shaders.md`)

User: "we need to do skate 1/2/3 btw it should be all ... have seperate sce too for each game so each iso can decrypt the right
items, estimate the size of each sce too before going forward so i know what i gotta share".

| game | file | pixel programs | their microcode | vertex programs | reads with today's reader |
|---|---|---|---|---|---|
| Skate 3 | `big/shaders_final.big` (EB v3) | 261 (86 translated today: 49 world, 28 character, 9 shadow = 89,064 bytes) | 176,220 bytes | 131 | yes |
| Skate 2 | `big/render.big` `shaders\final\` (BIG4, RefPack) | 98 | 59,064 bytes | 92 | yes (header and names as Skate 3's; 165 of its 190 names exist in Skate 3) |
| Skate 1 | disc `data/big/render.big` `shaders\final\` | 107 | 138,504 bytes | 59 | after a small change (header word +12 is 0, no name block: the name is the entry's, e.g. `decal2lightmap.psh.o`); the `debug\` copies read unchanged |

Today a Skate 2 material draws on Skate 3's program of the same effect where it has one, the rest (most of the city) and all of
Skate 1 on map.frag's own stand-in paths (SKATE2_WORLD.md 3, SKATE1_WORLD.md 4): no Skate 1 / Skate 2 program is translated.
Reading and translating the objects is the small part. Each program also needs what Skate 3's 86 got by hand: its textures by
role, its constants (material bank words, frame values), and the interpolators its vertex program would have written
(map.frag's "layouts"). Skate 2 shares most effects with Skate 3, so much of that carries over; Skate 1's programs are named
by source file and paired with materials by `dataender\*.fxml`: the largest job.

**Pack sizes (estimate).** Measured for Skate 3: translated SPIR-V is 39.8 bytes a microcode byte for the world programs and up
to 87 for the characters'; the four map modules (world, character, and the two no-subgroup-vote copies) are 11.7 MB, 3.5 MB
deflated (an .sce is a zip; sealed data does not compress, so it is deflated before sealing), 1.0 MB with LZMA.

| pack | programs | SPIR-V | .sce (deflate) |
|---|---|---|---|
| Skate 3 | the 86 of today | 11.7 MB (measured) | **3.5 MB** (measured) |
| Skate 2 | all 98 at most | 6-11 MB | **2-3.5 MB** |
| Skate 1 | all 107 at most | 12-25 MB | **4-7.5 MB** |

Halved without the no-subgroup-vote copies; about a third with LZMA. Skate 1 / 2 are scaled from Skate 3's ratios: nothing
of theirs has been translated yet.

## 7. Plan

**Measured first (2026-12-14):** `map.frag` has `s3_only_program` (constant_id 2): a non-zero id makes `s3_native_world_program`
run that program whatever the material says, so the driver drops the other 48 cases at the specialisation.
`SKATE3_ONLY_PROGRAM=<id>` (vk_renderer.cpp compile_map_pipelines; a measurement: the picture is wrong) specialises the set's
shaders so. Cold world fragment library: every program **67.9 s**; only `defaultenvironment_defaultPS` (23644288) **4.07 s**;
only `decalenvironment_defaultPS` (4217698160) **4.05 s**. So a library a program is ~4 s, they compile side by side, and
only the programs a map names are needed. The character library (28 programs, 21 s) is the same case.

Not built:

1. ~~The first boot's wait~~: built as a stand-in set instead (section 9: the load waits 0.84 s, the real look 20 s later).
   Per-program compiles for first boot (not built; would bring the real look in sooner): a fragment library a program (the constant above), compiled in parallel for the
   programs a map names, Performance Mode's shading until each is ready; the world pass binds by program (clusters are one
   material each; `split_class` already splits ranges by class). The materials whose program a frame picks (the DMO /
   skate.Park techniques, map.frag dmo_program / park_technique) and the blend, foreground, ghost, reflection and glow
   pipelines keep the every-program shader, compiled behind.
2. ~~A sealed .sce a game~~: decided otherwise, section 8 (one bundle in the exe under Skate 3's key; built).
3. Skate 2's programs, then Skate 1's (section 6).
4. The loose sampling / arithmetic as an option, if 6 % is wanted for 102 px at <= 2 levels.

## 8. Sealed in the exe (built 2026-12-14)

User, after the size estimate: "just make em all in 1 sce and have it decrypt based on skate 3 iso, as if we distribute skate
1/2 shaders there useless without the game to render em on anyway", then "at the size too just pack the shaders in the exe
however still decypt based on the iso internally". So: no pack to share; one sealed bundle in the exe under Skate 3's key, and
Skate 1 / 2's programs go into it when they exist.

- `renderer/src/sealed_shaders.hpp` (the layout, the key), `renderer/tools/shader_seal.cpp` (build step), `sealed_shaders.cpp`
  (the game). The five modules that hold translated programs (map_world, map_worldplain, map_character, map_characterplain,
  shadow_post) are compiled to binary SPIR-V and sealed with the TAS lock's file format (tas/seal.cpp: AES-256-GCM, built into
  `skate3_shader_lock` too) under SHA-256("skate 3 community edition shaders\0" + the bytes of `big/shaders_final.big`):
  11,291,084 bytes in the exe (76.0 MB, as before the sealing: nothing is compressed). `skate3_shader_seal` opens every file it
  writes with the key and refuses it with another before the build goes on.
- The game opens it once, at the first use (the renderer's shadow shaders), with the `shaders_final.big` that
  `skate3::game_files` finds: the prepared files or the playtest's disc image, read through skate3::io. Only where the build
  makes the programs from the game files (`SKATE3_SEALED_SHADERS`); a build without game files is as before.
- Checked: `SEALED_SHADERS opened with ... (key 36d8b2b299c32e0a)`, DownTown spawn 0 px against the first build; with one byte of
  shaders_final.big changed (a copy of the files folder) the game ends with `ERROR: Your Skate 3 data/big/shaders_final.big ...
  is not the one this build's shaders were made from ...: they stay locked.` 41 of CE's own shader modules are still plain
  in the exe (UI, post effects, the vertex shaders): none has a translated program.
- Open: a player whose shaders_final.big differs from the builder's (another region / pressing, if there is one) cannot start
  the game; a stand-in set of modules without programs would let it run in Performance Mode's look. The key is the game's
  shader file, not the whole ISO (7 GB to hash at every start). `--game-data`'s folder is not searched.

Not checked: the user's own settings and other Skate 3 maps for the timings (DownTown at the default settings only), AMD /
Intel drivers (their compilers may fold less, so the fold may gain more there), the variant sets (only the base set), the
sealed build as a playtest package (tools/make_playtest.py) and with the disc image read in place.

## 9. First boot on a stand-in set (built 2026-12-14, session "performance bugs")

The user's want for section 7's step 1: "thats enough saving for me with the boot time". Measured first (DownTown, cold, b2e3e712):
the load waited **64.9 s** for the start-up compile (world library 67.9 s, character 21.2 s). The game starts on a set with no
translated program and compiles the real ones behind it, so the load no longer waits for them.

- `start_map_pipelines`: the whole base set cache-only first (`compile_map_pipelines(..., cache_only)`, every start after the
  first: milliseconds; the driver's own cache counts too). Missing: the **stand-in set**, `compile_map_pipelines(..., stand_in)`
  = the base set with map.frag's `OFF_PROGRAMS` in the fragment specialisation only (Performance Mode's shading for the world and
  the characters; map_world.vert, map_depth.frag, the pre-pass and every block as the base set). `map_base_stand_in`.
- `select_map_variant`: while the base is the stand-in, the frame's own variant compiles first (as before: after 90 settled
  frames; its look, and the faster set), then the whole base set (`map_variant_pending` with off 0, `whole_base`, below normal
  priority), swapped in when ready (`vkDeviceWaitIdle`, stand-in pipelines destroyed). Not while the frame is Performance Mode's
  (the stand-in is its look; its own small set comes first). With `SKATE3_MAP_VARIANTS=0` the whole base set alone.
- `SKATE3_BOOT_STAND_IN=0`: the start-up compile waits for the whole set, as before. Without
  `pipelineCreationCacheControl` (a cache-only try would compile): as before.
- Measured (RTX 4070 Ti SUPER, 28 threads, DownTown spawn 2560x1440 hidden, `--mods off --no-aa`, cold: salted, below):

| | before (b2e3e712) | stand-in boot |
|---|---|---|
| the load waits for the map shaders | **64.9 s** | **0.84 s** |
| first set drawn | the whole base set | the stand-in (libraries cold: character 2.6 s, world 3.8 s) |
| the real look | at the load (65 s), on the base set | the frame's own set (0x3807fd) 20.1 s after the load |
| the frame's own set (faster than the base set) | ~20 s after the load (not timed: that run had variants off) | as above |
| the whole base set (the fallback for other masks, glow cards) | at the load | 68.7 s after the frame's set |
| validation messages / shutdown | | 0 / clean, both swaps |

  On a start after the first (or after a driver that already has the shaders), the cache-only try returns the whole set in
  ~0.1 s and nothing changes. Before the frame's-set-first order the whole base came first (68.6 s) and the real look with it.
- Measurement switch `SKATE3_SHADER_SALT=1..15`: bits no map shader reads (s3_frame_off 27-30) in every map fragment
  specialisation, so neither the app's nor the driver's cache has the pipelines: a cold compile without clearing
  %LOCALAPPDATA%\NVIDIA\DXCache (shared with every other game). `__GL_SHADER_DISK_CACHE=0` is not honoured on Windows.
- Pictures (3,686,400 px; tick-paced stills at the spawn, `--script-live`): warm, the new build against b2e3e712 at frame 200:
  **0 px** (the cache-only path is the old set). Cold, after the frame's own set swapped in (frame 3000 at `--max-frame-rate 90`,
  script `9999 end` so the frame limit takes the shot; a script that ends first writes no screenshot): **0 px** against
  b2e3e712 warm. The stand-in itself: Performance Mode's look (87 % of the pixels differ; side by side in the session notes
  folder, `stand-in-vs-real-downtown.jpg`).
- Not checked: other maps (Skate 1 / 2 worlds included), the user's settings (a larger variant: its world library takes
  longer than 0x3807fd's 20 s), AMD / Intel (whole pipelines, no libraries: the stand-in is the same specialisation), a 4-core
  PC, Performance Mode on at the first start, a map change while the whole base still compiles. No on-screen note says the
  shaders are still being prepared (the look changes ~20 s in, on the first start after a shader change only).
- Next, if wanted: per-program world pipelines during the stand-in (section 7 step 1's design) would bring the world's real
  look in after ~4-8 s instead of ~20 s here (more on a slow PC, where the frame's set takes minutes); the characters would
  still wait for their set.
