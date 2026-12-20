#version 450
#extension GL_EXT_nonuniform_qualifier : require
#extension GL_GOOGLE_include_directive : require
#ifndef SKATE3_NO_SUBGROUP_VOTE
#extension GL_KHR_shader_subgroup_vote : require
#extension GL_KHR_shader_subgroup_arithmetic : require
#extension GL_KHR_shader_subgroup_quad : require
#endif
#if defined(SKATE3_NATIVE_CHARACTER) || defined(SKATE3_NATIVE_WORLD)
#extension GL_EXT_spirv_intrinsics : require
#endif
// Unsupported world families retain the diagnostic approximation: (albedo over-composited with the
// embedded decal by decal alpha) x lightmap x exposure, in the textures' stored
// (gamma) space, plus a partial family-13/16 glass response from the existing
// retail reference (docs/rendering/GLASS.md). Supported native world programs
// instead execute the original translated normal/detail/specular/reflection ALU.
// Full vertex/runtime input, sampler, target and fog parity remain incomplete.
// Built as two SPIR-V variants (renderer/CMakeLists.txt, SKATE3_MAP_SPLIT): world (SKATE3_NATIVE_WORLD only: the district, merged
// skate.Park objects, dropper props) and character (SKATE3_NATIVE_CHARACTER only: skater, board, living-world actors, hair). Each
// map pipeline compiles the variant its draws need (docs/rendering/WORLD_MATERIALS.md "Map shader variants").
layout(set = 0, binding = 0) uniform texture2D textures[];
// Three uvec4 per material: [albedo, lightmap, alpha mode, cutoff bits],
// [decal, normal, specular, flags], [family, environment cube, reserved, reserved].
layout(set = 0, binding = 1, std430) readonly buffer Materials { uvec4 materials[]; };
// ==== world bank ==== the world materials' 96-word input rows (row = material - 1; vk_renderer.cpp map_world_bank): the same words
// as the bank texture a material names, read as a load where s3_world_word fetched a texel a word (research/SHADER_LEAN.md 3).
layout(set = 0, binding = 25, std430) readonly buffer WorldBank { uint world_bank[]; };
// 0 repeat trilinear aniso (base/decal/specular), 1 lightmap clamp bilinear mip 0, 2 environment cube.
layout(set = 0, binding = 2) uniform sampler samplers[4];
layout(set = 0, binding = 3) uniform textureCube environment_maps[]; // [0] = white
// Skate 3 dynamic shadows and deck occlusion (research/SHADOWS.md).
layout(set = 0, binding = 4) uniform texture2D shadow_atlas_depth;   // shadowAtlasDepth: 1536x512 D24 cascade atlas
layout(set = 0, binding = 5) uniform texture2D shadow_atlas_blurred; // shadowAtlasBlurred: k_16_16 (depth, coverage)
layout(set = 0, binding = 6) uniform sampler shadow_point_sampler;   // TU3 8307E02C: point, BORDER, white border (RECOVERED)
layout(set = 0, binding = 7) uniform sampler shadow_border_sampler;  // TU3 8307E024: linear, BORDER, black border (RECOVERED; alpha I)
layout(set = 0, binding = 8) uniform texture2D board_occlusion;      // globaltextures.rx2 board_occlusion.Texture
layout(set = 0, binding = 9) uniform sampler board_sampler;          // bilinear clamp (INFERRED)
layout(set = 1, binding = 0, std140) uniform ShadowFrame { // set 1: the frame block alone (vk_renderer.cpp ==== texture limits ====)
    vec4 csm_row0[3];   // CSM_Mat_Row0[0..2]: cascade-0 x row, cascade 1/2 (scale.xy, offset.xy)
    vec4 csm_row1;      // CSM_Mat_Row1: cascade-0 y row
    vec4 csm_row2;      // CSM_Mat_Row2: height-ramp depth row
    vec4 self_bias;     // g_CSMSelfBias (characters)
    vec4 blur_bias;     // g_CSMBlurBias (environment)
    vec4 deck_row[3];   // f_Deck_Matrix_row1..3, rebased to world space (HOST)
    vec4 deck_params;   // f_DeckAO_Params
    vec4 deck_colour;   // f_DeckAO_Colour
    uvec4 flags;        // x shadows, y deck occlusion
    vec4 view_light; // g_ViewDotLight
    vec4 water_pca[7];
    vec4 water_time;
    // Living world look slots (FrameParams::actor_looks): i_colorize_red, i_colorize_blue, (opacity, 0, 0, 0).
    vec4 actor_look[3 * 128];
    // Create-A-Skater live stamp placement (FrameParams::cas_graphics): per zone (a, b, c, live), (d, e, f, 0).
    vec4 cas_graphic[10];
    // skate.Park item state 1 (`highlight` technique 0xBD398D6F): i_params[1] = skatepark_presentation selection[1] rgb, 0x82869008.
    vec4 park_highlight;
    // x: RenderMan+0x34786 (the world's IsSkatePark, 8279EBA0): DMOs (bank word 26 = 1) use `skatepark` (word 27) and its item
    // techniques; clear, `default` (dynamicobject*_defaultPS, word 24).
    uvec4 park_flags;
    // WorldShadow_MatRow[0..2] (research/SHADOWS.md 8): clip x, clip y and height-ramp depth rows of the static world-shadow map
    // (the WorldShadowView matrix, 827F82F8); zero while its pass is off.
    vec4 world_row[3];
    // Park-world set (research/SHADOWS.md 9): CSM_Mat_Row0_Exp[0..1], CSM_Mat_Row1_Exp, CSM_Mat_Row2_Exp (the far set's rows, zero
    // while it is off), g_CSMExpBias (S+224), g_DynamicShadowColour / g_ExponentialShadowColour / g_SelfShadowColour (S+256..S+288).
    vec4 exp_row0[2];
    vec4 exp_row1;
    vec4 exp_row2;
    vec4 exp_bias;
    vec4 dynamic_shadow_colour;
    vec4 exp_shadow_colour;
    vec4 self_shadow_colour;
    // The characters' `skatepark` programs (research/SHADOWS.md 10): g_skateparkProjectedTransform[0..1] of the world's projected
    // lightmap (TheProjectedLightMapManager 828101C0), its texture id in park_flags.y (0 = none: the white slot).
    vec4 park_projected[2];
    // HOST user exposure (FrameParams::user_exposure, 2^EV; not a TU3 input) for the stand-ins below that do not read the frame
    // exposure (pc.extra.z, which already carries it for every native program): x the linear scale, y its square root. (1, 1) = retail.
    vec4 host_exposure;
    // HOST mod (render/host_sky.hpp): the custom HDRI sky. x on, y rotation (radians about +y), z radiance scale (x the user exposure),
    // w sky lighting; host_sky_sh: its irradiance SH (rgb, A_l L_lm), [0].w = 1 / luminance of the mean irradiance. Zero = retail.
    vec4 host_sky;
    vec4 host_sky_sh[9];
    // HOST mod: x Dynamic Lighting (the lightmap off, world receivers lit live), y its shadow rule (0 the baked lightmap's, 1 the
    // world-shadow map, 2 none), z the custom sky's upper-hemisphere median (file units, host_sky_level), w the shadow rule of
    // FLAG_HOST_SUN_LIT materials (custom maps: 1 the world-shadow map, 2 none); host_sun: toward the sun.
    vec4 host_light;
    vec4 host_sun;
    // HOST mod: the custom sky's sun irradiance (rgb, file units; 0 = no sun) and w its scale without the user exposure.
    vec4 host_sky_sun;
    // HOST mod Street Lamps: x the lamps in host_lamps, y the mode (0 off, 1 auto, 2 on), z the brightness, w the heads in
    // host_lamp_heads; host_lamps: the lamps nearest the camera (xyz, w their weight: heads x distance fade); host_lamp_heads: the
    // nearest heads (xyz, w their fade) for the glow (render/host_sky.hpp, vk_renderer.cpp).
    vec4 host_lamp_params;
    vec4 host_lamps[64];
    vec4 host_lamp_heads[64];
    // per host_lamps entry: a spotlight's direction x its size (xyz) and cone cosine (w); a lamp (all round): w = -(1 + its size)
    vec4 host_lamp_dirs[64];
    // HOST mod Live Reflections: x 1 while the live cube (binding 15) is complete and in use.
    vec4 host_reflect;
    vec4 host_water_planes; // count, then waterline heights in atlas order
    // HOST mod Atmosphere: x fog (0 off, 1 light, 2 medium, 3 heavy), y Subsurface Skin (0 off, 1 on), z light bloom strength
    // (0..2, 1 the default); w Surface Detail (1 on: custom maps' normal, mask and height maps, host_detail in main()).
    vec4 host_atmos;
    vec4 host_skater_bounds; // xyz centre, w fit radius, zero when no lamp casting
    uvec4 host_lamp_shadow_indices; // light indices plus one, zero for unused tiles
    vec4 host_lamp_shadow_near;
    mat4 host_lamp_shadow_transform[3];
    vec4 host_glows[16];        // HOST (custom maps): an emissive object's halo: xyz centre, w radius
    vec4 host_glow_colours[16]; // rgb its colour (brightest channel 1), w its Emission Strength
    vec4 host_glow_params;      // x custom halos from the front, y All Mart sign lights from the back, z Foliage Season (5 Cherry Blossom), w Surface Detail (1 on)
    vec4 host_lamp_grid;        // local origin X/Z, inverse light and head cell sizes
    uvec4 host_lamp_cells[1024]; // 32 x 32 (==== optimize ====): light bits, then head bits
    vec4 host_halo_screen;      // framebuffer pixel to band scale
    uvec4 host_halo_masks[32];  // horizontal bands in xy, vertical bands in zw
    vec4 host_sun_temperature, host_lamp_temperature; // linear RGB at unit luminance, w = enabled
    uvec4 host_lamp_colours[16], host_head_colours[16]; // RGB9, colour override bit, two form bits
    uvec4 host_lamp_ranges[4]; // four half-metre ranges per uint, zero inherits size-based range
    // HOST Neon Indicators' light (vk_renderer.cpp, host_neon_light below): x the arrows, y a point's reach, z the softening
    vec4 host_neon_params;
    vec4 host_neon_arrows[6];   // xyz the arrow's centre, w its light's reach from there
    vec4 host_neon_colours[6];  // rgb its light per point (linear)
    vec4 host_neon_points[30];  // five points along each arrow's tube
    // per host_lamps entry, a custom map's Blender light: an area light's half width (xyz) and half height (w), a spot light's
    // Spot Blend (w); zero otherwise (host_lamp_reach)
    vec4 host_lamp_shapes[64];
    // ==== skate 2 world ==== (FrameParams::skate2_*) [0] g_FogK1 (w = 1: Skate 2's fog on), [1] g_FogColour, [2] / [3] Skate 2's sky
    // m_params[0] / [1] (WorldPainter's blend), [4].x = 1 when those are set. Zero outside San Vanelona.
    vec4 skate2_environment[5];
    vec4 host_ocean;       // ==== the ocean ==== x the sea plane, y 1 with a shore field (binding 19), z its cell size (m), w the lift to its waterline
    vec4 host_ocean_field; // its origin X / Z, its size X / Z (m)
    uvec4 host_water;      // the Water section: x 1 ocean, 2 shore foam, 4 caustics, 8 glitter, 16 whitecaps, 32 fine waves, 64 crest light,
                           // 128 Water Shader off (the game's own water: alone, the other bits 0);
                           // yz the planar reflection's size (Reflection Detail: the corner of each atlas tile it fills);
                           // w 1: Performance Mode's world shading (the translated world programs left out: OFF_PROGRAMS)
    // ==== weather ==== (render/host_sky.hpp HostWeatherFrame, vk_renderer.cpp write_shadow_uniform; research/modding/WEATHER.md)
    vec4 host_weather;        // x what falls (0 nothing, 1 snow, 2 rain, 3 thunderstorm), y the sky's weight 0..1 (the overcast or a sunny day's), z its clock (s), w lightning flash
    vec4 host_weather_ground; // x snow lying 0..1, y wet ground 0..1, z 1 = the previous frame's picture and depth are valid (SSR), w intensity 0..1
    vec4 host_weather_sky;    // rgb the clouds' colour (display space), w their cover 0..1
    vec4 host_weather_light;  // x the sun's scale (above 1 on a sunny day), y the sky light's, z the characters' light (linear), w greying of the sky light 0..1 (the overcast's)
    vec4 host_weather_flash;  // xyz toward the lightning, w its colour's blue
    vec4 host_weather_occl;   // the top-down weather occlusion map (binding 20): xy its origin X / Z, z 1 / its size (m), w 1 when drawn
    vec4 host_weather_occl_depth; // x its top (y, m), y its depth range (m)
    vec4 host_weather_fog;    // rgb the fog's colour under the weather (display space), w how much it replaces the fog's own colour
    vec4 host_weather_haze;   // the weather's own haze: x its reach (m), y its most 0..1 (0 = none), z where it starts (m)
    mat4 host_prev_view_projection; // the previous frame's view-projection (SSR: bindings 21 / 22 hold its picture and depth)
    vec4 host_weather_tracks; // the wheels' tracks in snow (binding 23, wrapped): xy its square's origin X / Z, z 1 / its size (m), w 1 = live
    vec4 host_weather_print;  // the shoe print (binding 24): x the width, y the length its texture covers (m), z its depth 0..1, w 1 = loaded
    vec4 host_weather_prints[256]; // the footprints (binding 23's G): xy the centre X / Z, z the heading (rad about +y from +z), w 1 left / -1 right
    vec4 host_weather_extra;  // x how much falls 0..1 (host_weather.y is the sky's weight), y how broken the cloud deck is (0 one deck, 1 scattered clouds), z a sunny sky's saturation 0..1,
                              // w After Rain's puddles 0..1 (its Wetness) on ground that has dried
    // the ground under the player's board (or under the walker) while snow lies (render/host_sky.hpp HostWeatherGround): what stands
    // in the snow's layer there is buried in it (host_snow_buries)
    vec4 host_snow_ground;    // xyz its normal (unit, up), w d: the ground is n . x = d
    vec4 host_snow_reach;     // xy round world X / Z, z within (m), w 1 = known
    vec4 host_other_decks[24]; // ==== online ==== the other players' boards' f_Deck_Matrix rows, 3 a board (vk_renderer.cpp)
    uvec4 host_other_deck_count; // x how many
    uvec4 host_weather_parts; // x SKATE3_WEATHER_PARTS (diagnostic, each part's cost): 32 no sky-cover lookups (open), 64 no wet
                              // ground, 128 no overcast relight, 1024 no cloud fallback, 2048 no ripples / bump, 4096 no puddle
                              // field, 8192 no march through the snow's layer (vk_renderer.cpp weather_parts_off)
    // HOST Graphics Overhaul fog look (render/host_sky.hpp HostLighting::FogLook): x density, y start (m), z brightness, w 1 = changed
    // (0: the fog exactly as before); host_fog_tint rgb a hue (display values), w 1 = tinted
    vec4 host_fog_look;
    vec4 host_fog_tint;
    // ==== baked reflections ==== (render/reflection_probes.hpp, vk_renderer.cpp write_probe_uniform) grid: the nodes' origin X / Z,
    // 1 / their spacing (m), 1 = a pack is loaded; window: the first node (x, z) of the 7 x 7 block kept loaded round the camera,
    // z 1 = the probes' own pictures where the live cube would be read (SKATE3_WEATHER_PARTS 32768);
    // slots: per slot (a node's x and z modulo 7) the node it holds (x, z), its probe's eye height (world y) and 1 = loaded
    vec4 host_probe_grid;
    vec4 host_probe_window;
    vec4 host_probe_slots[49];
} s3_frame;
// ==== skate 1 exposure ==== what Skate 1's programs and sky multiply their colour by besides the material's exposure.x: the
// frame's exposure (`pushed` = pc.extra.z x pc.extra.y, the caller's push block). Their colours are display values, so the HOST
// user exposure in it (a scale of light, host_exposure.x) counts by its square root (.y), as on this shader's other gamma-space
// outputs. (Here, outside the native-world block: the sky step of a build without the programs calls it too.)
float s1_frame_exposure(float pushed){
    return pushed*s3_frame.host_exposure.y/max(s3_frame.host_exposure.x,1e-6);
}

// ==== skate 2 world ==== Skate 2's per-vertex fog (the Rust port's compute_fog_factor, environment_shading.rs): f = clamp(distance x
// g_FogK1.x + g_FogK1.y, 0, 1)^g_FogK1.z; fog = g_FogColour x f + (0, 0, 0, 1). PS_Fog_Bloom_Tone then tones colour x fog.a + fog.rgb.
// Evaluated per pixel here (HOST: the world programs' vertex fog interpolated; the fog is smooth over a triangle).
vec4 s2_fog(vec3 position, vec3 eye) {
    const vec4 k1 = s3_frame.skate2_environment[0];
    float f = clamp(length(position - eye) * k1.x + k1.y, 0.0, 1.0);
    f = pow(f, k1.z);
    return s3_frame.skate2_environment[1] * f + vec4(0.0, 0.0, 0.0, 1.0);
}

vec3 host_source_colour(vec3 original, vec4 temperature) {
    return temperature.w == 0.0 ? original : temperature.rgb * dot(original, vec3(0.2126, 0.7152, 0.0722));
}

// The existing fixture and halo draw in display space. Preserve their intensity and use
// the same lamp chromaticity as the linear light cast on surfaces.
vec3 host_lamp_display_colour(vec3 original) {
    const vec4 temperature = s3_frame.host_lamp_temperature;
    return temperature.w == 0.0 ? original : sqrt(host_source_colour(original * original, temperature));
}
// shadowWorld 0x8AB5C317: the shadow manager's +36, the 512 x 512 D24 static world-shadow map (read as depth, point sampled).
layout(set = 0, binding = 11) uniform texture2D shadow_world_depth;
// shadowAtlasExponential: the shadow manager's +128 (827F7F90), the park far set's 1024 x 512 G16R16 log-space blurred depth.
layout(set = 0, binding = 12) uniform texture2D shadow_atlas_exp;
// Its sampler state 8307E028 (82CF5A10: linear, D3DTADDRESS_BORDER, white border; research/SHADOWS.md 9). Binding 6 is the depth
// receivers' 8307E02C (point, BORDER, white border) since round 12.
layout(set = 0, binding = 13) uniform sampler shadow_exp_sampler;
layout(set = 0, binding = 16) uniform texture2D host_lamp_shadow_atlas;
#include "paint_glow.glsl"
vec3 apply_painted_glow(vec3 base, uint texture_id, vec2 uv, vec2 dx, vec2 dy, bool clamp_uv) {
    const uint layer = painted_layer(texture_id);
    if (layer == 0u) return base;
    // A painted lamp bulb: glows only as lit as the street lamps, in the Lamp Temperature's colour.
    const bool lamp = painted_lamp(texture_id);
    const float lit = lamp ? painted_lamp_level() : 1.0;
    if (lit <= 0.0) return base;
    const vec2 pixel = paint_glow_pixel(uv,clamp_uv);
    vec4 core = glow_filtered(layer,pixel,clamp_uv);
    // A soft surface halo is kept independent of the stock post FX toggle. Screen gradients
    // keep the fringe visible at distance; limit the radius in texture space at glancing angles.
    const vec2 span = clamp((abs(dx) + abs(dy)) * 1500.0, vec2(1.5), vec2(5.0));
    const vec2 x = vec2(span.x,0.0), y = vec2(0.0,span.y);
    const vec4 inner = (glow_filtered(layer,pixel+x,clamp_uv) + glow_filtered(layer,pixel-x,clamp_uv)
                      + glow_filtered(layer,pixel+y,clamp_uv) + glow_filtered(layer,pixel-y,clamp_uv)) * 0.25;
    const vec4 outer = (glow_filtered(layer,pixel+(x+y)*2.0,clamp_uv) + glow_filtered(layer,pixel-(x+y)*2.0,clamp_uv)
                      + glow_filtered(layer,pixel+(x-y)*2.0,clamp_uv) + glow_filtered(layer,pixel-(x-y)*2.0,clamp_uv)) * 0.25;
    vec4 fringe = inner * 0.50 + outer * 0.35;
    if (lamp) {
        core = vec4(host_lamp_display_colour(core.rgb), core.a) * lit;
        fringe = vec4(host_lamp_display_colour(fringe.rgb), fringe.a) * lit;
    }
    // Blend the coloured emitter over the lit surface, so white or saturated signs cannot
    // clip away the paint. Preserve some pigment at the centre to feed the regular bloom.
    base = base * (1.0 - 0.46 * fringe.a) + fringe.rgb * 0.68;
    return base * (1.0 - 0.96 * core.a) + core.rgb * 0.88 + core.a * 0.12;
}
// HOST mod: the custom HDRI sky, equirectangular RGB9E5 (row 0 straight up); read only while s3_frame.host_sky.x is set.
layout(set = 0, binding = 14) uniform texture2D host_sky_map;
// HOST mod Live Reflections: the cube rendered around the camera, one face a frame (vk_renderer.cpp record_reflect_face), indexed
// by world direction.
layout(set = 0, binding = 15) uniform textureCube host_reflect_map;
// (every variant: board_part reads FLAG_WATER_SURFACE)
const uint FLAG_WATER_SURFACE = 1u << 27;
const uint FLAG_WATER_HORIZON = 1u << 28; // visual_material_flags::water_horizon: with FLAG_WATER_SURFACE only (else bit 28 is a board part)
const uint FLAG_WATER_OCEAN = 1u << 29;   // visual_material_flags::water_ocean: the sea, with FLAG_WATER_SURFACE only (host_ocean_colour)
// ==== weather ==== the top-down occlusion map (depth: 0 its top, 1 its top - range; vk_renderer.cpp record_weather_occlusion) and the
// previous frame's scene picture and depth (copied after its scene pass; the wet ground's screen-space reflections)
layout(set = 0, binding = 20) uniform texture2D host_weather_occlusion;
layout(set = 0, binding = 21) uniform texture2D host_prev_colour;
layout(set = 0, binding = 22) uniform texture2D host_prev_depth;
// the board's wheel tracks in lying snow (render/weather.hpp WeatherTracks: R 0..1, world-anchored and wrapped: sampled at world xz / its size)
layout(set = 0, binding = 23) uniform texture2D host_weather_tracks_map;
// the shoe print (the Weather pack's footprint.png: R the left sole pressed into snow, heel at the top, its inside on the right)
layout(set = 0, binding = 24) uniform texture2D host_weather_print_map;
// ==== baked reflections ==== the probes round the camera: three layers a slot (the lit world, its lightmap, its distance)
layout(set = 0, binding = 26) uniform texture2DArray host_probe_map;
#ifdef SKATE3_NATIVE_WORLD
layout(set = 0, binding = 18) uniform texture2D host_water_reflection;
layout(set = 0, binding = 19) uniform texture2D host_ocean_shore; // ==== the ocean ==== R: the distance to the shore (m / 16)
#endif
// Set in main(): the live cube replaces every reflection cube lookup. Off in the capture pass itself (pc.camera_position.w = 1),
// which keeps the retail cubes: the cube is never read while it is drawn.
bool s3_host_live_reflect = false;
// ==== reflection source ==== Baked Cube Maps (host_reflect.y, never beside the live cube): the cube lookups read the baked
// probes over the game's cube maps (s3_host_baked)
bool s3_host_baked_reflect = false;
// The world programs' cube coordinates are the retail cubes': the world reflection with z negated (the game's left-handed cube
// convention; the reference lookup in main() reads vec3(-r.x, -r.y, r.z) with r = reflect(to_camera, n), the reflection negated).
// The live cube is in world directions. (The first version negated x and y: every lookup pointed the opposite way, into the wall
// behind the glass; user test.)
vec3 s3_host_reflect_dir(vec3 p) { return vec3(p.x, p.y, -p.z); }

layout(push_constant) uniform Push {
    mat4 view_projection;
    vec4 camera_position;
    uvec4 mode;
    uvec4 extra;
} pc;

layout(location = 0) in vec2 uv;
layout(location = 1) in vec2 lightmap_uv;
layout(location = 2) flat in uint material;
// HOST performance (research/PERFORMANCE.md "Frame feature variants"): the HOST feature blocks this pipeline leaves out because
// the frame's settings switch them off for every pixel (vk_renderer.cpp map_frame_off sets each bit from the frame block, by the
// same test as the block's own condition below). 0, the default: every block, as before. A block left out could not have run in
// that frame, so the picture is the same; the shader without it needs fewer registers and the GPU runs more pixels at once (the
// University spawn by day with the overhaul's defaults: the world opaque pass ~20% faster).
layout(constant_id = 1) const uint s3_frame_off = 0u;
// ==== per-program pipelines ==== (research/SHADER_LEAN.md 7) a pipeline compiled for ONE translated world program: its id, so the
// driver drops every other case of s3_native_world_program at the specialisation. 0: every program, as before.
layout(constant_id = 2) const uint s3_only_program = 0u;
// ==== program census ==== (research/SHADER_LEAN.md 31; user 2026-12-18: "compilation seems to take a while even on my cpu") the
// world programs this set is compiled with: bit (program id modulo 256) of these eight words, set for the programs the loaded
// map's materials name (vk_renderer.cpp map_programs, bank words 24 / 27). The generated switch (s3_native_world_program) tests
// each case's own id against them, so the driver drops the programs no material of the map runs: a set is ready in the time of
// those alone. All ones, the default: every program, as before (the base set and the stand-in). Two ids on one bit keep both.
layout(constant_id = 3) const uint s3_programs_0 = 0xffffffffu;
layout(constant_id = 4) const uint s3_programs_1 = 0xffffffffu;
layout(constant_id = 5) const uint s3_programs_2 = 0xffffffffu;
layout(constant_id = 6) const uint s3_programs_3 = 0xffffffffu;
layout(constant_id = 7) const uint s3_programs_4 = 0xffffffffu;
layout(constant_id = 8) const uint s3_programs_5 = 0xffffffffu;
layout(constant_id = 9) const uint s3_programs_6 = 0xffffffffu;
layout(constant_id = 10) const uint s3_programs_7 = 0xffffffffu;
bool s3_program_on(uint program) {
    const uint w = (program >> 5) & 7u;
    const uint word = w == 0u ? s3_programs_0 : w == 1u ? s3_programs_1 : w == 2u ? s3_programs_2 : w == 3u ? s3_programs_3
                    : w == 4u ? s3_programs_4 : w == 5u ? s3_programs_5 : w == 6u ? s3_programs_6 : s3_programs_7;
    return ((word >> (program & 31u)) & 1u) != 0u;
}
const uint OFF_DETAIL = 1u, OFF_REFINEMENTS = 2u, OFF_SKIN = 4u, OFF_LAMPS = 8u, OFF_SKY = 16u, OFF_GLOW = 32u, OFF_PAINT_GLOW = 64u,
           OFF_ATMOSPHERE = 128u, OFF_DYNAMIC = 256u, OFF_WATER_PLANES = 512u, OFF_LIVE_REFLECT = 1024u,
           OFF_OCEAN = 2048u, OFF_OCEAN_FOAM = 4096u, OFF_CAUSTICS = 8192u, OFF_GLITTER = 16384u, OFF_WHITECAPS = 32768u,
           OFF_FINE_WAVES = 65536u, OFF_CREST = 131072u, // the Water section's parts (host_water.x)
           OFF_PROGRAMS = 262144u, // ==== performance mode ==== the translated world programs but the sky's (host_water.w & 1)
           OFF_WEATHER = 524288u, // ==== weather ==== every weather block (host_weather.y == 0)
           // ==== weather ==== its two heavy blocks on their own (a rain frame's shader without the snow's, a snow frame's without the
           // rain's: fewer registers): the wet ground (host_weather_ground.y, host_weather_extra.w; its reflections, ripples, puddles)
           // and the lying snow (host_weather_ground.x; its cover, the layer's march, the prints, the characters' burial)
           OFF_WEATHER_WET = 1048576u, OFF_WEATHER_SNOW = 2097152u;
// TU3's sky effect program (sky_defaultPS): Performance Mode keeps it, and the water's (s3_performance_keeps)
const uint S3_SKY_PROGRAM = 1084421269u;
// the plain path's light L (lit^2 x the exposures) brought to the programs': LIGHT x L^CONTRAST (fitted, see its use)
const float S3_PERFORMANCE_LIGHT = 0.28, S3_PERFORMANCE_CONTRAST = 0.84;
bool s3_on(uint block) { return (s3_frame_off & block) == 0u; }
// ==== performance ==== (research/PERFORMANCE.md section 16) the lean world pipeline (vk_renderer.cpp mp_world_lean): the world
// opaque pipeline compiled with these bits too, for the clusters whose material is none of these (DrawCluster::full_class: not
// water, not the sky, not a glass family), so the code only they run is left out. No frame's mask (map_frame_off) has them.
const uint S3_CLASS_NO_WATER = 4194304u, S3_CLASS_NO_SKY = 8388608u, S3_CLASS_NO_GLASS = 16777216u;
bool s3_class_has(uint c) { return (s3_frame_off & c) == 0u; }
// ==== per-game programs ==== (research/SHADER_LEAN.md 27) a map with no material on Skate 1's / Skate 2's own programs
// (vk_renderer.cpp map_frame_off, from the map's census): the generated switch leaves those programs out of the frame's variants.
const uint S3_NO_SKATE1_PROGRAMS = 33554432u, S3_NO_SKATE2_PROGRAMS = 67108864u;
// ==== character variants ==== (research/SHADER_LEAN.md 32) the characters' programs a frame cannot run: their `skatepark` ones
// outside a skate park (bit 31), the `default` twins of those inside one (bit 30). vk_renderer.cpp map_frame_off sets one of the
// two from park_flags.x; the generated switch (character_native.glsl) tests them, so the driver compiles the half that runs.
const uint S3_NO_PLAIN_CHARACTERS = 1073741824u, S3_NO_PARK_CHARACTERS = 2147483648u;
bool s3_glass_family(uint family) { return s3_class_has(S3_CLASS_NO_GLASS) && (family == 13u || family == 16u); }
layout(location = 3) in vec2 decal_uv;
layout(location = 4) in vec3 world_position;
layout(location = 5) in vec3 world_normal;
layout(location = 6) in vec4 world_tangent;
#if !defined(SKATE3_MAP_SPLIT) || defined(SKATE3_NATIVE_CHARACTER)
layout(location = 7) in vec4 native_fog; // the character programs' fog (map.vert); not in the split world variant
#endif
layout(location = 8) in vec3 native_n;
layout(location = 9) in vec3 native_t;
layout(location = 10) in vec3 native_b;
layout(location = 11) in vec2 native_uv2;
layout(location = 12) in vec2 tree_noise_uv; // treeanimate_defaultVS o2 (map.vert; visual_material_flags::tree_animate)
layout(location = 13) in vec2 decal2_uv; // decal2environment_defaultVS o5.zw's coordinate (map.vert; visual_material_flags::decal2_uv)
layout(location = 0) out vec4 out_colour;

const uint VIEW_LIT = 0u, VIEW_ALBEDO = 1u, VIEW_LIGHTMAP = 2u, VIEW_MATERIAL = 3u, VIEW_DECAL = 4u,
           VIEW_DISTANCE = 5u; // ==== baked reflections ==== the bake's own view (render/reflection_probes.hpp)
// ==== performance ==== (research/PERFORMANCE.md section 17) the alpha pre-pass decided this draw's coverage (vk_renderer.cpp
// draw_world_opaque: depth EQUAL, push mode.y bit 31; the map shaders read nothing else of mode.y)
#define s3_alpha_by_prepass ((pc.mode.y & 0x80000000u) != 0u)
const uint FLAG_DECAL_CLAMP = 1u, FLAG_TWO_SIDED = 4u, FLAG_DYNAMIC_LIT = 8u;
const uint FLAG_HAIR_PASSES = 16u;
const uint BOARD_DECK = 1u, BOARD_TRUCK = 2u, BOARD_WHEEL = 3u; // visual_material_flags bits 28..29
const uint FLAG_COLORIZE = 512u; // visual_material_flags::colorize; bits 16..23 the actor look slot
const uint FLAG_CULL_BACK = 1024u; // visual_material_flags::culls_back (TU3 effect rasterizer state, research/CULLING.md)
const uint FLAG_HOST_EMISSIVE = 67108864u; // visual_material_flags::host_emissive, bit 26 (custom maps: a Principled emission keeps its own light)
const uint FLAG_HOST_NEON_PAGE = 8388608u; // visual_material_flags::host_neon_page, bit 23 (in the look-slot byte; only without FLAG_COLORIZE)
const uint FLAG_HOST_SUN_LIT = 33554432u; // visual_material_flags::host_sun_lit, bit 25 (custom maps: lit live whatever Dynamic Lighting says)
const uint FLAG_HOST_DETAIL = 2147483648u;     // visual_material_flags::host_detail, bit 31 (custom maps' surface detail: m2.y normal, m2.z mask, m3.z height)
const uint HOST_DETAIL_GRAPH_BIT = 2147483648u; // visual_material_flags::host_detail_graph_mask, m3.z's bit 31 (the mask is R roughness, G metallic, B occlusion)
const uint FLAG_SKATE2_LIGHTMAP = 8192u; // ==== skate 2 world ==== visual_material_flags::skate2_lightmap (m3.z = chroma id | channel << 30)
const uint SKATE1_RAMP_BIT = 536870912u; // ==== skate 1 lighting ==== m3.z bit 29: the low 29 bits name Skate 1's lightmap ramp, not a chroma
const uint FLAG_SKATE2_SKY = 16384u;    // ==== skate 2 world ==== visual_material_flags::skate2_sky (m2.x = the sky_detail clouds)
const uint FLAG_SKATE2_DECAL = 32768u;  // ==== skate 2 world ==== visual_material_flags::skate2_decal (decalzbias: alpha test 16 / 255)
const uint FLAG_BLEND_DEPTH = 16777216u; // ==== skate 2 programs ==== visual_material_flags::blend_depth_write, bit 24, on a world material
// ==== skate 2 world ==== a word of a material's 96-word bank row (viewer/src/retail_world.cpp; the same layout s3_world_word reads):
// a Skate 2 terrain's inputs (apply_skate2_terrain), its row marked 'S2TR' in word 31.
const uint SKATE2_TERRAIN_SIGNATURE = 0x53325452u;
uint s2_bank_word(uint bank, uint material_id, uint word) {
    return world_bank[(material_id - 1u) * 96u + word]; // (bank: the bank texture, whose rows the buffer holds)
}
float s2_bank_float(uint bank, uint material_id, uint word) { return uintBitsToFloat(s2_bank_word(bank, material_id, word)); }
const uint FLAG_HOST_PBR = 1073741824u; // visual_material_flags::host_pbr, bit 30 (Custom Cosmetics: a pack item's own PBR maps)

uint hash(uint x) {
    x ^= x >> 16; x *= 0x7feb352du;
    x ^= x >> 15; x *= 0x846ca68bu;
    x ^= x >> 16; return x;
}

