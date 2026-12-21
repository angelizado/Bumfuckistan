# Performance (branch `optimize`, 2026-11-19)

User (2026-11-19): "optimize the fuck out the game ... multithreading / throw anything at it to make it run better without
effecting functionality"; "aim for idle of around 1000fps ... 1440p at 1k fps"; "do all your work in downtown as thats the hardest
area to run". All work here is HOST (port machinery); no TU3 rule changes.

## 1. Rules for every change

- The 60 Hz simulation stays bit-identical: physics / skater, animation graphs, DMOs, living world, scoring, online lockstep.
  `/fp:strict` on `skate3_core` (PUBLIC, so the viewer and renderer compile with it too) is untouched; no FMA contraction, no
  `/fp:fast`, no reordered reductions. SIMD only where each lane runs the scalar code's operations in the same order.
- Rendering identical: the uploaded data byte-identical (checked), or the fixed-camera pixel diff.
- Parallel work: fixed partitions, fixed merge order.

## 2. Machine and method

- i7-14700K (20 cores: 8 P + 12 E, 28 threads), RTX 4070 Ti SUPER (driver 32.0.16.1047), 64 GB. The user games / streams on the
  same PC and runs RTSS (its hooks show in the profiles): timings are noisy, so runs are interleaved A / B pairs.
- Scene: DownTown, `--living-world` (98 actor instances: pedestrians, cars, AI skaters), standing still at the spawn, 2560x1440,
  uncapped (`SKATE3_HIDDEN_UNCAPPED=1 --max-frame-rate 0`, IMMEDIATE present), hidden + muted, `SKATE3_FRAME_PROFILE=1
  SKATE3_GPU_TIMING=1 SKATE3_RENDER_STATS=1 SKATE3_SWAPCHAIN_IMAGES=8`, 4000 frames, FPS lines after a warm-up.
- Profiler: `tools/perf_sampler/perf_sampler.cpp` (target `skate3_perf_sampler`, not built by default). It suspends the game's
  threads ~1000 times a second, walks their stacks with DbgHelp and writes per-thread exclusive / inclusive function tables and
  collapsed stacks. Names need a PDB: configure the measuring build with `CMAKE_CXX_FLAGS_RELEASE="/O2 /Ob2 /DNDEBUG /Zi"` and
  `CMAKE_EXE_LINKER_FLAGS_RELEASE="/DEBUG /OPT:REF /OPT:ICF /INCREMENTAL:NO"` (same code, plus symbols). System DLLs have no
  PDB: `_NLG_Return2` in vcruntime140 is really memcpy / memset, `vkGetInstanceProcAddr` the NVIDIA driver.
- Equivalence check ("golden run"): DownTown, `--living-world --lw-ai-cast darren_navarette,terry_kennedy,colin_mckay,
  benny_fairfax,dennis_busenitz` (the AI cast is otherwise random per run), a `--script-input ... --script-live` ride (launch,
  ollie, kickflip, 360 flip, steer, heelflip, get off, walk three ways, get back on, ollie; 1300 ticks, one tick per frame) with
  `--pos-trace 1 --parts-trace --offboard-trace --anim-trace` and `SKATE3_SKIN_HASH=1` (new diagnostic: a hash of every skinned
  board / character / living-world actor vertex, logged when it changes). Every line kind must match the unmodified game's run
  in order; load timings, `DMO_FADE` camera distances (the camera follows real frame time) and memory lines are masked. Two runs
  of the unmodified game match each other this way. `--script-input` without `--script-live` runs the script headless during
  loading, so it does not test the frame loop.
- `SKATE3_VERIFY_BOARD_UPLOAD=1` (new diagnostic): compares the renderer's dynamic vertex buffer with the host's stream after every
  upload and the shadow fit's highest vertex with the old full scan; logs `BOARD_UPLOAD_MISMATCH` / `CHARACTER_TOP_MISMATCH`.

## 3. Baseline (main 0da3dce)

DownTown idle, 2560x1440: **~150-165 fps (6.0-6.4 ms a frame)**. GPU 1.5-1.7 ms; the CPU main thread is the limit.

| main-thread section (ms per frame) | baseline |
|---|---|
| frame | 6.0-6.4 |
| sim ticks (amortised; ~3.9 ms per tick, 60 a second) | 1.7-1.8 |
| render (`DebugViewer::frame`) | 3.8-4.0 |
| of it: renderer draw (cull 0.4, record 1.2-1.4) | 1.3-1.5 |
| of it: living-world actor skinning (when posed) | 1.4-1.5 |

Main-thread samples (10 s): physics tick (`DeckLab::tick`, the TU3 solver passes) 26 %; `apply_retail_shadows` 16 % (a max over
all 224k streamed vertices every frame); memcpy of the whole 12.5 MB board / character / actor vertex stream into the frame's
host-visible buffer 11 %; CPU skinning (player + actors) 18 %; `cull_clusters` 8 %; living-world update 5 %; HUD movies 3 %.

## 4. Changes

### 4.1 Vertex stream: skin in place, upload only what changed (renderer / viewer)

- `skin_rigid_vertices_into` / `skin_character_vertices_into` (visual_map.cpp) write into the stream (no per-frame vectors); the
  4x4 transform runs the four matrix rows in SSE lanes, each lane the scalar `transform`'s `((m0*x + m4*y) + m8*z) + m12*w`, and
  the weighted sums the same `p += w * t` per component: bit-identical. The hand search runs only with the HOST hand curl on.
- The viewer skins the board, the character and the changed actors straight into `posed_board` and lists the written ranges
  (`FrameParams::board_vertex_changes`). The renderer notes every draw call's changes into every frame slot and fills a slot with
  the ranges written since it was last filled (merged); a slot with unknown history (first use, resize, buffer re-created, a frame
  without the list) is filled whole. A held presentation keeps the list for the next draw.
- `apply_retail_shadows`' highest vertex: the player's range, then each actor slice's maximum kept from its last skinning (hidden
  slices -1e4), folded in stream order: the same value as the old pass over the whole stream (max with first-wins ties).
- Checks: golden run identical (sim lines + 1300 SKIN_HASH lines), `SKATE3_VERIFY_BOARD_UPLOAD=1`: 0 mismatches.
- Result (two interleaved pairs, ms per frame): frame 6.09 / 5.99 -> 2.36 / 2.43; render 3.83 / 3.77 -> 1.43 / 1.47; actor
  skinning 1.36 -> 0.53; **fps 164.5 / 166.9 -> 425.0 / 412.4**. GPU 1.4-1.5 ms (unchanged work).

### 4.2 Solver passes: the reference VMX lane operations inline (src/joint_solver.cpp, src/contact_solver.cpp)

- The reference backend reached every VMX lane through a function pointer, then the CRT's fmaf (which already uses the FMA3
  instruction: 0.56 ns a call against 0.43 inline; identical bits over 125M cases incl. NaN / inf / denormal operands).
- `SimdOp` (joint and drive passes) runs each vector op's four lanes with SSE + FMA3 doing the reference's own steps (denormal
  flush of operands and result, `-fma(a, b, -c)` for nmsub, `minps` / `maxps` = `(a < b) ? a : b` on flushed words); `FastOps`
  (contact pass) calls the same lane ops inline. A NaN operand takes the backend's functions (NaN payload rules depend on the
  instruction form). Used only when the backend is `reference_*_candidate()` and the CPU has FMA3 + OS YMM state
  (`vmx_reference_fast.cpp`); `SKATE3_SOLVER_FAST=0` / `set_reference_fast_path(false)` for A / B.
- Checks: `skate3_joint_tests` fast_path_identical (18000 random joint / drive / contact passes, 7.2M words); golden run identical.
- Result: physics tick ~3.9 -> ~3.4 ms; fps ~425 -> ~450. The passes stay ~26 % of the main thread (50 Gauss-Seidel iterations
  over every row: inherently sequential).

### 4.3 Culling, player skinning, vertex memory (renderer / viewer)

- `cull_clusters`: 8 fixed contiguous chunks of model groups on the pool, joined in chunk order with keep()'s range rule
  (`SKATE3_VERIFY_CULL=1` compares with one pass, `SKATE3_CULL_THREADS=1` for A / B). cull 0.35 -> 0.15 ms, record 0.59 -> 0.38.
- The player's board and character skin in fixed vertex chunks (`skin_*_vertices_range`); `lround_exact` replaces the CRT
  `lroundf` in the tangent quantisation (x - trunc(x) is exact below 2^22). Skinning 0.52 -> 0.22 ms a frame.
- The dynamic stream sits in DEVICE_LOCAL | HOST_VISIBLE memory when the device has it (`SKATE3_DEVICE_MAPPED=0` = host memory):
  GPU 1.54 -> ~1.46 ms.
- `SKATE3_GPU_PASSES=1`: GPU milliseconds between draw()'s checkpoints. DownTown 2560x1440, 4x MSAA: world opaque 0.91-0.99 ms of
  ~1.45 (pixel-bound: 0.26 ms at 1280x720), shadow cascades + world shadow ~0.2, characters 0.12, post + UI 0.07, present 0.02.
- Result: fps ~450 -> ~495; the frame now waits ~0.5 ms on the GPU fence (OBS capture + Wallpaper Engine share the GPU here).

### 4.4 Load: collision tree, off-board worlds, db.big, TU3 image (DownTown launch -> first frame)

| step | before | after |
|---|---|---|
| collision tree (1545252 triangles) | 1.27 s, one thread | 0.19 s |
| BoardWorld + TrajectoryWorld margin pass | ~1.3 s on the main thread before the first frame | on workers during setup |
| db.big parsed by every loader | ~0.25 s each, many times | once per process, shared |
| TU3 image AES-128 CBC + byte-wise file reads | ~0.4 s before the loading screen | AES-NI, 64 KB reads |
| **launch -> first frame (warm)** | **9.0-9.1 s** (14.4 s cold in the very first baseline) | **6.7 s** |

- Collision tree: each subtree's node count follows from its triangle count, so subtrees build in parallel into their pre-order
  slots, each node running build()'s steps on its own range (nth_element over (centroid, index) with the same total order).
  `SKATE3_COLLISION_BUILD=serial`, `SKATE3_VERIFY_COLLISION_TREE=1` / `static_tree_matches_serial_build()`: DownTown identical
  node for node; collision_contracts checks a 300k-triangle world with tied centroids.
- Off-board worlds: started right after `viewer.collision()` exists; `DebugViewer::hold_collision_changes` makes collision
  changes wait for them, and their sites take them only while `CollisionWorld::generation()` is unchanged (else built in place).
- `assets::shared_attrib_database(path)`: keyed by path, size and write time, parsed by the first caller; AttribDatabase's const
  members keep no caches. The read-only loaders use it (memory unchanged: the audio engines used to keep their own copies).
- `Aes128Decrypt::cbc` uses AES-NI when available (`cbc_portable` = the table code, the fallback and the test reference);
  `skate3::io::read_rest` replaces character-by-character whole-file copies.
- Checks: golden run identical after each; ctest 212 / 212 at fc7f162 (one earlier -j 8 run had `cas_animation_playback`
  fail once: it rewrites one temp file four times; passes alone, in 10 parallel repeats and on main: a pre-existing flake).

### 4.5 Hitches: prop uploads without draining the GPU (renderer)

- A world DMO crossing a fade threshold (opaque <-> `ghost`) or a dropper change re-uploads every prop; the upload did
  vkDeviceWaitIdle, freed and re-allocated GPU memory and waited on the queue twice (a 60 s DownTown ride had 17-45 ms spikes).
  Now `upload_deferred`: the data is staged and the next draw copies it at the start of its command buffer behind a barrier on
  the earlier frames' vertex / index reads; buffers keep their memory while the data fits (1.5x headroom); replaced / staging
  buffers are freed after their frames' fences. The next frame draws the same bytes. `SKATE3_PROP_UPLOAD=sync` = old upload.
- Ride (real time): prop rebuild 3.27 -> 1.13 ms mean, 6.25 -> 3.14 ms max. `--validation` ride: 0 messages.

### 4.6 Render thread (viewer)

- `DebugViewer::Impl::RenderWorker`: a normal frame's `renderer->draw_frame` (cull, record, submit, present) runs on a persistent
  worker while the host computes the next frame. The draw reads `draw_params`, whose lists are copied at launch (UI, ribbons /
  particles, splines, gizmo, labels, debug lines, the stream change list) or change only inside frame(); frame() and every
  DebugViewer call that touches the renderer or those data join the in-flight draw first (process-wide: viewers can share a
  renderer; a viewer that shared its renderer draws synchronously). Capture / screenshot / photo / present-dump / frame-time-log
  frames and the last frame draw on the host thread as before; `presented` counts at launch and is taken back if the draw
  reports no present. `SKATE3_RENDER_THREAD=0` = the old single-thread draw.
