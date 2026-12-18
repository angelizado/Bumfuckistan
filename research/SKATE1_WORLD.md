# Skate 1's San Vanelona in Skate 3 Community Edition (branch `skate1`, from main 03ea4d94)

User (2026-11-29): "pull the skate 1 work driftys done, add the setup thing with the skate 1 iso ... skate 1 has no dlc so its just skate 1
iso, add the skate 1 teleports if not there and also do the skate 1 color cube", then "heres the skate 1 iso".

Labels: RECOVERED = read in the disc / code or run; INFERRED; PROVISIONAL = a stand-in to replace; HOST = this port's own.

## 1. Where the world is (RECOVERED from the retail disc, an XDVDFS image at partition 0, 147 files, 5.34 GB, default.xex + data/)

- Drifty's loader (commit 387c4c03, 2026-11-26: `assets/src/skate1_world.cpp`, `world_district.cpp` `load_skate1_district`) read a loose
  data folder of the August 2007 preview (`SKATE1_DATA`). The retail disc has the same files, so the game reads the image in place:
  `data/content/world/stream/BAM.{xst,xsm,xsf,xss,xmm,loc}` (ATOC `.xst` 469,208 bytes, CMAP `.xsm` 17,232, SFIL `.xsf` 2.0 GB,
  locations `BAM.loc` 277,845 = 864 `<Location>`s), `DIST_ProxyHulls.*` (the proxy hulls, not read), `data/content/world/models/`
  `DIST_skybox`, `DIST_ProxyWorld`, `visual_treatments` (.rx2 + _Textures).
- Skate 1 has no DLC and no title update, so setup takes the disc image only: config.ini `skate1_data` (a disc image, or a folder
  holding `content/world/stream/BAM.xst`, its `data/` subfolder too: the preview folder keeps working), the deck viewer sets the
  environment variable `SKATE1_DATA` from it, `assets::resolve_skate1_data` mounts the image (`game_volume.hpp mount_container`, the way
  Skate 2's and Skate 3's discs are) and returns `<iso>/data`. Nothing is extracted or converted.
- The launcher (`launcher/backend/game_files.py`): the Skate 1 row `ISO...` (`pick_skate1`, `skate1_state`): a disc image must hold
  `data/content/world/stream/BAM.xst`, a folder `content/world/stream/BAM.xst` (or under `data/`). A config.ini of an older build has no
  `skate1_data` line: `GameSettings.add_after("skate2_data", ...)` puts it under skate2_data's. Settings > Game also has ISO... / Folder...
  for `skate1_data` (`PATH_PICKERS`).
- The disc's other archives (BIG4 pairs `.bh` + `.big`, `data\...` names, RefPack entries like Skate 2's): `big/miscboot.big` holds the
  9 colour cubes `data\colourcubes\cc_*.rgb` and `data\maps\minimap.rx2`; `big/missions.big` the mission RX2s; `big/english.big` the
  language tables (RefPack, not read here).

## 2. Teleports (RECOVERED places and photos, HOST titles)

- Skate 1 has no `fe_locations` vault (its frontend is RX2 / language BINs), so the places come from `BAM.loc`, the stream's
  `<LocationTable>` (the same XML as Skate 2's `BAM_Sim.loc`; `assets::read_skate1_locations`, `parse_skate2_location_table`):
  - Spots: the 22 `Z_<name>` zone locators (ArtGallery, Cathedral, CityHall, Community, DIYPark, Dyrdek, Joel, Library, Matrix,
    MegaPark, Monument, Parkade, PJMansion, PlanB, Regs, School, SkatePlaza, Slappys, UrbanResTop, Warehouse, XGames, Zen). Skate 1's
    own Free Skate menu names nine of them the same way (its source, sk8/code/be/bestates/main/bestate_freeskateoption.cpp
    `mFreeSkateLocations`: mNameID = the Z_ locator, mHALID = the string id, mFlashImage = the photo);
  - Subway Stations: each station's `*_subway100N_spawn` (9: Financial 2, Old Town 3, Suburbs 3, the Art Gallery's), where the map's
    `*_maploc` draws the icon;
  - Skate Shops: `Financial_skateshop1001_spawn`, `Urban_Res_skateshop1001_spawn`, `old_town_punkshop_spawn`.
  `assets::skate1_teleport_groups` lists them (a place whose locator the stream lacks is dropped).
