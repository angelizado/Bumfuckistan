# Skate It's maps in Skate 3 Community Edition (branch `skate-it-maps`, from CE main c59f59e4)

User (2026-12-19): "were gonna add skate it support i manged to get a copy off my Wii so we can add the maps", then "add just the maps
from the game", then "ok decrypt the iso and make a skate_it_decrpyted.iso there please". Scope: the worlds only (geometry, collision,
rails, textures / materials, a spawn, skating them). No challenges, characters, music, menus or career from Skate It.

Labels: RECOVERED = read in the disc / code; INFERRED; PROVISIONAL = a stand-in to replace; HOST = this port's own choice.
Research scripts (Python, read only, not part of the build): side-session notes folder `skate-it/`.

## 1. The disc (RECOVERED)

- The user's dump `ISOs\Skate It.iso`: Wii disc RVSP69 (Skate It, PAL, Europe, revision 0), 4,699,979,776 bytes, a standard (encrypted)
  image as Dolphin writes it from an .rvz. Two partitions: update (type 1) at 0x50000, game (type 0) at 0xF800000; the game partition's
  data starts at +0x20000 and is AES-128-CBC encrypted per 0x8000 cluster (0x400 of hashes + 0x7C00 of data) with the title key, which
  the ticket holds encrypted with the Wii common key. CE never decrypts: the key is not in the repo or the exe (section 2).
- `ISOs\skate_it_decrypted.iso`, renamed `ISOs\skate_it.iso` by the user later that day (the encrypted dump is no longer in ISOs; made
  2026-12-19 on the user's word): the same disc with the game partition decrypted, 4,546,494,414
  bytes. Made without any key by this session: the user's own Dolphin (DolphinTool 2609b `extract -g`) decrypted the files, and a script
  put each one back at its FST offset (<< 2) after the original disc header, partition table (the game partition only) and the game
  partition's own header (ticket, TMD, certs, H3: plain on the disc), with header bytes 0x60 / 0x61 = 1 (no hash checks, no
  encryption) and the partition data WITHOUT hash blocks. Dolphin reads it as an unencrypted Wii disc: `DolphinTool header` gives
  RVSP69 and a full re-extract gave all 4,029 files and the sys files byte-identical to the first extract. It does not boot as a
  retail disc image would on hardware; the original stays the 1:1 dump.
- Game partition: 4,029 files, `data/` like Skate 1's, plus Wii pieces. What the maps need:
  - `data/level/DIST_Sk8it_<World>/`: per world one world stream split like Skate 2's: `DIST_Sk8it_<World>_{Pres,Sim}.{wst,wsm,wss,wmm}`
    (ATOC, CMAP, CSPA, MMAP tables), loose cell files `cPres_<x>_<z>_high.wsf` / `cPres_Global.wsf` / `cSim_*.wsf` (SFIL), and
    `DIST_Sk8it_<World>_Sim.loc` (the `<LocationTable>` XML of Skate 1 / 2). Skate 1 / 2 / 3 use `.x??` names (Xbox), here `.w??`.
  - `data/content/textures/DIST_Sk8it_<World>.rg2` (+ an `RwRf3` XML `.map` naming its objects): the world's environment cube
    (`env_cube_{back,bottom,front,left,right,top,mask}`) and four `dmoshadow` placeholders; `_def.rg2` a small table.
  - `data/db/skater.vlt` + `skater.bin`: the attribute database (hashes only: no material-class names in it).
  - `sys/main.dol`: the executable; it names the world material classes (table at file offset 0x5CF710, section 5).
