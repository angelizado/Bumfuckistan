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

## 5. Left, by value

1. Bank reads through a buffer (section 3): the largest and exact. Its own branch from main: it is a host fix, not this branch's.
2. First boot: the compile time is the single huge function. A pipeline (or fragment library) per program, compiled in
   parallel and only for the programs in view, is what cuts it (PERFORMANCE.md 13 item 3, 14: no frame time gain from it).
3. The loose sampling / arithmetic as an option, if 6 % is wanted for 102 px at <= 2 levels.
4. Sealing (section 4), when hand-written programs exist.

Not checked: other maps and the user's own settings (only DownTown at the default settings), AMD / Intel drivers (their
compilers may fold less, so the fold may gain more there), the variant sets (only the base set).