- Golden run identical; `--validation` ride 1500 frames: 0 messages. Interleaved A/B: +6 to +15 %.
- Only the host thread joins (2026-12-07, the Swap Skater hover's device lost; user: "hovering over a saved skater in swap skater
  after saving another crashes the game", `vkQueueSubmit(upload) failed (VkResult -4)`). `load_character_swap` joined, and it runs on
  the pickers' worker threads (Free Play / Swap Skater / Call Skater reads, Party Play's, an online player's look): the worker took
  the draw in flight (`in_flight()` cleared), the host's next frame found nothing to join and went on (posed vertices, the draw's
  inputs, the next draw queued) while the render thread still drew; `RenderWorker::run` then set `busy` false with that next job
  still to run, so every later join returned at once, `replace_character`'s upload included: two threads on the queue, device lost.
  Needs a host faster than the render thread (uncapped, vsync on, a visible window: the user's config), so hidden paced runs
  never showed it. Fix: no join in `load_character_swap` (load_bundles reads files alone), `join_render` ignores (and logs
  `RENDER_THREAD a join from another thread is ignored`) a call off the thread that launches the draws, and the worker stays busy
  while a job is queued. Old since the render thread (786d1120, 2026-11-19), not the join-freeze change.
- Check (HOST diagnostic `SKATE3_RENDER_THREAD_DELAY_MS=N`: each draw waits N ms first): Swap Skater, 24 hovers 90 frames apart,
  delay 20, `SKATE3_HIDDEN_UNCAPPED=1`, `max_fps 0`. Old code: the worker took the in-flight draw on every hover, 20+ draws were
  launched over a running one, `vkWaitForFences failed (VkResult -4)`, exit 1. Fixed: two runs, 24 previews each, no stolen join, no draw over a running one, exit 0.

### 4.7 Windows power throttling (EcoQoS)

- Windows 11 runs a window that is not in front (alt-tabbed to OBS, covered, hidden) as efficiency work: E-cores, low clocks,
  coarse timers. The hidden test runs were throttled this way, which is also what made the earlier numbers jump around. The game
  now calls SetProcessInformation(ProcessPowerThrottling) at start-up with execution speed and timer resolution under control
  and off (`SKATE3_POWER_THROTTLING=1` keeps the default). Hidden DownTown A/B: 350-400 -> ~622 fps; physics tick ~3.4 -> ~2.4 ms.
- `optimize-unthrottle.ps1` (notes folder) switches it off from outside for exes without the opt-out (the baseline).

### 4.8 GPU: the stand-in's unused inputs skipped for translated world programs (map.frag)

- map.frag sampled six textures, built a derivative normal basis and looked up the CSM atlas for every pixel; a translated world
  program (native_world, not glass, the lit view) reads none of them. They now run inside `if (subgroupAny(needed))`: a subgroup
  with any pixel that needs them runs them exactly as before (derivatives stay in uniform control flow), others skip them. A
  device without fragment-stage subgroup vote gets the `*plain` build of the same source (`SKATE3_SUBGROUP_VOTE=0` forces it).
- Pixel proof: tick-paced fixed-camera screenshots (`--script-live` with an empty script: the presentation clock follows ticks,
  so two runs of one exe differ by 0 px): plaza, street, high city view, skater: 0 px against the old shader; the plain build
  0 px. `--validation`: 0 messages. World opaque pass 0.97 -> 0.89 ms; GPU 1.53 -> ~1.40 ms; 619 -> 662-678 fps.
- MSAA (a look setting, untouched): 4x 632 fps, 2x 678, off 709 (GPU 1.50 / 1.36 / 1.27 ms): not the lever.

### 4.9 Physics: joint / drive rows with every value in a register (src/joint_solver.cpp, e03d876)

- `kernel::joint_row` / `drive_row` keep a row's lanes in SSE registers for the whole row (VMX reference semantics: denormals
  flushed on operands and results, nmsub = -fma(a, b, -c), min / max as compare + blend, negation as a sign-bit xor) with one
  NaN check per row; a row with a NaN falls back to the per-operation path. MSVC folded a literal zero vector (0 + x -> x,
  fma(a, b, 0) -> a * b), which turned -0 into +0 in one drive impulse: the zero is now opaque (`opaque_zero`, a volatile load).
- `skate3_joint_tests fast_path_identical` (6000 trials x 3 passes, 7.2M words) and the golden run: identical. Physics tick
  2.44 -> 1.05 ms (`SKATE3_SOLVER_FAST=0` for the old path).

### 4.10 Hitches: AI skaters' animation graphs built before they spawn (living_world_system.hpp, e5e54d6)

- An AI skater built its GraphDriver (graph instances, controllers) on the frame it appeared: ~9 ms. The leader graph assets
  load on a worker (`graph_preload_`) and a driver per stance is prebuilt on a worker (`start_prebuild` / `take_driver`); the
  spawn takes a ready one (~0.7 ms) and starts the next. Same driver, same inputs.

### 4.11 Hitches: animation clips prepared on a worker after loading (animation/host, 8cc7c7d)

- `PoseEvaluator::evaluate` decoded (VBR) and copied a clip on the frame the skater first used it: 1.5-3.5 ms spikes on a ride
  (`SKATE3_ANIM_SPIKE_MS=<ms>` prints the steps of every slow `SkaterAnimation::advance`). `StockAnimation::start_warming`
  prepares all 3324 clips on a below-normal worker (~0.5 s, 181 MB); `clip()` decodes outside its lock, so the game never waits
  for another clip. `StockAnimation::shared(root)`: the player's graph and the AI GraphAssets loaded the same banks twice (one
  145 ms load gone), and `AnimationFrames::decode` hands the decode over uncached (each clip was held twice).
- Ride (real time, 60 s): worst frame 20 -> 5.7 ms, frames over 8 ms 2 -> 0; private memory +154 MB. `SKATE3_ANIM_WARM=0`
  keeps the old way; `SKATE3_ANIM_WARM_TRACE=1` prints the warm-up.

### 4.12 Load: BIG lookups, dropper models, world cells, file reads (4155981)

- `BigArchive::find`'s case-blind passes lowered a copy of every entry name per lookup (two thirds of the dropper models' load
  time): compared in place now, same passes and results.
- The 119 dropper catalogue models decode on workers up front; the palette loop takes them in catalogue order (notes, skips and
  failures print as before).
- `WorldArchive::for_each_asset` reads and decompresses cells on workers (8 ahead) and visits them in cell order; the in-game
  callers drop its stats, so `conflict_stats=false` skips hashing every payload. World DMO scan 283 -> 154 ms.
- 20 load-path reads (animation banks, state graphs, audio packs, TU3 image scans, saves) went through `istreambuf_iterator`
  byte by byte: `io::read_rest` (64 KB reads, the same bytes).

### 4.13 Load: the collision chain beside the visual chain (debug_viewer.cpp, 8817eee)

- After the district decode the steps ran one after another: collision tree (~130 ms), collision render mesh (~26 ms),
  fingerprint (~59 ms), then park palette, world materials (~215 ms) and the visual map (~210 ms). The collision steps read only
  the collision asset, the visual steps only the visual map: the collision chain now runs on a worker beside the visual chain and
  is joined before the renderer step (`LOADING collision chain ...` line).

### 4.14 Load + hitches: the off-board BoardWorld built in parallel (offboard_contacts.cpp, 53ee03f)

- After the world loaded the main thread waited ~360 ms for the prebuilt BoardWorld (610 ms on one worker); the dropper world
  copy rebuilds it in the background whenever props change. Per-triangle validity, bounds and centres now fill in fixed chunks;
  the triangle hierarchy's top halves build on their own threads into pre-sized nodes numbered as the serial pre-order build.
  `skate3_board_world_split_tests` builds a 300k-triangle world both ways (`BoardWorld::set_parallel_build`): identical
  `structure_fingerprint()` and line candidates. Build 610 -> 220 ms, wait 360 -> 0 ms (`LOADING board world` lines;
  `SKATE3_BOARD_BUILD=serial` for A/B).

Load timeline now (golden DownTown run, warm, `LOAD_TIMING`): loading screen ~1.3 s, world loaded ~3.95 s, first frame
~4.55-4.65 s (interleaved A/B; it was ~5.5 s before 4.12, 7.2 s on main).

### 4.15 GPU: the static world shadow map kept while its inputs are unchanged (vk_renderer.cpp, 03e7183)

- From the Skate 2 Rust port (section 7). `record_world_shadow_pass` draws depth only from the map vertices with one caster
  transform and the fitted draw ranges; the fit (827FCC60 / 827FB200) is texel-snapped, so an idle camera gives the same inputs bit
  for bit. A pass whose caster transform, ranges, map geometry generation, pipeline and image equal the last recorded pass's keeps
  the image (still in DEPTH_STENCIL_READ_ONLY_OPTIMAL); map uploads / releases and the image's creation / destruction invalidate it.
- Idle DownTown: 1966 of 1999 passes kept (`WORLD_SHADOW reuse:` line), pass ~0.08 -> 0 ms, GPU 1.40-1.45 -> 1.39 ms, ~686 -> ~698 fps.
  Fixed-camera tick-paced stills (plaza, street, high view, skater): 0 px against `SKATE3_WORLD_SHADOW_REUSE=0`.

### 4.16 GPU: frame feature variants of the map pipelines (map.frag s3_frame_off; branch `optimization`, 2026-11-30)

User (2026-11-30): testers' "GPU massively" used, "can't even screenshare on discord" (an RTX 3070); "Including driftys graphics
mod as it's pretty big performance tank" (Graphics Overhaul). Section 8 has the load measurements that led here.
- Why each pixel cost so much: `SKATE3_SHADER_STATS=1` (new diagnostic: VK_KHR_pipeline_executable_properties, the driver's own
  figures per large pipeline, `SHADER_STATS fs_words=<n> off=<mask> FS: Register Count=...`) gave the world variant of map.frag
  151 registers and the character variant 168 plus 48 bytes of spills. On Ada an SM holds 64K registers: at 151 a thread only
  ~13 warps fit (of 48), too few to hide the texture fetches. The translated programs' switch is not most of it (one program
  pinned: 128); the HOST blocks around it are: the Graphics Overhaul's lamps, fog / bloom, live and planar reflections, glow,
  HDRI sky, Surface Detail, Subsurface Skin, Dynamic Lighting. Each costs registers whether or not it runs.
- Change: map.frag `layout(constant_id = 1) const uint s3_frame_off`; each of those blocks is gated `s3_on(OFF_x) && <its own
  condition>`. vk_renderer.cpp `map_frame_off` sets bit x from the frame block it has just written, by the same test as the
  block's condition (lamp strength, lamp / neon counts, host_sky.x, glow params, flags.w, fog and bloom, host_light.x with no
  FLAG_HOST_SUN_LIT material in the map, host_reflect.x / .w, host_atmos.y / .w with the glass response off), so a block left
  out could not have run that frame. `select_map_variant` (after write_shadow_uniform) binds the map pipeline set built for the
  frame's mask: every map.frag pipeline specialised (the driver folds the gates away), compiled on a background thread
  (2 workers, below-normal priority) once the mask has held 90 frames, the base set drawing meanwhile. Up to 8 sets kept while
  the map pipeline layout lives (when they are full, the set used longest ago goes, the GPU waiting once);
  `local/cache/map-variants.txt` lists the masks used, and the next run compiles the three most recent first, from the pipeline
  cache (45-90 ms a set). The Water section's parts are mask bits too (OFF_OCEAN .. OFF_CREST, research/WATER.md 7c), and the
  weather's two heavy blocks (OFF_WEATHER_WET, OFF_WEATHER_SNOW, 2026-12-09: Rain 10 +1.27 -> +1.04 ms over Clear, research/modding/
  WEATHER.md "Cost"). An A/B that flips the mask every RENDER_STATS window (`SKATE3_WEATHER_AB`, `SKATE3_CULL_AB`) never settles it:
  both its windows draw with the base set. A cold compile of a set takes ~16-29 s of two threads (the driver reads the whole
  1.2 M-word shader whatever the constant), as the base set's cold compile does. `SKATE3_MAP_VARIANTS=0`: the base set only.
- Picture: paused (`--start-paused`) 1440p screenshots, variants off against on (scratchpad pixcheck.ps1, Blender imgdiff): University
  (overhaul defaults; street lamps on; overhaul off), DownTown (defaults; Dynamic Lighting + lamps + heavy fog), snow sesh (a map
  pack with sun-lit materials, mask 0x70): 0 px each.
- GPU per frame, 1440p, hidden, uncapped, paused, RTX 4070 Ti SUPER (off -> on; scene = the world opaque pass):

  | | overhaul off | overhaul defaults | street lamps on | lighting + lamps + heavy fog |
  |---|---|---|---|---|
  | University | 2.19 -> 1.88 ms | 2.53 -> 2.17 ms | 3.30 -> 2.86 ms | 3.49 -> 3.42 ms |
  | DownTown | 2.07 -> 1.67 ms | 2.24 -> 1.85 ms | 2.72 -> 2.37 ms | 2.84 -> 2.74 ms |

  13-19% wherever a setting is off; little with everything on (each block then runs). Masks seen: 0x7fd (overhaul off: only
  the glass response's block stays), 0x170 (its defaults by day: the neon arrows' light, fog, reflections stay), 0x70 (Dynamic
  Lighting on).
- Not done: draws split by material (the stand-in inputs path for the ~2,400 University materials without a translated program,
  ~0.3 ms of the scene pass in a test; Skate 2 / PBR blocks), one pipeline per translated program (151 -> 128 registers, 8%
  more in a test), the blocks' own cost when they run (lamps ~0.4 ms of the scene pass, Dynamic Lighting + heavy fog ~0.5 ms).

## 7. The Skate 2 Rust port's optimizations, compared (user request 2026-11-19)

Three read-only passes over `Native build\skate 2 rust rewrite` (renderer, frame loop / sim threading, loading / streaming; its own
evidence docs `docs/evidence/performance-*.md`). What it does, and where this port stands:

| Rust port | this port |
|---|---|
| World shadow: caster selection, a recorded bundle and the resolved image kept while the light rows are unchanged | adopted (4.15) |
| Sim on its own thread, strictly lock-step with the window; presentation interpolation (`DoSimRestore`) | render thread overlapping the next frame (4.6); pose interpolation already |
| Map encode split into runs on rayon workers; selection cached per view matrix; island run merging; state elision | cull over 8 threads on the render thread (4.3, 4.6); the frame is GPU-bound, so CPU-side recording savings do not raise fps |
| GPU skinning (bone palette per character) | CPU skinning in place into mapped memory (4.1, 4.3): ~0.11 ms of actor skinning per frame now |
| mimalloc as the global allocator (-11..-14 % tick) | allocator ~0.06 ms per frame here, spread over many sites (largest ~3 us per tick): not worth a new dependency and the pointer-order risk to the golden run |
| `target-cpu=x86-64-v3` so `mul_add` is an instruction | CRT `fmaf` ~2-3 % of the main thread's busy time; the solver kernels already use FMA3 intrinsics (4.2, 4.9); a global /arch:AVX2 would drop pre-AVX2 CPUs |
| XInput: an empty slot is not polled again for 1 s | already (pad_manager.cpp `empty_slot_retry`) |
| Async loads delivered at a fixed later tick; resident collections prefetched on workers | AI graphs / clip banks / board worlds prebuilt on workers (4.10, 4.11, 4.14) |
| Unchanged-frame skipping and present pacing (show each new tick once, evenly spaced) | not adopted: every frame here is a new interpolated pose; it is frame pacing, not throughput |
| Loading: one rayon pool for stream loads, textures kept as BC, uploads from the loader worker, append-only mesh arena | stream reads / decode on their own threads (4.4, 4.12); character textures keep the game's stored formats already (`CHARACTER_TEXTURES ... stored with mips`); uploads stay with the renderer (texture upload ~0.42 s of the load is the next candidate) |
| No mmap, no on-disk caches, no memory budget | the same (and converted caches are not allowed here) |

Not about speed but worth noting: its wgpu-hal patches treat a lost full-screen-exclusive mode and an acquire-fence timeout (covered or
minimised window) as "reconfigure" instead of device loss.

## 5. Result (DownTown, 2560x1440, living world, idle; both exes with power throttling off, interleaved)

| | unmodified (main 0da3dce) | optimize |
|---|---|---|
| fps | 326.9 / 326.5 | **668.7 / 670.0** |
| frame (main thread) | 3.05 ms | 1.49 ms |
| launch -> first frame (warm) | 7.2 s (10.1 s on a colder run) | **5.6-5.7 s** |
| **final (after 4.9-4.15), fps** | 324-328 / 324-327 | **689-693 / 712-719** |
| **final, launch -> first frame** | 7.34 s / 7.34 s | **4.70 s / 4.61 s** |