// Character parameter strip (tools/material_maps.py): one float per RGBA8 texel.
float strip(uint id, int i) {
    return uintBitsToFloat(packUnorm4x8(texelFetch(sampler2D(textures[nonuniformEXT(id)], samplers[0]), ivec2(i, 0), 0)));
}
vec4 strip4(uint id, int i) { return vec4(strip(id, i), strip(id, i + 1), strip(id, i + 2), strip(id, i + 3)); }
// HOST (Custom Cosmetics, assets/custom_cosmetics.cpp pbr_strip): the PBR strip's words (0 magic, 1 flags: 1 normal map, 2 its
// green is OpenGL's (up), 4 an occlusion / roughness / metallic map, 8 an emissive map; 2 the emissive map and 3 the strip's own
// texture id at attachment, so the emissive map is m3.z - word 3 + word 2 wherever the skater's textures landed; 4 the emissive
// strength as a float).
uint s3_pbr_word(uint id, int i) { return packUnorm4x8(texelFetch(sampler2D(textures[nonuniformEXT(id)], samplers[0]), ivec2(i, 0), 0)); }
#if defined(SKATE3_NATIVE_CHARACTER) || defined(SKATE3_NATIVE_WORLD)
uint s3_native_word(uint id,int index){return packUnorm4x8(texelFetch(sampler2D(textures[nonuniformEXT(id)],samplers[0]),ivec2(index,0),0));}
uint s3_native_texture(uint id,int role){uint local=s3_native_word(id,role);return local==0u?0u:id-s3_native_word(id,6)+local;}
// HOST mod Dynamic Lighting with the HDRI's sun (host_light.y != 0): the world's light and every shadow follow that sun, so the
// character programs' g_vLightDir does too (bank word 16 = its register + 1; main() sets these before the program runs). Without it
// the skater kept the district's authored sun: lit from one side while his shadow fell another way.
uint s3_host_light_register = 0u; // 0 = the bank's own (authored) direction
vec3 s3_host_light_dir = vec3(0.0);
#ifdef SKATE3_NATIVE_CHARACTER
ivec2 s3_host_sun_colour_registers = ivec2(-1);
#endif
vec4 s3_native_constant(uint id,int guest){
    if(s3_host_light_register!=0u&&uint(guest)+1u==s3_host_light_register)return vec4(s3_host_light_dir,0.0);
    vec4 value = strip4(id,32+4*guest);
#ifdef SKATE3_NATIVE_CHARACTER
    if (any(equal(s3_host_sun_colour_registers, ivec2(guest))))
        value.rgb *= s3_frame.host_sun_temperature.rgb;
#endif
    return value;
}
// Decoded single-layer 2D assets share the existing texture descriptors. Only
// the array layer (always0 for these shader fetches) is removed, not PS math.
#define s3_texture_grad(image,p,dx,dy) textureGrad(image,(p).xy,dx,dy)
#define s3_texture_lod(image,p,lod) textureLod(image,(p).xy,lod)
#define SPIRV_CROSS_BRANCH
#define SPIRV_CROSS_LOOP
#define SPIRV_CROSS_FLATTEN
#define SPIRV_CROSS_UNROLL
#ifdef SKATE3_NATIVE_CHARACTER
// The world's projected lightmap is stored with its rows flipped like the package textures (viewer/src/retail_world.cpp): the
// characters' `skatepark` programs fetch it through this V flip (the world programs' s3_world_grad / _lod bridge).
#define s3_projected_grad(image,p,dx,dy) textureGrad(image,vec2((p).x,1.0-(p).y),vec2((dx).x,-(dx).y),vec2((dy).x,-(dy).y))
#define s3_projected_lod(image,p,lod) textureLod(image,vec2((p).x,1.0-(p).y),lod)
// ==== hex colours ==== (HOST) the diffuse map's fetches (tools/generate_character_shader.py) times the part's whole-item tint:
// bank word 14 (assets native_bank_tint_word: RGBA8, A 255 = on), set by main() before the program runs; white otherwise.
vec4 s3_host_diffuse_tint = vec4(1.0);
#define s3_diffuse_grad(image,p,dx,dy) (textureGrad(image,(p).xy,dx,dy)*s3_host_diffuse_tint)
#define s3_diffuse_lod(image,p,lod) (textureLod(image,(p).xy,lod)*s3_host_diffuse_tint)
// ==== tattoos ==== (HOST, user 2026-12-03: "allow multi tattoo") the i_decal fetches (tools/generate_character_shader.py) with the
// part's other tattoos: cacstamp_skin multiplies the skin by lerp(1, decal.rgb, decal.a), and the part's tattoo ink chart (bank word
// 15, assets::cas_tattoo_chart: the second-UV square, the others' multiplier, white where none is) at this fragment's second UV
// multiplies that, so the program inks them all as it inks its own. Only parts with others (the chart): the rest fetch as retail.
// main() sets the charts and their UV footprint (taken outside the program's branches) before the program runs; 0 = none.
uint s3_host_tattoos = 0u, s3_host_tattoo_colours = 0u;
vec2 s3_host_tattoo_dx = vec2(0.0), s3_host_tattoo_dy = vec2(0.0);
vec4 s3_with_tattoos(vec4 decal){
    if(s3_host_tattoos==0u)return decal;
    const vec3 other=textureGrad(sampler2D(textures[nonuniformEXT(s3_host_tattoos)],samplers[0]),native_uv2,s3_host_tattoo_dx,s3_host_tattoo_dy).rgb;
    return vec4(mix(vec3(1.0),decal.rgb,decal.a)*other,1.0);
}
// ==== picture edges ==== (HOST, user 2026-12-10: the player's picture "fucked up" across a shirt on shallow viewing angles, and a
// cross over the whole back when made small) main() clamps the zone's stamp coordinate, so outside the stamp the sheet's edge texels
// repeat (I: the retail clamped decal sampler); a retail sheet's are clear at every mip. A player's picture is clear only in its 2-texel
// mip 0 border: the renderer's blitted mips average that border into the picture's edge colours, and a minified fetch (a grazing angle,
// a small stamp) smears them over the part. For a player's picture (bank word 13) main() sets this outside the stamp's 0..1 square and
// the fetch is clear there, as the tattoo chart's sampling already is (assets::cas_tattoo_chart). Retail sheets fetch as before.
bool s3_host_stamp_outside = false;
vec4 s3_stamp_texel(vec4 decal){return s3_host_stamp_outside?vec4(0.0):decal;}
#define s3_decal_grad(image,p,dx,dy) s3_with_tattoos(s3_stamp_texel(textureGrad(image,(p).xy,dx,dy)))
#define s3_decal_lod(image,p,lod) s3_with_tattoos(s3_stamp_texel(textureLod(image,(p).xy,lod)))
#include "character_native.glsl"
#endif
#endif
#ifdef SKATE3_NATIVE_WORLD
float s3_world_footprint = 1.0;
float s3_live_cube_weight = 1.0;
#define s3_world_grad(image,p,dx,dy) textureGrad(image,vec2((p).x,1.0-(p).y),vec2((dx).x,-(dx).y)*s3_world_footprint,vec2((dy).x,-(dy).y)*s3_world_footprint)
#define s3_world_lod(image,p,lod) textureLod(image,vec2((p).x,1.0-(p).y),lod)
#define s3_world_atlas_grad(image,p,dx,dy) textureGrad(image,(p).xy,dx,dy)
#define s3_world_atlas_lod(image,p,lod) textureLod(image,(p).xy,lod)
// ==== baked reflections ==== (user 2026-12-17: "we also wanna add these reflections to the shiny items when graphics overhaul is
// on") the live cube through s3_host_live (below host_probe_lit): read toward the point the world's probes place the reflection
// at, not along the reflection as if the surface stood at the camera. (The cube has one level, so the gradients and the lod of
// the lookups before chose nothing: without probes the same texel as before.)
vec4 s3_host_live(vec3 r);
vec4 s3_host_baked(vec4 game, vec3 r); // ==== reflection source ====
#define s3_world_cube_grad(image,p,dx,dy) (s3_host_live_reflect ? s3_host_live(s3_host_reflect_dir(p)) * s3_live_cube_weight : s3_host_baked_reflect ? s3_host_baked(textureGrad(image,p,dx,dy), s3_host_reflect_dir(p)) : textureGrad(image,p,dx,dy))
#define s3_world_cube_lod(image,p,lod) (s3_host_live_reflect ? s3_host_live(s3_host_reflect_dir(p)) * s3_live_cube_weight : s3_host_baked_reflect ? s3_host_baked(textureLod(image,p,lod), s3_host_reflect_dir(p)) : textureLod(image,p,lod))
// Dynamic Lighting supplies the lightmap and the near cascade's attenuation through exposure.
// The translated program reads a white lightmap (bank word 33) and zero coverage in the blurred cascade.
bool s3_host_dynamic_lighting = false;
#define s3_world_csm_grad(image,p,dx,dy) (s3_host_dynamic_lighting ? vec4(0.0) : s3_world_atlas_grad(image,p,dx,dy))
#define s3_world_csm_lod(image,p,lod) (s3_host_dynamic_lighting ? vec4(0.0) : s3_world_atlas_lod(image,p,lod))
uint s3_world_word(uint profile,uint material,int word){if(word==33&&s3_host_dynamic_lighting)return 0u;return world_bank[(material-1u)*96u+uint(word)];} // (profile: the bank texture, whose rows the buffer holds)
vec4 s3_world_four(uint profile,uint material,int word){return uintBitsToFloat(uvec4(s3_world_word(profile,material,word),s3_world_word(profile,material,word+1),s3_world_word(profile,material,word+2),s3_world_word(profile,material,word+3)));}
// i_params of dynamicobject_ghostPS: the DMO presentation entity's +0x210 vector, (1, 0, 0, 0) from the ctor 827C0FD0 with x = the
// opacity 0x827C1188 writes (research/park_editor/remaining.md 6.2.5); set in main() from the vertex before the program runs.
vec4 s3_dmo_params=vec4(1.0,0.0,0.0,0.0);
// HOST mod Dynamic Lighting: the translated world programs take the frame exposure as pc.extra.z x pc.extra.y and multiply it into
// the light before the game's tone chain, as the lightmap is. They read it from this copy of the push block instead, whose extra.z
// main() scales per pixel by the live light (the lightmap itself reads white), so the live light goes where the baked light did.
struct S3HostPush { mat4 view_projection; vec4 camera_position; uvec4 mode; uvec4 extra; };
S3HostPush s3_host_pc;
#define pc s3_host_pc
// ==== skate 1 programs ==== (research/SHADER_LEAN.md 21) register k of Skate 1's matV (c4 + k): the vector its vertex programs dot a
// world position with for the view's x (0: the camera's right), y (1: up) and z (2: forward), w its offset. From the frame's
// view-projection (renderer camera.cpp: row 0 = right x f / aspect, row 1 = -up x f, row 3 = forward). HOST: a jittered frame's
// rows 0 / 1 carry the jitter x row 3 (under 1 / 1000 of their length). tree.psh reads .z of the three: matV[2].xyz.
vec4 s1_world_view_row(int k){
    const int row=k==2?3:k;
    vec3 v=vec3(pc.view_projection[0][row],pc.view_projection[1][row],pc.view_projection[2][row]);
    if(k!=2)v=normalize(v)*(k==1?-1.0:1.0);
    return vec4(v,-dot(v,pc.camera_position.xyz));
}
// ==== skate 2 programs ==== g_vLightDir of Skate 2's world programs: its own sun of the frame (host_sun.w = 1, FrameParams::world_sun,
// research/SKATE2_WORLD.md 3e; as the characters' bank sun is replaced), else the bank's (words 8..11)
vec4 s2_world_light_dir(uint profile,uint material){
    return s3_frame.host_sun.w!=0.0?vec4(s3_frame.host_sun.y<0.0?-s3_frame.host_sun.xyz:s3_frame.host_sun.xyz,0.0):s3_world_four(profile,material,8);
}
// ==== skate 2 programs ==== their cascade shadow fetch (tools/generate_world_shader.py: shadowTexture_CSM0) answers with the port's
// own lit fraction of the pixel (s3_environment_csm, Skate 3's cascades): x below any depth, y = 1 - lit, so the program's
// saturate(1 - y + [x >= depth]) is that fraction. Dynamic Lighting: lit, as Skate 3's (s3_world_csm_grad).
float s3_environment_csm(vec3 p);
#define s3_world_s2csm_grad(image,p,dx,dy) (s3_host_dynamic_lighting ? vec4(0.0) : vec4(-1e30, 1.0 - s3_environment_csm(world_position), 0.0, 0.0))
#define s3_world_s2csm_lod(image,p,lod) (s3_host_dynamic_lighting ? vec4(0.0) : vec4(-1e30, 1.0 - s3_environment_csm(world_position), 0.0, 0.0))
// ==== skate 2 programs ==== (user 2026-12-20: "skate 2 ... rendering is like so much worse after the shader rewrite": with Dynamic
// Lighting on San Vanelona drew dark and blue) Skate 2's light is selected^2 x chromaticity x 4.5 (research/SKATE2_WORLD.md 3).
// Dynamic Lighting whitens the lightmap (bank word 33: selected = 1), but the chromaticity map still coloured its live light with
// the baked light's colour: the shade's blue under any sky, and its level. The programs' chromaticity fetch (tools/
// generate_world_shader.py: i_chromaticity) reads the colour that makes that product 1 instead, so the live light alone lights
// them, as it did on the path that drew these materials before they had programs. Its alpha as stored.
#define s3_world_s2chroma_grad(image,p,dx,dy) (s3_host_dynamic_lighting ? vec4(vec3(1.0 / 4.5), s3_world_grad(image,p,dx,dy).a) : s3_world_grad(image,p,dx,dy))
#define s3_world_s2chroma_lod(image,p,lod) (s3_host_dynamic_lighting ? vec4(vec3(1.0 / 4.5), s3_world_lod(image,p,lod).a) : s3_world_lod(image,p,lod))
#include "world_native.glsl"
#undef pc
// ==== performance mode ==== (render/host_sky.hpp) the translated world programs Performance Mode keeps: the sky's and the water's
// (TU3's effect hashes, as bank word 24 names them; the plain path has neither a sky nor water). Its variant calls no other program,
// so the rest are compiled out of it.
bool s3_performance_keeps(uint program) {
#ifdef S3_SKATE2_WATER
    if (s3_skate2_water(program)) return true; // ==== skate 2 programs ==== Skate 2's ocean / water / flowingwater (generated)
#endif
    return program == S3_SKY_PROGRAM || program == 819743987u || program == 149104545u || program == 3591675471u || program == 2674993353u ||
           program == 2923100098u || program == 2381913163u;
}
vec4 s3_performance_world_program(uint program, uint profile, uint material, vec4 inputs[16]) {
#ifdef S3_SKATE2_WATER
    if (s3_skate2_water(program)) return s3_skate2_water_program(program, profile, material, inputs);
#endif
    switch (program) {
    case 819743987u: return s3_world_water_defaultPS(profile, material, inputs);
    case 149104545u: return s3_world_flowingwater_defaultPS(profile, material, inputs);
    case 3591675471u: return s3_world_wateralpha_defaultPS(profile, material, inputs);
    case 2674993353u: return s3_world_flowingwateralpha_defaultPS(profile, material, inputs);
    case 2923100098u: return s3_world_ocean_defaultPS(profile, material, inputs);
    case 2381913163u: return s3_world_oceanreflection_defaultPS(profile, material, inputs);
    default: return s3_world_sky_defaultPS(profile, material, inputs);
    }
}
// ==== performance ==== (research/PERFORMANCE.md 17, the early alpha test) the translated programs whose output alpha is their
// i_diffuse texel's alpha and nothing else (the named Xenos listings: tree_defaultPS `max oC0.w, r0.w, r0.w` after `tfetch2D r0,
// r0.xy, tf4`; treeanimate_defaultPS r2; alphatestdefaultenvironment_defaultPS `max oC0, r5, r5`, r5.w never rewritten), each
// fetching it the same way: bank word 32 on samplers[0], fetch constant 6 (the size word) with constant 7's LOD bias 0.
bool s3_diffuse_alpha_program(uint program) {
    return program == 1580167054u || program == 2115258819u || program == 1021481690u ||
           // ==== skate 2 programs ==== skate2/tree_defaultPS, skate2/treeanimate_defaultPS, skate2/alphatestdefaultenvironment_defaultPS
           // (their oC0.w is the i_diffuse texel's alpha too, the same fetch at o0.xy: translated listings)
           program == 1989416973u || program == 4553502u || program == 3090083635u ||
           program == 2574040756u; // skate2/vertexanimate_defaultPS (the tree program without its light floor)
}
// That fetch, as the translated programs make it (the Xenos half-texel offset 0.00146484375 / size, the coarse gradients x 2^0,
// s3_world_grad's V flip and footprint): its alpha, before the program and the lighting ahead of it run.
float s3_world_diffuse_alpha(uint profile, uint material, vec2 xy) {
    const uint id = s3_world_word(profile, material, 32);
    const ivec2 size = textureSize(sampler2D(textures[nonuniformEXT(id)], samplers[0]), 0);
    const uint packed_size = uint(size.x - 1) | (uint(size.y - 1) << 13);
    precise float u = xy.x + 0.00146484375 / float(bitfieldExtract(packed_size, 0, 13) + 1u);
    precise float v = xy.y + 0.00146484375 / float(bitfieldExtract(packed_size, 13, 13) + 1u);
    const vec2 p = vec2(u, v);
    precise vec2 dx = dFdxCoarse(p) * exp2(0.0);
    precise vec2 dy = dFdyCoarse(p) * exp2(0.0);
    return s3_world_grad(sampler2D(textures[nonuniformEXT(id)], samplers[0]), vec3(p, 0.0), dx, dy).w;
}
#endif
// World receiver: the shadow term of defaultenvironment_defaultPS, ucode 10..22
// (finest covering cascade by max(|x|,|y|) < 0.99), 28-33 and 51-54
// (s = saturate(1 - coverage + [blurred depth >= saturate(d - g_CSMBlurBias.x)])).
float s3_environment_csm(vec3 p) {
    const vec4 P = vec4(p, 1.0);
    const float x0 = dot(s3_frame.csm_row0[0], P), y0 = dot(s3_frame.csm_row1, P), d = dot(s3_frame.csm_row2, P);
    const vec2 c1 = vec2(x0, y0) * s3_frame.csm_row0[1].xy + s3_frame.csm_row0[1].zw;
    const vec2 c2 = vec2(x0, y0) * s3_frame.csm_row0[2].xy + s3_frame.csm_row0[2].zw;
    vec2 tc = vec2(-1.0);
    if (max(abs(c2.x), abs(c2.y)) - 0.99 < 0.0) tc = vec2(c2.x * (1.0 / 6.0) + (5.0 / 6.0), c2.y * -0.5 + 0.5);
    if (max(abs(c1.x), abs(c1.y)) - 0.99 < 0.0) tc = vec2(c1.x * (1.0 / 6.0) + 0.5, c1.y * -0.5 + 0.5);
    if (max(abs(x0), abs(y0)) - 0.99 < 0.0) tc = vec2(x0 * (1.0 / 6.0) + (1.0 / 6.0), y0 * -0.5 + 0.5);
    const vec2 blurred = textureLod(sampler2D(shadow_atlas_blurred, shadow_border_sampler), tc, 0.0).xy;
    const float infront = blurred.x >= clamp(d - s3_frame.blur_bias.x, 0.0, 1.0) ? 1.0 : 0.0;
    return clamp(1.0 - blurred.y + infront, 0.0, 1.0);
}
// postfx_deck_AO: saturate(board(uv) + |h| * params.z + colour.w); uv from the
// board-space x/z, h = board-space y. The stencil mask of characters is the
// caller's world-only condition.
vec3 s3_deck_occlusion_of(vec4 r0, vec4 r1, vec4 r2, vec3 p) {
    const vec4 P = vec4(p, 1.0);
    const vec3 local = vec3(dot(r0, P), dot(r1, P), dot(r2, P));
    const vec2 tc = vec2(local.x, local.z) * s3_frame.deck_params.xy + 0.5;
    const vec3 board = textureLod(sampler2D(board_occlusion, board_sampler), tc, 0.0).xyz;
    return clamp(board + abs(local.y) * s3_frame.deck_params.z + s3_frame.deck_colour.w, 0.0, 1.0);
}
// ==== online ==== (HOST) the other players' boards shade the floor as the player's does (each the same postfx_deck_AO; together
// multiplied: an occluder each)
vec3 s3_deck_occlusion(vec3 p) {
    vec3 shade = s3_deck_occlusion_of(s3_frame.deck_row[0], s3_frame.deck_row[1], s3_frame.deck_row[2], p);
    const uint others = min(s3_frame.host_other_deck_count.x, 8u);
    for (uint d = 0u; d < others; ++d)
        shade *= s3_deck_occlusion_of(s3_frame.host_other_decks[d * 3u], s3_frame.host_other_decks[d * 3u + 1u], s3_frame.host_other_decks[d * 3u + 2u], p);
    return shade;
}
// The game's scene tone chain applied after exposure to every lit material
// (reference recomp scene_common.hlsli ToneOut, ported from the retail pixel
// shaders): input is post-exposure linear (squared-space) light.
vec3 tone_out(vec3 xe) {
    vec3 t1 = clamp(1.0 - xe, 0.0, 1.0);
    vec3 tm = max(xe * 0.25 + 0.75, vec3(1.0)) - t1 * t1;
    return clamp(sqrt(max(tm * 0.5, vec3(0.0))) * 1.41, 0.0, 1.0);
}
// HOST mod (render/host_sky.hpp): the custom sky's radiance along d, and the tint its irradiance gives a lit pixel with normal n.
// The lookup is the one assets::prepare_sky projects the SH with: u = 0.5 + atan(x, -z) / 2pi, v = acos(y) / pi, after the rotation.
vec3 host_sky_rotate(vec3 d) {
    const float c = cos(s3_frame.host_sky.y), s = sin(s3_frame.host_sky.y);
    return vec3(c * d.x + s * d.z, d.y, -s * d.x + c * d.z);
}
vec3 host_sky_radiance(vec3 d) {
    d = host_sky_rotate(normalize(d));
    const float pi = 3.14159265358979;
    const float rows = float(textureSize(sampler2D(host_sky_map, samplers[0]), 0).y);
    vec2 st = vec2(atan(d.x, -d.z) * (0.5 / pi) + 0.5, acos(clamp(d.y, -1.0, 1.0)) / pi);
    st.y = clamp(st.y, 0.5 / rows, 1.0 - 0.5 / rows); // no wrap across the poles (u repeats: the seam filters across)
    return textureLod(sampler2D(host_sky_map, samplers[0]), st, 0.0).rgb;
}
vec3 host_sky_diffuse(vec3 n) { // unnormalised linear irradiance
    n = host_sky_rotate(n);
    vec3 e = s3_frame.host_sky_sh[0].rgb * 0.282095
           + s3_frame.host_sky_sh[1].rgb * (0.488603 * n.y) + s3_frame.host_sky_sh[2].rgb * (0.488603 * n.z) + s3_frame.host_sky_sh[3].rgb * (0.488603 * n.x)
           + s3_frame.host_sky_sh[4].rgb * (1.092548 * n.x * n.y) + s3_frame.host_sky_sh[5].rgb * (1.092548 * n.y * n.z)
           + s3_frame.host_sky_sh[6].rgb * (0.315392 * (3.0 * n.z * n.z - 1.0)) + s3_frame.host_sky_sh[7].rgb * (1.092548 * n.x * n.z)
           + s3_frame.host_sky_sh[8].rgb * (0.546274 * (n.x * n.x - n.y * n.y));
    return max(e, vec3(0.0));
}
vec3 host_sky_irradiance(vec3 n) { // normalised: the mean irradiance has luminance 1
    return host_sky_diffuse(n) * s3_frame.host_sky_sh[0].w;
}
// How much light the custom sky gives against the retail day: its sky (the upper hemisphere's median) at its scale over the retail
// sky level 0.35, 0.02..1. A night sky (or Sky Brightness turned down) darkens the scene; a day sky leaves it as it is.
float host_sky_level() {
    return clamp(s3_frame.host_light.z * s3_frame.host_sky_sun.w / 0.35, 0.02, 1.0);
}
vec3 host_sky_tint(vec3 n) {
    const vec3 e = host_sky_irradiance(n);
    const float lum = dot(e, vec3(0.2126, 0.7152, 0.0722));
    // HOST display choices: mostly the sky light's colour (60 %), a little of its direction (brighter facing the bright sky, 40 %).
    const vec3 chroma = clamp(mix(vec3(1.0), e / max(lum, 1e-4), 0.6), vec3(0.5), vec3(1.6));
    const float level = mix(1.0, clamp(lum, 0.5, 1.6), 0.4);
    return sqrt(chroma * level * host_sky_level()); // the outputs are the square root of linear light
}
// HOST mod Street Lamps (include/skate3/host_lamps.hpp finds the heads): how lit they are, 0..1. Auto: lit while a custom sky's
// light level (host_sky_level) is below dusk, fully from 0.25 down, off from 0.5 up; the retail sky is day (off). On: always.
// How much it is night, 0..1: a custom sky's light level below dusk (Street Lamps' Auto); the retail sky is day.
float host_night() {
    return s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0;
}
float host_lamp_strength() {
    const float mode = s3_frame.host_lamp_params.y;
    if (mode == 0.0 || (s3_frame.host_lamp_params.x == 0.0 && s3_frame.host_lamp_params.w == 0.0)) return 0.0;
    if (mode == 2.0) return 1.0;
    return s3_frame.host_sky.x != 0.0 ? 1.0 - smoothstep(0.25, 0.5, host_sky_level()) : 0.0;
}
// How lit lamp i is: a custom map's Blender light lit day and night (host_lamp_colours bit 30, HostLampStyle::day) fully, whatever
// the Street Lamps setting; every other lamp as the street lamps (host_lamp_strength).
float host_lamp_level(int i) {
    return (s3_frame.host_lamp_colours[i >> 2][i & 3] & (1u << 30)) != 0u ? 1.0 : host_lamp_strength();
}
vec3 host_sign_light(vec3 p, vec3 normal, bool world_receiver) {
    vec3 energy = vec3(0.0);
    const float wrap = world_receiver ? 0.37 : 0.16;
    for (int i = 0; i < int(s3_frame.host_glow_params.y); ++i) {
        const int slot = 15-i;
        const vec4 sign = s3_frame.host_glows[slot];
        const vec4 radiance = s3_frame.host_glow_colours[slot];
        const vec3 to_light = sign.xyz - p;
        const float d2 = dot(to_light,to_light);
        if (d2 >= sign.w*sign.w || d2 < 0.0025) continue;
        const vec3 direction = to_light * inversesqrt(d2);
        const uint packed = uint(radiance.w);
        const vec3 axis = normalize(vec3(uvec3(packed,packed>>7,packed>>14) & 127u)*(2.0/127.0) - 1.0);
        const float facing = dot(-direction,axis);
        const float from_face = smoothstep(0.05,0.65,facing);
        const float receiver = clamp(dot(normal,direction)*(1.0-wrap) + wrap,0.0,1.0);
        const float fade = 1.0 - d2/(sign.w*sign.w);
        energy += radiance.rgb * (fade*fade*receiver*from_face/(d2+0.95));
    }
    return energy;
}
// Their light at p (normal n; zero n = no facing), linear, in the units of host_dynamic_light (the retail sun is 0.45): a warm white
// point light at each lamp's heads' centre, as strong as its heads together, with a wide, soft pool: a softened inverse square (1 / (d^2 + 16)), wrapped facing (light
// carries along the ground away from the pole) and a 30 m range. HOST display choices (widened after the first test).
float host_lamp_occlusion(vec3 p, uint lamp, float bias) {
    const uvec4 tiles = s3_frame.host_lamp_shadow_indices;
    const uint slot = lamp + 1u;
    const int tile = slot == tiles.x ? 0 : slot == tiles.y ? 1 : slot == tiles.z ? 2 : -1;
    if (tile < 0) return 0.0;
    const vec4 clip = s3_frame.host_lamp_shadow_transform[tile] * vec4(p, 1.0);
    const float near_plane = s3_frame.host_lamp_shadow_near[tile];
    const float receiver = clip.w - bias;
    if (receiver <= near_plane) return 0.0;
    const vec2 uv = 0.5 * (clip.xy / clip.w + vec2(1.0));
    if (any(lessThanEqual(uv, vec2(0.0))) || any(greaterThanEqual(uv, vec2(1.0)))) return 0.0;

    // Filter the mesh silhouette in the lamp's own projection. The penumbra grows past the skater.
    const float caster = near_plane / 0.75 + s3_frame.host_skater_bounds.w;
    const float radius = clamp(1.1 + (clip.w - caster) * 1.3, 1.1, 5.0);
    const float receiver_depth = 1.0 - near_plane / receiver;
    const vec2 texel = 1.0 / vec2(textureSize(sampler2D(host_lamp_shadow_atlas, shadow_point_sampler), 0));
    const vec2 tile_size = vec2(texel.x * 3.0, texel.y);
    float blocked = 0.0;
    for (int y = -1; y <= 1; ++y) {
        for (int x = -1; x <= 1; ++x) {
            const vec2 sample_uv = clamp(uv + vec2(x, y) * radius * tile_size, 0.5 * tile_size, 1.0 - 0.5 * tile_size);
            const vec2 atlas_uv = vec2((sample_uv.x + float(tile)) / 3.0, sample_uv.y);
            const float depth = textureLod(sampler2D(host_lamp_shadow_atlas, shadow_point_sampler), atlas_uv, 0.0).r;
            blocked += depth < receiver_depth ? 1.0 : 0.0;
        }
    }
    return blocked / 9.0;
}
uvec2 host_lamp_mask(vec3 p, bool heads) {
    const vec4 grid = s3_frame.host_lamp_grid;
    if (grid.z <= 0.0 || (heads && grid.w <= 0.0)) return uvec2(0u);
    // Both grids are centred on the main camera, including when a reflection renders.
    const vec2 local = p.xz - grid.xy;
    const vec2 cell = floor(heads ? (local - 16.0 / grid.z) * grid.w + 16.0 : local * grid.z);
    uvec2 own = uvec2(0u);
    if (!(any(lessThan(cell, vec2(0.0))) || any(greaterThanEqual(cell, vec2(32.0))))) {
        const uvec4 mask = s3_frame.host_lamp_cells[int(cell.y) * 32 + int(cell.x)];
        own = heads ? mask.zw : mask.xy;
    }
#ifndef SKATE3_NO_SUBGROUP_VOTE
    // ==== performance ==== (research/PERFORMANCE.md section 16; frame flags.z bit 0, SKATE3_LAMP_UNION=0 off) the lights of every
    // pixel of the subgroup, in one order: each loop below then reads one lamp's data for the whole subgroup at a time (uniform
    // loads) instead of each pixel its own cell's. The same light: a lamp not in this pixel's cell is out of its range (the grid's
    // stamps are a superset with a margin, vk_renderer.cpp build_lamp_grid; outside the grid no lamp reaches), so its reach is 0 and
    // the loops skip it before adding anything, and the rest add in the same order. (Not the heads: their stamp has no margin.)
    if (!heads && (s3_frame.flags.z & 1u) != 0u) own = subgroupOr(own);
#endif
    return own;
}
// Visit the same lamps in the same order as the full list.
int host_next_light(inout uvec2 mask) {
    if (mask.x != 0u) {
        const int i = findLSB(mask.x);
        mask.x &= mask.x - 1u;
        return i;
    }
    const int i = findLSB(mask.y);
    mask.y &= mask.y - 1u;
    return i + 32;
}
vec3 unpack_lamp_colour(uint colour) {
    return vec3(uvec3(colour, colour >> 9, colour >> 18) & 511u) / 511.0;
}
vec3 host_lamp_colour(int i, vec3 fallback) {
    const uint colour = s3_frame.host_lamp_colours[i >> 2][i & 3];
    return (colour & (1u << 27)) != 0u ? unpack_lamp_colour(colour) : fallback;
}
vec3 host_head_display_colour(int i, vec3 fallback) {
    const uint colour = s3_frame.host_head_colours[i >> 2][i & 3];
    return (colour & (1u << 27)) != 0u ? sqrt(unpack_lamp_colour(colour)) : fallback;
}
// Lamp i's light reaching p before any facing (0 = out of its range or cone), and the direction to it, at its level (day / night:
// host_lamp_level).
// A custom map's Blender light (bit 31, HostLampStyle::physical; debug_viewer.cpp custom_map_lamp) is lit as Blender lights it: an
// inverse square softened only by its own size (a point / spot light's Radius), a spot light's cone edge softened by its Spot
// Blend, and an area light (form 2) as a flat emitter: the light of its whole rectangle (its half width and half height round the
// light's direction, host_lamp_shapes; Lambert's polygon formula below), to its front only. HOST (not retail data).
float host_lamp_reach(int i, vec3 p, out vec3 l) {
    const vec4 dir = s3_frame.host_lamp_dirs[i];
    const bool spot = dir.w > -0.5;
    const float size = spot ? length(dir.xyz) : -dir.w - 1.0;
    const uint bits = s3_frame.host_lamp_colours[i >> 2][i & 3];
    const uint form = (bits >> 28) & 3u;
    const uint packed_range = (s3_frame.host_lamp_ranges[i >> 4][(i >> 2) & 3] >> (8 * (i & 3))) & 255u;
    const float range = packed_range != 0u ? 0.5 * float(packed_range) : (spot ? 70.0 : 30.0) * size;
    vec3 to = s3_frame.host_lamps[i].xyz - p;
    const vec3 axis = dir.xyz / size;
    if ((bits & (1u << 31)) != 0u) {
        const vec4 shape = s3_frame.host_lamp_shapes[i];
        if (form == 2u) {
            // An area light: Lambert's formula for a flat uniform emitter, exact for any size and distance (user report
            // 2026-11-28: a 25 m strip lit from its nearest point came out about 2.4 x Blender's at 6 m). F = 1/2 sum over the
            // rectangle's edges of (the angle the edge subtends) x (the unit normal of the plane through p and the edge): a
            // surface at p facing n takes L dot(n, F), L the emitter's radiance; |F| is the most (facing F), the light's
            // direction F / |F|. The weight w is 4 x P / 1000 (debug_viewer.cpp custom_map_lamp: on its axis, far off, a flat
            // emitter gives 4 x a point light of the same Power), and far off |F| = area / d^2, so w |F| / area is the far
            // field's w / d^2 (the point lights' calibration). Behind its plane nothing (Blender's area light shines one way).
            if (dot(to, axis) >= 0.0) { l = vec3(0.0); return 0.0; }
            const float half_u = length(shape.xyz);
            const vec3 u = half_u > 1e-6 ? shape.xyz / half_u : vec3(1.0, 0.0, 0.0);
            const vec3 v = normalize(cross(axis, u));
            const vec3 nearest = to + u * clamp(dot(-to, u), -half_u, half_u) + v * clamp(dot(-to, v), -shape.w, shape.w);
            const float d2 = dot(nearest, nearest);
            if (d2 > range * range) { l = vec3(0.0); return 0.0; }
            const vec3 eu = u * half_u, ev = v * shape.w;
            const vec3 c0 = normalize(to - eu - ev), c1 = normalize(to + eu - ev), c2 = normalize(to + eu + ev), c3 = normalize(to - eu + ev);
            vec3 f = vec3(0.0);
            const vec3 a[4] = vec3[4](c0, c1, c2, c3);
            for (int k = 0; k < 4; ++k) {
                const vec3 e = cross(a[k], a[(k + 1) & 3]);
                const float sine = length(e);
                if (sine > 1e-7) f += e * (atan(sine, dot(a[k], a[(k + 1) & 3])) / sine);
            }
            f *= 0.5;
            if (dot(f, to) < 0.0) f = -f; // the corners' winding: F points toward the light
            const float amount = length(f);
            if (amount <= 0.0) { l = vec3(0.0); return 0.0; }
            l = f / amount;
            const float x = d2 / (range * range);
            const float window = (1.0 - x * x) * (1.0 - x * x);
            return window * s3_frame.host_lamps[i].w * amount / max(4.0 * half_u * shape.w, 1e-6) * host_lamp_level(i);
        }
        float beam = 1.0;
        const float d2 = dot(to, to);
        if (d2 > range * range) { l = vec3(0.0); return 0.0; }
        l = to * inversesqrt(max(d2, 1e-6));
        if (spot) beam = smoothstep(dir.w, mix(dir.w, 1.0, max(shape.w, 0.01)), dot(-l, axis));
        const float x = d2 / (range * range);
        const float window = (1.0 - x * x) * (1.0 - x * x);
        return window * beam * s3_frame.host_lamps[i].w / (d2 + size * size) * host_lamp_level(i);
    }
    // A tube lights from the closest point along its length instead of from its centre.
    if (form == 3u) to += axis * clamp(dot(-to, axis), -size, size);
    const float d2 = dot(to, to);
    if (d2 > range * range) { l = vec3(0.0); return 0.0; }
    l = to * inversesqrt(max(d2, 1e-6));
    float beam = 1.0;
    float falloff = 1.0 / (d2 + 16.0 * size * size);
    if (form == 2u) {
        // Broad front hemisphere with a soft near-field rolloff.
        beam = max(dot(-l, axis), 0.0);
        falloff = 0.22 / (d2 + 2.25 * size * size);
    } else if (form == 3u) {
        falloff = 0.16 / (d2 + size * size);
    } else if (spot) {
        float cosine = dot(-l, axis);
        if (form == 1u && cosine > 0.0) {
            // Widen the horizontal axis into an elliptical wash.
            const vec3 up = abs(axis.y) > 0.96 ? vec3(0, 0, 1) : vec3(0, 1, 0);
            const float lateral = dot(l, normalize(cross(axis, up)));
            const float off_axis = max(0.0, 1.0 - cosine * cosine - 0.79 * lateral * lateral);
            cosine *= inversesqrt(cosine * cosine + off_axis);
        }
        beam = smoothstep(dir.w, mix(dir.w, 1.0, form == 1u ? 0.58 : 0.35), cosine);
        falloff = 0.004 / (1.0 + d2 / (625.0 * size * size));
    }
    const float x = d2 / (range * range);
    const float window = (1.0 - x * x) * (1.0 - x * x);
    return window * beam * s3_frame.host_lamps[i].w * falloff * host_lamp_level(i);
}
vec3 host_lamp_light(vec3 n, vec3 p, float strength, bool world_receiver, out vec3 blocked) {
    vec3 sum = vec3(0.0), shadow = vec3(0.0);
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    const vec3 to_skater = s3_frame.host_skater_bounds.xyz - p;
    const float shadow_range = world_receiver && s3_frame.host_skater_bounds.w > 0.0
        ? 1.0 - smoothstep(14.0 * 14.0, 18.0 * 18.0, dot(to_skater, to_skater)) : 0.0;
    uvec2 lamps = host_lamp_mask(p, false);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, p, l);
        if (reach <= 0.0) continue;
        const float facing = dot(n, n) > 0.0 ? max((dot(n, l) + 0.4) / 1.4, 0.0) : 0.5;
        const vec3 light = host_lamp_colour(i, lamp_base) * (facing * reach);
        sum += light;
        if (shadow_range > 0.0 && facing > 0.0)
            shadow += light * host_lamp_occlusion(p, uint(i), 0.025);
    }
    const float exposure = 15.0 * strength * s3_frame.host_lamp_params.z;
    blocked = shadow * shadow_range * exposure;
    return sum * exposure;
}
vec3 host_visible_lamp_light(vec3 n, vec3 p, float strength, bool world_receiver) {
    vec3 blocked;
    const vec3 light = host_lamp_light(n, p, strength, world_receiver, blocked);
    return max(light - blocked, vec3(0.0));
}
// Street lamps on a dynamic pixel (the skater, the board, actors, props). The world's version above is made for ground and walls: a
// wide wrap on the surface normal and no shadow, so on a body every lamp lit every side a little and the skater read as a flat
// cut-out at night. Here the light has a direction:
//  - `n` is the shading normal (the normal map's detail where the pixel has one), with a small wrap (0.15);
//  - the three lamps that light the skater most (the ones with a shadow tile, vk_renderer.cpp fit_lamp_shadows) are shadowed by
//    him: an arm shades the chest, the head the shoulder, and the other dynamic things take his shadow. The receiver is the caster
//    itself, so the look-up is moved out along the surface (`g`, the geometric normal): 3 cm, up to 8 cm where the surface turns
//    edge-on to the lamp, with a 4 cm depth bias (without the offset a shirt's back was striped there);
//  - a face of the body turned away from a lamp gets none of its light (the wrap only softens the normal map's detail): at the
//    spawn points, 20 m and more from the nearest lamp, the wrapped and unshadowed light on those faces washed the whole skater
//    one flat tone, while with the lamps off the moonlight alone gave him shape;
//  - the lamps' light off the ground: what an upward surface here gets, x 0.3 (pavement), on the faces that look down or
//    sideways. Without it the side away from a lamp was black beside a brightly lit floor;
//  - highlight: the character material's direct specular lobe. The fallback Blinn lobe is for meshes
//    without native character material inputs.
// Both in host_lamp_light's units. HOST display choices.
const float host_dynamic_wrap = 0.15;
void host_lamp_dynamic(vec3 n, vec3 g, vec3 v, vec3 p, float strength, vec4 specular, bool native_specular,
                       vec3 spec_normal, vec3 strand, out vec3 diffuse, out vec3 highlight) {
    vec3 d = vec3(0.0), h = vec3(0.0), ground = vec3(0.0);
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    const vec3 to_skater = s3_frame.host_skater_bounds.xyz - p;
    const float shadow_range = s3_frame.host_skater_bounds.w > 0.0 ? 1.0 - smoothstep(14.0 * 14.0, 18.0 * 18.0, dot(to_skater, to_skater)) : 0.0;
    uvec2 lamps = host_lamp_mask(p, false);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        float reach = host_lamp_reach(i, p, l);
        if (reach <= 0.0) continue;
        const vec3 colour = host_lamp_colour(i, lamp_base);
        ground += colour * reach * max(l.y, 0.0);
        const float ndl = dot(n, l);
        const float gdl = dot(g, l);
        const float facing = max((ndl + host_dynamic_wrap) / (1.0 + host_dynamic_wrap), 0.0) * smoothstep(-0.05, 0.12, gdl);
        if (facing <= 0.0) continue;
        if (shadow_range > 0.0) reach *= 1.0 - shadow_range * host_lamp_occlusion(p + g * (0.03 + 0.05 * (1.0 - clamp(gdl, 0.0, 1.0))), uint(i), 0.04);
        d += colour * facing * reach;
        const float spec_ndl = dot(spec_normal, l);
        if (specular.w <= 0.0 || spec_ndl <= 0.0) continue;
        float lobe;
        if (native_specular && dot(strand, strand) > 0.0) {
            const vec3 half_way = normalize(l + v);
            const float along_strand = dot(strand, half_way);
            lobe = sqrt(max(1.0 - along_strand * along_strand, 0.0));
        } else if (native_specular) {
            lobe = clamp(dot(reflect(-l, spec_normal), v), 0.0, 1.0);
        } else {
            const vec3 half_way = normalize(l + v);
            const float fresnel = 0.04 + 0.96 * pow(1.0 - max(dot(v, half_way), 0.0), 5.0);
            h += colour * (pow(max(dot(n, half_way), 0.0), specular.w) * 3.75 * fresnel * ndl * reach);
            continue;
        }
        h += colour * (pow(lobe, specular.w) * spec_ndl * reach);
    }
    const float exposure = 15.0 * strength * s3_frame.host_lamp_params.z;
    diffuse = exposure * (d + ground * 0.3 * (0.5 - 0.5 * n.y));
    highlight = exposure * specular.rgb * h;
}
// What the lamps' light is measured against where it multiplies a pixel's finished shading (outside Dynamic Lighting's own path):
// the light that shading took as full, in host_dynamic_light's units. A world pixel: the retail day's sun + sky, 0.6. A dynamic one
// (the skater, the board, actors, props) is lit by its program's own sun and ambient at its own normal, about 0.16 + 0.45 N.L: so
// the lamps also light the side turned away from that sun (against a flat 0.6 that side stayed four times too dark under a lamp,
// the skater a silhouette in a lit street).
float host_full_light(vec3 n, vec3 sun, bool world_receiver) {
    return world_receiver ? 0.6 : 0.16 + 0.45 * max(dot(n, sun), 0.0);
}
// HOST mod Subsurface Skin (render/host_sky.hpp HostLighting::skin_scatter; s3_frame.host_atmos.y): a cheap stand-in for subsurface
// scattering, added to the game's own skin shading (the character_skin / cacstamp_skin / cac_face programs). For one light, what
// skin sends back beyond its plain shading, per unit of that light:
//  - light carried round the terminator, further for red than green than blue (how far each travels under the skin): a wrapped
//    facing term less the facing the base shading already has (plain N.L under the sun; the lamps' light on a body is wrapped by
//    host_dynamic_wrap already, so only what reaches further counts). The curve is sharpened, so a surface facing the light gains nothing;
//  - light through thin skin lit from behind (an ear, fingers, the edge of an arm): strongest looking toward the light and at the
//    silhouette, blood red.
// n: the shading normal (soft: half way from the normal map to the surface), v: toward the camera, l: toward the light.
// HOST display choices throughout, not retail data.
vec3 host_skin_response(vec3 n, vec3 v, vec3 l, float base_wrap) {
    const vec3 reach = vec3(0.55, 0.30, 0.18);
    const float ndl = dot(n, l);
    const vec3 soft = clamp((vec3(ndl) + reach) / (1.0 + reach), 0.0, 1.0);
    const vec3 carried = max(pow(soft, 1.0 + reach) - max((ndl + base_wrap) / (1.0 + base_wrap), 0.0), vec3(0.0));
    const float edge = 1.0 - clamp(dot(n, v), 0.0, 1.0);
    const float through = pow(clamp(dot(v, -normalize(l + n * 0.4)), 0.0, 1.0), 4.0) * edge * edge * edge;
    // strengths after the first look: at 1 / 0.5 a sunlit arm washed out pink and its whole outline glowed red
    return 0.55 * carried + vec3(1.0, 0.30, 0.14) * (0.22 * through);
}
// The same from every street lamp in reach (their light is not shadowed on characters), in host_lamp_light's units.
vec3 host_skin_lamps(vec3 n, vec3 v, vec3 p, float strength) {
    vec3 sum = vec3(0.0);
    const vec3 lamp_base = host_source_colour(vec3(1.0, 0.78, 0.52), s3_frame.host_lamp_temperature);
    uvec2 lamps = host_lamp_mask(p, false);
    while ((lamps.x | lamps.y) != 0u) {
        const int i = host_next_light(lamps);
        vec3 l;
        const float reach = host_lamp_reach(i, p, l);
        if (reach > 0.0) sum += host_lamp_colour(i, lamp_base) * host_skin_response(n, v, l, host_dynamic_wrap) * reach;
    }
    // 0.5: beside a lamp the full amount outlined an arm in orange
    return sum * (0.5 * 15.0 * strength * s3_frame.host_lamp_params.z);
}
// HOST Neon Indicators' light (Graphics Overhaul; user: "it should be like a actual light too have a it blue light"): each glowing
// challenge arrow near the camera lights what is round it in its own colour, as five point lights along its tube (vk_renderer.cpp
// neon lights): a softened inverse square (1 / (d^2 + softening)) to an 8 m reach, unshadowed, wrapped facing as the lamps'.
// Fully at night, 15 % by day (host_night: a neon sign hardly shows in sunlight). In host_lamp_light's units. HOST display choices.
float host_neon_scale() { return mix(0.15, 1.0, host_night()); }
vec3 host_neon_light(vec3 n, vec3 p) {
    vec3 sum = vec3(0.0);
    const int arrows = min(int(s3_frame.host_neon_params.x), 6);
    const float range2 = s3_frame.host_neon_params.y * s3_frame.host_neon_params.y, soft = s3_frame.host_neon_params.z;
    for (int a = 0; a < arrows; ++a) {
        const vec4 s = s3_frame.host_neon_arrows[a];
        const vec3 to_centre = s.xyz - p;
        if (dot(to_centre, to_centre) > s.w * s.w) continue;
        float light = 0.0;
        for (int k = 0; k < 5; ++k) {
            const vec3 to = s3_frame.host_neon_points[a * 5 + k].xyz - p;
            const float d2 = dot(to, to);
            if (d2 >= range2) continue;
            const float x = d2 / range2;
            const vec3 l = to * inversesqrt(max(d2, 1e-6));
            const float facing = dot(n, n) > 0.0 ? max((dot(n, l) + 0.4) / 1.4, 0.0) : 0.5;
            light += facing * (1.0 - x * x) * (1.0 - x * x) / (d2 + soft);
        }
        sum += s3_frame.host_neon_colours[a].rgb * light;
    }
    return sum * host_neon_scale();
}
// The same on a dynamic pixel (the skater, the board, actors, props), as host_lamp_dynamic lights one (small wrap, the geometric
// facing, the light off the ground, a Blinn highlight with Schlick's Fresnel), unshadowed.
void host_neon_dynamic(vec3 n, vec3 g, vec3 v, vec3 p, out vec3 diffuse, out vec3 highlight) {
    diffuse = vec3(0.0);
    highlight = vec3(0.0);
    const int arrows = min(int(s3_frame.host_neon_params.x), 6);
    const float range2 = s3_frame.host_neon_params.y * s3_frame.host_neon_params.y, soft = s3_frame.host_neon_params.z;
    for (int a = 0; a < arrows; ++a) {
        const vec4 s = s3_frame.host_neon_arrows[a];
        const vec3 to_centre = s.xyz - p;
        if (dot(to_centre, to_centre) > s.w * s.w) continue;
        float d = 0.0, h = 0.0, ground = 0.0;
        for (int k = 0; k < 5; ++k) {
            const vec3 to = s3_frame.host_neon_points[a * 5 + k].xyz - p;
            const float d2 = dot(to, to);
            if (d2 >= range2) continue;
            const float x = d2 / range2;
            const float reach = (1.0 - x * x) * (1.0 - x * x) / (d2 + soft);
            const vec3 l = to * inversesqrt(max(d2, 1e-6));
            ground += reach * max(l.y, 0.0);
            const float ndl = dot(n, l);
            const float facing = max((ndl + host_dynamic_wrap) / (1.0 + host_dynamic_wrap), 0.0) * smoothstep(-0.05, 0.12, dot(g, l));
            if (facing <= 0.0) continue;
            d += facing * reach;
            const vec3 half_way = normalize(l + v);
            const float fresnel = 0.04 + 0.96 * pow(1.0 - max(dot(v, half_way), 0.0), 5.0);
            h += pow(max(dot(n, half_way), 0.0), 28.0) * 3.75 * fresnel * max(ndl, 0.0) * reach;
        }
        const vec3 c = s3_frame.host_neon_colours[a].rgb;
        diffuse += c * (d + ground * 0.3 * (0.5 - 0.5 * n.y));
        highlight += c * h;
    }
    diffuse *= host_neon_scale();
    highlight *= host_neon_scale();
}
// The three skin programs' ids (tools/generate_character_shader.py program_id of <effect>_defaultPS: the bank's word 7).
bool host_skin_program(uint program) { return program == 1897772462u || program == 720833128u || program == 175798905u; }
// tone_out's input for an output below white: tone_out(x) = 0.997 sqrt(1 - (1 - x)^2) for x in 0..1 (0.997 = 1.41 sqrt(0.5)).
vec3 host_tone_in(vec3 c) {
    const vec3 s = c * (1.0 / 0.99702);
    return 1.0 - sqrt(max(1.0 - s * s, vec3(0.0)));
}
// HOST mod Atmosphere (render/host_sky.hpp). HOST display choices throughout, not retail data.
// Fog: a haze with the distance from the camera (from 60 m; Light / Medium / Heavy reach 63 % of their most at 400 / 200 / 100 m
// more, at most 60 / 75 / 88 %). Use the sky's broad directional tint so the world fades into the horizon smoothly.
vec3 host_fog_colour_base(vec3 view);
// The fog's colour with the Graphics Overhaul's Fog Colour (a hue at the fog's own brightness) and Fog Brightness (x) when they are set.
vec3 host_fog_colour_own(vec3 view) {
    const vec3 own = host_fog_colour_base(view);
    if (s3_frame.host_fog_look.w <= 0.0) return own;
    vec3 c = own;
    if (s3_frame.host_fog_tint.w > 0.0) {
        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        c = s3_frame.host_fog_tint.rgb * (dot(own, luma) / max(dot(s3_frame.host_fog_tint.rgb, luma), 1e-4));
    }
    return clamp(c * s3_frame.host_fog_look.z, 0.0, 1.0);
}
// How much the fog's most (its veil far off) is with Fog Density d: 1 - (1 - most)^d (d 1: most itself).
float host_fog_most(float most) {
    return s3_frame.host_fog_look.w > 0.0 ? 1.0 - pow(1.0 - most, s3_frame.host_fog_look.x) : most;
}
vec3 host_fog_colour_base(vec3 view) {
    if (s3_frame.host_sky.x == 0.0) return vec3(0.62, 0.66, 0.72);
    // A sharp sample at a fixed panorama latitude stretches cloud and horizon details into vertical bands.
    // Use the already filtered sky irradiance. Tilt toward the sky to reduce ground bounce in the haze.
    const vec3 d = normalize(vec3(view.x, 0.6 * length(view.xz) + 1e-3, view.z));
    const vec3 average_radiance = host_sky_diffuse(d) * (1.0 / 3.14159265358979);
    return tone_out(average_radiance * s3_frame.host_sky.z);
}
// ==== weather ==== under rain, snow or a storm the haze takes the clouds' grey (host_weather_fog, vk_renderer.cpp)
vec3 host_fog_colour(vec3 view) {
    const vec3 own = host_fog_colour_own(view);
    return s3_on(OFF_WEATHER) ? mix(own, s3_frame.host_weather_fog.rgb, s3_frame.host_weather_fog.w) : own;
}
bool host_scene_refinements() { return s3_frame.host_atmos.w > 0.0; }
// ==== weather ==== the weather's own haze (falling rain / snow): at most host_weather_haze.y, 63 % of it host_weather_haze.x metres past
// host_weather_haze.z; combined with the Fog setting's as two veils one behind the other.
float host_weather_haze_amount(float distance) {
    if (!s3_on(OFF_WEATHER) || s3_frame.host_weather_haze.y <= 0.0) return 0.0;
    return s3_frame.host_weather_haze.y * (1.0 - exp(-max(distance - s3_frame.host_weather_haze.z, 0.0) / s3_frame.host_weather_haze.x));
}
bool host_weather_hazy() { return s3_on(OFF_WEATHER) && s3_frame.host_weather_haze.y > 0.0; }
float host_fog_amount_own(vec3 view);
float host_fog_amount(vec3 view) {
    const float own = host_fog_amount_own(view);
    const float weather = host_weather_haze_amount(length(view));
    return 1.0 - (1.0 - own) * (1.0 - weather);
}
float host_fog_amount_own(vec3 view) {
    const float distance = length(view);
    const int mode = int(s3_frame.host_atmos.x);
    if (mode <= 0) return 0.0;
    const float reach = mode == 1 ? 400.0 : mode == 2 ? 200.0 : 100.0;
    const float most = mode == 1 ? 0.6 : mode == 2 ? 0.75 : 0.88;
    if (s3_frame.host_fog_look.w > 0.0) { // the Graphics Overhaul's Fog Density / Fog Start (the block below with them)
        const float density = s3_frame.host_fog_look.x;
        float depth = max(distance - s3_frame.host_fog_look.y, 0.0) / reach * density;
        if (host_scene_refinements()) {
            const float low_angle = 1.0 - smoothstep(0.03, 0.32, abs(view.y) / max(distance, 1.0));
            const float dusk = 1.0 - abs(2.0 * host_night() - 1.0);
            depth += max(distance - min(28.0, s3_frame.host_fog_look.y), 0.0) / 420.0 * low_angle * (0.30 + 0.65 * dusk) * density;
        }
        return host_fog_most(most) * (1.0 - exp(-depth));
    }
    float optical_depth = max(distance - 60.0, 0.0) / reach;
    if (host_scene_refinements()) {
        // Favor low sight lines. Nearby obstacles stay outside the haze.
        const float low_angle = 1.0 - smoothstep(0.03, 0.32, abs(view.y) / max(distance, 1.0));
        const float dusk = 1.0 - abs(2.0 * host_night() - 1.0);
        optical_depth += max(distance - 28.0, 0.0) / 420.0 * low_angle * (0.30 + 0.65 * dusk);
    }
    return most * (1.0 - exp(-optical_depth));
}
// ==== weather ==== (render/host_sky.hpp HostWeatherFrame; research/modding/WEATHER.md). HOST display choices throughout, not retail data.
// Hashes without sine (D. Hoskins), value noise and a four-octave fbm, in world metres.
float wx_hash(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.x + p3.y) * p3.z);
}
vec2 wx_hash2(vec2 p) {
    vec3 p3 = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    p3 += dot(p3, p3.yzx + 33.33);
    return fract((p3.xx + p3.yz) * p3.zy);
}
float wx_noise(vec2 p) {
    const vec2 i = floor(p), f = fract(p);
    const vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(wx_hash(i), wx_hash(i + vec2(1.0, 0.0)), u.x), mix(wx_hash(i + vec2(0.0, 1.0)), wx_hash(i + vec2(1.0, 1.0)), u.x), u.y);
}
float wx_fbm(vec2 p) {
    float sum = 0.0, amplitude = 0.5;
    for (int i = 0; i < 4; ++i) {
        sum += amplitude * wx_noise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + vec2(17.3, -9.1);
        amplitude *= 0.5;
    }
    return sum / 0.9375;
}
// How much of the occlusion map's four cells round uv (one gather) cover height y: something more than 30 cm above it. 0..1.
float host_weather_covered(vec2 uv, float y) {
    const vec4 depth = textureGather(sampler2D(host_weather_occlusion, shadow_point_sampler), uv);
    const vec4 top = s3_frame.host_weather_occl_depth.x - depth * s3_frame.host_weather_occl_depth.y;
    return dot(step(vec4(y + 0.3), top), vec4(0.25));
}
// How open to the sky p is (1 open, 0 under a roof, a bridge, a tree): the top-down occlusion map holds the highest surface over every
// 16 cm cell of the 160 m around the camera; p is under cover where something is more than 30 cm above it (16 taps: soft edges). Only a
// WIDE cover counts: p stays open unless the map is covered 24 cm to each side of it along x and along z as well, so thin things (a rail,
// a wire, a lamp's arm, a bench's slats) let the rain and snow under them as they would (user, 2026-12-05: "if the object is thin enough
// like a rail ... the snow would get under"). Outside the map, or before it is drawn: open.
float host_weather_open(vec3 p) {
    const vec4 o = s3_frame.host_weather_occl;
    if (o.w == 0.0 || (s3_frame.host_weather_parts.x & 32u) != 0u) return 1.0;
    vec2 uv = (p.xz - o.xy) * o.z;
    if (uv.x <= 0.0 || uv.y <= 0.0 || uv.x >= 1.0 || uv.y >= 1.0) return 1.0;
    const float texel = 1.0 / float(textureSize(sampler2D(host_weather_occlusion, shadow_point_sampler), 0).x);
    // looked up a little off p, by a noise (up to 1.25 cells): a cover's edge (a canopy's, a roof's) comes out ragged as it would,
    // not in the map's 16 cm steps
    uv += (vec2(wx_noise(p.xz * 2.7), wx_noise(p.xz * 2.7 + 17.0)) - 0.5) * (2.5 * texel);
    float covered = 0.0;
    for (int k = 0; k < 4; ++k)
        covered += 0.25 * host_weather_covered(uv + texel * vec2((k & 1) != 0 ? 0.75 : -0.75, (k & 2) != 0 ? 0.75 : -0.75), p.y);
    if (covered <= 0.0) return 1.0;
    const float r = 1.5 * texel;
    const float wide = min(min(host_weather_covered(uv + vec2(r, 0.0), p.y), host_weather_covered(uv - vec2(r, 0.0), p.y)),
                           min(host_weather_covered(uv + vec2(0.0, r), p.y), host_weather_covered(uv - vec2(0.0, r), p.y)));
    return 1.0 - covered * wide;
}
// The footprint at world xz (binding 23's G at the nearest cell: an entry of the print table): where it falls in the shoe print's
// texture (its own frame, mirrored for the right foot; outside 0..1: none).
vec2 host_snow_print_at(vec2 xz) {
    const vec2 uv = xz * s3_frame.host_weather_tracks.z;
    const vec2 cells = vec2(textureSize(sampler2D(host_weather_tracks_map, samplers[0]), 0));
    const ivec2 cell = ivec2(mod(floor(uv * cells), cells));
    const uint id = uint(texelFetch(sampler2D(host_weather_tracks_map, samplers[0]), cell, 0).g * 255.0 + 0.5);
    if (id == 0u) return vec2(-1.0);
    const vec4 p = s3_frame.host_weather_prints[id];
    const vec2 heading = vec2(sin(p.z), cos(p.z));
    const vec2 d = xz - p.xy;
    const float along = dot(d, heading), across = dot(d, vec2(-heading.y, heading.x)) * p.w;
    return vec2(across / s3_frame.host_weather_print.x + 0.5, along / s3_frame.host_weather_print.y + 0.5);
}
// How deep the wheels' tracks and the footprints cut the lying snow at world xz (vk_renderer: WeatherTracks, binding 23): 0 untouched ..
// 1 down to the ground; 0 outside the map's square or while it is not live. R: the wheels' cut (filtered); G: the footprint there,
// whose dent is the shoe print texture's G (the sole without its tread, soft-walled: the parallax march slices a sharp tread into
// steps), at mip `print_lod` (the pixel's size on it). The tread is shading on the dent's floor (host_snow_tread).
float host_snow_cut(vec2 xz, float print_lod) {
    if (s3_frame.host_weather_tracks.w <= 0.0) return 0.0;
    const vec2 inside = (xz - s3_frame.host_weather_tracks.xy) * s3_frame.host_weather_tracks.z;
    if (inside.x <= 0.0 || inside.y <= 0.0 || inside.x >= 1.0 || inside.y >= 1.0) return 0.0;
    float cut = textureLod(sampler2D(host_weather_tracks_map, samplers[0]), xz * s3_frame.host_weather_tracks.z, 0.0).r;
    const vec2 at = host_snow_print_at(xz);
    if (at.x > 0.0 && at.y > 0.0 && at.x < 1.0 && at.y < 1.0) {
        float sole;
        if (s3_frame.host_weather_print.w > 0.5) sole = textureLod(sampler2D(host_weather_print_map, samplers[3]), at, print_lod).g;
        else { // no print texture (a Weather pack before 1.2.0): an oval sole
            const vec2 o = (at - 0.5) * vec2(2.2, 2.07);
            sole = clamp((1.0 - length(o)) * 6.0, 0.0, 1.0);
        }
        cut = max(cut, sole * s3_frame.host_weather_print.z);
    }
    return cut;
}
// The tread on a footprint's floor at world xz: 1 a lug's dent (and the rim) .. about 0.72 a groove between; 1 off a print.
float host_snow_tread(vec2 xz, float print_lod) {
    if (s3_frame.host_weather_tracks.w <= 0.0 || s3_frame.host_weather_print.w <= 0.5) return 1.0;
    const vec2 at = host_snow_print_at(xz);
    if (!(at.x > 0.0 && at.y > 0.0 && at.x < 1.0 && at.y < 1.0)) return 1.0;
    const vec2 t = textureLod(sampler2D(host_weather_print_map, samplers[3]), at, print_lod).rg;
    return t.g > 0.05 ? clamp(t.r / t.g, 0.0, 1.0) : 1.0;
}
// ---- the lying snow's layer, shared by the ground's snow (the weather block in main) and the characters' burial in it
// (host_snow_buries): keep them one, or the wheels sink to another depth than the layer the ground draws.
// How much snow covers ground point xz (0..1, before the tracks): up = smoothstep(0.35, 0.8, its normal's y), open its sky
// (host_weather_open), lying how much has built up; near 0..1 how close it is seen (a part cover is fine specks up close). The noises
// run on turned axes (no square cells), the edges are wide, and up close a part cover is fine specks of snow rather than a
// see-through veil (user, 2026-12-05: snow building up or melting looked "very blocky").
float host_snow_cover(vec2 xz, float up, float open, float lying, float near) {
    const vec2 turned = mat2(0.8, 0.6, -0.6, 0.8) * xz;
    const float field = up * open * (0.62 + 0.38 * wx_fbm(turned * 0.45)) + 0.1 * (wx_fbm(turned * 4.3 + 3.1) - 0.5);
    const float threshold = 1.02 - lying;
    float snow = smoothstep(threshold - 0.04, threshold + 0.16, field);
    if (snow > 0.0 && snow < 1.0) {
        const float fine = wx_noise(turned * 38.0 + 11.0);
        snow = mix(snow, smoothstep(0.92 - snow, 1.08 - snow, fine), 0.6 * near);
    }
    return snow;
}
// How thick the layer lies there (m): up to 8 cm (0.08 x lying x intensity^2: Weather Intensity 10 fully built up; about 3.5 cm at 7,
// under 1 cm at 3) on near-flat open ground (normal_y its normal's y), seen within 25 m (eye_distance).
float host_snow_layer(float snow, float open, float normal_y, float eye_distance) {
    const float intensity = s3_frame.host_weather_ground.w;
    return 0.08 * s3_frame.host_weather_ground.x * intensity * intensity * open * smoothstep(0.5, 1.0, snow) *
           smoothstep(0.85, 0.95, normal_y) * (1.0 - smoothstep(15.0, 25.0, eye_distance));
}
// The eye ray through the layer, from where it enters the layer's top (top, world xz) to where it meets the ground (bottom), against its
// height field (depth x (1 - the tracks' cut)): how far along it (0..1) it meets the snow's surface; 1 the ground (a groove cut to it).
float host_snow_march(vec2 top, vec2 bottom, float depth, float print_lod) {
    const int steps = int(clamp(length(top - bottom) / 0.02, 3.0, 24.0));
    for (int k = 0; k <= steps; ++k) {
        const float f = float(k) / float(steps);
        const float gap = depth * (1.0 - f) - depth * (1.0 - host_snow_cut(mix(top, bottom, f), print_lod));
        if (gap <= 0.0) { // under the surface: between the last step and this one, found by halving (4 times)
            if (k == 0) return 0.0;
            float lo = float(k - 1) / float(steps), hi = f;
            for (int b = 0; b < 4; ++b) {
                const float mid = 0.5 * (lo + hi);
                const float g = depth * (1.0 - mid) - depth * (1.0 - host_snow_cut(mix(top, bottom, mid), print_lod));
                if (g <= 0.0) hi = mid; else lo = mid;
            }
            return 0.5 * (lo + hi);
        }
    }
    return 1.0;
}
#ifdef SKATE3_NATIVE_CHARACTER
// ==== weather ==== (HOST) The snow's layer is drawn by parallax on the ground (the ground itself stays where it is): the depth buffer
// holds the ground, so the board's wheels, the shoes and anything else standing on it were drawn whole over the snow they stand in
// (user, 2026-12-09: "cause of the POM on the floor for snow in low cam the wheels dont get occluded by the fake depth and look off").
// A character's pixel at p within the layer's height above the ground under the player (host_snow_ground, near them): the ray from the
// eye through p goes on to the ground; the layer that ground pixel drew (host_snow_cover / host_snow_layer / host_snow_march, its
// numbers) is marched as the ground marched it, and p is buried when the snow's surface comes before p along the ray: the pixel is
// left to the ground, which shows that surface there. pixel: p's pixel size (m), for the ground's own (its specks, the print's mip).
bool host_snow_buries(vec3 p, float pixel) {
    const vec4 reach = s3_frame.host_snow_reach;
    if (reach.w <= 0.0 || s3_frame.host_weather_tracks.w <= 0.0 || s3_frame.host_weather_ground.x <= 0.0) return false;
    const vec3 n = s3_frame.host_snow_ground.xyz;
    const float h = dot(n, p) - s3_frame.host_snow_ground.w; // p's height above the ground
    const float intensity = s3_frame.host_weather_ground.w;
    if (h < -0.03 || h >= 0.08 * s3_frame.host_weather_ground.x * intensity * intensity) return false; // (above the thickest layer now)
    if (dot(p.xz - reach.xy, p.xz - reach.xy) > reach.z * reach.z) return false;
    const vec3 eye = pc.camera_position.xyz;
    const vec3 v = normalize(p - eye);
    const float descent = -dot(v, n);
    if (descent <= 1e-3) return false; // seen from the layer's height or below: the ground there is not this one
    const float along = max(h, 0.0) / descent; // from p to the ground along the ray
    const vec3 ground = p + v * along;
    const float up = smoothstep(0.35, 0.8, n.y);
    if (up <= 0.0) return false;
    const float open = host_weather_open(ground);
    if (open <= 0.0) return false;
    // the ground pixel's size there: p's, stretched along the ray by how flat the ray meets the ground
    const float ground_pixel = pixel * sqrt(1.0 + 1.0 / max(descent * descent, 1e-4));
    const float near = 1.0 - clamp(ground_pixel * 20.0, 0.0, 1.0);
    const float snow = host_snow_cover(ground.xz, up, open, s3_frame.host_weather_ground.x, near);
    const float depth = host_snow_layer(snow, open, n.y, length(ground - eye));
    if (depth <= 0.004) return false;
    const float down = max(descent, 0.04); // (as the ground's march: a grazing ray enters at most 25 x the depth before)
    const vec3 top = ground - v * (depth / down);
    const float print_lod = log2(max(ground_pixel, 1e-5) /
                                 (s3_frame.host_weather_print.x / float(textureSize(sampler2D(host_weather_print_map, samplers[3]), 0).x)));
    const float hit = host_snow_march(top.xz, ground.xz, depth, print_lod);
    return (1.0 - hit) * (depth / down) > along + 0.002; // the surface lies before p (2 mm: no speckle where they meet)
}
#endif
// Raindrops landing in standing water: rings spreading from random points in 0.5 m cells, each cell its own beat. Returns the slope (xz)
// the rings give the water's surface.
vec2 host_rain_ripples(vec2 xz, float t, float rate) {
    vec2 slope = vec2(0.0);
    const vec2 cell = floor(xz * 2.0);
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
            const vec2 c = cell + vec2(float(i), float(j));
            const vec2 h = wx_hash2(c);
            const vec2 d = xz - (c + h) * 0.5;
            const float r = length(d);
            if (r > 0.5) continue; // (its rings never reach here: most of the nine cells, skipped before the sine and the exponential)
            const float phase = fract(t * (0.8 + 0.6 * h.y) * rate + h.x * 7.13);
            const float x = (r - phase * 0.42) * 38.0;
            const float fade = (1.0 - phase) * (1.0 - phase);
            slope += d / max(r, 1e-4) * (sin(x) * exp(-0.05 * x * x) * fade);
        }
    return slope * 0.12;
}
// The previous frame's picture along the reflected ray r from p (world): marched through its own depth with its own view-projection
// (vk_renderer.cpp copies both after each scene pass), refined by bisection. found 0..1: fades at the screen's edges and with the
// distance. spread > 0: a rough surface, the reflection blurred more the further it travelled. steps (at most 16) of growing length
// (x growth each): standing water 16, the rest of the wet ground 10 (blurred anyway; ==== weather ==== cost, research/modding/WEATHER.md).
vec3 host_weather_ssr(vec3 p, vec3 r, float spread, int steps, float growth, out float found) {
    found = 0.0;
    if (s3_frame.host_weather_ground.z == 0.0) return vec3(0.0);
    const mat4 pv = s3_frame.host_prev_view_projection;
    const vec4 c0 = pv * vec4(p, 1.0);
    if (c0.w <= 0.1 || c0.w > 130.0) return vec3(0.0); // far ground: the live cube / the clouds
    // (the clip position is linear along the ray: c0 + cr t, one multiply-add a step instead of the whole matrix)
    const vec4 cr = pv * vec4(r, 0.0);
    float t = 0.03 + 0.004 * c0.w, dt = 0.1 + 0.014 * c0.w, last = 0.0;
    vec2 hit = vec2(-1.0);
    for (int i = 0; i < 16 && i < steps; ++i) {
        const vec4 c = c0 + cr * t;
        if (c.w <= 0.1) break;
        const vec2 uv = c.xy / c.w * 0.5 + 0.5;
        if (uv.x < 0.0 || uv.y < 0.0 || uv.x > 1.0 || uv.y > 1.0) break;
        // perspective_reverse_z: the depth is near / w and clip.z is near, so the surface's distance is clip.z / depth
        const float scene = textureLod(sampler2D(host_prev_depth, shadow_point_sampler), uv, 0.0).r;
        const float behind = c.w - c.z / max(scene, 1e-7);
        if (behind > 0.0) {
            if (behind < max(0.3, dt * 2.5)) { // through a surface (not behind a thin one far in front)
                float a = last, b = t;
                for (int k = 0; k < 4; ++k) {
                    const float m = 0.5 * (a + b);
                    const vec4 cm = c0 + cr * m;
                    const float sm = textureLod(sampler2D(host_prev_depth, shadow_point_sampler), cm.xy / cm.w * 0.5 + 0.5, 0.0).r;
                    if (cm.w - cm.z / max(sm, 1e-7) > 0.0) b = m; else a = m;
                }
                const vec4 cb = c0 + cr * b;
                hit = cb.xy / cb.w * 0.5 + 0.5;
                t = b;
            }
            break;
        }
        last = t;
        if (last >= 45.0) break; // (any hit further along, at 45 m or more, fades to nothing: found below)
        t += dt;
        dt *= growth;
    }
    if (hit.x < 0.0) return vec3(0.0);
    const vec2 edge = min(hit, 1.0 - hit);
    found = smoothstep(0.0, 0.07, min(edge.x, edge.y)) * (1.0 - smoothstep(25.0, 45.0, t)) * (1.0 - smoothstep(100.0, 130.0, c0.w));
    vec3 c = textureLod(sampler2D(host_prev_colour, samplers[1]), hit, 0.0).rgb;
    if (spread > 0.0) {
        const vec2 size = vec2(textureSize(sampler2D(host_prev_colour, samplers[1]), 0));
        const float pixels = clamp(spread * t * size.y / max(c0.w, 1.0), 0.0, 24.0);
        if (pixels > 0.75) {
            const vec2 o = vec2(pixels) / size;
            c = c * 0.36 + 0.16 * (textureLod(sampler2D(host_prev_colour, samplers[1]), hit + vec2(o.x, 0.0), 0.0).rgb +
                                   textureLod(sampler2D(host_prev_colour, samplers[1]), hit - vec2(o.x, 0.0), 0.0).rgb +
                                   textureLod(sampler2D(host_prev_colour, samplers[1]), hit + vec2(0.0, o.y), 0.0).rgb +
                                   textureLod(sampler2D(host_prev_colour, samplers[1]), hit - vec2(0.0, o.y), 0.0).rgb);
        }
    }
    return c;
}
// The cloud deck over the sky dome (view: along the pixel; display space): grey, thicker and darker in patches (or broken into clouds), drifting, lit from inside
// by the lightning (brightest toward the strike). colour: what the sky shows without it.
vec3 host_weather_clouds(vec3 colour, vec3 view) {
    if (s3_frame.host_weather_extra.z > 0.0) // a sunny day: the sky's blue deeper
        colour = max(mix(vec3(dot(colour, vec3(0.2126, 0.7152, 0.0722))), colour, 1.0 + 0.35 * s3_frame.host_weather_extra.z), 0.0);
    const float cover = s3_frame.host_weather_sky.w * s3_frame.host_weather.y;
    if (cover <= 0.0) return colour;
    const vec3 d = normalize(view);
    const float h = max(d.y, 0.0) + 0.04;
    const vec2 deck = d.xz / h * 1.4 + vec2(0.011, 0.006) * s3_frame.host_weather.z; // km on a deck about 1.4 km up
    const float n = wx_fbm(deck * 1.1) * 0.75 + wx_noise(deck * 4.3) * 0.25;
    const float thick = smoothstep(0.3, 0.8, n);
    // a broken deck (a light Cloudy): only its thicker patches, the sky's blue between them; their middles whiter than a deck's
    const float broken = s3_frame.host_weather_extra.y;
    const float patches = mix(1.0, smoothstep(0.42, 0.62, n), broken);
    vec3 cloud = s3_frame.host_weather_sky.rgb * mix(1.1, mix(0.72, 1.0, broken), thick);
    const float toward = max(dot(d, s3_frame.host_weather_flash.xyz), 0.0);
    cloud += vec3(0.78, 0.84, 1.0) * (s3_frame.host_weather.w * (0.4 + 1.4 * pow(toward, 4.0)) * mix(0.75, 1.0, thick));
    return mix(colour, cloud, clamp(cover * patches * mix(0.82, 1.0, thick), 0.0, 1.0));
}
// Street lamp bloom follows the viewing ray. Its radius grows slowly with distance.
// The sky provides a ray direction but never occludes the halo.
vec3 host_light_halo(vec3 view, float strength, bool sky) {
    const int count = min(int(s3_frame.host_lamp_params.w), 64);
    uvec2 heads;
    if (pc.camera_position.w == 0.0) {
        const ivec2 band = clamp(ivec2(gl_FragCoord.xy * s3_frame.host_halo_screen.xy), ivec2(0), ivec2(31));
        heads = s3_frame.host_halo_masks[band.x].xy & s3_frame.host_halo_masks[band.y].zw;
    } else {
        // Reflections use a different view projection from the main scene.
        heads.x = count >= 32 ? ~0u : (1u << count) - 1u;
        heads.y = count >= 64 ? ~0u : (1u << max(count - 32, 0)) - 1u;
    }
    if ((heads.x | heads.y) == 0u) return vec3(0.0);
    const vec3 cam = pc.camera_position.xyz;
    const float len = length(view);
    if (len < 1e-3) return vec3(0.0);
    const vec3 dir = view / len;
    float halo = 0.0;
    vec3 halo_colour = vec3(0.0);
    const vec3 fallback = host_lamp_display_colour(vec3(1.0, 0.86, 0.62));
    while ((heads.x | heads.y) != 0u) {
        const int i = host_next_light(heads);
        const vec3 to = s3_frame.host_lamp_heads[i].xyz - cam;
        const float t = dot(to, dir);
        if (t <= 0.2 || (!sky && t >= len)) continue;
        const vec3 offset = to - dir * t;
        const float miss2 = dot(offset, offset);
        const float radius = 0.22 + 0.008 * t;
        const float radius2 = radius * radius;
        if (miss2 > 16.0 * radius2) continue; // beyond four radii the Gaussian tail is below 1.2e-7
        // A nearby foreground surface clips the halo over its physical radius.
        // The ramp also keeps lighting steady when the head crosses the near plane.
        const float depth_fade = sky ? 1.0 : smoothstep(0.0, radius, len - t);
        const float near_fade = smoothstep(0.2, 0.55, t);
        const float weight = exp(-miss2 / radius2) * depth_fade * near_fade * s3_frame.host_lamp_heads[i].w;
        halo += weight;
        halo_colour += host_head_display_colour(i, fallback) * weight;
    }
    return halo_colour * (0.15 * min(1.0, 1.5 / max(halo, 1e-6)) * strength); // 0.32 (and up to 2 overlapping) was too much
}
// HOST (custom maps): the glow around an emissive object, as Blender's own render shows it: along the view ray to this pixel, light
// in the emission's colour hugging the object's outline and fading over about its own size (only where the object is in front of
// the surface). Soft by day; at night (`night` 0..1, the street lamps' strength) it is as bright as the object itself.
vec3 host_emissive_halo(vec3 p, float night) {
    const int count = min(int(s3_frame.host_glow_params.x), 16);
    if (count == 0) return vec3(0.0);
    const vec3 cam = pc.camera_position.xyz;
    const vec3 v = p - cam;
    const float len = length(v);
    if (len < 1e-3) return vec3(0.0);
    const vec3 dir = v / len;
    vec3 halo = vec3(0.0);
    for (int i = 0; i < count; ++i) {
        const vec3 to = s3_frame.host_glows[i].xyz - cam;
        const float r = max(s3_frame.host_glows[i].w, 0.05);
        const float t = dot(to, dir);
        if (t <= 0.1 || t > len + 0.25 * r) continue; // the object is behind this surface
        const float miss = length(to - dir * t);
        const float edge = max(miss - 0.75 * r, 0.0) / (0.35 * r + 0.25); // 0 on the object's outline, 1 about a third of its size away
        const float strength = clamp(s3_frame.host_glow_colours[i].w, 0.0, 4.0);
        halo += s3_frame.host_glow_colours[i].rgb * exp(-edge * edge) * (0.08 + 0.04 * strength);
    }
    // a little noise (1 / 255) so the smooth falloff over a dark sky does not show 8-bit steps
    const float dither = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) - 0.5;
    return max(halo * mix(0.3, 1.0, night) + dither / 255.0, vec3(0.0));
}
// The lit head itself: surfaces within 0.9 m of a light glow (its underside most), 0..1.
float host_lamp_glow(vec3 n, vec3 p, float strength, out vec3 colour) {
    float glow = 0.0;
    const vec3 fallback = host_lamp_display_colour(vec3(1.0, 0.9, 0.7));
    colour = fallback;
    uvec2 heads = host_lamp_mask(p, true);
    while ((heads.x | heads.y) != 0u) {
        const int i = host_next_light(heads);
        const vec3 to = s3_frame.host_lamp_heads[i].xyz - p;
        if (dot(to, to) > 0.81) continue;
        const float weight = (1.0 - smoothstep(0.25, 0.9, length(to))) * (n.y < -0.3 ? 1.0 : 0.4) * s3_frame.host_lamp_heads[i].w;
        if (weight > glow) {
            glow = weight;
            colour = host_head_display_colour(i, fallback);
        }
    }
    return clamp(glow * strength, 0.0, 1.0);
}
// HOST mod Dynamic Lighting with the HDRI's sun (host_light.y = 1): the static world's sun shadow from the world-shadow map (fitted to
// that sun around the camera; WorldShadow_MatRow rows, the CSM tiles' clip-to-uv mapping), 3 x 3 bilinear PCF (textureGather of
// each tap's 2 x 2 texels) and a normal offset; it fades out toward the map's edge instead of stopping at it.
float host_world_shadow(vec3 p, vec3 n) {
    const vec4 P = vec4(p + n * 0.08, 1.0);
    const float x = dot(s3_frame.world_row[0], P), y = dot(s3_frame.world_row[1], P), d = dot(s3_frame.world_row[2], P);
    const float edge = max(abs(x), abs(y));
    if (edge >= 0.99) return 1.0;
    const vec2 tc = vec2(x * 0.5 + 0.5, y * -0.5 + 0.5);
    const float size = float(textureSize(sampler2D(shadow_world_depth, shadow_point_sampler), 0).x);
    const float ref = clamp(d - 0.0015, 0.0, 1.0);
    float lit = 0.0;
    for (int j = -1; j <= 1; ++j)
        for (int i = -1; i <= 1; ++i) {
            const vec2 st = (tc + vec2(i, j) / size) * size - 0.5;
            const vec2 f = fract(st);
            const vec4 depth = textureGather(sampler2D(shadow_world_depth, shadow_point_sampler), (floor(st) + 1.0) / size);
            const vec4 pass = step(vec4(ref), depth); // gather order: (0, 1), (1, 1), (1, 0), (0, 0)
            lit += mix(mix(pass.w, pass.z, f.x), mix(pass.x, pass.y, f.x), f.y);
        }
    return mix(lit / 9.0, 1.0, smoothstep(0.75, 0.99, edge));
}
// The static world's sun shadow and sky occlusion come from the baked lightmap, whose sun is the same sun (direction) the live light
// uses: `baked` is its squared luminance (linear light). Open shade sits near 0.12 and a sunlit floor near 0.45, so
//  - occlusion = baked / 0.12 (0.15..1): corners, undersides and tunnels keep the retail darkening of the sky ambient;
//  - shadow = (baked - 0.12) / (0.33 N.L) (0..1): where the baked sun reached, at the map's full resolution and range (no pop-in,
//    no texel steps). The light itself (the sun's strength and colour, the sky ambient, night) is live; the baked brightness is not
//    shown. HOST display choices (0.12 / 0.33), not retail data. Characters and props keep the cascades' real-time shadows.
// host_dynamic_light also returns, in host_sun_share, the share of the light that the sun gives (0..1). The live cascade shadow
// only attenuates that share, so a dim night sun casts a faint shadow and lamp light remains in the shadow.
float host_sun_share = 0.0;
bool host_sun_lit_material = false; // main(): this pixel's material is FLAG_HOST_SUN_LIT (a custom map: no baked sun shadow)
// ==== skate 1 / skate 2 worlds ==== what takes a Skate 1 / Skate 2 decoded lightmap's light (its luminance, linear) to Skate 3's baked
// scale, where the sunlit ground is 0.45 and open shade 0.12: 0.45 / the game's sunlit ground. main() divides the live light by it again,
// so Dynamic Lighting keeps the game's own brightness. PROVISIONAL (HOST calibration, 2026-12-03, the baked value read in the lit path
// in hidden runs): Skate 1 Cathedral plaza sunlit 0.65, the tower's shadow 0.13; Skate 2 Old Town sunlit road 1.35 (its lightmaps
// saturate there), a tree's shadow 0.08. Both shade much deeper under their sun than Skate 3's lightmaps do.
float host_foreign_baked_scale(bool skate1) { return skate1 ? 0.7 : 0.33; }
// ==== skate 1 / skate 2 worlds ==== the decoded lightmap of a Skate 1 / Skate 2 material (FLAG_SKATE2_LIGHTMAP), in this shader's
// gamma-space lightmap: the stand-in inputs' (main), and the weather step's for a pixel its game's own program drew (there the
// stand-in inputs are skipped). lightmap_id = the material's lightmap, word = its reserved[0] (channel, ramp bit, ramp / chroma id).
vec3 host_foreign_lightmap(uint lightmap_id, uint word, vec2 lightmap_uv) {
    const vec4 lm4 = textureLod(sampler2D(textures[nonuniformEXT(lightmap_id)], samplers[1]), lightmap_uv, 0.0);
    const uint channel = word >> 30;
    const float selected = channel == 0u ? lm4.r : channel == 1u ? lm4.g : channel == 2u ? lm4.b : dot(lm4.rgb, vec3(0.33, 0.34, 0.33));
    if ((word & SKATE1_RAMP_BIT) != 0u) {
        // ==== skate it world ==== a 512-texel ramp is a Skate It level's lightmap colour table, GX map7 (research/SKATE_IT_WORLD.md 5,
        // RECOVERED from main.dol: 512 x 4 RGBA8 filled on the CPU; the lightmapped TEV programs' indirect stage reads the lightmap ONCE,
        // its T component = the texel's blue byte v (8-bit format, no bias), through the matrix s = 0.5 x 2^2 = 2v texels: u = v / 256;
        // then CPREV x diffuse x 2, clamped). The texel 2v as fetched: map7's sampler filter is not read (INFERRED: the texel itself).
        if (textureSize(sampler2D(textures[nonuniformEXT(word & 0x1FFFFFFFu)], samplers[1]), 0).x == 512) {
            const int v = int(round(clamp(lm4.b, 0.0, 1.0) * 255.0));
            const vec3 lut = texelFetch(sampler2D(textures[nonuniformEXT(word & 0x1FFFFFFFu)], samplers[1]), ivec2(2 * v, 0), 0).rgb;
            return lut * 2.0 / uintBitsToFloat(0x3fb47ae1u); // the Skate 3 postfx gain (1.41) bloom.frag adds, taken back as for Skate 1
        }
        // GetLightMap's four fetches (tfetch2D OffsetX / OffsetY = +-0.5 texel, each filtered) averaged: a 2 x 2 box over the
        // bilinear lightmap, which softens the baked shadows' texel steps (the Community Centre pyramid's stair-stepped edge)
        const vec2 half_texel = 0.5 / vec2(textureSize(sampler2D(textures[nonuniformEXT(lightmap_id)], samplers[1]), 0));
        vec4 taps = vec4(0.0);
        for (int k = 0; k < 4; ++k)
            taps += textureLod(sampler2D(textures[nonuniformEXT(lightmap_id)], samplers[1]),
                               lightmap_uv + half_texel * vec2((k & 1) != 0 ? 1.0 : -1.0, (k & 2) != 0 ? 1.0 : -1.0), 0.0);
        taps *= 0.25;
        const float selected = channel == 0u ? taps.r : channel == 1u ? taps.g : channel == 2u ? taps.b : dot(taps.rgb, vec3(0.33, 0.34, 0.33));
        // ==== skate 1 lighting ==== (research/SKATE1_WORLD.md "Lighting", RECOVERED from Skate 1's common_lighting.h GetLightMap and
        // RenderMan::Update_LightmapLUTTexture): lm_col = lightmapLUTTexture(lm_val, 0.5) x diffuse_scale, the 32-texel ramp sampled
        // linearly (texel centres at (i + 0.5) / 32), the diffuse scale in the ramp texture's alpha x 4 (assets/world_district.cpp).
        // The pixel programs multiply the diffuse by it in display space (vDiffuse = cDiffuse x (lm_col + kd)) and write the result
        // with no further gain (PS_Fog_Bloom_Tone_SpecBias: fog, exposure.x = 1), so the division below takes back the Skate 3
        // postfx gain (c254.x = 1.41) bloom.frag puts on every frame, as the Skate 1 sky does. NOT ported: HackDiffuse_NDotL's kd,
        // ambient_color (0 on most materials) and the specular terms.
        const uint ramp = word & 0x1FFFFFFFu;
        const float x = clamp(selected * 32.0 - 0.5, 0.0, 31.0);
        const int i0 = int(floor(x));
        const int i1 = min(i0 + 1, 31);
        const vec4 r0 = texelFetch(sampler2D(textures[nonuniformEXT(ramp)], samplers[1]), ivec2(i0, 0), 0);
        const vec4 r1 = texelFetch(sampler2D(textures[nonuniformEXT(ramp)], samplers[1]), ivec2(i1, 0), 0);
        const vec4 c = mix(r0, r1, x - float(i0));
        return c.rgb * (c.a * 4.0) / uintBitsToFloat(0x3fb47ae1u);
    } else {
        const vec3 chroma = textureLod(sampler2D(textures[nonuniformEXT(word & 0x1FFFFFFFu)], samplers[1]), lightmap_uv, 0.0).rgb;
        return selected * sqrt(chroma * 4.5);
    }
}
#ifdef SKATE3_NATIVE_WORLD
// ==== skate it world ==== the water (HOST family 44, renderer/src/visual_map.cpp): Skate It's waterfx TEV stages as main.dol sets them
// (draws 0x80283C5C / 0x802830AC, side-session notes skate-it/tev.md "Water"; RECOVERED unless marked). Inputs: the level's table row 1
// (SkateItLightmapLut::water_texels): C0..C2, s, k1, k2 and the two scrolls. GX's t runs down a texture and this map's rows are stored
// bottom-up, so a GX coordinate (s, t) is sampled at (s, 1 - t). Returns the TEV's output colour (alpha C0.a: 1 in every collection).
float skate_it_water_word(uint table, int i) {
    const uvec4 b = uvec4(round(texelFetch(sampler2D(textures[nonuniformEXT(table)], samplers[1]), ivec2(i, 1), 0) * 255.0));
    return uintBitsToFloat(b.r << 24 | b.g << 16 | b.b << 8 | b.a);
}
vec3 skate_it_water(uint map1, uint map0, uint table, bool lightmapped, vec2 uv_dx, vec2 uv_dy) {
    const vec3 c0 = texelFetch(sampler2D(textures[nonuniformEXT(table)], samplers[1]), ivec2(0, 1), 0).rgb;
    const vec3 c1 = texelFetch(sampler2D(textures[nonuniformEXT(table)], samplers[1]), ivec2(1, 1), 0).rgb;
    const vec3 c2 = texelFetch(sampler2D(textures[nonuniformEXT(table)], samplers[1]), ivec2(2, 1), 0).rgb;
    const float s = skate_it_water_word(table, 3), k1 = skate_it_water_word(table, 4), k2 = skate_it_water_word(table, 5);
    const vec2 v1 = vec2(skate_it_water_word(table, 6), skate_it_water_word(table, 7));
    const vec2 v2 = vec2(skate_it_water_word(table, 8), skate_it_water_word(table, 9));
    // TEXMTX1 / 2 = k (TEX0 + scroll x frames): the scroll moves once a drawn frame, no dt. shortcut: 30 frames a second (INFERRED, the
    // game's frame cadence was not traced), from the world clock; read the VI cadence to pin it.
    const float frames = s3_frame.water_time.x * 30.0;
    const vec2 tex0 = vec2(uv.x, 1.0 - uv.y);
    const vec2 coord1 = k1 * tex0 + fract(k1 * v1 * frames), coord2 = k2 * tex0 + fract(k2 * v2 * frames);
    // indirect stage 0: map1 at coord1, ITF_8, bias -128, matrix 0.04 x 2^1: (0.08 (s - 128), 0.08 (t - 128)) texels of the stage's
    // texture, s = alpha, t = blue (GX's indirect component order; INFERRED)
    const vec2 map1_size = vec2(textureSize(sampler2D(textures[nonuniformEXT(map1)], samplers[0]), 0));
    const vec2 map0_size = vec2(textureSize(sampler2D(textures[nonuniformEXT(map0)], samplers[0]), 0));
    const vec4 ind = textureGrad(sampler2D(textures[nonuniformEXT(map1)], samplers[0]), vec2(coord1.x, 1.0 - coord1.y), k1 * uv_dx, k1 * uv_dy);
    const vec2 offset = 0.08 * (round(ind.ab * 255.0) - 128.0);
    // TEXMTX0 = ViewProj x (scale s, translate 0.5), Q = clip w: (s, t) = 0.5 + s NDC with NDC's y up; this view's clip y runs down
    const vec4 clip = pc.view_projection * vec4(world_position, 1.0);
    const vec2 ndc = clip.xy / max(abs(clip.w), 1e-4);
    const vec2 coord0 = vec2(0.5 + s * ndc.x, 0.5 - s * ndc.y);
    const vec4 t0 = textureLod(sampler2D(textures[nonuniformEXT(map0)], samplers[0]), vec2(coord0.x, 1.0 - coord0.y) + vec2(offset.x, -offset.y) / map0_size, 0.0);
    const vec3 p0 = clamp(mix(c2, c1, t0.rgb), 0.0, 1.0);
    const float p0a = clamp(t0.a * t0.a + 0.125, 0.0, 1.0);
    const vec4 t1 = textureGrad(sampler2D(textures[nonuniformEXT(map1)], samplers[0]), vec2(coord2.x, 1.0 - coord2.y) + vec2(offset.x, -offset.y) / map1_size,
                                k2 * uv_dx, k2 * uv_dy);
    const vec3 p1 = clamp(p0 + p0 * t1.rgb - 0.5, 0.0, 1.0);
    const vec3 water = clamp(c0 + t1.a * p0a * p1, 0.0, 1.0);
    // waterfx_lm's last stage, clamp(2 x water x LUT(lightmap)), is the lightmap path's (host_foreign_lightmap: the 1.41 taken back
    // there); waterfx writes the colour itself: the post gain bloom.frag puts on every frame taken back here, as there
    return lightmapped ? water : water / uintBitsToFloat(0x3fb47ae1u);
}
#endif
// ==== weather ==== the cloud cover on the live light: the sun dimmed (host_weather_light.x), the sky's light greyer and scaled
// (.w, .y): an overcast day's light comes from the whole sky, softly, so the sun's shadows all but go.
void host_weather_overcast(inout vec3 direct, inout vec3 indirect) {
    if (!s3_on(OFF_WEATHER) || s3_frame.host_weather.y <= 0.0) return;
    direct *= s3_frame.host_weather_light.x;
    indirect = mix(indirect, vec3(dot(indirect, vec3(0.2126, 0.7152, 0.0722))), s3_frame.host_weather_light.w) * s3_frame.host_weather_light.y;
}
vec3 host_dynamic_light(vec3 n, vec3 p, float baked) {
    vec3 l = s3_frame.host_sun.xyz;
    if (l.y < 0.0) l = -l; // the sun is above the horizon in every district
    const float ndl = max(dot(n, l), 0.0);
    const float occlusion = clamp(baked / 0.12, 0.15, 1.0);
    // a custom map's baked image is its occlusion (main() scales it so baked / 0.12 is the image's own value, 1 = open): it dims
    // the sky's light everywhere and takes the sun out of deep creases, where the shadow map cannot reach
    const float crease = host_sun_lit_material ? smoothstep(0.0, 0.35, baked / 0.12) : 1.0;
    // the HDRI's sun points elsewhere than the baked one: its shadow is the world-shadow map's (1), or none with dynamic shadows off (2)
    const float rule = host_sun_lit_material && s3_frame.host_light.y == 0.0 ? s3_frame.host_light.w : s3_frame.host_light.y;
    const float shadow = rule == 1.0 ? (ndl > 0.0 ? host_world_shadow(p, n) : 0.0)
                       : rule == 2.0 ? 1.0
                       : clamp((baked - 0.12) / max(0.33 * ndl, 0.02), 0.0, 1.0);
    if (s3_frame.host_sky.x != 0.0 && s3_frame.host_sky.w > 0.0) {
        // The custom sky's own light, at its displayed scale: its irradiance (calibrated so a sky at the retail level gives the
        // fixed ambient below) and its sun (calibrated so a sun 4 x that sky's irradiance is the fixed sun below; capped). A night
        // sky has no sun and little ambient: a dark scene.
        const float s = s3_frame.host_sky_sun.w;
        const vec3 sky = host_sky_irradiance(n) / s3_frame.host_sky_sh[0].w * s * (0.16 / (3.14159265 * 0.35));
        // No sun in the HDRI (a clipped or hidden one, a night sky): the game's sun, as strong as the sky is bright (moonlight at night).
        const vec3 sun = dot(s3_frame.host_sky_sun.rgb, vec3(1.0)) > 0.0 ? min(s3_frame.host_sky_sun.rgb * s * (0.45 / (4.0 * 3.14159265 * 0.35)), vec3(0.9))
                                                                       : vec3(1.0, 0.95, 0.86) * (0.45 * host_sky_level());
        vec3 direct = host_source_colour(sun, s3_frame.host_sun_temperature) * (ndl * shadow * crease);
        const vec3 sky_fill = host_scene_refinements() ? vec3(0.005, 0.007, 0.010) * host_night() : vec3(0.0);
        vec3 indirect = (sky + sky_fill) * occlusion;
        host_weather_overcast(direct, indirect);
        host_sun_share = dot(direct, vec3(0.2126, 0.7152, 0.0722)) / max(dot(direct + indirect, vec3(0.2126, 0.7152, 0.0722)), 1e-5);
        return direct + indirect;
    }
    const vec3 ambient = mix(vec3(0.62, 0.56, 0.48), vec3(0.95, 1.0, 1.1), n.y * 0.5 + 0.5);
    vec3 direct = host_source_colour(vec3(1.0, 0.95, 0.86), s3_frame.host_sun_temperature) * (0.45 * ndl * shadow * crease);
    vec3 indirect = ambient * (0.16 * occlusion);
    host_weather_overcast(direct, indirect);
    host_sun_share = dot(direct, vec3(0.2126, 0.7152, 0.0722)) / max(dot(direct + indirect, vec3(0.2126, 0.7152, 0.0722)), 1e-5);
    return direct + indirect;
}

