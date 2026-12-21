# Skate 2's San Vanelona in the Skate 3 port (branch skate2-world, cut from online)

User (2026-11-17): "can we also rearrange the challenges to be retail and then a tab for skate 2 challenges we already have the
files so why not let me load the skate 2 map files too so i can play it all". This branch: San Vanelona read at run time from the
user's own Skate 2 data, and a "Skate 2" tab on the Online Challenge Map with Skate 2's own online games. (The retail
rearrangement of the Skate 3 lists is the online branch's.) Research notes: side-session notes `s2world*.md`.

Labels: RECOVERED = read in code / data or run; INFERRED; PROVISIONAL = a stand-in to replace.

## 1. Where the world is (RECOVERED)

- The Skate 2 data folder (`skate 2 data\data`, found by `assets::find_skate2_data`: env `SKATE2_DATA` (the deck viewer sets it
  from config.ini `skate2_data`), else a `skate 2 data\data` folder up the tree) holds the whole city as ONE world stream, `BAM`,
  in `content\worldbam.big` (BIG4, 2.45 GB, 920 entries). `content\world\` is empty, on the disc too (the ISO's
  data/content/world is an empty folder; the disc image is a plain XDVDFS at partition 0).
- Stream files, the same set and formats as a Skate 3 `worldDIST_<D>.big` district: `data\content\world\stream\BAM\`
  `BAM_{Pres,Sim,Tex}.{xmm,xst,xss,xsm}` (ATOC v3 tables, CSPA cell boxes, CMAP names), `cPres_Global.xsf`, 284
  `cPres_<x>_<z>_high.xsf` and 284 `cSim_*` (200 m cells centred 100 + 200k, x -3500..2300, z -2500..1900), 338 `cTex_*`
  (150 m), and `BAM_Sim.loc` (an XML `<LocationTable>`, 787 named 4x4 transforms). Stored: Pres 473 MB, Sim 100 MB, Tex 1.87 GB.
- Arenas: RW4 "454.000", big-endian, 32-bit, the same dictionary type ids as Skate 3 (tROptiMeshData 0x00EB0023, material table
  0x00EB0005, ClusteredMesh 0x00080006, tSplineData 0x00EB0004 ...). The Rust port reads Skate 3 districts with the same stream
  stack (crates/skate2-core/src/skate3/skate3.rs): the differences are the container, the tile size and the side data.
- Side data: sky `data\content\world\models\DIST_skybox(_Textures).rx2` and water `DIST_Water(_Textures).rx2` in
  `big\miscboot.big` (loaded at boot, not named by a `world` row); proxy world `content\worldproxy.big` stream `PROXY`
  (147 `cPres_<x>_<z>_high_proxy` cells, proxyworld.default); global locators `big\globallocators.big`
  (`data\content\global_locators\DIST_*.rx2`); training-facility worlds in `content\worldmisc.big` (not loaded here).

## 2. How the port reads it (RECOVERED, run)

- `assets::BigArchive` takes BIGF / BIG4 as well as EB v3 (`read_named_table`: +8 BE count, +12 BE header size, entries
  {BE offset, BE size, name}; RefPack sniffed from each entry's first six bytes, mount.rs `is_refpack`).
- `assets/skate2_world.{hpp,cpp}`: the map stem `SanVanelona` (`kSkate2WorldStem`), the stream location, BAM_Sim.loc parsing,
  the start (`F_WF_Waterfront`, the Rust port's selected spawn; else `J_Gamestart`, else `A_RobsPark`), sky / water
  (`build_world_sky` / `build_world_water`, split out of the Skate 3 loaders) and the proxy stream.
- `viewer::find_district_stream`: `SanVanelona.skate` (the file need not exist) -> `DistrictStream{data_dir = Skate 3's game data
  (db.big), pack = worldbam.big, directory BAM, skate2 = the Skate 2 data}`; `load_native_district` takes the start, sky, water and
  proxy from Skate 2 instead of Skate 3's `world` rows. Everything else is the Skate 3 district path unchanged: geometry, retail
  materials, collision (RWCM from the Sim ClusteredMeshes), grind rails (tSplineData), cull islands, Pres residency + proxy swap,
  Tex streaming (338 cells).
- `WorldDirectory` gets a row `skate2_sanvanelona` (stream / stem SanVanelona, title "San Vanelona") when the world is present, so
  `worlds.map("SanVanelona")` travels there.
- Measured (`skate3_district_check x x x --stream <S2>\content\worldbam.big BAM`): 285 Pres + 284 Sim cells, 1,862 models, 42,719
  meshes, 12.0 M vertices, 8.2 M triangles, 13,861 textures (46.5 MB resident copies), 792 collision meshes (RWCM 101 MB),
  36,058 rails, 78 notes (textures a material names that no cell holds), 2.4 s. In the viewer: load 2.5 s, 31,641 materials on
  native programs before the lightmap change below, 73,710 islands, peak working set about 5 GB.

## 3. Lighting (RECOVERED rule, PROVISIONAL drawing)

Skate 2's environment materials carry a `lightmap` texture of FOUR grey lightmaps (R, G, B, A) and a `chromaticity` texture; the
material's last channel whose name starts with "li" selects one by its record's image channel & 3 (R, G, B, or the grey 0.33 /
0.34 / 0.33): `AddPegasusMaterialToScope` 0x82e17bb0 `LightMapDot` (Rust render_inspection.rs LIGHTMAP_DOT). Light = selected^2
x chroma x 4.5 (Skate 2's (4.5, 4.5, 4.5, 1.5) constant; Rust simple_materials.wgsl / building_material.wgsl). Skate 3's programs
read the lightmap's rgb as the colour (average of four taps, squared), so the city came out red / green / purple.
- The district reader records the selector as parameter `__skate2_lightmap_channel` (only for records whose image channel is not
  Skate 3's 0xFFFF); `build_visual_map` flags such a material `skate2_lightmap` (reserved[0] = chroma id | channel << 30) and
  takes it off the native programs; `map.frag` decodes selected x sqrt(chroma x 4.5) as its gamma-space lightmap.
- PROVISIONAL: those materials (most of the city) draw on map.frag's own path: diffuse (decal) x Skate 2 light x exposure, the
  CSM shadow min, the game's tone. Skate 2's normal-map, specular, detail, macro-overlay and reflection terms are not ported.
  Exposure is Skate 2's default 1 (3b; its PostFX auto exposure and eExposure layer are not run). The colour cubes are Skate 2's own
  since 2026-11-29 (3c), the sun (3e) and the per-area fog and sky (3f) too.

## 3b. After the user's first playtest (2026-11-18; notes s2world-hulls-teleports.md, s2world-sky-decals.md)

The user: "world streaming is really laggy i get frame drops", "no skate 2 teleports", "online version number is currently 3.5",
"decals rendering weirdly", "your missing this section if the map, its a issue it gets loaded by a challenge look how the rust port
does it", "no skate 2 skybox".
- **Dynamic hulls (the missing section)** (RECOVERED rule): Skate 2 completes parts of the city with mission streams of
  content/missions.big, loaded by cChallengeDynamicHullManager (Rust crates/skate2-core/src/challenge/dynamic_hull.rs) per activity of
  challenge_global_data (mapping 0x0F2FE38E547C5960 state -> hull, Location box, radius 0x2C5FB57A89E8CDE2, load mask
  0xB9E5F5414F748C65: bit 2 free skate). The hole by the Waterfront start is gvr_unlock: NoGvR -> OPEN (a bare 49-triangle plaza),
  AddedGvR -> GVR (15,629 triangles, 105 rails), both x 293..683, z 1012..1173. `DistrictLoadOptions::extra_streams` reads hull streams
  into the district (same assembly: geometry, RWCM collision, rails); `skate2_free_roam_hulls` = the unlocked states, resident: GVR and
  TrainingFacilityExteriorNew_10 (dyrdek_skatepark, dannys_megapark_extension, sanvan_tunnel, slappys_endgame_unlock have no hull once
  unlocked). PROVISIONAL: the list typed in from the vault decode, no locked states, no distance loading.
- **Sky** (RECOVERED formula, Rust environment_shading.rs SKY_PS): `(mix(grey, gradient, P1.w) * P1.xyz + detail - 0.5)^2` + the sun
  table's first row at sin(angle to the sun) / P0.x (squared rgb / clamp(a + 0.01)), `sqrt(tonemap(x * P0.y * exposure))`; the dome
  centred on the eye (SkyPresEntity::Update). Skate 3's sky_defaultPS has no detail (clouds) texture and no tint, and the sky came out a
  flat gradient. Now: build_world_sky keeps `detail`; retail_world marks the sky `__skate2_sky`; visual_material_flags::skate2_sky
  (albedo = sky_gradient, decal slot = sky_detail, specular = sun_gradient); map.vert anchors the dome at the eye; map.frag draws the
  formula. P0 (0.75, 1.6) / P1 (1, 1, 1, 1) = Skate 2's material_sky/default m_params (read with the Rust port's vault_dump from
  skater.vlt). Since 2026-11-29 the frame's per-area blend (3f); these stay the shader's fallback.
  FIX (2026-11-23, Community Edition, after the online merge): Skate 3's sky materials name a `detail` texture too (University's
  DIST_skybox does; Skate 3's program never reads it), so every Skate 3 world and custom map was drawn with this Skate 2 formula: a
  near-white sky (mean sky colour 105,168,227 -> 208,255,255 in the same view). `build_world_sky(..., skate2)` keeps `detail` only
  for Skate 2's own sky (load_skate2_sky); the RETAIL_SKY log line says when the Skate 2 formula is used. Checked: Example Plaza
  back to the pre-merge picture (3,328 of 1,440,000 pixels differ, the skater), San Vanelona still on its Skate 2 sky.
- **Exposure**: Skate 2 lights at g_envattributes[2].x = 1 with no auto exposure; San Vanelona was drawn at University's 2.5. Now 1
  (DebugViewer skate2_world). PROVISIONAL: Skate 2's WorldPainter exposure layer is not read. NOTE (2026-11-29): the Rust port's
  render_world_painter.rs blends per-area auto-exposure parameters (eExposure, 5 s) that its GPU PostFX feeds back from the measured
  luminance, so "no auto exposure" above is doubtful; not run here (see 3f).
- **Decals**: Skate 2's decal.default runs decalzbias (SRCALPHA / INVSRCALPHA over the drawn ground, alpha = diffuse.a, ALPHATEST >= 16,
  DEPTHBIAS -0.0001, slope 1); it was drawn opaque (whole quads). Now alpha_mode 2, discard < 16/255, and map.vert pulls it toward the
  camera by 2e-4 of its depth (visual_material_flags::skate2_decal; HOST stand-in for the rasterizer bias). environment.decal
  (decalenvironment) is opaque with the decal lerped in, as map.frag already does.
- **Teleports**: Skate 2's pause Map groups (fe_location_group Landmarks 0x0229D7022A15E01E, Plazas 0x10B16DC9C4FE004F, Skate Parks
  0x17577AB7DEC354E2, Spawn Points 0xB632AFAE7D120E40 -> fe_locations layout words 0 name / 1 start locator / 2 title) =
  `missions::skate2_teleport_groups`; main.cpp adds them to the Challenge Map's Locations tab as four "San Vanelona: ..." groups (37
  places, ids fe:skate2_<name>, MissionHost::add_map_district): a row teleports in San Vanelona (off the board, as Skate 2) and
  travels there from a Skate 3 district. HOST: the four group labels. Since 2026-11-29 (user, through ce-skate1: "do skate 2 as new
  san van and get it to organize it like yours are with the sub headers"): ONE Locations entry "New San Van" with the four groups as
  header rows (MapLocation::section; the same mission_host.hpp hunk as Skate 1's list, ce-skate1-sections.patch).
- **Streaming**: hidden runs are paced at 30 fps (SKATE3_HIDDEN_UNCAPPED=1 lifts it). Uncapped: a 30 m/s fly-through median 2.5 ms
  (RENDER_STATS: ~0.6 ms recording, 140-270k triangles drawn); a 150 m Tex cell's 3-8 MB of textures were uploaded in one frame (up to
  ~10 ms): the renderer's streamed-upload budget is now 2 MB a frame (was 8; at least one texture a frame). Skating: median 3.6 ms,
  worst 28.6 ms. The user's frame drops were not reproduced beyond that.
- **Online release**: the test build is configured for release 0.3.5 (signs in to a 0.3.5 server).

## 3c. Colour grade (2026-11-29, branch skate2-map; user: "i wanna grab the lut for skate 2 so it looks like skate 2")

Before: San Vanelona had no grade (load_retail_colour_lut asks University's `cc_financial`, which Skate 3 does not ship: COLOUR_GRADE off).
- Skate 2's cubes (RECOVERED): `data\big\colourcubes.big` (BIG4, 23 `.rgb` files, some RefPack), 32^3 RGB with Xbox volume tiling; each
  `colour_cube` collection of skater.vlt names its file (field 0xBE88128A30BE926E); 22 collections name a shipped file (3 do not).
- Which cube (RECOVERED rule, Rust render_world_painter.rs / postfx.rs): `_PrepareWorldPainterData` 0x827fd200 samples the camera's
  (x, z) on layer eColorCube (11, GUID 0x0000001303E387C2) via `LayerMan::GetAttribData` 0x82ceaf50: 128-unit tile (GenTileId
  0x82ceabe0) -> `DoQuadTreeLookup` 0x82cea8b8 -> dictionary region word -> palette name (`kaTOC` 0x82312480: cc_waterfront, cc_soho,
  cc_oldtown, cc_financial, cc_urbanrez, cc_svm, cc_projects ...) -> StringHash64 = the colour_cube key. `UpdateColourCube` keeps the
  current cube on a miss, starts from the painted cube (else colour_cube/default = cc_financial) and blends to a new one over 6 s
  (BLEND_INC 1/360 a 60 Hz tick) in bytes (fma, truncate). Skate 2's normal colour matrix (post_fx 0x2d9c5e5c45ce93dc) is identity
  (contrast 1, midpoint 0.5, saturation 1, add 0, multiply 1), so the cube alone is the grade.
- Port: `assets/skate2_grade.{hpp,cpp}` (Skate2ColourGrade, ColourCubeBlend, collect_skate2_cube_layer); the layer's 536 records come
  from the district read's Sim pass (DistrictLoadOptions::on_asset; 31 ms to set up); the renderer copies the blended texels into the
  LUT in place each frame (FrameParams::colour_lut_update, no device wait); bloom.frag's existing (G, 1 - R, B) lookup is Skate 2's.
  PROVISIONAL: the 20 cc_* palette entries are typed in from the Rust port's decode of Skate 2's executable.
- Checked (build/game Release, hidden, Easy, scratch profile, the Waterfront start): `SKATE2_GRADE cube cc_waterfront.rgb`; the
  frame is a little warmer / less blue than with `--no-grade` (sky column (83,118,172) -> (81,118,163)). The sky's hard bands are
  there with the grade off too (not from the LUT).

## 3d. Terrain (2026-11-29, branch skate2-map; the user's retail shot: rock faces drawn as smooth green grass)

- Skate 2's `terrain.*` materials (813 in San Vanelona) run effect baseterrain (terrain.default) or decalterrain (terrain.decal)
  (their skater.vlt `effect`); TU3 has no terrain program, so they drew on map.frag's stand-in with their first layer only (grass).
- The Rust port's terrain_material.wgsl `terrain_tone` (RECOVERED there from the final programs): i_diffuse / i_normal at uv;
  i_diffuse2 / i_normal2 at uv x diffuse2UVScale; i_macrooverlay at uv x macroOverlayUVScale, contrast macroOverlayOpacity
  ((o - 0.5) c + 0.5); normal_blend = 1 - |pow(|N.y|, p1.x) - p1.y| mixes the normal maps; the mapped world normal's
  surface_blend = 1 - |pow(|n.y|, p1.z) - p1.w| mixes diffuse0^2 / diffuse2^2; colour = lightmap x kd x 2 x mix x overlay
  (+ specular) x m_params[0].y; kd = tangent_light (dot(n, (0.64, 0.64, 0.420465) signed toward the sun) / its normalized z).
  p1 = m_params[1] of material_terrain/<variant> (skater.vlt): (8, 0.04, 8, -0.1) for both shipped variants; m_params[0] (0.4, 1, 0, 0).
- Port: assets/world_district.cpp binds `diffuse2` for Skate 2 materials and reads diffuse1UVScale / diffuse2UVScale as floats;
  viewer/src/retail_world.cpp `apply_skate2_terrain` writes the inputs into the material bank (__native_world_inputs, the material's
  unused row; word 31 'S2TR'); map.frag's Skate 2 path does terrain_tone's colour and kd and hands sqrt(colour) to the stand-in, so the
  Skate 2 lightmap / shadow / decal apply as for the other Skate 2 materials. `SKATE3_SKATE2_TERRAIN=0` (HOST A/B) leaves it off.
  PROVISIONAL (HOST): the uv-derivative tangent frame (no TANGENT stream here; B along the original v); the specular term is not
  ported. kd's sun is the frame's host_sun: Skate 2's own since 3e.
- Checked (hidden, Easy, scratch profile, --spawn at m_6b_01_filmfriend_rainforest 517,-27,197): the park mound goes from flat green
  to stone and moss with normal-map relief; `SKATE2_TERRAIN 813 materials (2 terrain shaders)`.

## 3e. Sun (2026-11-29, branch skate2-map; the user's retail / port shots at the Pure park: shadows pointed another way)

- Skate 2's sun (RECOVERED rule, Rust apps/skate2-pc/src/render_environment.rs): `RenderMan::UpdateRenderParams` 0x82852780
  normalizes the world render location's sun vector into g_vLightDir: `render_locations` 0xEC763034105B866B (the
  `GetWorldRenderLocation` 0x827d0cc8 default), field 0x1C70490308C534F2 (float3; San Vanelona (-0.41, 0.4, 0.8)). The location's
  sun-map flag (0x9B497535FEAFC4B5, set for the city) with kEnableSunDirectionMap (default 1) replaces it first with
  `SunLightMan::GetSunPosition` 0x82851f20: the texture named by `rendering`/0x1C70490308C534F2 field 0xE1D4C5C744E84DD8 (`sun_bam`,
  64 x 64 LIN_A8R8G8B8 in miscboot.big's data\content\textures\globaltextures.rx2; LoadWorldMapImage 0x8284e578 keeps texel bytes
  1..3) over the world rectangle 0xFB5B9BFEA84B1155 / 0x71B0A3A189B8BD3F (x -2840..1774, z -2462..1345), `SampleBilinear`
  0x82826fc0 at the local skater's hips (`GetHipsPos` 0x827e3ef0), else the camera, each channel c x 2/255 - 1.
- At the Waterfront start the map gives toward (-0.50, 0.30, 0.81): 17 degrees up, where University's sun_position (-0.95, 1.15, 0.5)
  is 48 degrees up and 30 degrees round. Long shadows toward the camera in the user's retail framing at the Pure park.
- Port: `assets::Skate2Sun` (skate2_grade.{hpp,cpp}); DebugViewer samples it each frame at the skater body (else the camera) and
  `world_sun()` feeds the cascade fit, the static world-shadow map and the park set in place of retail_shadows->sun;
  `FrameParams::world_sun` -> map.frag host_sun with w = 1, which (HOST mechanism of the Graphics Overhaul's HDRI sun) replaces the
  characters' bank g_vLightDir and the Skate 2 sky's sun (the banks are built with University's). Logs `SKATE2_SUN`.
  `SKATE3_SKATE2_SUN=0` (HOST A/B) keeps University's sun.
- PROVISIONAL (HOST): the skater body's position stands in for GetHipsPos (the map is 72 m a texel); world materials still on Skate 3
  programs keep their bank's sun.
- Checked (hidden, Easy, scratch profile): `SKATE2_SUN vector (-0.41, 0.4, 0.8), sun map sun_bam 64x64`; at the Pure park (975.5,
  -59.85, 948, yaw 320, where the user skated: the test build's last_run.log) the skater's shadow runs toward the camera and the
  sky's bright glow sits upper left, as in the retail shot (University's sun: shadow down-left). A/B with `SKATE3_SKATE2_SUN=0`.

## 3f. Fog and sky per area (2026-11-29, branch skate2-map; user: "Do sky and fog")

- Before: San Vanelona had no fog at all (TU3's world programs run fog off; the characters took University's fog from their banks)
  and its sky the fixed material_sky/default m_params. The retail sky at the Pure park is a pale yellow-white haze.
- Skate 2's rule (RECOVERED, Rust render_world_painter.rs / render_environment.rs / environment_shading.rs):
  `_PrepareWorldPainterData` 0x827fd200 samples eFog (layer 15, GUID word 0x19) and eSky (16, 0x1A) at the camera's (x, z) like
  eColorCube (3c): palette names fog_* / sky_* (kaTOC; typed in from the Rust port's table, none shadowed by an earlier entry of the
  363) -> StringHash64 = a `material_fog` / `material_sky` collection key. `RenderMan::UpdateWorldPainterAttribs` 0x82848ba8 (the
  location's use_worldpainter, set for the city) blends them with `BlendAttribCollection<T>::Update`: both start settled on `default`
  (RenderMan::RenderMan 0x82854268, 5 s); a changed key re-targets every attribute (ChangeCollection 0x8283d7b8 / 0x8283c038; a
  collection the vault lacks targets the defaults); BlendAttrib::Update lerp' = fmadds(1/5, dt, lerp), fsel clamp to 1, value
  fmadds(1 - lerp, begin, end x lerp). Fog: colour (0x6168551A6D8B1750), power (0x98075C22D130B9B1), near (0xFF6A0D91F34FF75A), max
  (0xF493615B931ED5B5), far (0x23CFEFFD80979581); UpdateRenderParams packs g_FogK1 = (1 / (far - near), -near / (far - near), power,
  0), g_FogColour = (rgb x max, -max). Per vertex f = clamp(d x K1.x + K1.y, 0, 1)^K1.z, fog = g_FogColour f + (0, 0, 0, 1);
  PS_Fog_Bloom_Tone (postfx_functions.fxh:77) tones (colour x fog.a + fog.rgb) x exposure. Sky: material_sky/default's m_params
  [0..1] = the blend (SKY_PS's P0 / P1).
- Values (Skate 2's skater.vlt, 22 fogs / 23 skies; eFog 487, eSky 473 tiles): default fog (0.067, 0.134, 0.269) near 50 far 300 max 1
  power 1.4; Waterfront start fog_waterfront (0.024, 0.133, 0.196) near 10 far 300 max 0.38 power 1.6 + sky_waterfront (1.4, 1.6, 0,
  0) / (0.98, 1.08, 1, 1); Pure park fog_dark (0.180, 0.184, 0.227) near 30 far 300 max 0.13 power 3.3 + sky_pure (2, 1.7, 0, 0) /
  (1.11, 1.05, 0.87, 0.68).
- Port: assets/skate2_grade (the layer records carry their layer; fogs() / skies(); Skate2EnvironmentBlend); DebugViewer samples eFog /
  eSky at the camera each frame (`SKATE2_ENV` logs a change with the values) -> FrameParams::skate2_* -> the frame block's
  skate2_environment[5] (end of ShadowUniform) -> map.frag: s2_fog per pixel (HOST: the vertex fog evaluated per fragment) on every San
  Vanelona map material on the stand-in's tone line, and on the characters' fogged programs (inputs[5] in place of the bank's
  University fog); the Skate 2 sky's P0 / P1 from the frame. The grade's load (cubes, layers, fog, sky) now runs with --no-grade too
  (only the cube waits for it). HOST A/B: `SKATE3_SKATE2_ENV=0` (no fog, the default sky).
- Diagnostic `SKATE3_SKATE2_TONE=1` (FrameParams::skate2_tone): Skate 2's own sqrt(tonemap) for its map materials without map.frag's
  tone_out x1.41 (Skate 2 scales by 1.41 once, in its uber pass, Rust postfx.wgsl:92; this port's bloom.frag uber does too, so the
  stand-in's tone_out scales twice). At the Pure park it is darker than now and further from the retail shot, so it stays off: the
  retail brightness more likely comes from Skate 2's PostFX auto exposure (eExposure, layer 17), which is not run here (3b).
- Checked (hidden, Easy, scratch profile): the Pure park (975.5, -59.85, 948, yaw 320): fog_dark + sky_pure, the sky now a pale
  yellow-white haze as in the retail shot; the Waterfront start: fog_waterfront's teal haze on the far palms, sky_waterfront's wider
  glow; A/B with SKATE3_SKATE2_ENV=0; University unchanged (no SKATE2_ lines, picture as before).

## 3g. The Graphics Overhaul's Dynamic Lighting on San Vanelona (2026-12-03, branch lighting-fixes; user: "dynamic lighting on skate 1 and
2 map have weird lighting issues", an Old Town street with long dark streaks across the road)

- Cause: Dynamic Lighting (map.frag host_dynamic, rule 0 = the baked shadow) derives each pixel's sun shadow and sky occlusion from its
  baked lightmap, read as raw rgb (Skate 3's lightmap is a colour). Skate 2's lightmap texture is four grey lightmaps (section 3), so the
  rgb luminance (0.21 R + 0.72 G + 0.07 B) was mostly the G channel's surface whatever the material's own channel: other surfaces'
  shadows on the road, smudges on sunlit walls. The same for Skate 1 (SKATE1_WORLD.md 4b).
- Fix: a FLAG_SKATE2_LIGHTMAP material gives Dynamic Lighting the light the stand-in decoded for it (selected^2 x chroma x 4.5; Skate 1:
  the ramp), times `host_foreign_baked_scale` k = 0.45 / the game's sunlit ground, so host_dynamic_light's split (open shade 0.12,
  sunlit 0.12 + 0.33 N.L) reads it as Skate 3's; the live light is divided by k again (`shadowed / baked_scale_live`), so Dynamic
  Lighting keeps the game's brightness: San Vanelona draws at world exposure 1, where University's world multiplies Dynamic Lighting's
  light by 2.5, and its lightmaps are brighter than Skate 3's (Skate 2's sunlit road 1.35 vs Skate 3's 0.45).
- Calibration (HOST, PROVISIONAL; 2026-12-03, the baked value read in the lit path of a debug build, hidden runs): Skate 2 Old Town road
  in the sun 1.35 (p20..p80 1.31..1.37: the selected grey saturates), a tree's shadow on the pavement 0.08 -> k = 0.33. Skate 1: 0.7
  (SKATE1_WORLD.md 4b). Note: `--map-view lightmap` shows the lightmap without the composite's 1.41 gain, so it reads half these values.
  Both games' bakes shade far deeper than Skate 3's (shade / sun 0.06 Skate 2, 0.2 Skate 1, against 0.27): a single k keeps the sun /
  shade split and the game's sunlit brightness; the shade comes out a little lighter than the game's.
- On the programs (2026-12-20, branch `lights-perf`; user: "skate 2 ... rendering is like so much worse after the shader
  rewrite"): Dynamic Lighting whitens a program's lightmap (bank word 33, so selected = 1) and scales its exposure by the live
  light, but the chromaticity map still multiplied in: the baked light's colour and level under any sky, the shade's blue.
  The spawn's ground drew 65 / 77 / 98 (mean R / G / B) where the path before the programs drew 66 / 66 / 65. The programs'
  chromaticity fetch (tools/generate_world_shader.py bridge `s2chroma`, map.frag s3_world_s2chroma_grad / _lod) now reads
  1 / 4.5 while Dynamic Lighting lights the pixel, so selected^2 x chroma x 4.5 = 1 and the live light alone lights it: 72 / 72 /
  73. With Dynamic Lighting off nothing changes. Left as the programs draw it: their highlights and reflections (the building
  a little bluer than before the rewrite, the paving's pattern stronger).

## 4. Online (RECOVERED rules; see notes s2world-challenges.md)

- Skate 2's online list = its challenge bank (Skate 2 db.big ChallengeCore): every LEAF `challenges` collection whose GlobalData
  has Online true, an online ChallengeType (9 OTS -> net 0, 4 S.K.A.T.E. -> 5, 19 Death Race -> 6, 31 Hall of Meat -> 7, 22 free
  skate -> 8, also 8 / 15 / 32 / 12) and a Location (Rust catalog.rs online_challenges). Wire key = the collection key =
  StringHash64(name). No protocol field names a world: the key says where the game is. The server never checks a key; a client's
  `Content` list filters what it is offered.
- `missions::skate2_own_online_games` lists them; `tools/deck_viewer/skate2_online_places.hpp` keeps those whose Location is in
  BAM_Sim.loc, with the transform.
- `online_play::districts` has a fourth district `sanvanelona` with Skate 2's 17 free skates (freeskate_training left out: its
  locator is only in the training world); `district_available` keeps it out of Content / listings / travel without the world.
- Skate 2's own S.K.A.T.E., Own the Spot and Hall of Meat (Death Race only with `--online-skate2 ...race`) join the online list
  as `ChallengeInfo{map "sanvanelona", skate2_own}` with the retail key: the Rust port's players meet them.
- The Online Challenge Map has a "Skate 2" tab (last): Freeskate, then a category a type, rows by area (the location's
  Category), titles from Skate 2's own English strings (miscboot.big LANGUAGE_English_Global_skate2ng.BIN, the localizer's last
  fallback). Picks use the other tabs' rows (`online:free:<name>`, `online:<name>`), so Join Public Game / Create Private Game /
  Move to Challenge / the session list work as for Skate 3's places; travel goes to SanVanelona.skate; an arrival is placed at
  the place's BAM_Sim.loc transform (+1.2 m per slot, as Skate 3's).
- Rounds: `missions::build_skate2_own_challenge` (the challenge's own records and States, no graft; the check_players fixes only:
  the Rust port's SKATE3 wrappers apply to Skate 3 spots alone, runtime.rs skate3_handler) and `online_challenge::Host::
  load_skate2_own` (trigger volumes and locators of Skate 2's missions.big hulls via load_mission_spatial_index over the Skate 2
  content folder, then globallocators.big, then BAM_Sim.loc). Skate 2's Own the Spot (type 9) takes the Spot Battle rules here
  (no multiplier, 4 s bail limit).
- **Scenes at San Vanelona's own spots (FIX 2026-11-23, Community Edition; user: "online on this skate 2 maps challenges just dont
  work, work fine on skate 3 challenges").** The Rust port plays the script's scene at its own spots whatever it is (natives.rs
  nis_enter_using_definition: `is_skate2_scene_at_skate3_spot` is false away from a Skate 3 spot, so every non-empty scene goes
  to RunNisDefinition) and its round waits for the presentation leader's end of it. This port counted only the Skate 3 camera
  scenes Skate 2 lacks (the rule for Skate 3 spots), so it ended a San Vanelona intro (ownspot_..._intro) at once: with this port
  leading, the Rust game never left `nis_flythrough`; with the Rust game leading, this port ran ahead of the round. Now a
  `skate2_own` round counts any scene of Skate 2's own directory (`online_scenes::Playable::own_length`, its length from Skate 2's
  scene_000.bin) and waits for the leader like a Skate 3 spot's scene. Port <-> port rounds never showed it: both skipped alike.

## 5. Runs (2026-11-17, hidden, local Rust server 127.0.0.1:32190, PNGs looked at)

- San Vanelona offline: loads, the skater lands on the Waterfront start and skates (kickflips, landings, surfaces vote smooth /
  rough / stairs); before / after the lightmap change (red-green-purple city -> Skate 2's colours).
- Two port clients: online free skate at freeskate_waterfront (both see each other, the lobby board); Skate 2's own S.K.A.T.E.
  ol_skate_01_ot_plazastairs (Skate 2's own script, 557 hull groups / 2,438 trigger volumes from Skate 2's missions.big, turns, "Set
  the trick" / "Did not Trick over Stairs" x18 each with scripted flat-ground kickflips); Skate 2's own Own the Spot
  f_1a_02_ots_wf01_artstructure_ol with the second client starting in University and joining from the session list (travel to San
  Vanelona, arrival at the spot, "Round 1" .. "Round 3", "Spot Owned!", the score bar, the Session Spot board).
- The Online Challenge Map's Skate 2 tab (2026-12-04: moved into the New San Van parts of Freeskate Locations and each Versus type,
  research/ONLINE.md "Online Challenge Map: retail's look") (menu inputs pause > right > select > tab x3): Freeskate (17), Spot Battle (33), Hall Of Meat
  Battle (20), S.K.A.T.E. (10).

## 6. Not done / not verified

- Against the real Skate 2 Rust GAME (2026-11-23, after the scene fix; local server built as the release, the user's dev build of the
  Rust game as a hidden peer): Skate 2's own Own the Spot f_1a_02_ots_wf01_artstructure_ol with this port hosting ran to the end on
  both: the intro ended at round tick 443 here / 444 there, challenge_finished at 13684 / 13685 (the Rust graph numbers its ticks
  from 1), turns switched on both. Not compared state by state beyond that (cmp_states.py of the online session is the way).
  Before the fix the Rust game stayed in nis_flythrough for the whole round.
- Look: Skate 2 materials draw on map.frag's stand-in (no normal maps, specular, detail, reflections; terrain's two layers, overlay and
  normal-map relief since 2026-11-29, 3d); Skate 2's WorldPainter
  exposure / bloom layers and its PostFX auto exposure are not run (exposure is Skate 2's default 1; the colour cube, the sun, the fog
  and the sky are Skate 2's per area since 2026-11-29, 3c / 3e / 3f); the Challenge Map's background map image is a Skate 3 district's, and its rows have no map
  icons / offsets for San Vanelona; no living world (pedestrians, cars, DMOs of BAM: no dmo_banks list for this world); Skate 2's
  ambience / music for the world are not played.
- Dynamic hulls: only the unlocked free-roam set, always resident (no locked states, no career hulls such as pool water or skate
  stoppers, no distance loading). Teleports do not fade or wait for the destination's streaming beyond the texture stream's own
  blocking load.
- Rounds not run: Hall of Meat and Death Race at Skate 2 spots, a scored S.K.A.T.E. letter (the scripted tricks never went over the
  stairs), three or more players, a round's end screens. Best Trick, Jam and Skate 2's own 1-Up graph are not offered (the port's
  runner does not cover contest_* or 1up_online).
- Skate 2 career-flagged challenges (t_*, c_*, m_* with Online set) are listed as the Rust port lists them; whether retail Skate 2
  hid them is unknown. freeskate_training (training facility world) and the worldmisc.big training worlds are not loaded.
- The disc image is not read in place: the world comes from the extracted `skate 2 data` folder (its content\worldbam.big). An
  XDVDFS reader (Rust disc.rs layout: sector 32 volume descriptor, partitions 0 / 0x18300000 / 0x0FD90000 / 0x02080000) would let
  `skate 2 pc\Skate_2\Skate_2.iso` serve the same files.
- Spawn per player slot: DONE 2026-11-27: the arrival takes the global locator's spawn point for the slot (else the place's transform +
  1.2 m a slot), the round's teleports and sync points the locator's spawn points (ONLINE.md "Spawn points and Skate 2 intros").
- San Vanelona intros are shown since 2026-11-27 (Skate 2's scene.big; ONLINE.md).
- Memory: ~5 GB working set in San Vanelona (12 M vertices resident); no cell residency for geometry (the whole city stays loaded).

## 7. Skate 2's DLC worlds and challenges (2026-12-09, branch online-sync)

User: "the skate 2 dlc maps and challenges dont show up in party play or online". HOST where marked; the data rules follow the
Rust port (crates/skate2-core/src/dlc/dlc.rs, challenge/attrib_db.rs, session/selected_location_manager.rs, online/catalog.rs).

- **The packs** (verified on this PC): `<Skate 2 data>/../dlc/<hash>/*.big` (BIGF, extracted). A player's own packs are where the
  launcher copies them, `gamedata/skate2/DLC/<hash>`: Xbox 360 STFS packages, not folders (2026-12-10, user: "the skate 2 dlcs
  challenges still don't show up in party play/online" - the build read only the extracted layout, and a Skate 2 disc image has
  no dlc folder beside its data). The deck viewer sets SKATE2_DLC to `<--config's folder>/skate2/DLC`; `skate2_dlc_packs` looks
  there first, mounts each package (game_volume mount_container, as Skate 3's DLC) and lists the .big files inside. San Van Classic Pack `skate1_classic_xbox2.big` (worlds DLC_Community_Center, DLC_School, DLC_Parkade),
  `rob_fantasy_plaza_xbox2.big` (DLC_Rob_Fantasy_Plaza), `maloof_money_cup_xbox2.big` (DLC_MaloofMoneyCup); timeismoney / throwback /
  filmpack hold only unlocks or a movie. Each world pack: vault `data/db/dlc_*.vlt + .bin` (stored), world stream
  `data/content/world/stream/<W>/` (the ordinary cPres_/cSim_ cells and _Pres/_Sim/_Tex tables), `<W>_Sim.loc` (none for Maloof),
  global locators `data/content/global_locators/<first 12 letters of W>_[0x...].loc/.rx2`, mission folders
  `data/content/missions/<challenge>`, English strings `data/fe/languages/english/LANGUAGE_English_<pack>_skate2ng-dlc_<pack>.BIN`.
- **Worlds** (assets/skate2_world.hpp `skate2_dlc_packs` / `skate2_dlc_worlds` / `find_skate2_dlc_world`): a DLC world's map stem
  is its stream name; the viewer's stream finder reads it from its pack with Skate 2's data (`DistrictStream::skate2_dlc`): no city
  hulls, no proxy (the city's worldproxy.big is San Vanelona's), Skate 2's sky and water, start `skate2_dlc_world_start` (its
  freeskate_online_* location, else its first; Maloof: the converter's geometric spawn). WorldDirectory rows "skate2_<w>" (HOST
  titles = the packs' free skate titles: Community Center, Oliver Elementary, The Parkade, Rob Dyrdek's Fantasy Plaza, Maloof Money Cup).
- **Challenges**: Skate2Database reads every pack vault after the base game's (`dlc_vaults()`: 3). skate2_online_places.hpp: a game's
  location is looked up in the city's BAM_Sim.loc, then each DLC world's Sim.loc, then the packs' global locators (`Place::world`:
  the DLC world's stream, `area` its title). 36 places in the 5 worlds: per world 5 Spot Battles (net 0), a Hall of Meat (7), a free
  skate (8), School's S.K.A.T.E. (5), jams / best tricks (3 / 2: not online types here). Keys: the collection keys, as the Rust port's.
- **Online**: main.cpp gives a DLC game the map `<w>` (lower case), registers each world's free skate place as a district
  (online_play.hpp `set_skate2_dlc_free_skates`, with its "All of <title>" whole-map place), `world_of` maps the stem back to the
  stream (travel); the arrival takes the global locator's spawn (Catalog::spawn). The map: Freeskate Locations gets a row a DLC world
  (All of ..., its free skate) after New San Van; each Versus type a part a DLC world after New San Van (Game filter: Skate 2).
- **Party Play**: append_locations' rows take the place's world (world_title "<title> (Skate 2 DLC)"), the map's Kind::skate2 covers
  DLC worlds (a part a world); `spatial()` reads the packs' mission folders, global locators and the DLC worlds' Sim.loc;
  the host's challenge world is the game's. Mission sets: `skate2_set_groups` takes the loaded world's places, the hull and DMO
  readers search the packs after missions.big. The packs' English strings join the localizer (pause_menu_host.hpp).
- Checked (hidden runs): DLC_Community_Center loads and draws (start freeskate_online_DLC_communitycenter, 182 locations; picture
  looked at), DLC_MaloofMoneyCup (geometric start); "36 in 5 DLC worlds, 3 DLC vaults"; "88 of Skate 2's own online challenges (25 in
  its DLC worlds, 5 DLC worlds with free skates)"; titles from the packs ("Poolside Kill", "Hubba Hideout", "Elementary S.K.A.T.E."
  ...); the online map's Freeskate rows (Community Center (2) ... School (2)) and the Party Play map's DLC parts (screenshots); Party
  Play "Poolside Kill" on Community Center: Skate 2 type 9, 3 rounds, 30 s, teleport to its spot, countdown, ready screen; online:
  SKATE3_TEST_TELEPORT online:f_1x_41_ots_comm_pool_ol@1 from University: travelled to DLC_Community_Center, server "type 0
  challenge cb1b544129f3a3f9", arrival at global locator f_1x_41_ots_comm_locator1. ctest 255/255.
- NOT RUN: a whole online DLC round with two players, against a Rust port player with the pack, by hand. NOT DONE: each DLC world's
  own sky / lighting (the city's are used), Maloof's real start (its locators are only in the global locator .rx2), jams and best
  tricks (net types this port does not play online).
- 2026-12-12 (user: "skate 2 dlcs dont show up in the normal challenge map"): the Challenge Map's Locations tab lists each DLC world
  as an entry of its own after New San Van (main.cpp, where New San Van's entry is made): its free skate spots, then its challenges'
  spots (skate2_places::catalog, one row a location, titled by the place: "Fantasy Jam", "Roof Diving" ...), else the world's start
  (freeskate_online_*); row ids fe:skate2_dlc_*, sections "Free Skate" / "Challenges" (HOST). Checked: "SKATE2_DLC 36 teleports in 5
  Locations entries"; screenshot of the tab (Oliver Elementary (9), The Parkade (8), Rob Dyrdek's Fantasy Plaza's list). Skate 2's
  challenges themselves are still not in the Active / Completed tabs (those list Skate 3 missions only).