- The list (user 2026-11-29: "dont worry about having everything in a seperate section ... just do the sublists like skate 3 does"):
  ONE Locations entry "San Van (34)" (user, same day: "it should say san van for skate 1 and skate 2 is gonna say new san van";
  the world's name in the map list is "San Van" too, viewer/examples/world_directory.hpp; the Skate 2 map session names its entry
  "New San Van") whose list has a header row per group (Spots, Subway Stations, Skate Shops), each
  group by title. `missions::MapLocation::section` (HOST, not serialized) carries the group; viewer/examples/mission_host.hpp turns
  sections into header rows (`Item::header`, as the Online map's lists) and sets the entry's count to the places. Ids
  `fe:skate1_<locator>`, world `SanVanelonaSkate1`, as San Vanelona's Skate 2 rows. HOST: the list, section and place titles.
- Photos: a place's details panel shows Skate 1's own picture, read in place from the disc's `data/fe/screens.big` (BIG4,
  2,692 entries): `data\fe\source\images\locations\<photo>.rx2` + `.geo`. The Free Skate table gives nine (Library 34_library,
  Skate Plaza 05_loweroldtown, Matrix Plaza 01_matrixplaza, Parkade 03_parkade, X Games 13_xgames, Community Center
  08_communitycenter, PJ Mansion 11_pjmansion, School 10_elementaryschool, Art Gallery 07_artGallery); Mega Park takes the picture its
  Party Play row uses (14_megacompound, bestate_partyplay.cpp `mp_spotbattle_outskirts_megapark`) and the DIY park the one named
  after it (location_photo_DIY): 11 of 34 places, the others have none. A photo is 384 x 256 cut into two DXT5 pieces
  ("1.Texture" / "2.Texture": 256 x 256 and 128 x 256); the `.geo` (RefPack; "Sk8", shape count +16, shape offsets +20; shape =
  u32, colour, texture number +20, 2 x 2 matrix + translation (vertex -> texel) +24, triangle count +48, corners) says which piece is
  left (it differs: the DIY photo's wide piece is "2"). `assets::decode_skate1_photo` joins them by the shapes;
  `skate1_place_photo` names a place's photo; viewer/examples/pause_menu_host.hpp serves `fe\skate1\<photo>` to the map's photo
  slots (`skate1_map_photo`). `skate3_district_check --skate1-photo <iso> <photo> <out.ppm>` writes one for a look.
- NOT done: Skate 1's own place names (the HAL ids, e.g. ID_LOCATION_MATRIX_PLAZA, are in big/english.big's language tables, not
  read); photos for the other places (the 66 small `locations\sidekick\NN_locationimage_sm` pictures are indexed by an online
  challenge field, `OnlineLocationImageNumber`).

## 3. Colour grade (RECOVERED data and rule, PROVISIONAL blend length)

- Skate 1 grades the picture with nine 32^3 cubes, loaded at start (`PostFX::LoadColourCubes`, `data\colourcubes\<name>`): on the disc
  `big/miscboot.big` holds `data\colourcubes\cc_{danny,financial,oldtown,outskirts,park,planb,suburbs,urbanrez,xgames}.rgb`, 98,304
  bytes each once RefPack-decoded (`BigArchive::read`): the same tiled Xbox 360 volume as Skate 3's cubes, flattened by the same
  `colour_lut_from_tiled_cube` (viewer/src/retail_world.cpp; the renderer's bloom.frag LUT layout).
- Which cube: `PostFX::GetColourCubeIndexFromViewPosition` asks `WorldPainter::LayerMan::GetAttribData(eColorCube, <camera x, z>)`: the region
  the colour-cube layer paints under the CAMERA (not the skater). The layer is in the world stream: every Sim arena has world-painter
  records `0x00EB000F` (u32 quadtree record, u32 key-table record, u32 layer word, u32 0x03E387C2) with `0x00EB0010` quadtrees and
  `0x00EB0011` key tables, the Skate 3 census layers' format (research/LIVING_WORLD.md) with u32 keys. The colour layer's layer word is 19
  (the others: 0..6 census / districts, 13, 15..18 ... ): 344 tiles, 128 m (half size 64), leaves down to 2 m, nodes of 5 x u16 (four children,
  then the key index; children 0xFFFF = a leaf; key 0xFFFF = unpainted), key table `u32 count at +4, u32 entries offset at +12`, each entry
  `(offset, 1)` with the region id (u32) at table + offset. The ids are the nine `WorldPainter::LayerType::ColourCube` statics of the source
  (_nosource/util/utility_lib.cpp `s_cc_<name>_0x000000<id>03e387c0`): 0x87 financial, 0x88 suburbs, 0x89 oldtown, 0x8A park, 0x8B urbanrez,
  0x8C danny, 0x96 xgames, 0x97 planb, 0x99 outskirts. `assets::Skate1ColourLayer` (skate1_world.hpp) reads it and looks it up as
  `DoQuadTreeLookup` does: children tested in the order (-x,-z) (-x,+z) (+x,-z) (+x,+z) (source `quad[]`), lower first on a tie.
- Checked with `skate3_district_check --skate1-grade <iso>`: 344 tiles, 88,681 of 436,325 8-m samples painted (the city's footprint),
  all 18 X Games and all 8 Plan B locators of BAM.loc inside their own cube's region, the other DIST_ categories only loosely (the cube
  regions are not the challenge districts). The child order was tried in all eight axis / polarity variants: the source's order is the
  one whose regions continue across the 128 m tile edges (11,008 of 13,242 samples across z edges, 10,064 of 13,095 across x edges;
  every other order loses one axis or both, 8,000-8,900), and 2,119 region changes between 8 m neighbours against 2,900 for the others.
  `--skate1-grade-map <iso> <out.txt>` writes the layer as a text grid (digit = cube index in kSkate1ColourRegions order, '.' = unpainted).
  INFERRED, not proven: that the nine ids map to the cube NAMES as the source's static data names them (Z_Zen, a Financial plaza, is painted
  0x88 = suburbs; Z_Library, Z_Matrix, Z_Dyrdek 0x8C = danny; Z_Parkade 0x8A = park: the cube regions are the artists' own).
- Blend: a change of the painted region starts a crossfade from the cube on show to the new one, one at a time (`UpdateColourCubeBegin`:
  WAITING -> TOGGLE -> BLENDING; a change during a blend waits). BLEND_INC is not in the source: PROVISIONAL 1 s, mixed on the CPU
  and uploaded with `VulkanRenderer::update_colour_lut_texture` at most 20 times a second (no render-target rebuild). The first frame
  snaps to the camera's region. Skate 3's own per-district cube (`render_locations`) is not used for this world.

## 4. Lighting (PROVISIONAL stand-in, found while checking the grade)

- The first hidden run on the retail disc drew the whole lit world green (also with the grade off): `--map-view albedo` was right,
  `--map-view lightmap` green. Skate 1's materials (`model_*` shaders: 32,054 of 32,710 with a lightmap role; params lightmap, diffuse, detail,
  normal, specular, environment, decal ...) have Skate 2's four-grey-lightmaps channel selector (`__skate2_lightmap_channel`) but no
  chromaticity texture, so map.frag's Skate 3 path used the raw RGB of the lightmap.