// ==== baked reflections ==== (render/reflection_probes.hpp; research/modding/WEATHER.md "Baked reflections") what a wet surface at
// p reflects along r where the previous frame's picture has none of it, from the nearest loaded probe (a picture of the world
// from a point over the ground, with its distances). The probe stands a few metres from p, so the reflected point is found by
// the probe's own distances (three rounds: along r as far as the probe sees toward the point reached).
// host_probe_hit: that point (`hit`, world), where the probe sees it (`from_probe`, `layer`: its slot's first layer) and `cover`,
// 0 where the probe saw the sky (the caller's own sky there). false: no loaded probe by p.
// host_probe_lit: the probe's own picture of it (the game's lighting in clear weather), relit by what lights the point now over
// what lit it in the bake (its baked light, the probe's second layer): with Dynamic Lighting the live light (host_dynamic_light:
// the sun's and the sky's colour and level, a custom sky's too, the weather's cover), facing the probe since a probe keeps no
// normals; else the overcast's ratio as the world's own pixels take it (the overcast block in main(), N.L and the shadow as one
// number); by the HOST user exposure (the bake is at 0 EV); then veiled by the fog and the weather's haze. Display space.
vec2 host_probe_uv(vec3 d) { // (probes::direction_uv)
    d.y = max(d.y + 0.3, 0.0);
    d /= abs(d.x) + d.y + abs(d.z);
    return vec2(d.x + d.z, d.x - d.z) * 0.5 + 0.5;
}
float host_probe_distance(float layer, vec3 d) { // metres from the probe along d (the sky: far)
    const float code = textureLod(sampler2DArray(host_probe_map, samplers[2]), vec3(host_probe_uv(d), layer + 2.0), 0.0).g;
    return 8.0 / max(code, 0.004) - 8.0;
}
bool host_probe_hit(vec3 p, vec3 r, float lod, out vec3 hit, out vec3 from_probe, out float layer, out float cover) {
    hit = p, from_probe = r, layer = 0.0, cover = 0.0;
    if (s3_frame.host_probe_grid.w == 0.0) return false;
    const vec2 g = (p.xz - s3_frame.host_probe_grid.xy) * s3_frame.host_probe_grid.z;
    const ivec2 corner = ivec2(floor(g)), first = ivec2(s3_frame.host_probe_window.xy);
    float nearest = 1e9;
    vec3 origin = vec3(0.0);
    for (int k = 0; k < 4; ++k) { // the nearest loaded node of the four round p (far ground: of the block's edge)
        const ivec2 n = clamp(corner + ivec2(k & 1, k >> 1), first, first + 6);
        const ivec2 s = n - 7 * ivec2(floor(vec2(n) / 7.0));
        const vec4 slot = s3_frame.host_probe_slots[s.x + 7 * s.y];
        if (slot.w == 0.0 || ivec2(slot.xy) != n) continue;
        const vec2 off = g - vec2(n);
        if (dot(off, off) < nearest) {
            nearest = dot(off, off);
            layer = float((s.x + 7 * s.y) * 3);
            origin = vec3(s3_frame.host_probe_grid.x + float(n.x) / s3_frame.host_probe_grid.z, slot.z, s3_frame.host_probe_grid.y + float(n.y) / s3_frame.host_probe_grid.z);
        }
    }
    if (nearest > 1e8) return false;
    float t = host_probe_distance(layer, r);
    from_probe = p + r * t - origin;
    for (int k = 0; k < 3; ++k) {
        t = clamp(t * host_probe_distance(layer, normalize(from_probe)) / max(length(from_probe), 1e-3), 0.3, 3000.0);
        from_probe = p + r * t - origin;
    }
    hit = p + r * t;
    cover = smoothstep(0.004, 0.02, textureLod(sampler2DArray(host_probe_map, samplers[2]), vec3(host_probe_uv(normalize(from_probe)), layer + 2.0), lod).g);
    return true;
}
vec3 host_probe_lit(vec3 hit, vec3 from_probe, float layer, float lod) {
    const vec3 facing = -normalize(from_probe);
    const vec3 at = vec3(host_probe_uv(-facing), layer);
    vec3 lit = host_tone_in(textureLod(sampler2DArray(host_probe_map, samplers[2]), at, lod).rgb);
    const vec3 lm = textureLod(sampler2DArray(host_probe_map, samplers[2]), at + vec3(0.0, 0.0, 1.0), lod).rgb;
    const float baked = dot(lm * lm, vec3(0.2126, 0.7152, 0.0722));
    vec3 light;
    if (s3_on(OFF_DYNAMIC) && s3_frame.host_light.x != 0.0) {
        const float keep = host_sun_share; // (host_dynamic_light sets it for the pixel being drawn)
        light = host_dynamic_light(facing, hit, baked) / max(baked, 0.02);
        host_sun_share = keep;
    } else {
        const float occlusion = clamp(baked / 0.12, 0.15, 1.0);
        const float sun = clamp((baked - 0.12) / 0.33, 0.0, 1.0);
        const float sunny = 0.45 * sun + 0.16 * occlusion;
        const float cloudy = 0.45 * sun * s3_frame.host_weather_light.x + 0.16 * occlusion * s3_frame.host_weather_light.y;
        light = vec3(mix(1.0, cloudy / max(sunny, 0.02), s3_frame.host_weather.y));
        lit = mix(lit, vec3(dot(lit, vec3(0.2126, 0.7152, 0.0722))), 0.3 * s3_frame.host_weather_light.w);
    }
    vec3 shown = tone_out(lit * light * s3_frame.host_exposure.x);
    // the air between the camera and the point, as the scene's own pixels take it (the Fog setting's and the weather's haze)
    if (s3_on(OFF_ATMOSPHERE) && (s3_frame.host_atmos.x != 0.0 || host_weather_hazy())) {
        const vec3 view = hit - pc.camera_position.xyz;
        shown = mix(shown, host_fog_colour(view), host_fog_amount(view));
    }
    return shown;
}
// The probes' say fades out from 45 to 70 m from the camera (the block of loaded probes ends at about 72 m; past it only its edge
// probes are left, which see little of what stands there).
float host_probe_reach(vec3 p) { return 1.0 - smoothstep(45.0, 70.0, distance(p, pc.camera_position.xyz)); }
// The live cube for this pixel's reflection r (world; the shiny materials' lookups: s3_world_cube_grad / _lod, the stand-in's cube):
// toward the reflected point by the probes, or their own picture of it (host_probe_window.z); along r without probes or where
// they saw the sky. The programs read their cube more than once along one reflection: the point is kept.
vec3 s3_probe_kept_r = vec3(0.0), s3_probe_kept_hit, s3_probe_kept_from;
float s3_probe_kept_layer, s3_probe_kept_cover = -1.0;
vec4 s3_host_live(vec3 r) {
    r = normalize(r);
    if (s3_frame.host_probe_grid.w != 0.0) {
        if (s3_probe_kept_cover < 0.0 || dot(r, s3_probe_kept_r) < 0.9999) {
            s3_probe_kept_r = r;
            float cover;
            s3_probe_kept_cover = host_probe_hit(world_position, r, 0.0, s3_probe_kept_hit, s3_probe_kept_from, s3_probe_kept_layer, cover)
                                      ? cover * host_probe_reach(world_position) : 0.0;
        }
        if (s3_probe_kept_cover > 0.0) {
            if (s3_frame.host_probe_window.z != 0.0)
                return mix(textureLod(samplerCube(host_reflect_map, samplers[2]), r, 0.0),
                           vec4(host_probe_lit(s3_probe_kept_hit, s3_probe_kept_from, s3_probe_kept_layer, 0.0), 1.0), s3_probe_kept_cover);
            r = mix(r, normalize(s3_probe_kept_hit - pc.camera_position.xyz), s3_probe_kept_cover);
        }
    }
    return textureLod(samplerCube(host_reflect_map, samplers[2]), r, 0.0);
}
// ==== reflection source ==== (user 2026-12-20: "pick between our new cubemaps the games old ass cubemaps and live reflections")
// Baked Cube Maps: the game's cube map texel `game`, and over it the probes' own picture, relit, of the point the reflection r
// (world) reaches, as far as they cover it (no pack, or the sky there: the game's cube map as it is).
vec4 s3_host_baked(vec4 game, vec3 r) {
    if (s3_frame.host_probe_grid.w == 0.0) return game;
    r = normalize(r);
    if (s3_probe_kept_cover < 0.0 || dot(r, s3_probe_kept_r) < 0.9999) {
        s3_probe_kept_r = r;
        float cover;
        s3_probe_kept_cover = host_probe_hit(world_position, r, 0.0, s3_probe_kept_hit, s3_probe_kept_from, s3_probe_kept_layer, cover)
                                  ? cover * host_probe_reach(world_position) : 0.0;
    }
    if (s3_probe_kept_cover <= 0.0) return game;
    return mix(game, vec4(host_probe_lit(s3_probe_kept_hit, s3_probe_kept_from, s3_probe_kept_layer, 0.0), 1.0), s3_probe_kept_cover);
}
#ifdef SKATE3_NATIVE_WORLD
// HOST water appearance, deliberately layered over the retail material. Use
// gradients of travelling waves so the reflection bends with the surface.
vec2 host_water_wave(vec2 direction, float amplitude, float frequency, float speed,
                     vec2 position, vec2 dx, vec2 dy, float seconds) {
    // Fade waves whose phase changes too far within one pixel. In particular,
    // ocean swells seen near the horizon should not turn into screen-size bands.
    const float phase_width = frequency * (abs(dot(dx, direction)) + abs(dot(dy, direction)));
    const float weight = 1.0 - smoothstep(0.75, 3.14, phase_width);
    return direction * (amplitude * weight * cos(dot(position, direction) * frequency - seconds * speed));
}