With Windows' throttling on (another window in front, or the hidden test runs) the unmodified game ran ~150-165 fps there.
A real ride (60 s, real time) on the optimize build: median frame 1.6 ms; the frames that run a physics tick ~2.4 ms longer.

## 6. Where the time is now, and what is left

- GPU ~1.35-1.4 ms (world opaque ~0.89): the limit. Cheaper further without changing a pixel is hard: the world pass is one
  uber-shader holding all 73k lines of translated TU3 world programs; a depth pre-pass or front-to-back order would change which of
  two exactly equal depths wins (coplanar overlaps), and per-program pipelines can change the driver's FMA contraction.
- Physics tick ~1.05 ms since 4.9 (was ~2.4 ms).
- Load: Vulkan instance + swapchain ~0.4 s (driver and overlay layers), district read + decode ~0.8 s (~300 MB read), texture
  upload ~0.42 s, world materials ~0.2 s and the visual map ~0.2 s (now beside the collision chain), before the loading screen:
  TU3 image LZX ~0.15 s, the pedestrian clip bank, the crossbar tables scan, UI textures. Muted runs also load the FE sounds from
  the decoded WAV folder; with sound on the audio engine path is used, so that is a test-run cost only.
- Loading-screen smoothness: one gap of ~360 ms without a loading frame (`LOADING presentation max_gap_ms`).
- Harness: `optimize-run.ps1` restores `-Env` values after each run (before, a value leaked into later runs of the same call).
  The render thread's one-off `WORLD_SHADOW` line can splice into a `TRACE` line (stdout from two threads): gcmp then reports
  TRACE + WORLD_SHADOW; de-interleaved the values are equal.

## 8. Testers' GPU load (2026-11-30, branch `optimization`)

User: testers report the game "eating there GPU massively like they can't even screenshare on discord, he's on 3070 too";
"Even capping the FPS doesn't fix it". Measured here (RTX 4070 Ti SUPER; a 3070 is ~0.6 of it), hidden runs, Task Manager's
counters for the game's process (`\GPU Engine(pid_*engtype_3D)`, `\GPU Process Memory(pid_*)\Dedicated Usage`):
- Defaults: vsync off (IMMEDIATE, 4 images), config.ini `max_fps = 300` (an existing config.ini keeps its value), 4x MSAA,
  Graphics Overhaul on, living world off. The cap applies (playtest_layout adds `--config`).
- University 1440p: GPU 2.15 ms a frame; 3D engine 58% at cap 300, 24% at cap 60. Video memory 1.34 GB, flat over a 4-minute
  fly-round. 4K: 4.7 ms (scene pass 3.1, skater 0.9; overhaul off 4.15; MSAA 4x -> off only ~0.6 ms). Glenora (Skater XL, 1440p):
  5.6 ms, 1.7 GB.
- So a 3070 is at full load above ~250 fps at 1440p, ~125 fps at 4K, ~105 fps on a large Skater XL map; at a 60 cap about half.
  Video memory is not the limit. If a 60 cap still leaves Discord unable to share, the capture path is the suspect (NVIDIA's
  Vulkan present for a window: Control Panel > Vulkan/OpenGL present method > Prefer layered on DXGI swapchain), not the load.
  Not checked on a 3070.
- What was done about the per-pixel cost: 4.16, then Performance Mode (9).

## 9. Performance Mode (2026-11-30, branch `optimization`)

User: "make a performance mode aim for it to look close to retail while cutting out the most expensive rendering parts aim for
the highest FPS while keeping the game playable"; then "im talking like no shadows low render distance anything to make it run
better"; "go for 1500" (fps); "its gotta be at 1440p" (no lower render size); "Fix the simple shader have this as a toggle ... keep
the normal shaders too for when it's toggled off".

Measured on the RTX 4070 Ti SUPER (section 2), 2560x1440 window, hidden, uncapped, after a warm-up run for the pipeline cache. Other
programs on this PC (OBS, a testing build of the game) move these by 10-50%: compare runs taken together.

- Where the time went (DownTown spawn, SKATE3_GPU_PASSES, base pipeline set): defaults 2.01 ms (world opaque pass 1.07, skater 0.22,
  scene end / resolve 0.20, post 0.10, live reflection face 0.09, cascades 0.04); Graphics Overhaul off 1.72; 4x -> 2x MSAA 1.69,
  MSAA off ~1.65. The world pass is the per-pixel cost of the translated TU3 programs (map.frag world variant: 151 registers, 1.1 MB
  of code). A frame of nothing but sky costs 0.32 ms (the sky alone 0.155). The GPU_PASSES spans after the scene (17-21, 23-18) are
  mostly the scene's own work finishing: they barely move when the post effects change.
- What it does (render/host_sky.hpp host_performance_mode; Game Settings > Video Settings > Performance Mode after FPS Counter,
  config.ini `performance_mode`, `--performance-mode on|off`; a config.ini without the key gets `performance_mode = off` once, so the
  launcher lists it). Off, every frame is drawn exactly as before (0 px against main's exe, DownTown and University, normal shaders).
  - Lighting: host_lighting() returns performance_host_lighting(): the game's own lighting, Dynamic Shadows off, no ocean; the mods'
    lighting is kept (published_host_lighting) and comes back when it is off. No glow paint. The Graphics Overhaul's Enabled row
    reads "Paused" (builtin_mods.cpp state).
  - Shadows: the cascade, static world, park and deck shadows off (draw()); the CPU shadow fits skipped (debug_viewer.cpp
    shadows_wanted); the cleared shadow atlases recorded once and then left as they are (record_shadow_passes, shadow_atlases_idle).
  - The simple shader (map.frag OFF_PROGRAMS, frame block host_water.w & 1): world and character pixels take the plain path (characters with their own diffuse and dye since 2026-12-14, below) (colour x
    baked lightmap under the game's tone) instead of the translated programs; the sky's and the water's programs stay
    (s3_performance_keeps: sky, water, flowing water, both alpha waters, ocean, ocean reflection: the plain path has none of them).
    In its pipeline variant (0x7fffd) the other programs are compiled out: world 112 registers / 205 KB, character 104 / 47 KB (from
    151 / 1.1 MB and 168 / 2.1 MB); it compiles in ~1 s cold and loads from the cache in ~0.5 s.
    - Its light: the plain path's L = lit^2 x the world exposure was 2.2x the programs' (median of the light before the tone,
      inverted from paused 1440p frames of both districts, scratchpad tonefit / tonequant). It also takes the frame exposure the
      programs read (c8.x = extra.z x extra.y) and the curve S3_PERFORMANCE_LIGHT x L^S3_PERFORMANCE_CONTRAST = 0.28 x L^0.84, fitted
      on the 25th / 50th percentiles. After it: mean brightness 0.507 vs 0.520 (DownTown) and 0.643 vs 0.632 (University), the
      percentiles within ~15%; University's white plaza is a little brighter but keeps its detail. The plain path has no specular
      or reflections; the skater's skin comes out a little darker and warmer.
  - Depth pre-pass (mp_depth_prepass, depth_only.frag): the opaque, never-discarded world clusters (DrawCluster::depth_prepass: not
    alpha-tested, not the sky) are drawn depth-only first, in the same order and cull modes; their ranges are no longer joined with
    the others (ClusterCullOptions::split_prepass). The world pipelines of the Performance Mode variant use map_worldinvariant.vert
    (map.vert with an invariant position, renderer/CMakeLists.txt) so both draws give the same depth; every other set keeps
    map_world.vert (an invariant position everywhere moved a few z-fighting pixels in the normal shaders). Fragments per pixel:
    DownTown 1.33 -> 1.16, University 1.79 -> 1.62 (its overdraw is mostly alpha-tested trees, not in the pre-pass).
  - Render distance 300 m (performance_draw_distance; ClusterCullOptions::max_distance): a world cluster whose box is farther from
    the eye is not drawn; the sky, water (the sea to the horizon) and boxes over 250 m across (terrain, backdrops) always are
    (DrawCluster::keep_far); living-world actors at half of it. RENDER_STATS `distance_culled`; SKATE3_PERFORMANCE_DISTANCE=<m>
    tries another (University's overdraw is the same at 100 m: it is near the camera).
  - Bloom off; with bloom off the six chain passes are skipped (the composite reads them only with bloom on, so the picture is the
    same, in every mode). The composite's x1.41 alone is done in place (record_scale_in_place: target + target x 0.41 by the blend,
    every factor in 0..1 so the 8-bit target clamps as the composite did) instead of the composite and its full-size copy back.
  - No MSAA from the next start (main.cpp: the scene pipelines are built for the renderer's sample count for the whole launch); an
    explicit --msaa / --no-aa wins. The rest switches at once.
- Variants: the warm-up of remembered masks waits until this frame's own mask has settled and is in use (one compile runs at a
  time: a remembered mask the pipeline cache did not give back, 0x3f178 here, cost 23-27 s of two threads every launch and held the
  frame's own variant back that long), and a remembered mask that took a full compile (> 5 s) is dropped from map-variants.txt.
  With that, short runs use their variant: DownTown defaults 2.01 -> 1.70 ms.
- Results (fps over three-run windows, GPU ms per frame):

  | 2560x1440, native | DownTown | University |
  |---|---|---|
  | defaults (overhaul on, 4x MSAA) | ~585 (1.70 ms) | ~430 (2.31 ms) |
  | game's own shaders, overhaul / shadows / bloom / MSAA off, 300 m | ~800 (1.24 ms) | ~700 (1.42 ms) |
  | + the simple shader for the world | ~1,175 (0.82 ms) | ~930 (1.05 ms) |
  | + characters on it, shadow atlases kept | ~1,420-1,530 (0.58 ms) | ~1,100-1,170 (0.82 ms) |
  | + the depth pre-pass | ~1,400-1,480 (0.46-0.50 ms, CPU-bound) | ~1,120-1,240 (0.74-0.83 ms) |

  Tried and dropped: a lower render size (1152 x 648: ~1,550 / ~1,640 fps) at the user's word; the first version's 3/4 render size.
  Not measured cleanly: the last change (the water programs kept, keep_far), taken while a testing build of the game was running.
- Hair (2026-12-09, user: "performance mode can we change the hair to render with a harsh threshold alpha measure the frame time
  added"): the simple shader had no cut in the hair's core pass (the 0.7 test is in the translated character branch only), so the
  core pass blended every card at its own alpha and wrote depth over all of it: thin strands, a grey fringe around the head, and
  the two blended passes found nothing in front of it. Now hair_passes draws one pass in Performance Mode (the core pipeline,
  depth write, pc.mode.w 3): map.frag cuts the strands at alpha 0.5 and draws them opaque; no blended passes.
  `SKATE3_PERFORMANCE_HAIR=0` the old way, `=ab` both by turns (one GPU_PASSES window each; the line ends `hair cut|old`).
  Measured by turns in one run (1440p, DownTown spawn, ~160 windows each, medians): the span holding the skater / board
  (GPU_PASSES 11-12) 240 -> 213 us at the game camera, 42.5 -> 36.8 us with the camera on the head; the whole frame 6 and 4 us
  less. It costs nothing: it is one draw instead of three. The fringe is gone; the edge is hard (no MSAA here). Seen with it:
  the simple shader draws the skater without Edit Skater's colours (black hair and darker skin for the default skater's brown /
  light): the translated character program applies them.
- Edit Skater's colours on the plain path (2026-12-14, branch `perf-char-colours`, user: "bugs that left unchased go for it", then
  "Cheap, cause +27 is mad"): the plain path read the mesh's material texture (the default part's: the user's light skin drew dark
  brown) and no dye. Now a character's plain pixel takes the part's own diffuse from its bank (role 0, the texture its program
  reads; the material's alpha is kept for hair's cut), times the square root of its program's dye i_modulateColor1 (generated
  s3_native_dye_register) and the host whole-item tint (word 14). Not there: colour masks, stamps, tattoos, the hair highlight.
  The dye at full strength drew the skin darker than the programs do; the square root is the closer of the two.
  Measured (1440p, University spawn, game camera, the user's skater, old / new exe by turns, GPU_PASSES 11-12 medians): the skater
  / board span 40-53 -> 46-53 us (in the noise). Rejected: the characters on their translated programs, the full look (dyes,
  masks, stamps, tattoos) at 58-75 -> 323-343 us, ~+0.27 ms a frame (normal mode 401 us).
- Open: University is short of 1,500 (its trees' overdraw: an alpha-tested pre-pass would take the albedo's alpha); the sky's
  program holds the world variant at ~110 registers; night and the custom maps / Skater XL maps not looked at in Performance Mode.

## 10. No pipeline compile inside a frame: the glow cards' freeze (2026-12-04)

User: "crash everytime at this point?" with a last_run.log that stops in Skate 2's Funpark online Spot Battle (f_1a_28_ots_svm05_funpark_ol,
San Vanelona); Windows logged AppHangB1 twice, so the game stopped responding (no crash), and "its a recent change, it never used to happen".

