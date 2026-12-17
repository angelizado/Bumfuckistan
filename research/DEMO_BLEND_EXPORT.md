# Demo to .blend export (2026-12-17, branch demo-blend-export)

The user (2026-12-17): "start research for making it demos can be exported to .blend file where all the camera settings
transfer and the rendered mesh, use the frustum culling to know what meshes to transfer into the blend file, copy the hdri
and lighting setup too and all the player animations including what the shader deforms the the mesh with, as blender doesnt
support vertex shader so you gotta like bake the position data of the vertex shader into the actual vertexts".

Researched, then the first version built the same day on the user's "Start building" (section 0). Code read on CE main a72e2125. The four reading notes, with more line references, are in the
shared notes folder (`side-session-notes/local_21432801-.../demo-blend-{camera,meshes,lighting,animation}.md`). Paths below are
relative to the repository; `main.cpp` is `tools/deck_viewer/main.cpp`.

## 0. Built: `--export-blend` (first version, 2026-12-17)

```
skate 3.exe -demo-play clip.s3demo --export-blend "D:\some\folder" [--render 1920x1080] [-fps 30] [--render-take take.txt]
```

The demo renders as Render Video does (the video goes beside the demo, or to `-o`), and at its end the folder gets the export and
`<demo name>.blend`, assembled by Blender in the background. Keep the folder together: the .blend reads the skater's cache and the
textures from it (relative paths). Blender is found as for custom maps (config.ini `blender`, `--blender`, Program Files, PATH, Steam).
The user's five questions were answered with the recommended choices (game look, a baked vertex cache, the far world in its own
collection, the best textures the clip loaded, the command line first).

**In the .blend:**
- `Game camera`: a key on every video frame (location, rotation with roll, vertical field of view as lens, near plane), the scene's
  fps, frame range and size the video's.
- `World`: every map triangle the renderer's own view cull drew in any frame of the clip (`VulkanRenderer::mark_drawn_world` after
  `cull_clusters`), one object per retail model (HOST blocks: per 100 m cell). `World (far)`: the proxy (low-detail) clusters that
  were drawn. `Sky`: the dome, with a Copy Location to the camera (map.vert centres it on the eye).