- Skate 1's own program (skate 1 codebase\Skate 1 Shaders\Source\xbox2\lightmap.psh, common_lighting.h): `lm_val = dot(four taps of the
  lightmap, monoLightmap_Dot)`, colour = `lightmapLUTTexture(lm_val) * diffuse_scale` (a time-of-day colour ramp, runtime constants
  LM_Lo_Col / LM_Hi_Col), `out = ambient_color + diffuse * palette * lm_col`, then fog / bloom / tone.
- Was (until 2026-12-01): the Skate 2 selected-grey path with a white chroma: display light = selected x 2.12, then Skate 3's postfx gain
  1.41, i.e. about 3 x the albedo in full light. User 2026-12-01 ("the skate 1 map is still kinda rendering wrong ... weird rendering on
  the skate 1 community centre where the nipple is with a bunch of graffiti"): the whole Community Centre plaza was near-white
  (`--map-view albedo` right, `--map-view lightmap` saturated: an open, fully lit plaza).
- Now (RECOVERED): the ramp. RenderMan::CreateLightmapLUTTexture (0x82EE7D90) makes a 32 x 4 A8R8G8B8 texture and
  RenderMan::Update_LightmapLUTTexture (0x82EE7550, Skate 1 source sk8/code/render/renderman.cpp) fills each row from the `rendering`
  attribute collection (skater.vlt; the one of the class's 14 collections that holds them): `lightmap_low_level` 6, `lightmaplut_med_level`
  24, `lightmaplut_colour_base` (0, 0, 0), `_low` (0.165, 0.22, 0.3), `_med` (0.9, 0.875, 0.81), `_top` (1, 0.974, 0.897): texels
  [0, 6) base -> low, [6, 24) low -> med, [24, 32) med -> top (/ 7, so texel 31 = top), each channel x 255 truncated. GetLightMap:
  lm_val = the four +-0.5-texel fetches averaged, `dot(., monoLightmap_Dot)`, lm_col = ramp(lm_val, 0.5) x `diffuse_scale`
  (material_model, 1.7 on nearly every world material; 2.0 on one, 1.0 on one), and the programs light the diffuse in display space,
  `cDiffuse x (lm_col + kd)` (+ ambient_color, 0 on most, + specular), written with no further gain.
  The port: `assets::Skate1LightmapRamp` (skate1_world.hpp, read by `read_skate1_material_rules`; `texels()` = the fill, unit-tested in
  skate1_world_tests), `load_skate1_district` adds one 32 x 1 RGBA texture per diffuse_scale (alpha = diffuse_scale / 4) and names it in
  `__skate1_ramp` (32,054 materials, 2 textures); visual_map.cpp puts it in reserved[0] with bit 29; map.frag's Skate 2 lightmap branch
  then averages the four lightmap taps, samples the ramp linearly by texelFetch and divides by Skate 3's postfx gain 1.41 (as the sky).
  NOT ported: HackDiffuse_NDotL's kd (normal_map_brightness (167, 0.3, 1.72, 1.41): a small normal-map term), ambient_color, the specular
  programs, the time of day (the ramp is the one the disc ships).
- Checked (hidden runs, fixed cameras, the user's Skate 1 ISO): the Community Centre mural mound and its plaza no longer wash out
  (before / after sheet in the shared notes folder), the Library spawn unchanged in look.

## 4b. Sun and the Graphics Overhaul's Dynamic Lighting (2026-12-03, branch lighting-fixes; user: "dynamic lighting on skate 1 and 2 map
have weird lighting issues", a dark, flat shot at a Skate 1 pool)

- Skate 1's sun (RECOVERED): RenderMan's render-params update (Skate 1 source sk8/code/render/renderman.cpp, the block that writes
  m_RenderParams.vLightDir) takes the three floats of the `rendering` collection's `LightPosition` (generated Attrib::Gen::rendering:
  CreateACharacterBlends[4], then LightPosition[3]: layout index 3 / 4 as the decompile reads them) and normalizes them; the world,
  character and sky programs light with vLightDir (environment_defines.h flips x and z for its tangent-space light). On the disc only the
  `default` collection sets it: (0.79771, 0.443888, 0.408195), already unit, 26 degrees up (`skate3_district_check --skate1-attrib <iso>
  rendering LightPosition` now prints array fields). Taken as the direction toward the sun in the port's world axes, as Skate 2's sun vector
  is (SKATE2_WORLD.md 3e): the Cathedral plaza's baked shadows fall away from +x +z.
- The port lit Skate 1 with University's sun (render_locations sun_position): the skater's cascade shadow and the Dynamic Lighting light
  came from 48 degrees up and another side than the baked shadows. Now `assets::read_skate1_sun` -> DebugViewer `skate1_sun` ->
  `world_sun()` (cascade fit, world-shadow map, park set) and `FrameParams::world_sun` (map.frag host_sun, w = 1: the characters' native
  programs light with it, as on Skate 2). Logs `SKATE1_SUN toward ...`; `SKATE3_SKATE1_SUN=0` (HOST A/B) keeps University's sun.
- Dynamic Lighting (map.frag host_dynamic): it takes a pixel's baked sun shadow and sky occlusion from its lightmap (host_dynamic_light:
  open shade 0.12, sunlit ground 0.45 in Skate 3's lightmap^2). It read the raw rgb of the lightmap texture, which for Skate 1 (and Skate 2)
  is four grey lightmaps of different surfaces, one per channel, the material's channel selecting its own (section 4): the luminance mixed
  in other surfaces' lightmaps (mostly G's), so shadows lay where nothing casts them and lit ground went dark. Now a Skate 1 / Skate 2
  material (FLAG_SKATE2_LIGHTMAP) gives Dynamic Lighting its decoded light (the stand-in block's `lightmap`: the ramp's colour here) x
  `host_foreign_baked_scale` k, and the live light comes back / k (SKATE2_WORLD.md 3g). Skate 1's k = 0.7: the Cathedral plaza in the sun
  0.65, the tower's shadow on it 0.13 (debug build, lit path). Before, Dynamic Lighting drew Skate 1 at about half its lightmaps'
  brightness (world exposure 1 against University's 2.5).
- Diagnostics added: `skate3_district_check --skate1-near <iso> x y z reach normals` (and --skate2-near) counts the level triangles'
  up / down vertex normals by shader (the plaza's ground: model_decalground 90 up, 0 down; Dynamic Lighting lights by them).

## 5. Detail levels (RECOVERED from the disc; the user's "why is it flicking", 2026-11-29)

- First test build: walls, columns and ground flickered every frame. Frame-by-frame (the user's clip, then hidden runs with
  `--mission-shot-every` at the Cathedral, also in `--map-view albedo` / `lightmap` and with `--no-dynamic-shadows`): every surface
  flipped between two versions of itself, a detailed one and a coarse one with its own lightmap and texture mapping. Two coplanar copies
  of the city were drawn on top of each other.
- Cause: the BAM stream holds every 200 m cell twice. `BAM.xss` (CSPA: 24-byte header, count at +16, 80-byte records = u64 cell id,
  a LEVEL byte at +8, then the outer box min / max and the inner box min / max as vec4s) gives 216 cells level 0 and 213 cells level 1,
  and 213 of the 216 boxes have one of each. Level 0 is the near copy (cell 1200..1400 x 400..600: 14.6 MB, 211 slots; a wall 2,010
  triangles), level 1 the far copy of the same ground (6.3 MB, 133 slots; the same wall 710 triangles). By asset: models 738 only in
  level 0 cells and 639 only in level 1 cells; textures 2,233 level 0, 869 level 1, 1,654 in both, 42 in the global cell; simulation
  assets 1,067 level 0 and 89 (0.2 MB) level 1. (`BAM.xmm` is a 128 m grid of 460 (id, x, z) entries whose ids are not CMAP cells: not used.)
  The loader took "the first copy of each asset in CMAP order" over all 430 cells, so both levels were in the map.
- Now `visit_skate1_world` reads the far cells last and leaves out the models and textures only a far cell holds (when a near cell has
  the same outer box): 738 models, 21,430 meshes, 3,929 textures, 4.02 M triangles (were 1,377 / 32,710 / 4,798 / 5.08 M); collision
  (1,094 meshes) and rails (16,764) are unchanged, the colour layer too (344 tiles). Without `BAM.xss` (a folder that lacks it) every
  cell is read as before. `skate3_district_check --skate1-near <iso> x y z reach` lists the meshes around a point.
- DONE 2026-11-30 (user: "pls make the skate 1 map use its lods and use backface culling"): the far copies are the distant level of
  detail by Skate 1's own rule (RECOVERED: Skate 1 source sk8/code/assets/assetstreamsystem.cpp FindCollections / LoadComplete / Characters,
  and the disc's `data\stream\BAM.xml` in big/miscload.big, RefPack, 600 `<StreamTile>`s). Cell id = RwHash64String("c<x>_<z>_high|low")
  (all 429 BAM.xss cells match their box centre). The focus (skater; camera in replays) picks the tile whose high cell its +-5 m box touches
  (kept while it still touches); that tile lists up to 9 high and 25 low collections; a box draws high when its high collection is listed,
  else low (LoadComplete never activates a low collection while its high one is active). HOST: beyond the tile's 5 x 5 low list retail
  draws DIST_ProxyWorld (not read here): the port draws the low copy there; switches are immediate (retail streams one collection at a time);
  a box with no low copy (3 near-only) draws high. Far-only models are drawn geometry only (collision 1,094 / rails 16,764 unchanged).
  Code: skate1_world `read_skate1_stream_lods`, `visit_skate1_world(..., asset_cells)`; world_district `DistrictLoadOptions::skate1_far_cells`;
  debug_viewer `skate1_lod_residency` + `Skate1Lod` feed the proxy-world MapResidency (`FrameParams::resident_cells`). `--no-proxy-world`:
  near copies only, as before. Checked (hidden runs, scratch folder build/skate1-lod-test, travel from University by SKATE3_TEST_TELEPORT):
  1,377 models / 32,710 meshes loaded, 215 tiles resolve (the other 385 centre on cells the stream lacks; 1,241 listed names likewise),
  Z_Zen tile c100_300: 12 high / 204 low, X Games tile c100_1900: 7 high / 209 low; frames at both spots whole; validation 0.
- Back-face culling (RECOVERED): dataender\<effect>.fxml (big/render.big), technique default pass 0: `RasterizerState_CullMode_Front`
  -> receffects stateman.cpp cullModeTranslation (front / back swapped) -> renderengine CULLMODE_BACK on GPUCULL_BACK_FRONTFACE_CCW
  (stateparams.h) = GPUCULL 2: window-space CW triangles removed, the same as TU3 cullmode 5 = the port's culls_back (research/CULLING.md).
  `RasterizerState_Solid` (tree, decalparallaxmap, glare, lightcone, occlusion, minimap, vp6) two-sided; `_CullMode_Back` only in ribbon.
  The material's effect comes from skater.vlt (Skate1MaterialRule::effect); load_skate1_district tags `__skate1_cull`, visual_map.cpp sets
  culls_back for "cw". Run: 30,515 meshes culled, 2,194 two-sided, 1 unknown (two-sided). Was: every Skate 1 mesh two-sided.
- DONE 2026-12-10: the proxy world beyond the 5 x 5 block (5c "Far city"); the hulls (`DIST_ProxyHulls` models) are still not read.

## 5c. Far city: DIST_ProxyWorld beyond the 5 x 5 block (2026-12-10, branch `skate1-perf`; user: "The skate 1 map performance is like really bad ... the same spot in skate 2 ... skate 1 is like nearly 100 fps lower")

- Cause (measured, hidden runs 2560x1440 uncapped, the user's config.ini, a fixed camera, the same coordinates in both maps: the Library
  is at 105.6, -35.5, 720.0 in both): every box outside the focus tile's lists drew its LOW copy (the HOST stand-in above), so the whole
  city's far level (~200 cells) stood in the frustum, and Skate 1 has no TU3 islands or curtains (HOST cull blocks, no occlusion). Looking
  down the Library's street: 65,479 visible blocks in 8,350 draw ranges, 786k map triangles, cull 3.0 ms + record 3.3 ms on the render
  thread = **269 fps** (Skate 2 at the same spot: 2,747 clusters, 173k triangles, 406 fps). The GPU was not the limit (1.4 ms).
- RECOVERED (Skate 1 source, sk8/code): with the BAM stream `gamemodule.cpp` sets mLoadProxyWorld and loads the stream `DIST_ProxyHulls`
  (LoadProxyWorldStreamFile); `gameload.cpp` loads `data\content/world/models/DIST_ProxyWorld.rx2` as a loose asset. The proxy's material
  `model_diffusezclip` (Skate 1 Shaders diffusezclip.psh) discards a pixel whose world x / z lies inside `proxyClipXZ` (c17) and pushes
  the depth back (`Out.Pos.z += 0.01`, diffusezclip.vsh). `cAssetStreamSystem::UpdateProxyMap` sends cMsgProxyUpdate with
  proxyClipXZ = (floor(p.x + 0.5) - 500, + 500, floor(p.z + 0.5) - 500, + 500), p = the stream focus centre = the current tile's collection
  position (GetStreamFocusCenter: mOctreeInfoVector[mCollectionIndex].mPos), i.e. exactly the tile's 5 x 5 block of 200 m cells;
  WorldPresentation::ProxyUpdate stores it. The collections outside the tile's lists are not loaded at all. (The hulls: per-cell proxy
  collections shown inside the block for a cell whose high and low collections are both inactive, i.e. while streaming: UpdateProxy.)
- On the disc: DIST_ProxyWorld.rx2 232,584 bytes, 5 meshes (World_Proxy_Terrain1_1, World_Proxy_UrbanRes / Suburbs / OldTown /
  Finacial_building), 4,095 triangles, all `model_diffusezclip`; no textures of its own: its 7 (proxyterrain, proxybuildings and 5 lightmaps,
  by GUID) are in the DIST_ProxyHulls stream (`skate3_district_check --skate1-textures <iso> 03e3870a DIST_ProxyHulls`; the BAM stream has none).
- Port: `load_skate1_district` (skate1_far_cells) reads the DIST_ProxyHulls textures (`visit_skate1_world(..., stem)`) and DIST_ProxyWorld,
  cuts its meshes along the 200 m grid (`split_skate1_by_cell`: Sutherland-Hodgman per cell, every attribute interpolated; 10,103 triangles
  in 386 cells) and makes each cell's piece an asset of its own whose cell is "c<x>_<z>_proxy" (District::skate1_proxy has the counts).
  The block's edges are grid lines, so leaving out the pieces of the 25 block cells is the same picture as the pixel clip, with no shader
  change. `skate1_lod_residency` puts the proxy cells after the collections; `Skate1Lod::update`: a proxy piece draws while its cell is
  outside the tile centre +- 500 m; inside the block a box draws its high copy when listed, else its low copy (HOST stand-in for the
  hull), a near-only box its high copy; outside it nothing of the stream. No depth push is needed: nothing drawn overlaps the proxy (every
  Skate 1 mesh switches by cell, none is in the global cell). Without the proxy (not read, no tile yet, or the A / B switch
  `SKATE3_SKATE1_PROXY=0`) the old rule draws. Log: `SKATE1_LOD ... proxy world 5 meshes, 10103 triangles in 386 cells`, per tile
  `SKATE1_LOD tile c100_700_high: 9 cells high, 13 low, 361 proxy`.
- Measured (same method; fps / render-thread cull + record ms / map triangles):

| spot | before | after | Skate 2 |
|---|---|---|---|
| Library street (fixed camera 105,-33,720 -> 105,-33,620) | 269 / 3.0 + 3.3 / 786k | **631** / 0.9 + 1.1 / 158k | 406 |
| Library, 45 m up, over the city | 451 / 1.7 + 2.0 / 671k | **671** / 0.8 + 1.0 / 146k | 491 |
| over the city (600,200,0 -> 600,0,800) | 470 / 1.4 + 1.6 / 402k | **584** / 0.8 + 1.0 / 93k | 399 |
| game camera: Urban Res top | 141 (GPU 6.7 ms) | **561** (GPU 1.7 ms) | |
| game camera: School | 127 | 183 | |
| game camera: X Games | 210 / 1.06 M triangles | 242 / 22k | |
| game camera: Cathedral | 587 | 607 | |

- Looks: at street level the same picture (the far buildings are the proxy's boxes now, as in retail); from high up the far city is
  the proxy's terrain and buildings, where the far level had black gaps at the city's edges; a seam where the block's ground meets the
  proxy terrain, as in retail. `--map-view` checks and a hand-played look not done.
- Diagnostics added: `SKATE3_LIST_LOCATIONS=1` prints every Skate 1 / Skate 2 Locations row's place (`LOCATION fe:skate1_z_library
  105.638,-35.5161,720.029`); `skate3_district_check --skate1-textures <iso> <name or GUID part> [stream]`.

## 6. Decals (RECOVERED from Skate 1's shader source and vertex declarations; the user's "decal rendering wrong ... clipped off")

- A graffiti on a brick wall near the Cathedral showed as a hard-edged rectangle holding only part of the picture. Skate 1's wall
  materials with a decal (`model_decallightmap`, `model_decalenvironmentmap`, `model_decalground`, `model_decalspecmap` ...: role `decal`,
  2,521 materials before the detail-level fix) lerp the decal over the diffuse by the decal's alpha (decallightmap.psh
  `lerp(vDiffuse, vDecal, vDecal.w)`) at the decal's OWN coordinate: vtx_decal.vsh `Out.DecalUV = In.UV1`, and the vertex inputs
  (in_out_descriptors.h VS_IN_DECAL / _TBN / 2) are UV0 = TEXCOORD0, LM = TEXCOORD1, UV1 = TEXCOORD2 (UV2 = TEXCOORD3 for a second decal).
  The declarations agree: `usage 5.2 fmt 31` (two half floats) on the decal meshes (SKATE3_DECL_DUMP=model_ with
  `skate3_district_check --skate1-district`). The loader knew only Skate 3's packing (the decal coordinate in TEXCOORD0's z / w) and fell
  back to the BASE coordinate, so the clamped decal showed wherever the wall's own tiling coordinate lay in 0..1: one brick-tile of it.
- Now (assets/src/world_district.cpp, Rx2Layout::skate1): the decal coordinate is TEXCOORD2; a decal mesh without that element gets
  D3D's default (0, 0), never the base coordinate (no stray decal rectangles). The decal stays clamped (map.frag FLAG_DECAL_CLAMP)
  unless its effect says otherwise:
- Wrap (RECOVERED, 2026-12-01, the user's Community Centre "nipple with a bunch of graffiti"): the effects' .fxml (big/render.big) name the
  decal sampler `<SamplerState value="BilinearAniso8FilteredWrap" texture="decal"/>` in decaldetailspeclightmap, decaldetaillightmap,
  decalground, decalgroundlayereddiffuse, decalspecmap, decalterrain, decal2ground, decal2specmap and the stencil* ones; decallightmap,
  decalmap, decalenvironmentmap, decal2lightmap ... name none (left clamped). The mural mound (CCD_rampConcreteART,
  model_decaldetailspeclightmap, decal `communitycenter_mural_d`, decal coordinate -0.15..1.15 x -1.06..2.06, centre about
  (-478.9, 195.4, -1829.8)) drew its mural once with the edge texels smeared into stripes; with the wrap it tiles round the mound.
  `Skate1MaterialRule::decal_wrap` -> `__skate1_decal_wrap` (2,261 materials) -> visual_map.cpp clears decal_clamp.
- Lost again with Skate 1's own programs (shader rewrite, 2026-12-15; user 2026-12-18: "skate 1 these decals get fucked up royally"):
  tools/generate_world_shader.py gave every translated program's `decal` the clamp sampler (samplers[3]), so the mural and every other
  wrapped decal smeared its edge texels into stripes again. Now a Skate 1 program's `decal` takes repeat (0) or clamp (3) by the
  material's FLAG_DECAL_CLAMP, the flag the rule above clears. Checked: the mural mound, fixed camera (-478.9, 201, -1806) looking at
  its centre, before stripes all round, after the mural wraps (CE notes skate1-mural-before-after.png).
- Dynamic Lighting on Skate 1's own programs (2026-12-18; user: "skate 1 map is extremenly dark", "lamps dont light the ground now"):
  map.frag's Dynamic Lighting block read the decoded lightmap that only the stand-in inputs fill, which Skate 1's program pixels skip:
  0 = deep shade (black ground, blotches where a subgroup ran the stand-in). It decodes it there now (host_foreign_lightmap), and the
  live light reaches a Skate 1 program as light^0.66 (its colours are display values through the lightmap ramp; linear left the shade
  at half Dynamic Lighting off's brightness). Library, user's settings, ground mean: night 1.6 before, 15.7 after, 16.3 with Dynamic
  Lighting off; day 17.8 / 32.4 / 32.7; Warehouse under a cloudy sky 120 / 123. The 0.66 is measured (one place, two light levels,
  one more place under another sky).
  `skate3_district_check --skate1-big <iso> big/render.big list [filter] | <entry>` prints an archive entry (the effects' states).
- NOT done: the second decal (`decal2`, TEXCOORD3: 38 materials) and the ground shaders' second diffuse layer (`diffuse2` on TEXCOORD2,
  1,116 materials): the port's vertex has one decal coordinate and map.frag one decal texture.

## 7. Sky (RECOVERED model and program, PROVISIONAL brightness)

- `data/content/world/models/DIST_skybox.rx2` (loose on the disc): a dome (`model_sky`, 310 vertices / 420 triangles, +-2,292 m wide,
  -323..1,372 m high, diffuse `skybox_library`) and a sun quad (`model_transparentincandescent`, `sun` + `sunalpha`);
  `DIST_skybox_Textures.rx2`: the dome's picture 2048 x 512 DXT1 and the two 128 x 128 sun textures. `assets::load_skate1_sky`
  (world_district.cpp) reads the dome and its picture (by the GUID at the end of the material's diffuse value).
- Skate 1's program (sky.psh): the picture times `pow(max(dot(sun, view), 0), p.x) * p.y + p.z`, p = `sky_bloom_power_multiplier_base`,
  then fog / tone. Here the dome goes through the port's sky path (retail_world.cpp adds it as the map's sky material, marker
  `__skate1_sky`; visual_map.cpp: the Skate 2 sky flag (dome centred on the eye) with reserved[0] = 1; map.frag draws the picture as
  it is). PROVISIONAL: p is not read (the picture as painted), no fog on the dome, the sun quad is not drawn.
- Gain: Skate 1 writes the sky to the screen with `PS_Fog_Tone` (fog, then `exposure.x`; common_defines.h) and its post
  (postfx.psh) is a lens warp and a vignette, no gain. This port's last pass (renderer/shaders/bloom.frag) multiplies the frame by
  Skate 3's postfx gain (c254.x = 1.41), so map.frag divides the picture by it. Without that the clouds clipped to white and the
  blue washed out: at the Library, fixed camera looking up, 36 % of the sky's samples were pure white (also with `--no-grade`), 0
  after, and the lit sky matches `--map-view albedo`.

## 8. Material rules from Skate 1's attribute database: scrolling signs and wall decals (RECOVERED)

- The disc's `data/db/skater.vlt` + `skater.bin` (1.33 MB + 3.29 MB, loose files) is Skate 1's attribute database: 147 classes, 4,252
  collections, read by the port's `AttribDatabase` with the vault as its own schema (as Skate 2's, assets/src/skate2_data.cpp). Class
  `material_model` (73 fields, 196 collections) holds a world material's shader parameters; a world mesh names its collection in
  `AttribulatorMaterialName` = "model_" + the collection (model_lightmap -> lightmap; names the vault does not spell, such as
  diffuseanim2map or xgamesdecalmap, still resolve by `attrib_hash64`). Field 0xE77B90B74BFA03A5 is the technique array
  (`Sk8::Render::tTechniqueData`, 56 bytes: RefSpec technique, RefSpec drawOrder, const char* effectName).
  `assets::read_skate1_material_rules` (skate1_world.cpp) reads the two rules below; `load_skate1_district` (world_district.cpp)
  marks the materials. `skate3_district_check --skate1-attrib <iso> material_model [field [nonzero] | @techniques [name]]` prints
  the fields / values / techniques.
- Scrolling signs (user 2026-11-29, the stock tickers: "pretty sure these move tho"). Effect `diffuseanimmap`
  (diffuseanimmap.psh): `texuv0 = In.UV.xy + waterspeed.xy * animationTime.x`; `animationTime` is a global parameter that
  WorldPresentation's update advances by the world's ticks / 60 (sk8/code/presentation/world/worldpresentation.cpp,
  `m_fAnimationTime`), i.e. seconds.
  `waterspeed`: diffuseanimmap (0.1, 0), diffuseanim2map (-0.1, 0), xgamesdiffuseanimmap (0.1, 0) (watermap's 0.01 is the water
  program's, not used here). 14 meshes: StockTickerA (upper band, +0.1) and StockTickerB (lower band, -0.1: the two bands run in
  opposite directions) round the Financial corner at about (200..277, -31..-21, 535..626), MatrixTicker at (397..492, -52..-49,
  585..595), scrolling_xgameBanner at the X Games. The port: the speed goes to the material as `__skate1_uv_scroll`,
  viewer/src/retail_world.cpp writes it into the world bank words 28 / 29 and map.vert's UV scroll (TU3's scrollincandescent path,
  `uv + g_fAnimationTime.x * speed`, research/UV_SCROLL_TICKER.md) moves it; both clocks are the world's seconds.
- Wall decals (user 2026-11-29, a clip at the Library: "bad z fighting here"). The Library's banners and its black LIBRARY sign
  flipped with the wall behind them from frame to frame. They are separate meshes laid exactly on the wall (0.0000 m apart:
  `skate3_district_check --skate1-near <iso> x y z reach coplanar` lists such pairs; 164 m2 + 143 m2 of `model_decalmap
  FinancialSigns` on the Library's walls). Skate 1 draws the effects `decalmap`, `decalincandescentmap` (and decalparallaxmap, not
  in the world) in their own pass after the world (drawOrder pass 0x87E2D3392B1C14F0; the transparent pass is 0x6F77124FB6DE1844,
  everything else `default`) and their vertex programs pull the vertex toward the eye: decal.vsh / decalincandescent.vsh
  `Out.Pos.z -= 0.0001*Out.Pos.z`; the pixel's alpha is the diffuse texture's (decal.psh `outcol.a = cDiffuse.a`). 357 materials
  (model_decalmap, model_decalincandescentmap, model_xgamesdecalmap). The port: `__skate1_decal`, the blended pass (alpha mode 2)
  and Skate 2's decal treatment (visual_material_flags::skate2_decal: map.vert's relative pull toward the eye, the 16 / 255 alpha
  test). HOST bridge: the pull is 2e-4 of the depth in this reverse-Z buffer, not Skate 1's formula (its near plane is not known);
  INFERRED: the blend (the decal pass's own states are not read).
- NOT done: the other fields (ambient / lightmap colours, `sky_bloom_power_multiplier_base`, fog) that the lighting stand-in and
  the sky would need; `diffusevideo` (the video screens); transparent-pass meshes that lie on a wall, if any z-fight (none reported).

## 8b. Locked areas: every one open (2026-12-05; user: "skate 2 (which i think already has this) and skate 1 have all the areas
unlocked on the map cause skate 1 and 2 have unlock that unlock areas like megapark and skate regs near art gallery")

- RECOVERED (Skate 1 source, sk8/code/unlockable/UnlockableLocationMan.cpp, SimUnlockableLocationMan.cpp,
  presentation/unlockable/presunlockablelocationman.cpp, challenge/progressionmanager.cpp): an unlockable location is a collection of
  the challenges class (0x8876E0B556740E36) under the `unlock` template (0xBC5F68B2AE65F212; the decompiled GetLeafCollections shows
  its key with the class's low word). Field 0xB01EFFDE4F11CFDB lists the env instances present while it is LOCKED, 0x3AC9E4662B467541
  those present once OPEN (Sk8::Challenge::tUnlockableInstanceID, 16 bytes: a name pointer, 0, the instance's m_uiGuidLocal at +8).
  UpdateEnviroInstanceLocks puts an instance in the world (physics volume and render instance) iff its list matches the location's
  state; cProgressionManager::ShouldBeOpen opens one by the career unlock (eUNLOCK_LOCATIONS), the easter eggs
  EASTER_FREESKATE_LOCATIONSUNLOCK / _ALLUNLOCK, or a network game.
- The disc's skater.vlt (`skate3_district_check --skate1-attrib <iso> 0x8876E0B556740E36 '@raw'`): 7 locations, he_u5_regspark01
  (Regs's skatepark, by the Art Gallery: `SkateparkDoor_1000/1001`), fp_pe_megacompound01 (the Mega Park: 4 gates, `gate_1000`, `gate_1001`, `gate_1002` ...),
  fp_pe_stadiumfences01, he_p5_artgallery01, ah_u4_diypark01, ah_p3_spillwaypark01, he_p3_mansionpool01 (`Mansion_Gate` ...); 22
  locked-state instances. (progressionmanager.cpp also names he_a4_planbwarehouse01 and ah_p5_matrixelevator01: no record on this disc.)
- The instances (`skate3_district_check --skate1-records <iso> <guid> ...`): pegasus::tInstanceData objects (0x00EB000D) in the MODEL
  assets, 160-byte tInstances (identity transforms: the models are in world space) with m_pRModel +96 / m_pCModel +100 as dictionary
  indices, m_uiGuidLocal +112 (all FF for the fused world pieces). tRModelData (0x00EB0001) lists its mesh descriptors (table +36, count
  u16 +50); tCModelData (0x00EB000A) its Volumes (count +4, table +8), whose word 17 is the clustered mesh (0x00080006) the port reads
  as collision.
- The port (world_district.cpp skate1_hidden_objects, load_skate1_district; skate1_world.cpp read_skate1_locked_instances): every
  location open, as the easter egg: the locked lists' instances are left out of the drawn meshes and the collision (their open-state
  instances were drawn already: the port draws every instance). The district's notes say what was left out ("skate 1 unlocks: ...").

## 9. Checks

Reference (user 2026-12-01): github.com/cookingwithsimon/Skate1Recompiled, a ReXGlue static recompilation of Skate 1's default.xex
(rexglue-skate3 fork, skate1 branch). It runs the game's own code and shaders under the SDK's Xenos GPU emulation, so it is a picture
reference when run, not code to compare: the repo holds the app shell, the codegen manifest, function-boundary overrides and runtime
settings (depth float24 conversion, page-state clearing, resolve readback for photos), no renderer of its own.

Hidden runs (--hidden --mute-audio --no-controller --physics-mode easy, scratch profile), the retail disc only through config.ini
`skate1_data`: see HANDOFF.md SKATE 1 for the list and the screenshots.