- 14 worlds (folder, Skate It's own name in its English language tables `fe/languages/english/LANGUAGE_English_{Global,InGame}.BIN`):
  Barcelona (BARCELONA), Commcenter (COMMUNITY CENTER), DIY (DIY PARK), Library (LIBRARY), London (`DIST_sk8it_London`, LONDON), Matrix
  (MATRIX PLAZA), Megapark (DANNY WAY'S MEGA PARK), Paris (PARIS), PlanB (PLAN B WAREHOUSE), Rio (RIO), Schoolyard (ELEMENTARY SCHOOL),
  Shanghai (SHANGHAI), Spillway (SPILLWAY), Xgames (X GAMES). Also on the disc and NOT a world here: `DIST_Sk8it_Rio.old` (an older
  Rio left in the build) and PlayGround (textures / sprites / audio only, no `level/` folder).
- Spawn: every world's `_Sim.loc` has `freeskate_spawn_locator` (Skate It's own free-skate start); 6 to 351 locators per world.

## 2. Reading it in CE without the key (DECIDED by the user 2026-12-19: "Decrypted ISO or folder")

CE reads every game's files at run time from the player's own copy and never ships converted data (AGENTS.md). A Wii disc needs the
common key to decrypt; that key must never be in the repo or the exe. Done: a config key `skate_it_data` (as `skate1_data` /
`skate2_data`; [maps] section; env SKATE_IT_DATA) that takes either
- a decrypted Wii image (header 0x61 = 1, the layout above, or any image Dolphin reads as unencrypted), mounted in place by
  `game_volume` (a Wii reader beside XDVDFS / STFS: partition table -> game partition -> boot.bin / FST, offsets << 2), or
- the folder Dolphin's "Extract Entire Disc" writes (`DATA/files/data/...`, also `files/data` or `data` directly).
An encrypted image (header 0x61 = 0) or an .rvz gets a clear message: extract it with Dolphin (or make a decrypted copy). CE holds no key
and does no AES.

## 3. World stream format (RECOVERED, all 14 worlds checked)

Same containers as Skate 1 / 2 / 3 (version 3, big-endian), with Wii differences:
- ATOC `.wst`: 24-byte header, then **56-byte** records (Skate 3: 64): u64 asset id, u32 processor, u32 total size, u32 size again,
  u32 alignment (0x20 Pres, 0x10 Sim), then (0, 1) pairs: no GPU section and no asset-type word (the Wii's unified memory). The arena's
  own header word +0x58 is 1 for every asset; the kind comes from the arena's dictionary.
- SFIL `.wsf`: header 0x100 (first slot offset at +16); a slot = u64 asset id, u32 stored size, u32 header size (0x100), u32 stride, then
  ONE RefPack stream at +0x100 (Skate 3: CPU + GPU sections at +208); stored == total means raw.
- Arenas: RW4 "454.000", platform tag `rev` (Skate 3 `xb2`). Their object types are **Skate 1's**: 0x00EB0000 mesh descriptors and
  0x00EB0001 scene nodes (CE's `Rx2Layout::skate1`), 0x00EB0005 material tables, 0x00EB000B references, 0x00EB000A / 0x00080001 /
  0x00080006 collision models, volumes and clustered meshes, 0x00EB0004 tSplineData, 0x00EB000D instances, 0x00EB000F/10/11 world
  painter layers, 0x00EB0008 / 0x00EB0015 tables. Skate It runs on Skate 1's engine; only the GPU-facing objects are Wii formats:
- Vertex declaration (0x000200E9): u8 1, u8 element count, then 10-byte GX elements {u8 attribute (9 POS, 10 NRM, 13..15 TEX0..2), u8
  component count (POS 1 = xyz, NRM 0 = xyz, TEX 1 = st), u8 component type (4 F32, 3 S16), u8 index type (3 = INDEX16), u8 fraction
  bits, u8 stride, u32 offset}. Six declarations in all worlds: POS f32 always; NRM s16 / 14 bits; TEX0 s16 / 9 bits (diffuse); TEX1
  s16 / 14 bits (lightmap); TEX2 s16 / 9 bits (detail / second layer). No vertex colours.
- Vertex buffer (0x000200EA): u32 byte size, u32 1, then the interleaved vertices at +0x20 (inline in the object).
- Index buffer (0x000200EB, word 10 of the mesh): u32 4, u32 16, u32 byte size, u32 vertex count; at +0x20 three bytes (a GX draw
  command slot, zero on disc), then per vertex one big-endian u16 per attribute (all equal: the arrays are interleaved). Checked: from
  +0x23 every index of all 2,933 meshes is below its vertex count. Word 14 of the mesh names a second, small 0x000200EB (not read).
- Mesh (0x00EB0000, Skate 1 layout): bounds, words 8..11 = declaration, buffer set, index buffer, vertex buffer; word 13 = range offset,
  word 15 = range count; a range is **12 bytes** {start, count, GX primitive}: every mesh is one range of 0x90 (GX_DRAW_TRIANGLES).
- Material table (0x00EB0005): Skate 1's 24-byte records but laid out {u32 name offset, u32 type (0xFFFF reference, 0x20000 float), u64
  reference (a float's value in the high word), u32 string offset, u32}. Parameters: Name, AttribulatorMaterialName (the material
  class), diffuse, lightmap, specular, SpecularPower, transparent, detail, envmask, reflection, environment, decal, diffuse2,
  ReceiveShadows. Classes: dif_lm (most), dif_spc_lm, dif_lm_bld, dif_at_lm, dif_env_lm, dif_dtl_spc_lm, dif_spc_lm_bld,
  dif_env_lm_bld, dif, dif_at, dif_bld, skybox, waterfx, waterfx_lm, jumbotron, flash, dmo, dmo_region, invalid.
- Textures (0x000200E8): inline, header {u32 1, u32 format, u16 width, u16 height, u8 mip count, ...}, texels from +0x20 in GX tiled
  layout. Only two formats in all worlds: 0x40E = CMPR (GX 14: S3TC DXT1 blocks in 8 x 8 tiles of 2 x 2 blocks, big-endian colours,
  2-bit indices msb first: a BC1 texture after reordering) and 0x1005 = RGB5A3 (GX 5, 4 x 4 tiles). Referenced by GUID (references of
  type 0xAC462E4A, Skate 1's texture type), names in the material strings. Every world resolves all but 0..2 of its material references
  from its Pres stream + its `.rg2`. Lightmaps ("lightpage_...") are colour CMPR, NOT Skate 1 / 2's four grey channels.
- Collision (0x00080006): the clusters are Skate 3's format byte for byte (unit counts, sizes, vertex compression 1 / 2, triangle units
  0x21 / 0xA1 with 2-byte group and surface ids), only the mesh header differs: 6 packed floats of bounds (no SIMD padding), +0x20
  triangle count (also +0x40 / +0x44), +0x28 KD tree, +0x2C cluster table (object-relative, >= 0x60), +0x30 granularity, +0x34 u16
  flags (0x0010) + group / surface id widths, +0x38 cluster count, +0x48 size. All 1,087 meshes of the 14 worlds walk cleanly. Most of a
  world's collision is in its Pres stream (model collision, e.g. X Games 19,622 of 20,438 triangles); the Sim meshes are small boxes,
  mostly without surface ids (CE's decoder drops surfaceless meshes).
- Rails (0x00EB0004 tSplineData): Skate 3's header and 32-byte rail records; segments are **132 bytes** (Skate 3: 144) whose first 28
  words are Skate 3's (A / B / C / D cubic coefficients, min / max box) and word 30 a flag (0x10 / 0x30). Rails are in both streams.

## 4. How much of CE's Skate 1 / Skate 2 loading applies

- Applies as is: the ATOC / SFIL / CMAP idea and RefPack (`refpack_decompress`), Skate 1's mesh / scene / reference layouts
  (`Rx2Layout::skate1`), the `<LocationTable>` parser (`parse_skate2_location_table`), CE's ClusteredMesh decoder (after a header
  shuffle like `skate1_clustered_mesh`), the rail decoder (with a 132-byte stride), the district assembly (`load_district_impl`: one
  SkateMap with RWCM collision, rails and WMET), the world list / Locations plumbing that Skate 1 / 2 use.
- New for the Wii: the 56-byte ATOC and single-RefPack SFIL slots, loose cell files instead of a `.big`, GX vertex declarations /
  index lists, the Wii material record layout, CMPR / RGB5A3 texture decoding, the collision header, the rail stride, a Wii disc reader
  for decrypted images, and the materials' drawing (section 5).
- Not applicable: Skate 1's BAM.xss detail levels and proxy world (each Skate It world is one small level: 27k..73k drawn triangles),
  Skate 1's colour cubes / lightmap ramp / material_model rules (different database), the translated shader programs (section 5).

## 5. Materials: TEV, not shader programs

The Wii draws with fixed-function TEV stages set up by code per material class; there are no shader programs to translate (Skate 1 / 2
/ 3 worlds are drawn with their own translated programs). The class names are in main.dol (0x5CF710: dif_spc_lm_bld, dif_spc_lm,
dif_lm_bld, dif_dtl_spc_lm, skybox_bld, dif_at_lm, dif_at_spc_lm, dif_env_lm, dif_env_lm_bld, dmo_region, jumbotron, waterfx_lm; and
dif_bld, dif_lm, skybox, dif_at, waterfx, flash at 0x625039), so each class's TEV stages (colour / alpha inputs, scale, bias) are in the
code that uses that table.

Read from main.dol (2026-12-19, IDA Pro 9.5 disassembly + scripts; full notes with addresses and labels: side-session notes
`skate-it/tev.md`): `0x8056AF70` maps each class name to a FourCC (dif_lm = 'dilm' ...), each class has its own draw function and ring
buffer (flush `0x80280390`), and 25 recorded GX programs (`0x80277DFC`..`0x8027817C`) hold the TEV / texgen setups. RECOVERED:
- dif, jumbotron: RGB = diffuse, A = diffuse alpha, no lighting (NumChans 0), SetCullMode(1). skybox: the same TEV, cull none, Z test
  without Z writes. dif_bld / skybox_bld / dmo_region: + BlendMode(SRC_ALPHA, INV_SRC_ALPHA), Z without writes, cull none. dif_at: +
  AlphaCompare(GEQUAL 100), cull none.
- dif_lm: RGB = clamp(LUT(lightmap) x diffuse x 2), A = diffuse alpha, SetCullMode(1): the lightmap (map1, TEX1) is an INDIRECT texture
  whose value looks up GX map7 (indirect matrix s = 0.5 x one channel, scale exponent 2), a global texture set each frame from the frame's
  argument block. A shadow variant (a per-object flag) blends the lookup with a runtime shadow tint by two projected shadow textures.
  dif_lm_bld / dif_at_lm: the same TEV with the blend / alpha-test state above.
- dif_spc_lm (+ _bld, dif_at_spc_lm): LUT x diffuse x 2 + (a normal-perturbed map2 alpha) x the specular texture; dif_env_lm (+ _bld):
  + an environment lookup from a normal-derived coordinate weighted by a mask; dif_dtl_spc_lm: + a detail overlay (map4, own tiling).
  Structure RECOVERED, texture roles INFERRED. waterfx(_lm): projective / animated water with runtime colours (UNKNOWN values).
- The lightmaps on the disc are grey (97..100 % of texels grey in the pages measured): a light level that indexes the LUT, as Skate 1's
  lightmap indexes its colour ramp (SKATE1_WORLD.md 4).
- map7, the lightmap colour table (RECOVERED, the same notes): a 512 x 4 texture (format code 0x2006, RGBA8 INFERRED from the packing)
  the game builds on the CPU (manager constructor 0x8027FE10; fill 0x802810C4, packing 0x802885D4: four equal rows). Its inputs are read
  from an attribute collection (0x80371F24..0x80372010): colours B (field 0xAA30C7408E799B70), C (0x95AA1EA3A65CF682), D
  (0x88FC5B53ACF237F7) and a level x (0xDBC377BE5D1B05DA); A is black unless a flag byte is set (then another collection's colour with a
  pulse; INFERRED not set in free skate). The fill: b1 = 255 - 255 x / 2, b2 = 255 + 255 x / 2 as floats; texels 0..b1 A -> B, (int)b1..b2
  B -> C, (int)b2..511 C -> D (each loop inclusive, a later one overwriting its first texel; t = (i - start) / (end - start)), a channel
  byte (int)(255 c) & 0xFF (truncated, wrapping), alpha 255. The indirect stage (0x80283A08, matrix 0x802839C8 / data 0x80568BD4): 8-bit
  format, no bias, matrix 1 with s = [0, 0.5, 0] at scale 2^2, t = 0: s = 2 v texels for the lightmap's byte v in GX's indirect component
  T (the texel's blue: GX takes S, T, U from A, B, G; INFERRED from GX's documented order), u = v / 256.
- The fields are in Skate It's own db/skater.vlt (found by their keys, the same attrib_hash64 as Skate 3's: `default` is 282 collection
  keys there): 15 collections hold them, one a level named after its stream in lower case (dist_sk8it_paris ...) plus `default`. Every
  level has its own: e.g. Paris B (0.260, 0.205, 0.235) C (0.588, 0.474, 0.369) D (0.600, 0.566, 0.444) level 0.3, X Games level 0.9,
  Library 0.2. (Skate 1's `rendering` class and its lightmaplut fields are not in this database.)

CE draws them (2026-12-19) with the RECOVERED states: alpha test 100 / 255, blend for *_bld, cull for the opaque classes (dif / dif_lm
RECOVERED, the specular / environment / detail classes INFERRED to match dif_lm; GX's cull 1 removes the same screen-space clockwise
triangles as Skate 1's culls_back: a cull on / off pair at the X Games spawn differs in 0.2 % of pixels, nothing visible lost) and, for
every material with a lightmap, the TEV colour: `read_skate_it_lightmap_lut` reads the level's collection, `SkateItLightmapLut::texels`
runs the game's fill (single precision, fused multiply-adds as fmadds / fnmsubs, fctiwz truncation), the 512 x 1 table is the
material's `host_lightmap_ramp`; visual_map.cpp puts it on map.frag's foreign-lightmap ramp path (Skate 1's), where a 512-wide ramp
reads the lightmap once, takes its blue byte v, map7's texel 2v (INFERRED: the texel itself, map7's sampler filter not read) x 2 (the TEV
stage's scale), / 1.41 (the Skate 3 frame gain, taken back as for Skate 1: display-space output). Before / after at four spawns: the
sunlit ground no longer washes out, each level carries its own tint (CE notes skate-it/shading-before-after.jpg).
PROVISIONAL / not ported: the TEV's clamp happens before CE's tone chain, not exactly as the Wii writes it; the unlit classes (dif,
skybox) go through CE's stand-in (no lightmap) at exposure 1; the specular, environment and detail terms; the shadow variant (program 9:
a projected-shadow factor and the K3 tint, attribute 0x9DB926BAA5699F38); the flag-set A colour. Not drawn: flash (not a class main.dol
knows; the X Games mission arrows, `xgames_missions_V5` with an `arrow` texture: challenge markers).

### Water and video screens (main.dol, CE notes skate-it/tev.md "Water, jumbotron, flash"; RECOVERED unless marked)

- waterfx (Rio's sea; program 23, draw 0x80283C5C) and waterfx_lm (Shanghai, London; program 24, draw 0x802830AC): no vertex colour.
  map0 = `water_light1.Texture`, map1 = `water.Texture`, both in content/textures/common.rg2 (RGBA8, GX format 6: 64 x 64 / 128 x 128),
  looked up by FNV-1a name hashes (0x80372430); waterfx_lm adds map2 = the lightmap and map7 = the level's colour table.
  coord0 = POS x TEXMTX0 (3 x 4, projective): ViewProj x [s, translate 0.5], Q = clip w, so (s, t) = 0.5 + s NDC (screen space).
  coord1 / coord2 = k1 / k2 x (TEX0 + a scroll accumulated once a drawn frame, no dt; 30 or 60 a second not traced, CE takes 30).
  Indirect stage 0 = map1 at coord1, ITF_8, bias -128, matrix 0.04 x 2^1 on stages 0 and 1: 0.08 (component - 128) texels (s = alpha,
  t = blue: GX's component order, INFERRED). Stage 0: P0 = clamp(lerp(C2, C1, map0)), P0a = clamp(T0.a^2 + 1/8); stage 1 (map1 at
  coord2): P1 = clamp(P0 + P0 x T1 - 0.5), P1a = T1.a x P0a; stage 2: clamp(C0 + P1a x P1), alpha C0.a; waterfx_lm: clamp(2 x that x
  map7[lightmap]). Cull none, SRC_ALPHA / INV_SRC_ALPHA (C0.a is 1 in every collection on the disc: opaque).
  Inputs: vec4 / float attributes of the level's collection (dist_sk8it_<world>) of the class 0xE1C7D7C8FE27D9DF (not the colour table's
  class): C0 0xA1ABF632902FCD7D, C1 0x7C0B3FA7A8939690, C2 0x0DE4C1E2CE3BD796 (sent as (int)(255 c)), s 0x96C2D730BC669900, k1
  0xFD55788753FD635A, k2 0x142D3688A1EAA118, scroll1 0xF42A1FC998B152A2, scroll2 0xA2F106797C15CD01. Default: C0 (0.051, 0.263, 0.478),
  C1 (0.686, 0.737, 0.745), C2 (0.282, 0.584, 0.694), s 0.03, k 15 / 10, scrolls (0, 0.0002) / (0.0002, 0); London's own C0 (0.336,
  0.311, 0.286), C1 (0.894, 0.933, 0.658), C2 (0.106, 0.155, 0.170); Paris s 1.
- jumbotron (X Games, Plan B, Rio): drawn as `dif` (out = the texel, cull 1); the dispatcher (0x80280540) fills its diffuse slot with
  the 640 x 480 EFB copy of the main view the frame loop makes after each world flush (0x80369E04): the frame before (INFERRED), the
  screen showing itself. No link to the VP6 movie player was found.

## 6. What CE does (branch skate-it-maps)

- `assets/skate_it_world.{hpp,cpp}`: data lookup (`resolve_skate_it_data`: a decrypted image mounted by game_volume, or the Dolphin
  folder, its files/ or data/ forms), the 14-world HOST table with Skate It's names, the locators and the free-skate start, the stream
  reader (56-byte ATOC, CMAP cell order, single-RefPack SFIL slots), GX meshes (declarations, index lists, normals or face-averaged),
  the materials, CMPR -> BC1 / RGB5A3 -> BGRA8 textures with every mip, the collision header move, the DMO objects.
- `assets/game_volume.cpp`: a decrypted Wii image mounts as a disc image (partition table -> game partition -> FST, files are runs at
  the data start + offset << 2). An encrypted image is refused (`skate_it_data_problem` says to extract it with Dolphin).
- `assets/world_district.cpp` `load_skate_it_district`: the district assembly of Skate 1 / 3 (one SkateMap, RWCM collision, rails,
  WMET) fed from the Skate It streams; collision and rails from both streams (Pres holds most); rails kept once per (spline id, the 30
  words CE keeps a segment): the Pres and Sim copies differ only beyond those words. Every material without a retail block.
- DMO objects (section 3 note in skate_it_world.hpp): player-placed moveable objects stored around the origin; their instances (render
  model with a `dmo` material) are left out with their collision (the volume's mesh, RECOVERED) and their rails (the tSplineData in the
  instance's dictionary run, INFERRED: 107 of 111 hold one there); the Sim copies of those rails (by spline id) too.
- Viewer: `DistrictStream::skate_it` + `find_district_stream` for stems `Sk8it_<World>`; `load_native_district` reads the level and
  its start; fixed exposure 1, no colour grade, no proxy world / texture streaming. World directory rows (stream DIST_Sk8it_<World>,
  Skate It's titles). Deck viewer: config.ini `skate_it_data` -> SKATE_IT_DATA; the Challenge Map's Locations list gets a category
  "Skate It" (MapDistrict::group, as the Skater XL maps) with one entry per level, one row at its freeskate_spawn_locator.
- Launcher: the Skate It row (ISO... / Folder...), Settings > Game pickers, refusal messages for encrypted / other Wii / non-Wii images.
- Water: `load_skate_it_district` adds common.rg2's two textures (`read_skate_it_common_texture`, by the reference table's names) and
  the level's water inputs as the colour table's second row (`SkateItLightmapLut::water_texels`); the materials become HOST family 44
  (renderer visual_map.cpp) and map.frag `skate_it_water` runs the three stages above as the albedo; waterfx_lm's last stage is the
  lightmap path's. Drawn opaque (C0.a = 1). Video screens: the jumbotron's albedo is the map texture "__video_screen" (640 x 480), which
  the renderer refills with the frame before (vk_renderer.cpp record_video_screen, as Skate 2's / 3's screens); HOST family 45 takes the
  frame's post gain back.

### Score attacks as Session Spots (2026-12-19; user: "just do the score attacks do them as session spots")

- `read_skate_it_score_attacks` (assets/skate_it_world): db/skater.vlt `challenges` records `<level>_<kind><NN>` whose parent is
  besttrick_mp_wii (19), line_street_wii (Best Line, 13) or hallofmeat_mp_wii (7); the first ContestRounds record (class
  challenge_contest_round) gives RoundTime (16-bit: 20 s is 0x0014) and StartLocation (a locator of the level's _Sim.loc; Matrix, Rio,
  Spillway and X Games' Hall of Meat share a Best Trick's); the title is the GlobalData record's (challenge_global_data) Title key in
  fe/languages/english (Global, InGame, FrontEnd). None of the 39 has a MapStartLocation or a waiting locator. CE notes
  skate-it/challenges.md has the rest (169 playable).
- tools/deck_viewer/challenge_packs.hpp `skate_it_pack`: a pack "Skate It" made from them in memory each process (nothing written),
  added by `load` after the folders' packs, so Party Play's lists, its games and online read it as any pack: Best Trick and Best Line
  as `session_spot` (type 53 + CumulativeScoring), Hall of Meat as `hall_of_meat` (type 33), "area" anywhere (shortcut: the rounds'
  SpotVolumes are not read), the turn = RoundTime. Select Random's games (Party Play and online) have "Skate It"; the online
  Freeskate tab lists the 14 levels, one free skate each at the level's own start (online_play.hpp skate_it_free_skate). The waiting spot (2026-12-19, user: waiting players stood on the start, "move them
  out the way"): the level's nearest locator ending _mapstartlocation / _location or holding "crowd", 4 m from the start at least
  (3 to 30 m on most; the megaramp decks' at their bottom, up to 143 m). Their runs keep Skate 3's 2 s after the timer (user: "add
  the 2 second thing skate 3 has at the end of challenges"): cut_at_timer is off for "cc_skateit_" ids (party_play_host.hpp,
  online_challenge.hpp). Checked: hidden Party Play (two players, Paris) and online (local server, solo host): "RUN_END ... 122
  ticks in 2.03 s" after the 20 s turn, the waiting skater at paris_prochallenge02_MapStartLocation (21 m off).

## 7. Checks (2026-12-19, build/game Release, the decrypted ISO through `skate_it_data`)

- `skate3_skate_it_world_tests`: 36 checks on synthetic data (CMPR / RGB5A3 / mips, collision header, data lookup, an encrypted image
  refused); with SKATE_IT_DATA set every level is read whole (78 checks): 26,604 (Plan B) .. 72,529 (Community Center) triangles,
  12 .. 172 collision meshes, 0 or 1 unresolved diffuse / lightmap reference, every level's freeskate_spawn_locator found.
- Hidden runs (`skate3_deck_viewer retail Sk8it_<World>.skate --physical-skater --config <scratch: skate_it_data = the ISO> --hidden
  --mute-audio --no-controller --physics-mode easy --profile-dir <scratch>`): every level loads (X Games 29 ms) and the skater stands at
  its spawn on the ground. A 360-tick script (side-session notes skate-it/scripts/ride.txt: 3 pushes, turns, an ollie) with
  `--pos-trace 10`: no wipeout, still riding at the end, 2..23 m moved at about 5 m/s on 13 levels (Spillway 44 m downhill to 14 m/s;
  Library airborne at the last trace); Shanghai's ollie meets the rock ledge 7 m in front of its spawn and bails, its ride without the
  ollie (ride_noollie.txt) is clean. University -> the Paris row (SKATE3_TEST_TELEPORT=60:fe:skateit_sk8it_paris) travels, teleports
  to the locator (MissionHost::teleport_to) and runs 360 frames there.
- The start: Skate It's freeskate_spawn_locator stands 0.4 .. 1.5 m above the ground; with the spawn's own 1 m drop London's and Plan
  B's skaters landed at 7 m/s and ran out. The level's start is put on the ground by TU3's Challenge Map arrival ray (WORLDS.md 2).
- Culling: a cull on / off pair at the X Games spawn differs in 0.2 % of the pixels (mean 0.09): only back faces go.
- Not checked: by hand with a pad; a Locations-list screenshot (the log lists 14 levels in the category); weather / night with
  these levels; a test folder.
- Dynamic Lighting (2026-12-20, branch `lights-perf`): it replaced the lightmap with its grey live light, and a level's colours
  are its colour table's (the albedo maps are near grey): every level drew grey. map.frag now keeps the table's colour at the
  texel and takes the live light's level (the 512-texel ramp case of the live light's stand-in lightmap). Paris spawn: grey
  before, the level's sand and stone again after, as with Dynamic Lighting off.