vec2 host_water_slope(vec2 position, float seconds, float distance_to_eye) {
    const vec2 dx = dFdx(position), dy = dFdy(position);
    const float fine = 1.0 - smoothstep(6.0, 35.0, distance_to_eye);
    return host_water_wave(vec2(0.33, 0.94), 0.088, 2.4, 2.1, position, dx, dy, seconds)
         + host_water_wave(vec2(0.82, -0.57), 0.046, 4.1, 2.7, position, dx, dy, seconds)
         + fine * (host_water_wave(vec2(0.91, 0.41), 0.044, 12.2, 5.1, position, dx, dy, seconds)
                 + host_water_wave(vec2(-0.52, 0.85), 0.029, 17.3, 6.2, position, dx, dy, seconds));
}

// The planar reflection atlas (binding 18): tile `plane`'s picture at uv (0..1 across what this frame drew: host_water.yz texels
// in the tile's corner), clamped half a texel inside it so filtering never reaches the unused part or the other tile.
vec2 water_atlas_uv(int plane, vec2 uv) {
    const vec2 atlas = vec2(textureSize(sampler2D(host_water_reflection, samplers[2]), 0));
    const vec2 used = max(vec2(s3_frame.host_water.yz), vec2(1.0));
    const vec2 texel = clamp(uv * used, vec2(0.5), used - 0.5);
    return vec2(float(plane) * atlas.x * 0.5 + texel.x, texel.y) / atlas;
}
vec3 host_water_colour(vec3 colour, vec3 normal, vec3 to_eye, vec3 sun, bool flowing, bool horizon, inout float alpha) {
    const float distance_to_eye = length(pc.camera_position.xyz - world_position);
    const vec3 axis = abs(normal.x) < 0.9 ? vec3(1, 0, 0) : vec3(0, 0, 1);
    const vec3 tangent = normalize(axis - normal * dot(axis, normal));
    const vec3 bitangent = cross(tangent, normal);
    vec3 sample_position = world_position;
    if (flowing) {
        // Transport ripples with gravity projected into the surface. On level
        // water this term vanishes and the travelling waves supply motion.
        const vec3 downhill = normal * normal.y - vec3(0, 1, 0);
        sample_position -= downhill * (1.4 * s3_frame.water_time.x);
    }
    const vec2 plane_position = vec2(dot(sample_position, tangent), dot(sample_position, bitangent));
    // The backdrop covers kilometres. Use slower, longer swells to keep
    // fine pool ripples from shimmering at the horizon.
    const vec2 wave_position = plane_position * (horizon ? 0.12 : 1.0);
    const float wave_time = s3_frame.water_time.x * (horizon ? 0.45 : 1.0);
    const vec2 slope = host_water_slope(wave_position, wave_time, distance_to_eye) * (horizon ? 0.65 : 1.0);
    const vec3 surface = normalize(normal - tangent * slope.x - bitangent * slope.y);
    const vec3 ray = reflect(-to_eye, surface);
    const float incidence = clamp(dot(surface, to_eye), 0.0, 1.0);
    // Schlick Fresnel for an air-to-water boundary (IOR approximately 1.33).
    const float grazing = pow(1.0 - incidence, 5.0);
    const float fresnel = 0.0204 + (1.0 - 0.0204) * grazing;
    const float daylight = 1.0 - host_night();
    // PROVISIONAL CE presentation. Use the retail surface's brightness to keep
    // its texture and shadows, and shift the water beneath the reflections to blue.
    const float water_luminance = dot(colour, vec3(0.2126, 0.7152, 0.0722));
    const vec3 water_tint = water_luminance * vec3(0.78, 0.94, 1.02)
                          + daylight * vec3(0.012, 0.020, 0.032);
    vec3 result = mix(colour, water_tint, mix(0.10, 0.24, daylight));
    result *= 1.0 + 0.13 * dot(slope, vec2(4.0, 3.0));
    vec3 reflection = result;
    float weight = 0.0;
    if (s3_host_live_reflect) {
        reflection = textureLod(samplerCube(host_reflect_map, samplers[2]), ray, 0.0).rgb;
        weight = 0.24 + fresnel * 0.62;
    }
    int plane = -1;
    float gap = 0.32;
    const int plane_count = horizon ? 0 : int(s3_frame.host_water_planes.x);
    for (int i = 0; i < plane_count; ++i) {
        const float candidate_gap = abs(world_position.y - s3_frame.host_water_planes[i + 1]);
        if (candidate_gap >= gap) continue;
        gap = candidate_gap;
        plane = i;
    }
    const float planar_weight = (1.0 - smoothstep(0.10, 0.32, gap))
                              * smoothstep(0.90, 0.99, normal.y)
                              * (1.0 - smoothstep(90.0, 110.0, distance_to_eye));
    if (plane >= 0 && planar_weight > 0.0) {
        // Same projection as the main view with a Y mirror around the surface.
        const float height = s3_frame.host_water_planes[plane + 1];
        const vec4 clip = pc.view_projection * vec4(world_position.x, 2.0 * height - world_position.y, world_position.z, 1.0);
        vec2 sample_uv = clip.xy / max(clip.w, 0.0001) * 0.5 + 0.5;
        const vec3 reflected_flat = reflect(-to_eye, normal);
        const vec4 ripple_clip = pc.view_projection * vec4(ray - reflected_flat, 0.0);
        sample_uv += ripple_clip.xy * (0.13 + grazing * 0.065);
        const vec2 border = min(sample_uv, 1.0 - sample_uv);
        const float valid = planar_weight * smoothstep(0.0, 0.045, min(border.x, border.y));
        // Clamped within the selected tile so bilinear filtering cannot mix waterlines.
        const vec3 local = textureLod(sampler2D(host_water_reflection, samplers[2]), water_atlas_uv(plane, sample_uv), 0.0).rgb;
        reflection = mix(reflection, local, valid);
        weight = mix(weight, 0.39 + fresnel * 0.49, valid);
    }
    const float glint = pow(max(0.0, dot(ray, sun)), 120.0) * max(sun.y, 0.0) * daylight;
    // Where the retail material already blends, a face-on view lets more of
    // the bed through. Reflections still build opacity at grazing angles.
    float transmission = (flowing ? 0.07 : 0.14) * daylight * incidence;
    if (host_scene_refinements() && !horizon) {
        // A translucent bank stays shallow while a solid surface keeps its
        // own opacity. Reuse the existing ripples for the small edge detail.
        const float margin = smoothstep(0.08, 0.30, alpha) * (1.0 - smoothstep(0.42, 0.90, alpha));
        transmission += 0.11 * margin * incidence * daylight;
        result *= 1.0 + margin * daylight * clamp(dot(slope, vec2(0.8, -0.5)), -0.09, 0.09);
    }
    alpha = mix(alpha, alpha * (1.0 - transmission), 1.0 - fresnel);
    alpha = mix(alpha, 1.0, weight * 0.66);
    return mix(result, reflection, weight) + vec3(1.0, 0.91, 0.76) * glint * 0.21;
}