- How it was found: a test build with a freeze watchdog (not in main: freeze-harness.patch in the CE main session's notes folder, CMake SKATE3_FREEZE_HARNESS=ON + tools/deck_viewer/freeze_watchdog.hpp: the frame
  loop beats a heartbeat; after 3 / 10 / 30 / 60 s without one every thread's stack goes to gamedata\freeze_report.txt, named from the
  exe's PDB; last_run.log is written line by line). A hidden private online game of that challenge (`--online --online-name freezetest
  --online-challenge f_1a_28_ots_svm05_funpark_ol --online-start-alone --online-start 1 --online-speed`) froze the same way: main thread
  DebugViewer::frame -> join_render (waiting for the render thread), render thread draw_scene -> make_pipeline -> nvoglv64 ->
  nvgpucomp64 (NVIDIA's shader compiler).
- Cause: the glow cards' ONE / ONE pipeline (map_blend_add_pipeline, a66a54ac 2026-12-01: Skate 2's glare / godray cards) was made by
  draw_scene on the first frame that drew a glow card. It compiles the whole world shader (map_world.frag: 1,194,943 SPIR-V words), which
  the log shows taking 24 to 50 s per pipeline with an empty cache (`LOADING pipeline_create ms=45073 ... fs_words=1194943`), while the
  frame waited. The pipeline cache is saved only after a set's compile, and a player who kills the frozen game saves nothing, so every
  run froze again at the first glow card in view.
- Fix: the glow-card pipeline is the map pipeline set's mp_world_blend_add, compiled with the others on their workers (start-up compile
  / map load) into the saved cache; draw_scene binds it and never compiles. A frame feature variant makes none of its own (its frames use
  the base set's, as before). Without one the cards draw with the plain blend. The `LOADING map pipelines ... ms:` line adds "glow cards".
- Other in-frame compiles: paint glow (ensure_paint_emission, paint_emission.frag: 1.7 KB of source) stays; it is small.
- Also seen (not changed): starting the online game reads Skate 2's spatial index on the main thread (online_challenge::Host::
  load_skate2_own -> load_mission_spatial_index, 3.5 s without a frame).

## 11. The online join freeze: a swapped skater no longer re-uploads the map (2026-12-06)

User: "when joining a game or someone else join while your playing the game essentially freezes for a sec". Another player's skater
swapped in (`DebugViewer::replace_extra_actors`) rebuilt and uploaded the whole scene on the game thread: University 531 / 547 ms.
Now the skater model's part alone is replaced in place (`render::build_visual_model`, `VulkanRenderer::update_visual_model`): see
research/ONLINE.md "The join freeze" for the design, the measurements and what is left. Diagnostics: `LIVE_UPLOAD` log lines (each
swap's cost by step), `SKATE3_LIVE_UPLOAD=full` (the old whole upload), `--frame-timing` (`FRAME_SLOW` lines).

## 12. Memory: the 10 GB (2026-12-08, branch `ram-usage`)

User: "ram usage is high asf like 10gb if thats needed then explain why otherwise get that shi down". Private bytes (Task Manager's
"Memory" column is close to it), hidden 1280x720 runs sampled once a second, and the user's own last_run.log (CE My version).

- Where it came from:
  - The map shader's driver compiles. map.frag is 1.2 M SPIR-V words (character) / 0.97 M (world); with no cache hit NVIDIA takes
    25-60 s and ~0.6-0.9 GB for every pipeline built from it. (a) The first start after map.frag changed compiles the base set's
    13 heavy pipelines on hardware_concurrency / 2 = 14 workers at once: 11.0 GB private, 9.7 GB working set, 64 s (5 workers
    8.0 GB / 120 s, 3 workers 6.6 GB / 152 s; made cold with a throwaway specialization bit, the driver's own disk cache otherwise
    answers). (b) The frame feature variants (4.16): every new mask compiled a whole set on two threads (+~2 GB for 1-3 minutes) and
    up to 8 sets were kept. The user's session (weather, time of day, Edit Skater, Party Play, Skate 1) met a new mask every few
    minutes, so a compile was running most of the time: Industrial 5.2 -> 7.2 -> 9.7 GB, Skate 1's San Vanelona 12.1 GB. University,
    60 s: 4.7-6.9 GB with variants, 4.13 GB flat with `SKATE3_MAP_VARIANTS=0`.
  - ChallengeDb (assets/src/challenge_db.cpp): every challenge vault it opened (hundreds, on the mission catalogue's thread) parsed
    its own copy of data/db/skaterschema.vlt / .bin and of the whole name table: ~640 MB of small objects.
- Changes:
  - Variants (vk_renderer.cpp select_map_variant): a frame whose own mask has no set draws with the kept set that leaves out the
    most blocks, every one of them off this frame too (what it leaves out could not have run; everything else is gated in the
    shader as in the base set, so the picture is the base set's). The frame's own mask then compiles after 1800 frames of it
    (`map_variant_settle_covered`), 90 as before when only the base set would draw. 4 sets kept (was 8), 1 compile thread (was 2).
    The remembered masks compiled ahead come from the pipeline cache or not at all (VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_
    REQUIRED_BIT, Vulkan 1.3 pipelineCreationCacheControl): a new build no longer cold-compiles masks the run may never use; one
    the cache lacks leaves map-variants.txt ("MAP_VARIANT off=... was not in the pipeline cache: not compiled ahead").
    `MAP_VARIANT using ... (a kept set within the mask)` marks the covering set.
  - The base set's workers (compile_map_pipelines): as many as the free memory holds at ~1 GB each with 3 GB left over
    (GlobalMemoryStatusEx), at most hardware_concurrency / 2. With the memory free the first start keeps its 64 s; a PC without it
    no longer pages. From the cache each job is ~0.1 s whatever the count.
  - attrib_vlt.hpp `AttribSchema`: the parsed schema pair and its names, shared by every AttribDatabase loaded over it
    (`AttribDatabase::load(schema, vlt, bin)`); a `NameTable` can sit over a shared base. ChallengeDb parses the schema once.
- Results (same exe before / after): loading screen 1.73 -> 0.99 GB; University after the load 3.8 -> 3.0 GB; University 80 s
  session mean / max 5.70 / 6.90 -> 3.61 / 3.73 GB; six Challenge Map trips University <-> Industrial (`SKATE3_TEST_TELEPORT`, 600 frames
  each): mean 5.66 -> 4.07 GB, max 7.43 -> 4.73 GB, no cold compile (Industrial's mask 0x80538 drew with the kept 0x80138); Skate 1's
  San Vanelona after the load 5.2 -> 4.3 GB, 80 s mean / max 7.17 / 8.75 -> 5.77 / 6.37 GB (its own
  mask compiling cold on one thread meanwhile). ctest -E world_query_candidate 251/251.
- Kept, because something needs it (operator new, University; Skate 1 in brackets):
  - the decoded district for a reload of the same map (Edit Skater / Party Play / a trip back): ~200 MB (~560 MB);
  - the animation clips decoded ahead (4.11, no 1.5-3.5 ms hitches): 178 MB;
  - the streamed Tex copies of the cells loaded now (WorldTextureStream `streamed_high`): re-applied when the map is uploaded again
    (`current()`), dropped when the cell unloads: 90-240 MB;
  - the Glow Painter's world triangles (render::GlowPaintPicker: the brush and the painted street lamps): 96 MB (300 MB);
  - collision 90 MB (202 MB) and the off-board BoardWorld ~110 MB;
  - the rest of the private bytes (~1.5-2.5 GB) is the driver's: device memory's host side, the pipelines, the pipeline cache.
- Tools: `SKATE3_ALLOC_REPORT_MB=N` (tools/deck_viewer/alloc_report.cpp, the exe's operator new / delete): every allocation of N MB or
  more and a sample of the smaller ones (one per `SKATE3_ALLOC_REPORT_SAMPLE_KB`, default 512, allocated bytes) by call
  stack, printed every `SKATE3_ALLOC_REPORT_SECONDS` (20) as ALLOC_REPORT lines. Function names need the exe's own PDB: Release
  builds write none, so link the measuring exe with the environment variable `LINK=/DEBUG:FULL` (a stale skate 3.pdb gives wrong
  names; /OPT:ICF still folds a few). The `LOADING cpu` / `LOADING gpu phase` lines now end with private_mb / peak_working_set_mb.

## 13. After the RAM fix: the variant compile's threads; where the frame goes; shipping shaders (scope) (2026-12-09)

User: "that ram fix you did yesterday something in yesterdays playtest EATS performance my guess is the ram fix, we in general need to
get performance better wispps runs considerably better on the same maps", then "scope the work to make it possible to distribute
precomped shaders to people as some people on low low low end hardware really struggle with the first boot".

### The regression (fixed)

- The user's playtest log (build 619025, the first session after the update): DownTown 13,293 frames and most of University drawn with
  the base set (`MAP_VARIANT using off=0x0`), its own set `off=0xbf4b8 workers=1` ready after 211 s (six heavy pipelines at ~33 s each,
  one after another: the pipeline cache misses after every map.frag change). Section 12 had cut the variant compile to one thread.
- Now `map_variant_workers()`: every hardware thread (user: "make shader compilation use as much as the CPU threads as available on
  the hardware"), as far as the free memory holds them (~1 GB a worker, 4 GB left over), one a pipeline at most
  (`SKATE3_MAP_VARIANT_WORKERS=N` overrides). The start-up compile likewise takes every hardware thread now (was half of them; the
  same memory guard, 3 GB left over). On this PC (28 threads) every pipeline of a set compiles at once: a cold set (0x807fd, Graphics
  Overhaul off) was ready after **44 s** with 15 workers (its slowest pipeline), against 73-80 s with 6; the start-up compile already
  had one worker a pipeline, so it is unchanged here and faster on CPUs with fewer threads.
- Measured (RTX 4070 Ti SUPER, DownTown 2560x1440 uncapped, hidden, this branch):

| run | set | fps |
|---|---|---|
| cold (map.frag changed) | base 0x0, then its own after **73 s** (6 workers; the start-up compile held the load 60 s) | 408 on base |
| cold, every thread (Graphics Overhaul off) | base, own 0x807fd after **44 s** (15 workers) | 459 base, 583 own |
| warm, default mod settings (A / B / A) | own set from the cache in 0.17 s / base only (`SKATE3_MAP_VARIANTS=0`) / own | 493 / 434 / 494 |
| the user's settings (config.ini + Graphics Overhaul storage, cold) | base, own 0xbf030 after 80 s | 368 base, 381 own |
| Performance Mode (cold variant) | 0xffffd after **6 s** | 1004 base, 1364 own |

  So the base set costs ~12 % at the default settings and ~3.5 % with the user's (most blocks on); the playtest's loss was minutes of it.

### Where the frame goes (the user's settings)

`SKATE3_GPU_PASSES=1`: 2.6 ms GPU a frame; checkpoint 5-6, the world opaque pass, **1.6 ms (61 %)**; 11-12 (the characters' / blend
passes) 0.5 ms; the rest < 0.2 ms each. CPU (`SKATE3_FRAME_PROFILE`): ~0.6 ms host, 0.54 ms record: GPU-bound. The depth pre-pass is
already on, so the cost is the world uber-shader per covered pixel: every translated TU3 world program in one module (map_world.frag
974,837 SPIR-V words, map_character.frag 1,218,638) behind a switch, plus the Graphics Overhaul blocks. Performance Mode, which leaves the
translated programs out (OFF_PROGRAMS) and the blocks, runs 2.8x faster; that is the size of the lever.

### Shipping precompiled shaders: scope

- **What cannot be shipped.** The slow step is the driver's SPIR-V -> GPU code compile. Its result (VkPipelineCache, or
  VK_KHR_pipeline_binary) is only valid for the same GPU (vendorID / deviceID), the same driver build (pipelineCacheUUID) and usually
  the same driver version: a cache made here is rejected on any other PC, and on this PC after a driver update. Shipping caches would
  mean one per GPU x driver combination, re-made at every driver release: not workable for testers. SPIR-V is already shipped (inside
  the exe); pre-optimising it offline (spirv-opt with the spec constants frozen) buys little: the driver already drops the dead blocks
  of a specialisation (the Performance Mode set: 974 k words in, compiled in 3 s).
- **What makes the first boot bearable instead (recommended, in order):**
  1. *Boot on the small set.* The start-up compile (`prepare_map_pipelines`, the loading screen waits for it) is the base set: 60 s on
     this PC with 14 workers, and on a 4-core / 8 GB PC (2 workers by free memory) roughly 5-10 min. Compile the Performance Mode
     specialisation first (OFF_PROGRAMS + the blocks: 3 s a pipeline here, 6 s the set) and start the game on it; compile the base set
     (and the frame's own variant) behind it at low priority, workers by free memory; swap in when ready (the variant swap exists:
     `use_map_set`). Needs: a "fallback" set that may draw a frame whose mask it does not cover (the look is Performance Mode's until the
     full set is in; today a set is only used for masks it covers), a small "preparing shaders (first start)" note, and the start-up
     wait limited to the small set. Estimate: 1-2 days, all in vk_renderer.cpp + a HUD line; risk low (the swap and the cache exist).
  2. *Remember the user's mask across updates.* map-variants.txt already lists the masks a machine used; after an update the cache
     misses, so the first set compiled after the small one should be that remembered mask (not the base set): the user's own look
     arrives first. Small change on top of 1.
  3. *Split the world uber-shader per TU3 program* (as the retail game compiles each program on its own): each pipeline small (seconds
     to compile, fewer registers, better GPU occupancy: also the main runtime win, see above), compiled lazily for the programs in view
     with the Performance Mode shading as the stand-in until each is ready. Large: the program dispatch, the material binding and the
     variant system change (weeks); it is the real answer to both "first boot" and "Wispp's runs better".
- Not worth it: per-GPU cache downloads (validity above); a launcher-side "warm-up" that runs the same compile (same time, just moved).

### Shader libraries: each map shader compiled once a set (built 2026-12-09)

User: "could we pack some prequisites into the exe to make the compilation faster too" -> "Yes, build it". Nothing more can be packed
into the exe (it already carries SPIR-V, the last device-independent form), but the driver was asked for the same work many times: a
set is 15 pipelines and 12 of them carry one of the two map fragment shaders (map_character.frag 1.22 M words: 5 pipelines;
map_world.frag 0.97 M words: 7), differing only in blend, cull, depth and target states.

- **How.** VK_EXT_graphics_pipeline_library (+ VK_KHR_pipeline_library), used only when the driver links fast
  (`graphicsPipelineLibraryFastLinking`): `compile_map_pipelines` starts two tasks that compile the fragment shaders as
  fragment-shader libraries (`make_fragment_library`, with the set's s3_frame_off), and each of the 12 pipelines builds a small library
  of its own states (vertex input, vertex shader, rasterizer, blend, formats) and links the two (`make_pipeline`, through the
  thread-local `map_fragment_libraries`). The fragment library holds the depth state, which those pipelines do not share: depth write
  and compare are dynamic in it, and `bind_map_pipeline` (the 19 map bind sites) sets them from the pipeline's record
  (`linked_pipelines`). A library lives until the last pipeline linked from it is destroyed (`destroy_map_pipeline`; the spec does not
  say plainly that a linked pipeline outlives its libraries). No multisample state in the fragment library: the reflection cube links it
  single-sampled. The park marks, the character mark and the depth pre-pass have their own small shaders and stay whole compiles.
  Workers: at most 4 (two compiles, the rest small). The cache file gets a `-lib` suffix (the enabled feature changes the driver's key).
  `SKATE3_PIPELINE_LIBRARIES=0`: whole compiles, as before; `SKATE3_SHADER_STATS` also uses whole compiles. The log line says
  `PIPELINE_LIBRARIES on` and the compile lines give the two library times.
- **Measured (RTX 4070 Ti SUPER, 28 threads, DownTown 1440p).**

| | before (whole pipelines) | shader libraries |
|---|---|---|
| start-up set, cold | 14 workers, held the load ~60 s | 2 compiles: character 25 s, world 60 s (held the load 57 s) |
| frame's variant, cold | 44 s with 15 workers (0x807fd), 73 s with 6, 211 s with 1 (user log) | 47.5 s (0x80138: character 27 s, world 47.5 s) |
| driver compiles of the map shader a set | 12 | 2 |
| variant from the cache | 0.7 s | 0.05 s |
| frame rate, warm (median, A / B / A) | 490 | 488 / 491 |
| image (tick-paced still, variant set) | | 0 px of 1.44 M differ |

  On this PC the wall time is the same (it ran all 12 at once; the driver also shared some identical compiles: the old char blend and
  hair times were equal to the 0.1 ms). The gain is on fewer threads and less memory: a 4-thread PC ran the 12 in three or more rounds
  and now runs 2 at once (estimate ~2-3x sooner; 1-2 threads ~3-4x), with ~2 GB of compile memory instead of up to ~11 GB. The world
  library compiles slower than the whole world pipeline did (47-60 s vs ~34 s): it is compiled without the vertex shader and outputs.
  Validation (`--validation`, shader checks off): no library or dynamic-state messages; the one message, a depth texture's barrier
  layout (VUID-VkImageMemoryBarrier2-oldLayout-01210), comes from older code.

### Shader safety: libraries on NVIDIA only, a crash guard (2026-12-10)

A tester on a build with the shader libraries and the every-thread compile: "new version insta crashes and my graphics driver gives
crash report now" (launcher: exit code 3221225477 = 0xC0000005); user: "it did touch the renderer you changed shader compilation".
No log yet (GPU / driver unknown; a driver crash report window is what AMD's driver shows). Both changes were only ever run on the
user's RTX 4070 Ti SUPER.

- **Shader libraries on NVIDIA only** (vendor 0x10DE). Any other card compiles whole pipelines, as before 2026-12-09.
  `SKATE3_PIPELINE_LIBRARIES=1` asks for them on any card with fast linking, `=0` never. Log: `PIPELINE_LIBRARIES off (tried on
  NVIDIA only ...)`.
- **Crash guard** (vk_renderer.cpp `shader_guard_enter` / `_leave`, `read_shader_safe_mode`). `local/cache/shader-compile-running-<pid>.txt`
  exists while the Vulkan device is created and while any map pipeline compile runs (process-wide count; written with what was
  running). A closing game (the renderer's destructor with `game_closing()`) removes it, so a close in the middle of the first-start
  compile is no crash. At the next start's device pick, a guard file whose process is gone means that game ended inside the driver's
  work: `local/cache/shader-safe-mode.txt` is written with the GPU + driver (vendor-device-driverVersion) and what was running.
- **Safe mode** (while that file names this GPU + driver; another driver drops it and tries the fast way): no shader libraries, the
  start-up compile on half the hardware threads, a variant on one thread (the build before 2026-12-09). Log: `SHADER_SAFE_MODE on`.
  Deleting the file tries the fast way again.
- So a tester whose driver faults in the new compile crashes once more at most, then starts on the old path.

## 14. Resolution and Resolution Scale; the world shader split, measured (2026-12-09)

### Resolution / Resolution Scale

User: "add the option in the video settings for allowing both resolution picking between normal reses, and also add a resoultion
scale thats between 50% to 200%".

- Game Settings > Video Settings, after Performance Mode: **Resolution** (Native, then the 720 / 900 / 1080 / 1440 / 2160-line sizes at
  the window's own shape; a saved size not among them is added at the end) and **Resolution Scale** (50..200 % in 5s). Both apply
  from the next frame, stay for the launch and are written to config.ini (`resolution = native | WxH`, `resolution_scale = 100`);
  `--resolution` / `--resolution-scale` for runs. A demo render keeps its own size.
- render_resolution.hpp: `RenderResolution::scale` multiplies the size the mode gives (the window's or the picked one), to even sides,
  64..16384; `ui_at_output` draws the UI (HUD, menus) over the presented picture at the window's size (vk_renderer.cpp: the UI pass
  moves after the upscale / reduce, record_ui_pass with the presented rectangle), so text stays sharp at 50 %. A frame read back from
  the internal image (photos, internal screenshots) keeps its UI in it as before. The presentation was already there: bicubic
  enlarge, linear reduce. main.cpp also sets it on the renderer carried from the loading screen (DebugViewer::set_render_resolution).
- Measured (DownTown spawn, 2560x1440 window, uncapped): 50 % ~730 fps, 100 % ~400, 200 % ~182 (the first two on the base pipeline
  set, the shader had just changed; approximate). Screens: dec09 res_compare.png (50 % vs 200 %: scene soft / sharp, HUD equally sharp).
- Fixed with it: main.cpp wrote `performance_mode = off` into a config.ini without `fov_percent` at every start (the "once, so the
  launcher lists it" line had slid under the fov_percent check); it is back under `performance_mode`.

### Splitting the world uber-shader by program: measured, not worth it

User: "could u Split the world uber-shader up and record the frame rate difference". Before re-plumbing the world draws into
per-program pipelines (the world is drawn in large ranges merged across materials, 47 translated programs behind a per-pixel switch:
an agent's map of it is in the session notes), the gain was measured: every case of `s3_native_world_program` guarded by a
specialisation constant (bit k = PROGRAMS[k] of tools/generate_world_shader.py), SKATE3_PROGRAMS_OFF compiling chosen programs out of
every map pipeline, SKATE3_SHADER_STATS for the registers, GPU_PASSES 5-6 for the world opaque pass (DownTown spawn, 1440p).

| world pipeline | registers | binary | world opaque | fps |
|---|---|---|---|---|
| base set, all programs | 168 | 1.43 MB | 1461 us | 408 |
| base set, the programs DownTown never names left out | 168 | 0.86 MB | 1424 us (-2.5 %) | 412 |
| frame variant 0x80138, all programs | 128 | 1.21 MB | 1050 us | 488 |
| frame variant, the unused programs out | 128 | 0.65 MB | 1047 us (-0.3 %) | 491 |
| frame variant, only defaultenvironment + baseenvironment (others magenta) | 128 | | 909 us | 575 |
| frame variant, no program at all (every pixel magenta) | 128 | 0.33 MB | 656 us | 649 |

- The register count does not come from the programs: with none of them compiled in, the frame's variant still needs 128 (the
  base set 128 of its 168). A pipeline per program (or per family) keeps 128 registers; the most it can save is what leaving the
  unused programs out saved, 0.3-2.5 %, at the cost of more pipelines (more compiles), more binds and a draw order to keep
  (coplanar decals). Not built, and the measuring tooling was removed (user: "get rid of the split stuff it's not needed").
- Where the world pass goes instead: ~650 us of the 1050 is the shared code every world pixel runs around its program (the frame
  variant's blocks that are on, the shadow / light / fog / tone tail, the stand-in inputs), ~250 us the two city programs, ~140 us
  the rest. The next step is to cost the shared blocks one by one (a switch to force OFF_* bits per frame, then GPU_PASSES 5-6)
  and slim or variant the expensive ones.
## 15. Graphics Overhaul: what each part costs, and the lamps by day (2026-12-09, branch `gfx-plus`)

User: "how can we improve the graphics overhaul while keeping performance good". THIS PC's GPU is an RTX 3070 (the `device=` line),
not the 4070 Ti SUPER of section 2. Hidden, 2560x1440, uncapped, `--no-aa --mod weather=off`, University spawn, the user's own
`graphics-overhaul/storage.txt` (Dynamic Lighting, heavy fog, citrus_orchard_puresky sky at Sky Brightness -1, lamps Auto, bloom 7),
SKATE3_GPU_PASSES medians, base pipeline set (MAP_VARIANT off=0x0), one setting changed per run:

| run | GPU ms | world pass (5-6) |
|---|---|---|
| overhaul off | 3.01 | 2.52 |
| the user's settings (two runs) | 6.59 / 6.86 | 5.47 / 5.65 |
| street lamps Off | 4.14 | 3.29 |
| retail sky | 4.02 | 3.17 |
| Dynamic Lighting off | 5.87 | 4.81 |
| fog Off | 6.25 | 5.14 |
| Live Reflections off | 6.21 | 5.29 |
| Dynamic Shadows off | 6.40 | 5.28 |
| Subsurface Skin off | 6.85 | 5.68 |
| MSAA 4x | 7.10 | 5.77 |

The lamps changed 0 pixels there (paused screenshots, lamps Auto vs Off). Cause: Auto lamps were sent while median x scale <= 0.1751,
and Sky Brightness -1 puts every custom sky at exactly 0.175 (the automatic level 0.35, halved), where host_lamp_strength() is
exactly 0. Now sent only while the shader's level is below 0.5 - 1e-6 (vk_renderer.cpp `night_lit`). Old vs new: 0 px in six paused
scenes (University day / dusk / night / lamps On, DownTown day / night); University 6.06-6.61 -> 3.89-4.02 ms, DownTown 3.0-3.4 ->
2.7-3.2 ms. Scratch tools: gorun.sh / summ.py / pix.sh in the session scratchpad (not kept).


## 16. Registers the frame cannot use: the material census, the lean world pipeline, the sky's settle (2026-12-11, branch `perf-pass`)

User: "research optimization techniques and try to get our game running better, as this used to run on such shit hardware we should
be able to run this incredibly well". Measured on the RTX 4070 Ti SUPER (section 2), 2560x1440 hidden, uncapped, with the user's own
config.ini and Graphics Overhaul / weather settings (copied from My version: lamps On, Dynamic Lighting, Live Reflections, a custom HDRI
sky, Scene Refinements, Surface Detail, water shader + ocean, After Rain wetness 6; MSAA off): frame mask 0x23f020.

### Research (what the other recompiled 360 games do)

- Unleashed Recompiled (the Sonic Unleashed 360 static recompilation): XenosRecomp gives each guest shader its own pipeline (no uber
  shader), a few specialization constants only (alpha test, R11G11B10 unpack); pipelines compile on the streaming workers while
  assets load, plus a shipped list compiled behind the intro; waitable swap chain waited before input polling.
- AMD's occupancy guide (gpuopen "occupancy explained"): registers are allocated for the shader's worst branch "even if that branch
  is never taken". NVIDIA's Vulkan do's and don'ts: specialization constants to cut registers and instructions.
- So the uber shader's cost is not only the code a pixel runs: every block compiled in raises the register count of every pixel.
  The frame feature variants (4.16) already compile out what the whole frame has off; what is left is code that only some
  materials can run.

### Where the frame went (DownTown spawn, user settings, before)

340 fps, GPU 2.92 ms (the CPU waits on it): world opaque pass (GPU_PASSES 5-6) 1.84 ms, the skater 0.6 ms. `SKATE3_FORCE_OFF=<hex>`
(new, measurement only: ORs blocks into the frame mask; the picture changes) costed each block, one run each:

| block forced off | GPU saved |
|---|---|
| street lamps + Neon Indicators (OFF_LAMPS) | ~680 us (world -500, skater -250) |
| weather + wet ground (After Rain) | ~440 us |
| Scene Refinements | ~290 us |
| Live Reflections (shader side; the face capture is another ~150 us) | ~290 us |
| custom HDRI sky | ~260 us |
| water planes + ocean | ~255 us (DownTown's spawn view shows almost no water: register cost alone) |
| Dynamic Lighting | ~110 us |
| fog / lamp halo (atmosphere) | ~60 us |
| Subsurface Skin | ~20 us |

SHADER_STATS (whole compiles): world fragment 168 registers, character 247.

### Changes

1. **Material census** (vk_renderer.cpp `map_host_detail`, map_frame_off): Surface Detail (OFF_DETAIL) runs only for
   visual_material_flags::host_detail materials, which only custom / Skater XL maps have. A map (and live model) without one gets
   OFF_DETAIL in its mask: world 168 -> 128 registers, character 247 -> 168. Skater pass 595 -> 489 us. Exact (the block cannot run).
   `SKATE3_MAP_CENSUS=0` = the old masks.
2. **Lean world pipeline** (`mp_world_lean`): the world opaque pipeline compiled a second time with map.frag `S3_CLASS_NO_WATER |
   S3_CLASS_NO_SKY | S3_CLASS_NO_GLASS` (bits 22-24 of s3_frame_off, never in a frame's mask): water_surface, sky_pixel, the Skate 2
   sky and the glass families fold to false, and their code goes. `DrawCluster::full_class` (visual_map.cpp finish_clusters: water,
   sky flag 128 / family 40 / skate2_sky, families 13 / 16) and `ClusterCullOptions::split_class` keep ranges of the two kinds apart
   (Range::full, the sort pieces carry it); the world pass binds the lean pipeline for the other ranges and the whole one for these, in
   the same order. Clusters are one material each (one island = one mesh = one material). Variants only (a third fragment library):
   the start-up compile and the first boot are as before. `SKATE3_LEAN_WORLD=0` = off.
   - Interleaved A/B, two pairs: 338 -> 365 fps, world pass 1.90 -> 1.68 ms.
   - Picture: tick-paced stills (`--script-input still --script-live`, 1500 ticks) lean vs off: DownTown spawn 0 px, Industrial
     spawn 0 px, University spawn 0 px, DownTown high view (-254,140,32) 1 px of 3.7 M at 2 levels (the known noise spot there).
3. **The sky's settle** (`render::host_sky_pending`, set by assets host_graphics_tick): a custom sky decodes for a second or more after
   the map; until it arrives the mask is the retail sky's. That mask settled at 90 frames (0.3 s uncapped) and compiled first: after
   every update (cold pipeline cache) a whole set (~70-90 s of every thread) the run never used, then the real one. The mask is now not
   settled while a sky decodes; the first compile is the right set.
4. **The subgroup's lamps** (map.frag host_lamp_mask; frame flags.z bit 0): each pixel's cell mask OR'd over the subgroup
   (subgroupOr), so the lamp loops visit one list in one order for the whole subgroup. Exact: a lamp not stamped in a pixel's cell is
   out of its range (build_lamp_grid stamps a superset with a 0.05 m margin; outside the grid no lamp reaches), so host_lamp_reach
   gives 0 and the loops skip it before adding anything; the lamps that do reach add in the same index order. Not the heads (their
   stamp has no margin). Union on vs off: no difference; but the shader with this code (on or off) is faster than without it
   (driver code generation; four runs each way): DownTown 365 -> 385-390 fps, University 232 -> 252-253. Kept on;
   `SKATE3_LAMP_UNION=0` = each pixel's own list. fragment_subgroup_vote() also asks for subgroup arithmetic now (a device without
   it takes the *plain shaders, as one without vote did).

### Tried and dropped

- **Alpha-tested depth pre-pass** (map.frag built with SKATE3_ALPHA_PREPASS: return right after the alpha test, cutoff + 1/128 so it
  only writes depths the world pass surely keeps; the alpha-tested clusters drawn with it after map_depth's pre-pass). University
  234 -> 211 fps (+420 us): main-pass fragments only 7.16 M -> 6.56 M. University's overdraw (`SKATE3_MAP_FRAGMENTS=2`, new: the world
  pass alone, 1.94 fragments a pixel against DownTown's 1.11) is mostly the transparent part of the leaf cards, which runs the
  dynamic light and the lamp loop before the alpha test discards it, not leaf layers behind leaf layers. An early alpha test would need
  proof that a translated program's alpha never reads the light (not done).

### Diagnostics added

`SKATE3_FORCE_OFF=<hex>`, `SKATE3_MAP_FRAGMENTS=2`, `SKATE3_LAMP_STATS=1` (lamps per grid cell: University 64 radial lamps, 30 m
range, 8.7 m cells, 11.4 lamps per lit cell, at most 39).

### Result (user settings, spawn, game camera, interleaved runs)

| | before (CE main 9b010e2f) | after 1-3 | after 1-4 |
|---|---|---|---|
| DownTown | 340 fps (GPU 2.92 ms) | 365 | **385-390** (GPU ~2.55 ms, world pass 1.51 ms) |
| University | (not measured on the old exe) | 232-234 | **252-253** (world pass 2.85 ms) |

Survey after 1-3: Industrial 325, Skate 2 San Vanelona 451 (render thread: cull 1.07 ms, record 1.44 ms, 1242 draw calls), Skate 1 471.
Picture (the finished build, everything on vs `SKATE3_LEAN_WORLD=0 SKATE3_LAMP_UNION=0`, tick-paced stills): DownTown spawn, Industrial
spawn, University spawn 0 px; DownTown high view 6 px at <= 2 levels, as two runs of the same settings there (noise).
Checks: ctest -E world_query_candidate 256/256 (the two hud_colour tools do not build with this worktree's /Zi configure, C1128; their
sources are untouched), skate3_rendering_tests (new: split_class ranges, the lean class of environment.default / tree.default).

### Left (by size, user settings)

- Street lamps + Neon Indicators ~0.7 ms at DownTown (University: 64 radial lamps, ~11 a lit pixel): the lighting itself, not the cull.
- University's leaf cards: the transparent part of each card runs the dynamic light and the lamp loop before its alpha test.
- The skater (~0.45 ms for a few % of the screen: 168 registers, lamp shadows 9 taps x 3 lamps, no depth pre-pass).
- After Rain ~0.44 ms, Scene Refinements / Live Reflections / the custom sky ~0.25-0.3 ms each.
- Skate 2's render thread (cull + record ~2.5 ms of CPU a frame): fine here, the limit on a weak CPU.

## 17. Foliage: the early alpha test and the alpha-tested depth pre-pass (2026-12-11, branch `perf-pass`)

User: "somehow weve gotta get the tree alpha rendering better cause its like halfing some players frame times from like 600 facing away to
300 facing trees", "the worst cases are on the skate 1/2 maps as they have alot of foliage". Measured as section 16 (RTX 4070 Ti
SUPER, 2560x1440 hidden, the user's config.ini and mod settings, frame mask 0x23f021), but the user's own game and another session's
test shared the GPU, so every number below is an in-process A/B (`=ab`: the two modes by turns, one 120-frame RENDER_STATS window
each, each window against the mean of its two neighbours; a run's median of those ratios), not fps between runs.

### What the trees are

Not blended. tree.default / animated.tree / environmentsimple.alphatest are alpha-tested (assets world_district.cpp: alpha_mode 1),
drawn in the opaque world pass; map.frag discarded a fragment under the cutoff at the end of main(). Skate 2's San Vanelona: 2.03 M
animated.tree, 308 k tree.default, 180 k alphatest triangles (plus 568 k blended environment.transparent). `SKATE3_ALPHA_CENSUS=1`
(new, load-time log): triangles by alpha mode / family and the 50 m cells with the most alpha-tested area (where to test: Skate 1's
park at (500, -27, 200); Skate 2's are hillside forests where a spawned skater keeps falling).

All three translated programs output their i_diffuse texel's alpha and nothing else (the named Xenos listings: tree_defaultPS
`max oC0.w, r0.w, r0.w` after `tfetch2D r0, r0.xy, tf4`, treeanimate_defaultPS r2.w, alphatestdefaultenvironment_defaultPS
`max oC0, r5, r5` with r5.w never rewritten), each fetching it the same way (bank word 32, samplers[0], fetch constant 6 with
constant 7's LOD bias 0). The stand-in path (Skate 1 / 2 worlds, custom maps) tests albedo.a.

### Where a leaf's time goes (Skate 1 park, diagnostics since removed)

Every alpha-tested pixel cut at the top of the shader (the most shading could save): 0.81 of the frame. Their triangles moved out
of view in map.vert (everything but the vertices): 0.72. So foliage is ~28 % of that frame, ~19 % of it the shading of fragments that
are then discarded or hidden: a leaf card's see-through part and every leaf behind the front one ran the live light, the lamps, the
translated program and the tail before the alpha test. The old pre-pass (section 16 "tried": its main pass kept the late alpha test,
so it still shaded every see-through fragment) explains why that attempt lost.

### Changes

1. **The early alpha test** (map.frag after the back-face discard; frame flags.z bit 1, `SKATE3_EARLY_ALPHA=0` off, `=ab`): the
   same test early (the stand-in path's albedo.a; for the three programs `s3_world_diffuse_alpha`, the same fetch, 1/256 under the
   cutoff), a fragment dropped only with its whole 2 x 2 quad (subgroupQuadSwap*: no surviving derivative loses a neighbour; quad
   operations are now part of fragment_subgroup_vote). Exact. ~3 % at the Skate 1 park: few quads are all gap.
2. **The alpha-tested depth pre-pass** (`SKATE3_ALPHA_PREPASS=0` off, `=ab`): the existing world depth pre-pass (map_depth.frag, the
   `==== optimize ====` one; `SKATE3_DEPTH_PREPASS=0` off) used to discard every alpha-tested fragment. Now, in the runs the renderer marks (push mode.y bit 31: the
   DrawCluster::alpha_prepass ranges), it tests alpha for the materials whose alpha it can take exactly (stand-in albedo; native with assets::SkateMaterial::native_diffuse_alpha, set by
   viewer/src/retail_world.cpp for the three programs; Scene Refinements' distant-leaf footprint from flags.z bit 5) and writes the
   kept fragments' depth. The world pass draws those clusters (DrawCluster::alpha_prepass, split_alpha ranges, Range::alpha) after
   every other range with depth EQUAL, no depth write and map.frag's own alpha tests off (push mode.y bit 31: the pre-pass decided
   the coverage, so a last-bit difference between the two compiles cannot leave a hole): the see-through part and the hidden leaves
   are rejected before shading. Depth write / compare are dynamic on the world opaque and lean pipelines (linked: from the fragment
   library; otherwise make_pipeline's map_dynamic_depth, recorded for bind_map_pipeline). Off in Performance Mode (its own pre-pass)
   and in a skate.Park session (static materials switch to `skatepark` programs the pre-pass does not take).
   - Drawn in their front-to-back place, switching the compare between GEQUAL and EQUAL many times a frame, it cost DownTown 11 % and
     Skate 2's spawn 5 % (the GPU's coarse depth cull, presumably); after the rest (the pre-pass holds every opaque depth already, so
     the order no longer decides what is shaded) the switch happens once.

### Result (pre-pass on vs off, paired in-process windows; changes 1 and 2 both in, change 1 on in both modes)

| view | quieter GPU (cut-outs drawn last) | busy GPU (user's game, final build) |
|---|---|---|
| Skate 1 park (500, -27, 200) | **0.831** (3.56 -> 2.87 ms, 281 -> 348 fps) | 0.881 |
| University under the trees (285, 76, -447, yaw -113) | **0.862** (5.78 -> 4.97 ms, 173 -> 201 fps) | 0.931 |
| Skate 2 spawn (distant palms) | 0.951 | 0.976 |
| DownTown spawn | 1.016 (q1 1.003, q3 1.087) | 1.072 (q1 1.00, q3 1.17) |

(Before the cut-outs went last: Skate 1 park 0.904, University 0.949, Skate 2 spawn 1.049, DownTown 1.108.) DownTown, with little
foliage, is about even: the pre-pass's extra alpha fetches and the split ranges against what its fences save.

Picture (the variant set 0x23f021, tick-paced stills `--script-input still4000 --script-live`, both sides capped at 90 fps: the
Skate 2 look has a wall-clock part that made uncapped stills differ by ~145 k px at <= 3 levels with or without this, and by 11 k px
between two identical runs): pre-pass on vs `SKATE3_ALPHA_PREPASS=0`, Skate 1 park 0 px, University under the trees 0 px, DownTown
spawn 0 px, Skate 2 spawn 2 px of 3.7 M (isolated pixels on a wall and the ground: an alpha-tested surface at exactly another's depth
now draws after it, so it wins the tie). The base set (the start-up shaders): University trees 0 px, DownTown 0 px, Skate 1 park 1 px.

### Diagnostics

`SKATE3_ALPHA_CENSUS=1`, `SKATE3_EARLY_ALPHA=ab`, `SKATE3_ALPHA_PREPASS=ab` (RENDER_STATS `mode early_alpha / late_alpha`,
`mode alpha_prepass / no_alpha_prepass`).

### Left

- The cut-out ranges that stay on the late test: other translated alpha programs (DMOs, park pieces, the `skatepark` technique),
  custom maps' Surface Detail materials, Performance Mode (its own pre-pass; its trees are on the stand-in path and could join).
- Skate 2's 568 k blended environment.transparent triangles: a blended fragment with alpha 0 changes nothing (SRC_ALPHA /
  ONE_MINUS_SRC_ALPHA) and could be dropped early, the same quad rule.
- (Done, same day, user: "just make it in main") the pre-pass first read three bank words per native fragment (program, layout,
  DMO kind) to decide it could take it; the renderer now marks those runs (push mode.y bit 31), so it reads only the texture id.
  A quieter GPU, paired: DownTown spawn 0.994 (q1 0.972, q3 1.011; 321 -> 323 fps, was 1.016), Skate 1 park 0.833 (278 -> 333 fps).
  Stills on the variant set, on vs off: DownTown, University trees 0 px; Skate 1 park 0 px outside a TRAX track notice one run showed.

## 18. Foliage after the shader rewrite: Skate 1's cut-outs back on the alpha pre-pass (2026-12-15, branch `shader-rewrite`)

User: "get on the tree optimzation asap, cause i think alphas effect frame time alot". Measured while the user's own game shared
the GPU, so the pass times below are back-to-back runs (each twice) and the fragment counts are the load-independent number
(`SKATE3_MAP_FRAGMENTS=1` the opaque map draws' fragment shader runs, `=2` the world pass alone; per screen pixel, 2560x1440).

**Found.** Section 17's alpha-tested depth pre-pass takes a translated material only when `SkateMaterial::native_diffuse_alpha`
says its output alpha is its i_diffuse texel's. Skate 1's materials moved to their own programs (SHADER_LEAN.md 19..25) without
that mark, so every Skate 1 leaf went back to the late alpha test: each layer of each card ran its whole program first.

**Fix** (viewer/src/retail_world.cpp apply_skate1_programs). tree.psh: `outcol.a = (tex2D(diffuse) x palette).a`;
transparentlightmap.psh: `outcol.a = tex2D(transparent).a`; PS_Fog_Tone keeps it (their sources). So a `tree` material with
palette.a = 1 and a `transparentlightmap` material with the one picture in both slots are marked: all 2,026 and all 775 of
Skate 1's world. The load prints `SKATE1_PROGRAMS alpha-tested materials on the alpha pre-pass: ...; on the late test: ...`
(left: environmenttransmap 270, specnormaltransmap 141, spectransmap 77, glare 101).

**Result** (Skate 1's park, spawn 500,-27,200, the user's settings, the map's own variant set):

| view | before (pre-pass without the leaves) | after | no cut-outs at all (`SKATE3_HIDE=alpha1`) |
|---|---|---|---|
| game camera at the spawn: world pass | 2.24 / 2.28 ms | 1.55 / 1.57 ms | |
| under the trees (`--fixed-camera 500,-24.8,200 470,-18,172`): world pass | 3.50 / 3.18 ms | 2.02 / 2.27 ms | 1.13 / 1.11 ms |
| the same view: fragment shader runs per pixel, all opaque draws | 9.43 | 5.31 (pre-pass 4.01 + world 1.30) | 2.29 (1.21 + 1.08) |

Picture: tick-paced stills of the tree view, on against on 0 px, on against `SKATE3_ALPHA_PREPASS=0` 1 px of 3.7 M (6 levels:
section 17's depth tie).

**Where the rest goes.** The leaves still cost about as much again as everything else in that view (2.1 against 1.1 ms). The
world pass shades each pixel 1.3 times, so it is the pre-pass: 2.8 alpha-tested fragments per screen pixel, each an 8x
anisotropic fetch of the leaf picture (Skate 2's tree effects ask for MAXANISOTROPY 4). Skate 2's densest foliage cell
(925,-925): 3.44 runs a pixel, 1.33 of them the cut-outs' pre-pass. Ideas, not built: a finer front-to-back order of the
cut-out clusters (the depth test drops what is behind a leaf already written), the game's own anisotropy for the alpha fetch,
the blended fences of Skate 2 (568 k triangles, sorted and shaded layer by layer) through the same pre-pass.

Diagnostic added: `SKATE3_HIDE=alpha1` / `alpha2` collapses every alpha-tested / blended world material (what do they cost).

**The pre-pass reads the bank from its buffer** (map_depth.frag). It still took the diffuse picture's id from the bank TEXTURE
(a texelFetch a cut-out fragment, with a dependent fetch after it); map.frag has read the storage buffer since SHADER_LEAN.md 6.
Same value: the tree view's tick-paced still against the exe before, 0 px. Not timed (the user's game on the GPU moved the
same view between 2.2 and 6.2 ms that hour); strictly less work a fragment.

**Tried and dropped: an early drop of Skate 2's fence holes.** The blended, alpha-tested effects (transparentenvironment:
oC0.w = its i_diffuse texel's alpha squared; decalzbias: the alpha) run their whole program before the alpha test, layer by
layer; the early alpha test with their formulas was exact (Pinky's fence, on against off: 0 px) and saved nothing: paired
in-process windows (`SKATE3_EARLY_ALPHA=ab`, scratch tree\ab.ps1) gave the blend pass x1.01 at Pinky's fence (0.74 ms of a
2.25 ms frame) and x0.90 at Slappy's (0.04 ms of 6.7). A chain-link fence a few metres away is minified into a sheet of
alpha ~0.3: nothing is under the cutoff, and the quad rule keeps the rest. So the blended fences' cost is their shading
itself (a third of the GPU frame at Pinky's), not their holes. Drawing them front to back would let the depth test drop the
layers behind, but then what is behind a fence's half-clear pixels disappears: not done.

**Tried and dropped: a finer front-to-back order of the cut-outs** (user: "Leaf pre-pass order"). `sort_world_nearest_first`
orders the visible ranges by model (a HOST map: a material run), nearest box first; inside one run the clusters keep their
stored order. Two variants, counted with `SKATE3_MAP_FRAGMENTS=1` (fragment shader runs a screen pixel, all opaque map draws):

| view | model order (kept) | a piece a cut-out cluster, by its centre | the same, cut-outs after all solid ranges |
|---|---|---|---|
| Skate 1 park under the trees | 5.31 | 5.11 (draw calls 665 -> 1,665) | 5.40 (720 -> 469) |
| Skate 1 park, game camera | 3.41 | | 3.52 |
| Skate 2 foliage cell (925,-925) | 3.44 | | 4.04 |
| Skate 2 spawn | 2.31 | | 2.34 |

Why it does not pay: the order is already tree by tree (Skate 1's world is 252,144 clusters in 33,154 runs, ~20 triangles a
cluster, a run about one tree's leaves), and smaller blocks change nothing for the same reason (`256 triangles / 32 m` is
never reached). Interleaved, the 4 % is solid fragments hidden behind leaves drawn earlier, paid for with 1,000 more draw
calls; with the cut-outs last every solid fragment behind a leaf runs again. So the pre-pass's 2.8 leaf fragments a pixel
are the cards' own layers in front of the first solid texel, not an ordering loss. What could still cut them is not exact:
a lighter alpha fetch (implicit gradients: section 17's "102 px"), fewer cards at a distance, or a foliage quality setting.

## 19. The frame's cull on the CPU: the order's cluster walk, the blended triangles' sort (2026-12-16, branch `shader-rewrite`)

User (through the CE main session): "performance to keep going". RENDER_STATS had shown cull_ms 1.0-1.3 of a cpu_record_ms of
1.5-1.9 in the Skate 1 / Skate 2 worlds. `SKATE3_CULL_PROFILE=1` (new: a `CULL_PROFILE` line every 120 frames) splits that
time by stage. Measured with nothing else running, the user's settings, 2560x1440 hidden, uncapped (scratch tree\perf.ps1):

| view | stage | before | after |
|---|---|---|---|
| Skate 1 park (252,144 clusters in 32,771 groups) | world cull | 0.180 | 0.153 |
| | order + draw commands | **0.589** | 0.151 |
| | blended cull + sort (360 triangles) | 0.028 | 0.010 |
| | all stages | 0.84 | 0.35 |
| San Vanelona spawn (71,628 clusters) | order + draw commands | 0.069 | 0.030 |
| | blended cull + sort (10,642 triangles) | **0.890** | 0.202 |
| | all stages | 1.12 | 0.37 |
| San Vanelona, Pinky's fence | blended cull + sort (7,400 triangles) | **0.593** | 0.146 |
| | all stages | 0.97 | 0.42 |
| University (16,677 clusters) | all stages | 0.21 | 0.16 |

Two causes, both fixed with the same output:

1. **The nearest-first order walked every cluster.** `sort_world_nearest_first` found each visible range's first cluster by
   stepping from the last range's end, so it read every cluster between two visible ranges: the whole list a frame, 252,144
   in Skate 1's world. A binary search from the same place (the clusters are in index order) finds the same cluster.
2. **The blended triangles' sort.** `sort_blend_triangles` ran a comparison sort of the visible blended triangles every
   frame and worked the clip-space w out twice a comparison. Now one key a triangle (its class, then w as a sortable
   integer) and a stable radix sort (11 + 11 + 10 bits, then the four classes): the same list, since equal depths keep the
   list's order in both. tests/rendering `test_blend_sort_matches_comparison` holds the two against each other on 4,000
   triangles with equal depths, both signs and exact zeros.

Picture: tick-paced stills against the exe before, Skate 1's park under the trees 0 px, Pinky's fence (the blended view)
0 px; `SKATE3_VERIFY_CULL=1` reports no mismatch. Full build, ctest 258 / 258.

The whole of the frame's CPU work up to the submit (RENDER_STATS cpu_record_ms, the same runs): Skate 1 park 1.45 -> 0.77 ms,
San Vanelona spawn 1.65 -> 0.77, Pinky's fence 1.49 -> 0.89, University 0.68 -> 0.56.

Left in the cull: the world cull itself (0.09-0.18 ms: 8 parallel chunks over the groups), the blended list's copy and
upload (0.15-0.2 ms in San Vanelona), and whatever cpu_record_ms holds outside the cull (not split yet).

## 20. A foliage quality option: two ways tried, neither worth its picture change (2026-12-16, branch `shader-rewrite`)

The user allowed an option that changes the leaves' edges ("Yes, try it"). Measured with nothing else running (the user's
settings, 2560x1440 hidden, uncapped); both experiments are out of the code again.

**A lighter alpha fetch in the cut-outs' pre-pass** (map_depth.frag: a plain trilinear fetch without anisotropy, and that one
mip coarser), by turns a RENDER_STATS window against the exact fetch (scratch tree\ab.ps1), Skate 1's park under the trees:
world pass x0.988 without anisotropy, x0.968 one mip coarser as well. The filter is not what a leaf fragment costs.

**Fewer leaves far away.** As an upper bound, every cut-out cluster past a distance left out altogether (bare trees):

| view | all leaves | within 200 m | within 100 m | within 50 m |
|---|---|---|---|---|
| Skate 1 park under the trees: world pass ms (runs a pixel) | 1.605 (5.31) | 1.600 (5.28) | 1.587 (5.25) | 1.561 (5.06) |
| Skate 1 park, game camera | 1.183 (3.40) | 1.158 | 1.156 | 1.138 (3.26) |
| San Vanelona, over the forest (eye 1000,230,-700 -> 1000,150,-1300) | 1.480 (5.02) | 1.349 (3.87) | 1.245 (2.60) | 1.166 (2.54) |
| San Vanelona spawn | 1.209 (2.31) | 1.163 | 1.094 (2.27) | 1.088 (2.21) |
| University under the trees | 0.818 (4.36) | 0.832 | 0.820 | 0.813 (4.27) |

Half the forest view's fragment shader runs are leaves past 100 m, and they are 16 % of its world pass; near a tree the far
leaves are 1-3 %. A setting that thinned the far trees instead of removing them would give a fraction of that. Not built.

Where that leaves the trees: with section 17's pre-pass, section 18's fix and section 19's cull, these views take 1.0-1.75 ms
of GPU passes and 0.6-0.9 ms of CPU record a frame here. What a leaf still costs is its own card layers in front of the
first solid texel at full resolution; the remaining knob that scales it is the game's Resolution Scale (section 14).

## 21. Skate 1's Mega Park: looking forward against looking at the ground (2026-12-16, branch `shader-rewrite`)

The user's test ("megapark skate 1 look forward then look at the ground compare the difference"), run for them on a quiet PC:
the dev exe at 450cd164's renderer, their settings, 2560x1440 hidden, uncapped, 2,400 frames a view, the median of the last
1,500 frame times (`SKATE3_FRAME_TIMES`) and of the GPU pass times. The Mega Park's place (`fe:skate1_z_megapark`) is
-139.546,142.667,-972.481, the top of the ramp; the eye stands 3 m ahead of the skater (-136.5,144.3,-972.481) so he is
behind the camera in every view (an eye in his head fills the screen with him and adds 0.3-0.9 ms of character pass).

| view | draw calls | opaque triangles | pre-pass + world ms | all GPU passes ms | frame ms (fps) | the same with the pre-pass off |
|---|---|---|---|---|---|---|
| forward, level (+x: palms, trees, the forest) | 861 | 170,724 | 1.333 | 1.499 | 1.435 (697) | 1.857 (539) |
| 45 degrees down | 444 | 61,083 | 1.249 | 1.427 | 1.387 (721) | |
| straight down at the ramp | 46 | 4,817 | 1.064 | 1.344 | 1.288 (776) | 1.326 (754) |
| the other seven level directions (45 degree steps) | 290-601 | | 1.09-1.37 | 1.43-1.58 | 1.38-1.51 (661-726) | 135 degrees: 1.920 (521) |

Forward costs 0.15 ms a frame more than the ground (0.22 ms in the worst direction): 10-15 % at these rates. With
`SKATE3_ALPHA_PREPASS=0`, which is how the first test build (951008) drew Skate 1's leaves, the same pair is 539 against
754 fps (0.53 ms, 29 %): section 18's fix took away about three quarters of what the trees cost here.

What is left is not the trees: a screen of bare ramp with 46 draw calls still takes 1.06 ms of the world pass, so some four
fifths of the forward view's world pass is the world shader's cost a pixel at this resolution.

**The ramp's millisecond** (user: "wtf it shouldnt Ben doing that", to a wrong reading of mine: `SKATE3_MAP_FRAGMENTS=1` gave
2.23 fragment shader runs a pixel straight down and I took them all for the world shader). They are not:

- `SKATE3_MAP_FRAGMENTS=2`, the world pass alone: **1.02** runs a pixel straight down, 1.18 forward. The other 1.2 (2.3
  forward) are the depth pre-pass's (map_depth.frag: a buffer read, no colour). Nothing is shaded twice.
- The pre-pass earns its place: `SKATE3_DEPTH_PREPASS=0` makes the pass 1.26 ms straight down (1.20 with it, the same batch)
  and 1.79 ms forward (1.36 with it).
- The ramp's material (`megapark_wood_ramp_01`) runs Skate 1's `environmentmap` (program 1917687072): diffuse, normal,
  specular, four lightmap taps, the ramp, the port's cascade, a cube; 2,466 translated lines. The set compiled with that
  program alone (`SKATE3_ONLY_PROGRAM=1917687072`): 1.21 ms, the same. So it is the program's own work, not the size of the
  every-program shader.
- CE main's exe (ec4a3870: Skate 1's world on the stand-in shading) from the same eye:

| | world pass down / forward | all GPU passes | CPU record | frame ms |
|---|---|---|---|---|
| CE main | 0.275 / 0.499 | 0.459 / 0.637 | 0.88 | 1.618 / 1.724 |
| this branch | 1.017 / 1.299 | 1.334 / 1.460 | 0.41 | 1.280 / 1.446 |

  The game's own program costs a Skate 1 screen 3.7 times the stand-in, about what Skate 3's maps have always paid for
  theirs (DownTown's world pass 1.1-1.25 ms, SHADER_LEAN.md 3 and 5). On this PC the branch's frame is still the shorter one
  (section 19's cull: main's frame waits on the CPU); a GPU several times slower pays the difference in full, and has
  Performance Mode (the stand-in shading) for it. SHADER_LEAN.md 3 already costed what freer arithmetic and sampling could
  give the programs (2.3 % and 3.5 %, 102 px changed): no exact saving found here either.
- Not a measurement: `--window-size 1280,720` did not change the hidden run's 2560x1440 (the still's size), so the
  per-pixel scaling was not shown directly.

## 22. A Skater XL map on this branch against CE main (2026-12-16, branch `shader-rewrite`)

User: "you need to check a skater XL map too if your code has touched those shaders". It has: a Skater XL map draws with
map.frag / map.vert / map_depth.frag and the frame's variant like every map (794 materials of Applewood Park run Skate 3's
programs); the loader itself (assets/src/skaterxl_map.cpp, custom_map.cpp, unity_bundle.cpp) is unchanged on the branch.

Applewood Park by Roartex (M:\games\SkaterXL\Maps, 1.8 M triangles), reached as the Challenge Map does
(`SKATE3_TEST_TELEPORT=300:fe:cm_applewood_park_by_roartex_` from University.skate), fixed eye -59.49,19.0,34.06, tick-paced
(`--script-input still2400.txt --script-live --frames 2000`), 2560x1440 hidden uncapped, each exe twice, both pipeline
caches warmed first (the map's variant is a new mask, 0x63806fd here / 0x3806fd on main: OFF_DYNAMIC clear; its cold compile
outlasts a 40 s run, so a first run measures the base set: 4.3 ms of world pass).

| view | exe | world pass ms | all GPU passes ms | frame ms (fps) | still |
|---|---|---|---|---|---|
| forward (trees, buildings; 822,408 triangles in 32 draw calls) | this branch | 2.056, 2.077 | 2.259, 2.266 | 2.426, 2.439 (412, 410) | 0 px between its two runs |
| | CE main | 2.135, 2.100 | 2.343, 2.284 | 2.397, 2.455 (417, 407) | 0 px between its two runs; **0 px against the branch** |
| down at the paving (9,156 triangles) | this branch | 0.590, 0.591 | 0.839, 0.839 | 1.969, 1.979 | 0 px |
| | CE main | 0.601, 0.606 | 0.853, 0.857 | 1.969, 1.980 | 0 px; **0 px against the branch** |

Same picture to the pixel (3,686,400 px), same cost. One map, two views; scratch `tree\xl.ps1` / `xl_all.ps1` (perf.ps1
`-Main` runs CE main's dev exe from its own scratch working folder). Seen in passing, the same on both: a Skater XL map
draws whole meshes (822 k triangles in that view, 2.06 ms of world pass): its cull is the Skater XL work's, not this branch's.

## 23. The street lamps: what they cost, and their light on the world from a volume (2026-12-21, branch `lights-perf`)

User: "the lights driiftys added drop your fps by near 100-200fps depending on the area theres gotta be a better way". The lights
are the Glow Painter's painted lamps (render::GlowPaintPicker::painted_lamps; on the shipped paint University has 491, DownTown
2053, Skate 2's San Vanelona 3082) and the lamp lists: the 64 nearest the camera light the frame (map.frag's OFF_LAMPS block).
RTX 4070 Ti SUPER, 2560x1440 hidden, uncapped, the user's Graphics Overhaul and Weather settings with Street Lamps On, each map's
spawn and game camera, the GPU otherwise idle (the runs made while the user played are left out but for the painted glow's).

### Method: both modes inside one run

- `SKATE3_FORCE_OFF_AB=<hex>`: SKATE3_FORCE_OFF's blocks out every other RENDER_STATS window (120 frames). It alternates only once
  each mask's own shader set draws: a mask that changed every window never settled, its set never compiled, and the two modes drew
  with different sets (the first attempt's "+329 us" was the base set against a lean one).
- `SKATE3_LAMP_VOLUME=ab` (the volume against the loop) and `SKATE3_LAMP_PARTS_AB=<bits>` (1 the lamps' lights weigh nothing, 2
  their heads, 4 / 8 / 40 the skater's lamps the old way: below; + 100 holds it in every window, for a still): data only, the
  same pipelines.
- With `SKATE3_GPU_TIMING=1`: each window against the mean of its two neighbours of the other mode, the median of those (40
  windows a mode; scratch ab.py). The same mode moves by ~0.1 ms from run to run; inside a run the quartiles sit ~50 us apart.

### What the lamps cost (University spawn: 64 lamps of 30 m, 8.7 m grid cells, 11.4 lamps a lit cell, at most 39)

| | GPU ms a frame |
|---|---|
| lamps compiled out (OFF_LAMPS) | 2.28 |
| lamps, every pixel's loop (before) | 3.10 .. 3.19 (438 -> 314 .. 323 fps) |
| lamps, the volume | 2.80 .. 2.86 (350 .. 358 fps) |

The painted glow (OFF_PAINT_GLOW) is another ~0.27 ms there (measured with the user's game on the GPU).

What is left with the volume, 0.56 ms, by part (an experiment build with the shader salt's bits as compile-time switches, each
compiled out by turns; not kept):

- the lamps on dynamic receivers (host_lamp_dynamic and the inputs gathered for it: the skater, the board): 0.23 ms, for a few
  per cent of the screen (no depth pre-pass, a highlight per lamp, 9 shadow taps x 3 lamps);
- the world's lamp light (the volume's three lookups, the skater's shadow in it): 0.19 ms;
- the heads' halo ~0.06 ms, their glow 0.05 .. 0.08 ms; Neon Indicators' light and Subsurface Skin's lamps: nothing measurable;
- with every lamp's weight 0 (nothing lit, the block compiled in) the block still costs ~0.37 ms.

### The volume (map.frag host_lamp_volume, lamp_volume.vert / .frag, vk_renderer.cpp fit_lamp_volume / record_lamp_volume)

The lamps' light on a world pixel has no shadow but the skater's, so it depends on the place and the normal alone. Once a frame
lamp_volume.frag sums it into two boxes of 64 x 16 x 64 cells round the camera (1 m cells, and 4 m cells; a box's corner is a
whole number of its cells, so its cells stand still in the world), one 3D image 128 x 64 x 48 (RGBA16F). Per cell, for the lamps
the volume holds: A = sum colour x reach x 0.4 / 1.4, D = sum luminance x reach x l / 1.4, and per axis and sign K = sum luminance
x reach x max(-(0.4 +- l.axis) / 1.4, 0). The loop's light at normal n is sum colour x reach x max((0.4 + n.l) / 1.4, 0): its
luminance is |A| + n.D wherever every lamp is in front of the surface (n.l > -0.4), and the K terms put back what the lamps
behind would take off, exactly along the six axes and blended by n^2 between them; the colour is A's (one colour for a cell's
lamps). A world pixel reads three texels in place of its loop. It holds the all-round street lamps (not a spotlight, a tube, a
softbox, a custom map's Blender light, nor a lamp smaller than half size: those stay in the loop). The skater's shadow in the
lamps' light is kept: the up to three lamps with a shadow tile are still worked out where the shadow falls. Outside the boxes
(128 m to each side, 32 m up and down) the loop runs as before, with a blend over the wide box's last cells. Dynamic receivers
(the skater, props) keep their own loop: their light has a highlight and their own facing.

- **Where it is read: per cell of the lamp grid, not per frame.** Three lookups cost a pixel about what five lamps cost its loop.
  A cell with 6 or more of the volume's lamps, in the camera's view, is `dense`: a pixel there reads the volume, eased over one
  cell toward the cells that keep the loop (host_lamp_pays; in between both run, each for its share). The fill works out only
  those cells and two rings round them (`filled`), and a pixel with no dense cell near leaves after one bit test.
- **When a frame takes it at all**: when the saving outweighs the fill. `saved` = sum over the dense cells of (lamps - 5) x the
  cell's share of the picture (min(1, 100 / distance^2)); taken above 5, dropped under 3. A frame-wide density could not tell the
  places apart: the mean over the lit cells said 3.0 at a place the volume won 0.23 ms and 11.4 at another it won; the 5 x 5
  cells round the camera said 12 at a place it lost and 2.4 at the place it won most.
- **The fill is one pass**: a triangle an instance over each of the 16 layers (gl_Layer, shaderOutputLayer), its three parts as
  three colour targets (three ranges of the image's layers), so a fragment works a cell's lamps out once. Sixteen passes with one
  part a fragment cost 0.05 .. 0.07 ms where many cells were filled; now 0.02 .. 0.04 ms.
- A device without shaderOutputLayer, or that does not draw into a 3D image's layers, keeps the loop (LAMP_VOLUME line in the
  log). `SKATE3_LAMP_VOLUME=0`: off; `=ab`: by turns; `=all`: read in every cell.

### The places measured (the build as it is; loop against volume by turns, GPU ms a frame)

`SKATE3_LAMP_STATS=1` lists where a map's lamps stand closest (the lamps with the most others within 15 m): Skate 2's San
Vanelona 21 at (417.8, -40.8, 319.1) and 19 at (236.2, -32.4, 361.1); DownTown 23 at (388.3, 35.1, 206.7); University 15 at
(251.2, 75.1, -458.7). The skater spawned on the ground 4 m from the lamp (`--spawn x,y,z --spawn-ground`).

**Spot A is not a place: read its rows as a test pattern.** There is no ground under the lamps at (418, 319) (the log's `WORLD
arrival grounded at` keeps the y it was given, then `ROUND_RESPAWN ... a long fall's respawn` every 5 s): the skater fell and
respawned in a loop with nothing else in the picture. Seen only when a still was taken there (2026-12-21). Its numbers are
right for what they measure (a skater's pixels in a cell of 26 lamps, of which 0 .. 6 reach him) and wrong as "Skate 2's
densest place". A place counts when the log's grounded y differs from the one asked for and no ROUND_RESPAWN follows.

| place | lamps compiled out | loop (before) | as built | |
|---|---|---|---|---|
| University spawn (11.4 lamps a lit cell) | 2.28 | 3.15 (317 fps) | 2.87 (348 fps) | volume: world pass -0.33, fill +0.04 |
| Skate 2 dense spot B (236, 361) | 1.57 (637 fps) | 2.46 (407 fps) | 2.21 (453 fps) | volume: world pass -0.33, fill +0.03 |
| (spot A (418, 319): the skater falling, see above) | 0.83 | 1.18 | 1.21 | volume taken, nothing to gain: fill +0.02 |
| DownTown spawn | | 2.42 | 2.41 | loop kept (saved 0.25) |
| Skate 2 spawn | | 2.58 | 2.61 | loop kept (no dense cell in view) |

CE main's exe against this branch's in plain runs at spot B: 2.34 .. 2.40 ms against 2.06 .. 2.27 ms.

**Picture** (tick-paced stills, 720p, the shipped Moonlit Night preset without its rays): the volume against the loop differs at
the University spawn by 0.2 .. 0.27 of 255 a channel on average, 2.7 % of the pixels by more than 2, 0.26 % by more than 8, 0.003 %
by more than 32 (the most 77: a few pixels where lamps of two colours meet, and the tree's leaves by 3 .. 6); from 22 m up 0.2 ..
0.34 (a lamp's pool seen through the wide box's 4 m cells is a few levels off); at Skate 2's spot B 0.03 on average, 0.17 % of the
pixels by more than 2 (the most 19).

### What the lamps cost at Skate 2's spot B before the skater's change (lamps against lamps compiled out, by pass)

| | spot B (236, 361) |
|---|---|
| all the lamps | 0.63 .. 0.67 ms |
| the skater's and the board's pass | 0.30 -> 0.56 ms (+0.26) |
| the world's opaque pass | 0.82 -> 1.25 ms (+0.42) |

(Spot A's column, "+0.39 ms, all of it the skater", was the falling skater: taken out.)

### The skater's lamps (2026-12-21; user: "Do the skater with a comparison photo")

A dynamic pixel (the skater, the board, props) walked every lamp of its grid cell in host_lamp_dynamic. What that costs, by
switches since taken out (the falling skater of spot A: 26 lamps in the cell): no walk at all -0.29 ms; the lamps over 6 m
passed over after their reach is worked out -0.02, before it -0.11; no highlight -0.01; no skin lamps 0; no lamp shadow on
dynamic pixels 0 (+-0.02, at spot B too). So the cost is the walk and each lamp's reach, not what is done with a lamp's light.

Three changes, the first two exact:

1. **Only the lamps that can reach the skater** (frame block host_lamp_skater, build_lamp_grid; map.frag host_dynamic_lamps): a
   pixel inside his bounds (+0.5 m for the board) walks the lamps whose range reaches those bounds, in 3D. A grid cell is 3 to
   9 m wide and takes each lamp that reaches any of it at any height.
2. **No lamp in reach: the highlight inputs are left unread** (the native character material's normal map and specular / diffuse
   texel, read again for the lamps' highlight): no lamp, no highlight.
3. **His far lamps from the volume** (lamp_volume.frag parts 4 .. 6, map.frag host_lamp_far, fit_lamp_volume): while 8 or more
   lamps beyond his 4 strongest reach him (until 5 do; eased over 30 frames), dynamic pixels keep per-lamp light for those 4 (by
   fit_lamp_shadows' score, so the three with a shadow tile are among them) and take the rest from three more parts of the
   volume: per cell sum colour x reach, S = sum w l, Q = sum w (1.5 l l' - 0.5 I). Their light at normal n is the first three
   zonal harmonics of the wrapped facing max((n.l + 0.15) / 1.15, 0): 0.2875 + 0.5319 n.l + 0.2596 (1.5 (n.l)^2 - 0.5); the
   ground's bounce from S.y; one highlight from the mean direction S / |S| with |S| of the light. Offline (random lamps and
   normals): 1.4 .. 2.6 % of the brightest side on average, 3.6 .. 7 % at the 95th percentile, 9 .. 16 % at most; the world's
   axis terms at a body's normals 4 .. 6 %, 15 .. 19 %, 30 .. 47 % (they are exact on the ground and the walls). Read wherever the
   volume was worked out (from half a cell inside the filled cells' edge), not only in the world's dense cells.

1440p, lamps on, GPU ms a frame, in one run by turns (`SKATE3_LAMP_PARTS_AB`), the skater on the ground:

| place | lamps reaching him | 1 + 2 (=48) | 3 alone (=4) | all (=4c) | his pass, all |
|---|---|---|---|---|---|
| University's densest lamps (251, -459) | 30 | 3.11 -> 3.15 (nothing) | 3.18 -> 2.93 | 3.20 -> 2.90 (313 -> 344 fps) | 0.87 -> 0.61 |
| DownTown's densest lamps (388, 207) | 42 | 3.37 -> 3.20 | 3.25 -> 2.88 | 3.31 -> 2.91 (302 -> 344 fps) | 0.83 -> 0.43 |
| Skate 2 (298, 897) | 14 | 3.21 -> 3.17 | 3.06 -> 2.99 | 3.11 -> 3.00 (322 -> 334 fps) | 0.55 -> 0.43 |
| Skate 2 spot B (236, 361) | 16 | 2.25 -> 2.18 | 2.17 -> 2.08 | 2.17 -> 2.04 (461 -> 490 fps) | 0.61 -> 0.53 |
| University spawn | 0 | 2.92 -> 2.88 | not on | 2.92 -> 2.81 (343 -> 356 fps) | 0.34 -> 0.28 |
| Skate 2 spawn | | 2.63 -> 2.56 | not on | 2.56 -> 2.52 (391 -> 398 fps) | 0.32 -> 0.31 |
| DownTown spawn | | 2.40 -> 2.43 (nothing) | not on | 2.42 -> 2.42 | 0.43 -> 0.43 |

At spot B change 3 also took 0.07 .. 0.10 ms off the world's pass: the props there are dynamic pixels too.

**Picture.** 1 + 2: tick-paced stills the same file as the build before them at spot B, the University and DownTown spawns by
night and the University by day, and with the old way held on (`=148`) at the University's densest lamps. With 3: the old way
(`=14c`) against as built at the University's densest lamps differs on the skater by 0.25 / 0.11 / 0.38 of 255 (R / G / B) on
average over the frame, 2.8 % of the pixels by more than 2, 0.11 % by more than 8, the most 37 (a slight tint: one colour for
a cell's far lamps); at DownTown's 0.02, 0.04 % by more than 2, the most 18; at spot B at most 2. The world's lookups were
regrouped for it (host_lamp_volume_at): the University spawn's night still against the build before differs by at most 2 of
255 in a few pixels; DownTown's spawn by night, the University by day and Skate 2 with the mods off are the same file.

Not checked: in motion (the 30 frame ease, and the four lamps changing as he moves); other skaters and props away from the
player (they take the volume's far lamps when the player's share is on, and are flatter for it); AMD / Intel.

### Tried and dropped

- Passing over the lamps further than 16 m inside the loop: -0.33 ms; every lamp's range 16 m (so the cell lists are short):
  -0.47 ms. The loop's length is the cost, which the volume removes for the world.
- The Blender lights' branch of host_lamp_reach behind a mask bit: the lean world shader went from 168 to 150 registers
  (SKATE3_SHADER_STATS), the frame +26 us (quartiles -64 / +70): nothing. Register counts moved by +-9 between builds that only
  took code out (150 / 152 / 159 / 161 for one shader): no guide to the time by themselves.
- The dynamic receivers' code out of the lean world pipeline (their clusters to the whole one): the same frame time. Their cost is
  the skater's own pixels, not the world shader carrying the code.
- The volume for a whole frame by a density (the lit cells' mean, then the cells round the camera): lost 0.04 .. 0.09 ms where
  few lamps reach a pixel, or missed the place it won 0.23 ms.
- A range test at the top of host_lamp_reach (one more array, the lamp's reach squared): 0 .. -0.04 ms at five places: nothing.
- The skater's far lamps from the volume in the world's dense cells, whatever their number: his pass 0.025 ms slower at spot B
  and the University spawn (a pixel between a dense cell and a plain one did both). Hence the count of lamps reaching him.
- A lighter lamp shadow on him: its nine taps for three lamps cost nothing to measure.

### Left

- The skater's pass at dense lamps is still 0.43 .. 0.61 ms against 0.3 without lamps: his four per-lamp lamps, the lookups, and
  what a lit lamp list costs his shader at all (0.12 ms at the falling skater's spot with no walk).
- Other skaters and props: no list of the lamps that reach each of them (only the player has one).
- The world's lamp block where the volume is read: 0.42 ms at spot B (the lookups, the lamps outside the dense cells, the block's
  standing cost).
- The painted glow (0.27 ms at the University spawn: nine filtered taps of 4 texels each on a painted texture's pixels), the
  halo and the head glow (~0.1 ms).
