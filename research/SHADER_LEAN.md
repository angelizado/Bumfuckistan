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
3. Skate 2's programs (started: section 10, 7 world programs = 86 % of San Vanelona's materials), then Skate 1's (section 6).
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

## 10. Skate 2's own world programs (built 2026-12-14, session "performance bugs"; user: "Skate 2 programs next")

(Its exposure, the x 1.41 named PROVISIONAL below and the blown-out sunlit ground: section 11.)

Until now no Skate 2 program was translated: San Vanelona drew on map.frag's stand-in paths (SKATE2_WORLD.md 3). Now its
materials run Skate 2's own pixel programs where one is wired.

- **None is Skate 3's.** Of Skate 2's 190 final programs (`big/render.big` `data\render\shaders\final\`), 165 share a name with
  Skate 3's and **0 are byte-identical** (microcode compared). All 98 pixel and 92 vertex programs translate
  (`skate3_xenos_translate <render.big> --all`: it takes an archive path now; only `/shaders/final/` `.fpo` / `.vpo` entries).
  The same folder holds 62 effect `.xml` files: each effect's programs, techniques and sampler states.
- **Which programs the city uses** (`SKATE2_EFFECTS` load line: materials by their Skate 2 Vault effect): baseenvironment 24,239,
  defaultenvironment 3,919, decalenvironment 3,109, treeanimate 2,282, transparentenvironment 2,226,
  alphatestdefaultenvironment 1,465, tree 1,196, baseincandescent 1,120, decalzbias 874, baseterrain 798, advertisement 394,
  building_ceiling_worldspace 375, vertexanimate 203, zbiasincandescent 151, zbiasincandescentbacklit 99, ocean 85,
  scrollincandescent 38, decalterrain 15, water 14, flowingwater 13, transparentincandescent 5, videoscreen 2.
- **Build.** CMake `SKATE2_RENDER_BIG` (default `<Native build>/skate 2 data/data/big/render.big` when it exists; empty: none,
  San Vanelona as before) -> `tools/setup/generate_native_shaders.py` (4th argument) -> `tools/shader_math.py` (an archive
  path) -> `build/game/generated/shader-math-skate2/` -> `tools/generate_world_shader.py --skate2` (`SKATE2_PROGRAMS`): functions
  `s3_world_skate2_<program>` in world_native.glsl, switch ids `program_id("skate2/" + program)`. They are in the sealed
  map_world module with Skate 3's (section 8). `SKATE3_HAS_SKATE2_PROGRAMS` gates the game side.
- **Wired first (7 programs, 37,255 of ~43,000 Skate 2 materials = 86 %):** defaultenvironment, alphatestdefaultenvironment, tree,
  treeanimate, baseincandescent, baseenvironment, decalenvironment (`_defaultPS`).
  `viewer/src/retail_world.cpp apply_skate2_programs` fills each material's bank row: 0..3 m_params[0], 4..7
  g_envattributes[2], 20 / 21 / 22 macroOverlayUVScale / detailNormalUVScale / macroOverlayOpacity (base, decal), 24 the
  program, 25 the layout, 31 'S2PG', 32 diffuse, 33 lightmap, 34 normal, 35 specular, 36 decal, 37 detail, 38 macrooverlay,
  44 i_chromaticity (new role), 88..91 i_monoLightmap_Dot (the material's lightmap channel as a vector). map.frag layouts
  (RECOVERED from the translated vertex listings): 9 default / alphatest (o1 position, o2 fog, o3 dot), 10 tree / treeanimate /
  incandescent (o1 fog, o2 dot), 11 base (o1..o3 N / T / B with the three scalars in w as Skate 3's, o4 position, o5 fog, o6
  dot), 12 decal (o5 decal uv, o6 fog, o7 dot). `SkateMaterial::skate2_program` keeps the material native in visual_map (its
  Skate 2 lightmap flag stays: Performance Mode's plain path) and gives it its environment cube.
  Skipped (stay on the stand-in): 64 materials with a texture missing, 11 without a cube strip.
- **Inputs that are the port's, not Skate 2's (PROVISIONAL):**
  - *Cascade shadow.* Skate 2's programs address a two-cascade atlas with their own offsets and depth row; the port renders
    Skate 3's three-cascade atlas. Their `shadowTexture_CSM0` fetch returns the port's own lit fraction instead
    (`s3_world_s2csm_grad` -> `s3_environment_csm`), their CSM rows zero: every wired program takes
    `saturate(1 - coverage + [depth test])`, which is then that fraction. `shadowTexture_World` -> the world-shadow depth.
  - *Output x 1.41.* The stand-in paths' `tone_out` carries Skate 3's postfx gain (x 1.41) and bloom.frag applies it again, so
    San Vanelona has been drawn 1.41 x brighter on screen than Skate 2's own math gives at exposure 1 (Skate 2's PostFX auto
    exposure is not ported; SKATE2_WORLD.md 3b). Skate 2's programs get the same x 1.41 on their output (map.frag, layouts
    9..13), so they sit with the materials still on the stand-in; both go when its exposure is ported. Found by measuring:
    every base / decal surface was 0.74 x in display space, lit or shaded (not the shadow: sun off identical; not m_params
    (0.4, 1, 0, 0); not the macro overlay: contrast 0 moved it one level). A x 1.9881 exposure instead matched the mean but
    flattened bright detail (the tone curve's shoulder), so the gain is after the tone, as the stand-in's.
  - *g_vLightDir* = the frame's Skate 2 sun (`s2_world_light_dir`, host_sun when w = 1), as the characters' bank sun.
  - *g_ViewDotLight* (the tree programs' light by view): Skate 2's own `rendering/default` fields (direction 0.5, 0, -0.879,
    response 0.5 / 0.2, y 0.2, z 0.4), read by the same hashes as Skate 3's.
  - *Fog.* Their fog interpolator is Skate 2's own vertex fog, evaluated per pixel by the stand-in path's `s2_fog` (the same
    formula as their VS listings) while the frame carries Skate 2's fog; else off (0, 0, 0, 1).
- `SKATE3_SKATE2_PROGRAMS=0`: none (the look before; 0 px against the build before at the Waterfront).
- **Four more (2026-12-14, 11 programs, 40,934 materials = 95 %):** vertexanimate (203; layout 10, the tree program without its
  light floor), advertisement (394) and transparentenvironment (2,208 of 2,226; one shared VS = layout 13: o1 the vertex
  normal, o2 position, o3 fog, o4 dot), decalzbias (874; layout 11 without the scalars). `apply_skate2_programs` has a table
  an effect: layout, whether m_params[0] is read, and its inputs beyond diffuse / lightmap / chromaticity (N normal, S
  specular, D detail + overlay + the three scalars, C decal, E the cube). decalzbias and transparentenvironment stay in the
  blend pass; decalzbias's ALPHATEST >= 16 (FLAG_SKATE2_DECAL) now tests the alpha its program writes. With the Graphics
  Overhaul's glass response on, the host's glass path still takes family 16 (as it does over Skate 3's programs).
  PROVISIONAL (HOST): the district reader decodes the authored tangent frame only for environment.default / .decal /
  .reflective (world_district.cpp `retail_frame`): decalzbias runs with a zero frame (its mapped normal is the vertex
  normal: no normal-map relief), and layout 13's normal is the port's face-averaged one.
  `SKATE3_SKATE2_SKIP=effect,effect` leaves those effects on the stand-in (A/B by program, no rebuild).
  Checked: the three spots above barely show them (Waterfront 0.06 % of the pixels against 7 programs, the park 0, the Pure
  park 0.06 %); downtown (F_DT_Downtown 230, -38.1, 421 yaw 81.8; F_DT_MangoPlaza 209.5, -43.1, 671.4 yaw 51.8) and City Hall
  (1364.9, 32, 232.7 yaw -30) programs off against on: 77 % / 83 % / 60 % of the pixels; the pre-pass exact (0 px); 0
  validation messages. Seen: brick paving with its relief, lit lamp globes, the skater's shadow subtle in shade and plain in
  the sun (the program mixes the lightmap toward its shadow colour only where the baked light is above 0.04; the stand-in drew
  a strong blue shape everywhere: what looked like a lost paint decal at Mango Plaza was that shadow, found with the skip
  switch), far towers brighter (they reflect their cube now). **Sunlit pale ground blows out further** (City Hall's plaza is
  nearly white, its tile pattern lost; it was already clipping on the stand-in): Skate 2's own math gives 0.87 before any
  gain there at exposure 1, so this is the missing exposure, not a program. Skate 2's exposure is the next thing to port.
- **Checked** (RTX 4070 Ti SUPER, 2560x1440 hidden, `--mods off --no-aa`, tick-paced stills at `--max-frame-rate 90`, the whole
  set and the frame's variant warm; 3,686,400 px):
  - `SKATE3_SKATE2_PROGRAMS=0` against the build before: **0 px** (Waterfront start).
  - Programs on against before: Waterfront 54.6 % of the pixels, the park (517, -27, 197) 72.7 %, the Pure park (975.5, -59.85,
    948, yaw 320) 47.1 %. Mean display colour of the Waterfront plaza: shaded ground (50.5, 71.0, 89.2) -> (55.7, 74.6, 91.3),
    the sunlit strip (201.6, 201.2, 182.5) -> (204.8, 204.0, 186.6). New with the programs: the windows reflect their cube,
    the ground carries the macro overlay's mottling and normal-map relief, the park's path its leaf decal, the park lamp is
    lit (incandescent.default m_params (0, 10, 0, 0)), the Pure park's painted ground the sun's specular streak (looking
    into the sun), foliage darker (g_ViewDotLight 0.3..0.7 of the lightmap by view, Skate 2's values).
  - The alpha-tested depth pre-pass (PERFORMANCE.md 17) with Skate 2's tree / treeanimate / alphatest programs (their oC0.w is
    the i_diffuse alpha too: ids added to `s3_diffuse_alpha_program`): on against `SKATE3_ALPHA_PREPASS=0` **0 px** at the
    Waterfront and the Pure park.
  - Performance Mode (config `performance_mode = on`, its own set 0x3ffffd) against the build before: **0 px** (the programs
    step aside there: `performance_world`).
  - 0 validation messages, clean shutdowns; ctest 258 / 258.
- **Trap (measuring):** `perf_run.ps1` piped to `Select-Object -First 1` is stopped before it clears the env vars it set, so a
  switch leaks into the next runs of the same PowerShell call (three stills were taken with the programs off that way and
  retaken). Take its output into a variable.
- **Not checked:** against retail Skate 2 pictures (none here: the strength of the sun's streak, the darker foliage, the
  macro overlay are Skate 2's own math on the port's inputs above); Skate 2's DLC worlds; the first-boot stand-in set on San
  Vanelona (the same `performance_world` path as Performance Mode); the frame time.
- **Left** (materials still on map.frag's stand-in): baseterrain 798 + decalterrain 15 (the port's own terrain path,
  SKATE2_WORLD.md 3d), building_ceiling_worldspace 375 (needs i_floorCount / i_floorHeightMeters and i_diffuse2),
  zbiasincandescent 151 + backlit 99 + transparentincandescent 5 (ONE / ONE additive: how the port draws them first), ocean 85,
  scrollincandescent 38 (its UV scroll against map.vert's), water 14 + flowingwater 13, videoscreen 2, 93 materials short of an
  input; the sky (sky_defaultPS / sky_simplePS); every character, vehicle and living-world program; the tangent frames for decal.default; its own cascade layout. Then Skate 1 (107
  programs, a small reader change first, section 6).

## 11. Skate 2's exposure (built 2026-12-14, session "performance bugs")

Section 10 left San Vanelona's sunlit pale ground blown out and a provisional x 1.41 on the programs' output. Both came from
one missing thing: Skate 2 sets its exposure every frame from the picture (PostFX auto exposure), and the port drew its world
at a fixed 1. The stand-in paths hid that with a doubled postfx gain (tone_out's x 1.41 and bloom.frag's again), which is
about what an exposure of 1.9 does to a shaded surface (sqrt(1.9) = 1.38) and far too much in the sun.

- **The rule** (RECOVERED through the Rust port, `skate 2 rust rewrite\apps\skate2-pc\src\render_postfx_math.rs`:
  PostFX::Tonemap 0x82828f68 / 0x82829248): once a 60 Hz step
  `exposure = clamp(((target - luminance) x damping + 1) x exposure, min, max)`. The luminance is read from Skate 2's 32 x 16
  bloom surface (its alpha: dot(saturate(colour^2), (0.3, 0.4, 0.3)) of the scene before the post effects), each texel
  weighted (x y)^2 with x = column / 16, y = row / 8, the sum / 512: the bottom right of the picture counts most, the top
  row and left column not at all (the game's own weights; a white screen reads 1.54).
- **The tuning** (read from the user's Skate 2 `skater.vlt` at run time, class `rendering`, fields target
  0x1458F4FD2118E6CF, min 0x971D1DC6E522CF09, max 0xA3BC00DBC916B065, damping 0x9807FA11BF89A40E): the default set
  0x2B00CF9BB190CE8D = target 0.25, min 0.1, max 2, damping 0.15. The area's set comes from the WorldPainter layer
  **eExposure** (layer 17, GUID word 0x1B, 517 tiles in San Vanelona) at the camera, as the colour cube / fog / sky do
  (`assets/skate2_grade`, palette names `exp_*`), each value blended in over 5 s: Waterfront `exp_bright` (0.25, 0.5, 1.9,
  0.15), downtown and Mango Plaza `exp_lessbright` (0.2, 0.65, 1.7, 0.15), City Hall `exp_oldtown` (0.25, 0.3, 2, 0.15).
- **Port.** Renderer: `FrameParams::scene_meter` -> `record_scene_meter` blits colour_image (the scene as the scene pass
  left it: before bloom, the x 1.41 and the grade) to a 32 x 16 image with one linear blit and copies it to the frame slot's
  buffer; `read_scene_meter` takes it when the slot comes round (a few frames old, as the game's surface is delayed);
  `VulkanRenderer::scene_meter` hands out the newest. HOST: one blit (four texels a cell) stands for Skate 2's bloom chain
  average, and the square is taken after it. Not recorded for a photo's off-screen picture. DebugViewer (`Skate2Exposure`):
  the sets, the luminance (the user's EV offset divided out), the step, `params.world_exposure`; `params.skate2_tone` on, so
  the stand-in paths use Skate 2's tone without their extra gain, and map.frag's x 1.41 on the programs' output (layouts
  9..13) applies only while that is off. Skate 2's sky program multiplies by the same exposure (sky_defaultPS c3.x; the
  port's sky already did). `SKATE3_SKATE2_EXPOSURE=0` (HOST A/B) = the fixed 1 and the gains of before;
  `SKATE3_EXPOSURE_TRACE=1` logs exposure and luminance every 30th frame.
- **Checked** (as section 10: 2560x1440 hidden, `--mods off --no-aa`, tick-paced stills, 1500 frames so the exposure settles):
  - Off switch against the commit before: **0 px** (Waterfront start).
  - Settled exposure: Waterfront start 1.9 (its max; luminance 0.074: shaded ground), Mango Plaza 1.7 (its max), downtown
    1.38 (luminance 0.199 at target 0.2), City Hall 1.13 (0.251 at 0.25), the Pure park (975.5, -59.85, 948, yaw 320,
    `exp_bright`) 1.60 (0.249 at 0.25).
  - City Hall: the marble plaza shows its pattern again (it was white); downtown and Mango Plaza: the sunlit towers keep
    their windows; shaded ground and walls about as before (the doubled gain equalled an exposure near 1.9 there). The
    Waterfront start's sky is brighter: white around the sun's glow, where it was yellow (exposure 1.9 on a sky drawn at 1
    before). The Pure park (the user's retail framing, SKATE2_WORLD.md 3e): the sun's streak on the blue ground keeps its
    texture, the sky a paler yellow-white haze, its clouds fainter.
  - 0 validation messages, also with the default anti-aliasing; University draws no meter (no `SKATE2_EXPOSURE` line).
    Performance Mode with `--validation`: one message, the same with the exposure off (a vertex output at location 2 with
    no fragment input, "not invalid": that mode's own pipeline, not looked into here).
  - ctest 258 / 258.
- **Trap (measuring):** with the exposure on a still is no longer exact run to run (the meter arrives a few frames late and
  the exposure keeps creeping: two runs of one exe differed in 0.9 % of the pixels by <= 3 levels at City Hall). Exact
  compares of anything else in San Vanelona: `SKATE3_SKATE2_EXPOSURE=0`.
- **Not checked:** against retail Skate 2 pictures (none here). Evidence for the direction only: SKATE2_WORLD.md 3f found
  retail brighter than the port at exposure 1 with Skate 2's tone, at the Pure park. The white sky at the Waterfront start is
  Skate 2's own sky math at the exposure its meter rule gives for the port's picture; if the port's shaded ground is darker
  than retail's, retail's exposure there is lower and its sky less white. Skate 2's DLC worlds. The bloom's own per-area
  sets (WorldPainter layer 18, `rendering_bloom`) are not read: the bloom keeps the port's values.

## 12. Skate 2's lit-sign variants (built 2026-12-14, session "performance bugs")

Four more of section 10's programs: `scrollincandescent` (38 materials, incandescent.backlituvscroll), `zbiasincandescent`
(151, incandescent.incandescentzbias), `zbiasincandescentbacklit` (99, incandescent.backlitzbias), `transparentincandescent`
(5, incandescent.transparent). 15 programs, **41,227 materials** on Skate 2's own programs.

- Their pixel programs are baseincandescent's math (diffuse^2 x (light x m_params.x + 1) x m_params.y, fog, tone) with oC0.w
  written; their vertex programs give baseincandescent's interpolators (layout 10). scrollincandescent's UV scroll was already
  map.vert's (bank words 28 / 29).
- **Render states** (RECOVERED, each effect's .xml in render.big), set by `apply_skate2_programs` on the material:
  zbiasincandescent and transparentincandescent blend ONE / ONE with no alpha test (`SkateMaterial::skate2_additive` ->
  alpha_mode 2, HOST family 43 `host_family_additive`: drawn with the glow cards' ONE / ONE pipeline after the sorted blend
  list); zbiasincandescentbacklit is opaque with ALPHATEST >= 16 (alpha_mode 1, cutoff 16 / 255); both zbias effects DEPTHBIAS
  -0.0001 (`skate2_zbias` -> the decals' pull, visual_material_flags::skate2_decal; map.frag's 16 / 255 decal discard skips
  family 43).
- **Culling by the effect** (`skate2_culls_back`): every wired Skate 2 effect names CULLMODE FRONT (the port's culls_back)
  but tree / treeanimate / vertexanimate. The renderer's list goes by Skate 3's collection names, which lack Skate 2's
  decal.default, incandescent.incandescentzbias and incandescent.backlitzbias, so those drew two-sided. Found on the first
  still: the ONE / ONE sign added its own mirrored back face over the lettering.
- **Seen** (the "FITNESS & RACQUET" sign by the Waterfront start, fixed camera 781.5, -55, 900 looking at 773.5, -55.2, 900;
  `SKATE2_PROGRAMS nearest the spawn` logs such a mesh's bounds): on the stand-in a black card with dim blue letters; now
  bright cyan-white neon letters and no card (m_params (0, 10, 0, 0): ten times the squared texel, added).
- **Checked** (exposure off for exact compares, section 11's trap): the four effects skipped
  (`SKATE3_SKATE2_SKIP=scrollincandescent,zbiasincandescent,zbiasincandescentbacklit,transparentincandescent`) against the
  commit before **0 px**, also with the culling by effect on every program (Waterfront start); skipped against on 4.1 % of the
  pixels there (the signs and their glow). 0 validation messages with and without anti-aliasing; ctest 258 / 258.
- **Changed for Performance Mode and the first-boot stand-in too:** those materials keep the stand-in shading there but now
  with these blend states (the sign: dim blue letters, no black card; seen).
- **Trap (measuring):** one Performance Mode run adds its set (0x3ffffd) to the scratch folder's `local\cache\map-variants.txt`,
  so every later start compiles it ahead, and with `--validation` its depth pre-pass pipeline (map.vert + depth_only.frag:
  the `material` output at location 2 has no fragment input, "not invalid") reports one message on any map. Section 11's
  Performance Mode message is the same one. Remove the line to measure the default set alone.
- **Left:** building_ceiling_worldspace 375 (baseenvironment's VS with the three scalars in o7; needs i_floorHeightMeters,
  i_floorCount, i_diffuse2), ocean 85, water 14 + flowingwater 13, videoscreen 2, terrain (the port's own path), the sky,
  characters and vehicles; then Skate 1.

## 13. Skate 2's building interiors (built 2026-12-14, session "performance bugs")

`building_ceiling_worldspace` (375 materials, building.default): the rooms drawn behind a building's windows from the view
ray, the floor height and the floor count. 16 programs, **41,602 materials** on Skate 2's own programs.

- Its vertex program is baseenvironment's with the three overlay scalars moved to o7, which its pixel program never reads:
  layout 11 as it stands. New inputs: `i_diffuse2` (ROLES, bank word 45), `i_floorHeightMeters` / `i_floorCount` (.x of bank
  60 / 92; the material's own float parameters `floorHeightMeters` / `floorCount`, which the district reader now keeps for
  Skate 2's float records; the Waterfront gym: 2 m, 1 floor), `g_vViewPos` (the camera), the environment cube, and the
  cascade bridge of section 10.
- **Render state:** the effect names no blend and no alpha test and the program writes oC0.w = 0. The reader's guess from the
  material's parameters had made all 375 see-through, so with the program's own alpha the glass was not drawn at all (first
  still: one looked through the building). `apply_skate2_programs` makes them opaque, as the effect states.
- **Seen** (the gym's windows by the Waterfront start, fixed camera 781.5, -56.5, 912 looking at 773.3, -57.5, 912;
  `SKATE2_PROGRAMS nearest the spawn, building ceiling` logs the mesh's bounds): the stand-in drew flat blue panes; now each
  pane shows a ceiling with light strips that shift with the view.
- **Checked** (exposure off): ceilings skipped (`SKATE3_SKATE2_SKIP=building_ceiling_worldspace`) against the commit before
  **0 px**; skipped against on 2.2 % of the pixels at the Waterfront start (the gym's windows), 3.3 % downtown (the towers'
  windows; nothing see-through). 0 validation messages (anti-aliasing on); ctest 258 / 258.
- **Not checked:** against retail Skate 2 pictures. The reader gives building.default no authored tangent frame (section 10's
  PROVISIONAL note), so the glass's normal map relief is the vertex normal's.
- **Left:** baseterrain 798 + decalterrain 15 (their own programs: i_specular2, i_diffuse2UVScale, two m_params rows; today
  the port's hand-written two-layer path), ocean 85, water 14 + flowingwater 13 (the PCA wave inputs), videoscreen 2, the sky.
  Skate 2's character and vehicle programs draw nothing in the port (its skater is Skate 3's; the living world is removed).
  Then Skate 1.

## 14. Skate 2's terrain (built 2026-12-14, session "performance bugs")

`baseterrain` (798 materials: the parks' grass, hills and rock) runs Skate 2's own pixel program. 17 programs, **42,400
materials** on Skate 2's own programs. Until now it drew on the port's hand-written two-layer blend (SKATE2_WORLD.md 3d),
which has no lighting from the normal maps and no specular.

- Its vertex program is baseenvironment's plus o4.w = i_diffuse2UVScale: **layout 14** (11 with bank word 23 in inputs[4].w).
  New input `i_specular2` (ROLES, bank word 46; the district reader binds a Skate 2 material's `specular2` like its
  `diffuse2`). It samples ten textures: both layers' diffuse / normal / specular, the macro overlay, lightmap, chromaticity
  and the cascade bridge.
- **One bank row for two paths.** The hand-written path's row (`apply_skate2_terrain`, 'S2TR' in word 31, words 0..14) stays
  as it is, because Performance Mode and the first-boot stand-in still draw from it; the program's words go beside it (20..27,
  32..46, 88..91), and the generator reads this one program's m_params[1] / m_params[0] where that row already has them (0 /
  4) (`g_envattributes[2]` is a constant: only its .x, the frame's exposure, is used). map.frag skips the hand-written blend
  while the program draws.
- **Seen** (the park, `--spawn 517,-27,197`): the hill behind the lamp had a smooth mottled green; now it has the grass and
  dirt relief of its normal maps under the sun, darker in the hollows.
- **Checked** (exposure off): terrain skipped (`SKATE3_SKATE2_SKIP=baseterrain`) against the commit before **0 px**
  (Waterfront start); skipped against on 10.3 % of the pixels at the park, 0 at the Pure park (no terrain in view);
  **Performance Mode with the program wired against skipped: 0 px** at the park (the hand-written row is untouched);
  0 validation messages; ctest 258 / 258.
- **Tried and taken out again (2026-12-14):** `videoscreen` showed its placeholder picture until section 16 gave it its
  real one. `decalterrain`
  (15 materials; decalenvironment's VS with baseterrain's o4.w, a layout 15 = 12 + bank 23, i_decal in place of
  i_specular2): it compiled and ran, but none of its patches could be put on screen from three cameras at its first vertex
  (1133.2, 175, -1078.3; on against skipped 0 px each time), so it stays on the hand-written path until one is found.
  `SKATE2_PROGRAMS <shader> ... at x,y,z` now logs where each wired shader's first material is.
- **Water (found, not built):** Skate 2's cPCAWaterAnimationData tables (the Rust port's render_water_constants.rs, 810
  words from its executable) are byte-identical to TU3's, which the port already loads (retail-water.s3water), so
  `s3_frame.water_pca` serves Skate 2's programs as it is. Their VS: ocean = layout 9 + o4.x = i_macroOverlayUVScale; water
  = layout 9; flowingwater = layout 11. Today San Vanelona's sea and ponds run Skate 3's ocean / water programs with
  Skate 3's vault values (same collection names). To do with it: Performance Mode keeps water programs by id
  (`s3_performance_keeps`, `s3_performance_world_program`), the district reader gives water / ocean materials no lightmap
  slot, and m_params rows 1..3 go to bank 48 / 52 / 56.
- **Left:** decalterrain 15 (above), the sky (the port's hand copy of sky_defaultPS is the same math). Water: section 15;
  the video screens: section 16. Then Skate 1.

## 15. Skate 2's water (built 2026-12-14, session "performance bugs")

`ocean` (85 materials), `water` (14) and `flowingwater` (13) run Skate 2's own pixel programs. Until now San Vanelona's sea,
ponds and falls ran **Skate 3's** ocean / water programs with Skate 3's vault values (the collections share their names).

- **Wave tables.** Skate 2's cPCAWaterAnimationData tables (30 frame means + 30 x 24 weights; the Rust port's
  render_water_constants.rs, exact bits from its executable) are byte-identical to TU3's, which the port already loads
  (retail-water.s3water, 3,240 bytes compared), so `s3_frame.water_pca` serves these programs as it is.
- **Inputs.** Vertex programs: ocean = layout 9 plus o4.x = i_macroOverlayUVScale (**layout 16**, bank 20); water = layout 9;
  flowingwater = layout 11. m_params rows 1..3 at bank 48 / 52 / 56 (ocean 3 rows, the others 4); i_normal2 bank 40; the
  environment cube; g_fAnimationTime and g_vViewPos as Skate 3's programs take them. All three are opaque in their effect.
- **The two sea materials without a lightmap** (HOST): on Skate 2's ocean too, lit white (texture 0, the grey channel
  vector), the choice their Skate 3 rows had; the sea is one program.
- **Performance Mode** keeps water programs by id: the generator emits `S3_SKATE2_WATER`, `s3_skate2_water()` and
  `s3_skate2_water_program()` for map.frag's `s3_performance_keeps` / `s3_performance_world_program`.
- **Seen** (2560x1440 hidden, `--mods off`): the bay from above the Waterfront (fixed camera 786, 20, 882 looking at 1300,
  -60, 1300): Skate 3's program drew the sea a flat grey-brown; Skate 2's is blue with its wave normals, paler toward the
  horizon (exposure settles at 0.89 in that bright view). A fountain (camera -97, -23, 644 looking at -105.5, -27.8, 636.3):
  both are blue water; Skate 2's pool is lighter with stronger highlights, its falling sheets darker. Performance Mode at
  the fountain draws the same water (seen). With the mods at their defaults (the Water Shader mod draws the sea itself)
  skipped against on differs in 0.15 % of the pixels of the bay view.
- **Checked** (exposure off): `SKATE3_SKATE2_SKIP=ocean,water,flowingwater,videoscreen` against the commit before **0 px**
  (Waterfront start); 0 validation messages (mods off and default); ctest 258 / 258.
- **Not checked:** against retail Skate 2 pictures; the stream at 1169.6, 173.9, -1064.9 only as a number (1.2 % of the
  pixels changed, not looked at closely).

## 16. The arena's video screens (built 2026-12-14; user: "implement the jumbotron board its meant to, show like the players camera implement from retail")

Skate 2's `videoscreen` effect (2 materials: the big event arena's screens) draws the player's own view.

- **Retail** (RECOVERED through the Rust port, apps\skate2-pc\src\gpu_renderer\main_target.rs): cModelInstance::Resolve
  0x82853de8 gives every effect scope named `videoscreen_default` PostFX's main render target (m_mainRt's colour texture) as
  its i_diffuse (0x82853f90..0x82854028), whatever the material binds (the arena's screens bind a placeholder, "JUMBO TRON
  TEMP"). ApplyFastUber 0x828469b8 renders the graded frame back into that target and resolves it before the HUD, so the
  screens show **the frame before, graded, without the HUD**. The target is 1152 x 640 (PostFX::Init 0x8284a908).
- **Port.** `apply_skate2_programs` adds one map texture `__video_screen` (1152 x 640, black) and puts its id in the
  videoscreen materials' bank word 32; they run Skate 2's videoscreen program (baseincandescent's interpolators, layout 10;
  unlit, m_params (0, 1)). The renderer finds the texture by its name at map load (`video_screen`) and
  `record_video_screen` blits the finished game picture into it once a frame, after the post effects and before the lens /
  replay looks and the UI, then rebuilds its mips (`record_rgba_update` with a blit for mip 0). The next frame's scene samples
  it. HOST: the frame's central 16:9 view (other window shapes show more around it); rows flipped, a map texture's rows
  being stored bottom-up. Not written for a photo's off-screen picture. The texture is dropped again when no material uses it.
- **Seen** (fixed camera -42.7, 27.7, -2078.9 looking at -54.7, 25.7, -2090.9): the screen shows the camera's own picture of
  the arena, upright and unmirrored, a little brighter than the scene (the program squares it and the frame's exposure and
  post effects apply once more, as in retail). It was dark on the stand-in path.
- **Checked:** 0 validation messages (anti-aliasing on, at the arena); University has no such texture (no log line).
- **Not done:** Performance Mode and the first-boot stand-in leave the screens dark (their plain path, as before). TU3 has a
  `videoscreen` effect too (incandescent.videoscreen): not looked at here.

## 17. Skate 2's sky (built 2026-12-14, session "performance bugs")

Skate 2's own `sky_defaultPS` draws the dome in place of map.frag's hand copy of it. 22 Skate 2 programs.

- The generator gives this program the frame's inputs: m_params = the WorldPainter sky blend (`skate2_environment[2]` / `[3]`,
  material_sky/default's while the frame has none), the sun the sky step used (the host sun, never flipped below the
  horizon, else the row's), the exposure the frame's alone. It emits `S3_SKATE2_SKY`.
- map.frag's Skate 2 sky step calls it with sky_defaultVS's interpolators (o0 the uv, v clamped as sky.xml's CLAMP-V; o1 the
  dome's own position) on the sky row's textures (bank 32 gradient, 35 sun table, 37 clouds: the row the Skate 3 fill
  already wrote). The hand copy stays behind it for a build without Skate 2's programs. No C++ change.
- **Checked** (exposure off) against the hand copy: the bay view 0.5 % of the pixels, the Pure park 0.2 %, the Waterfront start
  0.3 %, each **<= 3 levels** (the sun table's and the tone's rounding); 0 validation messages; ctest 258 / 258.
  (At the Waterfront start a thin strip along the kerb changed by more: that is the sea of section 15, its two
  lightmap-less materials, seen under the kerb; with `SKATE3_SKATE2_SKIP=ocean` the picture is within 3 levels.)
- **Left in Skate 2's world:** decalterrain 15 (section 14), the video screens in Performance Mode (section 16). Its
  character and vehicle programs draw nothing in the port. Next: Skate 1.

## 18. Skate 1: groundwork (2026-12-14, session "performance bugs")

Nothing of Skate 1's draws differently yet. What is in place and what was found:

- **Its programs translate.** The disc's `big/render.big` (BIG4, RefPack; ISO byte 34,385,920, 2,106,338 bytes; a copy
  extracted to `<Native build>\skate 1 data\data\big\render.big`) holds `data\render\shaders\final\<stem>.psh.o` (107) and
  `.vsh.o` (59) and 134 effect files `data\render\<effect>.fxml`. The objects are Skate 2 / 3's container with header word
  +12 = 0 in place of 0x24: no debug path block, the constant table starts at 0x24. `assets/src/xenos_shader.cpp` accepts
  that (name left empty) and `skate3_xenos_translate` takes `.psh.o` / `.vsh.o` entries and names them `<stem>_psh` /
  `<stem>_vsh`. All 166 translate (`skate3_xenos_translate <render.big> --all --out DIR --disasm`).
- **Which effect a material runs.** `load_skate1_district` now gives each material `__skate1_effect` (the first technique's
  effectName from Skate 1's attribute database, `read_skate1_material_rules`) and logs `SKATE1_EFFECTS`. An effect's .fxml
  names its vertex and pixel program and its blend / depth / rasterizer / sampler states.
- **Census** (San Van, 33,0xx materials, 57 effects; `stencil*` effects share the plain effect's programs): by pixel
  program: lightmap 11,341, specnormalmap 4,680, environmentmap 3,565, d3s1n2uv3 2,264, tree 2,026, environmentsimplemap
  1,559, decalground 1,438, transparentlightmap 775, detaillightmap 645, detailspeclightmap 642, diffusezclip 486,
  groundlayereddiffuse 383, decal 354, decalspec 348, decalterrain 337, specmap 329, environmenttransmap 270, diffuse 235,
  detailnormallightmap 198, terrain 196, decallightmap 142, specnormaltransmap 141, decalenvironmentmap 112, incandescent
  105, trafficlightmaterial 104, glare 101, and 16 smaller ones. By vertex program the first group needs no tangent frame:
  `vtx_uv_lm_pos` / `vtx_uv_lm` (lightmap, transparentlightmap, tree: 14,142 materials); `vtx_n_uv_lm_pos` needs the
  normal (environmentsimplemap, specmap); `vtx_tbn_uv_lm` / `vtx_decal_tbn` need the tangent frame, which the district
  reader does not keep for Skate 1 (nor a vertex colour).
- **What `lightmap` computes** (its source, `skate 1 codebase\Skate 1 Shaders\Source\xbox2`; the compiled object has
  SHADOWMAPNEW on): lm = dot(four lightmap taps, monoLightmap_Dot) / 4; under the cascade shadow lm = lerp(min(lm,
  shadow_color.x / 2), lm, lit); colour = ambient_color + diffuse x palette x lightmapLUT(lm) x diffuse_scale; fog
  (fog_near_taper_max, fog_colour); x exposure.x; alpha = a bloom brightness. No sqrt tone: Skate 1 writes display values, so
  a translated program's colour is divided by the 1.41 this port's last pass multiplies in (as the stand-in is).
  CSM_ShadowMap_PS takes (depth, strength) from its atlas and returns 1 - strength x fade when the depth test fails: the
  bridge of section 10 (depth -1e30, strength 1 - the port's lit fraction, the fade off through shadow_bias) fits it.
- **Checked:** San Vanelona (Skate 2) still against the sky commit **0 px**; Skate 1's world loads as before (0 validation
  messages); ctest 258 / 258.
- **Next:** the bank rows and layouts for lightmap / transparentlightmap / tree (CMake `SKATE1_RENDER_BIG`, generator
  `SKATE1_PROGRAMS`, `apply_skate1_programs`), the values of ambient_color, shadow_color, the fog and the palette from Skate
  1's `rendering` / `material_model` collections (field names are hashes there: to match by hashing the names).

## 19. Skate 1's first programs: lightmap, transparentlightmap (built 2026-12-14, session "performance bugs")

**12,112 of San Van's materials** (lightmap 11,337, transparentlightmap 775) run Skate 1's own pixel programs.

- **Constants by name.** Every constant of a Skate 1 pixel program is the same-named Vector4 field of the material's
  `material_model` collection (the generated class header in the source dump lists them: ambient_color, diffuse_scale,
  exposure, fog_colour, fog_near_taper_max, palette, shadow_bias, shadow_color, the spec_* set, normal_map_brightness ...),
  resolved through the collection's parents. `Skate1MaterialRule::constants` holds the ones the wired programs read
  (since section 20: the names in `viewer/src/skate1_programs.inc`, each program's own slot order).
  Read from the disc: fog_near_taper_max (70, 0.001, 0.45, 0.7) and fog_colour (0.713, 0.767, 0.897) on most (Skate 1 has
  a distance fog, up to 45 %, that the stand-in never drew), shadow_color.x 0.49, shadow_bias (-0.0005, 10, 25, 0.002) (its
  cascade shadow fades out 25 to 35 m from the camera), diffuse_scale 1.7, exposure (1, 1, 0, 0), palette white but tinted
  on the `pNNlightmap` collections, ambient_color 0 on most.
- **The effect's programs.** `Skate1MaterialRule` also carries pass 0's vertex program, pixel program and blend state from
  the effect's .fxml. A program is wired by its pixel program's stem and only with the vertex program its layout expects.
- **Build.** CMake `SKATE1_RENDER_BIG` (default `<Native build>/skate 1 data/data/big/render.big` when it exists) ->
  `generate_native_shaders.py` (fifth argument) -> `shader-math-skate1/` -> `generate_world_shader.py --skate1`
  (`SKATE1_PROGRAMS`; functions `s3_world_skate1_<stem>_psh`, ids `program_id('skate1/<stem>_psh')`);
  `SKATE3_HAS_SKATE1_PROGRAMS`. Without the file: the stand-in paths, as before.
- **Generator, for `skate1_`:** texture names to the bank's slots (`SKATE1_ROLES`: lightmapLUTTexture in i_chromaticity's
  word 44, `transparent` in i_noise's 39); vViewPos the camera; monoLightmap_Dot bank 88 (the channel vector, as Skate 2's);
  its three cascades' rows zero with the shadow fetch bridged as Skate 2's (CSM_ShadowMap_PS reads (depth, strength): -1e30
  and 1 - the port's lit fraction give 1 - (1 - lit) x its own distance fade); exposure.x = the material's x the frame's.
- **Viewer.** `apply_skate1_programs` (retail_world.cpp; called for a Skate 1 world after the Skate 3 fill): the rules by
  shader name, bank rows 48.. the constants, 24 the program, 25 the layout, 31 'S1PG', 32 diffuse, 33 lightmap, 39
  transparent, 44 the ramp texture the loader already makes (`__skate1_ramp`), 88..91 the channel vector.
  `SKATE3_SKATE1_PROGRAMS=0` = before (0 px); `SKATE3_SKATE1_SKIP=stem,...` leaves programs on the stand-in.
- **map.frag.** Layout 20 = vtx_uv_lm_pos (TEXCOORD0 uv + lightmap uv, TEXCOORD1 the world position, TEXCOORD2 Fog = (world
  y, length(view position.xz))); the program's colour / 1.41 (Skate 1 writes display values; the port's last pass multiplies
  1.41 in). HOST: the fog distance is the distance to the camera, not the view's xz length (no camera axes in the shader);
  the ramp texture has a mip chain (retail's 32 x 4 LUT has none).
- **Seen:** the Library spawn looks as it did (0.4 % of the pixels differ: the stand-in was close); a long view over
  downtown (fixed camera 93, 5, 725 looking at 400, -40, 1000) differs in 2.4 %: the far `lightmap` buildings take the fog's
  haze. Materials on other programs keep the stand-in (no fog) until they are wired.
- **Checked:** programs off against the commit before **0 px**; San Vanelona (Skate 2) **0 px**; 0 validation messages;
  ctest 258 / 258.
- **Left, by what each needs** (materials): nothing new: layeredlightmap 15, diffuseanimmap 20 (the program scrolls its own
  uv: map.vert's scroll off for it), diffuse 235, incandescent 105, decallightmap 142, decal 354, glare 101, lightcone 21,
  trafficlight 104, diffusezclip 486 (proxyClipXZ). The vertex normal, vLightDir and the spec_* constants:
  environmentsimplemap 1,559, specmap 329, spectransmap 77. The view matrix: tree 2,026. **The tangent frame (the reader
  keeps none for Skate 1): 16,800** (specnormalmap 4,680, environmentmap 3,565, d3s1n2uv3 2,264, decalground 1,438 ...).
  Skate 1's auto exposure (rendering tonemap_*) is not run.

## 20. Skate 1: 24 more programs, the tangent frame, one brightness level (built 2026-12-15, session "performance bugs")

**29,627 of San Van's ~33,000 materials** now run Skate 1's own pixel programs (26 programs; 415 left out for a missing
texture).

- **One table.** `viewer/src/skate1_programs.inc`: one line a wired program, `SKATE1_PROGRAM(stem, vertex program, layout,
  "constants", "textures")`. `apply_skate1_programs` includes it (bank rows) and `generate_world_shader.py` reads it and
  checks every line against the translated program's own constants and textures: a wrong line fails the build. The i-th
  constant of a line goes to bank word `kSkate1Slots[i]` (48, 52 .. 84, 92, 0, 4, 12, 16, 20); this replaces section 19's
  fixed list (`kSkate1MaterialConstants` is gone, `read_skate1_material_rules` takes the names). Wiring another program =
  one line, when its layout exists.
- **Engine constants** (not material fields): vViewPos the camera, monoLightmap_Dot bank 88, vLightDir the frame's sun or
  bank 8..11 (Skate 1's `rendering` default LightPosition, toward the sun), animationTime the frame's water clock, the
  cascades' rows zero (shadow fetch bridged as section 19).
- **Layouts** (map.frag): 20 vtx_uv_lm_pos; 21 vtx_n_uv_lm_pos (normal, position, fog); 22 vtx_tbn_uv_lm and decal.vsh
  (N, T, B, position, fog); 23 vtx_decal_tbn (decal uv, N, T, B, position, fog); 24 vtx_decal (decal uv, fog, position);
  25 incandescent (fog).
- **The tangent frame.** Skate 1's meshes carry TANGENT and BINORMAL (11:11:10, as its TANGENT) and no NORMAL; its vertex
  programs make the normal as cross(T, B). `world_district.cpp` keeps them for `Rx2Layout::skate1`: normal = cross(T, B),
  the frame = B and the sign that gives T back. Self-checks, as district notes (`skate 1 frames: ...`, printed by the
  viewer): a T or B that is no direction on more than a quarter of a mesh's vertices (2 meshes of 33,153), and more than
  half of a mesh's triangles facing away from cross(T, B) (8 meshes; with the order of the components or of the cross
  wrong it would be most of them).
- **Programs now wired:** lightmap 11,337, specnormalmap 4,672, environmentmap 3,278, d3s1n2uv3 2,186, environmentsimplemap
  1,551, decalground 1,438, transparentlightmap 775, detaillightmap 645, detailspeclightmap 642, groundlayereddiffuse 383,
  decal 354, decalspec 344, decalterrain 337, specmap 329, environmenttransmap 269, detailnormallightmap 198, terrain 196,
  decallightmap 142, specnormaltransmap 141, incandescent 105, decalenvironmentmap 87, spectransmap 77,
  decalgroundlayereddiffuse 73, decaldetailspeclightmap 33, diffuseanimmap 20, layeredlightmap 15.
- **FOUND: the stand-in drew most of Skate 1 1.41 x too bright.** With these programs the plaza ground and most buildings
  come out darker than before (ground 52, 54, 65 -> 37, 39, 47). Not an input error: with the bump term, the specular
  terms and the cascade shadow each switched off the ground stays the same; the same materials drawn by section 19's
  `lightmap` program (which matched the stand-in on its own materials) give the same value; and per pixel the new picture
  is 0.71..0.73 x the old with no offset = 1 / 1.41. Every Skate 1 program has the same base term, cDiffuse x
  lightmapLUT(lm_val) x diffuse_scale; the stand-in had taken its / 1.41 (section 4 of SKATE1_WORLD.md) only on the
  `lightmap` effect's materials. All of Skate 1's world is now on one level, the game's at exposure 1. Skate 1's auto
  exposure (0.89 .. 1.31) is section 21.
- **Read from the source while checking:** environmentmap takes mask / 3 off the lightmap before adding the cube's
  reflection x fresnel (shiny walls are darker and take the sky); HackDiffuse_NDotL's light direction is
  normalize(167, 167, 1) in tangent space (normal_map_brightness.x = 167): it only draws the normal map's relief, 0 on a
  flat one (the normal maps are BC1, mean (127, 128, 249)).
- **Seen:** the Library spawn and the long downtown view: glass towers reflect the sky, pavement and walls show their
  normal maps' relief and sun speckle, far streets take the fog; decals (road markings, signs) sit as before.
- **Checked:** the new programs skipped (`SKATE3_SKATE1_SKIP`) against the commit before **0 px** (spawn and long view);
  0 validation messages; ctest 258 / 258. Not compared with a picture of the real game.
- **Left:** tree 2,026 (needs the camera's axes: its fog and wind use matV's z), diffusezclip 486 (proxyClipXZ), diffuse
  235, trafficlight 104, glare 101, lightcone 21, the 415 materials with a missing texture, Performance Mode (plain path).

## 21. Skate 1's auto exposure and its trees (built 2026-12-15, session "performance bugs")

**Exposure.** Skate 1's world now runs the game's own auto exposure, as Skate 2's does (section 11).

- **The rule** (Skate 1 source `sk8/code/render/PostProcessor.cpp`, the PostFX update): each frame it locks last frame's
  smallest bloom buffer, takes the mean of its alpha as the luminance, and sets
  `exposure = clamp(((tonemap_desiredluminance - luminance) x tonemap_damping + 1) x exposure, min, max)`, written into
  the material class's `exposure.x`, which every world program and the sky multiply their colour by (PS_Fog_Tone /
  PS_Fog_Bloom_Tone).
- **The tuning** (`rendering` collection 0x8D222C04395B48CC, the one its m_ToneMap holds; `read_skate1_tonemap`): desired
  luminance 0.3, min 0.89, max 1.31, damping 0.2 (characters the same range). The class's other tone map collection,
  0x5133EA95720CD990 (0.29 .. 0.9, characters 2 .. 4), is the X Games one and is not used here.
- **The luminance** was the open point of section 20's notes: the bloom programs are not in the shader archive but in the
  executable. Method: `default.xex` from the disc image, mapped with `skate3_xex_dump`; 23 pixel programs found by their
  container magic (0x102A1100); the bloom extract is the 0x27C-byte one at 0x821129B0 (constants `coefficients`,
  `sampleOffsets`): four taps averaged, rgb x saturate((alpha - threshold) / (1 - threshold)), and
  **alpha = saturate((0.3 r + 0.5 g + 0.2 b) x (0.5 + alpha))**. The scene's alpha is the world programs' brightness,
  saturate(dot(rgb, (0.3, 0.6, 0.1)) / 8) (+ the specular programs' spec bias). The two 0x200-byte programs after it
  average that down (the one at 0x82116C50 keeps alpha; the one at 0x82112C38 writes alpha 1 and cannot be the meter's).
- **The port** (`debug_viewer.cpp`): `skate1_meter_luminance` over the renderer's 32 x 16 scene meter (the scene before the
  last pass's x 1.41, so x 1.41), a static_assert on white / black; the step and state are Skate 2's (`Skate2Exposure`
  with `skate1`), no areas. The sky step multiplies Skate 1's sky by the frame's exposure too. HOST: spec bias left out;
  the meter is a sparse sample; stand-in materials take the exposure through Skate 3's tone path.
  `SKATE3_SKATE1_EXPOSURE=0` = the fixed 1 of before; `SKATE3_EXPOSURE_TRACE=1` prints it.
- **Seen:** at the Library spawn and over downtown the luminance reads 0.17 .. 0.24, under the 0.3 it wants, so the
  exposure sits at its maximum 1.31: the plaza ground is 50, 52, 62 (section 20: 37, 39, 47 at exposure 1; the old
  stand-in 52, 54, 65). The sky is 1.31 x brighter too and its clouds clip to white: the game's rule.
- **The sky's own constants** (collection `sky`, read with `skate3_district_check --skate1-attrib <data> material_model
  <field>`): sky_bloom_power_multiplier_base (3, 0.6, 1): brightness = pow(max(dot(sun, view), 0), 3) x 0.6 + 1, now
  drawn (map.frag's Skate 1 sky step: 1 away from the sun, up to 1.6 toward it); exposure inherited from `default` (the
  tone mapper's value does reach the sky); fog max 0; sky_bloom_intensity (0.096, 0.116, 0.122) = the sky's scene alpha
  (dot with its colour: about 2.7 x the world's / 8). HOST, open: the meter takes / 8 for every pixel, so a sky pixel
  reads up to a third darker than in the game and a view full of sky keeps a higher exposure than the game's would.
- **The user's brightness setting** (`exposure_ev`, HOST: a scale of light, in pc.extra.z with the world exposure). Found
  in the test folder, whose config has -1 (x 0.5): Skate 1 came out a quarter darker than the stand-in had it there.
  Skate 3's and Skate 2's shading scale light before the tone curve (about x 0.7 on screen); Skate 1's programs and sky
  multiply display values, so they took the whole x 0.5. `s1_frame_exposure` (map.frag) now gives them the frame's
  exposure with the user's part by its square root (s3_frame.host_exposure.y, as this shader's other gamma-space
  outputs), and the meter divides Skate 1's luminance by the same root. Checked: at 0 EV **0 px** against the commit
  before; at -1 EV the plaza ground is 35, 37, 44 on the programs and 37, 38, 46 on the stand-in.
- **The weather mod on program pixels** (found on the way). Its overcast step scales a baked pixel by cloudy / sunny read from the pixel's
  lightmap, but for a pixel its game's own program drew the stand-in inputs are skipped and that lightmap was 0: every
  such pixel took the flat overcast ratio (shade dimmed as much as sunlit ground; Skate 2's programs too, since section
  9). The decode is now a function, `host_foreign_lightmap`, the stand-in inputs call it and the weather step calls it
  for those pixels. Checked: Skate 2's stand-in picture before / after **0 px**; Skate 1's differs only in the sky (its
  sun term).

**Trees.** `tree` (2,026 materials: effects tree and stenciltree) runs its program: diffuse x palette x the lightmap
(one tap) x (dot(matV[2].xyz, normalize(Tree_Sunlight_Direction)) x Tree_Sunlight_Mid_Range.y + .x). The microcode reads
.z of registers c4..c6: the camera's right, up and forward z, dotted with a world-space direction (the game's own
mix-up, kept). Engine constants `matV[0..2]` = map.frag `s1_world_view_row` (from the frame's view-projection rows). The
foliage turns from the stand-in's blue-green to the lightmap ramp's warm green and shades with the view. 27 programs,
**31,653 materials**.

- **Checked:** exposure off + tree skipped against the commit before **0 px** (spawn and long view); 0 validation
  messages; ctest 258 / 258. Not compared with a picture of the real game.
- **Left:** diffusezclip 486 (its vertex program pushes depth, proxyClipXZ), diffuse 235 (a vertex colour = dot(sun,
  normal)), trafficlight 104 (the vertex program picks the lit uv from the lights' state), glare 101 and lightcone 21
  (billboards built in the vertex program), 415 materials with a missing texture; the sky's alpha in the meter; the X
  Games exposure set; Performance Mode (plain path).

## 22. Skate 1's last five programs (built 2026-12-15, session "performance bugs"; user: "Last 5 skate programs then we're done right?")

**32 programs, 32,600 of San Van's materials.** Every pixel program its world materials use is wired; 415 materials stay on
the stand-in for a missing texture.

- **diffuse 235, lightcone 21, trafficlightmaterial 104, glare 101** (layout 25: uv, fog; checked in the listings, the
  COLOR that diffuse.vsh writes is not read). diffuse and lightcone look their shadow up at the world's origin ("NO
  VPOS" in the source), so it only bites within 35 m of it. glare has no fog and no exposure. The table's vertex name may
  end in `*` (trafficlightmaterial_1 / _2).
- **diffusezclip 486** = the far city (DIST_ProxyWorld's pieces; layout 26: position, uv + lightmap uv, fog). Its
  proxyClipXZ rectangle is given as one nothing is inside: the district reader already leaves out the pieces of the loaded
  block (SKATE1_WORLD.md "Far city"). Its `kill` leaves spirv-cross as `demote;` (an extension): the generator writes
  `discard;`. Its materials bind their lightmap with no raster channel, so the reader gave them no channel and no ramp:
  Skate 1's `scopeman.cpp` takes `LightMapDot[m_uiImageChannel & 3]` whatever the field holds, 0xFFFF = entry 3, the grey
  (0.33, 0.34, 0.33); `apply_skate1_programs` does the same and takes any of the loader's ramp textures (their colours are
  equal). The far hills take the ramp, Skate 1's fog (45 %) and the exposure: paler than the stand-in drew them.
- **The glare's card** (glare.vsh; the only vertex program whose work the port's own vertex shader did not already do):
  each quad lies flat, 1 x 1 m, around its lamp; the vertex program turns it into a card facing the camera, centre + UV1.x
  (UV0.x - 0.5) right - UV1.y (UV0.y - 0.5) up, its depth the nearer of its own and the point UV1.x / 4 toward the camera.
  map.vert does it inside its uv-scroll step (the material flags have no free bit: glare sets uv_scroll with speeds 0) for a
  row with word 31 = 'S1PG' and word 30 = 1; UV0 / UV1 = the vertex's uv / lightmap uv with v flipped back (checked on the
  data: uv1 (2, -1) = a 2 x 2 m card). Seen: the Library sign's lamps are round glows, before flat streaks.
- **HOST, not reproduced:** lightcone.vsh turns the cone about its own origin (matWorld) toward the camera, and the reader
  bakes instances into the world (no pivot kept): the cones stand as placed. Traffic lights draw their unlit picture (no
  traffic state). diffusezclip.vsh's depth push (+ 0.01) is left out.
- **Checked:** the five skipped (`SKATE3_SKATE1_SKIP`) against the commit before **0 px** (spawn and long view); 0
  validation messages; ctest 258 / 258. Not compared with a picture of the real game.
- **Left for Skate 1:** (the 415 materials with a missing texture: section 23) the light cones' turn, the traffic lights' state, the
  sky's alpha in the exposure meter, the X Games exposure set, Performance Mode (plain path by design).

## 23. Skate 1: the last 415 materials (built 2026-12-15, session "performance bugs"; user: "do the games program directly please")

**33,015 materials, every one of San Van's world materials with a Skate 1 pixel program, run it.** None is left on the
stand-in for a texture.

- **94 named a texture the disc does not have** (89 a specular: fall_tree_trunk_s, metal_pipe02_s ...; 4 `lightmap`
  materials their diffuse, obj_metal_rusty_01_d; 4 decalspec have no specular parameter at all). Searched: the BAM and
  DIST_ProxyHulls streams (`skate3_district_check --skate1-textures`) and `data/content/textures` (missingtexture.rx2,
  globaltextures.rx2 = three UI textures, cubemap.rx2, particle / splash). The game's own answer, Skate 1 source
  `sk8/code/render/materials/scopeman.cpp`: a channel whose texture is not loaded is bound to
  `GfxMan->mMissingTextureAssetID` = "missingtexture.Texture" (sk8appman.cpp; `data\content/textures/missingtexture.rx2`,
  256 x 256). `read_skate1_missing_texture` reads it and `apply_skate1_programs` binds it for a needed texture that is not
  loaded (the binding itself, so the plain path shows it too).
- **321 bind a flat picture as the `environment` cube** (five pictures: trafficlight_b_e 256 x 256, trafficlight_a_e and
  semi_trailer_e 128 x 128, megapark_cubemap 1024 x 256, a placeholder `arrow` 64 x 64). The programs fetch it with
  texCUBE. **HOST, INFERRED:** what the console's cube fetch returns from a 2D texture is not known; here every face of the
  cube shows the whole picture (a flat texture has no slice for the face index to pick), as a six-face strip made once a
  picture (`flat_cube`: square faces of the shorter side, point sampled).
- The bank is addressed by index in `apply_skate1_programs` (these helpers append textures).
- **Seen:** traffic light poles, the bus shelter and the mega park's wood take their programs (0.05 % of the Library spawn,
  0.2 % of the long downtown view); nothing stands out.
- **Checked:** 0 validation messages; ctest 258 / 258. No "skipped" switch for these, so no 0 px comparison: the stills
  differ from the commit before only at those materials. Not compared with a picture of the real game.

## 24. The DLC worlds, and what no count had looked at (2026-12-15, session "performance bugs"; user: "double check the skate 3/2 dlcs don't need new shaders")

**The DLC packs need no shader of their own.** No pack holds a shader file (Skate 3's 9 packs, Skate 2's 6: no entry
named shader / .fxo / .fxml / _psh / _vsh / render), and every effect a DLC world's materials name is one the base
game's worlds name too.

**CORRECTION to 20..23 and 10..17:** the counts there ("none on the stand-in", "bar decalterrain") were the materials
the wiring code looked at. A material whose effect is in no table, or that has no lightmap channel, was skipped
without a count. Each of the three functions now prints what it left, by effect / pixel program
(`NATIVE_WORLD without a Skate 3 program:`, `SKATE2_PROGRAMS without a Skate 2 program:`,
`SKATE1_PROGRAMS without a Skate 1 program:`). One hidden load a world (23 worlds, scratch `walk\dlc_check.ps1`,
`SKATE2_DLC` = the test folder's `gamedata\skate2\DLC`):

| world | on its game's programs | without one |
| --- | --- | --- |
| University | 9,599 | advertisement 10, transparentenvironment 19, transparentenvironmentreflective 24, videoscreen 4, model_default 1 |
| DownTown | 14,230 | transparentenvironment 433, transparentincandescent 80, trafficlight_one 15, trafficlight_two 17, advertisement 16, vertexanimate 6, videoscreen 4 |
| Industrial | 8,359 | transparentenvironment 103, videoscreen 12, transparentincandescent 9, advertisement 2 |
| base parks (7) | 253..1,715 | SkateSchool none; videoscreen 2..7; advertisement 9 (MegaPark); transparentenvironment 4 (Black Box), 29 (Downtown park); environmentparkwater 3 (the four skate.Park worlds) |
| MaloofMoneyCupDLC | 815 | videoscreen 1 |
| AGPark | 3,404 | transparentenvironment 34, model_default 8 |
| Zen | 1,583 | transparentenvironment 8, environmentparkwater 3, videoscreen 2 |
| SanitariumDLC | 1,705 | transparentenvironment 212, model_default 2 |
| BackLotParkDLC | 1,641 | transparentenvironment 14, environmentparkwater 3, videoscreen 2 |
| DownTownSkateParkNightDLC | 1,550 | transparentenvironment 14, environmentparkwater 3, videoscreen 2 |
| DLC_DW_MegaCompund | 1,066 | transparentenvironment 7 |
| San Vanelona (Skate 2) | 42,514 | proxyworld 501, glare 177, trafficlight 71, godray 46, decalterrain 15, model_default 6; 93 skipped for a texture / environment cube (baseenvironment 65, transparentenvironment 18, decalenvironment 6, defaultenvironment 4) |
| DLC_Community_Center | 2,221 | decalterrain 33, proxyworld 5, trafficlight 4, model_default 2; 19 skipped (texture 8, cube 11) |
| DLC_School | 2,533 | decalterrain 23, trafficlight 9, proxyworld 7, model_default 1; 36 skipped (texture 17, cube 19) |
| DLC_Parkade | 1,730 | proxyworld 6, glare 4, model_default 4; 36 skipped (texture 10, cube 26) |
| DLC_Rob_Fantasy_Plaza | 1,006 | trafficlight 10, proxyworld 9; 11 skipped (texture 10, cube 1) |
| DLC_MaloofMoneyCup (Skate 2) | 241 | 4 skipped (texture) |
| San Vanelona (Skate 1) | 33,015 | occlusion 46, decal2ground 28, decalincandescent 26, default 9, watermap 8, decal2environmentmap 6, diffusevideo 5, decal2spec 4, transparentincandescent 3, decalnormal 2, default_default 1 |

- In every Skate 1 / 2 world the lines also list `dynamicobject 122` (Skate 3's own movable objects, on Skate 3's
  programs), `sky 1` (its own path) and two `baseincandescent` / `incandescent` without a lightmap channel.
- **Skate 3** (never part of this branch's conversion: these draw on map.frag's hand-written paths, as on CE main):
  glass (`transparentenvironment`, `transparentenvironmentreflective`; families 13 / 16, docs/rendering/GLASS.md),
  `advertisement`, `videoscreen`, `trafficlight_one` / `_two`, `transparentincandescent`, `vertexanimate`,
  `environmentparkwater`. About 750 materials of the three districts' 32,900 (2.3 %); After Dark's Sanitarium has the
  largest share of any world (212 of 1,919, its windows).
- **Skate 2**: `glare`, `godray` (godrayspotlight), `trafficlight` (_one / _two) and `proxyworld` have no lightmap
  channel, so `apply_skate2_programs` never looked at them; 499 of the 501 proxyworld materials run Skate 3's
  proxyworld program. `decalterrain` (taken out in 14: no patch could be put on screen) has 33 materials in the
  Community Center and 23 in the School: places to check it. The DLC worlds skip more materials for a missing
  environment cube than the city does (Parkade 26): not looked into (a pack's cube that the DLC loader does not find,
  or one the pack lacks).
- **Skate 1**: ten pixel programs with 137 materials were never in `skate1_programs.inc` (0.4 %). `occlusion` may be
  geometry the game never draws (not looked into).
- **Checked:** all 23 loads exit 0 (the DLC worlds' movable objects: 0 unsupported); the lines are log only; full
  build + ctest 258 / 258 (this also covers the recording aids of 78ac6f10). Not loaded: the packs' clothing and
  characters (the character programs' own path).

## 25. Skate 1: the last ten programs and the sky (built 2026-12-15; user: "do all what's left we should have 0 materials left")

**33,107 materials on Skate 1's own programs, none without one; 46 are not drawn.**

- **The two-decal family** (decal2ground 28, decal2environmentmap 6, decal2spec 4): `vtx_decal2_tbn.vsh` is vtx_decal_tbn
  with `DecalUV.zw = In.UV2` (TEXCOORD3). The meshes store TEXCOORD2 / TEXCOORD3 as FLOAT16_2 (a mesh without
  TEXCOORD3: D3D's (0, 0)): the district reader keeps both as their halves, as Skate 3's decal2 meshes
  (`host_decal2_uv`, map.vert unpacks), and layout 23 passes the second in `.zw`.
- **decalnormal** (2): its `decal_n` sampler. The reader binds the channel (Skate 1 / 2 materials only); bank slot 40
  (`i_normal2`'s: no program has both).
- **decalincandescent** (26): decalincandescent.vsh = vtx_n_uv_lm_pos's outputs with decal.vsh's depth pull (layout 21;
  the reader already treats the effect as a blended decal).
- **default** (9 + 1): default.vsh gives the normal, a zero uv / position and fog (layout 22: the program reads the
  normal, the shadow lookup and the fog). One world material is named `default_default`: Skate 1's scopeman.cpp
  (CreateEffectListFromMaterialName) takes the collection of the name past its first six characters, else
  material_model's `default`. `read_skate1_material_rules` now does that (RECOVERED; HOST: a name with a dot is the
  port's own Skate 3 object, not looked up).
- **watermap** (8): watermap.vsh = vtx_tbn_uv_lm's outputs (22). 17 material constants for 16 bank slots: the source
  reads `waterfrequency.xy` and `wavebias.x` only, so the table line names `waterfrequency+wavebias`: one slot as
  (a.xy, b.xy) (generator and viewer split it; any `a+b` entry).
- **diffusevideo** (5, the X Games screens): diffuse.vsh, returns `ambient + diffuse` under the shadow colour with
  alpha = diffusevideo_bloom, no fog, no exposure. HOST: the picture is the material's own texture (the game plays a
  movie into it).
- **transparentincandescent** (3): diffuse x its alpha, blended ONE / ONE (its effect's `CSrcOne_CDestOne_Add`): the
  port's additive family, as Skate 2's.
- **occlusion** (46): its effect's blend state `AlphaBlendDisabled_AlphaTestDisabled_Shadow` has every colour write off
  (gameeffects.cpp: mRGBAEnableRT0 false x 4): depth only. Here its triangles are collapsed (not drawn at all). HOST:
  without their depth, so they hide nothing behind them either.
- **The sky**: sky.psh on the port's dome material. The table's `sky` line (layout 0: run by map.frag's sky step, not
  by a layout); `apply_skate1_programs` adds material_model/sky's constants and the sun to the dome's row and marks it
  (word 31 = 'S1PG'); the sky step calls the program (`S3_SKATE1_SKY`). Its fog is none (fog_near_taper_max.z = 0).
  The hand copy stays for a build without Skate 1's programs.

## 26. The last effects of Skate 2 and Skate 3; what a material does not bring (built 2026-12-15)

**The games' own rules for incomplete materials** (the Skate 2 Rust port, apps/skate2-pc/src/render_inspection.rs
TextureResolver and main.rs bind_runtime_material_attributes, from Skate 2's code; TU3 is the same engine: INFERRED
there):

| case | the game | here |
| --- | --- | --- |
| a material name the database cannot resolve (`model_default`: no class.collection, no namemap entry) | Skate 2: CreateEffectListFromPegasusMaterialUnSkinned 0x82e20948 falls back to `defaultenvironment.default`. TU3: the binding code's string pool holds the pair material_environment / default (ATTRIBULATOR_MATERIALS.md 1.2) | Skate 2: that collection (effect defaultenvironment). Skate 3: `environment.default` (baseenvironment), INFERRED |
| a texture it names that the world does not hold (binding id 0) | the boot `missingtexture.Texture` (TextureMan::AddMaterial 0x8282c838; big/miscboot.big globaltextures.rx2) | the same texture (Skate 2). Skate 1: its own (23) |
| a channel it leaves out (no binding) | nothing is bound (DispatchParamsHelper skips a null cTextureParam): the sampler keeps an earlier draw's texture | HOST, the Rust port's stand-ins: a flat normal map (128, 128, 255), a black specular mask, a black cube; here also white for a colour / light channel (map texture 0), clear for a decal |
| a flat picture where the program samples a cube | no type check: the cube fetch reads the 2D fetch constant, the same image for every face | six faces of the picture (`flat_cube_of`, as Skate 1's in 23) |

**Skate 2** (`apply_skate2_programs`): proxyworld (the far city, 501: Skate 3's program had drawn 499 of them),
trafficlight_one / _two (71), glare (177), godrayspotlight (46), decalterrain (15), the 6 `model_default`, and the 93
that a missing texture or cube had left out. **43,423 materials, none without a program.**

- proxyworld / trafficlight: uv + fog (layout 10), i_diffuse alone. trafficlight_*_defaultVS picks the lit uv by
  g_TrafficLightsStatus_1 / _2 (per lamp: the index in TEXCOORD0.z): `o0.xy = status > 0 ? TEXCOORD1.xy : TEXCOORD0.xy`.
  HOST: no traffic runs, every lamp off = the first uv (what the stand-in drew).
- glare: glare_defaultVS builds a camera-facing card, `centre + i_glareScale x (cx x right - cy x up)` with
  (cx, cy) = uv - 0.5 and the centre = the vertex less (cx, 0, cy), its depth the nearer of its own and that of the
  point i_glareScale / 2 toward the camera (listing 6..22; literals (0.5, -0.5)). map.vert's Skate 1 glare step runs it
  for an 'S2PG' row whose word 30 is 2 (the scale in word 20: the material's `glareScale`, which the reader now reads
  as a float). ONE / ONE, no depth write, ALPHATEST >= 1 (map.frag's end), no cull mode.
- godrayspotlight: uv, the normal, the position (layout 13's first three); `diffuse^2 x |dot(normal, view)|`, ONE / ONE,
  no depth write. PROVISIONAL: the port's face normal (its vertex program rotates the mesh's own by i_matWorld).
- decalterrain: decalenvironment's interpolators with baseterrain's `o4.w = i_diffuse2UVScale` (layout 15), on the
  terrain row. The Classic pack's Community Center (33) and School (23) have more of it than the city.
- **FOUND:** map.frag's hand glass block (`if (glass)`, families 13 / 16) replaced a program's result, so Skate 2's
  2,226 `transparentenvironment` rows of section 10 were still drawn by the hand copy. Now `glass && !native_world`.
- The bank is addressed by index (the helpers append textures); the video screen texture is made on the first screen
  (`video_screen_texture`: one a map, found by its name).

**Skate 3** (`load_retail_world_materials`): transparentenvironment / transparentenvironmentreflective (glass),
advertisement, videoscreen, transparentincandescent, trafficlight_one / _two, vertexanimate, environmentparkwater,
their three `skatepark` programs, and the 11 `model_default` meshes. **Every Skate 3 world: none without a program.**

- Glass: one vertex program for the two effects (o0 uv + lightmap uv, o1 the vertex normal, o2 position, o3 fog:
  layout 17). The normal is the mesh's own: TEXCOORD1.zw with z = sqrt(1 - x^2 - y^2) by TEXCOORD1.y's sign (listing
  11..24, the frame meshes' rule without a tangent): the district reader decodes it for `environment.transparent` /
  `environment.reflective_trans` (Skate 3's and Skate 2's; a note when a mesh's normals face away or lie across its
  faces). SKATE3_SKATE3_SKIP=effect,... = those effects on the stand-in (HOST A / B).
- advertisement: Skate 3's vertex program is not Skate 2's: o1 position, o2 fog (layout 1), i_diffuse + i_lightmap.
- videoscreen / transparentincandescent / the traffic lights: baseincandescent's interpolators (layout 8), i_diffuse
  alone. INFERRED: the screens' i_diffuse is the frame before, as Skate 2's (16).
- vertexanimate (animated.default: flags): layout 8. HOST: its vertex program's sway is not run.
- environmentparkwater (water.skatepark, the park's pool pieces): the water program's inputs (layout 1, four m_params
  rows, the wave tables) with the park pieces' projected lightmap and far shadow set.

**Checked (2026-12-15):** every one of the 23 worlds and Skate 1's prints `WORLD_PROGRAMS <n> materials run a game's
own program; without one: none` (`report_world_programs`, after the three functions: University 9,657, DownTown
14,801, Industrial 8,485, San Vanelona 43,548, Skate 1's 33,232 + 46 not drawn, the parks and the twelve DLC worlds).
Before / after stills of each effect with its skip switch (scratch `walk\shots_all.ps1`; the sheet
`all-materials-before-after.jpg` in the notes folder): the Stadium's screen (its own texture reads "JUMBO TRON TEMP")
shows the frame before; Skate 2's glare cards face the camera and its far hills take Skate 2's fog; Skate 1's pond is
its water program; Skate 3's flags and banners are lit by their lightmap; glass looks as the hand copy did. DownTown's
spawn view: 0 px against the effects skipped. 0 validation messages in the three games; full build + ctest 258 / 258.
The glass meshes' stored normals: 3 of DownTown's 429 and 47 of the Sanitarium's 209 mostly face away from or lie
across their triangles (one note a district): the data's own, the decode is the vertex program's. Skate 2's city names
77 textures it does not hold (71 specular, 4 diffuse, 1 detail, 1 normal); the sky scenery's four lightmaps (a model
the port reads apart from the stream) are treated as left out, not as missing.

**Not checked / open:** nothing against pictures of the real games. The traffic lights' cycle, the god rays' and
Skate 2 adverts' true vertex normals, vertexanimate's sway, Skate 1's video and its occluders' depth are HOST
simplifications named above. Which texture a left-out channel really shows in the games is unknowable from the data.

## 27. Per-game programs in the frame's variants (built 2026-12-15)

The world shader holds every game's programs (61 of Skate 3, 28 of Skate 2, 42 of Skate 1): its cold compile grew past
ten minutes on this PC. A map never runs another game's programs, so two bits of the specialization constant
`s3_frame_off` (map.frag `S3_NO_SKATE1_PROGRAMS` 1 << 25, `S3_NO_SKATE2_PROGRAMS` 1 << 26) leave them out of the
frame's variants: the generated switch tests them, `vk_renderer.cpp map_frame_off` sets them from the map's census
(`VisualMapData::skate1_programs / skate2_programs`: a material on that game's programs, or its sky). A Skate 3 map's
variant is Skate 3's programs alone.

**The base set too** (the set a frame draws with until its own variant is compiled, and the only one with the ONE /
ONE pipeline). It was compiled once with mask 0, every game's programs: 942 s for its world fragment library here
(a cold scratch cache, BelowNormal, another build running), in the background behind the stand-in set, and a game
closed meanwhile waits for it. Now `compile_map_pipelines(..., base_set)` takes the same two bits:

- the start-up compile (the map is not known yet) is Skate 3's programs alone (`map_game_bits`), from the cache or
  the stand-in set as before;
- `map_base_want_off` loses a game's bit when a map with that game's programs is uploaded (never gains one), and the
  whole-base compile behind the stand-in set takes that mask;
- `ensure_base_games()` (at the end of a map upload, before its first frame): when the base set lacks a game this map
  needs, the wider set comes from the pipeline cache, else the stand-in set is drawn again and the wider base set
  compiles behind it, exactly as at a first boot. A base compile that finishes without a game a map now needs is
  dropped and started again.

So a player who only opens Skate 3's maps never compiles Skate 1's or Skate 2's programs.

**Measured** (the scratch pipeline cache, masks salted so nothing is cached, 4 workers at BelowNormal; scratch
`walk\base_test.ps1`): DownTown: the stand-in set after 7 s, its own variant after 36 s, the base set (Skate 3's
programs) after 117 s. San Vanelona: 106 s / 350 s (Skate 3 + Skate 2). Skate 1's world: its variant after 119 s, its
base set more than 6 minutes (not finished in the run). **Checked:** one run University -> San Vanelona -> University
(`SKATE3_TEST_TELEPORT`): "this map needs another game's programs: the stand-in set until the wider base set is
compiled", the variant, the wider base set, back again with the pipelines reused; a later start in San Vanelona takes
"the wider base set from the pipeline cache"; the same travel with `--validation`: 0 messages. Full build + ctest
258 / 258. A game closed while a set compiles does not wait for it ("the pipeline compile left running ends with the
process"). **Not done:** the start-up compile does not remember which games the last run needed (a player who starts
in San Vanelona takes the wider set from the cache at the map's load, not at start-up).

## 28. The first test's reports: hair after travel, a mural under a fence, signs that stood still (built 2026-12-15)

The user's first test of sections 25-27 (their words: "when in the skate 2 map the hair is wrong", "graphitt on the
barriers is wrong its a mesh gate over the top so probably like alpha rendering bug", "backside of alpha cards dont
render properly", "these dont move", and in Skate 1's map "this is meant to move / also the hair is also wrong").

**Hair.** Section 27's stand-in set after travel is the plain shading for the skater too, and plain shading draws
hair as thin see-through strands. `ensure_base_games()` now keeps the present base set's five character pipelines
(opaque, blend, hair back / front, blend-depth) when it falls back to the stand-in set: the character shader holds
no world program, so no game bit touches it. Only the world waits for its compile. With it:

- `map_base_want_off` is the present map's games, not every game a map of this run has needed: Skate 2 and then
  Skate 1 in one session had asked for the all-games base set, the quarter-hour compile section 27 removed;
- with shader libraries a variant makes its own ONE / ONE pipeline (one more link of its world library), so the
  glare cards and lit signs are not the stand-in's while the base set compiles.

**Signs.** Skate 2's `scrollincandescent` scrolls in its VERTEX program (o0.xy = uv + g_fAnimationTime.x x
(i_uAnimationSpeed.x, i_vAnimationSpeed.x)) and nothing had written the speeds: the theatre's chasing lights, the
stock ticker and the banners never moved. `apply_skate2_programs` writes `uAnimationSpeed` / `vAnimationSpeed` into
bank words 28 / 29 and map.vert's uv-scroll step runs them, as it does for Skate 3's. Skate 1's `diffuseanimmap`
scrolls in its PIXEL program, so it moved on its own program and stood still on the stand-in set: its `waterspeed`
goes to words 28 / 29 of the program's bank too and the program's own copy is zero (once, not twice).
TRAP: a material has one bank in the renderer (visual_map.cpp puts `uv_scroll_params` in reserved[1] after
`native_world_params`): both must name the same bank, or the program reads another material's row.

**The mural under the fence** (Pinky's Motel, 858,49,-408; reproduced on the real set). The black wedge was one
triangle of the wood fence the mural sits on (`obj_rail_fence_wood_01_ur_a_d`, environment.transparent; the mural
`decal_graffiti_mural_02_sm_a_d`, decal.default, coplanar and 1 cm in front). The port drew every blended world
triangle without depth write, far to near by its centre, so a large fence triangle could come after the mural.
Skate 2's own states (effect .xml) say otherwise: `transparentenvironment`, `transparentdefaultenvironment`,
`decalzbias` and `decalzbiasbacklit` blend SRCALPHA / INVSRCALPHA WITH ALPHATEST GREATEREQUAL (16;
transparentdefaultenvironment 1) and ZWRITEENABLE true; only glare / godray write no depth. So:

- `SkateMaterial::skate2_blend_depth` (with `alpha_cutoff` = the effect's ALPHAREF) ->
  `visual_material_flags::blend_depth_write` on a world material -> `BlendTriangle::depth_write`;
- `sort_blend_triangles` puts those first (far to near among themselves) and reports where they end; the draw
  takes them with the set's blend pipeline that tests and writes depth (the DMO ghosts' pass 1: SRC_ALPHA /
  INV_SRC_ALPHA, RGB write, as those effects' COLORWRITE RGB), then the plain blend, then the ONE / ONE cards;
- map.frag takes the effect's alpha test from the material's cutoff (`FLAG_BLEND_DEPTH`), so a fence's holes write
  no depth.

With depth written the result no longer hangs on the order: the fence behind the mural fails the depth test
whichever is drawn first, as in the game. HOST: the ONE / ONE effects that also write depth in Skate 2
(transparentincandescent, zbiasincandescent) stay in the additive draw without it. Skate 1 and Skate 3 keep the old
blend (their states are not read for this yet).

**Card backs: not reproduced.** The cable rig under the bridge at 1584,112,-680 (`obj_rigging_projects_d`,
environmentsimple.alphatest: single-sided cards, culled) looks the same on its own program and on the plain path
(`SKATE3_SKATE2_SKIP`): the black parts are the art's (cables, junction boxes). The user's picture was most likely
taken on the stand-in set (the hair was wrong in the same session). Open until they look again.

**Checked** (hidden runs on a copy of the test folder's profile, one at a time, while the user played): University
-> Slappy's with nothing of Skate 2 cached: "the stand-in set until the wider base set is compiled" and the skater's
hair solid; the mural at Pinky's whole behind the chain-link fence; the theatre marquee differs between two stills
7 frames apart (21,201 of 115,200 pixels of the sign); Skate 1's two ticker lines move in opposite directions on
the stand-in set and on Skate 1's own variant. Cold again after the shader change: University 37 s / 117 s,
San Vanelona 112 s / 370 s.

**Diagnostics kept** (`report_world_programs`): `SKATE3_FIND=text,text|*` with `SKATE3_FIND_NEAR=x,y,z,r` lists the
materials whose name, collection or a parameter value holds a text and that reach into the box, with program id,
layout, cull state and a small one's triangles; `SKATE3_HIDE=index,...` collapses those materials' triangles.

## 29. A sign without lightmap coordinates; Skate 1's light cards blended (built 2026-12-17, the user's two reports before the merge)

- **University's entrance sign** (user: "this sign in university is fucked up"). Material `tex_obj_signs_gl_un_ccsigns_01`
  (environmentsimple.alphatest, `alphatestdefaultenvironment_defaultPS`), four vertices at 37.164, 52.966..53.567,
  -121.912..-119.334 (look: `--fixed-camera 27,54.5,-121.2 36.2,54.2,-121.2`). Its vertex declaration is the district's D6
  (docs/rendering/RX2_WORLD.md 3.1: POSITION + TEXCOORD0, one mesh), while its material instance names a lightmap page
  (`..._proc_0044`). world_district.cpp gave such vertices the base uv as their lightmap uv, and the program sampled the page with
  it: a strip of the atlas inside the letters. CE main's exe draws the same from the same eye (not from this branch).
  - Tried first: D3D's default for an absent element, (0, 0). The page's corner texel is empty: letters exactly (0, 0, 0),
    where the picture's own letters are white (`--map-view albedo`). That IS the real game's look: the user's picture of the
    console game (2026-12-17) shows the same black letters. Not kept, on the user's word: "it does actually show up black in
    retail but i think its meant to be white cause otherwise its hard to see keep it white like you have".
  - Built: the district reader marks the material of a world-stream mesh that binds a lightmap without a TEXCOORD1
    (`__no_lightmap_uv`), and retail_world.cpp gives it lightmap word 33 = 0 (white). HOST, the user's choice, and a known
    difference from the console: the rule the plain path already had (`light = lm && ...`: Performance Mode drew these letters
    white all along).
  - Reach: `SKATE3_FIND=__no_lightmap_uv` lists them: University 1 (the sign). The far sea's plane (`oceanliteun`, a model read
    apart, asset 0) has no TEXCOORD1 either and is left as it was. The other worlds were not listed.
- **Skate 1's glare cards** (user, a picture of the X Games arena: "alpha cutouts for the lights in x games are wrong these need
  blending"). `model_glare` (101 materials), `model_xgamesglare` (12) and `model_xgameslightcone` (21) run passes with blend state
  `CSrcSrcAlpha_CDestInvSrcAlpha_Add`: gameeffects.cpp AddDefaultBlendStates (0x82EFD6A0) = mBlendEnable, SRC_ALPHA /
  INV_SRC_ALPHA for colour and alpha, alpha test >= 1 of 255. The reader's generic rule (a `transparent` parameter: cut out at
  0.5) had drawn the cards alpha-tested, and the cones opaque. apply_skate1_programs gives that state alpha_mode 2 (the blend
  pass; glare.psh's alpha is its diffuse texel's). The arena is at `fe:skate1_z_xgames` (8.18, -26.82, 1988.51); look:
  `--fixed-camera -10,-8,1965 -75,2,1960`.
  - Left: `CSrcSrcAlpha_CDestInvSrcAlpha_Add_NoBloom` (the same factors, alpha not written) is the state of spectransmap 77,
    environmenttransmap 270 and specnormaltransmap 141 (glass, fences): still cut out at 0.5 (the load's "on the late test"
    list). They STAY cut out, the user's decision (2026-12-17): "i think the fence materials are fine cutouts cause they are
    essentially black and white, and the glasses look cool blacked out".
- **Checks.** Stills on the real set: the sign's letters white and whole; the arena's lights soft, no cut edge. The merged tree
  (main 35e2a1d1 + this branch): full build, ctest 258 / 258; University, San Vanelona and Skate 1's world load with
  `WORLD_PROGRAMS ... without one: none`; `--validation` 0 messages with a warm cache.
- **Traps.** (1) After EVERY build the first run of a map draws on the start-up set (`LOADING map pipelines (stand-in ...)`, then
  `MAP_VARIANT using off=0x0`): a still counts only after a `MAP_VARIANT using off=<the frame's mask>` line. Cold, beside the
  user's game: University's variant 77 s, Skate 1's 288 s. That first run also reports the one known validation message (the
  stand-in set's depth pre-pass: map.vert's `material` output with no fragment input, "not invalid"). (2) The scratch run scripts
  copy the test folder's live config.ini: when the user changes settings while playing, the frame mask and the picture change
  between two runs (0x63807fd -> 0x6380139 here), and a before / after pixel count across that is void.