// ==== the ocean ==== (HOST, Graphics Overhaul water; research/WATER.md "The ocean") The sea (ocean.default, the horizon backdrop)
// gets its own surface instead of the pools' ripples: HOST display choices throughout, not retail data. A flat sea plane carries
// all of it in the normal (the meshes are a few huge triangles): a dozen travelling swells and chop spread round one wind
// (deep-water speeds), two drifting layers of fine gradient noise, each filtered out by the pixel's footprint and handed to the
// roughness so the far sea turns glossy instead of striped. Lit in linear light: the waterline's planar reflection (the
// harbour, ships, skyline; blurred by the roughness) over the live cube or the sky, Fresnel for water, the sun's GGX highlight
// and glitter, light through the swells' crests, a deep blue-green body lit by the sky, and whitecaps on the tallest crests.
const vec2 OCEAN_WIND = vec2(0.8, 0.6);
float ocean_hash(vec2 p) {
    p = fract(p * vec2(443.897, 441.423));
    p += dot(p, p.yx + 19.19);
    return fract((p.x + p.y) * p.x);
}
vec2 ocean_hash2(vec2 p) { return vec2(ocean_hash(p), ocean_hash(p + 17.31)); }
// Gradient noise and its derivatives (value range ~ -0.7..0.7).
vec3 ocean_noise(vec2 p) {
    const vec2 i = floor(p), f = fract(p);
    const vec2 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0), du = 30.0 * f * f * (f * (f - 2.0) + 1.0);
    const vec2 ga = ocean_hash2(i) * 2.0 - 1.0, gb = ocean_hash2(i + vec2(1, 0)) * 2.0 - 1.0;
    const vec2 gc = ocean_hash2(i + vec2(0, 1)) * 2.0 - 1.0, gd = ocean_hash2(i + vec2(1, 1)) * 2.0 - 1.0;
    const float va = dot(ga, f), vb = dot(gb, f - vec2(1, 0)), vc = dot(gc, f - vec2(0, 1)), vd = dot(gd, f - vec2(1, 1));
    const float value = va + u.x * (vb - va) + u.y * (vc - va) + u.x * u.y * (va - vb - vc + vd);
    const vec2 slope = ga + u.x * (gb - ga) + u.y * (gc - ga) + u.x * u.y * (ga - gb - gc + gd)
                     + du * (u.yx * (va - vb - vc + vd) + vec2(vb, vc) - va);
    return vec3(value, slope);
}
// The distance (m) from xz to where solid geometry crosses the sea level (vk_renderer.cpp build_ocean_field); far without a field.
float ocean_shore_distance(vec2 xz) {
    if (s3_frame.host_ocean.y == 0.0) return 1e3;
    const vec2 uv = (xz - s3_frame.host_ocean_field.xy) / s3_frame.host_ocean_field.zw;
    if (any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)))) return 1e3;
    return textureLod(sampler2D(host_ocean_shore, samplers[1]), uv, 0.0).r * 16.0;
}
// Light the sea throws up onto what stands over it (the pier's underside, the pilings, the seawalls): two drifting ridged layers
// of warped noise, 0..~1.
float ocean_caustic(vec2 p, float t) {
    const vec2 w = p + 0.65 * vec2(ocean_noise(p * 0.7 + t * 0.15).x, ocean_noise(p * 0.7 - t * 0.13 + 3.1).x);
    const float a = clamp(1.0 - abs(ocean_noise(w * 1.3 + t * 0.35).x) * 2.4, 0.0, 1.0);
    const float b = clamp(1.0 - abs(ocean_noise(w * 2.2 - t * 0.27 + 7.3).x) * 2.4, 0.0, 1.0);
    return pow(a, 7.0) * 0.75 + pow(b, 9.0) * 0.55;
}
struct OceanSurface { vec2 slope; float height; float crest; float variance; };
OceanSurface ocean_surface(vec2 p, float t, float footprint) {
    // wavelength (m), angle from the wind (radians), steepness (amplitude x wavenumber), phase
    const vec4 waves[16] = vec4[16](vec4(46.0, 0.00, 0.050, 0.0), vec4(31.0, 0.62, 0.050, 1.7), vec4(23.0, -0.74, 0.052, 4.1),
                                    vec4(19.0, 1.31, 0.040, 5.1), vec4(15.0, 0.33, 0.055, 2.3), vec4(11.0, -0.45, 0.056, 5.6),
                                    vec4(9.1, -1.22, 0.045, 0.4), vec4(7.3, 0.88, 0.052, 0.9), vec4(5.1, -0.91, 0.050, 3.3),
                                    vec4(4.2, 1.43, 0.042, 2.0), vec4(3.4, 0.40, 0.045, 6.0), vec4(2.8, -1.08, 0.040, 4.4),
                                    vec4(2.3, -0.51, 0.040, 2.8), vec4(1.55, 1.06, 0.036, 4.7), vec4(1.0, -0.14, 0.032, 1.2),
                                    vec4(0.66, 0.65, 0.030, 3.9));
    const vec2 wind = normalize(OCEAN_WIND);
    OceanSurface s;
    s.slope = vec2(0.0); s.height = 0.0; s.crest = 0.0; s.variance = 0.0;
    float total = 0.0;
    // calmer and rougher patches a few hundred metres across (wind slicks): the long swells do not tile the sea
    const float patchiness = clamp(0.72 + 0.9 * ocean_noise(p * (1.0 / 160.0) + vec2(t * 0.004, -t * 0.003)).x, 0.25, 1.25);
    // Fine Waves off: every other wave (the same range, half the cost) and one layer of chop
    const bool fine = s3_on(OFF_FINE_WAVES) && (s3_frame.host_water.x & 32u) != 0u;
    for (int i = 0; i < 16; i += fine ? 1 : 2) {
        const float k = 6.28318530718 / waves[i].x;
        const float c = cos(waves[i].y), sn = sin(waves[i].y);
        const vec2 d = vec2(wind.x * c - wind.y * sn, wind.x * sn + wind.y * c);
        const float omega = sqrt(9.81 * k);
        const float phase = k * dot(d, p) - omega * t + waves[i].w;
        // the wave is drawn while it spans a few pixels; past that its slope becomes roughness
        const float weight = 1.0 - smoothstep(0.6, 2.2, k * footprint);
        const float q = waves[i].z * (waves[i].x > 6.0 ? patchiness : mix(1.0, patchiness, 0.5));
        const float sp = sin(phase), cp = cos(phase);
        s.slope += d * (q * cp * weight);
        s.height += (q / k) * sp * weight;
        s.crest += q * (0.5 + 0.5 * sp) * (0.5 + 0.5 * sp) * weight;   // sharp crests for the foam and the light through them
        total += q;
        s.variance += (1.0 - weight) * 0.5 * q * q;
    }
    s.crest /= max(total, 1e-4);
    // chop: two drifting layers of gradient noise along the wind
    const vec2 drift = wind * t;
    const float scales[2] = float[2](0.45, 0.17);
    const float amounts[2] = float[2](0.060, 0.045);
    const float speeds[2] = float[2](0.55, 0.9);
    for (int i = 0; i < (fine ? 2 : 1); ++i) {
        const float f = 1.0 / scales[i];
        const float weight = 1.0 - smoothstep(0.35, 1.2, f * footprint);
        const vec2 q = p * f + drift * (speeds[i] * f) + vec2(13.7 * float(i), 7.1 * float(i));
        const vec3 n = ocean_noise(q) + 0.5 * ocean_noise(q * 2.03 + 5.2);
        s.slope += n.yz * (amounts[i] * weight);
        s.variance += (1.0 - weight) * amounts[i] * amounts[i] * 0.6;
    }
    return s;
}
// The planar reflection (the waterline's tile of host_water_reflection) along the reflected ray, `blur` (uv) wide.
vec3 ocean_planar(int plane, vec3 p, vec3 ray, vec3 flat_ray, float blur, out float valid) {
    const float height = s3_frame.host_water_planes[plane + 1];
    const vec4 clip = pc.view_projection * vec4(p.x, 2.0 * height - p.y, p.z, 1.0);
    vec2 uv = clip.xy / max(clip.w, 0.0001) * 0.5 + 0.5;
    const vec4 bend = pc.view_projection * vec4(ray - flat_ray, 0.0);
    uv += bend.xy * 0.045;
    const vec2 border = min(uv, 1.0 - uv);
    valid = smoothstep(0.0, 0.05, min(border.x, border.y));
    const vec2 used = max(vec2(s3_frame.host_water.yz), vec2(1.0));
    vec3 sum = vec3(0.0);
    float taps = 0.0;
    for (int i = 0; i < 8; ++i) { // a rotated disk of taps
        const float a = float(i) * 2.39996 + 0.7, r = blur * sqrt((float(i) + 0.5) / 8.0);
        const vec2 tap = uv + r * vec2(cos(a), sin(a) * used.x / used.y);
        sum += host_tone_in(textureLod(sampler2D(host_water_reflection, samplers[2]), water_atlas_uv(plane, tap), 0.0).rgb);
        taps += 1.0;
    }
    return sum / taps;
}
// The sky along `ray` in linear light: the live cube, else the custom sky, else a plain day gradient.
vec3 ocean_sky(vec3 ray) {
    ray = normalize(vec3(ray.x, max(ray.y, 0.015), ray.z));
    if (s3_host_live_reflect) return host_tone_in(textureLod(samplerCube(host_reflect_map, samplers[2]), ray, 0.0).rgb);
    if (s3_frame.host_sky.x != 0.0) return host_sky_radiance(ray) * s3_frame.host_sky.z;
    return host_tone_in(mix(vec3(0.74, 0.80, 0.86), vec3(0.42, 0.60, 0.86), smoothstep(0.0, 0.45, ray.y)));
}
// The sky over a rough lobe round `ray` (the waves too small to draw): four rays tilted by `spread`.
vec3 ocean_sky_rough(vec3 ray, float spread) {
    const vec3 side = normalize(cross(ray, vec3(0.0, 1.0, 0.0)) + vec3(1e-4, 0.0, 0.0));
    const vec3 up = cross(side, ray);
    return 0.25 * (ocean_sky(ray + side * spread) + ocean_sky(ray - side * spread) + ocean_sky(ray + up * spread) + ocean_sky(ray - up * (0.5 * spread)));
}
vec3 host_ocean_colour(vec3 colour, vec3 to_eye, vec3 sun, bool horizon, inout float alpha) {
    const vec3 P = world_position;
    const float distance_to_eye = length(pc.camera_position.xyz - P);
    const vec2 dpx = dFdx(P.xz), dpy = dFdy(P.xz);
    const float footprint = max(length(dpx), length(dpy));
    const OceanSurface s = ocean_surface(P.xz, s3_frame.water_time.x, footprint);
    const vec3 N = normalize(vec3(-s.slope.x, 1.0, -s.slope.y));
    const vec3 V = to_eye;
    const vec3 L = normalize(sun);
    const float NdV = max(dot(N, V), 0.02);
    // roughness: the waves too small to draw, and a floor for the glints' width
    const float alpha_g = clamp(0.045 + 1.35 * sqrt(s.variance), 0.045, 0.28);
    const vec3 R = reflect(-V, N), flat_R = reflect(-V, vec3(0, 1, 0));
    const float F0 = 0.02;
    const float fresnel = F0 + (max(1.0 - alpha_g, F0) - F0) * pow(1.0 - NdV, 5.0);
    const float daylight = 1.0 - host_night();
    const vec3 sun_colour = host_source_colour(vec3(1.0, 0.95, 0.86), s3_frame.host_sun_temperature) * daylight;
    const float shadow = s3_frame.flags.x != 0u ? host_world_shadow(P + vec3(0.0, 0.3, 0.0), vec3(0, 1, 0)) : 1.0;
    // ---- reflection: the waterline's planar reflection where it reaches, the sky / live cube elsewhere
    vec3 reflection = ocean_sky_rough(R, 0.6 * alpha_g);
    if (!horizon) {
        int plane = -1;
        for (int i = 0; i < int(s3_frame.host_water_planes.x); ++i)
            if (abs(P.y - s3_frame.host_water_planes[i + 1]) < 0.06) plane = i;
        if (plane >= 0) {
            float valid;
            const float blur = 0.0015 + 0.05 * (alpha_g - 0.045);
            const vec3 planar = ocean_planar(plane, P, R, flat_R, blur, valid);
            valid *= smoothstep(0.012, 0.05, R.y); // at grazing angles the mirrored sky dome's lower edge would show: the sky instead
            // the planar image has the near world; where it shows the sky the sky term is the same light
            reflection = mix(reflection, planar, valid);
        }
    }
    // ---- the body: deep blue-green under the sky's light, brighter through the crests toward the sun
    const vec3 sky_up = ocean_sky(vec3(0.0, 1.0, 0.0));
    const float sky_level = dot(sky_up, vec3(0.2126, 0.7152, 0.0722));
    vec3 body = sky_up * vec3(0.020, 0.072, 0.095) + sun_colour * (max(L.y, 0.0) * 0.018) * vec3(0.10, 0.42, 0.50);
    const float toward_sun = pow(clamp(dot(-V, L) * 0.5 + 0.5, 0.0, 1.0), 4.0);
    if (s3_on(OFF_CREST) && (s3_frame.host_water.x & 64u) != 0u) { // Crest Light
        const float through = toward_sun * s.crest * s.crest * (1.0 - NdV) * (1.0 - smoothstep(150.0, 600.0, distance_to_eye));
        body += sun_colour * (shadow * through * 0.55) * vec3(0.06, 0.48, 0.40);
    }
    // ---- the sun: GGX highlight, and glitter where the chop catches it
    const vec3 H = normalize(L + V);
    const float NdL = max(dot(N, L), 0.0), NdH = max(dot(N, H), 0.0);
    const float a2 = alpha_g * alpha_g;
    const float dd = NdH * NdH * (a2 - 1.0) + 1.0;
    const float D = a2 / (3.14159265 * dd * dd);
    const float k_g = alpha_g * 0.5;
    const float G = NdL / (NdL * (1.0 - k_g) + k_g) * NdV / (NdV * (1.0 - k_g) + k_g);
    const float Fh = F0 + (1.0 - F0) * pow(1.0 - max(dot(H, V), 0.0), 5.0);
    vec3 specular = sun_colour * (shadow * D * G * Fh / (4.0 * max(NdV, 0.12)) * 2.4 * mix(1.0, 0.35, smoothstep(0.08, 0.28, alpha_g)));
    const float glitter_cell = 0.11;
    if (s3_on(OFF_GLITTER) && (s3_frame.host_water.x & 8u) != 0u && footprint < glitter_cell * 0.9) { // Sun Glitter
        const vec2 cell = floor(P.xz / glitter_cell);
        const float flicker = floor(s3_frame.water_time.x * 7.0);
        const vec2 jitter = ocean_hash2(cell + flicker * 0.731) * 2.0 - 1.0;
        const vec3 Ng = normalize(N + vec3(jitter.x, 0.0, jitter.y) * 0.11);
        const float spark = pow(max(dot(reflect(-V, Ng), L), 0.0), 1400.0) * step(0.55, ocean_hash(cell * 1.37 + flicker));
        specular += sun_colour * (shadow * spark * 22.0 * (1.0 - smoothstep(glitter_cell * 0.3, glitter_cell * 0.9, footprint)));
    }
    // ---- whitecaps on the tallest crests, broken up by the chop
    float foam = 0.0;
    if (s3_on(OFF_WHITECAPS) && (s3_frame.host_water.x & 16u) != 0u) { // Whitecaps
        const vec3 foam_noise = ocean_noise(P.xz * 0.9 + normalize(OCEAN_WIND) * s3_frame.water_time.x * 0.4);
        foam = smoothstep(0.70, 0.92, s.crest + 0.30 * foam_noise.x) * 0.38 * (1.0 - smoothstep(60.0, 260.0, distance_to_eye));
    }
    const vec3 foam_light = sky_up * 0.85 + sun_colour * (shadow * max(L.y, 0.0) * 0.55);
    // ---- the shore: a lighter rim and foam that laps along the walls and round the pilings
    const float shore = ocean_shore_distance(P.xz);
    float shore_foam = 0.0;
    if (s3_on(OFF_OCEAN_FOAM) && (s3_frame.host_water.x & 2u) != 0u && shore < 6.0) { // Shore Foam
        body = mix(body, body * 1.7 + sky_up * vec3(0.004, 0.022, 0.020), (1.0 - smoothstep(0.0, 5.0, shore)) * 0.45);
        const float t = s3_frame.water_time.x;
        const vec3 breakup = ocean_noise(P.xz * 1.6 + vec2(t * 0.21, -t * 0.17));
        const float lap = 0.5 + 0.5 * sin(shore * 3.6 - t * 1.7 + breakup.x * 4.0 + s.height * 2.5);
        const float band = 1.0 - smoothstep(0.1, 1.1 + 0.5 * breakup.y, shore);
        float lace = smoothstep(-0.25, 0.3, ocean_noise(P.xz * 4.5 + vec2(t * 0.3, t * 0.2)).x);
        // fine froth up close (filtered out once a cell of it is under a pixel)
        lace *= mix(1.0, smoothstep(-0.15, 0.35, ocean_noise(P.xz * 13.0 - vec2(t * 0.5, t * 0.35)).x), 1.0 - smoothstep(0.02, 0.06, footprint));
        shore_foam = clamp(band * (0.25 + 0.75 * lap) * smoothstep(-0.1, 0.45, breakup.x + 0.2), 0.0, 1.0);
        shore_foam = max(shore_foam, (1.0 - smoothstep(0.03, 0.3, shore)) * 0.75); // the contact line
        shore_foam *= (0.35 + 0.65 * lace) * 0.55 * (1.0 - smoothstep(120.0, 320.0, distance_to_eye));
    }
    vec3 lit = mix(body, reflection, fresnel) + specular;
    lit = mix(lit, foam_light, max(foam * (1.0 - fresnel), shore_foam));
    alpha = 1.0;
    return tone_out(max(lit, vec3(0.0)));
}
#endif

void main() {
#if defined(SKATE3_NATIVE_CHARACTER) || defined(SKATE3_NATIVE_WORLD)
    // The translated programs declare SampleMask. Initialize it on every path,
    // including world and approximate materials which never call those programs.
    gl_SampleMask[0] = -1;
#endif
#ifdef SKATE3_NATIVE_WORLD
    s3_host_pc = S3HostPush(pc.view_projection, pc.camera_position, pc.mode, pc.extra);
#endif
    uvec4 m = materials[3u * material];
    uvec4 m2 = materials[3u * material + 1u];
    uvec4 m3 = materials[3u * material + 2u];
#ifdef SKATE3_NATIVE_CHARACTER
    // ==== weather ==== what stands in the lying snow's layer (the wheels, the shoes) is buried in it: host_snow_buries. (p's pixel
    // size: a face toward the eye moves about this far a pixel along each of two axes)
    if (s3_on(OFF_WEATHER) && s3_on(OFF_WEATHER_SNOW) && pc.mode.x == VIEW_LIT) {
        const float snow_pixel = length(fwidth(world_position)) * 0.7071;
        if (host_snow_buries(world_position, snow_pixel)) discard;
    }
#endif
#ifdef SKATE3_NATIVE_WORLD
    // ==== the ocean ==== ocean.reflection (family 32): the retail sea's mirrored copies of the shore, drawn under a see-through
    // sea. The overhaul's water draws an opaque sea with the real reflection, so they would only stick out (1.2 m above it at the
    // Industrial harbour) and show twice in the reflection.
    if (m3.x == 32u && s3_frame.host_reflect.w > 0.0 && (s3_frame.host_water.x & 1u) != 0u && pc.mode.x == VIEW_LIT) discard;
#endif
    const bool sky_pixel = s3_class_has(S3_CLASS_NO_SKY) && (m2.w & 128u) != 0u;
    vec3 sky_view = vec3(0.0);
    if (sky_pixel && pc.mode.x == VIEW_LIT) {
        // map.vert projects dome-local coordinates around (eye.x, anchor,
        // eye.z). Use that same ray for any world-space glow over the dome.
        float anchor = 0.0;
#ifdef SKATE3_NATIVE_WORLD
        if (m3.w != 0u) anchor = uintBitsToFloat(s3_world_word(m3.w, material, 20));
#endif
        if ((m2.w & FLAG_SKATE2_SKY) != 0u) anchor = pc.camera_position.y;
        sky_view = world_position + vec3(0.0, anchor - pc.camera_position.y, 0.0);
    }
#ifdef SKATE3_NATIVE_WORLD
    const bool water_surface = s3_class_has(S3_CLASS_NO_WATER) && (m2.w & FLAG_WATER_SURFACE) != 0u;
    if (pc.camera_position.w >= 2.0) {
        const int waterline = int(pc.camera_position.w) - 1;
        if (water_surface || ((m2.w & 128u) == 0u && world_position.y < s3_frame.host_water_planes[waterline] - 0.015))
            discard;
    }
#endif
    // HOST: a live skate.Park prop carries its item-state technique in the vertex (native_uv2.y = b8 + 256 technique,
    // park_session::append_geometry; 0 default, 1 highlight, 2 0x14D5E4F4 selectededges, 3 foreground, 4 0x1202B885). Lightmap and
    // character UVs stay far below 256, so every other vertex reads 0.
    const uint park_technique = native_uv2.y > 255.5 ? uint(floor((native_uv2.y + 0.5) / 256.0)) : 0u;
    // 5 = `ghost` (0xEFCD14BE), an open-world DMO fading with distance (0x827C1188; research/park_editor/remaining.md 6.2.5): HOST, its
    // opacity (+0x210.x, i_params.x of dynamicobject_ghostPS) rides in the b8 byte (main.cpp dropper_live, 1/255 steps; the target's
    // alpha precision). Drawn by the renderer's ghost passes (depth only, then SrcAlpha / InvSrcAlpha over the scene).
    const bool dmo_ghost = park_technique == 5u;
    const float dmo_opacity = dmo_ghost ? mod(floor(native_uv2.y + 0.5), 256.0) / 255.0 : 1.0;
#ifdef SKATE3_NATIVE_WORLD
    s3_dmo_params = vec4(dmo_opacity, 0.0, 0.0, 0.0);
#endif
    bool dmo_ghost_program = false; // the material's effect has `ghost` (dynamicobject); alphatestdynamicobject keeps its technique
    bool native_character=false;
    bool native_world=false;
    // ==== performance mode ==== (render/host_sky.hpp): the world is shaded by the plain path below (its colour and baked lightmap
    // under the frame's exposure and the game's tone) instead of its translated TU3 programs, the sky kept on its own program; in
    // the frame's variant the other 46 programs are compiled out.
    // (not const: a material whose program the bound set lacks is shaded as Performance Mode shades it, below)
    bool performance_world = !s3_on(OFF_PROGRAMS) || (s3_frame.host_water.w & 1u) != 0u;
#ifdef SKATE3_NATIVE_WORLD
    native_world=(m2.w&64u)!=0u&&m3.w!=0u;
    // A DMO (dynamicobject / alphatestdynamicobject, bank word 26 = 1): its state-0 technique by RenderMan+0x34786 (0x827C1188; the
    // world's IsSkatePark, 8279EBA0): set `skatepark` (word 27), clear `default` (word 24). A program the material lacks inputs for
    // (word 0) keeps the diagnostic path.
    uint dmo_program=0u;
    if(native_world&&s3_world_word(m3.w,material,26)==1u){
        dmo_program=s3_world_word(m3.w,material,s3_frame.park_flags.x!=0u?27:24);
        if(dmo_program==0u)native_world=false;
    }
    // A static world material (word 26 = 2): WorldPresEntity::Update 0x82791CC0 sets `skatepark` while RenderMan+0x34786 is set
    // (research/SHADOWS.md 10, RECOVERED): its effect's `skatepark` program (word 27; 0 = the effect has none, the `default` pass
    // stays, INFERRED), which adds the park far set (shadowAtlasExponential) and g_DynamicShadowColour to the `default` program.
    else if(native_world&&s3_frame.park_flags.x!=0u&&s3_world_word(m3.w,material,26)==2u)
        dmo_program=s3_world_word(m3.w,material,27);
    // ==== performance mode ==== (render/host_sky.hpp): the world is shaded by the plain path below (its colour, the baked lightmap,
    // the game's tone), not by its translated TU3 programs; in the frame's variant the whole program switch is compiled out.
    if(performance_world&&(dmo_program!=0u||!s3_performance_keeps(s3_world_word(m3.w,material,24)))){native_world=false;dmo_program=0u;}
    // ==== program census ==== a program this set was compiled without (a kept set of another map's programs drawing meanwhile):
    // the plain path, as Performance Mode shades the world, never the switch's missing case
    // (performance_world for this pixel: the plain path's Performance Mode tone, or the material stands out too bright)
    if(native_world&&!s3_program_on(dmo_program!=0u?dmo_program:s3_world_word(m3.w,material,24))){native_world=false;dmo_program=0u;performance_world=true;}
#endif
    bool park_highlight_in_program=false; // the DMO `highlight` programs add i_params[1] themselves
#if defined(SKATE3_NATIVE_CHARACTER) || (defined(SKATE3_MAP_SPLIT) && defined(SKATE3_NATIVE_WORLD))
    // HOST (docs/rendering/WORLD_MATERIALS.md "Map shader variants"): the split world variant keeps this flag for the gates below
    // (the DMO props carry dynamic_lit with their world bank); its draws (map, props) never reach the character branch, which only
    // the character variant (skater, board, actors) compiles.
    native_character=(m2.w & FLAG_DYNAMIC_LIT)!=0u&&m3.w!=0u;
    if(performance_world)native_character=false; // ==== performance mode ==== the characters on the plain path too (dyed below)
#ifdef SKATE3_NATIVE_CHARACTER
    // ==== character variants ==== a program this set was compiled without (a kept set of the other kind of world drawing
    // meanwhile): the plain path, never the switch's missing case
    if(native_character&&!s3_native_character_on(s3_frame.park_flags.x!=0u?s3_native_character_skatepark(s3_native_word(m3.w,7)):s3_native_word(m3.w,7))){
        native_character=false;performance_world=true; // (the plain character, dyed, as Performance Mode draws it)
    }
#endif
#endif
    // HOST performance (research/PERFORMANCE.md): a translated world program (native_world, not glass, the lit view) reads none of the
    // stand-in's inputs below (the six samples, the derivative normal basis, the CSM term of the lightmap): a subgroup none of whose
    // pixels needs them skips them. Any pixel that needs them runs them with its whole subgroup, exactly as before (the implicit
    // derivatives stay in uniform control flow: a quad never spans two subgroups).
    const bool stand_in_inputs = !(native_world && !(pc.extra.w != 0u && s3_glass_family(m3.x)) && pc.mode.x == VIEW_LIT);
    // HOST mod Surface Detail (Graphics Overhaul; custom maps' surface detail, visual_material_flags::host_detail; HOST display
    // choice, not TU3): the gradients of the colour UVs over the surface (world metres -> UV), from derivatives taken in uniform
    // control flow, then parallax occlusion from the height map: detail_uv is where the colour, normal and mask are read. The
    // height is the map's red (1 = the surface, 0 = `depth` below it, reserved[0]: id | depth in mm << 16 | the graph mask layout << 31); a linear search along
    // the view ray (8 steps looking straight down .. 24 at a grazing angle) and one secant step.
    const vec3 detail_dp1 = dFdx(world_position), detail_dp2 = dFdy(world_position);
    const vec2 detail_du1 = dFdx(uv), detail_du2 = dFdy(uv);
    const bool host_detail = s3_on(OFF_DETAIL) && (m2.w & FLAG_HOST_DETAIL) != 0u && s3_frame.host_glow_params.w > 0.5 && pc.mode.x == VIEW_LIT;
    vec2 detail_uv = uv;
    vec3 detail_gu = vec3(0.0), detail_gv = vec3(0.0);
    if (host_detail) {
        vec3 n0 = dot(world_normal, world_normal) > 1e-12 ? normalize(world_normal) : vec3(0.0, 1.0, 0.0);
        if (!gl_FrontFacing) n0 = -n0;
        const vec3 p2perp = cross(detail_dp2, n0), p1perp = cross(n0, detail_dp1);
        const float det = dot(detail_dp1, p2perp);
        if (abs(det) > 1e-16) {
            detail_gu = (p2perp * detail_du1.x + p1perp * detail_du2.x) / det; // du = dot(gu, dP) along the surface
            detail_gv = (p2perp * detail_du1.y + p1perp * detail_du2.y) / det;
        }
        const uint height_id = m3.z & 0xFFFFu;
        const float depth = float((m3.z >> 16) & 0x7FFFu) * 0.001; // bit 31 is the graph mask layout
        const vec3 ray = normalize(world_position - pc.camera_position.xyz); // into the surface
        const float facing = -dot(ray, n0);
        if (height_id != 0u && depth > 0.0 && facing > 0.05 && dot(detail_gu, detail_gu) > 0.0) {
            const vec3 per_metre = ray / facing; // one metre deeper along the ray
            const vec2 uv_per_metre = vec2(dot(detail_gu, per_metre), dot(detail_gv, per_metre));
            const int steps = int(mix(24.0, 8.0, facing));
            const float step_depth = 1.0 / float(steps);
            float layer = 0.0;
            vec2 cur = uv;
            float below = 1.0 - textureGrad(sampler2D(textures[nonuniformEXT(height_id)], samplers[0]), cur, detail_du1, detail_du2).r;
            vec2 prev = cur;
            float prev_layer = 0.0, prev_below = below;
            for (int i = 0; i < 24 && i < steps && layer < below; ++i) {
                prev = cur;
                prev_layer = layer;
                prev_below = below;
                layer += step_depth;
                cur = uv + uv_per_metre * (layer * depth);
                below = 1.0 - textureGrad(sampler2D(textures[nonuniformEXT(height_id)], samplers[0]), cur, detail_du1, detail_du2).r;
            }
            const float above = prev_below - prev_layer, under = below - layer; // above > 0 (the ray over the surface), under <= 0
            detail_uv = mix(prev, cur, clamp(above / max(above - under, 1e-5), 0.0, 1.0));
        }
    }
    vec4 albedo = vec4(0.0), decal = vec4(0.0);
    vec3 lightmap = vec3(0.0), masks = vec3(0.0), normal_texel = vec3(0.0), char_n = vec3(0.0), cube = vec3(0.0);
    // HOST (Custom Cosmetics PBR): the surface's tangent frame (T = dP/du, B = dP/dv) and the uv gradients, from the uniform block
    // below; the PBR branch's normal and emissive lookups use them.
    vec3 pbr_t = vec3(0.0), pbr_b = vec3(0.0), pbr_normal = vec3(0.0), pbr_emissive = vec3(0.0);
    vec2 pbr_uv_dx = vec2(0.0), pbr_uv_dy = vec2(0.0);
    const bool pbr_material = (m2.w & FLAG_HOST_PBR) != 0u && (m2.w & FLAG_DYNAMIC_LIT) != 0u && m3.z != 0u;
    vec3 n = normalize(world_normal);
    vec3 to_camera = normalize(pc.camera_position.xyz - world_position);
#ifdef SKATE3_NATIVE_LAMP_SPECULAR
    const vec2 lamp_uv_dx = dFdx(uv), lamp_uv_dy = dFdy(uv);
#endif
    // HOST mod Live Reflections: decided here, before the stand-in inputs below (skipped for native world pixels), because the
    // native world programs' cube lookups (s3_world_cube_grad) read it too.
    s3_host_live_reflect = s3_on(OFF_LIVE_REFLECT) && s3_frame.host_reflect.x != 0.0 && pc.camera_position.w == 0.0;
    s3_host_baked_reflect = s3_on(OFF_LIVE_REFLECT) && s3_frame.host_reflect.x == 0.0 && s3_frame.host_reflect.y != 0.0 && pc.camera_position.w == 0.0; // ==== reflection source ====
#ifdef SKATE3_NATIVE_WORLD
    // Water Shader off (host_water.x bit 128, render/host_sky.hpp HostLighting::Water::shader): the water is the game's own, its
    // programs read their own cube maps
    if (water_surface && (s3_frame.host_water.x & 128u) != 0u) s3_host_live_reflect = false;
    if (water_surface) s3_host_baked_reflect = false; // (the overhaul's sea draws with the live cube alone: this water is the game's own)
#endif
#ifdef SKATE3_NO_SUBGROUP_VOTE
    if (true) { // a device without fragment-stage subgroup vote (VkPhysicalDeviceSubgroupProperties): every pixel, as before
#else
    if (subgroupAny(stand_in_inputs)) {
#endif
    // Sample before any discard so implicit derivatives stay in uniform control flow.
    albedo = host_detail ? textureGrad(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), detail_uv, detail_du1, detail_du2)
                         : texture(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), uv); // id 0 = white
    // ==== performance mode ==== a character on the plain path gets Edit Skater's look the cheap way (user 2026-12-14: "Cheap"): the
    // part's own diffuse from its bank (role 0, the texture its program reads: the skin tone's, the item's; the mesh's material
    // texture is the default's), then below the program's dye i_modulateColor1 (skin, hair, clothes; the programs multiply it after
    // squaring the diffuse: its square root in this gamma-space colour) and the host whole-item tint (bank word 14, as s3_diffuse_grad).
    // shortcut: no colour masks, stamps, tattoos or hair highlight (i_modulateColor2); the programs path has them (+0.27 ms, refused)
#ifdef SKATE3_NATIVE_DYE
    const bool plain_character = performance_world && (m2.w & FLAG_DYNAMIC_LIT) != 0u && m3.w != 0u;
    const vec2 uv_dx = dFdx(uv), uv_dy = dFdy(uv); // (here, in uniform control flow: the part's own fetch below is in a branch)
    if (plain_character) {
        const uint own = s3_native_texture(m3.w, 0);
        if (own != 0u) albedo.rgb = textureGrad(sampler2D(textures[nonuniformEXT(own)], samplers[0]), uv, uv_dx, uv_dy).rgb; // (the alpha stays the material's: hair's cut)
        const int dye = s3_native_dye_register(s3_native_word(m3.w, 7));
        if (dye >= 0) albedo.rgb *= sqrt(max(strip4(m3.w, 32 + 4 * dye).rgb, vec3(0.0))); // (the dye at full strength: darker than the programs)
        const vec4 whole = unpackUnorm4x8(s3_native_word(m3.w, 14));
        if (whole.a > 0.5) albedo.rgb *= whole.rgb;
    }
#endif
    // Lightmap atlas cells must not wrap or blend with neighbouring cells through
    // generated/anisotropic mips: the existing recomp's scene.hlsl records this
    // fetch as clamped, bilinear, mip 0 (canopy/awning brightness mismatch).
    lightmap = textureLod(sampler2D(textures[nonuniformEXT(m.y)], samplers[1]), lightmap_uv, 0.0).rgb;
    // ==== skate 2 world ==== (research/SKATE2_WORLD.md) a Skate 2 environment material: four grey lightmaps in one texture's channels,
    // the material's LightMapDot selector picking one (R, G, B, or 0.33 / 0.34 / 0.33), coloured by the chromaticity texture at the same
    // uv: light = selected^2 x chroma x 4.5 (Rust building_material.wgsl / simple_materials.wgsl, Skate 2's (4.5, 4.5, 4.5, 1.5)
    // lightmap constant). Kept in this shader's gamma-space lightmap (its square is the light). PROVISIONAL: Skate 2's normal-map,
    // specular and shadow terms of its programs are not ported; the rest of this path is the diagnostic stand-in.
    if ((m2.w & FLAG_SKATE2_LIGHTMAP) != 0u && (m2.w & FLAG_DYNAMIC_LIT) == 0u) lightmap = host_foreign_lightmap(m.y, m3.z, lightmap_uv);
    vec2 duv = (m2.w & FLAG_DECAL_CLAMP) != 0u ? clamp(decal_uv, 0.0, 1.0) : decal_uv;
    decal = texture(sampler2D(textures[nonuniformEXT(m2.x)], samplers[0]), duv);
    masks = texture(sampler2D(textures[nonuniformEXT(m2.z)], samplers[0]), uv).rgb;
    // Skater/board maps (dynamic path): slot 0 is white, so absence is handled by the ids.
    normal_texel = texture(sampler2D(textures[nonuniformEXT(m2.y)], samplers[0]), uv).rgb;
#ifdef SKATE3_NATIVE_WORLD
    { // ==== skate it world ==== the water's TEV colour as its albedo (family 44); a video screen's frame (45), as its `dif` TEV shows
      // it: the frame before was written after bloom.frag's gain, which takes it back
        const vec2 water_dx = dFdx(uv), water_dy = dFdy(uv); // (before the material test: in this block's flow)
        if (m3.x == 44u) albedo = vec4(skate_it_water(m.x, m2.x, m3.z & 0x1FFFFFFFu, (m2.w & FLAG_SKATE2_LIGHTMAP) != 0u, water_dx, water_dy), 1.0);
        if (m3.x == 45u) albedo.rgb /= uintBitsToFloat(0x3fb47ae1u);
    }
#endif
    // Derivative normal basis of the existing retail character port
    // (retail_character_common.wgsl character_normal), evaluated in uniform flow.
    {
        vec3 n0 = normalize(world_normal);
        vec3 rpos = world_position - pc.camera_position.xyz;
        vec3 dp1 = dFdx(rpos), dp2 = dFdy(rpos);
        vec2 du1 = dFdx(uv), du2 = dFdy(uv);
        vec3 tt = cross(dp2, n0) * du1.x + cross(n0, dp1) * du2.x;
        vec3 bb = cross(dp2, n0) * du1.y + cross(n0, dp1) * du2.y;
        tt *= -inversesqrt(max(dot(tt, tt), 1e-12));
        bb *= inversesqrt(max(dot(bb, bb), 1e-12));
        pbr_t = -tt; pbr_b = bb; pbr_uv_dx = du1; pbr_uv_dy = du2;
        vec2 nm = normal_texel.xy * 2.0 - 1.0;
        char_n = normalize(nm.x * tt + nm.y * bb + n0 * sqrt(clamp(1.0 - dot(nm, nm), 0.0, 1.0)));
    }
    // ==== skate 2 world ==== (research/SKATE2_WORLD.md "Terrain") Skate 2's baseterrain / decalterrain colour (the Rust port's
    // terrain_material.wgsl terrain_tone): two layers by slope. normal_blend = 1 - |pow(|N.y|, p1.x) - p1.y| mixes the layers' normal
    // maps, the mapped world normal's surface_blend = 1 - |pow(|n.y|, p1.z) - p1.w| mixes the squared diffuses, times 2 x the macro
    // overlay ((o - 0.5) x contrast + 0.5) and m_params[0].y. The result goes back to this path's gamma-space albedo (sqrt), so the
    // decal, the Skate 2 lightmap and the shadow below apply as for the other Skate 2 materials. PROVISIONAL (HOST): the tangent frame
    // is the uv derivative frame (no TANGENT stream in this port's vertex; B along the original v, this port's uv.y being 1 - v);
    // tangent_light's kd and the specular term are not ported, as for the other Skate 2 materials.
    // (not while the terrain's own program draws it, apply_skate2_programs: this path is then Performance Mode's alone)
    if (!native_world && (m2.w & FLAG_SKATE2_LIGHTMAP) != 0u && (m2.w & FLAG_DYNAMIC_LIT) == 0u && m3.w != 0u &&
        s2_bank_word(m3.w, material, 31u) == SKATE2_TERRAIN_SIGNATURE) {
        const uint bank = m3.w;
        const vec4 p1 = vec4(s2_bank_float(bank, material, 0u), s2_bank_float(bank, material, 1u), s2_bank_float(bank, material, 2u),
                             s2_bank_float(bank, material, 3u));
        const float colour_scale = s2_bank_float(bank, material, 5u);
        const float overlay_scale = s2_bank_float(bank, material, 8u), overlay_contrast = s2_bank_float(bank, material, 9u);
        const float uv2_scale = s2_bank_float(bank, material, 10u);
        const uint diffuse2_id = s2_bank_word(bank, material, 12u), overlay_id = s2_bank_word(bank, material, 13u);
        const uint normal2_id = s2_bank_word(bank, material, 14u);
        // explicit gradients: this branch is per material (non-uniform), the derivatives come from the uniform block above
        const vec2 uv2 = uv * uv2_scale;
        const vec3 d1 = textureGrad(sampler2D(textures[nonuniformEXT(diffuse2_id)], samplers[0]), uv2, pbr_uv_dx * uv2_scale, pbr_uv_dy * uv2_scale).rgb;
        const vec3 n0t = m2.y != 0u ? normal_texel * 2.0 - 1.0 : vec3(0.0, 0.0, 1.0);
        const vec3 n1t = normal2_id != 0u
            ? textureGrad(sampler2D(textures[nonuniformEXT(normal2_id)], samplers[0]), uv2, pbr_uv_dx * uv2_scale, pbr_uv_dy * uv2_scale).rgb * 2.0 - 1.0
            : vec3(0.0, 0.0, 1.0);
        const vec3 ov = textureGrad(sampler2D(textures[nonuniformEXT(overlay_id)], samplers[0]), uv * overlay_scale, pbr_uv_dx * overlay_scale,
                                    pbr_uv_dy * overlay_scale).rgb;
        const vec3 overlay = clamp((ov - vec3(0.5)) * overlay_contrast + vec3(0.5), vec3(0.0), vec3(1.0));
        const vec3 vn = normalize(world_normal);
        const float normal_blend = 1.0 - abs(pow(abs(vn.y), p1.x) - p1.y);
        const vec3 nt = mix(n0t, n1t, normal_blend);
        const vec3 wn = normalize(nt.x * pbr_t - nt.y * pbr_b + nt.z * vn);
        const float surface_blend = 1.0 - abs(pow(abs(wn.y), p1.z) - p1.w);
        const vec3 d0 = albedo.rgb;
        // tangent_light (Rust environment_shading.rs 2042): kd = dot(n, (0.64, 0.64, 0.420465) with x / y signed toward the sun's
        // tangent-space x / y) / normalize(0.64, 0.64, 0.420465).z, the light term the lightmap is multiplied by: the normal maps'
        // relief against the sun (1 on a flat texel). The sun: this frame's (HOST: University's, Skate 2's sun_bam is not read).
        const vec3 sun = s3_frame.host_sun.y < 0.0 ? -s3_frame.host_sun.xyz : s3_frame.host_sun.xyz;
        const vec3 tsl = normalize(vec3(dot(pbr_t, sun), dot(-pbr_b, sun), dot(vn, sun)));
        const vec3 kd_light = vec3(0.64, 0.64, 0.420465);
        const float kd = dot(nt, vec3(kd_light.xy * sign(tsl.xy * kd_light.xy), kd_light.z)) / normalize(kd_light).z;
        const vec3 lin = 2.0 * mix(d0 * d0, d1 * d1, surface_blend) * overlay * colour_scale * max(kd, 0.0);
        albedo.rgb = sqrt(max(lin, vec3(0.0)));
    }
    // Reference cube lookup negates x and y of the reflection (retail_world.wgsl);
    // mip bias follows the reference's resolution-dependent log2(width / 640).
    vec3 reflected = reflect(to_camera, n);
    if (s3_host_live_reflect) cube = s3_host_live(-reflected).rgb; // ==== baked reflections ==== (one level: the bias chose nothing)
    else {
        const vec4 game_cube = texture(samplerCube(environment_maps[nonuniformEXT(m3.y)], samplers[2]),
                                       vec3(-reflected.x, -reflected.y, reflected.z), log2(float(pc.extra.x) / 640.0));
        cube = s3_host_baked_reflect ? s3_host_baked(game_cube, -reflected).rgb : game_cube.rgb; // ==== reflection source ====
    }
    }
    // Defer alpha rejection until native texture gradients have been evaluated.
    // Terminating lanes here makes subsequent native derivatives undefined.
    bool glass = s3_on(OFF_REFINEMENTS) && pc.extra.w != 0u && s3_glass_family(m3.x);
    const bool foliage = m3.x == 9u || m3.x == 10u; // retail tree.default and animated.tree
#ifdef SKATE3_NATIVE_WORLD
    if (s3_on(OFF_REFINEMENTS) && host_scene_refinements() && pc.mode.x == VIEW_LIT) {
        // Less high-frequency detail on distant leaves, without another fetch.
        if (foliage) s3_world_footprint += 0.45 * smoothstep(30.0, 130.0, distance(world_position, pc.camera_position.xyz));
        if (s3_glass_family(m3.x) && m3.x == 13u && s3_host_live_reflect) {
            const float facing = abs(dot(normalize(world_normal), to_camera));
            const float edge = 1.0 - facing;
            s3_live_cube_weight = mix(0.68, 1.30, edge * edge);
        }
    }
#endif
    // Back faces of materials TU3 culls (glass included). The opaque pipeline culls them in the rasterizer; the sorted blend draw is
    // unculled and drops them here, the same image. One primitive covers a whole quad, so this never splits a derivative quad.
    if ((m2.w & FLAG_CULL_BACK) != 0u && !gl_FrontFacing) discard;
