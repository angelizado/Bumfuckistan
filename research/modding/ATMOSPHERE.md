# Atmosphere: fog, light bloom, window lights (HOST mod, Graphics Overhaul 1.7.0)

Local drop-in build only, not retail behaviour; every value is a HOST display choice. User request (2026-11-19): a light fog that
hides the world's edges and the horizon line, a bloom on lights at night, subtle window lights in DownTown's high-rises only, and
the Graphics Overhaul page kept short with submenus.

## Engine

- `render/host_sky.hpp` HostLighting: `fog` (0 off, 1 light, 2 medium, 3 heavy), `window_lights` (0 off, 1 auto, 2 on),
  `light_bloom`; `assets::HostGraphics` the same; Lua `game.renderer.set_lighting{fog, window_lights, light_bloom}`; reset when the
  mod that set them is switched off.
- vk_renderer.cpp: `ShadowUniform::host_atmos` (x fog, y window lights, z bloom) after `host_reflect`.
- `visual_material_flags::host_window` (1 << 11): set in visual_map.cpp on materials with an `environment.reflective*` /
  `environment.transparent` shader whose vertices span 30 m or more of height, in the map named DownTown only (`SkateMap::name`,
  the district without `DIST_`). University's window glass is `environment.reflective` (88k triangles), `reflective_simple`
  (20k), `reflective_trans` (3.8k), `transparent` (3.5k); the 30 m span keeps shopfronts and low buildings out.

## map.frag (after the lamps' glow, before the output)

- `host_night()`: 1 - smoothstep(0.25, 0.5, host_sky_level()) with a custom sky, 0 with the retail sky (as Street Lamps' Auto).
- Window lights: window glass on upright surfaces (|n.y| < 0.35), cells 1.8 m wide x 2.6 m high in the facade's plane, a hash of the
  cell (and its 50 m block) lights 34 % of them, a dark frame round each cell, warm (1.0, 0.78, 0.48)..(0.95, 0.9, 0.8), +0.16..0.28
  in display space x night.
- Light bloom (`host_light_halo`): for each of the 32 glowing heads (lamps and spots) in front of the pixel along the view ray,
  exp(-(miss / r)^2), r = 0.35 + 0.015 t (t the distance along the ray), summed (at most 2) x 0.32 x the lamps' strength, warm
  (1.0, 0.86, 0.62).
- Fog: amount = most x (1 - exp(-max(d - 40, 0) / reach)), reach 250 / 150 / 85 m, most 0.75 / 0.85 / 0.92 (Light / Medium /
  Heavy); colour = the custom sky along the view's azimuth at about 1.7 degrees (the elevation the sky dome's lookup is clamped to,
  so it matches the sky at the horizon), else (0.62, 0.66, 0.72). The sky dome takes the same colour near the horizon:
  most x (1 - smoothstep(-0.02, 0.14, elevation)), so the fogged world meets the sky without a line.

## Settings (Graphics Overhaul 1.7.0)

Page: Dynamic Lighting, Dynamic Shadows, Live Reflections, then submenus (new `submenu` row type, modding/src/mod_manager.cpp:
the target screen becomes an unlisted page `core:mods/<mod>.<screen>`): Sky & Fog (Sky, Sky Lighting, Sky Rotation, Sky
Brightness, Fog), Night Lights (Street Lamps, Lamp Brightness, Light Bloom, Window Lights), Lamp Editor (Lamp Editor, Lamp Size).
Defaults: Fog Light, Light Bloom On, Window Lights Auto. Not checked in the game yet (built, headless checks pass).

## Toned down (2026-11-19, user test: "a bit much")

Halo: r = 0.22 + 0.008 t (was 0.35 + 0.015 t), x 0.15, summed at most 1.5 (was x 0.32, at most 2). Fog: from 60 m (was 40), reach
400 / 200 / 100 m (was 250 / 150 / 85), at most 60 / 75 / 88 % (was 75 / 85 / 92); the sky dome's haze band up to 0.1 elevation
(was 0.14).

## Less pop-in (2026-11-19, user test: halos popped in near the player)

The glow list (heads and spots: the glow and the halos) is 64 long (was 32: with 464 lights in University it reached only about
30 m), and every light's distance fade covers the outer 60 % of the smoothed cut-off with a smoothstep (was a linear 35 %).

## Window lights follow the texture (2026-11-19, user test: "they don't line up with any of the buildings' windows")

The cells are the base texture's tiles (floor(uv)) instead of a 1.8 x 2.6 m world grid: the facade texture repeats once per window
module, so a lit cell follows each building's own window grid. Inset 3..8 % of the tile for the frame, strength 0.12..0.22 (was
0.16..0.28). If a tile turns out to hold several windows on some building, those light together (still on the grid lines).

## Window lights fade with distance (2026-11-19, user test: windows popped in)

Far away DownTown's towers are proxy-world stand-ins (proxyworld_defaultPS), whose glass carries no window flag, so the lights
switched on when the full-detail cell streamed in. They now fade with the camera distance: full within 90 m, none past 170 m.