## 30. A simpler picture after a load until its shader set is in: the nearest kept set, and a notice (built 2026-12-17)

User, 2026-12-17, on the test folder of the merged rewrite: "the hair and skin on shader rewrite works fine on first boot but when
loading in after its like it defaults to performance mode looking hair almost", then "after playing for a bit it fixed itself, im
not sure why it also fixed weird decal rendering and everything", then "if it was just shader compilation thats fine but you need to
report that to the user maybe add a loading bar when shaders are compiling".

- **What it was** (the test folder's own last_run.log, build 495809): the stand-in set (section 9) drawing after loads. That run
  started on it (`LOADING map pipelines from the start-up compile (the stand-in set)`), then met five frame masks in turn
  (University after Edit Skater 0x6380579, 0x6380539; Skate 2's San Vanelona 0x2380579, 0x2380539, 0x2380139). Each new mask had
  no kept set that covers it, so `MAP_VARIANT using off=0x0 (the base set)` = the stand-in drew until the mask's own set was
  compiled: 40 s, 80 s, 125 s and 269 s there. The whole base set, which ends it for good, came after 370 s (two games' programs,
  and it waits behind every variant compile). Each set is cached once made, so the same place and settings are right at once the
  next time; a new build, place or setting starts it again.
- **The nearest kept set** (vk_renderer.cpp select_map_variant). Where no kept set covers the mask and the base is still the
  stand-in, the kept set with the fewest blocks the frame wants and it leaves out draws meanwhile (`MAP_VARIANT using off=...
  (the nearest kept set: the base is the stand-in)`): those blocks are simply not drawn until the mask's own set is in. A kept
  set without this map's game programs (kept from another game's map) gives its character pipelines alone, the world stays the
  stand-in's (the character shader holds no world program: section 28's rule for ensure_base_games). Not for a Performance Mode
  frame (the stand-in is its look) nor with a Performance Mode set. Nothing changes once the whole base set is in, nor on the
  very first set of a cold start (nothing is kept yet).