#ifndef SKATE3_NO_SUBGROUP_VOTE
    // ==== performance ==== (research/PERFORMANCE.md 17, user 2026-12-11: "600 facing away to 300 facing trees") the alpha test
    // below, early: a leaf card's see-through part ran the live light, the lamps, the translated program and the tail before its
    // alpha test discarded it. A pixel is dropped here only if the test below would drop it (the stand-in path: the same albedo.a;
    // a translated program that outputs its diffuse alpha: the same fetch, 1/256 under the cutoff, so a rounding difference keeps
    // the pixel for the test below), and only with its whole 2 x 2 quad, so no surviving pixel's derivatives (the translated
    // programs' coarse gradients) lose a neighbour. A quad with any kept pixel runs on as before. frame flags.z bit 1;
    // SKATE3_EARLY_ALPHA=0 = off.
    {
        bool cut = false;
        if ((s3_frame.flags.z & 2u) != 0u && !native_character && m.z == 1u && !s3_alpha_by_prepass) {
            const float cutoff = uintBitsToFloat(m.w);
#ifdef SKATE3_NATIVE_WORLD
            if (native_world) {
                const uint vs = s3_world_word(m3.w, material, 25); // layouts 2-4, 7, 8 rewrite inputs[0]
                if (dmo_program == 0u && park_technique == 0u && vs != 7u && vs != 8u && (vs < 2u || vs > 4u) &&
                    s3_diffuse_alpha_program(s3_world_word(m3.w, material, 24)))
                    cut = s3_world_diffuse_alpha(m3.w, material, vec2(detail_uv.x, 1.0 - detail_uv.y)) < cutoff - 1.0 / 256.0;
            } else
#endif
            cut = albedo.a < cutoff;
        }
        const bool cut_h = subgroupQuadSwapHorizontal(cut), cut_v = subgroupQuadSwapVertical(cut), cut_d = subgroupQuadSwapDiagonal(cut);
        if (cut && cut_h && cut_v && cut_d) discard;
    }
#endif

    float exposure = uintBitsToFloat(pc.extra.y);
    if (m.y == 0u) lightmap = vec3(1.0 / max(exposure, 1e-3)); // no lightmap: show albedo as-is
    const bool world_receiver = (m2.w & FLAG_DYNAMIC_LIT) == 0u;
    // HOST mod Dynamic Lighting: a lightmapped world receiver (not the sky) drops its lightmap; lit live at the end of main().
#ifdef SKATE3_NATIVE_WORLD
    const uint host_lightmap = native_world ? s3_world_word(m3.w, material, 33) : m.y;
#else
    const uint host_lightmap = m.y;
#endif
    host_sun_lit_material = (m2.w & FLAG_HOST_SUN_LIT) != 0u;
    // A custom map's emissive material is its own light: no live light (its luminance would dim the program at night), no sky tint,
    // no lamp light or lamp-head glow on it below; it stays as bright by night as by day, so it stands out and blooms.
    const bool host_emissive_material = (m2.w & FLAG_HOST_EMISSIVE) != 0u;
    const bool host_dynamic = s3_on(OFF_DYNAMIC) && (s3_frame.host_light.x != 0.0 || host_sun_lit_material) && world_receiver && (m2.w & 128u) == 0u && pc.mode.x == VIEW_LIT &&
                              (host_lightmap != 0u || host_sun_lit_material) && !host_emissive_material;
#ifdef SKATE3_NATIVE_WORLD
    s3_host_dynamic_lighting = host_dynamic;
#endif
    // The live light replaces lightmap^2: its luminance goes into the native programs' exposure (s3_host_pc) and is the diagnostic
    // path's lightmap; its colour is applied to the result at the end (host_light_tint).
    vec3 host_light_tint = vec3(1.0);
    vec3 host_detail_spec = vec3(0.0); // Surface Detail: the sun's highlight (linear, added through the tone curve at the end)
    const float host_lamps_on = s3_on(OFF_LAMPS) && pc.mode.x == VIEW_LIT ? host_lamp_strength() : 0.0;
    // Any lamp's light here: 1 while lamps are sent (vk_renderer.cpp sends the street lamps while they are lit, a custom map's day
    // lights always); each lamp's own level is in host_lamp_reach (host_lamp_level), so the lamp loops below take 1 as their strength.
    const float host_lamps_lit = s3_on(OFF_LAMPS) && pc.mode.x == VIEW_LIT && s3_frame.host_lamp_params.x > 0.0 ? 1.0 : 0.0;
    const bool host_neon_on = s3_on(OFF_LAMPS) && pc.mode.x == VIEW_LIT && s3_frame.host_neon_params.x > 0.0; // Neon Indicators' light
    float weather_light = -1.0; // ==== weather ==== the live light level (snow's light), set by the block below
    if (host_dynamic) {
        vec3 hn = dot(world_normal, world_normal) > 1e-8 ? normalize(world_normal) : vec3(0.0, 1.0, 0.0);
        if (!gl_FrontFacing) hn = -hn;
        // Surface Detail: the normal map (Unity's: x = red x alpha, so DXT5nm (x in alpha, red 1) and BC5 / RGB (alpha 1) both read
        // right; y along +v) on the UV gradients; the mask's occlusion and smoothness / metallic for a sun highlight
        float detail_ao = 1.0, detail_smooth = 0.0, detail_metal = 0.0;
        if (host_detail) {
            if (m2.y != 0u && dot(detail_gu, detail_gu) > 0.0 && dot(detail_gv, detail_gv) > 0.0) {
                const vec4 t = textureGrad(sampler2D(textures[nonuniformEXT(m2.y)], samplers[0]), detail_uv, detail_du1, detail_du2);
                const vec2 xy = vec2(t.r * t.a, t.g) * 2.0 - 1.0;
                const float z = sqrt(clamp(1.0 - dot(xy, xy), 0.0, 1.0));
                hn = normalize(xy.x * normalize(detail_gu) + xy.y * normalize(detail_gv) + z * hn);
            }
            if (m2.z != 0u) {
                const vec4 k = textureGrad(sampler2D(textures[nonuniformEXT(m2.z)], samplers[0]), detail_uv, detail_du1, detail_du2);
                const bool graph = (m3.z & HOST_DETAIL_GRAPH_BIT) != 0u;
                detail_ao = graph ? k.b : k.g;
                detail_smooth = graph ? 1.0 - k.r : k.a;
                detail_metal = graph ? k.g : k.r;
            }
        }
        // no baked value (the diagnostic slot is empty): open, fully sunlit
        // the baked lightmap, read here (explicit mip: any control flow): the stand-in inputs above skip it for native world pixels
        // ==== skate 1 / skate 2 worlds ==== (FLAG_SKATE2_LIGHTMAP) their lightmap texture is four grey lightmaps, one per channel, the
        // material's channel selecting its own, coloured by Skate 2's chromaticity texture or Skate 1's ramp: the stand-in block above
        // has decoded it into `lightmap` (a stand-in pixel's; a native one's: below). The raw rgb read here before mixed other
        // surfaces' lightmaps into this one's baked shadow and sky occlusion: shadows of nothing, dark smudges, a dim Skate 1 (user
        // 2026-12-03: "dynamic lighting on skate 1 and 2 map have weird lighting issues"). The decoded light is the game's own
        // brightness (world exposure 1), on another scale than Skate 3's lightmaps: x host_foreign_baked_scale puts the game's sunlit
        // ground where Skate 3's is (0.45), so host_dynamic_light's open-shade / sunlit split (0.12 / 0.33) reads it the same way.
        // Since the shader rewrite Skate 1's materials ARE on their own programs, whose pixels skip the stand-in inputs: their
        // `lightmap` is decoded only in a subgroup that ran them, else 0 = deep shade (user 2026-12-18: "skate 1 map is extremenly
        // dark", black ground with bright blotches): decoded here, as the weather's overcast does below.
        const bool foreign_lightmap = (m2.w & FLAG_SKATE2_LIGHTMAP) != 0u;
        const vec3 host_baked_lightmap = foreign_lightmap ? (native_world ? host_foreign_lightmap(m.y, m3.z, lightmap_uv) : lightmap)
                                       : m.y != 0u ? textureLod(sampler2D(textures[nonuniformEXT(m.y)], samplers[1]), lightmap_uv, 0.0).rgb : vec3(0.0);
        // a custom map's baked image is occlusion only (1 = open): scaled so host_dynamic_light's occlusion is the image's own value
        const float baked_scale_live = foreign_lightmap ? host_foreign_baked_scale((m3.z & SKATE1_RAMP_BIT) != 0u) : 1.0;
        const float baked_scale = host_sun_lit_material ? 0.12 : baked_scale_live;
        const float baked = m.y != 0u ? dot(host_baked_lightmap * host_baked_lightmap, vec3(0.2126, 0.7152, 0.0722)) * baked_scale : 0.45;
        const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
        vec3 light = host_dynamic_light(hn, world_position, baked);
        if (host_detail) {
            // occlusion takes the sky's share (the shadow map already takes the sun's)
            light *= mix(1.0, detail_ao, 1.0 - 0.6 * host_sun_share);
            vec3 sun_dir = s3_frame.host_sun.xyz;
            if (sun_dir.y < 0.0) sun_dir = -sun_dir;
            const float ndl = max(dot(hn, sun_dir), 0.0);
            if (ndl > 0.0 && detail_smooth > 0.0) { // normalized Blinn-Phong, Schlick's f0: 0.04 dielectric .. 0.5 metal
                const float gloss = exp2(mix(3.0, 10.0, detail_smooth));
                const float nh = max(dot(hn, normalize(sun_dir + to_camera)), 0.0);
                const float spec = (gloss + 8.0) / 25.1327 * pow(nh, gloss) * ndl * mix(0.04, 0.5, detail_metal) * detail_smooth;
                host_detail_spec = vec3(1.0, 0.95, 0.86) * (0.45 * spec * dot(light, luma) * host_sun_share / max(0.45 * ndl, 1e-3));
            }
        }
        const float sun_level = dot(light, luma) * host_sun_share;
        vec3 blocked_lamps = vec3(0.0);
        if (host_lamps_lit > 0.0)
            light += host_lamp_light(hn, world_position, host_lamps_lit, true, blocked_lamps);
        if (host_neon_on) light += host_neon_light(hn, world_position);
        const float level = max(dot(light, luma), 1e-4);
        host_light_tint = sqrt(clamp(light / level, vec3(0.5), vec3(1.6)));
        // Each shadow only blocks its own light. Apply both in linear luminance so the shadow cannot add a colour cast.
        const float s = s3_frame.flags.x != 0u ? s3_environment_csm(world_position) : 1.0;
        host_detail_spec *= s;
        // ==== skate 1 / skate 2 worlds ==== the live light comes back in the game's own scale (/ host_foreign_baked_scale): these worlds
        // draw at world exposure 1 (debug_viewer.cpp WORLD_EXPOSURE) with lightmaps 1.5..3 x as bright as Skate 3's, where Skate 3's own
        // world takes Dynamic Lighting's light x its exposure (2.5 at University). Without it Dynamic Lighting drew Skate 1 at about half
        // the brightness of its lightmaps.
        const float shadowed = max(level - sun_level * (1.0 - s) - dot(blocked_lamps, luma), 1e-4) / baked_scale_live;
        lightmap = vec3(sqrt(shadowed));
        // ==== skate it world ==== (user 2026-12-20: "skate its rendering is like so much worse": with Dynamic Lighting on every
        // level drew grey) a Skate It level's colours are its lightmap colour table's (host_foreign_lightmap: its albedo maps are
        // near grey), which the grey live light above replaced. The table's colour at this texel stays, at the live light's level.
        if (foreign_lightmap && !native_world && (m3.z & SKATE1_RAMP_BIT) != 0u &&
            textureSize(sampler2D(textures[nonuniformEXT(m3.z & 0x1FFFFFFFu)], samplers[1]), 0).x == 512)
            lightmap *= host_baked_lightmap * inversesqrt(max(dot(host_baked_lightmap * host_baked_lightmap, luma), 1e-4));
        weather_light = shadowed * baked_scale_live; // (Skate 3's scale: a sunlit floor 0.45, whatever the world)
#ifdef SKATE3_NATIVE_WORLD
        // Skate 1's programs give display values (s1_frame_exposure), their light through the lightmap's ramp: a scale of light counts
        // by a power under 1 there. Linear, the shade drew at half Dynamic Lighting off's brightness by day and a third of it at night
        // (user 2026-12-18: "skate 1 map is extremenly dark"); a square root, 1.3 x / 1.7 x over it. 0.66 is the power that meets the off
        // path at both (the Library's ground, mean of the frame's lower part: by day 17.8 linear / 43.8 sqrt / 32.7 off, at night 5.1 /
        // 27.5 / 16.3; the sunlit walls equal either way). shortcut: measured at one place, two light levels; re-measure if the Skate 1
        // ramp (host_foreign_lightmap) or host_foreign_baked_scale changes.
        const bool skate1_program = native_world && foreign_lightmap && (m3.z & SKATE1_RAMP_BIT) != 0u;
        s3_host_pc.extra.z = floatBitsToUint(uintBitsToFloat(pc.extra.z) * (skate1_program ? pow(shadowed, 0.66) : shadowed));
#endif
    }
    // defaultenvironment_defaultPS ucode 62-64: lightmap^2 = min(lightmap^2, s + (0.05, 0.09, 0.13)).
    if (stand_in_inputs && world_receiver && m.y != 0u && s3_frame.flags.x != 0u && !host_dynamic)
        lightmap = sqrt(min(lightmap * lightmap, vec3(s3_environment_csm(world_position)) + vec3(0.05, 0.09, 0.13)));
    bool has_decal = m2.x != 0u && m3.x != 44u; // (a Skate It water's m2.x is its map0)
    // RECOVERED from the original decalenvironment_defaultPS (translated disassembly):
    // base = lerp(diffuse.rgb^2, decal.rgb^2, decal.a), i.e. the blend happens in
    // squared ("linear") space with the decal's own alpha. The rest of this shader is
    // still the basic stand-in, so convert back with sqrt for the gamma-space product below.
    vec3 base = has_decal ? sqrt(mix(albedo.rgb * albedo.rgb, decal.rgb * decal.rgb, decal.a)) : albedo.rgb;
    const uint look_slot = (m2.w >> 16) & 255u;
    if (look_slot != 0u && (m2.w & FLAG_COLORIZE) != 0u) {
        // RECOVERED from livingworld_stamp_defaultPS ucode 10-21 / vehicle_defaultPS 33-39 (translated disassembly): the
        // squared diffuse; a texel with G^2 under 0.001225 is mask and becomes R^2 i_colorize_red + B^2 i_colorize_blue.
        // The rest of the pedestrian / vehicle program is not ported (the dynamic-lit stand-in below shades it).
        const vec3 d2 = base * base;
        if (0.001225 > d2.g) base = sqrt(d2.r * s3_frame.actor_look[3u * look_slot - 3u].rgb + d2.b * s3_frame.actor_look[3u * look_slot - 2u].rgb);
    }
    vec3 lit = base * lightmap * exposure;
    bool character = false;
    // The sun a dynamic pixel's own shading is lit from (each path below sets its own): what the lamp light and Subsurface Skin
    // at the end of main() are measured against.
    vec3 dynamic_sun = s3_frame.host_sun.y < 0.0 ? -s3_frame.host_sun.xyz : s3_frame.host_sun.xyz;
    float native_alpha=1.0;
#ifdef SKATE3_NATIVE_WORLD
    if(native_world){
        vec4 inputs[16];for(int i=0;i<16;++i)inputs[i]=vec4(0);
        inputs[0]=vec4(detail_uv.x,1.0-detail_uv.y,lightmap_uv.x,1.0-lightmap_uv.y); // (detail_uv = uv but on the Surface Detail path)
        inputs[1]=vec4(native_n,uintBitsToFloat(s3_world_word(m3.w,material,20)));
        inputs[2]=vec4(native_t,uintBitsToFloat(s3_world_word(m3.w,material,22)));
        inputs[3]=vec4(native_b,uintBitsToFloat(s3_world_word(m3.w,material,21)));
        inputs[4]=vec4(world_position,uintBitsToFloat(s3_world_word(m3.w,material,23)));inputs[5]=vec4(0,0,0,1);inputs[6]=vec4(0,0,0,1);
        if((m2.w&2u)!=0u)inputs[5]=vec4(decal_uv.x,1.0-decal_uv.y,0,0);
        // decal2environment_defaultVS (RECOVERED, translated listing): o5 = (TEXCOORD0.zw, TEXCOORD3.y, TEXCOORD3.x), the PS samples
        // i_decal2 at r5.wz (research/WORLD_MATERIALS_DECAL2.md); visual_material_flags::decal2_uv without colorize
        if((m2.w&(4194304u|512u))==4194304u)inputs[5].zw=vec2(1.0-decal2_uv.y,decal2_uv.x);
        if((m2.w&128u)!=0u)inputs[1]=vec4(world_position,0);
        // Tree families: fog off; treeanimate o2 (the noise uv) from map.vert's sway when the material has its inputs (flag 4096,
        // research/TREE_ANIMATION.md), else the frozen bridge (o2 = uv: the sway at time 0).
        if((m2.w&256u)!=0u){inputs[1]=vec4(0,0,0,1);inputs[2]=(m2.w&4096u)!=0u?vec4(tree_noise_uv,inputs[0].zw):inputs[0];}
        if(s3_world_word(m3.w,material,25)==1u){inputs[1]=vec4(world_position,1);inputs[2]=vec4(0,0,0,1);} // simple/alphatest/water VS: o1=position, o2=fog
        const uint park_vs=s3_world_word(m3.w,material,25);
        // The proxy world (proxyworld_defaultVS, RECOVERED from its translated listing): o0.xy = uv, o1 = fog (fog factor x
        // g_FogColour.xyz, 1 + g_FogColour.w x factor); fog off (0, 0, 0, 1) as for the world programs. Layout 5.
        if(park_vs==5u)inputs[1]=vec4(0,0,0,1);
        // ocean_defaultVS (6; 5 is the frustum-cull branch's proxyworld layout): o0 (uv, the second uv set: the lightmap's, kept signed by the reader), o1 position, o2 fog, o3
        // (i_macroOverlayUVScale, 0, 0, 0). oceanreflection_defaultVS (7): o0 (uv, position.y), o1 fog. RECOVERED from the translated
        // VS listings (ocean_defaultVS 11..14, oceanreflection_defaultVS 9..11); fog off (0, 0, 0, 1) as for the other world programs.
        if(park_vs==6u){inputs[1]=vec4(world_position,1);inputs[2]=vec4(0,0,0,1);inputs[3]=vec4(uintBitsToFloat(s3_world_word(m3.w,material,20)),0,0,0);}
        if(park_vs==7u){inputs[0]=vec4(uv.x,1.0-uv.y,world_position.y,0);inputs[1]=vec4(0,0,0,1);for(int i=2;i<7;++i)inputs[i]=vec4(0);}
        // baseincandescent_defaultVS / scrollincandescent_defaultVS (8; RECOVERED from the translated listings): o0 = (uv, the second uv
        // set), the scroll VS adding g_fAnimationTime x (i_uAnimationSpeed, i_vAnimationSpeed) (bank words 20 / 21, 0 for the base effect)
        // to o0.xy; o1 fog, off (0, 0, 0, 1) as for the other world programs. g_fAnimationTime: INFERRED as the elapsed seconds (its
        // writer is not located; RenderMan+0x443D0, registered by hash 0xE5A76988 at 826DD818), here the frame clock water_time.x.
        if(park_vs==8u){inputs[0].xy+=s3_frame.water_time.x*vec2(uintBitsToFloat(s3_world_word(m3.w,material,20)),uintBitsToFloat(s3_world_word(m3.w,material,21)));inputs[1]=vec4(0,0,0,1);}
        // ==== skate 2 programs ==== (research/SHADER_LEAN.md 10) Skate 2's VS interpolators, RECOVERED from the translated listings:
        // 9 = defaultenvironment / alphatestdefaultenvironment_defaultVS: o0 (uv, lightmap uv), o1 position, o2 fog, o3
        // i_monoLightmap_Dot; 10 = tree / treeanimate / baseincandescent_defaultVS: o0, o1 fog, o2 i_monoLightmap_Dot (bank 88..91,
        // viewer/src/retail_world.cpp apply_skate2_programs).
        // Their fog interpolator: Skate 2's own vertex fog (s2_fog: the same f = saturate(d x g_FogK1.x + .y)^.z, g_FogColour x f, w + 1 as
        // their VS listings) while the frame has Skate 2's fog (San Vanelona), evaluated per pixel as the stand-in path's; else off.
        const vec4 s2_program_fog=s3_frame.skate2_environment[0].w!=0.0?s2_fog(world_position,pc.camera_position.xyz):vec4(0,0,0,1);
        // 16 = ocean_defaultVS (Skate 2's): 9 with o4.x = i_macroOverlayUVScale (bank 20); water_defaultVS is 9, flowingwater_defaultVS 11
        if(park_vs==9u||park_vs==16u){inputs[1]=vec4(world_position,1);inputs[2]=s2_program_fog;inputs[3]=s3_world_four(m3.w,material,88);for(int i=4;i<7;++i)inputs[i]=vec4(0);
            if(park_vs==16u)inputs[4].x=uintBitsToFloat(s3_world_word(m3.w,material,20));}
        if(park_vs==10u){inputs[1]=s2_program_fog;inputs[2]=s3_world_four(m3.w,material,88);for(int i=3;i<7;++i)inputs[i]=vec4(0);}
        // ==== skate 1 programs ==== (research/SHADER_LEAN.md 19) Skate 1's VS outputs, from its source (in_out_descriptors.h):
        // 20 = vtx_uv_lm_pos: TEXCOORD0 (uv, lightmap uv), TEXCOORD1 the world position, TEXCOORD2 Fog = (world y, length(view
        // position.xz)). HOST: the fog distance is the distance to the camera (the view's xz length needs the camera's up axis).
        if(park_vs==20u){inputs[1]=vec4(world_position,1);inputs[2]=vec4(world_position.y,length(world_position-pc.camera_position.xyz),0,0);for(int i=3;i<7;++i)inputs[i]=vec4(0);}
        // 22 = vtx_tbn_uv_lm: TEXCOORD1 the normal (cross(T, B)), TEXCOORD2 the tangent, TEXCOORD3 the binormal, TEXCOORD4 the world
        // position, TEXCOORD5 Fog
        if(park_vs==22u){inputs[1]=vec4(native_n,0);inputs[2]=vec4(native_t,0);inputs[3]=vec4(native_b,0);inputs[4]=vec4(world_position,1);
            inputs[5]=vec4(world_position.y,length(world_position-pc.camera_position.xyz),0,0);inputs[6]=vec4(0);}
        // 23 = vtx_decal_tbn: TEXCOORD1 the decal uv, TEXCOORD2 N, 3 T, 4 B, 5 the world position, 6 Fog; 24 = vtx_decal: TEXCOORD1 the
        // decal uv, 2 Fog, 3 the world position; 25 = incandescent.vsh (and vtx_uv_lm): TEXCOORD1 Fog
        if(park_vs>=23u&&park_vs<=25u){
            const vec4 s1_fog=vec4(world_position.y,length(world_position-pc.camera_position.xyz),0,0);
            // (vtx_decal2_tbn: DecalUV.zw = the second decal's uv, the mesh's TEXCOORD3: visual_material_flags::decal2_uv)
            const vec4 s1_decal=vec4(decal_uv.x,1.0-decal_uv.y,(m2.w&(4194304u|512u))==4194304u?vec2(decal2_uv.x,1.0-decal2_uv.y):vec2(0));
            for(int i=1;i<8;++i)inputs[i]=vec4(0);
            if(park_vs==23u){inputs[1]=s1_decal;inputs[2]=vec4(native_n,0);inputs[3]=vec4(native_t,0);inputs[4]=vec4(native_b,0);inputs[5]=vec4(world_position,1);inputs[6]=s1_fog;}
            else if(park_vs==24u){inputs[1]=s1_decal;inputs[2]=s1_fog;inputs[3]=vec4(world_position,1);}
            else inputs[1]=s1_fog;
        }
        // 26 = diffusezclip.vsh: TEXCOORD0 the world position, TEXCOORD1 uv + lightmap uv, TEXCOORD2 Fog
        if(park_vs==26u){inputs[1]=inputs[0];inputs[0]=vec4(world_position,1);inputs[2]=vec4(world_position.y,length(world_position-pc.camera_position.xyz),0,0);for(int i=3;i<7;++i)inputs[i]=vec4(0);}
        // 21 = vtx_n_uv_lm_pos: TEXCOORD1 the vertex normal, TEXCOORD2 the world position, TEXCOORD3 Fog
        if(park_vs==21u){inputs[1]=vec4(native_n,0);inputs[2]=vec4(world_position,1);inputs[3]=vec4(world_position.y,length(world_position-pc.camera_position.xyz),0,0);for(int i=4;i<7;++i)inputs[i]=vec4(0);}
        // 11 = baseenvironment_defaultVS: o1 (N, i_macroOverlayUVScale), o2 (T, i_macroOverlayOpacity), o3 (B, i_detailNormalUVScale) as
        // Skate 3's (bank 20 / 22 / 21), o4 position, o5 fog, o6 i_monoLightmap_Dot; 12 = decalenvironment_defaultVS: the same with o5
        // the decal uv (TEXCOORD0.zw), o6 fog, o7 i_monoLightmap_Dot
        // 13 = advertisement / transparentenvironment_defaultVS (one program): o1 the vertex normal, o2 position, o3 fog, o4
        // i_monoLightmap_Dot
        if(park_vs==13u){inputs[1]=vec4(native_n,0);inputs[2]=vec4(world_position,0);inputs[3]=s2_program_fog;inputs[4]=s3_world_four(m3.w,material,88);inputs[5]=vec4(0);inputs[6]=vec4(0);}
        // (11 is decalzbias_defaultVS's too: o1 N, o2 T, o3 B without the scalars, o4 position, o5 fog, o6 i_monoLightmap_Dot)
        // 14 = baseterrain_defaultVS: 11 with o4.w = i_diffuse2UVScale (bank 23)
        // 15 = decalterrain_defaultVS: 12 with o4.w = i_diffuse2UVScale (bank 23)
        // ==== the last Skate 3 effects ==== 17 = Skate 3's transparentenvironment / transparentenvironmentreflective_defaultVS (one
        // listing): o0 (uv, lightmap uv), o1 the vertex normal (TEXCOORD1.zw, z by .y's sign: the district reader's), o2 position, o3 fog
        // (off, as for Skate 3's other world programs)
        if(park_vs==17u){inputs[1]=vec4(native_n,0);inputs[2]=vec4(world_position,0);inputs[3]=vec4(0,0,0,1);for(int i=4;i<7;++i)inputs[i]=vec4(0);}
        if(park_vs==11u||park_vs==12u||park_vs==14u||park_vs==15u){
            inputs[4]=vec4(world_position,(park_vs==14u||park_vs==15u)?uintBitsToFloat(s3_world_word(m3.w,material,23)):0.0);
            if(park_vs!=12u&&park_vs!=15u){inputs[5]=s2_program_fog;inputs[6]=s3_world_four(m3.w,material,88);}
            else{inputs[5]=vec4(decal_uv.x,1.0-decal_uv.y,0,0);inputs[6]=s2_program_fog;inputs[7]=s3_world_four(m3.w,material,88);}
        }
        if(park_vs>=2u&&park_vs<=4u){
            // skate.Park pieces: environmentpark{decal (2), diffuse (3), alphatest (4)}_defaultVS interpolators, RECOVERED from the
            // translated VS listings: decal o0 (uv, projected uv) o1 N o2 T o3 (B, i_detailNormalUVScale) o4 (position, i_embeddedDecal)
            // o5 decal uv o6 fog o7 i_tint_colour; diffuse o0 (uv, projected uv) o1 N o2 T o3 B o4 (position, 1) o5 fog o6 i_tint_colour;
            // alphatest o0 uv o1 N o2 T o3 B o4 (position, 1) o5 fog o6 (0, i_detailNormalUVScale, 0, 0) o7 i_tint_colour (its PS
            // projects the lightmap itself); the DMOs' dynamicobject_defaultVS is the alphatest one without o7 (layout 4, the DMO
            // programs do not read o7). The projected uv is the VS's dp4 of g_skateparkProjectedTransform (bank 64..71) with
            // (position, 1): affine, so evaluated here per fragment. Fog off (0, 0, 0, 1) as for the world programs. HOST: N/T/B are
            // the converted object's frame (map.vert bridge), not the VS's part-matrix rotation of the original streams.
            const vec4 P=vec4(world_position,1);
            const vec2 projected=vec2(dot(s3_world_four(m3.w,material,64),P),dot(s3_world_four(m3.w,material,68),P));
            vec4 tint=s3_world_four(m3.w,material,84);
            // HOST: a live skate.Park piece (park palette material, tint sentinel -1) carries its block A tint in the vertex
            // (native_uv2 = (r8 + 256 g8, b8); DebugViewer::park_tint_uv). The value is the same i_tint_colour (r, g, b, 1).
            if(tint.x<0.0){const float rg=floor(native_uv2.x+0.5);tint=vec4(mod(rg,256.0)/255.0,floor(rg/256.0)/255.0,mod(floor(native_uv2.y+0.5),256.0)/255.0,1.0);}
            const float detail=uintBitsToFloat(s3_world_word(m3.w,material,21));
            inputs[0]=vec4(uv.x,1.0-uv.y,park_vs==4u?vec2(0):projected);
            inputs[1]=vec4(native_n,0);inputs[2]=vec4(native_t,0);inputs[3]=vec4(native_b,park_vs==2u?detail:0.0);
            inputs[4]=vec4(world_position,park_vs==2u?uintBitsToFloat(s3_world_word(m3.w,material,23)):1.0);
            if(park_vs==2u){inputs[5]=vec4(decal_uv.x,1.0-decal_uv.y,0,0);inputs[6]=vec4(0,0,0,1);inputs[7]=tint;}
            else if(park_vs==3u){inputs[5]=vec4(0,0,0,1);inputs[6]=tint;}
            else{inputs[5]=vec4(0,0,0,1);inputs[6]=vec4(0,detail,0,0);inputs[7]=tint;}
        }
        // skate.Park item techniques (0x82869008 / 0x827C1188): the program the effect's SetTechnique binds for the item's
        // technique (RECOVERED bindings, loader 82CF89C0): the park effects' environmentpark*_foregroundPS for 3 / 4 (no CSM, no
        // projected lightmap); the DMO effects' *_highlightPS (1, i_params[1] added in the program) and *_foregroundPS (3 / 4).
        const uint material_program=dmo_program!=0u?dmo_program:s3_world_word(m3.w,material,24);
        const uint program=park_technique!=0u?s3_world_technique_program(material_program,park_technique):material_program;
        park_highlight_in_program=park_technique==1u&&program!=material_program;
        dmo_ghost_program=dmo_ghost&&program!=material_program; // dynamicobject_ghostPS (5 -> 83084A30); alphatest: none (I: keeps `default`)
        vec4 result=performance_world?s3_performance_world_program(program,m3.w,material,inputs):s3_native_world_program(s3_only_program!=0u?s3_only_program:program,m3.w,material,inputs);
        // ==== skate 2 programs ==== PROVISIONAL (HOST): x 1.41 on their output. Skate 2's exposure (its PostFX auto exposure,
        // research/SKATE2_WORLD.md 3b) is not run; San Vanelona was set up by eye on the stand-in paths, whose tone_out carries Skate 3's
        // postfx gain once more than a program's output does (x 1.41 there and again in bloom.frag). The same gain here, so Skate 2's
        // programs sit with the materials still on those paths, until its exposure is ported (then both go).
        // With Skate 2's exposure (skate2_environment[4].y: its tone on those paths, no gain there) the programs' output is the game's.
        if(!performance_world&&park_vs>=9u&&park_vs<=16u&&s3_frame.skate2_environment[4].y==0.0)result.rgb=clamp(result.rgb*1.41,0.0,1.0);
        // ==== skate 1 programs ==== Skate 1 writes display values with no further gain (PS_Fog_Bloom_Tone: fog, then exposure.x; its
        // post is a lens warp and a vignette): the division takes back the 1.41 bloom.frag puts on every frame, as its stand-in
        // path and its sky do.
        if(!performance_world&&park_vs>=20u&&park_vs<=29u)result.rgb/=uintBitsToFloat(0x3fb47ae1u);
        lit=result.rgb;native_alpha=result.a;character=true;
    }else
#endif
#ifdef SKATE3_NATIVE_CHARACTER
    if(native_character){
        vec4 inputs[16];for(int i=0;i<16;++i)inputs[i]=vec4(0);
        inputs[0]=vec4(uv,native_uv2);inputs[1]=vec4(native_n,0);inputs[2]=vec4(native_t,0);inputs[3]=vec4(native_b,0);
        inputs[4]=vec4(world_position,1);inputs[5]=native_fog;
        // ==== skate 2 world ==== in San Vanelona the fogged programs (map.vert's flag 8) take Skate 2's blended fog, not the bank's
        // (University's location)
        if(s3_frame.skate2_environment[0].w!=0.0&&(m2.w&8u)!=0u)inputs[5]=s2_fog(world_position,pc.camera_position.xyz);
        // A stamped part (bank word 12 = zone slot + 1): the cacstamp vertex programs pass i_customGraphic (c190 / c191) x the
        // second UV as the i_decal coordinate (o0.zw), research/CREATE_A_SKATER.md "Stamps". The live zone map comes from the
        // frame (the set's adjust screens), else the bank's own (words 20..25, the placement it was built with). Outside the
        // stamp the sheet's edge texels repeat (I: a clamped decal sampler).
        const uint stamp_zone=s3_native_word(m3.w,12);
        if(stamp_zone!=0u&&stamp_zone<=5u){
            const uint z=2u*(stamp_zone-1u);
            vec3 r0=s3_frame.cas_graphic[z].xyz,r1=s3_frame.cas_graphic[z+1u].xyz;
            if(s3_frame.cas_graphic[z].w==0.0){
                r0=uintBitsToFloat(uvec3(s3_native_word(m3.w,20),s3_native_word(m3.w,21),s3_native_word(m3.w,22)));
                r1=uintBitsToFloat(uvec3(s3_native_word(m3.w,23),s3_native_word(m3.w,24),s3_native_word(m3.w,25)));
            }
            const vec2 mapped=vec2(dot(r0,vec3(native_uv2,1.0)),dot(r1,vec3(native_uv2,1.0)));
            const vec2 edge=0.5/vec2(textureSize(sampler2D(textures[nonuniformEXT(s3_native_texture(m3.w,4))],samplers[0]),0));
            inputs[0].zw=clamp(mapped,edge,1.0-edge);
            // ==== picture edges ==== a player's picture is clear outside its square at every mip (s3_stamp_texel above)
            s3_host_stamp_outside=s3_native_word(m3.w,13)==1u&&(any(lessThan(mapped,vec2(0.0)))||any(greaterThan(mapped,vec2(1.0))));
        }
        // HOST mod: the Graphics Overhaul's sun (the HDRI's) in place of the bank's authored one (s3_native_constant). ==== skate 2
        // world ==== also Skate 2's own sun (host_sun.w = 1, FrameParams::world_sun): the banks were built with University's.
        if(((s3_frame.host_light.x!=0.0&&s3_frame.host_light.y!=0.0)||s3_frame.host_sun.w!=0.0)&&pc.mode.x==VIEW_LIT){
            s3_host_light_register=s3_native_word(m3.w,16);
            s3_host_light_dir=s3_frame.host_sun.y<0.0?-s3_frame.host_sun.xyz:s3_frame.host_sun.xyz;
        }
        if(s3_host_light_register==0u){const uint sun_register=s3_native_word(m3.w,16);if(sun_register!=0u)dynamic_sun=strip4(m3.w,32+4*int(sun_register-1u)).xyz;}
        { const vec4 whole_tint=unpackUnorm4x8(s3_native_word(m3.w,14)); // ==== hex colours ==== the whole-item tint (s3_diffuse_grad)
          s3_host_diffuse_tint=whole_tint.a>0.5?vec4(whole_tint.rgb,1.0):vec4(1.0); }
        s3_host_tattoos=s3_native_texture(m3.w,15);s3_host_tattoo_colours=s3_native_texture(m3.w,19); // ==== tattoos ==== the others' charts
        s3_host_tattoo_dx=dFdx(native_uv2);s3_host_tattoo_dy=dFdy(native_uv2);
        // SkaterPresEntity / CACPresEntity::Update 0x827823D8: `skatepark` while RenderMan+0x34786 (the world's IsSkatePark, the
        // frame's park_flags.x), else `default` (research/SHADOWS.md 10, RECOVERED); an effect without one keeps its program.
#ifdef SKATE3_NATIVE_LAMP_SPECULAR
        // The native programs keep their diffuse/specular coefficients and exponents. Tint the
        // directional rows only (the strand highlight tint for CAC hair); ambient and rim keep their colour.
        if (s3_frame.host_sun_temperature.w != 0.0 && pc.mode.x == VIEW_LIT) {
            const ivec2 registers = s3_native_lamp_registers(s3_native_word(m3.w, 7));
            if (registers.x >= 1)
                s3_host_sun_colour_registers = registers.y >= 0 ? ivec2(registers.y, -1) : ivec2(registers.x - 1, registers.x);
        }
#endif
        vec4 result=s3_frame.park_flags.x!=0u?s3_native_character_program(s3_native_character_skatepark(s3_native_word(m3.w,7)),m3.w,inputs)
                                             :s3_native_character(m3.w,inputs);
        if(s3_host_tattoo_colours!=0u){ // ==== tattoos ==== the player's pictures among the others: their colours, as for the zone's own below
            const vec4 ink=textureGrad(sampler2D(textures[nonuniformEXT(s3_host_tattoo_colours)],samplers[0]),native_uv2,s3_host_tattoo_dx,s3_host_tattoo_dy);
            const float ink_peak=max(ink.r,max(ink.g,ink.b));
            const float brightness=clamp(max(result.r,max(result.g,result.b)),0.0,1.0);
            if(ink_peak>0.0)result.rgb=mix(result.rgb,(ink.rgb/ink_peak)*brightness,ink.a);
        }
        if(stamp_zone!=0u&&stamp_zone<=5u&&s3_native_word(m3.w,13)==1u&&!s3_host_stamp_outside){
            // Native lighting can clip the decal's channels independently. Keep
            // its visible brightness and restore the imported RGB proportions.
            const vec4 ink=texture(sampler2D(textures[nonuniformEXT(s3_native_texture(m3.w,4))],samplers[0]),inputs[0].zw);
            const float ink_peak=max(ink.r,max(ink.g,ink.b));
            const float brightness=clamp(max(result.r,max(result.g,result.b)),0.0,1.0);
            if(ink_peak>0.0)result.rgb=mix(result.rgb,(ink.rgb/ink_peak)*brightness,ink.a);
        }
        lit=result.rgb;native_alpha=result.a;character=true;
        // Hair's alpha is continuous strand coverage, composited by its two
        // opposite-cull passes. The GLB's inferred MASK cutoff must not clip it.
        if((m2.w & FLAG_HAIR_PASSES)==0u&&m.z==1u&&native_alpha<uintBitsToFloat(m.w))discard;
        // ==== hair depth ==== (HOST, user 2026-12-01: "rewrite the shader so it actually does zdepth checks on hair so they dont overlap")
        // The renderer draws hair three times: this core pass first (pc.mode.w == 2, the char blend pipeline WITH depth write): only the
        // strands' solid part, drawn opaque, so it writes depth; then the two blended passes with a strict depth test, which draw only
        // what lies in front of that (the soft edges, a card in front of another's strands). Without it the blended cards wrote no depth
        // and a card behind painted over the one in front whenever it came later in the mesh.
        if((m2.w & FLAG_HAIR_PASSES)!=0u&&pc.mode.w==2u){
            if(native_alpha<0.7)discard;
            native_alpha=1.0;
        }
        if((m2.w & FLAG_HAIR_PASSES)!=0u&&pc.mode.w==3u){ // ==== performance mode ==== hair in one opaque pass cut at 0.5 (hair_passes)
            if(native_alpha<0.5)discard;
            native_alpha=1.0;
        }
    }else