## Window lights removed (2026-11-19, user's choice)

Even on texture tiles they did not read as windows: a tile of DownTown's tower facades spans a block of several windows, so whole
blocks lit up. Removed entirely (map.frag, visual_material_flags::host_window, HostLighting / HostGraphics window_lights, the Lua
field, the menu row); host_atmos.y is unused. The notes above are history.

## Dark void below the horizon (2026-11-19, user test: seams showed as bright lines)

Cracks and seams in the ground show the sky dome under the horizon, which showed the horizon's pale colour (the below-horizon clamp
of the HDRI lookup; the retail dome similar). map.frag now fades every sky-dome pixel to (0.035, 0.035, 0.04) from 2 to 12 degrees
below the camera's horizon (smoothstep(-0.035, -0.2, elevation)), with the retail sky too; the fog's horizon band comes after it.

## Bloom slider, dark clear colour (2026-11-19)

- light_bloom is a strength 0..2 (HostLighting / HostGraphics float; Lua accepts a boolean or a number); the halo is scaled by it.
  Graphics Overhaul 1.9.0: a Light Bloom slider 0..10 (5 = 1, the earlier look), stored as `bloom_level`.
- The seams still showed blue: what shows through most cracks is not the sky dome but the scene's clear colour, a flat sky-blue
  placeholder (0.45, 0.6, 0.78) in debug_viewer.cpp. With a map it is now (0.035, 0.035, 0.04), the void colour.

## Fog look and Depth of Field (2026-12-11, branch `gfx-dof-fog`; user: "could u add dof settings and make more fog settings for like darker fog")

All HOST display choices. Measured on an RTX 3070 at 2560 x 1440, University spawn, the user's overhaul settings (Heavy fog, custom sky,
no AA), hidden runs, `SKATE3_GPU_PASSES` medians over 1500 frames.

### Fog look (Sky & Fog page, after Fog)

- Rows: Fog Style (Default, Dark, Night Mist, Smog, Thick; "Custom" once a row below is changed by hand; picking a style with Fog Off
  turns Fog to Medium), Fog Density 25..300 % (step 25), Fog Start 0..200 m, Fog Brightness 0..200 %, Fog Colour (Sky = the fog's own
  colour, Grey, Blue, Night Blue, Purple, Smog, Green, Red: `render::host_fog_tints`). Styles (density %, start m, brightness %, colour):
  Default 100 / 60 / 100 / Sky, Dark 125 / 40 / 40 / Grey, Night Mist 150 / 20 / 30 / Night Blue, Smog 150 / 30 / 70 / Smog,
  Thick 250 / 10 / 90 / Sky.
- Saved in storage.txt and in presets (`fog_density`, `fog_start`, `fog_brightness`, `fog_tint`; optional in a preset, so older presets
  load with Default).
- Engine: `HostLighting::fog_look` (density, start, brightness, tint; `custom()` = not the defaults) -> `ShadowUniform::host_fog_look`
  (w 1 = custom) and `host_fog_tint` (w 1 = tinted). map.frag: with w 0 every fog function runs the old code (the defaults are
  pixel-identical to main: University day / night, DownTown day, overhaul off, all 0 px different). With w 1: optical depth
  x density from the start distance (the low-angle refinement too), the far veil 1 - (1 - most)^density, the colour = the tint at the
  fog colour's own luminance x brightness; the sky's horizon band climbs 0.12 x (density - 1) higher (at most 0.3) so tall fogged
  buildings meet a hazier sky.
- Cost: none measurable. Default 4.63 / 4.63 ms, Dark 4.61, Night Mist 4.64, Thick 4.67 ms (run noise is about +-0.05 ms).
  The new uniform and branch: main 4.54 / 4.59 vs this build 4.59 / 4.65 ms with everything at the defaults (about +0.05 ms, near noise).

### Depth of Field (its own page on the overhaul's main page, after Water)

- Rows: Depth of Field (Off by default), Focus (Skater / Distance), Focus Distance 2..100 m, Blur Strength 1..10 (default 4), Sharp Range
  0..32 m (default 4), Blur In Front (Off: only what is behind the focus blurs). Saved in storage.txt (`dof`, `dof_focus`, `dof_distance`,
  `dof_strength`, `dof_range`, `dof_near`), not in presets.
- Focus Skater: debug_viewer.cpp sets `FrameParams::dof_focus` each frame to the middle of the player's posed character box (else the
  board + 0.8 m); the renderer focuses at its distance from the camera, so the replay camera and free cameras keep the skater sharp.