- **The notice** (VulkanRenderer::shader_compile_progress -> DebugViewer -> PauseMenuHost): while a frame draws with less than
  its own shaders (the stand-in, or the nearest kept set), "Compiling shaders" and a bar show under the FPS counter's place (moved
  with it by Movable HUD; not in a rendered video, a loading screen or the boot). The bar is an estimate: the driver's compile
  reports no progress, so it fills by the time the last compile of its kind took in this run (60 s for a frame's set, 180 s for
  the whole base set until one has been timed), stops at 95 % and is empty while the compile waits for its turn.
- **Diagnostics**: `SKATE3_HOLD_BASE_SET=1` never compiles the whole base set (the stand-in stays the base, as on a PC where
  that compile takes minutes); `SKATE3_NEAREST_SET=0` draws the stand-in where the nearest kept set would (the picture before).
  With `SKATE3_SHADER_SALT` (section 9) and a fresh `local/cache` they give this case on any PC.
- **Checked** (this branch's dev exe; a fresh `local/cache`, the user's config with the Graphics Overhaul on; a warm-up run under
  a new salt compiles the first place's set alone, then each run starts with that set from the cache, travels at frame 600 and
  takes its still 900 frames into the next place, inside the 80 s its own set compiles for. `--frames` counts each scene from 0,
  so a still after a travel comes that many frames after the arrival):
  - MegaPark -> University (0x6380179 kept, the frame wants 0x6380539), `SKATE3_NEAREST_SET=0`: `MAP_VARIANT using off=0x0 (the
    base set) frame mask 0x6380539`, the skater with the thin flat hair and unlit skin of the user's picture. Without the switch:
    `MAP_VARIANT using off=0x6380179 (the nearest kept set: the base is the stand-in) frame mask 0x6380539`, his own hair and
    skin, the world on its programs. "Compiling shaders" and its bar in both; in the warm-up's still, taken after the park's own
    set was in (the whole base set still held back), no notice.
  - University -> Skate 2's San Vanelona (0x6380139 kept, the frame wants 0x2380579): before, the stand-in for skater and world;
    now the kept Skate 3 set's skater on the stand-in's world, as that line says.
  - Pictures: the session notes folder, `shader-set-after-load-before-after.jpg` and `shader-set-after-load-skate2-before-after.jpg`.