#endif
    if (pbr_material) {
        // HOST (Custom Cosmetics, assets/custom_cosmetics.hpp): a pack item drawn from its own PBR maps instead of a translated TU3
        // character program: base colour (m.x), tangent-space normal map (m2.y; DirectX green unless the strip says OpenGL), packed
        // occlusion / roughness / metallic (m2.z: R / G / B) and emissive (the strip). Metal / roughness GGX (Smith-Schlick, Schlick
        // Fresnel) under the scene's sun (its cascade shadow) and a sky / ground ambient with a split-sum environment term, in the
        // squared space the game lights in, then the game's exposure and tone chain like the native programs. The tail of main()
        // (sky tint, lamps, neon, fog) treats it as any skater pixel. Light levels are HOST display choices, not retail data.
        const uint pbr_flags = s3_pbr_word(m3.z, 1);
        // ==== hex colours ==== (HOST) the item's whole-item tint: strip word 5 (assets pbr_strip_tint_word: RGBA8, A 255 = on)
        const vec4 pbr_tint = unpackUnorm4x8(s3_pbr_word(m3.z, 5));
        const vec3 pbr_base = pbr_tint.a > 0.5 ? base * pbr_tint.rgb : base;
        vec3 nn = n;
        if ((pbr_flags & 1u) != 0u && m2.y != 0u && dot(pbr_t, pbr_t) > 0.5 && dot(pbr_b, pbr_b) > 0.5) {
            vec3 tn = normal_texel * 2.0 - 1.0;
            if ((pbr_flags & 2u) != 0u) tn.y = -tn.y; // an OpenGL map: green points up the image (-v here)
            const vec3 mapped = pbr_t * tn.x + pbr_b * tn.y + n * tn.z;
            if (dot(mapped, mapped) > 1e-8) nn = normalize(mapped);
        }
        if (!gl_FrontFacing) nn = -nn;
        pbr_normal = nn;
        vec3 sun_dir = s3_frame.host_sun.y < 0.0 ? -s3_frame.host_sun.xyz : s3_frame.host_sun.xyz;
        sun_dir = dot(sun_dir, sun_dir) > 1e-6 ? normalize(sun_dir) : normalize(vec3(0.35, 0.85, 0.40));
        dynamic_sun = sun_dir;
        const vec3 sun_colour = host_source_colour(vec3(1.0, 0.95, 0.86), pc.mode.x == VIEW_LIT ? s3_frame.host_sun_temperature : vec4(0.0)) * 0.55;
        const vec3 sky_light = vec3(0.22, 0.24, 0.28), ground_light = vec3(0.10, 0.09, 0.08);
        const vec3 orm = (pbr_flags & 4u) != 0u && m2.z != 0u ? masks : vec3(1.0, 0.8, 0.0);
        const float occlusion = orm.r, roughness = clamp(orm.g, 0.045, 1.0), metallic = clamp(orm.b, 0.0, 1.0);
        const vec3 albedo_linear = pbr_base * pbr_base;
        const vec3 f0 = mix(vec3(0.04), albedo_linear, metallic);
        const vec3 v = to_camera;
        const float ndv = max(dot(nn, v), 1e-4);
        const float ndl = max(dot(nn, sun_dir), 0.0);
        const vec3 h = normalize(sun_dir + v);
        const float ndh = max(dot(nn, h), 0.0), vdh = max(dot(v, h), 0.0);
        const float a = roughness * roughness, a2 = a * a;
        const float dd = ndh * ndh * (a2 - 1.0) + 1.0;
        const float distribution = a2 / (3.14159265 * dd * dd);
        const float k = (roughness + 1.0) * (roughness + 1.0) / 8.0;
        const float geometry = (ndv / (ndv * (1.0 - k) + k)) * (ndl / (ndl * (1.0 - k) + k));
        const vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - vdh, 5.0);
        const vec3 specular = distribution * geometry * fresnel / max(4.0 * ndv * ndl, 1e-4);
        // the sun's cascade shadow (the static world and the actors in its atlas), offset along the normal against self-shadowing
        const float shadow = s3_frame.flags.x != 0u ? s3_environment_csm(world_position + n * 0.03) : 1.0;
        const vec3 direct = ((1.0 - fresnel) * (1.0 - metallic) * albedo_linear + specular * 3.14159265) * sun_colour * (ndl * shadow);
        // ambient: the sky / ground hemisphere for the diffuse, along the reflection for the specular (Karis' analytic split sum)
        const vec3 reflected_dir = reflect(-v, nn);
        const vec3 ambient_diffuse = mix(ground_light, sky_light, nn.y * 0.5 + 0.5);
        const vec3 ambient_specular = mix(ground_light, sky_light, reflected_dir.y * 0.5 + 0.5);
        const vec4 r = roughness * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
        const float a004 = min(r.x * r.x, exp2(-9.28 * ndv)) * r.x + r.y;
        const vec2 env = vec2(-1.04, 1.04) * a004 + r.zw;
        const vec3 ambient = ((1.0 - metallic) * albedo_linear * ambient_diffuse + (f0 * env.x + env.y) * ambient_specular) * occlusion;
        lit = tone_out((direct + ambient) * exposure * s3_frame.host_exposure.x);
        // emissive: added after the scene's light (end of main()), so a sky or night does not dim it
        const uint emissive_local = s3_pbr_word(m3.z, 2);
        if ((pbr_flags & 8u) != 0u && emissive_local != 0u) {
            const uint emissive_id = m3.z - s3_pbr_word(m3.z, 3) + emissive_local;
            const vec3 e = textureGrad(sampler2D(textures[nonuniformEXT(emissive_id)], samplers[0]), uv, pbr_uv_dx, pbr_uv_dy).rgb;
            pbr_emissive = e * e * uintBitsToFloat(s3_pbr_word(m3.z, 4));
        }
        character = true;
    } else if ((m2.w & FLAG_DYNAMIC_LIT) != 0u && m3.z != 0u) {
        // Port of the existing retail character shading (retail_character_common.wgsl
        // shade_character): native per-material rows, default SH, authored map sun and
        // retail scene exposure 2.5 from the parameter strip. No dynamic shadow term.
        uint id = m3.z;
        vec4 r0 = strip4(id, 0), r1 = strip4(id, 4), r2 = strip4(id, 8), r3 = strip4(id, 12);
        vec4 r5 = strip4(id, 20), r6 = strip4(id, 24), r7 = strip4(id, 28);
        vec4 light = strip4(id, 37);
        if (s3_frame.host_sun_temperature.w != 0.0 && pc.mode.x == VIEW_LIT) {
            r1.rgb *= s3_frame.host_sun_temperature.rgb;
            r2.rgb *= s3_frame.host_sun_temperature.rgb;
        }
        dynamic_sun = light.xyz;
        vec3 vn = m2.y != 0u ? char_n : n;
        if (!gl_FrontFacing) vn = -vn;
        vec3 d = base * base;
        vec3 vd = to_camera;
        float smask = m2.z != 0u ? masks.r : albedo.a;
        vec3 shaded;
        if (strip(id, 36) > 0.0) {
            float ndl = clamp(dot(vn, light.xyz), 0.0, 1.0);
            float fres = pow(1.0 - clamp(dot(vn, vd), 0.0, 1.0), max(r2.w, 1.0));
            vec3 hl = r1.rgb * (clamp(ndl * 0.75 + 0.25, 0.0, 1.0) + r5.w * 0.25) + r6.rgb * fres * clamp(ndl * 1.75 + 0.25, 0.0, 1.0);
            shaded = d * hl * light.w;
        } else {
            vec3 v = vn * r7.y;
            vec3 irr = clamp(strip4(id, 41).rgb + v.x * vec3(strip(id, 44), strip(id, 45), strip(id, 46))
                + v.y * vec3(strip(id, 47), strip(id, 48), strip(id, 49)) + v.z * vec3(strip(id, 50), strip(id, 51), strip(id, 52))
                + v.x * v.z * vec3(strip(id, 53), strip(id, 54), strip(id, 55)) + v.z * v.y * vec3(strip(id, 56), strip(id, 57), strip(id, 58))
                + v.y * v.x * vec3(strip(id, 59), strip(id, 60), strip(id, 61)) + (3.0 * v.z * v.z - 1.0) * vec3(strip(id, 62), strip(id, 63), strip(id, 64))
                + (v.x * v.x - v.y * v.y) * vec3(strip(id, 65), strip(id, 66), strip(id, 67)), 0.0, 1.0);
            float ndl = dot(vn, light.xyz);
            vec3 lit_c = r1.rgb * clamp(ndl, 0.0, 1.0) + irr * r5.w;
            float fb = 1.0 - clamp(dot(vn, vd), 0.0, 1.0);
            float kfres = pow(max(fb, 1e-6), r1.w), rfres = pow(max(fb, 1e-6), r0.z);
            vec3 rd = normalize(light.xyz * vec3(-1.0, 0.2, -1.0) - vd);
            lit_c += clamp(rfres * clamp(dot(vn, rd), 0.0, 1.0), 0.0, 1.0) * r6.rgb;
            vec3 kr = light.xyz - 2.0 * ndl * vn;
            float ks = pow(clamp(dot(vd, -kr), 0.0, 1.0), r2.w) * (ndl >= 0.0 ? 1.0 : 0.0);
            vec3 rr = rd - 2.0 * dot(vn, rd) * vn;
            float rs = pow(clamp(dot(vd, -rr), 0.0, 1.0), r3.w) * rfres;
            vec3 spec = clamp((ks * r2.rgb * kfres + rs * r3.rgb) * smask * smask, 0.0, 1.0);
            shaded = (d * lit_c + spec) * r0.y * light.w;
        }
        lit = tone_out(shaded * exposure * s3_frame.host_exposure.x); // HOST user exposure before the tone chain, as the native programs
        character = true;
    } else if ((m2.w & FLAG_DYNAMIC_LIT) != 0u) {
        // HOST presentation stand-in for the unrecovered Xenos character shader:
        // tangent-space normal map, hemisphere sky/ground ambient, one sun and a
        // roughness-scaled Blinn highlight. Constants are display choices, not retail data.
        vec3 nn = n;
        if (m2.y != 0u && dot(world_tangent.xyz, world_tangent.xyz) > 1e-4) {
            vec3 t = normalize(world_tangent.xyz - nn * dot(nn, world_tangent.xyz));
            vec3 b = cross(nn, t) * (world_tangent.w < 0.0 ? -1.0 : 1.0);
            vec3 tn = normal_texel * 2.0 - 1.0;
            nn = normalize(t * tn.x + b * tn.y + nn * tn.z);
        }
        if (!gl_FrontFacing) nn = -nn;
        const vec3 sun_dir = normalize(vec3(0.35, 0.85, 0.40));
        dynamic_sun = sun_dir;
        const vec3 authored_sun = vec3(1.0, 0.96, 0.88);
        const vec3 sun = (pc.mode.x == VIEW_LIT && s3_frame.host_sun_temperature.w != 0.0
            ? sqrt(host_source_colour(authored_sun * authored_sun, s3_frame.host_sun_temperature))
            : authored_sun) * 0.72;
        vec3 ambient = mix(vec3(0.30, 0.27, 0.22), vec3(0.52, 0.58, 0.68), nn.y * 0.5 + 0.5);
        float ndl = max(dot(nn, sun_dir), 0.0);
        float roughness = m2.z != 0u ? masks.r : 0.75;
        vec3 h = normalize(sun_dir + to_camera);
        float gloss = mix(12.0, 96.0, 1.0 - roughness);
        float spec = pow(max(dot(nn, h), 0.0), gloss) * 0.35 * (1.0 - roughness) * (1.0 - roughness) * ndl;
        lit = (base * (ambient + sun * ndl) + sun * spec) * exposure * s3_frame.host_exposure.y; // gamma-space output: sqrt of the HOST scale
    }
    // ==== performance ==== (research/PERFORMANCE.md section 17) push mode.y bit 31: the world pass draws an alpha pre-pass cluster
    // with depth EQUAL on the depth map_depth.frag wrote for the fragments this test keeps: that pre-pass decided the coverage
    if (!native_character && m.z == 1u && !s3_alpha_by_prepass && (native_world ? native_alpha : albedo.a) < uintBitsToFloat(m.w)) discard;
    // ==== performance mode ==== hair (vk_renderer.cpp hair_passes, pc.mode.w 3): one opaque pass, the strands cut at alpha 0.5
    if (!native_character && pc.mode.w == 3u && albedo.a < 0.5) discard;
    // ==== skate 2 world ==== decalzbias ALPHATEST GREATEREQUAL 16 (on its own program: the alpha it writes, its diffuse's)
    // (not zbiasincandescent: ONE / ONE with no alpha test, HOST family 43; its flag is for map.vert's depth pull alone)
    if ((m2.w & FLAG_SKATE2_DECAL) != 0u && m3.x != 43u && (native_world ? native_alpha : albedo.a) < 16.0 / 255.0) discard;
    // ==== skate 2 programs ==== a blend that writes depth (transparentenvironment ALPHAREF 16, transparentdefaultenvironment 1):
    // its effect's alpha test, so the see-through part of a fence writes no depth (the material's cutoff; world materials only)
    if (!native_character && m.z == 2u && (m2.w & FLAG_BLEND_DEPTH) != 0u && (m2.w & 64u) != 0u && // (64: visual_material_flags::native_world)
        (native_world ? native_alpha : albedo.a) < uintBitsToFloat(m.w)) discard;
    if (look_slot != 0u) {
        // The instance opacity (i_params.x, cLivingWorldPresEntity::Update's distance fade). HOST: a 4x4 ordered dither in
        // the opaque pass instead of the game's transparent technique (no sorting).
        const float opacity = s3_frame.actor_look[3u * look_slot - 1u].x;
        const uvec2 q = uvec2(gl_FragCoord.xy) & 3u;
        const uint bayer[16] = uint[16](0u, 8u, 2u, 10u, 12u, 4u, 14u, 6u, 3u, 11u, 1u, 9u, 15u, 7u, 13u, 5u);
        if (opacity <= (float(bayer[q.y * 4u + q.x]) + 0.5) / 16.0) discard;
    }
    float alpha = (native_character || native_world) ? native_alpha : m.z == 2u ? albedo.a : 1.0;
    if (pc.mode.w == 3u) alpha = 1.0; // ==== performance mode ==== hair: opaque after its cut
    if (dmo_ghost) {
        // `ghost` pass 1 blend 8307DE9C: SrcAlpha / InvSrcAlpha on RGB with alpha test GREATEREQUAL 1 (of 255); pass 0 (8307DE88) writes
        // depth only, untested (renderer: pc.mode.w = 1 in pass 1). HOST: the discard stands for the fixed alpha test. dynamicobject_ghostPS
        // outputs the opacity as alpha (R); a material whose effect has no `ghost` (alphatestdynamicobject, I: keeps its state-0
        // technique) stays opaque after its own cutoff above; the diagnostic path (no native program) takes the opacity (HOST).
        alpha = dmo_ghost_program ? native_alpha : native_world ? 1.0 : dmo_opacity;
        if (pc.mode.w == 1u && alpha < 1.0 / 255.0) discard;
    }
    // ==== the last Skate 3 effects ==== a glass material on its game's own program (transparentenvironment / ..reflective /
    // advertisement: Skate 3's and Skate 2's) is that program's colour and alpha; the hand copy below is for a material without one
    // and for Performance Mode.
    if (glass && !native_world) {
        // Partial family 13/16 response from the existing retail reference:
        // alpha-scaled lightmapped diffuse in squared space, alpha-squared output.
        // Family 13 adds the environment reflection, gated by the specular B mask
        // and lightmap green. Not the complete Xenos shader.
        vec3 linear_light = base * base * lightmap * lightmap * albedo.a;
        if (s3_glass_family(m3.x) && m3.x == 13u && m3.y != 0u && m2.z != 0u) {
            float rl = 0.3 * clamp(4.0 * masks.z - 2.6, 0.0, 1.0);
            float lum = lightmap.g * lightmap.g + rl * (1.0 - lightmap.g * lightmap.g);
            linear_light += cube * lum * masks.z * 1.5;
        }
        lit = sqrt(max(linear_light, vec3(0.0))) * exposure * s3_frame.host_exposure.y; // = sqrt(linear x the HOST user exposure)
        if (m.z == 2u) alpha = albedo.a * albedo.a;
    }
    vec3 colour;
    if (pc.mode.x == VIEW_ALBEDO) colour = albedo.rgb;
    else if (pc.mode.x == VIEW_LIGHTMAP) colour = m.y != 0u ? lightmap : vec3(1.0, 0.0, 1.0);
    else if (pc.mode.x == VIEW_MATERIAL) {
        uint h = hash(material * 0x9e3779b9u);
        colour = vec3(h & 255u, (h >> 8) & 255u, (h >> 16) & 255u) / 255.0;
    } else if (pc.mode.x == VIEW_DECAL)
        colour = has_decal ? mix(vec3(0.15), decal.rgb, decal.a) : vec3(0.15);
    else {
        // World (lightmapped, non-glass): feed the stand-in's result to the game's tone
        // chain in squared space. The exact per-family world constants are not ported,
        // so the input scale is approximate; characters already feed it directly.
        // Performance Mode: with the frame exposure the programs take (their c8.x), the light curve fitted to the programs' output on
        // paused 1440p frames of DownTown and University (research/PERFORMANCE.md 9: percentiles of the light before the tone)
        const vec3 world_light = lit * lit * uintBitsToFloat(pc.extra.z);
        colour = (character || glass || (m2.w & FLAG_DYNAMIC_LIT) != 0u) ? lit
               : tone_out(performance_world ? S3_PERFORMANCE_LIGHT * pow(max(world_light * uintBitsToFloat(pc.extra.y), vec3(0.0)), vec3(S3_PERFORMANCE_CONTRAST))
                                            : world_light);
        // ==== skate 2 world ==== PS_Fog_Bloom_Tone (postfx_functions.fxh:77; the Rust port's fog_bloom_tone): the linear colour x fog.a
        // + fog.rgb, then the exposure and the tone. Every San Vanelona map material on this path (the frame's fog is Skate 2's only there).
        if (s3_frame.skate2_environment[0].w != 0.0 && !character && !glass && (m2.w & FLAG_DYNAMIC_LIT) == 0u && !native_character) {
            const vec4 fog = s2_fog(world_position, pc.camera_position.xyz);
            // HOST mod Dynamic Lighting under a custom sky: lit^2 already carries the sky's live light (night: a few % of the day's),
            // but Skate 2's fog colour is a daylight value, and the sky tint that scales a lightmapped pixel's whole fogged result
            // (fog included) does not run on a dynamic pixel. Added unscaled, the day fog lay over the night-lit walls as a pale
            // blue-grey veil (2026-11-30, user: "the buildings look super pale and washed out"). Scale the fog by the same sky
            // light the tint gives (t^2 + the night fill), divided by host_light_tint^2, which the end of main() multiplies in.
            vec3 fog_light = fog.rgb;
            if (host_dynamic && s3_frame.host_sky.x != 0.0 && s3_frame.host_sky.w > 0.0 && dot(world_normal, world_normal) > 1e-8) {
                vec3 fn = normalize(world_normal);
                if (!gl_FrontFacing) fn = -fn;
                const vec3 t = host_sky_tint(fn);
                const vec3 sky_fill = host_scene_refinements() ? vec3(0.006, 0.009, 0.014) * host_night() : vec3(0.0);
                fog_light *= (t * t + sky_fill) / (host_light_tint * host_light_tint);
            }
            const vec3 xe = (lit * lit * fog.a + fog_light) * uintBitsToFloat(pc.extra.z);
            if (s3_frame.skate2_environment[4].y != 0.0) { // diagnostic (FrameParams::skate2_tone): Skate 2's tonemap + sqrt, no x1.41
                const vec3 t1 = clamp(1.0 - xe, 0.0, 1.0);
                colour = sqrt(max((max(xe * 0.25 + 0.75, vec3(1.0)) - t1 * t1) * 0.5, vec3(0.0)));
            } else colour = tone_out(xe);
        }
    }
    const int season = int(s3_frame.host_glow_params.z);
    if (pc.mode.x == VIEW_LIT && foliage && season > 0) {
        // Keep bark and baked lighting. Recolour the green portion of the
        // native result, before night lighting, so it also appears in mirrors.
        const float lum = dot(colour, vec3(0.2126, 0.7152, 0.0722));
        const float leaf = smoothstep(0.01, 0.21, (colour.g - colour.r) / max(colour.g, 0.035));
        const float green = clamp((colour.g - colour.b) / max(colour.g, 0.035), 0.0, 1.0);
        if (season == 5) {
            // Cherry Blossom: pale-to-mid pink, a smooth per-place shade so neighbouring trees differ, lifted so blossom reads lighter than leaves.
            const float shade = 0.5 + 0.5 * sin(dot(world_position.xz, vec2(0.173, 0.119))) * sin(dot(world_position.xz, vec2(-0.091, 0.157)) + 1.3);
            const vec3 pink = mix(mix(vec3(1.78, 0.74, 1.04), vec3(1.56, 1.10, 1.22), shade), vec3(1.40, 1.16, 1.22), green * 0.3);
            colour = mix(colour, (lum * 1.5 + 0.05) * pink, leaf * 0.9);
        } else {
            const vec3 palette = season == 1 ? vec3(0.93, 1.20, 0.61)
                               : season == 2 ? vec3(0.69, 1.08, 0.57)
                               : season == 3 ? mix(vec3(1.74, 0.64, 0.28), vec3(1.58, 1.02, 0.33), green)
                                             : vec3(0.77, 0.91, 0.94);
            colour = mix(colour, lum * palette, leaf * (season == 3 ? 0.92 : 0.66));
        }
    }
    // ==== skate 2 world ==== Skate 2's sky (effect `sky`, RECOVERED: Rust environment_shading.rs SKY_PS from sky_defaultPS.updb):
    // gradient desaturated by P1.w and tinted by P1.xyz, plus the clouds - 0.5, squared; the sun glow from the sun table's first row at
    // sin(angle to the sun) / P0.x; sqrt(tonemap(x P0.y x exposure)). P0 / P1 = material_sky/default's m_params as WorldPainter's eSky
    // blend writes them (skate2_environment[2..3]); without them Skate 2's material_sky/default (0.75, 1.6, 0, 0) / (1, 1, 1, 1), read
    // 2026-11-18 from its skater.vlt (f483c92d9c0b4131). The sun: Skate 2's g_vLightDir (host_sun.w = 1, FrameParams::world_sun: its sun
    // map at the skater), else the bank's (University's render location).
    // ==== skate 1 world ==== Skate 1's sky (sky.psh, RECOVERED from its shader source): the dome's own picture times a brightness
    // that follows the sun, pow(max(dot(sun, view), 0), p.x) * p.y + p.z with p = sky_bloom_power_multiplier_base. The picture is stored
    // like the world's albedo textures (display space). Skate 1 writes it to the screen with no further gain (PS_Fog_Tone = fog and
    // exposure.x; its postfx.psh is a lens warp and a vignette), but this port's last pass (bloom.frag) multiplies the frame by
    // Skate 3's postfx gain (c254.x = 1.41): without the division below the clouds clipped to white and the blue washed out
    // (2026-11-29: 36 % of the sky's pixels pure white at the Library). Marked by m3.z == 1 (visual_map __skate1_sky).
    if (s3_class_has(S3_CLASS_NO_SKY) && (m2.w & FLAG_SKATE2_SKY) != 0u && m3.z == 1u && pc.mode.x == VIEW_LIT) {
        const vec2 suv = vec2(uv.x, clamp(uv.y, 0.0, 1.0));
        // ==== skate 1 exposure ==== sky.psh ends in PS_Fog_Tone: x exposure.x, the frame's exposure (as its world programs take it)
        // sky.psh's brightness toward the sun: pow(max(dot(sun, view), 0), p.x) x p.y + p.z, p = the `sky` material's
        // sky_bloom_power_multiplier_base = (3, 0.6, 1), read 2026-12-15 from the disc's skater.vlt (district_check
        // --skate1-attrib). The view = the dome's own position; the sun = the frame's (Skate 1's LightPosition), none: 1.
        const float s1_toward = s3_frame.host_sun.w != 0.0 ? max(dot(normalize(s3_frame.host_sun.xyz), normalize(world_position)), 0.0) : 0.0;
        // ==== skate 1 programs ==== (research/SHADER_LEAN.md 25) Skate 1's own sky.psh when the build has it and the dome's row
        // carries its constants (word 31 'S1PG': apply_skate1_programs). sky.vsh: TEXCOORD0 the uv, TEXCOORD1 fog, TEXCOORD2 the
        // dome's own position. The line after it is the hand copy, for a build without Skate 1's programs.
        bool s1_sky_by_program = false;
#ifdef S3_SKATE1_SKY
        if (s3_class_has(S3_NO_SKATE1_PROGRAMS) && m3.w != 0u && s3_world_word(m3.w, material, 31) == 0x53315047u) {
            vec4 sky_inputs[16];
            for (int i = 0; i < 16; ++i) sky_inputs[i] = vec4(0.0);
            sky_inputs[0] = vec4(suv.x, 1.0 - suv.y, 0.0, 0.0);
            sky_inputs[2] = vec4(world_position, 0.0);
            colour = s3_world_skate1_sky_psh(m3.w, material, sky_inputs).rgb / uintBitsToFloat(0x3fb47ae1u);
            s1_sky_by_program = true;
        }
#endif
        if (!s1_sky_by_program)
        colour = texture(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), suv).rgb / uintBitsToFloat(0x3fb47ae1u)
               * (s1_toward * s1_toward * s1_toward * 0.6 + 1.0) * s1_frame_exposure(uintBitsToFloat(pc.extra.z) * uintBitsToFloat(pc.extra.y));
    } else
    if (s3_class_has(S3_CLASS_NO_SKY) && (m2.w & FLAG_SKATE2_SKY) != 0u && pc.mode.x == VIEW_LIT) {
        // the WorldPainter sky blend's m_params (FrameParams::skate2_sky, eSky at the camera, 5 s) when the frame has them
        const bool painted = s3_frame.skate2_environment[4].x != 0.0;
        const vec4 P0 = painted ? s3_frame.skate2_environment[2] : vec4(0.75, 1.6, 0.0, 0.0);
        const vec4 P1 = painted ? s3_frame.skate2_environment[3] : vec4(1.0, 1.0, 1.0, 1.0);
        const vec2 suv = vec2(uv.x, clamp(uv.y, 0.0, 1.0)); // sky.xml: WRAP-U, CLAMP-V
        // ==== skate 2 programs ==== (research/SHADER_LEAN.md 17) Skate 2's own sky_defaultPS when the build has it (generated: the
        // frame's m_params and sun as below), on the sky row's textures (bank 32 / 35 / 37). sky_defaultVS: o0 the uv, o1 the dome's
        // own position. The lines after it are the hand copy, for a build without Skate 2's programs.
        bool sky_by_program = false;
#ifdef S3_SKATE2_SKY
        if (s3_class_has(S3_NO_SKATE2_PROGRAMS) && m3.w != 0u && s3_world_word(m3.w, material, 32) != 0u) {
            vec4 sky_inputs[16];
            for (int i = 0; i < 16; ++i) sky_inputs[i] = vec4(0.0);
            sky_inputs[0] = vec4(suv.x, 1.0 - suv.y, 0.0, 0.0);
            sky_inputs[1] = vec4(world_position, 0.0);
            colour = s3_world_skate2_sky_defaultPS(m3.w, material, sky_inputs).rgb;
            sky_by_program = true;
        }
#endif
        if (!sky_by_program) {
        const vec3 gradient = texture(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), suv).rgb;
        const vec3 detail = m2.x != 0u ? texture(sampler2D(textures[nonuniformEXT(m2.x)], samplers[0]), suv).rgb : vec3(0.5);
        const float grey = dot(vec3(0.3, 0.59, 0.11), gradient);
        vec3 sky = mix(vec3(grey), gradient, P1.w) * P1.xyz + detail - 0.5;
        sky *= sky;
        vec3 sun_dir = vec3(0.0, 1.0, 0.0);
#ifdef SKATE3_NATIVE_WORLD
        if (m3.w != 0u) sun_dir = normalize(s3_world_four(m3.w, material, 8).xyz);
#endif
        if (s3_frame.host_sun.w != 0.0) sun_dir = s3_frame.host_sun.xyz;
        const float dotpl = clamp(dot(normalize(world_position), sun_dir), 0.0, 1.0);
        const float sin_a = sqrt(max(1.0 - dotpl * dotpl, 0.0));
        // the sun table's first row (v = 0; the rows are stored flipped: 1 here), clamped
        vec4 sun = m2.z != 0u ? textureLod(sampler2D(textures[nonuniformEXT(m2.z)], samplers[1]), vec2(sin_a / P0.x, 1.0), 0.0) : vec4(0.0);
        sun.rgb *= sun.rgb;
        const vec3 x = (sky + sun.rgb / clamp(sun.a + 0.01, 0.0, 1.0)) * P0.y * uintBitsToFloat(pc.extra.z);
        const vec3 c1 = clamp(1.0 - x, 0.0, 1.0);
        colour = sqrt(max((max(0.25 * x + 0.75, vec3(1.0)) - c1 * c1) * 0.5, vec3(0.0)));
        }
    }
    // skate.Park item state 1 (`highlight` 0xBD398D6F, environmentpark*_highlightPS): the default program's output plus
    // i_params[1] (`add oC0, r0, c20` after the sqrt), RECOVERED; the w lane (+528.w, never written by 0x82869008) is not added.
    if (park_technique == 1u && !park_highlight_in_program && pc.mode.x == VIEW_LIT) colour += s3_frame.park_highlight.rgb;
    if (world_receiver && (m2.w&128u)==0u && s3_frame.flags.y != 0u && pc.mode.x == VIEW_LIT) colour *= s3_deck_occlusion(world_position);
    // HOST mod Subsurface Skin (host_skin_response): the sun's share goes in here, before the sky tint below, which dims and colours
    // it with the rest of the skater's own shading; the lamps' share after their light, further down. The sun is the retail day's
    // (0.45, the unit of host_dynamic_light) along the direction the skin program was lit from, shadowed by the static world only
    // (the light carried past the terminator is by definition in the skater's own shadow). The skin's colour is its diffuse map;
    // the result is put through the game's tone curve with what the program made (tone_out of the sum of both inputs).
    bool host_skin = false;
    vec3 host_skin_normal = vec3(0.0), host_skin_colour = vec3(0.0);
#ifdef SKATE3_NATIVE_CHARACTER
    if (s3_on(OFF_SKIN) && native_character && s3_frame.host_atmos.y > 0.0 && pc.mode.x == VIEW_LIT && dot(world_normal, world_normal) > 1e-8)
        host_skin = host_skin_program(s3_native_word(m3.w, 7));
    if (host_skin) {
        const vec3 surface = gl_FrontFacing ? n : -n;
        host_skin_normal = m2.y != 0u ? normalize(mix(gl_FrontFacing ? char_n : -char_n, surface, 0.5)) : surface;
        host_skin_colour = albedo.rgb * albedo.rgb * (exposure * uintBitsToFloat(pc.extra.z) * s3_frame.host_atmos.y);
        const vec3 sun = host_source_colour(vec3(1.0, 0.95, 0.86), s3_frame.host_sun_temperature) *
                         (0.45 * host_world_shadow(world_position, surface));
        colour = tone_out(host_tone_in(colour) + host_skin_colour * sun * host_skin_response(host_skin_normal, to_camera, dynamic_sun, 0.0));
    }
#endif
    // Street Lamps outside Dynamic Lighting's own path: their light as a share of the light this pixel's finished shading took as
    // full (host_full_light), for the two formulas below; a dynamic pixel also gets their highlight.
    const uint board_part = (m2.w & FLAG_WATER_SURFACE) != 0u ? 0u : (m2.w >> 28u) & 3u; // water: bit 28 is water_horizon
    vec3 host_lamp_share = vec3(0.0), host_lamp_highlight = vec3(0.0);
    // (and Neon Indicators' light, added to the lamps')
    if ((host_lamps_lit > 0.0 || host_neon_on) && !host_dynamic && !host_emissive_material && (m2.w & 128u) == 0u &&
        dot(world_normal, world_normal) > 1e-8) {
        vec3 hn = normalize(world_normal);
        if (!gl_FrontFacing) hn = -hn;
        if (world_receiver)
            host_lamp_share = ((host_lamps_lit > 0.0 ? host_visible_lamp_light(hn, world_position, host_lamps_lit, true) : vec3(0.0)) +
                               (host_neon_on ? host_neon_light(hn, world_position) : vec3(0.0))) / host_full_light(hn, dynamic_sun, true);
        else {
            // the normal map's detail and the gloss map where this pixel's path sampled them (not a translated world program's)
            const bool detail = !native_world && m2.y != 0u && dot(char_n, char_n) > 0.5;
            // a Custom Cosmetics PBR item: its own mapped normal, and its gloss from its roughness
            const vec3 dn = pbr_material && dot(pbr_normal, pbr_normal) > 0.5 ? pbr_normal : detail && board_part != BOARD_DECK ? (gl_FrontFacing ? char_n : -char_n) : hn;
            const float gloss = pbr_material ? 1.0 - clamp(masks.g, 0.0, 1.0) : m2.z != 0u ? masks.r : 0.3;
            vec4 specular = native_world ? vec4(0.0) : vec4(vec3(2.0 * gloss * gloss), 28.0);
            bool native_specular = false;
            vec3 spec_normal = dn, strand = vec3(0.0);
#ifdef SKATE3_NATIVE_LAMP_SPECULAR
            if (native_character) {
                native_specular = true;
                specular = vec4(0.0);
                const uint program = s3_native_word(m3.w, 7);
                const ivec2 registers = s3_native_lamp_registers(program);
                if (registers.x >= 0) {
                    const vec4 direct = strip4(m3.w, 32 + 4 * registers.x);
                    const uint normal_map = s3_native_texture(m3.w, 1);
                    if (normal_map != 0u) {
                        const vec2 xy = textureGrad(sampler2D(textures[nonuniformEXT(normal_map)], samplers[0]),
                                                    uv, lamp_uv_dx, lamp_uv_dy).ag * 2.0 - 1.0;
                        const vec3 mapped = native_t * xy.x + native_b * xy.y +
                                            native_n * sqrt(max(1.0 - dot(xy, xy), 0.0));
                        if (dot(mapped, mapped) > 1e-8)
                            spec_normal = normalize(gl_FrontFacing ? mapped : -mapped);
                    }
                    // Use the channels sampled by the native program. CAC cloth and most pros use
                    // diffuse alpha. Skin uses a separate specular texture's red channel. Both masks are squared.
                    const bool has_specular_map = (s3_native_word(m3.w, 10) & (1u << 2)) != 0u;
                    const uint map_id = s3_native_texture(m3.w, has_specular_map ? 2 : 0);
                    const vec4 material_texel = textureGrad(sampler2D(textures[nonuniformEXT(map_id)], samplers[0]),
                                                          uv, lamp_uv_dx, lamp_uv_dy);
                    if (registers.y >= 0) {
                        const vec3 tint = strip4(m3.w, 32 + 4 * registers.y).rgb;
                        specular = vec4(tint * material_texel.rgb * material_texel.rgb, direct.w);
                        strand = normalize(native_t);
                    } else {
                        const float mask = has_specular_map ? material_texel.r : material_texel.a;
                        specular = vec4(max(direct.rgb, vec3(0.0)) * mask * mask, direct.w);
                    }
                    // Ordinary and stamped CAC cloth, including ROPA, use fabric.
                    // Soften the added lamp sheen while preserving the material mask.
                    if (program == 3487750300u || program == 4115354230u ||
                        program == 3035638672u || program == 3800798820u) {
                        specular.rgb *= 0.24;
                        specular.w = min(specular.w, 18.0);
                    } else if (host_skin_program(program)) {
                        specular.rgb *= 0.45;
                        specular.w = min(specular.w, 35.0);
                    }
                }
            }
#endif
            // HOST: only the added lamp sheen is softened. The retail board's
            // sunlight and its diffuse, normal and graphic maps stay in the native program.
            if (board_part == BOARD_DECK) {
                specular = vec4(0.0);
            } else if (board_part == BOARD_WHEEL) {
                spec_normal = normalize(mix(hn, spec_normal, 0.55));
                specular.rgb *= 0.25;
                specular.w = min(specular.w, 30.0);
            } else if (board_part == BOARD_TRUCK) {
                specular.rgb *= 0.55;
                if (host_scene_refinements()) {
                    const float distance_to_eye = distance(world_position, pc.camera_position.xyz);
                    specular.rgb *= 1.0 - 0.70 * smoothstep(5.0, 20.0, distance_to_eye);
                    specular.w = min(specular.w, 44.0);
                }
            }
            vec3 lamp_diffuse = vec3(0.0);
            if (host_lamps_lit > 0.0)
                host_lamp_dynamic(dn, hn, to_camera, world_position, host_lamps_lit, specular, native_specular,
                                  spec_normal, strand, lamp_diffuse, host_lamp_highlight);
            if (host_neon_on) { // Neon Indicators' light, with the same material highlight strength (specular.rgb)
                vec3 neon_diffuse, neon_highlight;
                host_neon_dynamic(dn, hn, to_camera, world_position, neon_diffuse, neon_highlight);
                lamp_diffuse += neon_diffuse;
                host_lamp_highlight += specular.rgb * neon_highlight;
            }
            const float full_light = host_full_light(hn, dynamic_sun, false);
            host_lamp_share = lamp_diffuse / (board_part != 0u ? max(full_light, 0.32) : full_light);
            host_lamp_highlight *= exposure * uintBitsToFloat(pc.extra.z);
        }
    }
    const vec3 deck_base = colour;
    // The existing board-space frame follows flips and carried poses. Treat only
    // the grip-facing surface as matte tape, independent of its world orientation.
    float matte_grip = 0.0;
    vec3 tape = base; // the deck's own colour here
#ifdef SKATE3_NATIVE_CHARACTER
    // ==== griptape ==== the game's board program reads its bank's diffuse map (the picked deck, a painted grip); m.x is the stock board's
    if (native_character && board_part == BOARD_DECK) {
        const uint deck_map = s3_native_texture(m3.w, 0);
        if (deck_map != 0u) tape = textureGrad(sampler2D(textures[nonuniformEXT(deck_map)], samplers[0]), uv, detail_du1, detail_du2).rgb;
    }
