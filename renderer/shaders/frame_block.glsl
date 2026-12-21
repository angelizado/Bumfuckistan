// SPDX-License-Identifier: GPL-3.0-only
// The frame block (vk_renderer.cpp ShadowUniform, std140; set 1 of the map layout), as map.frag declares it: shared with
// lamp_volume.frag, which reads the same lamps. A field added here goes at the same place in ShadowUniform.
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
    // ==== lamp volume ==== (vk_renderer.cpp fit_lamp_volume, lamp_volume.frag, map.frag host_lamp_volume) the street lamps' light on
    // the world, kept in a volume round the camera: per box (0 the fine one, 1 the wide one) xyz its low corner, w 1 / its cell (m);
    // mask: xy the lamps it holds (host_lamps' bits), z 1 = drawn this frame, w 1 = it holds every lit lamp
    vec4 host_lamp_volume[2];
    uvec4 host_lamp_volume_mask;
    // per row of the lamp grid (z) a bit per cell (x). dense: the cells with enough of those lamps for the volume to pay (a
    // pixel reads it there); filled: those and two rings round them (the cells lamp_volume.frag works out)
    uvec4 host_lamp_dense[8];
    uvec4 host_lamp_filled[8];
    // ==== skater lamps ==== (map.frag host_dynamic_lamps) the skater's bounds (xyz, w the square of their radius; 0: none) and
    // the lamps that can reach them (host_lamps' bits)
    vec4 host_lamp_skater_at;
    uvec4 host_lamp_skater;
    // dynamic receivers (map.frag host_lamp_far): xy the volume's lamps they take from it (all of its lamps but the few that
    // light the skater most, which keep their per-lamp light), z 1 = this frame, w (float bits) how much of those lamps' light
    // they take from it: 1 while many of them reach the skater, eased over frames
    uvec4 host_lamp_far;
} s3_frame;