- Pass (vk_renderer.cpp `record_depth_of_field`, depth_of_field.frag), after the scene and the ambient occlusion, before the edge pass and
  bloom: half size RGBA16F (the scene + how blurred from the depth, 4 depths a texel), a horizontal then a vertical gather of 10 taps a side
  over the texel's own radius, each sample weighted by whether its own blur reaches (a sharp skater is not smeared over the background),
  then full size alpha-blended over the scene where the blur is over half a pixel. Blur = (|distance - focus| - range) / (focus / 2 + 2 m),
  clamped 0..1; the largest radius = strength x 0.15 x 2 % of the picture's height (strength 4: 17 px at 1440p). Reads the depth
  as the ambient occlusion does (needs single-sampled or the scene pass's depth resolve; with MSAA and nothing else resolving it, the pass
  turns the resolve on). Off: no pass, no images used.
- Cost: +0.15..0.21 ms (base 4.63 -> Strength 2 4.81, 4 4.83, 7 4.84, 10 4.85; Focus Distance 4.78; Blur In Front 4.79), about 4 %.
  Strength costs nothing extra (the same taps, wider apart).

## Sun Rays (2026-12-14, branch `sun-rays`)

Menu: the overhaul's Lighting page since 2026-12-14 (was Sky & Fog), with God Rays.

All HOST display choices (not TU3). `HostLighting::sun_rays` (0 off, Ray Strength / 5 else); vk_renderer.cpp `sun_rays_for` (the sun and
the numbers), `record_half_post` (the passes, shared with the Depth of Field), sun_rays.frag (the stages).

- The sun: with a custom sky `sky_sun_seen`, its clear sun at the elevation the picture shows, else its brightest region when that is >= 2.5 x
  the sky's median (`kRayRegionRatio`; citrus_orchard_puresky has no clear sun, ratio 3.05); none = no rays. Retail sky: the world's sun, which is
  where the drawn sun stands.
- Half size: the open, bright sky round the sun (reach 0.9 picture heights, cubed), then averaged toward the sun in 16 x 16 steps. The sky dome
  stands at reverse-Z 1e-7, not 0.
- Full size, alpha at most 0.55: x 0.12 over the sky, less on what is near, x 0.2 when the sky right round the sun is open (that gives an even
  haze, not shafts). Fades as the sun leaves the picture (1.0..1.6 of its half size), with a dark sky and with the weather's overcast.
- Colour: the sky's own where the light comes through (saturation x 1.6), x the hue of Sun Temperature and, with fog on, of Fog Colour.
- Cost: about 0.3 ms of 5.4 at 2560 x 1440 (RTX 3070, 6 %; the GPU's clock moved during the runs). Off: no pass.

## God Rays (2026-12-14; user: "i also want like godrays peaking through like trees or something")

A HOST display choice, the overhaul's Lighting page (with Sun Rays): God Rays (off by default), God Ray Strength 1..10 (5); storage.txt and optional preset keys
`god_rays`, `god_ray_strength`. Unlike Sun Rays (screen space, needs the sun on screen) these are marched in the air.

- Shadow map: its own 2048 x 2048 depth map from the sun, 60 m half, the camera snapped to 8 m cells; redrawn only when the cell, the
  sun or the drawn casters change (map geometry only, alpha-tested leaves cut out). No retail shadow map or pass is touched; made when
  first on (`fit_god_ray_frame`, `record_god_ray_shadow`, vk_renderer.cpp).
- god_rays.frag: half size, 14 jittered steps up to 50 m; air counts where the sun reaches it and air 1.2 / 3.5 m beside it is shaded;
  depth-aware blur; full size alpha blend (at most 0.55, x 0.35 on the sky), stronger toward the sun (Henyey-Greenstein 0.45).
- Colour: the haze toward the sun (the custom sky's SH as map.frag `host_fog_colour_base`, else the retail fog grey), saturation x 1.6 at
  full brightness, x the hue of Sun Temperature and, with fog on, of Fog Colour. Strength: none under a night sky, less when overcast.
- Cost (RTX 3070, 2560 x 1440, University (310, 75, -408), the user's overhaul settings, `SKATE3_GPU_PASSES=1`,
  `SKATE3_HIDDEN_UNCAPPED=1`): mark 17 0.51..0.54 ms on a quiet GPU, 0.57..0.62 on a busy one; off: 0.000 (no pass, no shadow map).
  The redraw on a new cell (34 draws, 63k triangles) was not measured.

### At night: shafts under the street lamps (2026-12-16; user: "i also want the godrays to effect the lamps at night")

Same toggle and strength. With Street Lamps not Off and a dark custom sky (level below 0.375; the retail sky is day) the sun's rays give
way to lamp shafts (`fit_lamp_rays`, lamp_rays.frag): the 16 lamps nearest the camera within 45 m, fading out before they leave the set.
The god ray image holds 4 x 4 depth tiles of 512 (140 degrees, along the lamp: down, a spotlight its own way; 10 m of the map's casters,
leaves cut out), redrawn only when the set or the casters change. Half size, 10 steps a lamp through its cone, same blur and blend as
above (at most 0.5). Colour: the lamps' own, else Lamp Temperature's. Lamps only of the map (no skater, props, Christmas lights).
Cost: 0.29 ms at 1440p (RTX 3070, University (310, 77, -408), 11 lamps). Not measured: the tile redraw when the set changes.