#endif
    if (board_part == BOARD_DECK && s3_frame.flags.y != 0u && dot(world_normal, world_normal) > 1e-8 &&
        !host_emissive_material && pc.mode.x == VIEW_LIT &&
        dot(s3_frame.deck_row[1].xyz, s3_frame.deck_row[1].xyz) > 1e-8) {
        const float facing = dot(normalize(world_normal), normalize(s3_frame.deck_row[1].xyz));
        const float pigment = max(tape.r, max(tape.g, tape.b)) - min(tape.r, min(tape.g, tape.b));
        matte_grip = smoothstep(0.30, 0.65, facing) * (1.0 - smoothstep(0.10, 0.25, pigment));
    }
    bool host_lamp_done = false; // the Street Lamps' light went in with the sky tint
    if (s3_on(OFF_SKY) && s3_frame.host_sky.x != 0.0 && pc.mode.x == VIEW_LIT) { // HOST mod: the custom HDRI sky (render/host_sky.hpp)
        if (sky_pixel) {
            // Below the horizon the HDRI is not shown (many skies, the "puresky" ones, have a flat dark band there that read as a hard
            // line): every direction under 1 degree keeps the colour just above the horizon, like haze, so the sky meets the world
            // without a seam.
            vec3 sky_dir = sky_view;
            sky_dir.y = max(sky_dir.y, 0.0175 * length(sky_dir.xz));
            colour = tone_out(host_sky_radiance(sky_dir) * s3_frame.host_sky.z);
            alpha = 1.0;
        } else if (s3_frame.host_sky.w > 0.0 && !host_dynamic && !host_emissive_material && dot(world_normal, world_normal) > 1e-8) {
            vec3 hn = normalize(world_normal);
            if (!gl_FrontFacing) hn = -hn;
            const vec3 t = host_sky_tint(hn);
            // Street Lamps add to the sky's light (t is the square root of its linear scale; 0.6 = the retail day's sun + sky).
            // A dynamic pixel (the skater, actors, props) takes the scale before the game's tone curve, as the world's live light
            // goes in: its program's result is a tone-mapped picture of full daylight, bright and pale, and scaling that picture
            // down for the night left skin a flat grey-brown (the curve's shoulder had already squeezed lit against shaded and
            // washed the colour out). Scaled in the curve's input, a dark skater keeps the contrast and colour a dark scene has.
            const vec3 sky_fill = host_scene_refinements() ? vec3(0.006, 0.009, 0.014) * host_night() : vec3(0.0);
            if (world_receiver) colour *= sqrt(t * t + sky_fill + host_lamp_share);
            // At night the skater also takes more of the sky's light than the world does (x 2.5 at full night, HOST display choice):
            // at a spawn point 20 m from the nearest lamp the moonlight is all that shapes him, and at the world's level he was a
            // dark figure on a dark street (the lamps-off test showed good form, too dark to read). Films light actors at night
            // the same way.
            else if (board_part == BOARD_DECK) {
                const vec3 sky_energy = t * t;
                const float neutral = dot(sky_energy, vec3(0.2126, 0.7152, 0.0722));
                // the deck takes the lamps' warm light like the rest of the skater (it was left out, so under a warm lamp the
                // board kept only the night sky's blue)
                colour = tone_out(host_tone_in(colour) * (mix(sky_energy, vec3(neutral), matte_grip) + host_lamp_share));
            }
            else colour = tone_out(host_tone_in(colour) * (t * t * mix(1.0, 2.5, host_night()) + host_lamp_share));
            host_lamp_done = true;
        }
    }
    // Street Lamps where the sky tint above did not run (no custom sky, or Sky Lighting off), outside Dynamic Lighting
    if ((host_lamps_lit > 0.0 || host_neon_on) && !host_lamp_done) {
        if (world_receiver) colour *= sqrt(1.0 + host_lamp_share);
        else colour = tone_out(host_tone_in(colour) * (1.0 + host_lamp_share));
    }
    // PROVISIONAL CE: lift the printed wood with a uniform diffuse gain.
    // Per-channel boosts through the tone curve push saturated ink towards white.
    if (!world_receiver && board_part == BOARD_DECK) {
        const float lamp_energy = dot(host_lamp_share, vec3(0.2126, 0.7152, 0.0722));
        // the lamps' own light now reaches the deck above, so this neutral lift stays small
        const float gain = mix(0.20, 0.10, matte_grip) * sqrt(lamp_energy / (1.0 + lamp_energy));
        const float peak = max(colour.r, max(colour.g, colour.b));
        const float base_peak = max(deck_base.r, max(deck_base.g, deck_base.b));
        const float headroom = max(0.88 - peak, 0.0);
        // Use the original print's brightness so a nearby lamp can still
        // reveal the artwork when the night sky contributes almost nothing.
        const vec3 ink = peak > 1e-5 ? colour * (base_peak / peak) : deck_base;
        colour += ink * (gain * headroom);
        // neutral tape shows no more blue than red or green; blue tape keeps its own share of it
        const float neutral_blue = max(colour.r, colour.g) * max(1.0, (tape.b - 0.06) / max(max(tape.r, tape.g), 0.02));
        colour.b = mix(colour.b, min(colour.b, neutral_blue), matte_grip);
    }
    if (dot(host_lamp_highlight, vec3(1.0)) > 0.0)
        colour = tone_out(host_tone_in(colour) + host_lamp_highlight);
    // Subsurface Skin: the street lamps' share (the sun's went in above)
    if (host_skin && host_lamps_lit > 0.0)
        colour = tone_out(host_tone_in(colour) + host_skin_colour * host_skin_lamps(host_skin_normal, to_camera, world_position, host_lamps_lit));
    if (host_dynamic) colour *= host_light_tint;
    if (dot(host_detail_spec, vec3(1.0)) > 0.0) // Surface Detail: the sun's highlight, through the game's tone curve
        colour = tone_out(host_tone_in(colour) + host_detail_spec * (exposure * uintBitsToFloat(pc.extra.z)));
    // The lamp-head glow approximates the emitter on static geometry. Moving
    // meshes receive the lamp's shaded light, without becoming part of the bulb.
    if (world_receiver && host_lamps_on > 0.0 && (m2.w & 128u) == 0u && !host_emissive_material) {
        vec3 hn = dot(world_normal, world_normal) > 1e-8 ? normalize(world_normal) : vec3(0.0);
        if (!gl_FrontFacing) hn = -hn;
        vec3 glow_colour;
        const float glow = host_lamp_glow(hn, world_position, host_lamps_on, glow_colour);
        colour = mix(colour, glow_colour, glow);
    }
    if (pc.mode.x == VIEW_LIT && sky_pixel) {
        // HOST mod: the void below the horizon. The sky dome under the horizon shows through cracks and seams in the ground; it kept the
        // horizon's pale colour (the haze below the horizon), so every crack read as a bright line. It fades to a dark void colour
        // from 2 to 12 degrees below the horizon: a crack seen from above is near black, the horizon itself is unchanged.
        const float void_elevation = sky_view.y / max(length(sky_view), 1e-3);
        colour = mix(colour, vec3(0.035, 0.035, 0.04), smoothstep(-0.035, -0.2, void_elevation));
    }
    if (s3_on(OFF_GLOW) && pc.mode.x == VIEW_LIT && s3_frame.host_glow_params.x > 0.0 && !host_emissive_material) // custom maps: the emissive objects' glow
        colour += host_emissive_halo(world_position, host_lamps_on);
    if (s3_on(OFF_GLOW) && pc.mode.x == VIEW_LIT && s3_frame.host_glow_params.y > 0.0 && (m2.w & 128u) == 0u &&
        dot(world_normal,world_normal) > 1e-8) {
        const vec3 normal = normalize(gl_FrontFacing ? world_normal : -world_normal);
        const vec3 light = host_sign_light(world_position,normal,world_receiver);
        if (dot(light,light) > 1e-8) {
            const vec3 reflectance = world_receiver ? mix(base*base,base,.8)*2.0 : base*base;
            colour = tone_out(host_tone_in(colour) + light * reflectance);
        }
    }
    if (s3_on(OFF_PAINT_GLOW) && pc.mode.x == VIEW_LIT && s3_frame.flags.w != 0u && !native_character && (m2.w & (128u | 16384u)) == 0u) {
        // The material reached this point as a visible fragment. A transparent decal over
        // opaque backing must not zero out an authored stroke on that backing.
        const bool on_decal = (m2.w & 2u) != 0u && m2.x != 0u;
        const uint source_id = on_decal ? m2.x : m.x;
        const vec2 coords = on_decal ? decal_uv : uv;
        const bool clamp_uv = on_decal && (m2.w & 1u) != 0u;
        const vec2 gx = on_decal ? dFdx(decal_uv) : dFdx(uv);
        const vec2 gy = on_decal ? dFdy(decal_uv) : dFdy(uv);
        colour = apply_painted_glow(colour, source_id, coords, gx, gy, clamp_uv);
    }
#ifdef SKATE3_NATIVE_WORLD
    if (s3_on(OFF_WATER_PLANES) && water_surface && pc.mode.x == VIEW_LIT && pc.camera_position.w == 0.0 && s3_frame.host_reflect.w > 0.0) {
        const vec3 water_normal = dot(world_normal,world_normal) > 1e-8 ? normalize(world_normal) : vec3(0.0,1.0,0.0);
        const vec3 surface = water_normal.y < 0.0 ? -water_normal : water_normal;
        if ((m2.w & FLAG_WATER_OCEAN) != 0u && s3_on(OFF_OCEAN) && (s3_frame.host_water.x & 1u) != 0u) colour = host_ocean_colour(colour, to_camera, dynamic_sun, (m2.w & FLAG_WATER_HORIZON) != 0u, alpha);
        else colour = host_water_colour(colour, surface, to_camera, dynamic_sun, m3.x == 30u,
                                        (m2.w & FLAG_WATER_HORIZON) != 0u, alpha);
    }
#endif
    // Neon at night (visual_material_flags::host_neon_page, visual_map.cpp): a retail neon page drawn by a lit program. Its tubes (the
    // coloured texels: strong chroma, bright enough) show at their own colour, as the incandescent signs do, whatever the night sky,
    // Dynamic Lighting or the shadows did to them; grey lettering and the black backing stay lit as the world is. HOST display choice.
    if (pc.mode.x == VIEW_LIT && (m2.w & FLAG_COLORIZE) == 0u && (m2.w & FLAG_HOST_NEON_PAGE) != 0u) {
        // the page's own texel (the native world programs never fill `albedo`), with explicit gradients as apply_painted_glow does
        const vec3 page = textureGrad(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), uv, dFdx(uv), dFdy(uv)).rgb;
        const float peak = max(page.r, max(page.g, page.b));
        const float chroma = peak - min(page.r, min(page.g, page.b));
        const float tube = smoothstep(0.18, 0.40, chroma) * smoothstep(0.22, 0.45, peak);
        const vec3 lit_tube = min(page / max(peak, 1e-3) * min(peak * 1.35, 1.0), vec3(1.0)); // the tube's hue, a little brighter
        colour = mix(colour, max(colour, lit_tube), tube);
    }
    // Custom Cosmetics PBR: the item's emissive map, its own light (not dimmed by the sky or the night), before the fog veils it
    if (pbr_material && pc.mode.x == VIEW_LIT && dot(pbr_emissive, vec3(1.0)) > 0.0)
        colour = tone_out(host_tone_in(colour) + pbr_emissive * (exposure * s3_frame.host_exposure.x));
#ifdef SKATE3_NATIVE_WORLD
    // ==== the ocean ==== caustics: the sun the sea throws up onto the undersides, pilings and walls just over it (the overhaul's water)
    if (s3_on(OFF_WATER_PLANES) && s3_on(OFF_CAUSTICS) && (s3_frame.host_water.x & 5u) == 5u && s3_frame.host_ocean.y != 0.0 &&
        s3_frame.host_reflect.w > 0.0 && pc.mode.x == VIEW_LIT && !water_surface &&
        !sky_pixel && dot(world_normal, world_normal) > 1e-8) {
        const float above = world_position.y - (s3_frame.host_ocean.x + s3_frame.host_ocean.w);
        if (above > -0.4 && above < 6.0) {
            vec3 cn = normalize(world_normal);
            if (!gl_FrontFacing) cn = -cn;
            const float facing = 1.0 - smoothstep(0.05, 0.55, cn.y); // undersides and the sides, not what faces up
            const float near = 1.0 - smoothstep(2.0, 7.0, ocean_shore_distance(world_position.xz));
            const float reach = (1.0 - smoothstep(0.6, 6.0, above)) * smoothstep(-0.4, 0.05, above);
            const float strength = facing * near * reach * (1.0 - host_night());
            if (strength > 0.0) {
                const vec2 q = world_position.xz * 0.85 + vec2(world_position.y * 0.55, -world_position.y * 0.35);
                const float c = ocean_caustic(q, s3_frame.water_time.x);
                colour = tone_out(host_tone_in(colour) * (1.0 + c * strength * 3.5 + strength * 0.2));
            }
        }
    }
#endif
    // ==== weather ==== (research/modding/WEATHER.md) the clouds over the sky; on the world (not the skater, the board, the people, the
    // props, water, glass or glow cards): the wet ground with its reflections (the previous frame's picture: host_weather_ssr) and
    // snow lying where the sky is open above it; on everything the lightning's light, and the characters take the overcast's share
    // (their own programs light them by the sun). Before the fog, which veils it all.
    if (s3_on(OFF_WEATHER) && (s3_frame.host_weather.y > 0.0 || s3_frame.host_weather_ground.x > 0.0 || s3_frame.host_weather_ground.y > 0.0 ||
                               s3_frame.host_weather_extra.w > 0.0) &&
        pc.mode.x == VIEW_LIT) {
        // (Skate 1's and Skate 2's sky domes are drawn by their own formulas, not flagged as the sky: map.vert centres them on the eye)
        const bool foreign_sky = s3_class_has(S3_CLASS_NO_SKY) && (m2.w & FLAG_SKATE2_SKY) != 0u;
        if (sky_pixel || foreign_sky) colour = host_weather_clouds(colour, sky_pixel ? sky_view : world_position - pc.camera_position.xyz);
        else {
            vec3 wn = dot(world_normal, world_normal) > 1e-8 ? normalize(world_normal) : vec3(0.0, 1.0, 0.0);
            if (!gl_FrontFacing) wn = -wn;
            bool ground = world_receiver && !glass && !host_emissive_material && m3.x != 41u && m3.x != 42u;
#ifdef SKATE3_NATIVE_WORLD
            ground = ground && !water_surface;
#endif
            const float up = smoothstep(0.35, 0.8, wn.y);
            // (16 taps of the occlusion map: only where something can lie or be wet)
            const float open = ground && (up > 0.0 || s3_frame.host_weather_ground.y > 0.0) ? host_weather_open(world_position) : 0.0;
            // the overcast on a baked pixel: its own light with the sun's share dimmed and the sky's greyed (Dynamic Lighting's live path
            // does this in host_dynamic_light instead). The lightmap gives the parts as host_dynamic_light reads them (open shade 0.12,
            // a sunlit floor 0.45); the pixel is scaled by cloudy / sunny. The snow's light (level, Skate 3's scale whatever the world):
            // the sky's share and half the dimmed sun's, so shaded snow under an overcast stays white. A Skate 1 / 2 lightmap that reads
            // near zero here (Skate 2's light is in its terrain colour) gets a flat overcast instead.
            float level = weather_light;
            if (world_receiver && !host_dynamic && m.y != 0u && !host_emissive_material && s3_frame.host_weather.y > 0.0 &&
                (s3_frame.host_weather_parts.x & 128u) == 0u) {
                const bool foreign = (m2.w & FLAG_SKATE2_LIGHTMAP) != 0u;
                // (a pixel its game's own program drew: the stand-in inputs never decoded its lightmap)
                const vec3 lm = foreign ? (native_world ? host_foreign_lightmap(m.y, m3.z, lightmap_uv) : lightmap)
                                        : textureLod(sampler2D(textures[nonuniformEXT(m.y)], samplers[1]), lightmap_uv, 0.0).rgb;
                const float foreign_scale = foreign ? host_foreign_baked_scale((m3.z & SKATE1_RAMP_BIT) != 0u) : 1.0;
                const float baked = dot(lm * lm, vec3(0.2126, 0.7152, 0.0722)) * foreign_scale;
                vec3 sun = s3_frame.host_sun.xyz;
                if (sun.y < 0.0) sun = -sun;
                const float ndl = max(dot(wn, sun), 0.0);
                const float occlusion = clamp(baked / 0.12, 0.15, 1.0);
                const float shadow = clamp((baked - 0.12) / max(0.33 * ndl, 0.02), 0.0, 1.0);
                const float sunny = 0.45 * ndl * shadow + 0.16 * occlusion;
                const float cloudy = 0.45 * ndl * shadow * s3_frame.host_weather_light.x + 0.16 * occlusion * s3_frame.host_weather_light.y;
                const bool readable = !foreign || baked > 0.04;
                // (an unreadable one: the flat overcast for the overcast's share of the sky's weight, half the sun's scale for a sunny day's)
                const float overcast_share = clamp(s3_frame.host_weather_light.w / 0.85 / max(s3_frame.host_weather.y, 1e-3), 0.0, 1.0);
                const float ratio = readable ? cloudy / max(sunny, 0.02)
                                             : mix(0.5 + 0.5 * s3_frame.host_weather_light.x,
                                                   0.25 * s3_frame.host_weather_light.x + 0.75 * s3_frame.host_weather_light.y * 0.62, overcast_share);
                vec3 lin = host_tone_in(colour) * mix(1.0, ratio, s3_frame.host_weather.y);
                lin = mix(lin, vec3(dot(lin, vec3(0.2126, 0.7152, 0.0722))), 0.3 * s3_frame.host_weather_light.w);
                colour = tone_out(lin);
                // (snow lies where the sky is open above it: the sky's light reaches it nearly whole whatever the lightmap's occlusion,
                // which in Skate 1's lightmaps also carries the surface's own darkness)
                level = readable ? mix(sunny, 0.225 * ndl * shadow * s3_frame.host_weather_light.x + 0.16 * max(occlusion, 0.8) * s3_frame.host_weather_light.y,
                                       s3_frame.host_weather.y)
                                 : 0.28;
            }
            // (a part cover, under a tree's edge or a roof's, stays dry: the rain reaches only what is well open)
            const float shelter = smoothstep(0.35, 0.85, open);
            const float wet = ground ? s3_frame.host_weather_ground.y * shelter : 0.0;
            // After Rain (2026-12-08, user: "it should basically be fully dried up ... have intermittant puddles"): the film of water
            // has dried (wet 0); puddles stay in the high places of the puddle field on flat open ground, as many as its Wetness
            const float pools = ground ? s3_frame.host_weather_extra.w * shelter : 0.0;
            if (s3_on(OFF_WEATHER_WET) && (wet > 0.0 || pools > 0.0) && (s3_frame.host_weather_parts.x & 64u) == 0u) {
                // Water runs off a slope: the steeper it is (tilt 0 flat .. 1 at about 40 degrees) the more it is wet only in patches,
                // runnels stretched down the slope, with no standing water (user, 2026-12-05: "slopes should get spotty rain scale it
                // based on the slop like angle"). Flat ground: soaked evenly, standing water in the low patches of a noise (more of it
                // the wetter it is).
                const float tilt = smoothstep(0.015, 0.25, 1.0 - wn.y);
                float soak = wet;
                if (tilt > 0.0) {
                    vec2 down = wn.xz; // the normal's level part points down the slope
                    down = dot(down, down) > 1e-6 ? normalize(down) : vec2(0.0, 1.0);
                    const vec2 q = vec2(dot(world_position.xz, vec2(-down.y, down.x)) * 2.2, dot(world_position.xz, down) * 0.5);
                    const float runs = 0.75 * wx_fbm(q) + 0.25 * wx_noise(mat2(0.8, 0.6, -0.6, 0.8) * world_position.xz * 6.0);
                    const float spots = smoothstep(0.6 - 0.2 * wet, 0.72 - 0.2 * wet, runs);
                    soak = wet * mix(1.0, 0.15 + 0.85 * spots, tilt);
                }
                const float flat_up = smoothstep(0.975, 0.995, wn.y);
                // the puddle field (render/weather.hpp WeatherSystem::puddle_field has the same numbers, for the spray: keep them in step);
                // read only where it can show (flat_up, After Rain's damp edges from 0.965): ==== weather ==== cost, walls and slopes skip it
                const float field = wn.y > 0.965 && (s3_frame.host_weather_parts.x & 4096u) == 0u ? wx_fbm(world_position.xz * 0.16) + 0.25 * wx_noise(world_position.xz * 1.3) : 0.0;
                float puddle = flat_up * smoothstep(0.64, 0.71, field + 0.22 * (s3_frame.host_weather_ground.y - 1.0) + 0.1 * s3_frame.host_weather_ground.w) * wet;
                if (pools > 0.0) {
                    // After Rain's: where the field passes the Wetness's level (WeatherSystem::puddle_threshold / puddle_at: about 2 % of
                    // flat open ground at Wetness 1, 5 % at 3, 9 % at 5, 20 % at 10), fading in and out below 0.1; round each a damp edge
                    // (wider the wetter), darker and still a film of water next to the puddle (it reflects), matte further out
                    const float amount = clamp(s3_frame.host_weather_extra.w, 0.0, 1.0);
                    const float stands = 0.75 + 0.2 * pow(1.0 - amount, 1.5); // the field's level where water stands
                    const float fade = min(1.0, amount / 0.1) * shelter;
                    puddle = max(puddle, flat_up * smoothstep(stands - 0.015, stands + 0.015, field) * fade);
                    const float margin = 0.05 + 0.05 * amount;
                    soak = max(soak, 0.85 * smoothstep(0.965, 0.99, wn.y) * smoothstep(stands - margin, stands, field) * fade); // (flat ground only, as the puddles: no damp blotches on a bank)
                }
                vec3 lin = host_tone_in(colour);
                lin *= mix(1.0, 0.45, soak * mix(0.4, 1.0, up)) * mix(1.0, 0.45, puddle); // water over the surface: darker, the reflection shows
                // Only a film of water reflects: damp ground (a dry patch's edge, the dry spots on a slope, ground still soaking in or
                // drying) is darker but matte (user, 2026-12-05: "in dry patches the floor is still reflective"). The reflection's
                // strength is film x (Fresnel's share, at most 0.85): where that cannot pass 0.03 (walls, damp spots) none of the
                // reflection is worked out (==== weather ==== cost: the same picture).
                const float film = soak * up * smoothstep(0.35, 0.75, soak);
                if (film * 0.85 > 0.03) {
                    // the reflecting surface: rain rings in the water, a little unevenness on the rest
                    vec3 rn = wn;
                    if ((s3_frame.host_weather_parts.x & 2048u) == 0u) { // (SKATE3_WEATHER_PARTS 2048 leaves these out)
                        if (puddle > 0.0 && s3_frame.host_weather.x >= 2.0) {
                            const vec2 slope = host_rain_ripples(world_position.xz, s3_frame.host_weather.z, 0.6 + 0.8 * s3_frame.host_weather_ground.w) * s3_frame.host_weather_extra.x;
                            rn = normalize(rn - vec3(slope.x, 0.0, slope.y) * puddle);
                        }
                        const vec2 bump = vec2(wx_noise(world_position.xz * 3.1), wx_noise(world_position.xz * 3.1 + 7.7)) - 0.5;
                        rn = normalize(rn + vec3(bump.x, 0.0, bump.y) * (0.035 * (1.0 - puddle)));
                    }
                    vec3 r = reflect(-to_camera, rn);
                    r.y = max(r.y, 0.02);
                    r = normalize(r);
                    const float fresnel = 0.02 + 0.98 * pow(1.0 - clamp(dot(rn, to_camera), 0.0, 1.0), 5.0);
                    // (shinier than water's own Fresnel alone at a skater's viewing angles: the user's wet floor is to read as shiny, a
                    // little less so since 2026-12-05: "make the rain a little less shiny")
                    const float strength = film * mix(0.12 + 0.45 * fresnel, mix(0.32, 0.85, fresnel), puddle);
                    if (strength > 0.03) {
                        float found = 0.0;
                        vec3 seen = vec3(0.0);
                        // (==== reflection source ==== Game Cube Maps, host_weather_parts 65536: no screen trace, the sky alone)
                        if (pc.camera_position.w == 0.0 && (s3_frame.host_weather_parts.x & 65536u) == 0u) {
                            const bool water = puddle > 0.5;
                            seen = host_weather_ssr(world_position + wn * 0.02, r, water ? 0.0 : mix(0.03, 0.0, puddle), water ? 16 : 10, water ? 1.28 : 1.45, found);
                        }
                        // where the ray leaves the picture: the live cube (Live Reflections), else the clouds (not looked up where the
                        // picture has the whole of it)
                        vec3 away = vec3(0.0);
                        if (found < 1.0 && (s3_frame.host_weather_parts.x & 1024u) == 0u) {
                            // ==== baked reflections ==== the world there by the nearest probe (sharp in standing water, softer on the
                            // rest): with Live Reflections the live cube's picture of the point the probe's distances give (this frame's
                            // light, lamps and all, seen from the camera; before, the cube was read along r as if the ground were at the
                            // camera), else the probe's own picture relit. Where the probe saw the sky, or without a probe, as before.
                            // (vk_renderer.cpp write_probe_uniform: SKATE3_WEATHER_PARTS 16384 no probes, 32768 the probe's own picture
                            // with Live Reflections too)
                            bool baked = false;
                            vec4 probe = vec4(0.0);
                            if (pc.camera_position.w == 0.0) {
                                vec3 hit, from_probe;
                                float layer;
                                const float lod = 1.5 * (1.0 - puddle);
                                float cover;
                                baked = host_probe_hit(world_position + wn * 0.02, r, lod, hit, from_probe, layer, cover);
                                probe.a = cover * host_probe_reach(world_position);
                                if (baked && probe.a > 0.0)
                                    probe.rgb = s3_host_live_reflect && s3_frame.host_probe_window.z == 0.0
                                                    ? textureLod(samplerCube(host_reflect_map, samplers[2]), hit - pc.camera_position.xyz, 0.0).rgb
                                                    : host_probe_lit(hit, from_probe, layer, lod);
                            }
                            if (!baked || probe.a < 1.0)
                                away = s3_host_live_reflect ? textureLod(samplerCube(host_reflect_map, samplers[2]), r, 1.0 + 3.0 * (1.0 - puddle)).rgb
                                                            : host_weather_clouds(s3_frame.host_weather_fog.rgb, r);
                            if (baked) away = mix(away, probe.rgb, probe.a);
                        }
                        lin = mix(lin, host_tone_in(mix(away, seen, found)), clamp(strength, 0.0, 1.0));
                    }
                }
                colour = tone_out(lin);
            }
            const float lying = ground ? s3_frame.host_weather_ground.x : 0.0;
            if (s3_on(OFF_WEATHER_SNOW) && lying > 0.0 && up * open > 0.0) {
                // snow: where the sky is open above an upward face, broken up by a noise as it builds (a dusting first) and as it melts
                // (host_snow_cover; specks a few pixels wide only)
                const float near = 1.0 - clamp(length(fwidth(world_position.xz)) * 20.0, 0.0, 1.0);
                float snow = host_snow_cover(world_position.xz, up, open, lying, near);
                // The wheels' tracks and the footprints (vk_renderer: WeatherTracks). Heavy snow lies as a layer (user, 2026-12-05: "with
                // heavy snow have it like be a layer thick ... riding through it your actually cutting the snow"): host_snow_layer.
                // Within 25 m the eye ray is marched through it (parallax: the ground itself stays where it is, for the physics and the
                // picture's depth) against its height field, the layer's top cut by the tracks (host_snow_march): the grooves show their
                // walls, lit by the light's direction and darker toward their floor. Further off, or on thin snow, a track is pressed,
                // greyer snow. What stands in the layer (the wheels, the shoes) is buried in it by the characters' own pixels
                // (host_snow_buries: the same numbers).
                const float eye_distance = length(world_position - pc.camera_position.xyz);
                const float depth = host_snow_layer(snow, open, wn.y, eye_distance);
                // the print texture's mip: this pixel's size over its texels (0.11 m / its width)
                const float print_lod = log2(max(length(fwidth(world_position.xz)), 1e-5) /
                                             (s3_frame.host_weather_print.x / float(textureSize(sampler2D(host_weather_print_map, samplers[3]), 0).x)));
                vec2 seen = world_position.xz; // where on the snow the eye ray lands
                float track = host_snow_cut(seen, print_lod);
                vec3 snow_n = vec3(0.0, 1.0, 0.0);
                if (depth > 0.004 && s3_frame.host_weather_tracks.w > 0.0 && (s3_frame.host_weather_parts.x & 8192u) == 0u) {
                    const vec3 v = (world_position - pc.camera_position.xyz) / max(eye_distance, 1e-3);
                    const float down = max(-dot(v, wn), 0.04);
                    const vec3 top = world_position - v * (depth / down); // where the ray enters the layer
                    const float hit = host_snow_march(top.xz, world_position.xz, depth, print_lod);
                    seen = mix(top.xz, world_position.xz, hit);
                    track = host_snow_cut(seen, print_lod);
                    // the surface's normal there (the height field's slope), and its light: toward the sun under a thin overcast, from
                    // overhead under a thick one; darker down in a groove
                    const float e = 0.006;
                    const float gx = host_snow_cut(seen + vec2(e, 0.0), print_lod) - host_snow_cut(seen - vec2(e, 0.0), print_lod);
                    const float gz = host_snow_cut(seen + vec2(0.0, e), print_lod) - host_snow_cut(seen - vec2(0.0, e), print_lod);
                    snow_n = normalize(vec3(depth * gx / (2.0 * e), 1.0, depth * gz / (2.0 * e)));
                }
                snow *= 1.0 - track * (0.2 + 0.6 * (1.0 - lying));
                if (s3_frame.host_weather_haze.w > 2.5) { // (diagnostic SKATE3_WEATHER_DEBUG=3: the track map red, live green, stripes 4 m apart in x)
                    const vec2 inside = (world_position.xz - s3_frame.host_weather_tracks.xy) * s3_frame.host_weather_tracks.z;
                    colour = vec3(track, s3_frame.host_weather_tracks.w, fract(inside.x * 20.0));
                    snow = 0.0;
                }
                if (snow > 0.0) {
                    // Lit by this pixel's own light (the overcast relight above, or Dynamic Lighting's live light) in Skate 3's scale (a
                    // sunlit floor 0.45) whatever the world's own exposure (Skate 1 / 2 draw at 1, Skate 3 at 2.5): 0.8 x it keeps the
                    // snow below the tone curve's white (the post pass's 1.41 gain on top) so its shading
                    // still shows; the frame and user exposures as the world takes them. A baked pixel also takes the custom sky's tint
                    // and the street lamps as the world receivers do above (colour *= sqrt(t^2 + lamps)); a live one its light's tint.
                    float light = level >= 0.0 ? level : 0.3;
                    if (depth > 0.004) { // the layer's own relief: a groove's walls lit by their facing, its floor in their shade
                        vec3 sun = s3_frame.host_sun.xyz;
                        if (sun.y < 0.0) sun = -sun;
                        const vec3 toward = normalize(mix(normalize(sun + vec3(0.0, 0.05, 0.0)), vec3(0.0, 1.0, 0.0), 0.35 + 0.5 * clamp(s3_frame.host_weather_light.w / 0.85, 0.0, 1.0)));
                        light *= (0.45 + 0.55 * max(dot(snow_n, toward), 0.0)) / (0.45 + 0.55 * max(toward.y, 0.0));
                        light *= 1.0 - 0.3 * track * smoothstep(0.004, 0.03, depth);
                    }
                    // a footprint's floor shows the sole's tread: the lugs' dents a little lighter than the ridges between them
                    // (on the floor only: the walls' rows of tread would read as stripes)
                    if (track > 0.75 && snow_n.y > 0.9)
                        light *= mix(1.0, 0.8 + 0.2 * smoothstep(0.7, 1.0, host_snow_tread(seen, print_lod)), smoothstep(0.75, 0.85, track));
                    const float grain = 0.92 + 0.16 * wx_noise(seen * 2.3);
                    vec3 snow_lin = vec3(0.9, 0.93, 0.98) * (0.8 * grain * light * exposure * exposure * s3_frame.host_exposure.x);
                    if (!host_dynamic) {
                        if (s3_on(OFF_SKY) && s3_frame.host_sky.x != 0.0 && s3_frame.host_sky.w > 0.0) {
                            const vec3 t = host_sky_tint(wn);
                            snow_lin *= t * t + (host_scene_refinements() ? vec3(0.006, 0.009, 0.014) * host_night() : vec3(0.0)) + host_lamp_share;
                        } else snow_lin *= 1.0 + host_lamp_share;
                    }
                    vec3 snow_colour = tone_out(snow_lin);
                    // the surface's darker lines (seams, cracks, edges) show faintly through
                    snow_colour *= 0.86 + 0.14 * smoothstep(0.04, 0.45, dot(colour, vec3(0.2126, 0.7152, 0.0722)));
                    if (host_dynamic) snow_colour *= host_light_tint;
                    snow_colour *= 1.0 - 0.3 * track; // pressed snow in the tracks
                    // glints of the ice crystals, twinkling with the view: faint round points, a share of the snow's own light (so not
                    // bright dots on night snow), only up close (user, 2026-12-05: they looked like too-bright flakes)
                    const vec2 g = (mat2(0.8, 0.6, -0.6, 0.8) * seen) * 45.0;
                    const float pick = step(0.9975, wx_hash(floor(g) + floor(to_camera.xz * 9.0)));
                    const float point = 1.0 - smoothstep(0.12, 0.42, length(fract(g) - 0.5));
                    const float close = 1.0 - clamp(length(fwidth(world_position.xz)) * 25.0, 0.0, 1.0);
                    snow_colour = min(snow_colour * (1.0 + 0.3 * pick * point * close), vec3(1.0));
                    colour = mix(colour, snow_colour, snow);
                }
            }
            // (diagnostic SKATE3_WEATHER_DEBUG: 1 open (green) / under cover (red), upward faces blue; 2 the light level x 2 (grey), red where
            // the baked relight did not run)
            if (s3_frame.host_weather_haze.w > 0.5 && s3_frame.host_weather_haze.w < 2.5)
                colour = s3_frame.host_weather_haze.w < 1.5 ? (ground ? vec3(1.0 - open, open, up) : vec3(0.0, 0.0, 0.3))
                                                           : (level < 0.0 ? vec3(1.0, 0.0, 0.0) : vec3(clamp(level * 2.0, 0.0, 1.0)));
            const float flash = s3_frame.host_weather.w;
            // the characters, props and the world's unlightmapped pieces (trees' own programs) take the overcast as a whole
            const bool own_light = !world_receiver || (m.y == 0u && !host_dynamic && !host_emissive_material);
            const float character_light = own_light ? mix(1.0, s3_frame.host_weather_light.z, s3_frame.host_weather.y) : 1.0;
            if (flash > 0.0 || character_light != 1.0) {
                const float facing = 0.3 + 0.7 * max(dot(wn, s3_frame.host_weather_flash.xyz), 0.0);
                const float lit = flash * 3.2 * facing * (ground ? mix(0.4, 1.0, open) : 1.0);
                colour = tone_out(host_tone_in(colour) * (character_light + lit) + vec3(0.8, 0.85, 1.0) * (0.012 * lit));
            }
        }
    }
    if (s3_on(OFF_ATMOSPHERE) && pc.mode.x == VIEW_LIT) { // HOST mod Atmosphere: light bloom, then fog (the fog veils it)
        const vec3 view = sky_pixel ? sky_view : world_position - pc.camera_position.xyz;
        if (s3_frame.host_atmos.z > 0.0 && host_lamps_on > 0.0)
            colour += host_light_halo(view, host_lamps_on * s3_frame.host_atmos.z, sky_pixel);
        if (!sky_pixel) {
            if (s3_frame.host_atmos.x != 0.0 || host_weather_hazy()) {
                const float fog = host_fog_amount(view);
                if (fog > 0.0) colour = mix(colour, host_fog_colour(view), fog);
            }
        } else if (s3_frame.host_atmos.x != 0.0 || host_weather_hazy()) {
            // The sky dome: drawn around (camera x, skyAnchor, camera z); near the horizon it takes the same haze, so the fogged world
            // and the sky meet without a line.
            const float elevation = view.y / max(length(view), 1e-3);
            const int mode = int(s3_frame.host_atmos.x);
            float most = mode <= 0 ? 0.0 : host_fog_most(mode == 1 ? 0.6 : mode == 2 ? 0.75 : 0.88);
            // ==== weather ==== its haze is thicker, and reaches higher up the sky
            const float weather_most = host_weather_hazy() ? s3_frame.host_weather_haze.y : 0.0;
            // the Graphics Overhaul's denser fog (Fog Density over 1) climbs higher too, so tall fogged buildings meet a hazy sky
            const float denser = s3_frame.host_fog_look.w > 0.0 ? clamp(0.12 * (s3_frame.host_fog_look.x - 1.0), 0.0, 0.3) : 0.0;
            const float band = 1.0 - smoothstep(-0.02, 0.1 + 0.15 * weather_most + denser, elevation);
            colour = mix(colour, host_fog_colour(view), (1.0 - (1.0 - most) * (1.0 - weather_most)) * band);
        }
    }
    // ==== glow cards ==== glare.default / godray.spotlight (HOST families 41 / 42, blended: renderer/src/visual_map.cpp). REFERENCE: the
    // glare adds its diffuse texel (alpha test >= 1 / 255), the godray diffuse^2 x |dot(normal, view)|, both unlit, ONE / ONE, no fog.
    // Drawn ONE / ONE (their own pipeline, after the sorted blend list), so the card's black adds nothing. The glare's camera-facing
    // billboard is not ported: the authored quad is drawn where it stands. Light-independent, so as bright by night.
    if (pc.mode.x == VIEW_LIT && (m3.x == 41u || m3.x == 42u)) {
        const vec4 card = textureGrad(sampler2D(textures[nonuniformEXT(m.x)], samplers[0]), uv, dFdx(uv), dFdy(uv));
        if (m3.x == 41u && card.a < 1.0 / 255.0) discard;
        const vec3 card_normal = dot(world_normal, world_normal) > 1e-12 ? normalize(world_normal) : vec3(0.0, 1.0, 0.0);
        const vec3 card_light = min(m3.x == 41u ? card.rgb
                                               : card.rgb * card.rgb * abs(dot(card_normal, normalize(pc.camera_position.xyz - world_position))),
                                    vec3(1.0));
        const float card_peak = max(card_light.r, max(card_light.g, card_light.b));
        if (card_peak < 1.0 / 255.0) discard;
        // ONE / ONE (vk_renderer.cpp map_blend_add_pipeline draws these triangles last): the light itself, added. The earlier
        // SRC_ALPHA / ONE_MINUS_SRC_ALPHA form (light / peak, peak) dimmed what was behind by the peak: a light shaft over a billboard
        // showed as a grey wedge (user 2026-11-30, "crazy z fighting on some of these bilboards").
        colour = card_light;
        alpha = 0.0;
    }
#ifdef SKATE3_NATIVE_WORLD
    // ==== skate 2 programs ==== glare.xml: ALPHATESTENABLE with ALPHAREF 1 (of 255) under its ONE / ONE blend (a row of Skate 2's
    // own programs whose word 30 is 2: the glare card)
    if (native_world && alpha < 1.0 / 255.0 && s3_world_word(m3.w, material, 31) == 0x53325047u && s3_world_word(m3.w, material, 30) == 2u) discard;
#endif
    // ==== baked reflections ==== the bake's distance view (render/reflection_probes.hpp): knee / (knee + metres), the sky 0
    // (Skate 1's and Skate 2's sky domes are marked FLAG_SKATE2_SKY, not Skate 3's sky bit)
    if (pc.mode.x == VIEW_DISTANCE)
        colour = vec3(sky_pixel || (m2.w & FLAG_SKATE2_SKY) != 0u ? 0.0 : 8.0 / (8.0 + length(world_position - pc.camera_position.xyz)));
    out_colour = vec4(min(colour, vec3(1.0)), alpha);
}