- Materials: each game's own light, as emission (the world is lit by its lightmaps, not by lamps; map.frag's formulas), alpha test
  and blend, back faces culled where TU3 culls them. Textures: the highest-resolution copy the clip streamed in, else the copy the
  load kept (decoded from the game's BC data to PNG); a texture's alpha is a separate channel (it is often a gloss mask).
  - Skate 3: colour x lightmap (second UV set "Lightmap") x `S3 World Light` (0.70) x `S3 Exposure`, through `S3 Tone`.
  - Skate 2: colour x the lightmap channel^2 x the chromaticity texture x 4.5 x `S3 World Light` (1.25) x `S3 Exposure`, then
    `S3 Skate 2 Fog` (the fog at the camera, keyed every frame), through `S3 Tone`. Its sky: (gradient + clouds - 0.5)^2 x 1.6 x
    the exposure, toned (the sun's glow table left out).
  - Skate 1 (no tone curve: its programs write screen values): the colour x the 32-texel ramp at the lightmap channel x the ramp's
    alpha x 4, mixed toward its fog (0.713, 0.767, 0.897) by min(((d - 70) x 0.001)^0.7, 0.45), x the exposure. Its sky: the
    picture x the exposure.
  - `S3 Tone` = the game's curve: the screen shows sqrt(2t - t^2), t = min(light, 1) (map.frag tone_out x the post pass's 1.41).
    `S3 Exposure` = the world's exposure of every video frame (FrameParams::world_exposure x user_exposure, keyed): University a
    fixed 2.5, Skate 2 and Skate 1 meter theirs (seen: 1.0 .. 1.98 and 1.0 .. 1.31).
- `Skater`: the board and the character as the game skinned them every frame (CPU skinning, cloth / hair / ropes included): the
  first frame's mesh (smooth shaded) plus a Mesh Cache modifier on `skater.pc2`. Shaded by `S3 Character Shading`, the game's
  character lighting (map.frag's native character programs: Lambert from the sun (1, 0.95, 0.9) + the sky's SH ambient 0.3 + 0.2
  up + 0.3 along the game's +z, x the clothes' colour x 3 (the scene exposure 2.5 x the cloth's 1.2), through `S3 Tone`). Matte (the
  game's cloth sheen is faint; the user: "it looks shiny try and make bsdf setup look like skate 3s"). The sun's direction is a
  vector in the group; Blender's lamps do not change it.
- `Sun` along the game's sun (`world_sun()`), colour (1, 0.95, 0.86), for anything added in Blender; colour management Standard.

**Not yet** (first version): other skaters, pedestrians and traffic (follow-up: their joints are recorded, an armature keeps the
files small; a vertex cache per actor would be ~60 MB each for 20 s), dropped props, tree sway, UV scroll, glare cards (still in the
.blend), lens effects (fisheye, Cameraman, depth of field), weather, bloom / glare, Skate 3's fog (its world programs run none),
Skate 2's sun glow in the sky and its ground detail maps, the skater's shadow on the ground, the clothes' CAS colour tints and
normal maps. (The user, 2026-12-17: "dont worry about other skaters".)

**The Replay Editor's Export to Blender** (the user: "Add the button", 2026-12-17): a row after Render Video in a demo's editor menu
(`EditorModel::export_blend`, editor_screen.cpp). It runs Render Video's job (main.cpp `g_render_video_asked` with
`g_render_to_blend`: the take's trim and cameras, `g_render_choice`'s size and rate) in the headless copy with `--export-blend
<videos>\..\blender\<video name>`; the cover says "Exporting to Blender", then "Blender is building the scene" while Blender runs;
its message: "Blender scene saved: <name>.blend (in blender\<name>)", or the video kept and why the scene was not made; a cancel
removes the folder too. Test hook: `SKATE3_TEST_DEMO_RENDER="WxH,FPS,FROM,TO"` with `SKATE3_TEST_DEMO_RENDER_BLEND=1`.

**Code:** `viewer/src/blend_export.cpp` + `viewer/include/skate3/viewer/blend_export.hpp` (the recorder and the file writers),
`DebugViewer::blend_export_frame` / `finish_blend_export` and the keep points in `viewer/src/debug_viewer.cpp` (world and player at
load and at a whole re-upload; the drawn camera in `frame()`; the streamed high textures), `VulkanRenderer::mark_drawn_world`,
main.cpp `--export-blend` (the video sink calls `blend_export_frame` after each video frame; the render's end calls
`finish_blend_export`; an export failure keeps the video), `tools/blender/demo_blend/assemble_demo.py` (built into the exe by
viewer/CMakeLists.txt like the custom-map exporter; it also runs alone: `blender -b --factory-startup --python assemble_demo.py --
DIR NAME`). Test: ctest `blend_export_tests` (PC2 and mesh files, the axes, the camera basis, the embedded script).

**Checked:**
- `skate3_blend_export_tests`: 9 checks pass. The assembler on a hand-made folder: Blender 5.2.0 and 4.2.23.
- A hidden render of `University-20261124-184905.s3demo` (a 21.8 s clip, recorded on an older build: it plays, not verified) at
  640x360, 30 fps: 655 frames, 43-64 s for the whole run (load, 6 s of render, the export and Blender). Blender: 219 objects, 259,814 triangles, 1,415 materials, 618 images, 655 camera
  keys; its self-check: the skater's frame 1 equals its cache (largest difference 0).
- Frames 100, 300 and 500 rendered from the .blend (EEVEE) beside the same frames of the game's video: the same framing, buildings,
  bushes and ground; the world's average brightness (top 200 rows) 190 / 91 / 146 against the game's 185 / 91 / 148 (with the
  tone curve and exposure 0.70 x 2.5). The skater moves and poses as in the game, textured, a little darker and without the
  CAS colour tints; the deck's graphic can differ (the board's banks pick it in the game). Missing beside him: the other people, his
  shadow, the HUD (never exported). Picture: shared notes `demo-blend-game-vs-blender.png`.
- Skate 1 and Skate 2 (the user: "also test skate 1 and 2 very important"): a 15 s scripted demo recorded on each
  (`SanVanelonaSkate1.skate` from the user's Skate 1 disc image, `SanVanelona.skate`), exported at 640x360, 30 fps. Skate 2: 425 k of
  8.33 M triangles in 176 objects, 589 textures; Skate 1: 392 k of 5.09 M in 2,954 objects (Skate 1's models are small), 451
  textures. Frames 60 / 230 / 400 beside the game's (top 200 rows): Skate 2 98 / 101 / 112 against 106 / 108 / 119 at a world
  light of 1.1 (now 1.25); Skate 1 148 / 104 / 122 against 157 / 114 / 122; the skater as in game in both. The first pass had
  Skate 2 at 70 / 75 / 80 (only the lightmap channel, no chromaticity) with a sunset sky, Skate 1 brown and without its haze.
  Picture: shared notes `demo-blend-skate1-skate2.png`.
- The skater after the character shading: University frames show the plaid shirt, grey jeans, white shoes and red cap at the
  game's brightness (they were dark green-grey with a plastic sheen under Principled + emission).
- NOT checked: DLC maps, a keyed Replay Editor camera (`--render-take`), Cycles, other PCs. The game's own video differs a little
  between two renders of one Skate 1 / 2 demo (Skate 1 frame 60: 126 and 157), so the brightness numbers are a guide, not a target.

**Measured size** (that clip): 260 k of University's 1.80 M map triangles drawn (14 %), 353 k vertices in 14 MB of mesh files;
618 textures in 207 MB of PNG (uncompressed: the game's own PNG writer); the skater 9,334 vertices = 70 MB of cache for 655 frames
(~110 KB a frame); a 12 MB .blend. About 300 MB in all for 22 s at 30 fps.

## The answer in short

- **The export is a third kind of headless demo render.** Render Video already re-runs a demo frame by frame at a fixed video
  clock, with the camera (the game's or the editor's keyed one), the world's detail following that camera, and the skater
  posed between ticks. An export does the same run, and at every frame records what was drawn instead of (or beside) the
  picture. Then the game runs Blender in the background, as it already does for custom maps, to assemble the `.blend`.
- **Almost nothing needs a vertex shader bake.** The skater, the board, cloth, hair, ropes and every other skater are skinned on
  the CPU (`renderer/src/visual_map.cpp:429,477`, `viewer/src/debug_viewer.cpp:4353-4380`). The final vertex positions of each
  frame already exist in memory, cloth included. Only five things move in a vertex shader (`renderer/shaders/map.vert`): tree
  sway, UV scroll, Skate 1 / 2 glare cards, the sky dome and a constant ocean lift. Section 5 lists each and its bake.
- **Blender side proven in a probe.** Blender 5.2 rebuilt a mesh from raw arrays with both UV sets and a lightmap material.
  A per-frame vertex cache (PC2, the "baked vertex positions") played back on it with zero error, and a camera stayed keyed per
  frame across save and reopen (scratchpad `probe/assemble_probe.py`). No game-side probe was run: the user's game was running,
  and it needs a build of this worktree.
- **The look will be close, not identical.** Every world material runs its game's own translated retail program now
  (research/SHADER_LEAN.md); those are pixel programs Blender cannot run. The export gives Blender the textures, both UV sets and
  the lightmap, and a node tree that approximates them (section 3).

## 1. Camera, every frame

**What the game has** (`renderer/include/skate3/render/camera.hpp:39`): `FreeFlyCamera` = position, yaw, pitch, roll (radians),
`fov_y` (vertical, radians), `near_plane` (0.05 for the game camera, 0.1 for editor cameras). The projection is reverse-Z with
an infinite far plane (`renderer/src/camera.cpp`); aspect = the render's width / height. No TAA, no jitter; supersampling
(`--render-supersample`) renders larger and averages down, so the projection is unchanged.

**Where the drawn camera is known**: `DebugViewer::Impl::frame()` at `viewer/src/debug_viewer.cpp:4103-4104`, where `params.
view_projection` and `params.camera_position` are filled. That is after every override (game camera main.cpp:22090, Advanced
Editor edit main.cpp:24397, normal editor take main.cpp:24419, wall avoidance, shake, roll), so it is the camera that was
really drawn. One callback there is the hook for the whole export (sections 2 and 4 use the same frame).

**Game camera vs keyed camera**: a plain playback re-runs the game camera; Render Video passes the editor's keys as
`--render-take` / `--render-edit` (main.cpp:3645). Both end in the same `FreeFlyCamera` above. Export one Blender key per
frame of the final camera, not the editor's keys: the keys are relative to the skater, and shake and wall avoidance are only
in the result.

**Frame clock**: `set_offline_render(1 / (fps x renders))` (main.cpp:16807, debug_viewer.cpp:5622) fixes each frame's time;
the frame shows clip time `(demo_tick - 1 + alpha - clip_first) / 60` (main.cpp:24413). The Blender scene runs at the export's
fps, frame n = video frame n.

**To Blender**: game (x, y, z) -> Blender (x, -z, y) (research/CUSTOM_MAPS.md "Coordinates and units", the cosmetic kit's
`kit.py:23`). Camera basis: right = forward x Y, up rotated by roll about forward (`camera.cpp`); Blender's camera looks down its
local -Z with +Y up, so the rotation is the matrix (right, up, -forward) converted with the same axis change. `sensor_fit =
VERTICAL`, `angle_y = fov_y` (keyed through `lens`; the probe checked this), `clip_start = near_plane`, `clip_end` 10000 (the
game has none). Resolution = the export's width x height.

**Lens effects**:

| Effect | Where | In Blender |
| --- | --- | --- |
| Editor lens under 24 mm: fisheye blend `a = clamp((24 - lens) / 14, 0, 1)` (`editor_host.hpp:~97-100`; Advanced Editor `Look.fisheye`, `camera_rig.hpp:47-55`) | the camera's `fov_y` is widened and `replay_fx` bends the picture back | `a = 1`: Cycles panoramic fisheye equidistant with the lens's real angle (`lens_half x 2`). `0 < a < 1` has no Blender lens: export the rectilinear camera and say so |
| Cameraman (Game Settings) | retail `fisheye.frag`: a fixed warp + vignette after the render, 16:9 hard-coded | none: a post step, not a lens. Skip (or a compositor Lens Distortion as a stand-in) |
| Depth of field (Graphics Overhaul, HOST) | focus = camera to the skater's box centre, or a fixed distance (`debug_viewer.cpp:4509-4521`, `vk_renderer.cpp:6447-6458`) | `dof.use_dof`, `focus_distance` keyed per frame; f-stop to taste (the game has a blur size, not an aperture) |
| Shake, roll | already in the final camera | nothing extra |
| Motion blur | screen-space post from the previous tick's camera; Render Video's `FrameBlender` sub-frames | Blender motion blur, shutter = exposures / renders of a frame |
| Replay Look / colour channels, letterbox | post grade (`fx.hpp`, `studio_play.hpp:165`) | skip; letterbox = a render border |

## 2. The rendered meshes (the frustum cull)

**The world is one merged mesh in world space** (no instances). `VisualMapData::vertices` + `opaque_indices` / `blend_indices` /
`hair_indices` (`renderer/include/skate3/render/visual_map.hpp:127`), vertices `assets::SkateVertex` (56 B, full floats:
position, normal, uv, lightmap_uv (sample as `abs`), one-based material id, decal_uv, int8 tangent frame;
`assets/include/skate3/assets/skate_map.hpp:144`). No vertex colours exist.

**The cull**: each frame `cull_clusters(...)` fills `map_opaque_visible` and `map_blend_visible` (`renderer/src/vk_renderer.cpp:
10348`, `:10417`) with index ranges of clusters that pass the model box, cluster box, anti-frustum and residency tests
(`renderer/src/visibility.cpp`). `sort_world_nearest_first` (`:836`, called at `:10349`) only reorders them. A cluster (one mesh
island, or a block of at most 256 triangles / 32 m of one material) keeps its index for the whole load; `DrawCluster::group` is
its retail model. **The export ORs a bitset per cluster each frame** right after those two calls; at the end, the union is
written once, grouped by model (one Blender object per retail model, named from `District::sources`).

**Detail levels**: full detail in the 5 x 5 block of 100 m cells round the stream focus, the proxy world (9 % of University's
triangles) beyond (research/RENDER_CULL_LOD.md 1.6). In a render the focus follows the render camera (research/DEMO_FILES.md
"A render's world detail follows its camera"), so a moving camera draws full and proxy clusters at different frames. Plan:
both go out, the proxy ones in their own collection ("World, far").

**Not part of the union**: Performance Mode's 300 m cut (the export runs with it off), reflection and water-reflection culls
(`:10360-10401`), the world shadow casters (`fit_world_shadow`, culled to the shadow box, not the view). The sky is never culled
(section 3).

**Catch: the CPU copy is freed after upload** (`viewer/src/debug_viewer.cpp:3504`: `textures.clear(); visual_data={};
skate.reset()`). An export run must keep it (a flag on that line).

**Materials** (`VisualMaterial`, `visual_map.hpp:23`; `SkateMaterial`, `skate_map.hpp:59`): albedo, lightmap, normal, specular,
decal, environment texture ids, alpha mode (opaque / test with cutoff / blend), family, the Attribulator name. Back faces: TU3
culls them for every world material except tree.default, animated.*, trafficlight, environmentpark.alphatest, glare and godray
(research/CULLING.md 2): `use_backface_culling` per material by that list.

**Textures**: `SkateMap::textures`; `rgba` is often empty and the original BC data kept, so decode with
`decode_texture_level(tex, level, face)` (`xenos_texture.hpp:68`) and write PNG (`renderer/src/png_writer.cpp`). Rows are stored
bottom-up and the UVs match that, as in the custom-map S3CM contract, so no flip (INFERRED: check on one view). Resident far
textures are the low Pres copies; the high Tex copies stream in only near the focus (`world_textures->set_focus`,
`debug_viewer.cpp:3460`). Question 4 below.

**Size of a typical clip (University)**: MEASURED: the map is 1.65 M triangles in 13,230 islands / 479 models (+148 k proxy);
one frame at the spawn draws 138 k triangles after culling (RENDER_CULL_LOD.md); University's textures are 96 MB as stored,
220 MB as RGBA. ESTIMATED for a 20-30 s clip with a moving camera: 150-500 k unique triangles (10-30 % of the map), 10-35 MB
of geometry, 300-900 textures = 30-100 MB as the game holds them now (15-45 % of the 220 MB), several times that with the
high-resolution copies (question 4). The skater's vertex cache adds ~180 KB a frame (section 4): 30 s at 60 fps ~ 330 MB, at
30 fps ~ 165 MB. So a 30 s clip is roughly 0.2-0.8 GB of files beside a small .blend. The exporter prints the real counts (step 2).

## 3. Sky, HDRI and lighting

- **Lighting is baked.** The world is lit by its lightmaps (second UV set, the material's lightmap texture, stored squared);
  the baked sun, shadows and occlusion are in them. There are no authored world lights (docs/rendering/VISUAL_ASSETS.md).
- **Sun**: a direction only (`render_locations.sun_position`, University (-0.95, 1.15, 0.5); per frame `world_sun()`,
  `debug_viewer.cpp:1499`; Skate 2 / 1 their own). Dynamic things (skater, board, props) use it plus a 9-term SH ambient
  (`assets/src/cas_part_material.cpp:410-436`), and the HOST fallback sun colour (1.0, 0.95, 0.86) (`map.frag:1548-1550`).
- **Sky**: not a cube and not an HDRI. Skate 3: a 230-vertex dome with a panorama texture and a sun-gradient texture from
  `miscload.big` (`viewer/src/retail_world.cpp:145-171`), centred on the camera each frame (`map.vert:192-194`). Skate 2: its
  own dome, gradient, sun table and clouds, blended per area. Skate 1: the dome times a sun term. No time of day in Skate 3.
  The Graphics Overhaul's custom sky (HOST) is an equirect .hdr / .exr already (research/modding/SKY_FILES.md).
- **Fog**: off in Skate 3's world programs; Skate 2 per area (near / far / power / colour, research/SKATE2_WORLD.md); Skate 1 up
  to 45 %. The HOST fog of the Graphics Overhaul is the player's config.
- **Exposure and tone**: Skate 3 fixed (`world_exposure` 2.5 x 2^`exposure_ev`); Skate 2 / 1 adaptive (meters in
  research/SHADER_LEAN.md 11 and 21). The tone curve `tone_out` (`map.frag:559`) maps squared-space light to the screen; bloom
  adds after it (`bloom.frag`).
- **Weather** (HOST): rain, snow, wetness, lightning run on the replay's tick clock, but the weather kind is not saved in a demo
  (research/modding/WEATHER.md). Export: skip, or record the PC's current setting as a note in the scene.

**Rebuild in Blender** (the closest look; question 1):
- World materials: Emission = (albedo x lightmap)^2 x exposure (the squared space the game lights in), Blender's lights off for
  them, exactly as the game ignores lights on lightmapped surfaces. Normal map on UV0, alpha by the alpha mode, back faces by
  the CULLING.md list. Skate 2 and Skate 1 lightmaps are channel-packed (a dot with `monoLightmap_Dot`, then a lightmap LUT;
  SHADER_LEAN.md 10, 18-19): one node group per game.
- Sky: the dome mesh with an emission material (panorama x sun gradient), a Copy Location constraint to the camera. For an
  HDRI: Blender renders that dome once with a Cycles equirectangular camera at its centre into an .exr and uses it as the
  World's Environment Texture (lighting the skater and reflections). No sky code is needed in the game for that.
- A sun lamp along the sun direction, colour (1, 0.95, 0.86): it lights the skater, board and props; emission surfaces ignore
  it, as the game's lightmapped world ignores its sun. The skater's shadow on the ground (the game's cascade shadow) then
  needs a Cycles shadow catcher pass: later.
- Colour management: View Transform Standard, Look None (the game's picture is display-referred). The exact tone curve can be a
  compositor node group (`tone_out` is a per-channel formula); bloom = a compositor Glare (Bloom, threshold ~0.4).
- Skate 2 / 1: fog as a World volume or mist with the area's values at the camera; exposure keyed per frame from the meter.

## 4. Animation

| Thing | How it moves | What the export writes |
| --- | --- | --- |
| Skater body | CPU linear blend skinning, 4 influences (`skin_character_vertices_range`, `visual_map.cpp:477-567`), then cloth / ROPA / hair / ropes written into the same array (`apply_character_cloth`, `debug_viewer.cpp:4380`). No morph targets: the face is bone-driven | topology once + a PC2 cache of the posed array per frame (exact, cloth included). An armature + action later (question 2): `skater.json` from `assets/tools/cosmetics_tool.cpp:79` and `kit.py import_skater` already build the rig and skin in Blender |
| Board | rigid skin over 7 bodies (`skin_rigid_vertices_range`, `visual_map.cpp:429`), in the same `posed_board` array (board first, then the body; 7,860 corners) | in the same PC2 as the body (one array, one cache), or 7 keyed objects |
| Other skaters, pedestrians, traffic | extra actors, CPU-skinned the same way (`debug_viewer.cpp:4460`, `set_extra_actor_poses`). Cloth on them: not run (research/CLOTH_HAIR.md) | one object + PC2 per actor; visibility keyed for the frames it is shown |
| Dropped / moved props, DMO street props | CPU world-space vertices (`set_dynamic_props`, `update_dynamic_prop_vertices`, `debug_viewer.hpp:417-420`) | one object each: keyed transform if rigid, else PC2 |

Sizes: the skater is ~7,130 vertices at its base (research/PHYSICAL_SKATER.md; more with CAS parts) + 7,860 for the board:
~15 k x 12 B = ~180 KB a frame.

Where the data comes from: the same frame hook, after the skinning (`debug_viewer.cpp:4353-4380` for the player, `:4460` for
actors). A demo's track (F9 / F10 clips, `replay/capture/include/skate3/replay/track.hpp`) stores the camera, the skater's joints,
the hips, the board bodies and the shown actors per tick without a re-run, but no world visibility, props or cloth, so the
export uses the re-run like Render Video does.

## 5. Vertex programs that move vertices (the "bake")

`renderer/shaders/map.vert` is the only world vertex shader that moves geometry; the translated retail programs are pixel
programs. Each moving feature:

| Feature | Game | Moves | Inputs | Follows the camera | Bake |
| --- | --- | --- | --- | --- | --- |
| Tree sway, flag `1<<12` (`map.vert:158-182`, TU3 `treeanimate_defaultVS`, research/TREE_ANIMATION.md) | Skate 3 (148 materials in University) | 3 sines, at most 1.25 cm sideways and 2.5 cm up | time, bank words 0 / 48 / 52, per-vertex weights in `decal_uv` | no | the same formula as a Geometry Nodes group on the scene time (exact, no cache), or the clusters' positions into the world's PC2 |
| UV scroll, flag `1<<11` (`map.vert:106-123`, `scrollincandescent_defaultVS`) | Skate 3 (one count found: 5 materials round Hartley Stadium), Skate 2 (38), Skate 1 tickers | UV only, linear in time | time, bank words 28 / 29 | no | a Mapping node driven by `#frame` (exact) |
| Glare cards (`map.vert:124-151`, `glare.vsh` / `glare_defaultVS`) | Skate 1 (101), Skate 2 (177); none in University | each quad turned to face the camera | camera axes | yes | positions against the demo's camera into a PC2 (exact), or a Track To per card |
| Sky dome, flags `1<<7` / `1<<14` (`map.vert:187-194`) | all | moved with the camera | camera position | yes | Copy Location to the camera (exact) |
| Ocean lift (`map.vert:70`) | Skate 3 | a constant height | frame value | no | baked into the static mesh |

Not moving in the port, so nothing to bake: `vertexanimate` (drawn still, SHADER_LEAN.md 26), water (waves are in the pixel
shader), Skate 1 light cones and traffic lights, flags and banners (drawn still), decal depth pulls (depth only). Host
effects not exported: weather quads, lightning bolts, ribbons / neon (CPU curves; could go out as curves later), shadow casters.

## 6. How the .blend gets written

**Recommended: the game writes plain binary files plus a JSON, and Blender assembles them headless.**

1. `skate 3.exe --demo-play clip.s3demo --export-blend <folder> [--render WxH] [-fps N] [--render-take take.txt]`, also a
   Replay Editor menu row "Export to Blender" beside Render Video that runs it in the hidden copy with the same progress bar
   and cancel. The export folder is beside the exe (like `videos\`), never in the repository.
2. Per frame (the hook): the final camera, the DOF focus, the cluster bitset OR, the posed dynamic vertices appended to their
   PC2 files (streamed to disk, so memory stays flat).
3. At the end: `world.bin` (the union's vertices and indices, by model and material), `textures\*.png`, `sky.bin` (dome + its
   textures), `dynamic.bin` (each moving object's topology, UVs, materials), `*.pc2`, `scene.json` (fps, size, frames, camera per
   frame, sun, exposure, fog, material table, object list, the game and map, what was skipped).
4. The game runs Blender: `find_blender` and `run_hidden` (`viewer/src/custom_map_world.cpp:199,279`, the custom-map path) with
   an assemble script built into the exe (as `custom_map_exporter_script()` is): `blender -b --factory-startup --python
   assemble.py -- <folder>`. The script builds the objects with `foreach_set` from numpy arrays (fast), adds the Mesh Cache
   modifiers, keys the camera, writes `<demo>.blend` with relative paths, packs the PNGs, and checks itself (reopen, counts).

Why not glTF / USD / Alembic: glTF has no per-frame vertex positions except one morph target per frame (thousands of them for
a clip); Alembic and USD need new libraries (Alembic + Imath, or OpenUSD) for what PC2 does in 20 lines (header +
float32 xyz per vertex per frame; the probe wrote one from Python). The repository has no glTF library either (only a static
`write_glb`, `assets/src/asset_export.cpp:142`). Blender is the only target, and the game already drives it. Mesh Cache files are
not packed into a .blend: the folder travels with it.

Blender on this PC: 5.2.0 and 4.2.23 (`C:\Program Files\Blender Foundation\`); the assemble script targets both
(`Material.use_nodes` goes away in 6.0).

## 7. Build plan (rough effort, one person)

| Step | What | Effort |
| --- | --- | --- |
| 1 | `--export-blend` mode on the headless demo render; the frame hook in `DebugViewer::Impl::frame()`; camera + DOF per frame into `scene.json`; keep the CPU world past `debug_viewer.cpp:3504` in this mode | 1 day |
| 2 | Renderer getter: OR `map_opaque_visible` / `map_blend_visible` into a per-cluster bitset; write the union by model + material; material table; texture decode to PNG; counts printed (the first real size numbers) | 1 day |
| 3 | Dynamic objects: the player's `posed_board` (board + body + cloth), extra actors, props: topology + streamed PC2, shown-frames per actor | 1 day |
| 4 | Vertex programs: tree sway node group (or cache), UV scroll driver, glare cards PC2, sky dome + Copy Location | 0.5-1 day |
| 5 | Lighting: sun, exposure, Skate 2 / 1 fog and meter, the sky's equirect bake in Blender, per-game lightmap node groups | 0.5-1 day |
| 6 | The assemble script in the exe, headless Blender run, self-check, popup with the result | 1 day |
| 7 | Replay Editor "Export to Blender" row (the hidden copy, the bar, cancel) | 0.5 day |
| 8 | Checks: ctest for the PC2 writer and the files' round trip; one hidden export of a University demo, opened in Blender, a frame compared with the game's render of the same frame | 0.5 day |

About 6 days for a first version. Steps 1-3 and 6 alone give a working .blend (camera, world, skater) to look at.

## 8. Risks

- **Look**: Blender gets an approximation of the translated retail programs (no game specular, reflections, Skate 2 / 1 exact
  lightmap colour without their node groups). A frame-by-frame match is only in the game's own video render.
- **Conflicts with `demo-seal`**: it changes `replay/demo/` and main.cpp's demo save / verify code. The export's main.cpp part
  is a flag next to `--render`; keep the rest in `viewer/` and `renderer/`, and merge after demo-seal.
- **A demo that does not verify exports a different run** (the export re-runs it, as Render Video does).
- **Memory**: keeping University's CPU world and textures in the export run costs ~250-400 MB more (export mode only).
- **Texture resolution**: far textures are the low copies unless the export loads the high ones (question 4).
- **File size**: the PC2 caches grow with fps x length (~180 KB a frame for the skater); a 2-minute clip at 60 fps is ~1.3 GB.
- **Units**: game units are taken as metres (custom maps round-trip that way); docs/rendering/COORDINATES.md calls it unconfirmed.
- **Lenses**: a partial fisheye, the Cameraman warp, the DOF's sharp zone, colour FX have no Blender equivalent.
- **Mods not in the demo**: weather, the custom sky, Graphics Overhaul fog / DOF come from the exporting PC's settings.
- Extra actors have no cloth in the game either; cars and pedestrians come from the living world's own skinning (same hook).

## 9. Questions for the user (asked with the research; the first version took the recommended answers)

1. **World look**: (a) game look: world surfaces glow with their own lightmapped colour, Blender lights don't touch them
   (recommended, closest to the game); or (b) relightable: normal Blender materials, Blender's sun and sky light the world,
   looks less like the game.
2. **Skater**: (a) baked vertex cache: every frame's exact shape, cloth and hair included, not posable (recommended first); or
   (b) also an armature with the animation as keys, editable in Blender, cloth still a cache.
3. **Far, low-detail world**: (a) export it in its own collection (recommended); or (b) only the full-detail world near the
   camera.
4. **Textures**: (a) load the high-resolution copy of every exported texture (recommended; slower, bigger); or (b) what the game
   had loaded (far ones blurry).
5. **Where to start it**: (a) both a Replay Editor menu row "Export to Blender" and the command line (recommended); or (b) the
   command line only for now.