- **Not checked**: the bar's pace against a real compile's (it is an estimate by design); AMD / Intel; a kept set of another
  game drawing more than its skater (not allowed: its world pipelines hold none of the map's programs).

## 31. Shorter compiles and a cache that outlives a quit: the program census, sets side by side, a save as each shader ends (built 2026-12-18)

User, 2026-12-18: "compilation seems to take a while even on my cpu", then "shader compilation doesnt save so you have to redo
sometimes and it should not take as long as it does, make it use like as much cpu as you got". Branch `shader-census`.

- **What it was** (their own last_run.log files of 2026-12-17, and the code):
  - Not kept: the cache file was written at a set's end alone. Two of their last four runs ended with `SHUTDOWN renderer kept for
    the process's end: a map pipeline compile is still running` (the playtest at 21:06, the Skate 2 Shaders test folder at 19:32):
    every shader that set had finished went with the process, and the next start compiled it again. (A new build whose map
    shader changed starts at `pipeline_cache bytes=0` by design: the cache file is keyed by the shader.)
  - Long: a set is three driver jobs, the character, world and lean world fragment libraries, each on ONE thread; the pipelines
    link them in milliseconds. A set's wall time is its world library's, whatever the CPU. That library held every world program
    of the games the set covers (89 for a Skate 2 map), where University's materials name 36 census bits and San Vanelona's 30.
  - Queued: one compile at a time. The whole base set waited behind every frame set and a new mask's set behind the whole base
    set: their sets of 40 to 125 s came in after 40, 80, 125 and 269 s, the whole base set after 370 s (section 30).
- **The program census.** map.frag: eight words (constant ids 3..10, `s3_programs_0..7`), bit (program id modulo 256) for each
  world program the set holds, read by `s3_program_on(id)`. tools/generate_world_shader.py: each case of the three generated
  switches is `case ID:if(s3_program_on(ID))return ...;break;` (121 cases), so the driver compiles a program only into a set that
  names it. The programs a frame picks by technique (the TECHNIQUES / FOREGROUND targets: a park item's highlight, foreground,
  ghost) and Skate 2's water dispatch are named by no material and stay in every set. vk_renderer.cpp: `map_programs` = the bits
  of bank words 24 (`default`) and 27 (`skatepark`) of every material row, taken where the bank is uploaded, once a map
  (`PROGRAM_CENSUS n materials name world programs on k of 256 census bits`). A frame's set is compiled with them
  (compile_map_pipelines `programs`); the whole base set and the stand-in hold every program (no words passed: all ones, the
  shader's default). A kept set carries its programs and serves a frame only if it holds all of the map's (`programs_cover`); a
  set of the same mask made for another map's programs is replaced when this map's is ready. The character library is compiled
  without the words, so another map's census never compiles it again. Fallback in map.frag: a material whose program the bound
  set lacks (a kept set of another map drawing as the nearest one, section 30) takes the plain path, as Performance Mode shades
  it, never the switch's missing case. Two ids on one bit keep both programs.
- **Sets side by side** (select_map_variant, `map_pending`): the frame's own set and the whole base set start together, and the
  set of a mask that turns up meanwhile starts beside them. `map_compile_slots` at once: one for every four hardware threads, four
  at most, as far as the free memory holds them (3 GB a set, 4 GB kept free), one in shader safe mode. With one slot the order is
  the one before (the frame's own set, then the base). A full kept list drops its oldest set when a new one is ready (before:
  when its compile started). ensure_base_games no longer waits for a running compile before a load. The compile threads keep the
  game's priority on a PC with 16 hardware threads or more (below it on a smaller one, as before).
- **Saves**: the cache file is written as each library the driver compiled ends (over 5 s: not one the cache gave), and once
  more when the game closes with a compile still running. One writer at a time (`map_cache_save_lock`).
- **Measured** (this PC: 28 hardware threads, NVIDIA; hidden 1440p runs, BelowNormal process, a pinned config with the Graphics
  Overhaul on, an empty local\cache and a fresh SKATE3_SHADER_SALT each run so neither the game's nor the driver's cache has the
  shaders; "before" is the same exe with SKATE3_PROGRAM_CENSUS=0 SKATE3_COMPILE_SLOTS=1):

  | cold compile | before | after |
  |---|---|---|
  | University, the frame's set 0x6380139 (libraries character / world / lean) | 74.2 s (18.0 / 74.1 / 62.8) | 40.6 s (19.2 / 40.6 / 35.6) |
  | University, everything (the frame's set and the whole base set) | 192 s (74 s, then 117 s) | 117 s (side by side) |
  | San Vanelona, the frame's set 0x2380139 | over 200 s (lean library 200.4 s, world library still compiling at the run's end; their log: 269 s) | 34.6 s (19.1 / 34.5 / 29.5) |

  - The whole base set's world library took 117 s alone and 117 s beside the frame's set: the two do not slow each other here.
  - Quit test: closed with the whole base set still compiling (`SHUTDOWN renderer kept ...`, then `pipeline_cache saved
    bytes=17982705`). The next start read those 18 MB, had the frame's set after 68 ms (41 s when it was new) and the base set's
    character library from the cache (13 ms); only the world library that was mid-compile at the close compiled again (115 s).
  - The cache file through one cold start: 7, 10, 13, 16, 18 MB, a save as each library ended.
  - Picture: tick-paced stills at University with the frame's own set in use, census on and off: the two PNG files are
    byte-identical (0 of 3,686,400 px).
- **A bug on the way** (fixed before any number above): the character library's entry was keyed by its own specialisation, so no
  character pipeline found it and each compiled the character shader whole (five times 18 s; the set took 60 s). The entry is
  keyed by the thread's specialisation again (make_pipeline's lookup); the library's own compile alone leaves the words out.
- **What is left**:
  - One library is still one driver thread: a set uses 3 of the PC's threads, the frame's set and the base together 5. More of
    them only help if the world shader itself is split: the map's programs in a few groups, each group its own world / lean
    library and pipelines, every draw range bound to its group's pipeline. The world library's time follows the programs in it
    (74 s for every Skate 3 program, 41 s for University's 36 bits), so four groups would put a set near its character library's
    19 s. That changes the world draw loops (ranges sorted front to back would switch pipelines: draw_world_opaque, the blend,
    reflection and park passes): a change of its own, not made here.
  - The whole base set's world library is 117 s (every program, every feature). The look no longer waits for it once the frame's
    own set is in; it ends the wait of later masks.
  - A shader that is mid-compile at a close is lost: the driver gives nothing until it is done.
  - **Not checked**: the priority change in real play (hidden runs only); AMD / Intel; Skate 1's maps; a PC with one slot (its
    path is the queue before).
- **Switches** (HOST measurement): SKATE3_PROGRAM_CENSUS=0 (every set with every program), SKATE3_COMPILE_SLOTS=N (1: one
  compile at a time).

## 32. The compile split, part A: the characters' half, the park census, the quick set (built 2026-12-18)

User, 2026-12-18: "start on splitting the pipelines so we can compile really fast". Branch `shader-groups`. This part splits
what a set compiles by what a frame can run, without touching a draw loop; the per-group pipelines are not built (last point).

- **Where section 31 left a set**: three libraries side by side, so the slowest decides: at University character 19 s, world
  41 s, lean 36 s.
- **Character variants.** A park world's frames (FrameParams::park_items.skatepark, the uniform park_flags.x) run a character
  material's `skatepark` program, every other frame its `default` one. A frame's set now holds one of the two: mask bit 30
  (S3_NO_PLAIN_CHARACTERS, a park frame) or 31 (S3_NO_PARK_CHARACTERS), set by map_frame_off; the generated switch
  (tools/generate_character_shader.py) guards the 12 `skatepark` programs and their 12 `default` twins with them. The four hair
  programs have no twin and stay in both. `s3_native_character_on`: map.frag takes the plain path for a program the bound set
  lacks (a set of the other kind of world drawing as the nearest one), never the switch's missing case. The whole base set has
  neither bit: both halves, as before. (SKATE3_SHADER_SALT gives up bit 30: salts 1..7.)
- **The park census.** The world follows the same flag (map.frag: a DMO, bank word 26 = 1, runs word 27 in a park frame and
  word 24 outside; a static material, word 26 = 2, word 27 in a park frame where its effect has one). Section 31's census held
  both words for every frame. Now `map_programs[2]`: [0] what a frame outside a park can run, [1] a park frame's;
  `programs_for(mask)` picks by bit 30. University: 36 census bits became 24 (25 programs).
- **The quick set.** At upload each program's share of the static world's triangles is counted; the heaviest programs, up to
  eight or nine tenths of the triangles, are the map's quick programs (`map_quick_programs`). Behind the stand-in, beside the
  frame's whole set, a set of the same mask with those programs alone is compiled (select_map_variant). It is the nearest kept
  set (section 30) until the whole one is ready and replaces it: the materials of the other programs stay on the plain path
  meanwhile (section 31's fallback), and the "Compiling shaders" notice stays up. A quick set that finishes after the whole one
  is dropped. VulkanRenderer::map_shaders_final is false on it (the reflection bake waits for the whole set).
  The programs of the sky and the water materials are in every quick set, whatever their share: the plain path has neither
  (map.frag s3_performance_keeps), and the first build's quick set drew University's sky white. A material that falls back
  (here and in section 31) is shaded as Performance Mode shades it: `performance_world` is set for that pixel, so the plain
  path takes its Performance Mode tone and a character its dyed plain look. Without that the trees stood out too bright.
  SKATE3_QUICK_SET=0: none. HOST diagnostic SKATE3_HOLD_WHOLE_SET=1: the whole set is never compiled (pictures of the quick set).
- **Measured** (this PC, cold as in section 31: an empty local\cache and a fresh salt each run, hidden 1440p, BelowNormal
  process, the pinned config; libraries character / world / lean in seconds):

  | cold compile | section 31 | now |
  |---|---|---|
  | University, the frame's whole set | 40.6 s (19.2 / 40.6 / 35.6) | 21.0 s (19.8 / 20.8 / 19.5) |
  | University, its quick set (7 programs, 90 % of 1.8 M triangles) | none | 20.0 s (19.8 / 11.8 / 10.5) |
  | University, the whole base set beside them | 117 s | 85.5 s |
  | San Vanelona (Skate 2), the frame's whole set | 34.6 s (19.1 / 34.5 / 29.5) | 31.8 s (15.9 / 31.7 / 27.3) |
  | San Vanelona, its quick set (6 programs, 93 % of 8.3 M triangles) | none | 16.0 s (15.9 / 14.8 / 13.1) |
  | MegaPark (a park frame: 14 programs) | not measured | 12.8 s (12.7 / 11.7 / 10.6) |

  - Times between sessions on this PC differ by a third or more (the same base set: 69 s, 117 s, 85 s on one day), so only the
    lines of one run compare exactly. In one run the base set's character library (both halves) took 38.2 s beside a frame
    set's 19.8 s (one half).
  - What a library costs, from these runs: the world shader about 8 s of host code and 0.5 s a program; the character shader 2.6 s
    (the stand-in's, no program) and about 1 s a program.
- **Picture**: tick-paced stills with the frame's whole set in use, this build against CE main a067f4de's, at University, MegaPark (a park frame) and San Vanelona, the skater in view: the PNG files are byte-identical in all three. The stand-in, the quick set and the whole set side by side: the session notes folder, shader-quick-set-stages.jpg.
- **What bounds a set now, and the per-group pipelines (not built).** The three libraries are level: at University 20 / 21 /
  20 s. Going lower needs all three smaller at once:
  - World: the lean opaque clusters drawn by program group (DrawCluster / CulledRanges::Range carry a group, the ranges sorted
    by it so each group's draws stay one run; draw_world_opaque binds a pipeline a group), each group its own lean library. The
    whole world library then needs only the programs of what it still draws: the sorted blend list (one draw of mixed
    materials, so it cannot be split), the glow cards, the props and park pieces (mixed materials a draw), the water / sky /
    glass clusters. Which materials props can use is not a material flag, so that library needs a guard that widens it when a
    prop names a program it lacks.
  - Characters: drawn by pass (opaque runs, cac_alpha, blend, hair), each one draw of mixed materials. A hair library is the
    easy cut (4 of 16 programs); the 12 body programs need the actor / board index lists sorted by program group.
  - Estimate: about 12 to 15 s a set at University from 21 s, about 15 s at San Vanelona from 32 s (where the quick set already
    shows 93 % of the world at 16 s). The cost is the world and character draw loops, the hair passes included.
- **Not checked**: AMD / Intel; Skate 1's maps; a world whose park flag changes while it is played (the mask changes: a new set
  compiles, the nearest one draws meanwhile); the quick set's look in motion.

## 33. A map's first visit: the quick set behind the whole base set too (built 2026-12-19)

User (2026-12-18, playtest 671478): "loading into map, like skate 1 the fps is horrible, and then you reload the map in some kinda
way and it like almost doubles the frame rate".

- **Their run** (its `last_run.log`, copied the moment the game closed: the game holds it without read sharing, and the next
  start empties it). The game booted with the whole base set from the cache; Industrial's own set came after 12 s. Travel to
  Skate 1, first frame 41.8 s after the start: `MAP_VARIANT using off=0x0 (the base set)`, and Skate 1's own set (45 programs,
  mask 0x8423faa9) compiled for 52.5 s (libraries character 14.2 / world 50.6 / lean 45.2 s). At 90.7 s they went into Edit
  Skater; the set finished while they were there; back at 97.8 s on the finished set: the "reload" that "doubles" it.
- **Cause.** Since the program census (section 31) a set belongs to one map, so every map's first visit (for each build and
  mask) compiles one, and the frame draws the whole base set meanwhile: every block in, the slowest set there is. The quick set
  (section 32) and the nearest set (section 30) only stood in for the stand-in set, that is in a new build's very first
  minutes; once the whole base set is in the cache they never ran. No notice showed either: it was tied to the stand-in.
- **Change** (`vk_renderer.cpp`, `select_map_variant`; nothing in the shaders):
  1. The quick set starts behind the whole base set too. Not when a kept set covers the frame, nor when a kept set of the mask
     already holds the map's quick programs.
  2. With the whole base set as the base, a kept set of the frame's very mask that holds the map's quick programs draws in its
     place until the map's own set is ready: the quick set, or an earlier map's set (two Skate 3 maps with the same settings
     share most programs, so the second can be fast from its first frame). Its missing programs draw on the plain path, as
     behind the stand-in. Log: `(a kept set with the map's quick programs: its own set compiles)`.
  3. A finished set against a kept one of its mask: one that holds the quick programs beats one that does not, then fewer
     missing programs, then the larger set. (Before, a quick set that finished while the player was in another scene could
     replace its own whole set: both missed the same programs of that scene.)
  4. The "Compiling shaders" notice also shows while the whole base set draws for a compile of this mask, and the bar's
     estimate no longer comes from a quick set (the whole set behind it stood at the bar's end for half a minute).
  5. `map_shaders_final()` is false on such a set behind either base (the reflection bake waits on it).
  6. The character library's mask always has both game bits (map.frag S3_NO_SKATE1_PROGRAMS / S3_NO_SKATE2_PROGRAMS are read
     by the world shader alone, inside its generated switch and the S3_SKATE1_SKY / S3_SKATE2_SKY blocks): the first map of
     another game links the character library the cache already holds, where it compiled one again (14.2 s in their run, and
     12.9 s more for that map's next mask).
  - `SKATE3_QUICK_SET=0` gives the old order (the whole base set until the own set), for a test that takes a picture in a cold
    run's first minute; `SKATE3_NEAREST_SET=0` keeps the quick set from drawing.
- **Measured** (2026-12-19, nothing else running; a copy of the dev exe under a new name, because the NVIDIA driver keeps its
  own shader cache by exe name, and an emptied scratch cache; 1440p hidden, the pinned config, standing at the spawn; GPU ms =
  the `GPU_PASSES` total). A first run with the mods off filled the cache: stand-in 10.7 s, quick set 16.3 s, own set 36.7 s,
  the whole base set with Skate 1's programs 259 s of one thread. Then Skate 1 with Graphics Overhaul on (mask 0x84380139: the
  base set from the cache, this mask's sets cold), the case of their run:

  | | before | now |
  |---|---|---|
  | the whole base set draws for | 45.1 s here (the own set's compile: 12.5 / 44.9 / 39.7 s); 52.5 s in their run | 12.7 s (the quick set: 12.5 / 9.3 / 8.5 s) |
  | GPU ms a frame meanwhile | 5.72 (the base set) | 5.72, then 3.5 to 3.8 (the quick set) |
  | GPU ms on the own set | 3.5 to 4.3 | the same |

  - University after it (mask 0x86380139): the character library came from the cache in 13.6 ms, the one Skate 1's set had
    compiled under the other game bits; quick set 9.7 s, own set 13.8 s (there the base was the stand-in: the Skate 3-only base
    set was not in that cache). So after a Skate 3 map with the same settings Skate 1's quick set should take the world
    library's 9 s, not the character's 12.5 s: not run in that order.
  - A second Skate 1 mask (skin off, 0x8438013d): quick set 18.1 s, its character library cold (17.6 s). A mask no map has had
    yet still pays for the character library first.
- **Picture.** Tick-paced stills with each exe on its own whole set, this build against CE main's dev exe (92bd61fb's code), at
  Skate 1 and University: the PNG files are the same file in both. The three stages of a first visit and the notice in the
  first two: `first-visit-stages.jpg` in the session notes folder (the quick set shows the library's glass plain).
- **Seen on the way, not resolved.** In their run one NVIDIA driver thread (start address in nvoglv64.dll, priority below
  normal) ran at a full core from the start for 17 minutes, long after our compiles had ended (their driver cache for
  `skate 3.exe` is 560 MB). In the cache-filling run above it ran for 90 s and the frame's GPU ms went from about 3.6 to 2.8
  when it stopped, but the user's game shared the GPU in that run; in the three later runs it stayed idle and the times were
  level. Probably the driver writing its own shader cache; whether frames are slower meanwhile needs a quiet A / B.
- **Not checked**: travel between maps in one run (every run here booted straight into its map; the travel case is their log
  and the code path is the same); the quick set's look in Skate 1 in motion; a Skate 2 map; AMD / Intel; the remaining 9 to
  13 s on the base set (the world library's host code, about 8 s, bounds any set: the per-group pipelines of section 32).

## 34. A compile that never ends: the SHADER_COMPILE lines and Verbose Logging (built 2026-12-20)

User: "im getting reports from people of there shader compile just getting stuck can you add verbose logging option in the settings
and it adds like alot of debug shi we might need but also add in there shader compilation messages so i know what causes it".

- **What the log had.** A set's compile printed one line when it ENDED (`MAP_VARIANT ... ready after`, the library times). A
  compile that never ends printed nothing, stdout is buffered, and a game closed from outside lost the last kilobytes of it.
- **Always now** (`SHADER_COMPILE t=<seconds>s thread=<id> ...`, each one whole line, flushed at once; vk_renderer.cpp `shader_log`):
  - `system:` once the device is picked: the processor, the GPU, its vendor / device / driver, the Vulkan version, hardware
    threads, memory, shader safe mode, whether Verbose Logging is on.
  - `start:` each set as its compile starts: the start-up set, a frame's set (its mask, its programs of the map's, the frame's
    mask), the whole base set; how many run and the slots; the memory left.
  - `still running:` every 30 s while one runs: each set, for how long, the memory left (physical and commit). Also while a load
    waits for the start-up set or a map's base set.
- **With Verbose Logging** (`render::verbose_log()`; config.ini `verbose_log`, one of the file's own settings and so the launcher's
  Settings > Game switch, not a `[dev]` key: user, the same day, "move verbose out the dev tab"; the game writes the key into an
  older file at its start and the launcher adds it too, GAME_KEYS_ADDED;
  `--verbose-log`; read at the game's start. The row it first had in Mods > Other was taken out the same day, user: "verbose
  logging have it as a toggle in the launcher only"):
  - `set begin:` (workers, libraries, lean, cache only, programs), `library character / world / lean world begin` / `end ms=`,
    `pipeline <name> begin` / `end ms=`, from the compile threads; `still running:` every 5 s.
  - the frame statistics as with SKATE3_RENDER_STATS=1 and SKATE3_GPU_PASSES=1, a `VERBOSE hh:mm:ss frame= fps= tick= free_ram_mb=
    commit_free_mb=` line every 10 s, and the log flushed every second.
  - Lines from the compile threads can land inside another thread's half-written line (the game's log is many threads on one
    stdout); that is why they are not always on.
- **Reading a stuck log.** The last `library ... begin` or `pipeline ... begin` without its `end` is what never came back; its
  `thread=` and `t=` say since when. `still running:` lines that go on with `free_ram_mb` near 0 or `commit_free_mb` falling:
  the driver ran the PC out of memory (each library compile is about 1 GB). A `still running: [whole base set ...]` alone for
  minutes on a small processor is the long compile behind the notice, not a hang: the bar stands at its end while it lasts
  (the whole base set with another game's programs took 259 s of one thread on this PC).
- **Not found: the cause.** No stuck compile was reproduced here; this change is the instrument, not the fix.
- Checked: Full build exit 0, ctest -E world_query_candidate 264 / 264 (the config key's round trip is in other_settings_tests; the VERBOSE line then moved out of the controllers' block, main.cpp only, and the dev exe was rebuilt); the launcher's test_game_settings 5 passed. Cold hidden runs at University (640 x 360, mods off, a shader salt each): the plain log has 6 SHADER_COMPILE lines (the system, four starts, one still-running at 30 s) and no VERBOSE or RENDER_STATS line; with --verbose-log 189 SHADER_COMPILE lines, 5 VERBOSE, 15 RENDER_STATS; a third run switched the row on through the menu (OTHER verbose logging on, a VERBOSE line 10 s later, verbose_log = on written into its config.ini). All exit 0, validation 0.
- A plain log's lines (this PC, cold):
  ```
  SHADER_COMPILE t=0.0s thread=48896 system: cpu "Intel(R) Core(TM) i7-14700K" gpu "NVIDIA GeForce RTX 4070 Ti SUPER" vendor=0x10de device=0x2705 driver=2559295488 (NVIDIA 610.47) vulkan=1.4.341 cpu_threads=28 ram_mb=65305 free_ram_mb=36549 shader_safe_mode=0 verbose=0
  SHADER_COMPILE t=0.7s thread=48896 start: the start-up set (the whole base set from the cache, else the stand-in set) free_ram_mb=38815 commit_free_mb=33033
  SHADER_COMPILE t=17.1s thread=26816 start: set off=0x863807fd programs=24 of 24 frame_mask=0x863807fd running=1 slots=4 free_ram_mb=37283 commit_free_mb=30695
  SHADER_COMPILE t=17.1s thread=26816 start: whole base set off=0x6000000 running=3 slots=4 free_ram_mb=37283 commit_free_mb=30694
  SHADER_COMPILE t=47.1s thread=26816 still running: [whole base set off=0x6000000 30s] free_ram_mb=34819 commit_free_mb=28148
  ```
