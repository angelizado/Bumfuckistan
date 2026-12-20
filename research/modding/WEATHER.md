# Weather (HOST mod `weather`)

2026-12-04, branch `weather`. Not retail behaviour: Skate 3 has no weather, so every value here is a HOST display choice, judged from
screenshots. User request (via the CE main session): "it should add weather effects, we want snow (have actual snow on the floor),
rain (make the floor shiny screenspace reflection), thunderstorm (basically raining with lighting bolts in the sky with delayed thunder
noises (get em from a royalty free sound pack thing))".

## Settings

Its own built-in mod since 2026-12-05 (user: "make the weather mod a separate mod not the graphics overhaul section, so you can toggle it
on or off in a separate menu if someone doesnt have the graphics overhaul on tho just make the mod greyed out, and you can have graphics
overhaul but no weather"): id `weather`, config.ini `[mods] weather` (on by default), modding/src/builtin_mods.cpp `Weather`. It was
Graphics Overhaul > Sky & Fog before; the overhaul's presets no longer carry it.

Game Settings > Mods > Weather: **Weather** (Clear, Sunny, Cloudy, After Rain, Rain, Thunderstorm, Snow), **Weather Intensity** (1..10,
5 by default; **Wetness** in its place under After Rain, 1..10, 3 by default), **Random Weather** (Off), **Random Every** (2 / 5 /
10 / 20 minutes, 5) and **Weather Fade** (On). Storage (local/mod-data/weather/storage.txt): `weather` (`clear` / `snow` / `rain` /
`storm` / `cloudy` / `sunny` / `after_rain`), `weather_intensity`, `wetness`, `random`, `random_minutes`, `fade`.

- **Weather Fade** (2026-12-20, user: "allow the user to toggle fade between weathers in the weather settings"): Off sets
  `HostLighting::Weather::fade` false, and `WeatherSystem::update` then settles a changed setting (kind, intensity or wetness) at
  once, as it does at a new scene: what falls, the snow cover, the wet ground, the puddles and the sky. The page is a side bar
  (host_settings.hpp `side_bar`, the same day: "do the same with weather"): the weather shows behind it unblurred.

- **Needs the Graphics Overhaul.** With the overhaul off (or paused by Performance Mode) the Mods list shows the entry greyed out, as
  "Weather (Needs Graphics Overhaul)" (a label row: it cannot be highlighted or opened), and nothing is drawn: the overhaul's stop sets
  HostGraphics::weather_off. The Weather mod's own stop sets HostGraphics::weather_mod_off; either one is HostLighting::weather.off.
- Kinds: render::weather_kind_* (render/host_sky.hpp) 0 clear, 1 snow, 2 rain, 3 storm, 4 cloudy, 5 sunny, 6 after rain.
  HostWeatherFrame::kind is only what falls (cloudy, sunny and after rain drop nothing).
- **After Rain** (2026-12-06, user: "a new weather thats after rain where theres like some puddles on the ground n shi but its not
  actually raining"; reworked 2026-12-08, user: "the after rain is too much rain, have no clouds with the after rain and have
  intermittant puddles, not like it is now like it should basically be fully dried up, actually add a slider of 'wetness' when after
  rain is selected"): a clear sky (no clouds: the map's own sky and sun), the ground dried (no film of water: HostWeatherFrame::wet
  goes to 0, drying in 90 s after rain) and only puddles left: HostWeatherFrame::puddles = the Wetness (0.1..1; in over 20 s, out in
  2 minutes after a change away), ShadowUniform host_weather_extra.w. map.frag: water stands where the puddle field (wx_fbm at 0.16 /
  m + 0.25 wx_noise at 1.3 / m, patches about 6 m across) passes 0.75 + 0.2 (1 - Wetness)^1.5 on flat open ground (normal y over
  0.975, not under cover): about 2 / 5 / 9 / 20 % of it at Wetness 1 / 3 / 5 / 10 (the field's quantiles over a square kilometre,
  ctest weather_system prints them); round each a damp edge (0.05 + 0.05 x Wetness of the field below it, soak 0.85 tapering out:
  darker, the inner part still a reflecting film, matte further out); no rain rings (nothing falls), the water a still mirror.
  Spray and foot splashes only in a puddle: WeatherSystem::puddle_field / puddle_at are the same numbers on the CPU (keep them in
  step with map.frag), the wheels' flatness from the plane through three of them. The Weather Intensity row reads **Wetness** while
  After Rain shows (HostSettingRow::title_now: one row, so the cursor stays; storage `wetness`); Random Weather's After Rain takes
  the Wetness as it is; `--weather after_rain,N` sets the Wetness. No rain sound. Storage `after_rain`.
- **Random Weather** (2026-12-05, user: "have a toggle that just every so often selects a random weather like clear and add
  cloudy/sunny" / "only do snow rarely"): picks another kind than now by the odds clear 21, cloudy 21, sunny 20, rain 15, after
  rain 10, storm 8, snow 5 (of 100; 2026-12-05 before After Rain: 24 / 24 / 22 / 16 / 9 / 5), at an intensity within 3 of the slider, for 0.6..1.4 x Random Every. Its state is the process's (Weather::roll()), so
  it carries on over a map load (a new scene's ModManager); its random numbers are its own (std::mt19937). Turning it on picks one at
  once; with it on, the Weather row shows the weather now and a pick there stays until the next change; turning it off keeps the weather
  it was on. The renderer's ramps make each change gradual.
- Off in Performance Mode (at once, as the overhaul off: main.cpp sets `off`), and in every picture drawn with the game's own renderer
  (`GameRendererScope`: the Edit Skater photo, the Cosmetic Builder's previews).

Test aids: `--weather KIND[,LEVEL]` (clear / snow / rain / storm / cloudy / sunny, 1..10) sets it for a run whatever the mods say
(`assets::set_weather_override`); `--weather-strike SECONDS[,METRES[,DEGREES]]` makes a lightning strike that many seconds into the
scene, at that distance and bearing from the camera's view; `SKATE3_WEATHER_AB=1` (with `SKATE3_GPU_TIMING=1`) draws every other
120-frame RENDER_STATS window without the weather (`mode weather` / `mode clear`: its GPU cost in one run);
`SKATE3_WEATHER_PARTS` = 1 no reflections, 2 no drops, 8 no picture copy, 16 no burial in the snow's layer, 32 no sky-cover
lookups, 64 no wet ground, 128 no overcast relight, 1024 no cloud fallback, 2048 no ripples / bump, 4096 no puddle field, 8192 no
march through the snow's layer (each part's cost; 32 and up through the frame block's `host_weather_parts`, the same shader).

## Presentation only

Nothing the simulation, scoring, replays or online play read changes. `render::WeatherSystem` (renderer/include/skate3/render/weather.hpp)
runs on the main thread once a frame on the frame's presentation seconds (1/60 s a frame in `--screenshot` runs; the shaders' clock is
the tick on screen, below) and draws its own random
numbers (`std::mt19937`, seeded from `std::random_device`), never the game's. It publishes `render::HostWeatherFrame`
(render/host_sky.hpp) for the renderer and hands the thunder due this frame to the sound.

### The clock is the tick on screen (replays)

User, 2026-12-13: "can we make the weather save in replays ... so like playback keeps the position ... dont like store what weather
they were on just store the weather tick". Every weather shader moves by one clock, `HostWeatherFrame::time` (the drops' fall,
weather_fall; the puddle ripples and the cloud deck's drift, map.frag `host_weather.z`). It is the history tick on screen / 60 s,
wrapped at 20 minutes (main.cpp, "the clock every weather shader"; `render::set_host_weather_time`):
- live: the game's last two ticks blended by the frame's alpha (a frame shows tick k's pose at k - 1 + alpha). `demo_tick` (the
  history's ticks); a scene without a history (the spawn picker, Edit Skater) counts the ticks it runs (`presentation_ticks`);
- the Replay Editor (and the Advanced Editor): its playhead, the two recorded frames' history ticks blended as their poses are
  (`replay::Recorder::tick_at`, `EditorHost::shown_at`); every recorded frame already has its tick (`Sample::tick`, kept in a demo's
  track too), so nothing new is saved;
- a played demo, a demo render and a TAS run re-run the same ticks; a TAS run's viewed tick shows that tick.
So a replay draws the drops, ripples and clouds where they were at that tick: paused, they stand still; slowed, they slow; scrubbed,
they follow. The game held (a pause menu) holds them too, as TU3's presentation clock (`set_presentation_clock`). Before, the clock
ran on the frame's real seconds whatever the replay did.

The lightning is the clock's too (user, 2026-12-13: "the random like thunderbolts in the sky dont show up in replays"):
`WeatherSystem::clock` takes the same seconds before `update`, the clock's 3 s slots (`strike_slot`) each hold one strike or none,
and when in its slot (its first second), where (from the camera), how bright, its strokes, its bolt and its thunder all come from the
slot's number (splitmix64, not the system's seed). So a replay shows the same flashes and bolts at the same ticks, the editor paused
on a bolt keeps it lit, and nothing is saved. Thunder sounds only while the clock runs on (0 < its step <= 0.5 s: live or a replay
playing), not paused, scrubbed or rewound. A `--weather-strike` test strike is the one kept in the system, from the clock it came at.

The board and feet too (user, 2026-12-14: "The water/snow effects off the wheels and feet don't show up in replay editor"): the
editor used to give the weather the held game's board and feet, so nothing followed the replayed skater. Now main.cpp keeps each
history tick's wheels (centres, on the ground, the deck's velocity) and feet (toe / ankle, down, walking) in
`render::WeatherReplayInputs`, stamped as the recording stamps its frames and as many as it keeps. In the Replay Editor (and the
Advanced Editor) the weather gets the ones of the tick on screen (`EditorHost::shown_at`; blended between the kept ticks around it,
up to 8 apart, as a frame that ran several ticks keeps only its last), so the
wheels' spray, the feet's splashes, the tracks in snow and the footprints follow the replayed skater. The editor's weather step is
how far the playhead moved (0 .. 0.25 s), so paused the spray hangs still and makes no more, and the build-up waits. Not kept for a
loaded demo's track (Load Demo's recorded frames): no spray there. The spray's drops are the weather's own random numbers, so a
second look at the same moment throws other drops in the same places. Diagnostic `SKATE3_WEATHER_SPRAY=1`: a `WEATHER_SPRAY` line
a frame (live or the editor, the tick, the step, the wheels given, the drops). Checked 2026-12-14 (hidden rain 10 at University,
two pushes, Instant Replay: LT back, RT forward, paused): the replayed wheels every editor frame, up to ~260 drops playing
forward, none made and none moved over 293 paused frames; validation 0.

Not tied to the tick: the build-up of snow and wet ground live. The weather kind itself is not saved: a replay shows the weather
set now.

## How it builds up

- What falls ramps in over 8 s on a change in the game (and the old kind fades out first); a new scene (a map load, a travel) starts at the
  setting's full amount with nothing to wait for.
- Snow lying covers in about a minute at the heaviest (longer when light) and melts in about 40 s; the wet ground soaks in 20 s and dries
  in 90 s. Intensity sets how much: snow 0.6..1, wet 0.7..1.
- Graphics Overhaul or the Weather mod switched off (their stops, or the Replay Editor's overhaul Off: HostGraphics::weather_off /
  weather_mod_off -> HostLighting::weather.off): everything goes at once, the snow lying and the wet ground too, so the frame cost goes with the mod (2026-12-05, user: "when the
  graphics overhaul is off the game still renders all the puddles so people dont get the frame benifit of turning it off"); switched on
  again, the setting's full amount at once. Clear (the mods on) still lets the ground dry and the snow melt slowly.
- The sky (HostWeatherFrame::overcast / sunshine, each 0..1, 8 s ramps): overcast under snow, rain, a storm and cloudy, sunshine under
  sunny; a change from one cover to another keeps the cover (rain -> cloudy: the rain stops under clouds that stay) and moves the
  clouds' look (colour, the sun they take, the sky light's lift, cover, how broken the deck is) to the new weather's over a few seconds
  (exponential, 4 s); clouds coming into a clear sky take their own look at once.
- Lightning (Thunderstorm only): a strike every 7 (heaviest) .. 21 s on average, at least 2 s apart (the clock's slots, above). Mostly far
  (0.8..6 km), one in ten near (250..800 m); a third of the far ones stay in the cloud (sheet lightning: the clouds light up, no bolt).
  Each strike is 1..4 return strokes 50..180 ms apart (sharp rise, 70..120 ms fall). Its thunder is due distance / 343 m/s after the
  flash (about 2.9 s a kilometre), louder and less muffled the nearer.

## The renderer (renderer/src/vk_renderer.cpp, renderer/shaders)

- **Cloudy and Sunny** (2026-12-05). Only the sky: fit_weather_frame skips the drops, the tracks and the occlusion map when nothing
  falls, lies or is wet. map.frag's host_weather.y is the sky's weight, max(overcast, sunshine); host_weather_light carries both (the
  overcast takes `sun_loss` of the sun and lifts the sky's light, sunshine adds 10..30 % to the sun and deepens the sky's blue (saturation up to +35 %), none at night, and thins the sky's
  fill by 8 %: deeper shadows); host_weather_extra.x is how much falls (the puddles' rain rings), .y how broken the deck is. Cloudy:
  intensity 1 one grey deck taking 85 % of the sun, intensity 1..3 scattered white clouds (only the deck's thicker patches, blue
  between) taking 10..30 %; the fog takes less of the clouds' grey the more broken they are.

- **Overcast.** The sun is dimmed (to 5..45 %), the sky's light greyed and a little raised (snow: more, the white ground throws it back).
  On a baked world pixel map.frag's weather block relights the pixel's own light: from its lightmap it takes the parts as
  host_dynamic_light reads them (open shade 0.12, a sunlit floor 0.45: occlusion and the baked sun's shadow) and scales the pixel by
  cloudy / sunny, so the sun's hard shadows all but go. With Dynamic Lighting on, host_dynamic_light does it on its own live light
  (host_weather_overcast). The characters, props and the world's unlightmapped pieces (trees) take the same ratio as a whole. A custom
  HDRI sky keeps its light level: a night sky stays night, its clouds that level's grey with a faint warm glow of the town under them.
  (A first version switched the world onto Dynamic Lighting's live path: it cost over 1 ms at 1440p and was dropped.)
- **Clouds.** A procedural deck (fbm noise on a plane about 1.4 km up, drifting) over the sky dome, retail or HDRI, covering 80..100 %;
  the horizon meets the fog. The lightning lights it from inside, brightest toward the strike.
- **Haze.** The falling rain / snow's own haze (host_weather_haze: reach 700..220 m rain, 520..160 m storm, 420..90 m snow, at most
  50..95 %) on top of the Fog setting's, in the clouds' grey.
- **Weather occlusion map.** A top-down depth map of the world (1024 x 1024 over 160 m round the camera, about 16 cm a texel; snapped
  to 16 m, its top 300 m above the camera, 700 m deep; the world-shadow pass's caster blocks, both faces, D24S8): map binding 20 and
  the drops' set. Drawn again only when its snapped square, its top or its casters change. A surface is "open to the sky" where nothing
  is more than 30 cm above it (16 taps: soft edges). Rain and snow do not fall under roofs, bridges or trees; no snow or wetness under them.
  Only a WIDE cover counts (2026-12-05, user: "if the object is thin enough like a rail ... the snow would get under"): a point is under
  cover only when the map is covered 24 cm to each side of it along x and along z too (4 more gathers where anything covers it), so
  rails, wires, lamp arms and bench slats let snow and rain under them (they made a bare stripe on the ground before).
- **Snow lying** (map.frag): on world surfaces only (not the skater, the board, people, props, water, glass or glow cards): upward faces
  (normal y 0.35 .. 0.8) open to the sky, broken up by a noise while it builds (a dusting first), lit by the pixel's own (overcast)
  light with snow's colour, kept below the tone curve's white (with the post pass's x1.41 gain on top) so its shading shows; the
  surface's darker lines show faintly through; a few faint, round ice glints (a share of the snow's own light, so not bright dots on
  night snow; up close only) that twinkle with the view. Its edges while it builds or melts: noises on turned axes (fbm, no square
  cells) with a wide edge, and up close a part-cover is fine specks of snow, not a see-through veil (2026-12-05: "very blocky" before).
- **Wheel tracks in snow** (render/weather.hpp WeatherTracks, map binding 23): main.cpp reads the player's board each frame (the physics
  lab's four wheel bodies, the riding outputs' solved wheel contacts, the deck's velocity; read only) into HostWeatherFrame::wheels.
  While snow lies, the renderer marks each wheel on the ground: the line from where it was to where it is, 5 cm wide, in a 2048 x 2048
  R8 map of 4 cm cells (82 m) round the board, world-anchored and wrapped (it re-centres when the board is a quarter of it from the
  middle; the cells that leave are cleared). Only the changed rectangles are copied in (a staging buffer a frame slot, before the scene
  pass). map.frag: the snow in a track is pressed (greyer) and thinner (the ground shows where the snow is thin). The map is 2D: a track
  shows on every up-facing surface at that x / z. Cleared when the snow has melted; the image is 4 x 4 until snow first lies.
- **Deep snow** (2026-12-05, user: "with heavy snow have it like be a layer thick or summit so riding through it your actually cutting
  the snow"): the snow lies as a layer 0.08 x lying x intensity^2 thick (8 cm at Weather Intensity 10 fully built up, about 3.5 cm at
  7, under 1 cm at 3) on near-flat open ground. Within 25 m map.frag marches the eye ray through it (parallax occlusion: up to 24
  steps from where the ray enters the layer's top to the drawn ground) against its height field: the top, cut by the track map. The
  ground itself does not move (the physics, the depth buffer and the characters are unchanged): the wheels and feet stand on the real
  ground at the bottom of the grooves they cut. The groove's walls take the height field's normal, lit toward the sun under a thin
  overcast and from overhead under a thick one, and the groove is darker toward its floor. Further off, and on thin snow, a track is
  pressed, greyer snow as before.
- **Buried in the layer** (2026-12-09, user: "cause of the POM on the floor for snow in low cam the wheels dont get occluded by the
  fake depth and look off"): the depth buffer holds the real ground, so the wheels, the trucks and the shoes were drawn whole over the
  snow they stand in. Writing the layer's depth from the world shader would have taken a second world pipeline (map_world.frag with
  depth replacing: another 2.7 MB module, ~45 s cold compile) and the world pass's early depth test in snow; instead the characters'
  own pixels do the test (map_character.frag only, `host_snow_buries`). WeatherSystem keeps the ground under the player
  (HostWeatherFrame::ground, ShadowUniform `host_snow_ground` / `host_snow_reach`): the plane through the board's wheels on the ground
  (three or four: every triangle's normal summed, turned up; a wall's wheels give none) a wheel radius below their centres
  (physicswheels.WheelRadius, from the board profile); one or two wheels down (a manual) set only its height; none (the air, a grind)
  keep it; walking keeps it while the lower toe stays within -5 .. +12 cm of it, else it is dropped; it goes round the board (or the
  walker's feet) within 2 m and is cleared when the snow melts. A character pixel p within the thickest layer's height of that ground
  (-3 cm .. 0.08 x lying x intensity^2) and within reach: the eye ray through p goes on to the ground at g; the layer that ground pixel
  drew is computed again with the ground's own functions (`host_snow_cover`, `host_snow_layer`, `host_snow_march`, shared with the
  ground's code so the two cannot drift apart; the specks' nearness and the print's mip from p's pixel size stretched by how flat the
  ray meets the ground) and p is discarded when the snow's surface lies more than 2 mm before it along the ray: the ground pixel
  behind it already shows that surface. In a groove the wheel cut (and in a footprint) the ray reaches the ground, so the wheel or
  shoe shows there; the groove's walls and the untouched snow in front hide what is below their top. Cost: a few dot products a
  character pixel while snow lies, the march only for the pixels in the layer (the wheels, the trucks, the soles). Other people and
  cars bury only when they stand within 2 m of the player on the same ground. `SKATE3_WEATHER_PARTS` 16 leaves the burial out (A / B).
- **Footprints** (2026-12-05, user: "footsteps for snow", "use a print texture"): while the player is off the board on their feet
  (BipedGround / OffBoardPushing), main.cpp hands the weather the solved pose's toe (parts 15 / 19) and foot (16 / 20) positions
  (HostWeatherFrame::feet, read only) and, since 2026-12-06 (user: "get the footsteps accurate to the walking"), the game's own feet
  bytes: OffBoard 306 (left) / 307 (right), TU3's feet manager's support test, the same bytes that start the footstep sounds
  (graph_skater: the walk / run clips' IsMuteL/RFoot and IsForceDownL/RFoot attributes feed it). A foot is down while its byte is;
  its print is made once it has been down 0.08 s (the heel strike over, the sole flat), or as it lifts if it was down for less, where
  it lay; a down foot that slid 30 cm prints again. (Before: a toe within 3 cm of the ground under the walker, followed as the lowest
  toe; prints landed late on slopes and at the first touch. That test is kept for runs without the bytes: the unit tests.)
  The sole: the toe (15 / 19) and foot (16 / 20) parts are body centres about 10.5 cm apart, not the heel and the tip; the print's
  centre is their midpoint moved `WeatherSystem::sole_ahead` = -6 cm along the foot, measured on the user's skater standing still
  after a walk (fixed-camera shots from both sides: at 0 the print stuck out past the toes, at -6 cm it lies under the shoe with a
  little of the heel showing). Headed from the foot part to the toe part, which foot. The renderer gives each a
  print-table entry (1..255, reused round and round; the oldest print lets go of its cells first) and marks the sole and a cell round
  it with that id in the track map's G channel (the map is RG8: R the wheels' cut). map.frag reads the id at the nearest cell, the
  entry's place and heading (ShadowUniform host_weather_prints[256]) and samples the shoe print texture in the print's own frame
  (mirrored for the right foot) at the mip of the pixel's size, so the tread is sharp up close and averages out far off. The print
  is the Weather pack's mod/textures/footprint.png (tools/weather/make_footprint.py draws it: a vulcanised skate shoe's sole, 11 x 29 cm,
  waffle lugs about 7 mm apart, a 4 mm rim; replace the PNG to change it); a pack without it gets an oval sole. Prints press 0.9 of
  the snow's depth. (Taking the shape from the shoe the skater wears would mean rendering the skinned shoe from below at each plant;
  its sole's tread is in its normal map, not its geometry. Not done.)
- **Slopes** (2026-12-05, user: "slopes should get spotty rain scale it based on the slop like angle"): water runs off, so the steeper
  a face (0 flat .. 1 at about 40 degrees) the more it is wet only in patches: runnels stretched 4:1 down the slope, 15 % damp between
  them at the steepest; standing water only on near-flat ground (normal y over 0.975). The reflections are a little weaker everywhere
  ("a little less shiny": wet 0.12 + 0.45 F, standing water 0.32 .. 0.85). Only a film of water reflects (2026-12-05, user: "in dry
  patches the floor is still reflective"): the reflection is scaled by smoothstep(0.35, 0.75) of how soaked the pixel is, so damp ground
  (a slope's dry spots, ground soaking in or drying) is darker but matte; and a part cover (a canopy's or a roof's edge) stays dry: the
  wetness takes smoothstep(0.35, 0.85) of how open the pixel is.
- **Wet ground** (map.frag): darker (x0.45 where soaked, walls a little), standing water in the low patches of a noise on flat open
  ground (more of it the wetter), rain rings in the water (0.5 m cells, each its own beat), a little unevenness elsewhere. The
  reflection is **screen-space**: host_weather_ssr marches the reflected ray through the PREVIOUS frame's depth with that frame's
  view-projection (16 steps growing x1.28, then 4 bisections), and reads the previous frame's picture there (a rough surface: blurred
  by the distance travelled). vk_renderer copies the scene pass's picture and depth (stored, or resolved into park_depth_image when
  multisampled) into map bindings 21 / 22 after each scene pass while the ground is wet (the copies are made at the internal size the
  first time the ground is wet: 16 x 16 placeholders until then). Where the ray leaves the picture: the Live Reflections cube, else the
  clouds. Schlick's Fresnel (F0 0.02), raised so a skater's viewing angle reads as shiny (wet 0.18 + 0.6 F, standing water 0.4 .. 1).
  The skater, people and everything drawn in the scene pass reflect (one frame late).
- **Rain / snow falling** (weather_fall.vert / .frag): no vertex buffer; 6000 + 18000 x intensity raindrops (5000 + 17000 flakes),
  each a quad at a hashed place in a box of world space wrapped round the camera (48 x 24 m rain, 44 x 20 m snow), falling (9 m/s,
  10.5 m/s and windier in a storm; snow 1.1 m/s swaying) on the weather's clock. Rain: a streak along the fall (the path over 45 ms,
  5 mm wide); snow: a soft disc 1.1..2.6 cm. At least 0.9 px wide: thinner ones fade instead of flickering. Drops under a roof (the
  occlusion map) are not drawn; they fade at the box's sides, top and bottom and near the camera. Blended over the world and the
  characters with the scene's depth test, no depth write.
- **Spray off the wheels** (weather_splash.vert / .frag, in the Weather pack from 1.1.0; WeatherSystem, its own random numbers): on wet
  ground (not snow) each wheel on the ground throws 30 drops a second per m/s of the board's speed (none below 0.8 m/s, at most 2400
  alive), up and out to the sides and lagging behind the board, falling under gravity until they reach the ground they left or their
  0.3..0.65 s life ends; drawn as soft streaks along their motion in the drops' light, fading over their life. None is drawn under cover
  (the occlusion map at the drop, as the falling rain; 1.2.1, user: "why do i have water effects on my wheels when yk im under cover").
- **Splashes off the feet** (2026-12-06, user: "can we have it so that walking has a splashing effect"; WeatherSystem::foot_splash, the
  same drops and shader): on wet ground (rain, a storm, after rain; not snow) each foot that lands (its feet byte turning on) throws
  10..26 drops out and up round the sole, and each push-off (the byte turning off) kicks 3..11 back behind the toe; more, faster and
  higher with the walk's pace (the feet's midpoint, 0 standing .. 1 at a 3 m/s run) and the wetness. Life 0.25..0.55 s, 6..16 mm.
- Snowflakes melt into the ground over their last 0.7 m (the occlusion map's top under them) and are drawn a little dimmer (x0.85,
  alpha 0.75) so they do not sit as bright dots on the snow (2026-12-05).
- **The bolt** (weather_bolt.vert / .frag): weather_bolt(seed, foot, top) builds a jagged channel (midpoint displacement, 128 segments)
  from the cloud base 600..1100 m up to its foot, with 3..6 dimmer branches and forks; vk_renderer turns each segment into a quad facing
  the camera (about 6 px wide at any distance) each frame it shows, added ONE / ONE with a white core and a blue-white glow, depth
  tested (buildings hide it).
- **The flash**: the clouds (above), and the scene: each pixel's light x (1 + 3.2 x flash x its facing toward the strike); the drops
  catch it too. The wet ground reflects it.
- Frame feature variants: map.frag's weather blocks are compiled out (OFF_WEATHER, 524288) when nothing falls, lies or is wet.

## Sound (tools/deck_viewer/weather_sound.hpp, weather_sounds.hpp / .cpp)

Through the game's audio engine (viewer/src/rwac, the port of Wispp's engine): one HOST source ('WTHR') in its mastering mix, as the NIS
speech and the ambience bed, so `--audio-out wav:` records it. Thunder: the strike's recording (near: a crack; far: a rumble), panned
to its side of the camera, gain x loudness, a one-pole low-pass from 9 kHz near to 700 Hz at 6 km; up to 6 at once. Rain: a loop at the
rain's amount and intensity, faded over 1.5 s. Both at the SFX volume (linear, as the other HOST sources take the dialogue volume).
Levels (kThunderLevel 2.2, gain capped at 1.4; kRainLevel 0.14 since 2026-12-05, "rain should be a little louder", 0.1 before), set from `--audio-out wav:` captures at University: the game's own
ambience about -30.5 dB RMS (6-channel mean), heavy rain about as loud as it, a near strike's thunder about 10 dB over it and peaking at
-2.2 dBFS (no clipped sample; the cap keeps a strike panned fully to one side under full scale).

## Worlds

Everything works on the map's own materials, so every world gets it: Skate 3's districts, Skate 1's San Van, Skate 2's New San Van and
custom maps (checked: see "Checked").

## Cost

In-process A/B (`SKATE3_WEATHER_AB=1 SKATE3_GPU_TIMING=1`: every other 120-frame window without the weather, the median of the window
pairs after the first three), DownTown spawn, 2560 x 1440, MSAA 4 (the playtest's settings), the GPU shared with other work (+-0.5 ms):

| Weather (intensity 6) | Clear | With it | Cost |
| --- | --- | --- | --- |
| Rain | 2.8 ms | 3.8 ms | +1.0 ms |
| Snow | 3.1 ms | 4.3 ms | +1.2 ms |
| Thunderstorm | 3.9 ms | 5.9 ms | +2.0 ms (more drops, wind; the bolt and flash cost nothing between strikes) |

Most of it is the weather blocks in map.frag (the bigger shader for every world pixel); the reflections' march about 0.3..0.6 ms; the
drops next to nothing (`SKATE3_WEATHER_PARTS`). A first version that switched the world onto Dynamic Lighting's live path for the
overcast cost about +2.5 ms for rain.

**Measuring it (2026-12-09).** `SKATE3_WEATHER_AB` changes the frame's feature mask every 120 frames, so the mask never holds the 90
frames a map variant needs (research/PERFORMANCE.md 4.16): both of its windows draw with the base set (every block compiled in) and it
shows only the work the weather does, not its weight in the shader (the table above). In play each weather draws with its own
variant. So: one run per weather, `--frames` long enough for its variant (a cold compile of a new mask: ~2 minutes with
`SKATE3_MAP_PIPELINE_WORKERS=3`, then from the pipeline cache in under a second), the RENDER_STATS windows after `MAP_VARIANT using
off=X ... frame mask X` only; uncapped (`max_fps = 0`: at the playtest's 300 cap the clear windows idled the GPU and wandered
+-0.3 ms). University spawn, 1440p, MSAA 4, RTX 4070 Ti SUPER, CE playtest config, intensity 10, each figure two runs within 0.03 ms:

| | Clear | Cloudy | Snow | Rain |
| --- | --- | --- | --- | --- |
| CE main 2347759e | 2.37 ms | 2.74 ms (+0.37) | 3.26 ms (+0.89) | 3.64 ms (+1.27) |
| after (this change) | 2.37 ms | 2.68 ms (+0.31) | 3.19..3.22 ms (+0.83) | 3.41 ms (+1.04) |

What makes Rain 10's cost (A/B on the base set with `SKATE3_WEATHER_PARTS`, each part's runtime work): the reflections' march ~0.20 ms,
the puddle field with its puddles' longer march ~0.11, the rest of the wet ground ~0.15, the picture copy and depth resolve ~0.10,
the sky-cover lookups ~0.03, the drops ~0.06; the cloud fallback, ripples, bump and the overcast relight ~0 each. Snow 10: the layer's
march ~0.16 ms, the burial ~0.01.

The changes (the picture is the same: the rain still with the new rain variant is pixel-identical to the base set; against CE main
0.04 % of the pixels, single scattered ones in the reflections, the march's rounding):
- **Variant split** (the most of it): map.frag `OFF_WEATHER_WET` (the wet ground: its film, puddles, ripples, reflections; off without
  wet ground or After Rain's puddles) and `OFF_WEATHER_SNOW` (the lying snow: its cover, layer march, prints, the characters' burial;
  off without lying snow), set by vk_renderer.cpp map_frame_off like the other bits. Rain's variant leaves out the snow's code, snow's
  and Cloudy's the rain's (world variant binaries 1.30 MB -> 1.26 / 1.25 / 1.22 MB; the register counts stay 144..149, clear 128:
  `SKATE3_SHADER_STATS=1`).
- **The reflections' history**: a picture / depth pair per frame slot (the frame in slot f writes pair f, reads pair 1 - f with that
  pair's own view-projection and validity); multisampled with no park post effects or AO, the scene pass resolves its depth straight
  into the pair (MIN, as before) and only the picture is copied (no depth copy).
- **Work the picture never shows, skipped**: the puddle field where the ground is not level enough for it (normal y <= 0.965), the
  whole reflection set-up where film x 0.85 cannot pass the 0.03 cut, the cloud fallback where the picture has the whole reflection,
  the ripples' cells whose rings cannot reach the pixel, the march once a segment starts at 45 m (found is 0 there); the march steps
  the clip position linearly (c0 + cr t).
- `SAMPLE_ZERO` for the pair's resolve was tried and dropped: it shows thin things (the string lights) in the reflections (0.6 % of
  the pixels) for no measurable gain.

## Sound pack

On the user's word (2026-12-05, "Yes, download them"): BigSoundBank's CC0 recordings by Joseph Sardin (https://bigsoundbank.com, licence
page droit.html), downloaded as OGG through the site's own download button: Thunder, Thunder #2..#11 and Rain on concrete. Cut with
ffmpeg (session notes `ce-weather-tools`): each thunder from just before its onset to its -30 dB point + 1 s, faded, peak-normalised to
-3 dBFS; sorted by attack and brightness into near cracks (#4, #3, #6, #5, #2: assets/audio/weather/thunder_near_1..5.ogg) and far
rumbles (#8, #9, #11, #1: thunder_far_1..4.ogg); a 20 s rain loop from 30 s into the recording with a 2 s equal-power crossfade
(rain_loop.ogg); OGG Vorbis quality 1, 48 kHz mono, 892 KB in all. In the Weather pack (below), decoded once with stb_vorbis v1.25
(third_party/stb_vorbis, public domain or MIT, built into the exe). Licences: docs/licenses/BigSoundBank-weather-sounds-CC0.txt,
docs/licenses/stb_vorbis-MIT-or-public-domain.txt. No sound from any game.

## The Weather pack

User, 2026-12-05: "add this as a sce pack where it stores the resources and shaders so that the exe doesnt grow too much" and "doesnt
need to be encrypted like tas just dont wanna share the files with the exe". The exe carries neither the recordings nor the drops' and
the bolt's shaders: they are `Weather.sce`, a plain launcher mod of type `weather` (docs/MODDING.md "Weather pack"):

    info.json, thumb.png           assets/mods/weather
    mod/shaders/*.spv              weather_fall.vert / .frag, weather_bolt.vert / .frag, weather_splash.vert / .frag (1.1.0 on, optional:
                                   the wheels' spray) compiled to SPIR-V (renderer/CMakeLists.txt)
    mod/sounds/*.ogg, LICENSE.txt  assets/audio/weather, docs/licenses/BigSoundBank-weather-sounds-CC0.txt

The build (tools/deck_viewer/CMakeLists.txt, target skate3_weather_pack, built with the exe) assembles it in `<build>/weather_pack`, zips
it to `<build>/Weather.sce` and copies it beside the exe (`weather\weather`, which a dev run reads). The launcher installs the .sce and
at every launch copies the enabled pack into `gamedata\weather\<id>` (launcher/backend/weather.py, as cosmetics / FX packs / TAS keys);
the playtest layout passes that folder as `--weather-dir`. The game (tools/deck_viewer/weather_pack.hpp) reads the first folder there
whose info.json says `"type": "weather"`, once a process: the four SPIR-V go to the renderer (render::set_host_weather_shaders; the drops'
and bolt's pipelines are made from them the first time the weather is on, vk_renderer ensure_weather_pipelines), mod/sounds to
weather_sounds::load. The log says `WEATHER pack "Weather" 1.0.0 from ... (shaders yes, sounds yes)`.

Without the pack the setting still works for what is in the world shader (the overcast, the clouds, the snow cover, the wet ground and
its reflections, the flashes): nothing falls, no bolt is drawn and it is silent; the log says `WEATHER no Weather pack`.

## Checked

All hidden (`--hidden`, scratch profiles, Easy), the CE playtest's config.ini and the user's skater (a copy of the playtest profile,
`--physical-skater --saved-skater`), the map's normal spawn and the game camera, 2560 x 1440 with MSAA 4 (the playtest's default).
Run script and logs: the session notes folder `ce-weather-tools\wx_run.ps1`.

- **Simulation unchanged:** research/demo/clip_ride.txt (`--script-live --state-hash`, University): the 1300 per-tick state hashes of
  the board's bodies and the skater's parts are identical in Clear, Thunderstorm 10 with a forced strike (its thunder event fired) and
  Snow 10.
- **Thunder heard:** `--audio-out wav:` capture of a Thunderstorm 8 with a strike forced 800 m ahead at 3 s: the rain bed from the
  scene's start, the thunder rising 2.33 s after the flash (800 / 343) about 10 dB over the ambience, no clipped sample.
- **Thunder delay:** a strike forced 500 m away fired its thunder 1.458 s after the flash (500 / 343); ctest `weather_system` checks
  300 m / 1715 m / 4000 m to a frame, the ramps, that only a thunderstorm makes lightning, one clock = one storm whatever the seed,
  a replay played back to front showing the same flashes and bolts at every tick (no thunder backwards or paused), the clock's
  20-minute wrap, and the bolt's shape.
- **Settings:** ctest `mods_builtin` (tests/rendering/mods_check.cpp): ten built-in mods, the Weather entry greyed out with the
  overhaul off and opening its page with it on, Sky & Fog without weather rows; the Weather page's rows within the viewport, each kind in
  menu order published and saved, Random Weather over 120000 s of frames (a change every 1.2..2.8 minutes, never the same twice, every
  kind seen, snow under a tenth and under half as often as rain), Random off keeping the weather, Weather off with the overhaul on.
  Earlier (in the overhaul): Weather and Weather Intensity on Sky & Fog within the viewport,
  Clear by default, Right steps Snow / Rain / Thunderstorm (published and saved as `weather s:rain`), the intensity slider, wrap to Clear.
- **Worlds** (screenshots): University and DownTown (Skate 3), San Vanelona (Skate 1, `SanVanelonaSkate1.skate`, config `skate1_data`),
  New San Van (Skate 2, `SanVanelona.skate`, config `skate2_data`): snow lying, rain and wet ground, clouds over each world's own sky.
  Found on the way: Skate 2's lightmaps read near zero at this point (its light is in the terrain colour: a flat overcast is used there),
  Skate 1's carry the surface's own darkness (the snow takes the sky's light on open ground whatever they say), and Skate 1 / 2 draw at
  world exposure 1 (the snow's light is in Skate 3's scale). A custom HDRI (the user's `Aurora Dark Night Clouds.exr`) with rain.
  Custom maps (Blender) were not run: they are lit live (FLAG_HOST_SUN_LIT, host_dynamic_light's overcast) and their materials are
  ordinary world receivers.
- **Validation:** every run `validation_messages=0` (the layer counts its messages in hidden runs too).
- Diagnostic `SKATE3_WEATHER_DEBUG=1`: open to the sky green / under cover red, upward blue (the occlusion map at work); `=2`: the light
  level the snow takes (red where the baked relight did not run); `=3`: the wheels' track map (red; green where it is live, stripes
  4 m apart across its square).
- **2026-12-05 round** (the user's playtest notes): University, the clip_ride script (`--script-input research/demo/clip_ride.txt
  --script-live`): Snow 7 with `--fixed-camera 296.5,76.2,-430 294.4,74,-422` at frame 330 shows the two wheel lines along the ride
  (`=3` confirms the map); Rain 7 at frame 165 (4.9 m/s): about 100 spray drops alive, flicking up round the wheels; Rain 7 with
  `--fixed-camera 293,77.5,-425 280,76,-404`: the ramp down to the stairs wet in patches, puddles only on the flat; Snow 7 `=1` from
  `--fixed-camera 300,92,-445 286,74,-412`: no covered stripes under the rails, benches or lamp arms (only the tree's canopy and the
  building's overhang cover); the canopy's edge ragged, no 16 cm steps. ctest weather_system (the track map, the spray).

## Baked reflections (trial: branch `baked-rain-reflections`, 2026-12-17; University only)

User, 2026-12-17: "scope time needed for you to generated nice high quality baked reflections for the rain, it would get packed into
the games file, you could make it work with the dynamic lighting by sampling the word brightness hdri average color and sun color
multipied by the reflections", then "Build the trial" and "we also wanna add these reflections to the shiny items when graphics
overhaul is on".

**2026-12-18, after the trial** (user: "keep going on the baked reflections", then, after a session in the test folder:
"honestly im not sure if this is even worth it seems to be worse performance", and, told what the session's own bake had cost them
(last point below): "eh seems good merge it"). Merged into CE main that day. The text below is the trial's of 2026-12-17 except
where this paragraph says otherwise. A world shows baked reflections only where its pack exists: no pack, no change.
- Probe size: the same rain stills with the University pack at 512, 256 and 128 a probe (the smaller packs are the 512 pack's own
  lower mips) show no difference, the probes' own pictures and the placed live cube alike (mean difference about 3 of 255, what two
  runs of one size differ by: rain streaks and ripples). The bake's default is now 128 (`SKATE3_BAKE_SIZE`; 31 KB a probe, was
  511 KB), boxed down from the 512 sample (reflection_probes.hpp `halve`, `bake_probe(..., fine)`).
- Reach: `SKATE3_BAKE_REACH` (150 m; 100000 = the whole connected ground). University whole: 2,381 probes, 74 MB, 491 s for the
  run. DownTown whole: 3,267 probes, 102 MB. Industrial was past 124 MB when the bake was stopped. Both finished packs are in the
  main checkout's `local\cache\reflections` (not in git). 24 more maps were queued (`SKATE3_WORLD_LIST=1` prints them): at
  these sizes all worlds come to roughly 0.5 to 0.8 GB.
- The distance view takes Skate 1's and Skate 2's sky domes (FLAG_SKATE2_SKY) as sky. tools/bake_reflections.py: `--size`, `--reach`.
- In motion: the camera walked the University spawn plaza to and fro across two probe cell borders in rain, 60 stills each with
  the probes' own pictures and with the default look: no seam or pop found. `--validation` with the whole pack: 0 messages.
- Checked before the merge: full build, ctest -E world_query_candidate 260 / 260.
- **Not done**: the other maps' packs (only University's and DownTown's exist, in the main checkout's cache folder: no playtest or
  test folder has them); where the packs ship (with the game, or baked on each PC); a cost measurement on a quiet GPU with Live
  Reflections on / off (the one taken on 2026-12-18 ran beside the user's own game: the same setting measured 4.8 ms and 10.2 ms minutes apart,
  so it says nothing). The cost known is the trial's quiet pair below (+0.04 ms in rain, +0.11 ms facing glass, 1440p).
- **Why the user's session felt slower** (their test folder log, 12:00 to 12:13): this session's bake was rendering uncapped on
  the same GPU the whole time; the test folder's build (781519) is from before the shader compile change, so its sets compiled
  for 40 s, 128 s and 259 s while they played; and only University has a pack there (Industrial and Skate 1's San Van, three of
  their four visits, had none, so the probes did nothing in them).

**What it is.** Probes: the world as seen from points over the ground, baked once by the game itself, read where a reflection has
no on-screen picture to take. Code: renderer/include/skate3/render/reflection_probes.hpp (the file's layout and the bake's picture
work, no Vulkan; ctest `reflection_probes`), vk_renderer.cpp (`==== baked reflections ====`), map.frag (host_probe_hit,
host_probe_lit, s3_host_live), tools/deck_viewer/main.cpp (the bake), tools/bake_reflections.py (runs it).

**The pack** (`local/cache/reflections/<Map>.s3probes`; a test or playtest folder: `gamedata\cache\files\local\cache\reflections`):
a 48-byte header, a grid of nodes (its probe or none, the probe's eye height), then the probes. A probe is three 512 x 512 BC1
pictures with mips, 511 KB: 0 the lit world (display values: the game's own lighting, clear weather, no HOST lighting, 0 EV), 1 the
`--map-view lightmap` picture of the same (sun / shade), 2 the distance as 8 / (8 + metres), the sky 0. All three in one mapping: a
hemi-octahedron of the direction shifted up by 0.3, so the picture also holds what lies up to 17 degrees below the probe's horizon
(the foot of a wall seen from 1.5 m up). BC1 by a range fit (the box of each block's colours).

**The bake** (`SKATE3_BAKE_REFLECTIONS=<file>`, with `SKATE3_BAKE_SPACING` (24 m) and `SKATE3_BAKE_AREA=x0,z0,x1,z1`):
- Nodes on a 24 m grid, spread over the ground from the spawn and this world's Challenge Map places: a node joins its neighbour's
  ground (a collision ray down) when that lies within 6 m of its height and 150 m of a place; a probe where 1.9 m over it is free.
  `<file>.nodes.png` is a picture of them. University: 759 probes from 11 places (50 x 62 nodes from -696, -960), 380 MB.
- At each probe the camera stands 1.5 m up and is the stream focus; once the world's textures round it have streamed in
  (DebugViewer::world_stream_settled, 10 s at most) the renderer's Live Reflections cube (512 a face while baking, drawn whatever
  the setting) is read back three times, nine frames after each change of view: lit, lightmap, and the new distance view
  (MapView::distance, map.frag VIEW_DISTANCE). Capture::reflect_cube is the read-back.
- It waits for the world's own shader programs (VulkanRenderer::map_shaders_final): a first boot after a new build draws the
  start-up set for a minute or more, and a bake on it would hold the old look. The bake's own scene never reads the cube it bakes
  from, so the frame mask stays one for the whole run.
- 759 probes took 244 s in all (41 s of it the shader compile), about 46 frames a probe, hidden, uncapped, 640 x 360.

**At run time** (vk_renderer.cpp update_probes / record_probe_upload / write_probe_uniform; map binding 26):
- The 7 x 7 nodes round the camera are kept in a BC1 array of 49 slots x 3 layers (26 MB; one 4 x 4 layer without a pack). A
  node's slot is its x and z modulo 7, so a node entering the block takes the slot of one that left and the shader finds the slot
  itself; the frame block (host_probe_grid / _window / _slots) says which node each slot holds and its eye height. One probe a
  frame, nearest first, read on another thread and copied into the array before the scene pass. Nothing is read while nothing
  shows them (no Live Reflections and no wet ground).
- **host_probe_hit**: the nearest loaded node of the four round the pixel; the reflected point by the probe's own distances, three
  rounds of `t = t x seen distance / distance reached`. Its say fades from 45 to 70 m from the camera (host_probe_reach: the block
  ends at 72 m).
- **With Live Reflections** (on by default with the Graphics Overhaul): the live cube is read toward that point from the camera,
  not along the reflection as if the surface stood at the camera. So the cube's own picture (this frame's light, lamps at night
  included) is put where the reflection belongs. This is the wet ground's source where its on-screen march finds nothing, and
  every shiny material's lookup: the world programs' s3_world_cube_grad / _lod and the stand-in's cube all go through s3_host_live
  (once a pixel: the point is kept between a program's lookups).
- **Without Live Reflections**: the wet ground takes the probe's own picture (host_probe_lit) where it used to take the clouds
  alone: relit by what lights the point now over its baked light (Dynamic Lighting: host_dynamic_light with the sun's and the
  sky's colour, a custom sky's too, facing the probe; else the overcast's ratio as the world's own pixels take it), by the HOST
  user exposure, then veiled by the fog and the weather's haze. The shiny materials keep the game's own cubes there (the setting's
  meaning).
- Where a probe saw the sky, or without a probe: as before (the cube along the reflection, or the clouds).
- `SKATE3_WEATHER_PARTS` 16384: no probes; 32768: the probes' own pictures where the live cube would be read (A / B aids, in any
  weather).

**Seen** (University spawn, rain 8, the dev exe with the test folder's config; stills in the session notes folder `probes`):
- With the on-screen reflection switched off (`SKATE3_WEATHER_PARTS=1`) the puddles still mirror the bridge, the trees and the
  buildings, in the right places.
- Looking down at the ground ahead: before, the film showed trees about twice the size of the real ones above them (the cube read
  along the reflection); now they are the real ones' size, under them, and the join with the on-screen reflection does not show.
- The probes' own pictures came out darker than the scene in rain until they took the haze; with it the reflection's mean
  colour is within 1.5 % of the live cube's (looking down, the on-screen reflection off: 76.0 / 72.1 / 67.3 against 76.8 /
  73.2 / 68.4 of 255).
- Live Reflections off (the Graphics Overhaul's row; storage `live_reflections b:0`): the film used to show the clouds' grey
  where the march found nothing, now the cliff and the trees. With Dynamic Lighting on as well: the same, in that light's tone.
- The shiny materials (the glass building and the reflective floor 50 m from the spawn, clear weather, eye 275, 77.5, -428
  looking at 236, 80, -439): 13 % of the building's pixels change (over 8 of 765), by little: from the ground most glass
  mirrors the sky or far hills, where the reflected point is the same either way. No break or seam seen.
- Cost (University spawn, 2560 x 1440, the user's settings, uncapped, the median of 46 windows a run, `SKATE3_WEATHER_PARTS`
  16384 against 0): rain 8, the scene pass 1.68 ms without the probes and 1.72 ms with them; clear weather facing the glass
  building, 1.21 ms and 1.32 ms. That is the one pair taken while the GPU was quiet; two more pairs ran beside other GPU work
  (1.8 to 5 ms either way) and say nothing.
- `--validation`: the first run named a real fault of this change (the descriptor pool counted 15 extra sampled images a set,
  binding 26 is the 16th: map_extra_sampled_images); 0 messages after.

**Limits / not done** (a trial):
- University only, and only within 150 m of its spawn and its ten Challenge Map places (759 probes, 380 MB): outside that
  nothing changes. The whole district at this spacing would be about 4,000 nodes (2 GB at 511 KB a probe): the pack needs a
  smaller probe (the distance layer alone is what Live Reflections uses) or a coarser grid before every world is baked.
- The pack is a file beside the game's caches, not in the Weather pack or the exe. It holds pictures of the game's world: where
  it ships (a pack, or baked on each player's PC at first use) is the user's call.
- The nearest probe alone is read (no blend between probes): none of the stills shows a seam, a moving camera was not looked at.
- A probe keeps no lamps: with Live Reflections off the probes' pictures at night are lit by the sky's level alone.
- Characters, cars, props and park pieces are in no probe and in no live cube: they reflect only through the on-screen march.
- The bake follows the ground by collision rays and joins nearly every node inside the 150 m (roofs and yards too).
- Skate 1 / 2 worlds: the bake's distance view tests Skate 3's sky flag only; their sky domes would read as far walls.

## Not done / limits

- The skater's clothes do not get wet or snowy (optional in the brief; left out).
- Snow lies on the static world only: dropper props, DMOs and park pieces placed in the editor stay clear (they are drawn as props).
- The reflection is one frame late and only of what is on screen; where it leaves the screen it shows the live cube / the clouds.
- The occlusion map covers 160 m round the camera; beyond it everything counts as open (far roofs in the haze).
- The Replay Editor's graphics (replay/studio): its overhaul Off is clear weather; Game and its own settings keep the game's weather (the
  editor has no weather row of its own).
