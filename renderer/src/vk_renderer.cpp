#include "skate3/render/vk_renderer.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/render/png_writer.hpp"
#include "skate3/render/host_sky.hpp"
#include "skate3/render/game_closing.hpp" // ==== closing ====
#include "skate3/render/host_glow_paint.hpp"
#include "skate3/render/weather.hpp" // ==== weather ====
#include "skate3/render/reflection_probes.hpp" // ==== baked reflections ====
#include "skate3/render/shader_cache_files.hpp" // ==== shader caches ====
#if SKATE3_SEALED_SHADERS
#include "sealed_shaders.hpp" // ==== sealed shaders ====
#endif
#include "skate3/assets/xenos_texture.hpp"
#include <windows.h>
#include <psapi.h>
#include <vulkan/vulkan.h>
#include <algorithm>
#include <array>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <future>
#include <atomic>
#include <functional>
#include <mutex>
#include <span>
#include <thread>
#include <iostream>
#include <sstream>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <optional>
#include <map>
#include <memory>
#include <unordered_map>
#include <deque>
#include <stdexcept>
#include "skate3/render/visibility.hpp"

namespace skate3::render {
namespace {

// ---- HOST diagnostic: draw-call counters for the RENDER_STATS line (research/RENDER_CULL_LOD.md) ----
// Every vkCmdDraw* this file records goes through these (the macros below), so a frame's API calls and the draws they issue
// (an indirect call counts its drawCount) are known without changing any call site. Counted on the recording thread only.
std::uint64_t g_draw_calls = 0, g_draw_items = 0;
void counted_cmd_draw(VkCommandBuffer c, std::uint32_t v, std::uint32_t i, std::uint32_t fv, std::uint32_t fi) {
    ++g_draw_calls; ++g_draw_items; vkCmdDraw(c, v, i, fv, fi);
}
void counted_cmd_draw_indexed(VkCommandBuffer c, std::uint32_t n, std::uint32_t i, std::uint32_t f, std::int32_t v, std::uint32_t fi) {
    ++g_draw_calls; ++g_draw_items; vkCmdDrawIndexed(c, n, i, f, v, fi);
}
void counted_cmd_draw_indexed_indirect(VkCommandBuffer c, VkBuffer b, VkDeviceSize o, std::uint32_t n, std::uint32_t s) {
    ++g_draw_calls; g_draw_items += n; vkCmdDrawIndexedIndirect(c, b, o, n, s);
}
#define vkCmdDraw counted_cmd_draw
#define vkCmdDrawIndexed counted_cmd_draw_indexed
#define vkCmdDrawIndexedIndirect counted_cmd_draw_indexed_indirect

const std::uint32_t collision_vert_spv[] =
#include "collision.vert.spv.inc"
    ;
const std::uint32_t collision_frag_spv[] =
#include "collision.frag.spv.inc"
    ;
const std::uint32_t lines_vert_spv[] =
#include "lines.vert.spv.inc"
    ;
const std::uint32_t lines_frag_spv[] =
#include "lines.frag.spv.inc"
    ;
const std::uint32_t map_vert_spv[] =
#include "map.vert.spv.inc"
    ;
// Map shader variants (renderer/CMakeLists.txt, docs/rendering/WORLD_MATERIALS.md "Map shader variants"): the world pipelines (the
// district, merged skate.Park objects, dropper props) are map_world.vert + map_world.frag (the translated world programs only), the
// character pipelines (skater, board, living-world actors, hair) map.vert + map_character.frag (the character programs only).
const std::uint32_t depth_only_frag_spv[] =
#include "depth_only.frag.spv.inc"
    ;
// ==== performance mode ==== map_world.vert with an invariant position (renderer/CMakeLists.txt worldinvariant)
const std::uint32_t map_worldinvariant_vert_spv[] =
#include "map_worldinvariant.vert.spv.inc"
    ;
const std::uint32_t map_world_vert_spv[] =
#include "map_world.vert.spv.inc"
    ;
#if SKATE3_SEALED_SHADERS
// ==== sealed shaders ==== (sealed_shaders.hpp) the modules that hold translated game programs are not in the exe as they are: each
// of these names converts to its SPIR-V out of the bundle the player's own shaders_final.big opens.
struct SealedSpirv {
    sealed::Module module;
    operator std::span<const std::uint32_t>() const { return sealed_module(module); }
};
constexpr SealedSpirv map_world_frag_spv{sealed::world}, map_character_frag_spv{sealed::character},
    map_worldplain_frag_spv{sealed::world_plain}, map_characterplain_frag_spv{sealed::character_plain}, shadow_post_frag_spv{sealed::shadow_post};
#else
const std::uint32_t map_world_frag_spv[] =
#include "map_world.frag.spv.inc"
    ;
const std::uint32_t map_character_frag_spv[] =
#include "map_character.frag.spv.inc"
    ;
// The same two fragment shaders without the subgroup-vote skip (research/PERFORMANCE.md): for a device whose fragment stage has no
// subgroup vote operations.
const std::uint32_t map_worldplain_frag_spv[] =
#include "map_worldplain.frag.spv.inc"
    ;
const std::uint32_t map_characterplain_frag_spv[] =
#include "map_characterplain.frag.spv.inc"
    ;
#endif
const std::uint32_t ui_vert_spv[] =
#include "ui.vert.spv.inc"
    ;
const std::uint32_t ui_frag_spv[] =
#include "ui.frag.spv.inc"
    ;
const std::uint32_t blur_vert_spv[] =
#include "blur.vert.spv.inc"
    ;
const std::uint32_t bloom_frag_spv[] =
#include "bloom.frag.spv.inc"
    ;
const std::uint32_t paint_emission_frag_spv[] =
#include "paint_emission.frag.spv.inc"
    ;
const std::uint32_t blur_frag_spv[] =
#include "blur.frag.spv.inc"
    ;
const std::uint32_t ribbon_vert_spv[] =
#include "ribbon.vert.spv.inc"
    ;
const std::uint32_t ribbon_frag_spv[] =
#include "ribbon.frag.spv.inc"
    ;
const std::uint32_t particle_frag_spv[] = // retail particles: lionREC_RenderPS + its alpha test (RibbonProgram::particle)
#include "particle.frag.spv.inc"
    ;
const std::uint32_t ribbon_spline_frag_spv[] = // skate.Park location ribbons: spline_defaultPS / spline_darkenPS + the 0x80 mask
#include "ribbon_spline.frag.spv.inc"
    ;
const std::uint32_t ribbon_mark_frag_spv[] = // skate.Park foreground ribbons' stencil-128 (8307DDB8) into the colour mark
#include "ribbon_mark.frag.spv.inc"
    ;
const std::uint32_t ribbon_spline_vert_spv[] = // skate.Park location ribbons: TU3's spline_defaultVS (RibbonBatch::spline_block)
#include "ribbon_spline.vert.spv.inc"
    ;
const std::uint32_t ribbon_tube_vert_spv[] = // HOST Neon Indicators: a location ribbon's curve as a tube (no vertex buffer)
#include "ribbon_tube.vert.spv.inc"
    ;
const std::uint32_t ribbon_tube_frag_spv[] = // HOST Neon Indicators: the tube's neon shading
#include "ribbon_tube.frag.spv.inc"
    ;
const std::uint32_t neon_path_vert_spv[] = // HOST neon paths (render/ui.hpp NeonPath): the CPU-built tube, shaded by ribbon_tube.frag
#include "neon_path.vert.spv.inc"
    ;
const std::uint32_t font_label_vert_spv[] = // skate.Park ribbon labels: 0x82805938's projection + font_FontVS
#include "font_label.vert.spv.inc"
    ;
const std::uint32_t font_label_frag_spv[] = // skate.Park ribbon labels: font_FontPS
#include "font_label.frag.spv.inc"
    ;
const std::uint32_t present_frag_spv[] =
#include "present.frag.spv.inc"
;
const std::uint32_t map_depth_frag_spv[] = // ==== optimize ==== the world's depth pre-pass
#include "map_depth.frag.spv.inc"
;
const std::uint32_t park_mask_frag_spv[] =
#include "park_mask.frag.spv.inc"
;
const std::uint32_t park_edge_frag_spv[] =
#include "park_edge.frag.spv.inc"
    ;
const std::uint32_t blur_masked_frag_spv[] =
#include "blur_masked.frag.spv.inc"
    ;
const std::uint32_t fisheye_frag_spv[] =
#include "fisheye.frag.spv.inc"
    ;
const std::uint32_t replay_fx_frag_spv[] = // ==== replay studio ====
#include "replay_fx.frag.spv.inc"
    ;
const std::uint32_t park_postfx_frag_spv[] =
#include "park_postfx.frag.spv.inc"
    ;
const std::uint32_t park_char_mark_frag_spv[] =
#include "park_char_mark.frag.spv.inc"
    ;
const std::uint32_t ambient_occlusion_frag_spv[] = // HOST: the Skater XL maps' screen-space ambient occlusion
#include "ambient_occlusion.frag.spv.inc"
    ;
const std::uint32_t depth_of_field_frag_spv[] = // HOST: the Graphics Overhaul's depth of field
#include "depth_of_field.frag.spv.inc"
    ;
const std::uint32_t sun_rays_frag_spv[] = // HOST: the Graphics Overhaul's sun rays
#include "sun_rays.frag.spv.inc"
    ;
const std::uint32_t god_rays_frag_spv[] = // HOST: the Graphics Overhaul's god rays
#include "god_rays.frag.spv.inc"
    ;
const std::uint32_t lamp_rays_frag_spv[] = // HOST: its shafts under the street lamps at night
#include "lamp_rays.frag.spv.inc"
    ;
const std::uint32_t shadow_caster_vert_spv[] =
#include "shadow_caster.vert.spv.inc"
    ;
const std::uint32_t shadow_caster_alpha_vert_spv[] = // the alpha-tested casters' `shadow` technique (research/SHADOWS.md 10)
#include "shadow_caster_alpha.vert.spv.inc"
    ;
const std::uint32_t shadow_caster_alpha_frag_spv[] =
#include "shadow_caster_alpha.frag.spv.inc"
    ;
const std::uint32_t shadow_quad_vert_spv[] =
#include "shadow_quad.vert.spv.inc"
    ;
const std::uint32_t shadow_alias_frag_spv[] =
#include "shadow_alias.frag.spv.inc"
    ;
#if !SKATE3_SEALED_SHADERS
const std::uint32_t shadow_post_frag_spv[] =
#include "shadow_post.frag.spv.inc"
    ;
#endif

void check(VkResult r, const char* what) {
    if (r != VK_SUCCESS) {
        char message[256];
        std::snprintf(message, sizeof message, "Vulkan: %s failed (VkResult %d)", what, static_cast<int>(r));
        throw std::runtime_error(message);
    }
}

struct PushConstants {
    float view_projection[16];
    float camera_position[4];
    std::uint32_t mode[4];  // colour, wire, picked triangle, filter kind
    std::uint32_t extra[4]; // filter value
};
static_assert(sizeof(PushConstants) == 112);

constexpr VkVertexInputBindingDescription map_vertex_binding{0,sizeof(assets::SkateVertex),VK_VERTEX_INPUT_RATE_VERTEX};
constexpr VkVertexInputAttributeDescription map_vertex_attributes[] = {
    {0,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(assets::SkateVertex,position)},
    {1,0,VK_FORMAT_R32G32_SFLOAT,offsetof(assets::SkateVertex,uv)},
    {2,0,VK_FORMAT_R32G32_SFLOAT,offsetof(assets::SkateVertex,lightmap_uv)},
    {3,0,VK_FORMAT_R32_UINT,offsetof(assets::SkateVertex,material)},
    {4,0,VK_FORMAT_R32G32_SFLOAT,offsetof(assets::SkateVertex,decal_uv)},
    {5,0,VK_FORMAT_R32G32B32_SFLOAT,offsetof(assets::SkateVertex,normal)},
    {6,0,VK_FORMAT_R8G8B8A8_SNORM,offsetof(assets::SkateVertex,tangent_frame)},
    {12,0,VK_FORMAT_R32_SFLOAT,offsetof(assets::SkateVertex,tangent_frame)},
    // decal_uv's raw bits (an environment.decal2 vertex's packed halves, visual_material_flags::decal2_uv): read as integers so no float
    // path can flush or canonicalize them (a half pair whose v is 0 is a denormal float)
    {13,0,VK_FORMAT_R32G32_UINT,offsetof(assets::SkateVertex,decal_uv)}};

constexpr std::uint32_t frames_in_flight = 2;
constexpr VkFormat depth_format = VK_FORMAT_D32_SFLOAT;

// Skate 3 shadow targets (827F7CA8, research/SHADOWS.md): a 1536x512 D24S8
// cascade atlas of three 512x512 tiles, a k_16_16 512x512 blur tile and the
// k_16_16 1536x512 blurred atlas.
constexpr std::uint32_t shadow_tile = 512, shadow_atlas_width = 3 * shadow_tile;
constexpr VkFormat shadow_blur_format = VK_FORMAT_R16G16_UNORM;
constexpr VkFormat shadow_raw_format = VK_FORMAT_R8G8B8A8_UNORM;
// The frame block's stride (one per frame in flight) and the most it may hold: past Vulkan's guaranteed 16 384 since the Street
// Lamps' colours and temperatures and the neon lights (16 944 bytes; 17 968 with the custom maps' light shapes); every desktop GPU's
// maxUniformBufferRange is 65 536 or more, and the device is checked at start (device_check below).
constexpr VkDeviceSize shadow_uniform_stride = 65536; // ==== optimize ==== room for the 32 x 32 lamp grid (maxUniformBufferRange is checked at device pick)
constexpr VkDeviceSize glow_lookup_bytes = glow_texture_slots * sizeof(std::uint32_t);
constexpr std::size_t runtime_glow_limit = glow_mask_limit + 8;
constexpr std::size_t host_sign_light_limit = 8;
constexpr std::size_t host_max_glows = 16; // map.frag host_glows[16] (a custom map's emissive objects' halos)
constexpr std::size_t host_max_lamps = 64, host_max_lamp_heads = 64;
constexpr int host_lamp_grid_size = 32, host_halo_bands = 32; // map.frag ShadowFrame (==== optimize ==== 32 x 32: fewer lamps per pixel)
constexpr std::uint32_t host_lamp_shadow_tiles = 3;
// HOST Neon Indicators (ribbon_tube.vert kSides / kCap): quads round a tube, rings in each end cap; the tube's radius as a share of
// the ribbon's half width (about the bright middle of its glow strip; the strip's glow stays round it).
constexpr std::uint32_t neon_tube_sides = 16, neon_tube_cap_rings = 4;
constexpr float neon_tube_radius = 0.25f;
// Their light (map.frag host_neon_light): the arrows nearest the camera, each as points along its tube; a point's reach (m), the
// inverse square's softening (m^2) and the light of a whole arrow (linear, x its colour; split between its points). HOST display
// choices.
constexpr std::size_t host_max_neon = 6, host_neon_points_per = 5; // map.frag host_neon_*: 688 bytes, before host_lamp_shapes
constexpr float neon_light_range = 8.f, neon_light_soft = 0.6f, neon_light_strength = 7.5f; // x 2.5 after the user's first look
// The neon paths' tubes (append_neon_path): quads round a tube, rings in each end cap.
constexpr int neon_path_sides = 10, neon_path_cap_rings = 3;
constexpr std::size_t map_extra_sampled_images = 16; // bindings 4..26, excluding samplers and buffers

struct LampShadowFrame {
    std::array<Mat4, host_lamp_shadow_tiles> transforms{};
    std::uint32_t count = 0;
};

// map.frag ShadowFrame (std140).
struct ShadowUniform {
    float csm_row0[3][4];
    float csm_row1[4], csm_row2[4];
    float self_bias[4], blur_bias[4];
    float deck_row[3][4];
    float deck_params[4], deck_colour[4];
    std::uint32_t flags[4];
    float view_light[4];
    float water_pca[7][4],water_time[4];
    float actor_look[3 * max_actor_looks][4]; // FrameParams::actor_looks, identity looks past its end
    float cas_graphic[10][4]; // FrameParams::cas_graphics: per zone (a, b, c, live) and (d, e, f, 0)
    float park_highlight[4];  // FrameParams::park_items.highlight (skate.Park `highlight` technique i_params[1])
    std::uint32_t park_flags[4]; // x: FrameParams::park_items.skatepark (RenderMan+0x34786: the DMOs' `skatepark` technique)
    float world_row[3][4];       // WorldShadow_MatRow[0..2] (fit_world_shadow; zero while the world-shadow pass is off)
    // Park-world set (research/SHADOWS.md 9): CSM_Mat_Row0_Exp[0..1], CSM_Mat_Row1_Exp, CSM_Mat_Row2_Exp (zero while the far set is
    // off), g_CSMExpBias (S+224), g_DynamicShadowColour / g_ExponentialShadowColour / g_SelfShadowColour (S+256 / S+272 / S+288).
    float exp_row0[2][4], exp_row1[4], exp_row2[4];
    float exp_bias[4], dynamic_shadow_colour[4], exp_shadow_colour[4], self_shadow_colour[4];
    float park_projected[2][4]; // g_skateparkProjectedTransform[0..1] (the characters' `skatepark` programs; texture id: park_flags[1])
    // HOST user exposure (FrameParams::user_exposure) for the stand-in paths that do not read the frame exposure push value:
    // x = the linear scale (before a tone chain), y = its square root (paths whose output is already the gamma-space value).
    float host_exposure[4];
    // HOST mod (render/host_sky.hpp): x custom sky on, y its rotation (radians about +y), z its radiance scale (x the user exposure),
    // w sky lighting (0 / 1); host_sky_sh: the sky's irradiance SH (rgb), [0].w = 1 / luminance of the mean irradiance.
    float host_sky[4];
    float host_sky_sh[9][4];
    // HOST mod: x Dynamic Lighting (the world's lightmap off, lit live in map.frag), y the HDRI's sun is used (1 with the world-shadow
    // map drawn, 2 with dynamic shadows off), z the custom sky's median (sky light
    // level); host_sun: toward the sun (FrameParams::world_shadow.sun, normalised).
    float host_light[4];
    float host_sun[4];
    // HOST mod: the custom sky's sun irradiance (rgb, file units) and w its scale without the user exposure (the scene light level).
    float host_sky_sun[4];
    // HOST mod Street Lamps (render/host_sky.hpp, map.frag host_lamp_light): x the lamps in host_lamps, y the mode (0 off, 1 auto,
    // 2 on), z the brightness, w the heads in host_lamp_heads; host_lamps: the lamps nearest the camera (xyz) and w their weight
    // (heads x the distance fade); host_lamp_heads: the nearest heads (xyz) and w their fade (the glow).
    float host_lamp_params[4];
    float host_lamps[host_max_lamps][4];
    float host_lamp_heads[host_max_lamp_heads][4];
    // per host_lamps entry: a spotlight's direction x its size (xyz) and cone cosine (w); a lamp: xyz 0, w = -(1 + its size)
    float host_lamp_dirs[host_max_lamps][4];
    // HOST mod Live Reflections (render/host_sky.hpp): x 1 while the live cube (map binding 15) is complete and in use.
    float host_reflect[4];
    float host_water_planes[4]; // count, then waterline heights in atlas order
    // HOST mod Atmosphere (render/host_sky.hpp): x fog (0 off, 1 light, 2 medium, 3 heavy), y Subsurface Skin (0 off, 1 on), z light bloom strength (0..2).
    float host_atmos[4];
    float host_skater_bounds[4];
    std::uint32_t host_lamp_shadow_indices[4];
    float host_lamp_shadow_near[4];
    float host_lamp_shadow_transform[host_lamp_shadow_tiles][16];
    // HOST (custom maps): the emissive objects' halos nearest the camera (render/host_sky.hpp HostLamps::glows): xyz the centre, w the
    // radius; colours: rgb, w the Emission Strength; params: x how many.
    float host_glows[host_max_glows][4];
    float host_glow_colours[host_max_glows][4];
    float host_glow_params[4];
    float host_lamp_grid[4]; // local origin X/Z, inverse light and head cell sizes
    std::uint32_t host_lamp_cells[host_lamp_grid_size * host_lamp_grid_size][4]; // light bits, then head bits
    float host_halo_screen[4]; // framebuffer pixel to band scale
    std::uint32_t host_halo_masks[host_halo_bands][4]; // horizontal bands in xy, vertical bands in zw
    float host_sun_temperature[4], host_lamp_temperature[4]; // linear RGB, w = enabled
    // Packed RGB9, colour override bit, then two form bits, then (lamps) bit 30 lit day and night, bit 31 lit as a Blender light
    // (HostLampStyle::day / physical). Ranges use half-metre units.
    std::uint32_t host_lamp_colours[host_max_lamps / 4][4], host_head_colours[host_max_lamp_heads / 4][4];
    std::uint32_t host_lamp_ranges[host_max_lamps / 16][4];
    // HOST Neon Indicators' light (map.frag host_neon_light): x the arrows, y a point's reach, z the softening; per arrow its centre
    // (xyz) and the reach of its light from there (w), its colour per point (rgb, linear), and its points along the tube.
    float host_neon_params[4];
    float host_neon_arrows[host_max_neon][4];
    float host_neon_colours[host_max_neon][4];
    float host_neon_points[host_max_neon * host_neon_points_per][4];
    // per host_lamps entry, a custom map's Blender light (HostLampStyle::shape): an area light's half width (xyz) and half height
    // (w); a spot light's Spot Blend (w); zero otherwise (map.frag host_lamp_reach)
    float host_lamp_shapes[host_max_lamps][4];
    // ==== skate 2 world ==== FrameParams::skate2_*: [0] g_FogK1 (w = 1: Skate 2's fog on), [1] g_FogColour, [2] / [3] Skate 2's sky
    // m_params[0] / [1], [4] x = 1: the sky's are set (map.frag s2_fog, the Skate 2 sky).
    float skate2_environment[5][4];
    // ==== the ocean ==== (map.frag host_ocean_colour, the caustics): x the sea level, y 1 with a shore field (binding 19), z its cell
    // size (m); the field's origin X / Z and size X / Z (m).
    float host_ocean[4];
    float host_ocean_field[4];
    // Water settings (HostLighting::water), map.frag host_water.x: 1 the ocean shader, 2 shore foam, 4 caustics, 8 sun glitter,
    // 16 whitecaps, 32 fine waves, 64 crest light
    std::uint32_t host_water[4];
    // ==== weather ==== (render/host_sky.hpp HostWeatherFrame, map.frag host_weather_*; research/modding/WEATHER.md)
    float host_weather[4];        // x what falls (0 nothing, 1 snow, 2 rain, 3 thunderstorm), y the sky's weight 0..1, z its clock (s), w the lightning's flash
    float host_weather_ground[4]; // x snow lying, y wet ground, z 1 = the previous frame's picture and depth are valid (SSR), w intensity
    float host_weather_sky[4];    // the clouds' colour (display space), w their cover
    float host_weather_light[4];  // x the sun's scale, y the sky light's, z the characters' light, w greying of the sky light
    float host_weather_flash[4];  // xyz toward the lightning
    float host_weather_occl[4];   // the occlusion map: origin X / Z, 1 / its size (m), 1 when drawn
    float host_weather_occl_depth[4]; // its top (y), its depth range (m)
    float host_weather_fog[4];    // the fog's colour under the weather (display space), w how much of the fog's colour it replaces
    float host_weather_haze[4];   // the weather's own haze: x reach (m), y most 0..1, z start (m)
    float host_prev_view_projection[16]; // the previous frame's view-projection (map bindings 21 / 22: its picture and depth)
    float host_weather_tracks[4]; // the wheels' tracks (map binding 23, wrapped): the square's origin X / Z, 1 / its size (m), 1 = live
    float host_weather_print[4];  // the shoe print (binding 24): x the width, y the length its texture covers (m), z its depth, w 1 = loaded
    float host_weather_prints[256][4]; // the footprints (the track map's G): centre X / Z, heading (rad about +y from +z), 1 left / -1 right
    float host_weather_extra[4];  // x how much falls (host_weather.y is the sky's weight), y how broken the cloud deck is (0 one deck, 1 scattered), z a sunny sky's saturation, w After Rain's puddles
    float host_snow_ground[4];    // the ground under the player while snow lies (HostWeatherGround): its normal, d (n . x = d)
    float host_snow_reach[4];     // round X / Z, within (m), 1 = known (map.frag host_snow_buries)
    // ==== online ==== (HOST, user 2026-12-09: "other players online dont get AO on there on the floor") the other players' boards'
    // f_Deck_Matrix rows (map.frag s3_deck_occlusion), 3 a board; x of the count: how many
    float host_other_decks[DeckOcclusionParams::kMaxOtherDecks * 3][4];
    std::uint32_t host_other_deck_count[4];
    std::uint32_t host_weather_parts[4]; // SKATE3_WEATHER_PARTS (diagnostic): map.frag's parts left out
    // HOST Graphics Overhaul fog look (render/host_sky.hpp HostLighting::FogLook): x density, y start (m), z brightness, w 1 = not the
    // defaults (0: map.frag runs the fog exactly as before); tint: rgb a hue (display values), w 1 = tinted
    float host_fog_look[4];
    float host_fog_tint[4];
    // ==== baked reflections ==== (render/reflection_probes.hpp; map.frag host_probe_reflection) grid: the nodes' origin X / Z, 1 /
    // their spacing (m), 1 = a pack is loaded; window: the first node (x, z) of the block kept loaded round the camera, z 1 = the
    // probes' own pictures in place of the live cube (diagnostic); slots: per
    // slot (a node's x and z modulo the block's side) the node it holds (x, z), its probe's eye height (world y) and 1 = loaded
    float host_probe_grid[4];
    float host_probe_window[4];
    float host_probe_slots[49][4];
};
static_assert(sizeof(ShadowUniform) <= shadow_uniform_stride);
// ==== weather ==== weather_fall.vert / weather_bolt.vert's block (renderer/shaders/weather.glsl, std140)
struct WeatherUniform {
    float view_projection[16];
    float camera[4], params[4], box[4], occl[4], occl_depth[4], light[4], wind[4], bolt[4];
};
// The block is one descriptor range: the device's maxUniformBufferRange must hold it (checked where the device is picked).
// map.vert declares only g_fAnimationTime (layout(offset = 336) vec4 water_time): keep the two in step.
static_assert(offsetof(ShadowUniform, water_time) == 336);
static_assert(offsetof(ShadowUniform, host_ocean) == 30352); // map.vert reads it at this offset (18064 + 12288: the 32 x 32 lamp grid)

// ==== Edit Skater light ==== (render/host_sky.hpp host_studio_light): the lamps in use and one spotlight over the skater (user,
// 2026-12-02: "it doesnt need to look like skate 3 edit skater aim for like a cool looking spotlight that just shows the player,
// make it follow the lighting temp of the lamps"; the first version, a studio light riding with the camera, lit the whole set).
// `target`: the posed skater's centre and radius (FrameParams::host_studio_target; w = 0: none, then a point 3 m ahead of the camera).
// The spot hangs 4.2 m over him, 1.8 m out toward the camera and 0.6 m to its right, aimed a little below his centre, so his face,
// the front of him and a pool round his feet are lit and he turns under it (LT / RT); the set beyond the cone is left to the sky.
// A Blender-style spot (HostLampStyle::physical, map.frag host_lamp_reach): the inverse square softened by its 0.3 m radius, a cone
// just wider than him with a soft edge (Spot Blend 0.45), no glow of its own. Lit day and night whatever the Street Lamps setting
// (style.day). Its colour is the street lamps' (no custom colour: map.frag lamp_base, the Lamp Temperature setting) and its strength
// follows Lamp Brightness as theirs does. `level`: how lit the scene is without it (map.frag host_sky_level: 1 a day, the retail
// sky; down to 0.02 a night HDRI): Power 500 W at night (his face about 0.5 of the day's full light, the floor round him 0.25), 200 W
// by day.
std::shared_ptr<const HostLamps> with_studio_light(const std::shared_ptr<const HostLamps>& lamps, const Mat4& vp, const Vec3& eye,
                                                   const std::array<float, 4>& target, float level) {
    auto out = lamps ? std::make_shared<HostLamps>(*lamps) : std::make_shared<HostLamps>();
    const auto unit = [](float x, float y, float z) {
        const float len = std::sqrt(x * x + y * y + z * z);
        return len > 1e-6f ? Vec3{x / len, y / len, z / len} : Vec3{};
    };
    const auto row = [&](int r) { // the view's axes from the view-projection's rows (row 0 screen right, row 3 the view direction)
        return unit(vp[static_cast<std::size_t>(r)], vp[static_cast<std::size_t>(4 + r)], vp[static_cast<std::size_t>(8 + r)]);
    };
    const Vec3 right = row(0), forward = row(3);
    const bool aimed = target[3] > 0.f;
    const Vec3 centre = aimed ? Vec3{target[0], target[1], target[2]} : Vec3{eye.x + 3.f * forward.x, eye.y + 3.f * forward.y, eye.z + 3.f * forward.z};
    const float radius = aimed ? target[3] : 1.f;
    Vec3 back = unit(eye.x - centre.x, 0.f, eye.z - centre.z); // level, from him toward the camera
    if (back.x == 0.f && back.z == 0.f) back = unit(-forward.x, 0.f, -forward.z);
    const Vec3 side = unit(right.x, 0.f, right.z);
    constexpr float height = 4.2f, toward = 1.8f, aside = 0.6f, below = 0.35f, size = 0.3f, blend = 0.45f, night = 0.5f, day = 0.2f;
    const Vec3 at{centre.x + toward * back.x + aside * side.x, centre.y + height, centre.z + toward * back.z + aside * side.z};
    const float ax = centre.x - at.x, ay = centre.y - below - at.y, az = centre.z - at.z;
    const float distance = std::sqrt(ax * ax + ay * ay + az * az);
    const Vec3 axis = unit(ax, ay, az);
    HostLampStyle style;
    style.day = true;
    style.physical = true;
    style.cone = std::cos(std::clamp(std::atan((radius + 0.4f) / std::max(distance, 1.f)), 0.2f, 0.45f)); // half angle, 11 .. 26 degrees
    style.shape = {0.f, 0.f, 0.f, blend};
    style.intensity = night + (day - night) * std::clamp(level, 0.f, 1.f); // Power / 1000 (debug_viewer.cpp custom_map_lamp)
    style.range = 16.f;
    out->spot_styles.resize(out->spots.size()); // (runs beside `spots`; empty meant the default style)
    out->spots.push_back({at.x, at.y, at.z, axis.x, axis.y, axis.z, size});
    out->spot_styles.push_back(style);
    return out;
}

std::uint32_t pack_lamp_colour(const HostLampStyle& style) {
    constexpr std::uint32_t has_colour = 1u << 27;
    const auto form = (static_cast<std::uint32_t>(style.form) << 28) | (style.day ? 1u << 30 : 0u) | (style.physical ? 1u << 31 : 0u);
    if (!style.custom_colour) return form;
    const auto channel = [](float value) {
        return static_cast<std::uint32_t>(std::lround(std::clamp(value, 0.f, 1.f) * 511.f));
    };
    return form | has_colour | channel(style.colour[0]) | (channel(style.colour[1]) << 9) | (channel(style.colour[2]) << 18);
}

HostLampForm lamp_form(const ShadowUniform& u, std::size_t i) {
    return static_cast<HostLampForm>((u.host_lamp_colours[i / 4][i % 4] >> 28) & 3u);
}

bool lamp_physical(const ShadowUniform& u, std::size_t i) { return (u.host_lamp_colours[i / 4][i % 4] >> 31) != 0u; }

float lamp_range(const ShadowUniform& u, std::size_t i, bool spot, float size) {
    const auto raw = (u.host_lamp_ranges[i / 16][(i / 4) % 4] >> (8 * (i % 4))) & 255u;
    return raw ? raw * 0.5f : (spot ? 70.f : 30.f) * size;
}

void set_lamp_range(ShadowUniform& u, std::size_t i, float metres) {
    const auto shift = 8 * (i % 4);
    auto& packed = u.host_lamp_ranges[i / 16][(i / 4) % 4];
    const auto half_metres = static_cast<std::uint32_t>(std::lround(std::clamp(metres, 0.f, 127.5f) * 2.f));
    packed = (packed & ~(255u << shift)) | (half_metres << shift);
}

// park_postfx.frag ParkPostFx (std140); FrameParams::park_postfx + the per-frame terms (research/park_editor/remaining.md 6.2.4).
struct ParkPostFxUniform {
    float vfx[17][4];
    float blur_xxx[4], blur_yyy[4], blur_www[4];
    float uber[6][4];
    float taps_mb[9][4], taps_dof[9][4];
    float depth_adapter[4], texel[4], misc[4];
};
constexpr VkDeviceSize park_postfx_uniform_stride = 1024;
static_assert(sizeof(ParkPostFxUniform) <= park_postfx_uniform_stride);

struct ShadowPostPush {
    float uv_scale_offset[4];
    float blur_weights[4];
    float exp_bias[4]; // g_CSMExpBias (c1 of the shadow_*blur_exp_* programs)
    std::uint32_t program, pad[3];
};

struct Buffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkDeviceSize size = 0;
    std::uint32_t count = 0;
};

VKAPI_ATTR VkBool32 VKAPI_CALL debug_callback(VkDebugUtilsMessageSeverityFlagBitsEXT severity,
                                              VkDebugUtilsMessageTypeFlagsEXT,
                                              const VkDebugUtilsMessengerCallbackDataEXT* data, void* user) {
    if (severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT) {
        ++*static_cast<std::uint64_t*>(user);
        std::fprintf(stderr, "[vulkan-validation] %s\n", data->pMessage);
    }
    return VK_FALSE;
}

} // namespace

namespace {
// ==== HOST Neon Indicators ==== (Graphics Overhaul; ribbon_tube.vert / .frag, map.frag host_neon_light)
// One tube per location ribbon with a default (glow) pass: along the parameters its strip covers where the curve moves (1 .. n + 3:
// control points 0..3 are all P0 and the last four all E_n-1; Spline::InitFromSplineHeader), one ring a strip step. The upload (the
// blocks' host_tube) and the frame's light both use it.
struct NeonTube {
    std::uint32_t block = 0;
    float first = 0.f, last = 0.f;
    int rings = 0;
    std::uint32_t texture = 0;
    float normal[3]{};
    float radius = 0.f;
};
std::vector<NeonTube> neon_tube_list(const FrameParams& p, std::size_t texture_count) {
    std::vector<NeonTube> out;
    std::vector<char> done(p.ribbon_splines.size(), 0);
    for (const RibbonBatch& batch : p.ribbon_batches) {
        if (batch.program != RibbonProgram::spline_default || batch.spline_block >= p.ribbon_splines.size() || batch.strip >= 3u ||
            batch.vertex_count < 4 || batch.first_vertex + batch.vertex_count > p.ribbons.size() || done[batch.spline_block])
            continue;
        done[batch.spline_block] = 1;
        const RibbonVertex* v = p.ribbons.data() + batch.first_vertex;
        if (v[0].texture >= texture_count) continue;
        const SplineBlock& b = p.ribbon_splines[batch.spline_block];
        const float step = v[2].position[0] - v[0].position[0];
        const float end = v[batch.vertex_count - 2].position[0] + step; // n + 4: the stream's last pair, one step on
        NeonTube t;
        t.block = batch.spline_block;
        t.first = 1.001f;
        t.last = end - 1.001f;
        if (!(step > 0.f) || !(t.last > t.first + step)) continue;
        t.rings = std::clamp(static_cast<int>(std::ceil((t.last - t.first) / step)) + 1, 2, 4096);
        t.texture = v[0].texture;
        // the cross-section's frame: the shape's thinnest local axis over its control points (n + 7 of them), in world space
        const int count = std::clamp(static_cast<int>(end) + 3, 4, 71);
        float lo[3]{b.cp[0][0], b.cp[0][1], b.cp[0][2]}, hi[3]{lo[0], lo[1], lo[2]};
        for (int i = 1; i < count; ++i)
            for (int a = 0; a < 3; ++a) { lo[a] = std::min(lo[a], b.cp[i][a]); hi[a] = std::max(hi[a], b.cp[i][a]); }
        int thin = 0;
        for (int a = 1; a < 3; ++a) if (hi[a] - lo[a] < hi[thin] - lo[thin]) thin = a;
        float length[3]{};
        for (int a = 0; a < 3; ++a)
            length[a] = std::sqrt(b.mat_world[0][a] * b.mat_world[0][a] + b.mat_world[1][a] * b.mat_world[1][a] + b.mat_world[2][a] * b.mat_world[2][a]);
        const float scale = (length[0] + length[1] + length[2]) / 3.f;
        t.radius = neon_tube_radius * std::abs(b.pos_offset[1][2]) * scale; // pos_offset[1] = (0, 0, the half width)
        if (!(t.radius > 0.f) || !(length[thin] > 1e-6f)) continue;
        for (int r = 0; r < 3; ++r) t.normal[r] = b.mat_world[r][thin] / length[thin];
        out.push_back(t);
    }
    return out;
}
// A point of the ribbon's curve in world space (ribbon_tube.vert's B-spline at parameter x).
std::array<float, 3> neon_curve_point(const SplineBlock& b, float x) {
    const int a0 = std::clamp(static_cast<int>(std::floor(x)), 0, 138);
    const float t = x - static_cast<float>(a0), s = 1.f - t, t2 = t * t, t3 = t2 * t;
    const float w[4]{s * s * s / 6.f, (3.f * t3 - 6.f * t2 + 4.f) / 6.f, (-3.f * t3 + 3.f * t2 + 3.f * t + 1.f) / 6.f, t3 / 6.f};
    float local[4]{};
    for (int i = 0; i < 4; ++i)
        for (int a = 0; a < 4; ++a) local[a] += w[i] * b.cp[a0 + i][a];
    std::array<float, 3> out{};
    for (int r = 0; r < 3; ++r)
        out[r] = local[0] * b.mat_world[r][0] + local[1] * b.mat_world[r][1] + local[2] * b.mat_world[r][2] + local[3] * b.mat_world[r][3];
    return out;
}
float neon_saturation(const std::array<float, 3>& c) {
    const float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]});
    return hi > 0.f ? (hi - lo) / hi : 0.f;
}
// A ribbon texture's colour as ribbon_tube.frag takes it: the most saturated of the rows v = 0.5 / 0.38 / 0.26 (each averaged
// along u, / alpha: premultiplied), at full brightness. Read once when the texture is uploaded.
std::array<float, 3> neon_hue_of(const assets::SkateTexture& texture) {
    std::array<float, 3> hue{0.3f, 0.6f, 1.f};
    const std::size_t w = texture.width, h = texture.height;
    if (!w || !h || texture.rgba.size() < w * h * 4) return hue;
    float best = -1.f;
    for (int k = 0; k < 3; ++k) {
        const std::size_t row = std::min(h - 1, static_cast<std::size_t>((0.5f - 0.12f * static_cast<float>(k)) * static_cast<float>(h)));
        double sum[3]{};
        for (std::size_t x = 0; x < w; ++x) {
            const std::uint8_t* px = texture.rgba.data() + (row * w + x) * 4;
            const double a = std::max(px[3] / 255.0, 1e-3);
            for (int c = 0; c < 3; ++c) sum[c] += px[c] / 255.0 / a;
        }
        const std::array<float, 3> c{static_cast<float>(sum[0] / w), static_cast<float>(sum[1] / w), static_cast<float>(sum[2] / w)};
        const float score = neon_saturation(c) * std::max({c[0], c[1], c[2]});
        if (score > best) { best = score; hue = c; }
    }
    const float top = std::max({hue[0], hue[1], hue[2], 1e-3f});
    for (float& c : hue) c /= top;
    return hue;
}
// ui.frag's blue-theme swap (ribbon_spline.frag indicator_recolour) on the CPU.
std::array<float, 3> neon_recolour(std::array<float, 3> c, const float* picked) {
    const float hi = std::max({c[0], c[1], c[2]}), lo = std::min({c[0], c[1], c[2]}), chroma = hi - lo;
    const float sat = hi > 0.f ? chroma / hi : 0.f;
    float hue = 0.f;
    if (chroma > 0.f) {
        if (hi == c[0]) hue = 60.f * ((c[1] - c[2]) / chroma);
        else if (hi == c[1]) hue = 60.f * ((c[2] - c[0]) / chroma + 2.f);
        else hue = 60.f * ((c[0] - c[1]) / chroma + 4.f);
        if (hue < 0.f) hue += 360.f;
    }
    if (sat >= 0.25f && hue >= 170.f && hue <= 235.f)
        for (int k = 0; k < 3; ++k) c[k] = lo + chroma * picked[k];
    return c;
}
// A neon path's vertex (neon_path.vert): the tube's surface point, its outward normal, (along, fade, radius, intensity), the path's
// own colour (w > 0) and texture.
struct NeonVertex {
    float position[3];
    float normal[3];
    float params[4];
    float colour[4];
    std::uint32_t texture;
};
// The tube round a neon path's centre line: a ring per point (frames carried along by parallel transport, so the tube does not
// twist), round caps at both ends, the radius thinning to 35 % where the path fades out; quads whose two rings are both faded out
// are left out. Triangle list.
void append_neon_path(const NeonPath& path, std::vector<NeonVertex>& out) {
    using V = std::array<float, 3>;
    const std::size_t n = path.points.size();
    if (n < 2 || !(path.radius > 0.f)) return;
    const auto length = [](const V& v) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); };
    const auto dot = [](const V& a, const V& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; };
    std::vector<V> centre(n), tangent(n), normal(n), binormal(n);
    std::vector<float> along(n, 0.f), radius(n), fade(n);
    for (std::size_t i = 0; i < n; ++i) {
        const auto& q = path.points[i];
        centre[i] = {q.position[0], q.position[1], q.position[2]};
        fade[i] = std::clamp(q.fade, 0.f, 1.f);
        radius[i] = path.radius * (0.35f + 0.65f * fade[i]);
        if (i) along[i] = along[i - 1] + length({centre[i][0] - centre[i - 1][0], centre[i][1] - centre[i - 1][1], centre[i][2] - centre[i - 1][2]});
    }
    for (std::size_t i = 0; i < n; ++i) {
        const V& a = centre[i > 0 ? i - 1 : i];
        const V& b = centre[i + 1 < n ? i + 1 : i];
        const V t{b[0] - a[0], b[1] - a[1], b[2] - a[2]};
        const float l = length(t);
        tangent[i] = l > 1e-6f ? V{t[0] / l, t[1] / l, t[2] / l} : i ? tangent[i - 1] : V{0.f, 0.f, 1.f};
    }
    for (std::size_t i = 0; i < n; ++i) {
        const V& t = tangent[i];
        V v = i ? normal[i - 1] : (std::abs(t[1]) < 0.9f ? V{0.f, 1.f, 0.f} : V{1.f, 0.f, 0.f});
        const float k = dot(v, t);
        V w{v[0] - t[0] * k, v[1] - t[1] * k, v[2] - t[2] * k};
        float l = length(w);
        if (l < 1e-6f) { w = i ? normal[i - 1] : V{1.f, 0.f, 0.f}; l = length(w); }
        normal[i] = {w[0] / l, w[1] / l, w[2] / l};
        binormal[i] = {t[1] * normal[i][2] - t[2] * normal[i][1], t[2] * normal[i][0] - t[0] * normal[i][2], t[0] * normal[i][1] - t[1] * normal[i][0]};
    }
    struct Ring { std::size_t i; float cap; }; // cap: -1 .. 1, the end caps' quarter turn over the end (0 = the tube's own ring)
    std::vector<Ring> rings;
    for (int c = neon_path_cap_rings; c >= 1; --c) rings.push_back({0, -static_cast<float>(c) / neon_path_cap_rings});
    for (std::size_t i = 0; i < n; ++i) rings.push_back({i, 0.f});
    for (int c = 1; c <= neon_path_cap_rings; ++c) rings.push_back({n - 1, static_cast<float>(c) / neon_path_cap_rings});
    const auto vertex = [&](const Ring& r, int side) {
        const float angle = 6.2831853f * static_cast<float>(side) / neon_path_sides, turn = 1.5707963f * r.cap;
        const V& t = tangent[r.i];
        NeonVertex v{};
        for (int k = 0; k < 3; ++k) {
            const float ring = std::cos(angle) * normal[r.i][k] + std::sin(angle) * binormal[r.i][k];
            v.normal[k] = std::cos(turn) * ring + std::sin(turn) * t[k];
            v.position[k] = centre[r.i][k] + radius[r.i] * v.normal[k];
        }
        v.params[0] = along[r.i]; v.params[1] = fade[r.i]; v.params[2] = radius[r.i]; v.params[3] = 1.f;
        for (int k = 0; k < 4; ++k) v.colour[k] = path.colour[k];
        v.texture = path.texture;
        out.push_back(v);
    };
    for (std::size_t r = 0; r + 1 < rings.size(); ++r) {
        const Ring& a = rings[r];
        const Ring& b = rings[r + 1];
        if (fade[a.i] <= 0.f && fade[b.i] <= 0.f) continue;
        for (int s = 0; s < neon_path_sides; ++s) {
            vertex(a, s); vertex(b, s); vertex(b, s + 1);
            vertex(a, s); vertex(b, s + 1); vertex(a, s + 1);
        }
    }
}
// A path's own colour is capped against this (the retail indicator blue, near enough) as a HUD colour is against its arrow's.
constexpr std::array<float, 3> neon_reference_hue{0.3f, 0.6f, 1.f};

// The HUD Colours mod's colour for the indicators (render::ui_palette: the glow colour, else the text colour), nullptr = retail.
const float* neon_tint() {
    const auto& palette = ui_palette();
    return palette[7] > 0.f ? palette.data() + 4 : palette[3] > 0.f ? palette.data() : nullptr;
}
} // namespace

struct VulkanRenderer::Impl {
    Options options;
    NativeWindow window;
    std::uint32_t requested_width, requested_height;
    std::uint64_t validation_count = 0, recreations = 0;
    std::string device_name;

    VkInstance instance = VK_NULL_HANDLE;
    VkDebugUtilsMessengerEXT messenger = VK_NULL_HANDLE;
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    std::uint32_t queue_family = 0;
    VkQueue queue = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties memory_properties{};

    VkSwapchainKHR swapchain = VK_NULL_HANDLE;
    VkFormat colour_format = VK_FORMAT_UNDEFINED; // swapchain (presentation only)
    VkExtent2D extent{};
    bool swapchain_dirty = false;
    std::vector<VkImage> images;
    std::vector<VkSemaphore> render_finished; // one per swapchain image

    // Internal render targets: every pass renders here at render_size, which
    // follows the resolution policy, never the swapchain unless match_output.
    static constexpr VkFormat render_format = VK_FORMAT_R8G8B8A8_UNORM;
    Extent render_size{};
    VkImage colour_image = VK_NULL_HANDLE;
    VkDeviceMemory colour_memory = VK_NULL_HANDLE;
    VkImageView colour_view = VK_NULL_HANDLE;
    VkImage depth_image = VK_NULL_HANDLE;
    VkDeviceMemory depth_memory = VK_NULL_HANDLE;
    VkImageView depth_view = VK_NULL_HANDLE;
    // MSAA: the scene renders into msaa_image (and a multisampled depth_image) and
    // resolves into colour_image; blur and UI then work on the resolved image.
    VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
    // The sample counts the GPU takes for colour and depth together (bit mask, 1 = off always): ==== Game Settings > Mods > Other ====
    // lists the levels it offers from this and asks whether a carried renderer already has the level a request means.
    VkSampleCountFlags supported_samples_mask = VK_SAMPLE_COUNT_1_BIT;
    static VkSampleCountFlagBits pick_samples(std::uint32_t requested, VkSampleCountFlags supported) {
        for (std::uint32_t c = std::bit_floor(std::clamp(requested, 1u, 64u)); c > 1; c >>= 1)
            if (supported & c) return static_cast<VkSampleCountFlagBits>(c);
        return VK_SAMPLE_COUNT_1_BIT;
    }
    VkImage msaa_image = VK_NULL_HANDLE;
    VkDeviceMemory msaa_memory = VK_NULL_HANDLE;
    VkImageView msaa_view = VK_NULL_HANDLE;
    // ==== skater photo ==== draw_offscreen's own scene targets (TU3 renders the photo into RenderMan +664, never the screen):
    // colour, depth and (multisampled) colour at the requested size, swapped in for the internal ones during that draw only.
    struct OffscreenTargets {
        Extent size{};
        VkImage colour = VK_NULL_HANDLE, depth = VK_NULL_HANDLE, msaa = VK_NULL_HANDLE;
        VkDeviceMemory colour_memory = VK_NULL_HANDLE, depth_memory = VK_NULL_HANDLE, msaa_memory = VK_NULL_HANDLE;
        VkImageView colour_view = VK_NULL_HANDLE, depth_view = VK_NULL_HANDLE, msaa_view = VK_NULL_HANDLE;
    } offscreen_targets;
    // FE blur: [0] copy of the scene, [1] horizontal pass; the vertical pass writes colour_image.
    std::array<VkImage, 2> blur_images{};
    std::array<VkDeviceMemory, 2> blur_memory{};
    std::array<VkImageView, 2> blur_views{};
    VkSampler blur_sampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout blur_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool blur_pool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> blur_sets{};
    VkPipelineLayout blur_layout = VK_NULL_HANDLE;
    VkPipeline blur_pipeline = VK_NULL_HANDLE;
    // The masked FE blur (blur_masked.frag, `hBlurMasked`): binding 0 the scene copy blur_images[0], binding 1 the stencil-128 mark
    // blur_images[1] (park_mask.frag), the blur push constants.
    VkDescriptorSetLayout masked_blur_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool masked_blur_pool = VK_NULL_HANDLE;
    VkDescriptorSet masked_blur_set = VK_NULL_HANDLE;
    VkPipelineLayout masked_blur_layout = VK_NULL_HANDLE;
    VkPipeline masked_blur_pipeline = VK_NULL_HANDLE;
    // TU3's fisheye final pass (fisheye.frag, FrameParams::lens): binding 0 the scene copy blur_images[0], binding 1 the vignette
    // gradient (set_vignette_texture); the pass is skipped until both are written.
    VkDescriptorSetLayout fisheye_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool fisheye_pool = VK_NULL_HANDLE;
    VkDescriptorSet fisheye_set = VK_NULL_HANDLE;
    VkPipelineLayout fisheye_layout = VK_NULL_HANDLE;
    VkPipeline fisheye_pipeline = VK_NULL_HANDLE;
    bool fisheye_scene_written = false; // binding 0 written for the current render targets (vignette_textures: binding 1)
    // ==== replay studio ==== (HOST) the Replay Editor's look (replay_fx.frag, FrameParams::replay_fx): binding 0 the scene copy
    // blur_images[0], 1 the LUT, 2 the overlay (the scene copy stands in for a missing one; its strength is 0 then).
    VkDescriptorSetLayout replay_fx_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool replay_fx_pool = VK_NULL_HANDLE;
    VkDescriptorSet replay_fx_set = VK_NULL_HANDLE;
    VkPipelineLayout replay_fx_layout = VK_NULL_HANDLE;
    VkPipeline replay_fx_pipeline = VK_NULL_HANDLE;
    bool replay_fx_scene_written = false;
    // Bicubic presentation upscale (Options::upscale): colour_image sampled into the swapchain
    // image through blur_set_layout / blur_layout. The pipeline follows the swapchain format.
    std::vector<VkImageView> image_views; // swapchain colour-attachment views, when supported
    bool swapchain_readable = false;      // transfer-source swapchain: Capture::window
    bool surface_capabilities2 = false;   // VK_KHR_get_surface_capabilities2 enabled (instance)
    bool full_screen_exclusive = false;   // VK_EXT_full_screen_exclusive enabled: swapchains say DISALLOWED
    VkDescriptorSet present_set = VK_NULL_HANDLE; // from blur_pool
    VkPipeline present_pipeline = VK_NULL_HANDLE;
    VkFormat present_format = VK_FORMAT_UNDEFINED;
    const char* present_path = "copy"; // last presentation: copy, reduce, nearest, linear or bicubic
    // SKATE3_GPU_TIMING diagnostic: per frame slot, timestamps at the frame start, the
    // presentation start and the end; averages go to stdout every 120 frames.
    VkQueryPool timing_pool = VK_NULL_HANDLE;
    std::array<bool, frames_in_flight> timing_written{};
    // ==== gpu load ==== HOST (user 2026-11-29: "cap out how much of my gpu it can use"): two timestamps per frame slot (frame
    // start, end), always on and silent, for VulkanRenderer::last_frame_gpu_ms (the viewer's gpu_limit pacing).
    VkQueryPool budget_pool = VK_NULL_HANDLE;
    std::array<bool, frames_in_flight> budget_written{};
    std::atomic<double> budget_gpu_ms{0.0}; // budget_raw_ms x budget_ratio, for the viewer thread
    // The timestamps miss GPU time spent for each frame outside its command buffer (the window's composition, the present).
    // On frames where draw waited for the GPU (GPU-bound), the frame interval is the GPU's whole time per frame: budget_ratio
    // (interval / raw span, smoothed, 1..2) carries that to the frames the limit keeps the GPU idle on. Measured 2026-11-30 at
    // 2560x1421: 4.33 ms interval for a 3.60 ms span (1.2), the starting value.
    double budget_raw_ms = 0.0, budget_ratio = 1.2;
    std::chrono::steady_clock::time_point budget_last_draw{};
    // ==== gpu load ==== HOST: the visible world opaque ranges reordered nearest model first each frame (CPU work that lets the GPU
    // reject hidden pixels early; each model keeps its own index order). SKATE3_WORLD_SORT=0 draws them in index order (A / B).
    // ==== performance mode ==== a piece keeps its range's Range::prepass (a split_prepass range is all one kind) and pieces of
    // different kinds are not joined: the Performance Mode pre-pass draws the prepass ranges only.
    struct SortPiece { float distance; std::uint32_t order, first, count; bool cull_back, prepass, full, alpha; };
    std::vector<SortPiece> sort_pieces;
    void sort_world_nearest_first(CulledRanges& visible, Vec3 eye) {
        static const bool on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_WORLD_SORT") == 0 && v && *v == '0'; std::free(v); return !off; }();
        if (!on || visible.ranges.size() < 2 || map_opaque_clusters.empty()) return;
        sort_pieces.clear();
        const auto& clusters = map_opaque_clusters;
        // Clusters are in index order: each visible range covers whole clusters; one piece per run of one model (group).
        auto c = std::lower_bound(clusters.begin(), clusters.end(), visible.ranges.front().first,
                                  [](const DrawCluster& d, std::uint32_t first) { return d.first < first; });
        for (const auto& r : visible.ranges) {
            const std::uint32_t end = r.first + r.count;
            // (a binary search from where the last range ended: walking there read every cluster between two visible ranges, all
            // 252,144 of Skate 1's world a frame, 0.5 ms: research/PERFORMANCE.md 19)
            c = std::lower_bound(c, clusters.end(), r.first, [](const DrawCluster& d, std::uint32_t first) { return d.first < first; });
            std::uint32_t at = r.first;
            while (at < end) {
                if (c == clusters.end() || c->first != at) { // not on a cluster boundary: keep the rest of the range whole
                    sort_pieces.push_back({0.f, static_cast<std::uint32_t>(sort_pieces.size()), at, end - at, r.cull_back, r.prepass, r.full, r.alpha});
                    break;
                }
                const std::uint32_t group = c->group;
                float distance = std::numeric_limits<float>::max(); // the sky (never culled, moves with the camera): last
                std::uint32_t piece_end = at;
                for (; c != clusters.end() && c->first == piece_end && piece_end < end && (group == DrawCluster::no_group ? piece_end == at : c->group == group); ++c) {
                    if (!c->never_cull) {
                        const float dx = std::max({c->minimum.x - eye.x, 0.f, eye.x - c->maximum.x});
                        const float dy = std::max({c->minimum.y - eye.y, 0.f, eye.y - c->maximum.y});
                        const float dz = std::max({c->minimum.z - eye.z, 0.f, eye.z - c->maximum.z});
                        distance = std::min(distance, dx * dx + dy * dy + dz * dz);
                    }
                    piece_end = c->first + c->count;
                }
                if (piece_end <= at) { sort_pieces.push_back({0.f, static_cast<std::uint32_t>(sort_pieces.size()), at, end - at, r.cull_back, r.prepass, r.full, r.alpha}); break; }
                piece_end = std::min(piece_end, end);
                sort_pieces.push_back({distance, static_cast<std::uint32_t>(sort_pieces.size()), at, piece_end - at, r.cull_back, r.prepass, r.full, r.alpha});
                at = piece_end;
            }
        }
        std::stable_sort(sort_pieces.begin(), sort_pieces.end(), [](const SortPiece& a, const SortPiece& b) { return a.distance < b.distance; });
        visible.ranges.clear();
        for (const SortPiece& s : sort_pieces) {
            auto& out = visible.ranges;
            if (!out.empty() && out.back().first + out.back().count == s.first && out.back().cull_back == s.cull_back && out.back().prepass == s.prepass &&
                out.back().full == s.full && out.back().alpha == s.alpha)
                out.back().count += s.count;
            else out.push_back({s.first, s.count, s.cull_back, 0.f, s.prepass, s.full, s.alpha});
        }
    }
    struct TimingView {
        std::uint64_t frame{}, triangles{};
        Vec3 camera{};
    };
    std::array<TimingView, frames_in_flight> timing_views{};
    double timing_previous_draw_ms{};
    // HOST diagnostic (SKATE3_GPU_PASSES=1, research/PERFORMANCE.md): a timestamp at every draw() checkpoint (0..31, ALL_COMMANDS);
    // GPU_PASSES prints, every 120 frames, the mean GPU milliseconds between each checkpoint and the previous one written.
    static constexpr std::uint32_t pass_marks = 32;
    VkQueryPool passes_pool = VK_NULL_HANDLE;
    std::array<std::array<bool, pass_marks>, frames_in_flight> passes_written{};
    std::array<double, pass_marks> passes_ms{};
    std::array<std::uint32_t, pass_marks> passes_from{};
    std::uint32_t passes_frames = 0;
    std::uint64_t passes_windows = 0; // GPU_PASSES lines printed
    void read_passes() {
        if (!passes_pool) return;
        auto& written = passes_written[frame];
        std::int32_t previous = -1;
        std::uint64_t previous_t = 0;
        bool any = false;
        // in the order they were written (the post-effect marks 21.. sit between 17 and 18), so each span is from the mark before it
        std::array<std::pair<std::uint64_t, std::uint32_t>, pass_marks> order{};
        std::size_t marks = 0;
        for (std::uint32_t n = 0; n < pass_marks; ++n) {
            if (!written[n]) continue;
            std::uint64_t t = 0;
            if (vkGetQueryPoolResults(device, passes_pool, frame * pass_marks + n, 1, sizeof t, &t, sizeof t, VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) continue;
            order[marks++] = {t, n};
        }
        std::sort(order.begin(), order.begin() + static_cast<std::ptrdiff_t>(marks));
        for (std::size_t k = 0; k < marks; ++k) {
            const auto [t, n] = order[k];
            if (previous >= 0) { passes_ms[n] += static_cast<double>(t - previous_t) * static_cast<double>(limits.timestampPeriod) * 1e-6; passes_from[n] = static_cast<std::uint32_t>(previous); }
            previous = static_cast<std::int32_t>(n);
            previous_t = t;
            any = true;
        }
        written.fill(false);
        if (!any || ++passes_frames < 120) return;
        double total = 0.0;
        std::cout << "GPU_PASSES";
        for (std::uint32_t n = 0; n < pass_marks; ++n)
            if (passes_ms[n] > 0.0) { std::cout << ' ' << passes_from[n] << '-' << n << ' ' << passes_ms[n] / passes_frames; total += passes_ms[n]; }
        std::cout << " total " << total / passes_frames;
        if (performance_hair == 2) std::cout << " hair " << (passes_windows % 2 == 0 ? "cut" : "old"); // SKATE3_PERFORMANCE_HAIR=ab
        std::cout << "\n";
        ++passes_windows;
        passes_ms.fill(0.0);
        passes_frames = 0;
    }
    double timing_frame_ms = 0.0, timing_present_ms = 0.0;
    std::uint32_t timing_frames = 0;
    // The same print's CPU side: the time between draw calls and the time draw blocks in the
    // frame fence, the image acquire and the present call (the rest of the interval is host work).
    VkPresentModeKHR present_mode = VK_PRESENT_MODE_FIFO_KHR;
    std::chrono::steady_clock::time_point timing_last_draw{};
    double timing_interval_ms = 0.0, timing_fence_ms = 0.0, timing_acquire_ms = 0.0, timing_queue_present_ms = 0.0, timing_draw_ms = 0.0;
    std::uint32_t timing_intervals = 0;
    std::array<VkImage,4> bloom_images{};
    std::array<VkDeviceMemory,4> bloom_memory{};
    std::array<VkImageView,4> bloom_views{};
    std::array<Extent,4> bloom_sizes{};
    VkDescriptorSetLayout bloom_set_layout{};VkDescriptorPool bloom_pool{};VkPipelineLayout bloom_layout{};VkPipeline bloom_pipeline{};
    std::array<VkDescriptorSet,6> bloom_sets{};
    std::array<VkDescriptorSet,3> paint_bloom_sets{};
    VkPipeline paint_bloom_pipeline{};
    VkPipeline scale_in_place_pipeline{}; // ==== performance mode ==== bloom.frag stage 7, multiplied into the target
    VkImage paint_emission_image{};
    VkDeviceMemory paint_emission_memory{};
    VkImageView paint_emission_view{};
    std::array<VkPipeline,2> paint_emission_pipelines{};

    VkCommandPool command_pool = VK_NULL_HANDLE;
    std::array<VkCommandBuffer, frames_in_flight> commands{};
    std::array<VkSemaphore, frames_in_flight> image_available{};
    std::array<VkFence, frames_in_flight> in_flight{};
    std::uint32_t frame = 0;

    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkPipeline collision_pipeline = VK_NULL_HANDLE, lines_pipeline = VK_NULL_HANDLE;
    Buffer collision, lines, readback;
    VkPhysicalDeviceLimits limits{};
    // Per-frame debug lines: host-visible, persistently mapped, one per frame in flight.
    std::array<Buffer, frames_in_flight> debug_lines{};
    std::array<void*, frames_in_flight> debug_mapped{};
    std::array<Buffer, frames_in_flight> board_vertices{};
    // FrameParams::board_vertex_changes per frame slot (research/PERFORMANCE.md): the ranges written by the host since the slot's buffer
    // was last filled; `board_stale` = fill it whole. Every draw call notes its changes into every slot first, so a slot that is filled
    // gets all changes made while it was in flight.
    std::array<std::vector<std::pair<std::uint32_t, std::uint32_t>>, frames_in_flight> board_pending{};
    std::array<bool, frames_in_flight> board_stale{true, true};
    std::array<std::size_t, frames_in_flight> board_filled_count{};
    void note_board_changes(const FrameParams& p) {
        if (!p.board_vertex_changes_known) {
            board_stale.fill(true);
            for (auto& v : board_pending) v.clear();
            return;
        }
        for (std::size_t k = 0; k < frames_in_flight; ++k) {
            if (board_stale[k]) continue;
            auto& v = board_pending[k];
            v.insert(v.end(), p.board_vertex_changes.begin(), p.board_vertex_changes.end());
            if (v.size() > 8192) { v.clear(); board_stale[k] = true; }
        }
    }
    // Dynamic shadows and deck occlusion (research/SHADOWS.md).
    VkFormat shadow_ds_format = VK_FORMAT_UNDEFINED;
    VkImage shadow_ds = VK_NULL_HANDLE;
    VkDeviceMemory shadow_ds_memory = VK_NULL_HANDLE;
    VkImageView shadow_ds_view = VK_NULL_HANDLE, shadow_depth_view = VK_NULL_HANDLE, shadow_stencil_view = VK_NULL_HANDLE;
    VkImage shadow_raw = VK_NULL_HANDLE, shadow_tile_image = VK_NULL_HANDLE, shadow_blurred = VK_NULL_HANDLE;
    VkDeviceMemory shadow_raw_memory = VK_NULL_HANDLE, shadow_tile_memory = VK_NULL_HANDLE, shadow_blurred_memory = VK_NULL_HANDLE;
    VkImageView shadow_raw_view = VK_NULL_HANDLE, shadow_tile_view = VK_NULL_HANDLE, shadow_blurred_view = VK_NULL_HANDLE;
    VkSampler shadow_point = VK_NULL_HANDLE, shadow_border = VK_NULL_HANDLE, board_sampler = VK_NULL_HANDLE;
    VkSampler shadow_receiver_point = VK_NULL_HANDLE, shadow_exp_sampler = VK_NULL_HANDLE; // TU3 8307E02C / 8307E028 (map bindings 6 / 13)
    VkDescriptorSetLayout shadow_alias_set_layout = VK_NULL_HANDLE, shadow_post_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool shadow_pool = VK_NULL_HANDLE;
    VkDescriptorSet shadow_alias_set = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> shadow_post_sets{}; // [0] raw atlas source, [1] blur tile source
    VkPipelineLayout shadow_alias_layout = VK_NULL_HANDLE, shadow_post_layout = VK_NULL_HANDLE;
    VkPipeline shadow_caster_pipeline = VK_NULL_HANDLE, shadow_alias_pipeline = VK_NULL_HANDLE, shadow_post_pipeline = VK_NULL_HANDLE;
    Buffer shadow_uniforms;
    void* shadow_uniform_mapped = nullptr;
    std::array<Buffer, frames_in_flight> glow_buffers{};
    std::array<void*, frames_in_flight> glow_mapped{};
    // ==== skate 2 exposure ==== (FrameParams::scene_meter, research/SHADER_LEAN.md 11) the scene meter: a 32 x 16 image the scene
    // is blitted to before the post effects, copied to this frame slot's buffer and read when the slot comes round again
    VkImage meter_image = VK_NULL_HANDLE;
    VkDeviceMemory meter_memory = VK_NULL_HANDLE;
    VkImageView meter_view = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> meter_buffers{};
    std::array<bool, frames_in_flight> meter_written{};
    std::mutex meter_lock;
    std::array<std::uint8_t, 2048> meter_latest{};
    std::uint64_t meter_serial = 0;
    std::array<std::shared_ptr<const GlowPaintLayers>, frames_in_flight> glow_uploaded{};
    std::array<std::shared_ptr<const GlowLampSizes>, frames_in_flight> glow_lamps_uploaded{};
    // Glow Painter lamp textures: how lit they are this frame (the street lamps' level, map.frag host_lamp_strength), written to the
    // glow buffer's word 0 every frame (paint_glow.glsl painted_lamp_level).
    float painted_lamp_glow = 0.f;
    std::array<std::array<std::shared_ptr<const GlowMask>, runtime_glow_limit>, frames_in_flight> glow_masks{};
    std::shared_ptr<const GlowPaintLayers> automatic_glow;
    std::shared_ptr<const GlowPaintLayers> merged_manual_glow, merged_glow;
    std::vector<SignGlowLight> automatic_sign_lights;
    std::unordered_map<std::string, std::vector<std::uint32_t>> glow_texture_keys;
    // World index runs by source texture, with opaque and translucent runs stored separately.
    std::vector<std::array<std::vector<IndexRun>,2>> paint_emission_ranges;
    std::array<std::vector<std::uint32_t>,frames_in_flight> paint_emission_slots;
    // Static world-shadow map (shadowWorld: the shadow manager's +36, 512 x 512 D24S8, research/SHADOWS.md 8), its caster
    // pipeline (the `default` pass of the WorldShadow effect) and the map's caster blocks (fit_world_shadow).
    VkImage world_shadow_ds = VK_NULL_HANDLE;
    VkDeviceMemory world_shadow_ds_memory = VK_NULL_HANDLE;
    VkImageView world_shadow_ds_view = VK_NULL_HANDLE, world_shadow_depth_view = VK_NULL_HANDLE;
    VkPipeline world_shadow_caster_pipeline = VK_NULL_HANDLE;
    VkImage lamp_shadow_ds = VK_NULL_HANDLE;
    VkDeviceMemory lamp_shadow_memory = VK_NULL_HANDLE;
    VkImageView lamp_shadow_ds_view = VK_NULL_HANDLE, lamp_shadow_depth_view = VK_NULL_HANDLE;
    bool lamp_shadow_ready = false;
    std::vector<IndexRun> player_shadow_runs;
    std::vector<WorldShadowBlock> world_shadow_blocks;
    std::vector<WorldShadowBlock> weather_occl_blocks; // ==== weather ==== the occlusion map's casters: world_shadow_blocks' without any sky
    struct WorldShadowState {
        bool pass = false, draw = false;                 // FrameParams::world_shadow, with a map to fit over
        std::array<std::array<float, 4>, 3> rows{};      // WorldShadow_MatRow[0..2]
        Mat4 caster{};                                   // Vulkan caster transform
        std::vector<CullRun> runs;                       // the visible blocks' index ranges, merged where contiguous
    } world_shadow;
    std::uint32_t world_shadow_fits = 0; // the one-time WORLD_SHADOW log line describes the 120th fit since the map upload
    // HOST performance (research/PERFORMANCE.md 4.15): the map is a pure function of what record_world_shadow_pass draws from (the
    // caster transform, the draw ranges, the map geometry, the pipeline, the image), so a frame whose inputs equal the last recorded
    // pass's bit for bit keeps the image instead of drawing the same depths again (an idle camera: the fit is texel-snapped).
    // SKATE3_WORLD_SHADOW_REUSE=0 draws it every frame.
    struct WorldShadowKept {
        bool valid = false, draw = false;
        Mat4 caster{};
        std::vector<CullRun> runs;
        std::uint64_t geometry = 0;
        VkPipeline pipeline = VK_NULL_HANDLE;
        VkImage image = VK_NULL_HANDLE;
    } world_shadow_kept;
    std::uint64_t map_geometry_generation = 0; // bumped by every map vertex / index upload or release
    // ==== weather ==== (research/modding/WEATHER.md) the top-down occlusion map (map binding 20, the drops' set): the highest surface
    // over every cell of the 160 m square round the camera, re-drawn only when its snapped centre or its casters change; the falling
    // drops' and the bolt's pipelines (their own set: the map and a small block); the previous frame's scene picture and depth for the
    // wet ground's reflections (map bindings 21 / 22), copied after each scene pass while the ground is wet.
    static constexpr std::uint32_t weather_occlusion_size = 1024;
    static constexpr float weather_occlusion_half = 80.f, weather_occlusion_snap = 16.f, weather_occlusion_up = 300.f, weather_occlusion_range = 700.f;
    VkImage weather_occl_image = VK_NULL_HANDLE;
    VkDeviceMemory weather_occl_memory = VK_NULL_HANDLE;
    VkImageView weather_occl_ds_view = VK_NULL_HANDLE, weather_occl_depth_view = VK_NULL_HANDLE;
    struct WeatherOcclusion { bool valid = false, drawn = false; float x = 0.f, z = 0.f, top = 0.f; std::uint64_t geometry = 0; std::vector<CullRun> runs; };
    WeatherOcclusion weather_occl;
    bool weather_occl_draw = false;
    std::array<float, 16> weather_occl_matrix{};
    render::HostWeatherFrame weather_now;
    // The wet ground's reflections read the previous frame's picture and depth (map bindings 21 / 22): a pair per frame slot. The frame
    // in slot f writes pair f (its picture copied in; its depth resolved straight into it when multisampled and nothing else wants the
    // resolved depth, else copied) and reads pair 1 - f (map set f's bindings), with the view-projection and validity that pair was
    // written with (==== weather ==== cost: no depth copy in the playtest's multisampled frames; a skipped frame cannot mismatch them).
    std::array<VkImage, frames_in_flight> weather_prev_colour{}, weather_prev_depth{};
    std::array<VkDeviceMemory, frames_in_flight> weather_prev_colour_memory{}, weather_prev_depth_memory{};
    std::array<VkImageView, frames_in_flight> weather_prev_colour_view{}, weather_prev_depth_view{};
    Extent weather_prev_size{};
    std::array<bool, frames_in_flight> weather_history_valid{};
    std::array<std::array<float, 16>, frames_in_flight> weather_prev_vp{};
    bool weather_depth_direct = false; // this frame's scene pass resolves its depth into pair `frame` (record_weather_history)
    VkDescriptorSetLayout weather_set_layout = VK_NULL_HANDLE;
    VkPipelineLayout weather_layout = VK_NULL_HANDLE;
    VkDescriptorPool weather_pool = VK_NULL_HANDLE;
    VkDescriptorSet weather_set = VK_NULL_HANDLE;
    VkPipeline weather_fall_pipeline = VK_NULL_HANDLE, weather_bolt_pipeline = VK_NULL_HANDLE;
    bool weather_pipelines_tried = false; // (made once from the Weather pack's shaders: ensure_weather_pipelines)
    static constexpr VkDeviceSize weather_ubo_stride = 512;
    Buffer weather_ubo{};
    void* weather_ubo_mapped = nullptr;
    std::array<Buffer, frames_in_flight> weather_bolt_vertices{};
    std::array<std::uint32_t, frames_in_flight> weather_bolt_count{};
    std::array<std::uint32_t, frames_in_flight> weather_fall_count{};
    // the wheels' spray (weather_splash.vert / .frag: one instance a drop, 8 floats) and the tracks in snow (map binding 23: an R8 image,
    // 4 x 4 until the snow first lies and the board is known, then WeatherTracks::size square; the changed rectangles copied in from a
    // staging buffer of this frame slot before the scene pass)
    VkPipeline weather_splash_pipeline = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> weather_splash_vertices{};
    std::array<std::uint32_t, frames_in_flight> weather_splash_count{};
    render::WeatherTracks weather_tracks;
    std::uint32_t weather_footprint_id = 0; // the last footprint pressed in (HostWeatherFrame::footprints)
    std::array<std::array<float, 4>, 256> weather_print_table{}; // the footprints the track map's G names (entry 0 unused)
    std::uint32_t weather_next_print = 1;
    bool weather_print_loaded = false;
    VkImage weather_track_image = VK_NULL_HANDLE;
    VkDeviceMemory weather_track_memory = VK_NULL_HANDLE;
    VkImageView weather_track_view = VK_NULL_HANDLE;
    bool weather_tracks_full = false; // the image is WeatherTracks::size square
    std::array<Buffer, frames_in_flight> weather_track_staging{};
    std::array<void*, frames_in_flight> weather_track_mapped{};
    std::array<std::vector<VkBufferImageCopy>, frames_in_flight> weather_track_copies{};
    std::uint64_t world_shadow_reused = 0, world_shadow_recorded = 0;
    // Diagnostic (HOST): SKATE3_WORLD_SHADOW_DUMP=<png> writes the map once, at the SKATE3_WORLD_SHADOW_DUMP_FRAME-th drawn pass
    // (default 300), as grey = 1 - depth (white = highest caster, black = cleared).
    std::string world_shadow_dump_path;
    std::uint32_t world_shadow_dump_at = 300, world_shadow_drawn = 0;
    int world_shadow_dump_slot = -1;
    Buffer world_shadow_dump;
    // Park-world far set (research/SHADOWS.md 9): shadowAtlasExponential = the shadow manager's +128, a 1024 x 512 G16R16 target with
    // a linear filter (827F7F90), two 512 x 512 tiles; the far casters (HOST: the merged skate.Park objects' triangles in blocks,
    // split by the `shadow` technique's cull mode: 830782EC raw 6 = FRONT, the alpha-test park / DMO effects 830782E4 raw 4 = none)
    // and the dropper props; the frame's fit and rows.
    VkImage shadow_exp = VK_NULL_HANDLE;
    VkDeviceMemory shadow_exp_memory = VK_NULL_HANDLE;
    VkImageView shadow_exp_view = VK_NULL_HANDLE;
    bool shadow_atlases_idle = false; // ==== performance mode ==== record_shadow_passes: the atlases hold the cleared, shadow-free state
    VkPipeline shadow_caster_two_sided_pipeline = VK_NULL_HANDLE;
    // The alpha-tested casters' `shadow` pass (research/SHADOWS.md 10): environmentparkalphatest / alphatestdynamicobject_shadowPS kill
    // pixels with diffuse alpha < 0.12. Built against the map pipeline layout (it reads the map's materials and textures), one per
    // layout the renderer has used (map layouts are retained across worlds), destroyed with the shadow resources.
    std::vector<std::pair<VkPipelineLayout, VkPipeline>> shadow_alpha_casters;
    std::vector<CullRun> park_shadow_runs; // HOST caster ranges of the merged park objects (cull_back: FRONT, else two-sided)
    float park_shadow_top = -INFINITY;     // their highest vertex
    // The dynamic props buffer (upload_dynamic_props): the dropper's DMOs, then the live park's pieces / objects / held items, all of
    // them shadow-view entities of type 0x42 in TU3 (TerrianPresEntity, DMO entities): the far set's casters, in cull runs.
    std::vector<CullRun> prop_shadow_runs;
    float prop_top = -INFINITY;            // highest vertex of the dynamic props
    // update_dynamic_prop_vertices: vertex bytes written in place at the start of the next frame's command buffer (offset, bytes),
    // and the uploaded vertices' heights (prop_top kept exact: the max over the vertices the indices reference, as at upload).
    std::vector<std::pair<VkDeviceSize, std::vector<std::uint8_t>>> prop_vertex_updates;
    std::vector<float> prop_heights;
    std::vector<std::uint8_t> prop_referenced;
    std::vector<std::uint8_t> material_culls_back; // per uploaded map material: visual_material_flags::culls_back
    struct ParkShadowState {
        bool park = false, draw = false;
        ParkShadowFrame fit;
        std::array<float, 4> exp_bias{}, colours[3]{};
    } park_shadow;
    std::uint32_t park_shadow_fits = 0; // the one-time PARK_SHADOW log line describes the 120th far fit
    // Diagnostic (HOST): SKATE3_PARK_SHADOW_DUMP=<png> writes shadowAtlasExponential's .x once (grey = 1 - stored depth), at the
    // SKATE3_WORLD_SHADOW_DUMP_FRAME-th drawn far set (default 300).
    std::string park_shadow_dump_path;
    std::uint32_t park_shadow_drawn = 0;
    int park_shadow_dump_slot = -1;
    Buffer park_shadow_dump;
    std::uint32_t model_vertex_first = 0, model_vertex_count = 0;
    // ==== live looks ==== what upload_visual_map kept for update_visual_model: where the model's lists go in map_indices and how
    // many fit, the room of its vertices and materials, its first texture slot and its textures' bytes.
    struct LiveModel {
        bool valid = false;
        std::uint32_t index_first = 0, index_capacity = 0, vertex_capacity = 0, material_first = 0, material_capacity = 0, texture_first = 0;
        std::uint64_t texture_bytes = 0;
        // the last update's still vertices, not in map_vertices yet (flush_live_vertices: when a frame draws the model from them)
        std::vector<assets::SkateVertex> pending_vertices;
    } live_model;

    // Visual map (converted .skate intermediate).
    struct Texture {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        std::shared_ptr<const assets::SkateTexture> original_pixels;
        std::uint64_t live_serial=0;        // ==== live looks ==== a model texture's serial (VisualMapData::model_texture_serials; 0 unknown)
        std::uint64_t allocation_bytes=0;
        std::int32_t pool_block=-1;         // streamed images: sub-allocated from stream_pool (memory is the block's, not owned)
        VkDeviceSize pool_offset=0,pool_size=0;
        std::uint64_t ui_identity=0;        // ==== loading frames ==== UI images: name / size / texel identity (0 = unknown, never reused)
    };
    using TextureCacheKey=std::tuple<std::string,std::uint32_t,std::uint32_t>;
    std::multimap<TextureCacheKey,Texture> retained_textures;
    std::uint64_t retained_texture_bytes=0;
    std::uint64_t retained_texture_limit=1536ull<<20;
    std::vector<Texture> textures; // [0] = 1x1 white
    struct AnimatedDecal {
        std::unique_ptr<assets::LocalCasVideo> video;
        std::vector<std::uint32_t> slots;
        std::shared_ptr<const assets::SkateTexture> uploaded;
    };
    std::map<TextureCacheKey, AnimatedDecal> animated_decals;
    // ==== video screen ==== (research/SHADER_LEAN.md 16) the map texture "__video_screen" (viewer/src/retail_world.cpp
    // apply_skate2_programs): Skate 2's `videoscreen` materials sample PostFX's main render target (cModelInstance::Resolve
    // 0x82853de8: the frame before, graded, without the HUD). record_video_screen blits each finished frame into it; the next
    // frame's scene pass samples it. 0: the map has none.
    std::uint32_t video_screen = 0;
    Extent video_screen_size{};
    std::array<Buffer, frames_in_flight> animated_staging{};
    // ==== skate 2 world ==== FrameParams::colour_lut_update: the texels last copied into the colour LUT, and each frame slot's staging.
    std::array<Buffer, frames_in_flight> colour_lut_staging{};
    std::shared_ptr<const assets::SkateTexture> colour_lut_uploaded;
    std::vector<Texture> cube_textures; // [0] = 1x1 white cube, then VisualMapData::environment_textures
    std::vector<std::pair<std::uint32_t,std::uint32_t>> ui_sizes;
    std::vector<Texture> ui_textures; // [0] = white, then the original frontend RX2 textures
    std::vector<std::array<float, 3>> ui_hues; // HOST Neon Indicators: each UI texture's colour (neon_hue_of), by slot
    std::uint32_t ui_descriptor_count = 0; // ==== loading frames ==== the UI set's image array size (0 = no set; upload_ui_textures)
    std::vector<Texture> colour_lut_textures;
    // ==== the ocean ==== (map binding 19, map.frag ocean_shore_distance) the map's shore field: the distance (m, / 16 in R) from each
    // cell of the sea plane to the nearest place solid geometry crosses the sea level (seawalls, pilings, banks); white = none.
    std::vector<Texture> ocean_shore_textures;
    std::vector<Texture> weather_print_textures; // the shoe print (the Weather pack's footprint.png; a white placeholder without it)
    float ocean_level = 0.f, ocean_cell = 0.f;
    // The sea's waterline over its plane: the top of the map's ocean.reflection meshes (the retail sea's mirrored shore, made round
    // that line; the Industrial harbour's pilings stop there, 1.2 m over the plane), 0 without them. Drawn with the overhaul's water.
    float ocean_lift = 0.f;
    bool ocean_has_field = false;
    std::array<float, 4> ocean_field_box{}; // origin X / Z, size X / Z (m)
    std::vector<Texture> board_occlusion_textures; // [0] = white, [1] = board_occlusion once set
    // HOST mod: the custom HDRI sky (render/host_sky.hpp), map binding 14: RGB9E5 equirectangular, a 1 x 1 black stand-in without one.
    Texture host_sky_texture;
    // HOST mod Live Reflections (render/host_sky.hpp HostLighting::live_reflections, map.frag s3_world_cube_grad): a cube
    // rendered around the camera, one face a frame, with the world opaque pass (map binding 15); 256 x 256.
    // ==== baked reflections ==== SKATE3_BAKE_REFLECTIONS (tools/deck_viewer/main.cpp bakes the probes from this cube): 512 a face,
    // drawn whatever the Live Reflections setting; Capture::reflect_cube reads it back.
    bool reflect_bake = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_BAKE_REFLECTIONS") == 0 && v && *v; std::free(v); return on; }();
    std::uint32_t reflect_size = reflect_bake ? 512u : 256u;
    VkImage reflect_image = VK_NULL_HANDLE;
    VkDeviceMemory reflect_memory = VK_NULL_HANDLE;
    VkImageView reflect_cube_view = VK_NULL_HANDLE;
    std::array<VkImageView, 6> reflect_face_views{};
    VkImage reflect_depth_image = VK_NULL_HANDLE;
    VkDeviceMemory reflect_depth_memory = VK_NULL_HANDLE;
    VkImageView reflect_depth_view = VK_NULL_HANDLE;
    VkPipeline reflect_pipeline = VK_NULL_HANDLE; // the world opaque pipeline, single-sampled, mirrored faces (clockwise front)
    // ==== optimize ==== the world's depth pre-pass (map_depth.frag); SKATE3_DEPTH_PREPASS=0 leaves it out (A / B). ==== performance
    // mode ==== the Performance Mode set's own (map_worldinvariant.vert, depth_only.frag: the never-discarded clusters only) sits in
    // the same slot (mp_depth_prepass); draw_scene draws one or the other, never both.
    VkPipeline depth_prepass_pipeline = VK_NULL_HANDLE;
    bool depth_prepass_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_DEPTH_PREPASS") == 0 && v && *v == '0'; std::free(v); return !off; }();
    std::array<Buffer, frames_in_flight> reflect_indirect{};
    std::array<VkDrawIndexedIndirectCommand*, frames_in_flight> reflect_indirect_mapped{};
    CulledRanges reflect_visible;
    std::uint32_t reflect_face = 0, reflect_faces_done = 0; // the face drawn this frame; faces drawn since live reflections came on
    bool reflect_capture = false;                          // this frame records a face
    Mat4 reflect_view_projection{};
    // ==== baked reflections ==== the probes round the camera (render/reflection_probes.hpp): a BC1 array of probe_window x
    // probe_window slots x 3 layers (map binding 26; one 4 x 4 layer until a pack is set), filled a probe a frame from the pack's
    // file. A node's slot is its x and z modulo probe_window, so a node that enters the block takes the slot of one that left.
    static constexpr int probe_window = 7;
    struct ProbePack {
        skate3::io::ifstream file;
        probes::Header header;
        std::vector<probes::Node> nodes;
        std::uint64_t first = 0; // the first probe's place in the file
        std::size_t bytes = 0;   // a probe's
        std::string path;
    } probe_pack;
    std::future<std::vector<std::uint8_t>> probe_read; // the one probe being read off this thread (update_probes)
    std::array<int, 2> probe_read_node{};              // its node
    VkImage probe_image = VK_NULL_HANDLE;
    VkDeviceMemory probe_memory = VK_NULL_HANDLE;
    VkImageView probe_view = VK_NULL_HANDLE;
    std::array<std::array<int, 2>, probe_window * probe_window> probe_slot_node{};
    std::array<bool, probe_window * probe_window> probe_slot_loaded{};
    std::array<int, 2> probe_window_first{};
    std::array<Buffer, frames_in_flight> probe_staging{};
    std::array<void*, frames_in_flight> probe_staging_mapped{};
    int probe_upload_slot = -1; // the slot this frame fills (update_probes -> record_probe_upload)
    std::mutex probe_lock;      // probe_pack_wanted / probe_pack_dirty (set_probe_pack is the host's thread)
    std::string probe_pack_wanted;
    bool probe_pack_dirty = false;
    // Render each waterline to a reusable attachment, then copy it to a tile
    // in the sampled atlas. All water outside these two planes uses the live cube.
    // ==== the ocean ==== the images are made once at the largest Reflection Detail; each frame draws and copies the setting's size
    // (HostLighting::water.reflection_detail: 640 x 360, 960 x 540, 1280 x 720 the default, 1920 x 1080) into their corner, and
    // map.frag water_atlas_uv reads that corner (frame block host_water.yz). Nothing is made again when the setting changes.
    static constexpr VkExtent2D water_reflection_capacity{1920, 1080};
    VkExtent2D water_reflection_extent{1280, 720};
    static constexpr std::uint32_t max_water_reflections = 2;
    VkImage water_reflection_target = VK_NULL_HANDLE, water_reflection = VK_NULL_HANDLE, water_reflection_depth = VK_NULL_HANDLE;
    VkDeviceMemory water_reflection_target_memory = VK_NULL_HANDLE, water_reflection_memory = VK_NULL_HANDLE;
    VkDeviceMemory water_reflection_depth_memory = VK_NULL_HANDLE;
    VkImageView water_reflection_target_view = VK_NULL_HANDLE, water_reflection_view = VK_NULL_HANDLE;
    VkImageView water_reflection_depth_view = VK_NULL_HANDLE;
    struct WaterPatch {
        Vec3 minimum{}, maximum{};
        bool ocean = false; // ==== the ocean ==== the sea plane: reflected at its waterline (ocean_lift) with the overhaul's water
        float elevation() const { return (minimum.y + maximum.y) * 0.5f; }
    };
    std::vector<WaterPatch> water_patches;
    struct WaterReflectionPass {
        CulledRanges visible;
        Mat4 matrix{};
        Vec3 eye{};
        float height{};
    };
    std::array<WaterReflectionPass, max_water_reflections> water_reflections;
    std::uint32_t water_reflection_count = 0, water_reflections_logged = 0;
    std::size_t water_indirect_stride = 0;
    bool distant_water_logged = false;
    std::uint64_t host_sky_uploaded = ~std::uint64_t{0};
    std::vector<Texture> vignette_textures;        // the fisheye pass's f_vignette_texture (empty: no fisheye pass)
    std::vector<Texture> replay_fx_lut, replay_fx_overlay; // ==== replay studio ==== the replay look's LUT / overlay (empty: none)
    std::array<VkSampler, 2> ui_samplers{};
    // 0 base repeat/aniso, 1 lightmap clamp bilinear mip 0, 2 environment cube (see map.frag)
    std::array<VkSampler, 4> samplers{};
    std::vector<BlendTriangle> blend_triangles;           // map blend triangles, sorted per frame
    std::array<Buffer, frames_in_flight> sorted_blend{};  // host-coherent, rewritten after its fence
    Buffer map_vertices, map_indices, map_materials;
    // ==== world bank ==== the world materials' 96-word input rows (viewer/src/retail_world.cpp `__native_world_inputs`) as a storage
    // buffer, row = GPU material - 1 as in that texture: map.frag reads a word as a load, where it fetched a texel a word
    // (+0.3 ms on a 1.25 ms world pass when doubled, research/SHADER_LEAN.md 3). The texture stays for map.vert / map_depth.frag.
    Buffer map_world_bank;
    Buffer prop_vertices, prop_indices; // object dropper props (upload_dynamic_props)
    Buffer decor_vertices, decor_indices; // ==== christmas ==== the decorations (upload_decorations)
    std::vector<DecorationPart> decor_parts; // each tree / wire with its bulbs: its index range and bounds
    using DecorRuns = std::vector<std::pair<std::uint32_t, std::uint32_t>>; // (first index, count), adjacent parts merged
    DecorRuns decor_scene_runs;               // this frame's parts in the view (the frame's cull)
    std::array<DecorRuns, 3> decor_tile_runs; // this frame's casters in each near shadow tile
    DecorRuns decor_casters;                  // every caster (the far tiles)
    std::uint32_t prop_caster_indices = 0; // the leading prop indices that cast (skate.Park pieces after them do not)
    DynamicPropRanges prop_ranges;         // skate.Park item-state techniques (clamped to the index count at upload)
    std::uint32_t map_opaque_indices = 0, map_blend_indices = 0;
    std::uint32_t map_total_opaque_indices = 0;
    std::uint32_t actor_opaque_first = 0, actor_opaque_indices = 0;
    std::uint32_t actor_blend_first = 0, actor_blend_indices = 0;
    std::uint32_t actor_blend_depth_indices = 0; // the leading cac_alpha part of the actor blend range (VisualMapData::actor_blend_depth_count)
    std::uint32_t actor_opaque_casters = 0, actor_blend_casters = 0; // VisualMapData caster counts (no hat)
    std::uint32_t actor_hair_first = 0, actor_hair_indices = 0;
    std::uint32_t board_opaque_first = 0, board_opaque_indices = 0;
    std::uint32_t board_blend_first = 0, board_blend_indices = 0;
    // The opaque ranges above split where TU3's cull state changes (cull_runs; research/CULLING.md), drawn in order.
    std::vector<CullRun> map_opaque_runs, actor_opaque_runs, board_opaque_runs;
    // ---- View-frustum culling of the static map (research/RENDER_CULL_LOD.md) ----
    // map_opaque_clusters: ranges of the map's opaque indices (positions in map_indices) with their world boxes, in index order;
    // map_blend_clusters: ranges of the map's blended indices (positions in VisualMapData::blend_indices = blend_triangles * 3).
    // Each frame the visible opaque clusters become indirect draws in map_indirect[frame] (host-coherent, persistently mapped,
    // rewritten after the slot's fence) and only the visible blended triangles are sorted.
    std::vector<DrawCluster> map_opaque_clusters, map_blend_clusters;
    std::vector<ClusterGroup> map_opaque_groups, map_blend_groups; // runs of one retail model (group_clusters)
    std::vector<CurtainQuad> map_curtains;   // the district's anti-frustum quads (VisualMapData::curtains)
    // Living-world instances of the board / actor stream (VisualMapData::actor_instances) and, per frame, the index runs left out of
    // the scene pass and of each near cascade tile (hidden instances, instances outside the view / tile).
    std::vector<std::vector<IndexRun>> actor_instance_runs;
    std::vector<IndexRun> actor_excluded_scene;
    std::array<std::vector<IndexRun>, 3> actor_excluded_tile;
    std::uint32_t actor_drawn_scene = 0, actor_hidden = 0, actor_culled_scene = 0, actor_culled_tiles = 0;
    std::vector<AntiFrustum> anti_frustums;  // this frame's selection
    CulledRanges map_opaque_visible, map_blend_visible;
    bool map_drawn_last = false, blend_unculled_last = false; // ==== blend export ==== the last frame drew the map / its blend list unculled
    std::array<Buffer, frames_in_flight> map_indirect{};
    std::array<VkDrawIndexedIndirectCommand*, frames_in_flight> map_indirect_mapped{};
    std::vector<BlendTriangle> visible_blend_scratch;
    std::uint32_t map_blend_drawn = 0;  // indices in this frame's sorted_blend buffer
    // ==== glow cards ==== the sorted list's tail [map_blend_additive_first, map_blend_drawn): Skate 2's glare / godray cards, drawn
    // ONE / ONE (map_blend_add_pipeline: the map pipeline set's mp_world_blend_add) as Skate 2 does, so a light shaft brightens what
    // is behind it and never dims it.
    std::uint32_t map_blend_additive_first = 0;
    // ==== skate 2 programs ==== the sorted list's head [0, map_blend_depth_end): the blends that write depth (Skate 2's
    // transparentenvironment / decalzbias: BlendTriangle::depth_write), drawn with the set's blend pipeline that does
    std::uint32_t map_blend_depth_end = 0;
    VkPipeline map_blend_add_pipeline = VK_NULL_HANDLE;
    bool multi_draw_indirect = false;   // VkPhysicalDeviceFeatures::multiDrawIndirect enabled
    VkPhysicalDeviceFeatures physical_features{}; // what the device supports (queried at creation)
    bool map_islands = false;           // the clusters are TU3 islands (island sidecar), else HOST blocks
    // RENDER_STATS (SKATE3_GPU_TIMING / SKATE3_RENDER_STATS): sums over the stats window.
    bool render_stats = false;
    std::uint32_t stats_frames = 0;
    double stats_draw_calls = 0, stats_draw_items = 0, stats_map_triangles = 0, stats_map_ranges = 0, stats_visible_clusters = 0,
           stats_area_culled = 0, stats_blend_triangles = 0, stats_cull_ms = 0, stats_primitives = 0, stats_curtain_culled = 0, stats_anti = 0, stats_distance_culled = 0;
    VkQueryPool stats_pool = VK_NULL_HANDLE; // pipeline statistics: input-assembly primitives over the whole frame
    // ... and the opaque map draws' fragment shader invocations (RENDER_STATS map_fragments: over the internal size's pixels, the
    // map's overdraw; HOST measurement for custom maps' frame time, research/CUSTOM_MAPS.md "Drawing custom maps fast")
    VkQueryPool map_fragment_pool = VK_NULL_HANDLE;
    bool map_fragments_main_only = false; // SKATE3_MAP_FRAGMENTS=2
    std::array<bool, frames_in_flight> map_fragments_written{};
    double stats_map_fragments = 0, stats_pixels = 0;
    // Per-frame GPU time (timestamps, read_timing) and CPU recording time (acquire to submit) for the RENDER_STATS windows.
    double last_gpu_ms = 0, last_record_ms = 0, stats_gpu_ms = 0, stats_record_ms = 0;
    std::uint32_t stats_gpu_frames = 0;
    // SKATE3_CULL_AB=1 (HOST measurement): culling alternates off / on every RENDER_STATS window, so both modes share the run's
    // conditions (other GPU users, clocks); each line names its mode.
    bool cull_ab = false, ab_off = false;
    bool weather_ab = false; // ==== weather ==== SKATE3_WEATHER_AB=1: every other RENDER_STATS window without the weather (its frame cost)
    // SKATE3_PROXY_AB=1 (HOST measurement): the proxy world alternates off (every Pres cell in full detail) / on per RENDER_STATS window.
    bool proxy_ab = false;
    // ==== performance ==== SKATE3_EARLY_ALPHA=ab (HOST measurement): map.frag's early alpha test off every other RENDER_STATS window
    bool alpha_ab = false;
    // ==== performance ==== (research/PERFORMANCE.md section 17) the alpha-tested pre-pass: map_depth.frag writes the depth of the
    // alpha-tested fragments it can test exactly, the world pass draws those clusters (DrawCluster::alpha_prepass) with depth EQUAL.
    // SKATE3_ALPHA_PREPASS=0: off; =ab (HOST measurement): off every other RENDER_STATS window. alpha_prepass_frame: this frame's
    // (write_shadow_uniform: frame flags.z bit 4 for map_depth.frag)
    bool alpha_prepass_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_ALPHA_PREPASS") == 0 && v && *v == '0'; std::free(v); return !off; }();
    bool prepass_ab = false, alpha_prepass_frame = false;
    bool frame_cull = true; // this frame's effective FrameParams::frustum_cull
    bool map_host_islands = false; // the map's islands are a map pack's levels of detail (VisualMapData::host_islands)
    // HOST performance: HOST-block maps drawn nearest first (cull_clusters front_to_back); SKATE3_FRONT_TO_BACK=0 turns it off (A / B).
    bool host_front_to_back = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_FRONT_TO_BACK") == 0 && v && *v == '0'; std::free(v); return !off; }();
    // ==== proxy world ==== the map's Pres cell residency (VisualMapData::residency) and this frame's selection (select_residency).
    // While it is active the map draws through the culled ranges even without frustum culling (an unloaded cell is not drawn).
    MapResidency map_residency;
    ResidencyFrame residency_frame;
    bool map_residency_on = false;
    std::vector<WorldShadowBlock> world_shadow_resident; // this frame's world-shadow blocks of drawn sets
    double stats_resident_cells = 0, stats_proxy_sets = 0, stats_full_sets = 0, stats_residency_hidden = 0;
    std::array<bool, frames_in_flight> stats_written{};
    VkDescriptorSetLayout map_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool map_pool = VK_NULL_HANDLE;
    VkDescriptorSet map_set = VK_NULL_HANDLE; // the set of the frame being recorded (map_sets[frame], swapped in draw)
    std::array<VkDescriptorSet, frames_in_flight> map_sets{}; // one per frame in flight: stream swaps never touch a pending set
    // ==== texture limits ==== (HOST, 2026-12-03: a tester's Intel UHD 620 closed before its first frame, its driver lets a stage see 200
    // sampled images; the user: "make it dynamically work where it knows how much it can handles so a higher end machine doesnt miss
    // out") The map's texture array (set 0 binding 0, cubes binding 3) and the UI's image table (ui_set_layout binding 0) are one
    // descriptor array each. A device whose plain limits hold the map's fixed layout keeps plain sets, as before. A device below that
    // which offers more room for update-after-bind sampled images gets those two sets from update-after-bind pools, whose own limits
    // apply (VkPhysicalDeviceVulkan12Properties). texture_array_limit / texture_array_samplers: what either set may hold on this device.
    // SKATE3_SAMPLED_IMAGE_LIMIT=N (test aid) acts as a device whose plain limit is N.
    bool texture_arrays_uab = false;
    std::uint64_t texture_array_limit = 0, texture_array_samplers = 0;
    // The map's frame block (map.vert / map.frag ShadowFrame, a dynamic uniform buffer: frame / mark / character offsets) is set 1 of
    // map_layout: an update-after-bind set may hold no dynamic buffer. One set for every frame (the offset picks the frame's block).
    VkDescriptorSetLayout map_frame_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool map_frame_pool = VK_NULL_HANDLE;
    VkDescriptorSet map_frame_set = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> map_bind_sets() const { return {map_set, map_frame_set}; } // map_layout's sets 0 and 1
    void ensure_map_frame_set() {
        if (map_frame_set) return;
        const VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        sl.bindingCount = 1;
        sl.pBindings = &binding;
        check(vkCreateDescriptorSetLayout(device, &sl, nullptr, &map_frame_set_layout), "vkCreateDescriptorSetLayout(map frame block)");
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pi.maxSets = 1;
        pi.poolSizeCount = 1;
        pi.pPoolSizes = &size;
        check(vkCreateDescriptorPool(device, &pi, nullptr, &map_frame_pool), "vkCreateDescriptorPool(map frame block)");
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = map_frame_pool;
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &map_frame_set_layout;
        check(vkAllocateDescriptorSets(device, &ai, &map_frame_set), "vkAllocateDescriptorSets(map frame block)");
    } // (written by write_map_shadow_descriptors, once the frame block's buffer exists)
    // the layout flags of a set holding one of the big texture arrays (`arrays`: its bindings' flags, update-after-bind on those arrays)
    void texture_array_flags(VkDescriptorSetLayoutCreateInfo& info, VkDescriptorSetLayoutBindingFlagsCreateInfo& flags_info,
                             std::vector<VkDescriptorBindingFlags>& flags, const VkDescriptorSetLayoutBinding* bindings,
                             std::initializer_list<std::uint32_t> arrays) const {
        if (!texture_arrays_uab) return;
        flags.assign(info.bindingCount, 0);
        for (std::uint32_t i = 0; i < info.bindingCount; ++i)
            if (std::find(arrays.begin(), arrays.end(), bindings[i].binding) != arrays.end()) flags[i] = VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT;
        flags_info = {VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO};
        flags_info.bindingCount = info.bindingCount;
        flags_info.pBindingFlags = flags.data();
        info.pNext = &flags_info;
        info.flags |= VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT;
    }
    // the human reason a texture array does not fit this device (thrown: the playtest shows it in its message box)
    std::string texture_limit_problem(const char* what, std::uint64_t needed) const {
        return std::string("This graphics card (") + device_name + ") can use " + std::to_string(texture_array_limit) + " textures at once; " + what + " " +
               std::to_string(needed) + ".\n\nUpdate the graphics driver and try again. If that does not help, this card cannot run the game.";
    }
    bool bc_supported = false;
    std::map<VkFormat, bool> format_usable_cache;
    // ---- world texture streaming (stream_map_texture)
    struct StreamSlot { std::shared_ptr<const assets::GpuTexture> wanted, shown; Texture image; bool queued = false; };
    std::vector<StreamSlot> stream_slots;                       // by map texture id
    std::unordered_map<std::uint32_t, std::uint32_t> stream_cube_of; // map texture id -> environment cube element (binding 3)
    std::deque<std::uint32_t> stream_queue;
    std::array<std::vector<std::uint32_t>, frames_in_flight> stream_dirty; // slots whose binding-0 view changed, per set
    struct RetiredImage { Texture t; std::uint64_t at; };
    std::vector<RetiredImage> stream_retired;
    std::uint64_t stream_frame_counter = 0, stream_uploaded_last = 0, stream_uploaded_total = 0, stream_bytes = 0, map_texture_bytes = 0;
    std::array<Buffer, frames_in_flight> stream_staging{};
    std::array<void*, frames_in_flight> stream_staging_mapped{};
    struct PoolBlock { VkDeviceMemory memory = VK_NULL_HANDLE; VkDeviceSize size = 0; std::uint32_t type = 0; std::map<VkDeviceSize, VkDeviceSize> free; };
    std::vector<PoolBlock> stream_pool;
    // map textures: sub-allocated too (one vkAllocateMemory per texture ran Intel Arc out of host memory on Skate 2's 14k-texture
    // San Vanelona, user 2026-12-20; drivers cap allocations near 4096); an emptied block is freed
    std::vector<PoolBlock> map_texture_pool;
    VkPipelineLayout map_layout = VK_NULL_HANDLE;
    VkPipelineCache map_pipeline_cache=VK_NULL_HANDLE;
    std::size_t map_texture_capacity=0,map_cube_capacity=0;
    // ==== loading times ==== The map pipelines' descriptor layout used to be sized by each map (the texture count rounded up to a
    // power of two, the exact environment cube count), and the layout is part of every pipeline: each new size compiled all eleven
    // map pipelines again (~20 s with an empty cache, ~1 s from it) and added another 13.5 MB set to the cache file. One fixed layout
    // (map_fixed_slots textures, map_fixed_cubes cubes; the unused descriptors are white as before) serves every map that fits it, its
    // pipelines are compiled once, started when the renderer is created (prepare_map_pipelines) and kept for the renderer's life.
    // A map that does not fit takes the old per-map layout. HOST: no shader, pipeline state, draw or descriptor content changes.
    static constexpr std::size_t map_fixed_slots_wanted=16384,map_fixed_cubes_wanted=64;
    std::size_t map_fixed_slots=0,map_fixed_cubes=0; // 0: no fixed layout (the device limits are too small)
    enum MapPipeline : std::size_t {mp_char_opaque,mp_char_blend,mp_hair_back,mp_hair_front,mp_world_opaque,mp_world_blend,mp_foreground,
                                    mp_ghost_depth,mp_ghost_blend,mp_park_mask,mp_park_char_mark,mp_char_blend_depth,
                                    mp_reflect,mp_depth_prepass,mp_world_blend_add,mp_world_lean,mp_count}; // HOST mod Live Reflections: mp_reflect; ==== optimize ==== / Performance Mode: mp_depth_prepass; ==== glow cards ==== mp_world_blend_add
    struct PreparedMapPipelines {
        VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
        VkPipelineLayout layout = VK_NULL_HANDLE;
        std::future<std::array<VkPipeline, mp_count>> pending;
        std::chrono::steady_clock::time_point started{};
        bool stand_in = false; // ==== first boot ==== `pending` is the stand-in set (written before it is ready)
    } prepared_map;
    // ==== closing ==== (render/game_closing.hpp) a per-map layout's compile whose load was given up (the window closed while it
    // ran): kept here so the renderer's end knows of it (compiling) instead of the load's own future waiting in its destructor
    std::future<std::array<VkPipeline, mp_count>> load_compile_left;
    // ==== frame feature variants ==== (research/PERFORMANCE.md "Frame feature variants") copies of the map pipelines specialised to
    // leave out the map.frag feature blocks a frame has off (map.frag s3_frame_off, map_frame_off). map_base: the set without
    // (compile_map_pipelines' default); the pipelines in use (map_opaque_pipeline ...) are map_base's or a variant's. A variant compiles
    // on a background thread the first time its mask is needed (the base set draws meanwhile; the pipeline cache keeps it for the next
    // start) and is kept while the map pipeline layout lives. SKATE3_MAP_VARIANTS=0: the base set only.
    // ==== memory ==== (research/PERFORMANCE.md "Memory") a frame whose own mask has no set draws with the kept set that leaves out
    // the most blocks, all of them off this frame too (a subset of its mask: everything that set leaves out could not have run), and
    // its own mask compiles only once it has held map_variant_settle_covered frames. The driver needs ~1 GB of memory for each
    // compile of the 1.2 M-word map.frag, and a user's session with weather / time of day met a new mask every few minutes: two
    // threads compiling for most of the session and 8 sets kept took it past 10 GB. Now 4 sets; a compile's workers follow the free
    // memory (map_variant_workers: one thread, the RAM fix's first choice, left a new build on the base set for minutes).
    // ==== program census ==== (research/SHADER_LEAN.md 31) the world programs a set is compiled with: bit (program id modulo 256),
    // map.frag's s3_programs constants. map_programs: the ones this map's materials name (upload_visual_map: bank words 24 and 27);
    // a frame's set is compiled for those alone (the driver's compile is as long as the programs in it), and a kept set serves a
    // frame only if it holds them all. The base set and the stand-in hold every program (all ones: no constants passed, as before).
    // SKATE3_PROGRAM_CENSUS=0: every set with every program (the compile before).
    using ProgramBits = std::array<std::uint32_t, 8>;
    static constexpr ProgramBits all_programs{~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
    static bool programs_cover(const ProgramBits& have, const ProgramBits& want) {
        for (std::size_t i = 0; i < have.size(); ++i) if (want[i] & ~have[i]) return false;
        return true;
    }
    static int programs_missing(const ProgramBits& have, const ProgramBits& want) {
        int n = 0;
        for (std::size_t i = 0; i < have.size(); ++i) n += std::popcount(want[i] & ~have[i]);
        return n;
    }
    // ==== park census ==== (research/SHADER_LEAN.md 32) [0] the programs a frame outside a skate park can run, [1] a park
    // frame's (map.frag: park_flags.x picks a material's `skatepark` program, bank word 27, over its `default` one, word 24).
    // A mask's bit 30 says which (map_frame_off).
    static constexpr std::uint32_t off_park_frame = 1u << 30, off_plain_frame = 1u << 31; // map.frag S3_NO_PLAIN_CHARACTERS / S3_NO_PARK_CHARACTERS
    std::array<ProgramBits, 2> map_programs{all_programs, all_programs};
    const ProgramBits& programs_for(std::uint32_t off) const { return map_programs[(off & off_park_frame) ? 1 : 0]; }
    // ==== quick set ==== (research/SHADER_LEAN.md 32) the few programs that shade most of the static world's triangles (eight at
    // most, nine tenths of the triangles): behind the stand-in they are compiled as a set of their own beside the frame's whole
    // one, ready in a fraction of its time, and drawn as the nearest kept set until it is (select_map_variant). The materials of
    // the other programs stay on the plain path meanwhile. The same bits as the census: no quick set for this map.
    // SKATE3_QUICK_SET=0: none.
    std::array<ProgramBits, 2> map_quick_programs{all_programs, all_programs};
    const ProgramBits& quick_programs_for(std::uint32_t off) const { return map_quick_programs[(off & off_park_frame) ? 1 : 0]; }
    bool quick_set_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_QUICK_SET") == 0 && v && *v == '0'; std::free(v); return !off; }();
    bool program_census_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_PROGRAM_CENSUS") == 0 && v && *v == '0'; std::free(v); return !off; }();
    struct MapVariant { std::uint32_t off = 0; std::array<VkPipeline, mp_count> pipelines{}; std::uint64_t used = 0; ProgramBits programs = all_programs; };
    static constexpr std::size_t map_variants_max = 4;
    std::array<VkPipeline, mp_count> map_base{};
    // ==== first boot ==== (research/SHADER_LEAN.md 9) map_base is the stand-in set (compile_map_pipelines stand_in): the start-up
    // compile found no whole set in the pipeline cache, so the game started on one with no translated program (seconds, not a
    // minute) and the whole base set compiles behind it (select_map_variant, map_pending `base`), swapped in when ready.
    bool map_base_stand_in = false;
    std::vector<MapVariant> map_variants;
    // ==== compile slots ==== (research/SHADER_LEAN.md 31) the set compiles running: `ahead` a remembered mask's (not this
    // frame's, from the cache only), `base` the whole base set's behind the stand-in (`off`: its game bits). select_map_variant
    // starts them (map_compile_slots at once) and takes each one's result.
    struct MapPending {
        std::future<std::array<VkPipeline, mp_count>> result;
        std::uint32_t off = 0;
        bool ahead = false, base = false;
        ProgramBits programs = all_programs;
        std::chrono::steady_clock::time_point started{};
    };
    std::vector<MapPending> map_pending;
    std::uint32_t post_effects_logged = ~0u; // the POST_EFFECTS line's last set
    bool map_variants_failed = false;
    std::uint32_t frame_off = 0;  // this frame's s3_frame_off (write_shadow_uniform)
    // A mask compiles once it has held for map_variant_settle frames (the mods' settings arrive a few frames after the start: no
    // compile for the masks in between). The masks of earlier runs (map_variant_list) compile first, from the pipeline cache.
    static constexpr std::uint32_t map_variant_settle = 90;
    static constexpr std::uint32_t map_variant_settle_covered = 1800; // a kept subset set draws meanwhile (~30 s at 60 fps)
    std::uint32_t frame_off_settled = 0, frame_off_frames = 0;
    std::deque<std::uint32_t> map_variant_queue;
    bool map_variant_list_read = false;
    std::uint32_t map_variant_in_use = 0; // the MAP_VARIANT using line: printed when it changes
    bool map_variant_in_use_exact = true; // ... or when the set in use stops / starts being the frame's own mask's
    bool map_variant_in_use_nearest = false; // ... or the nearest kept set in the stand-in's place (select_map_variant)
    // ==== shader notice ==== (user 2026-12-17: "if it was just shader compilation thats fine but you need to report that to the user
    // maybe add a loading bar when shaders are compiling") what VulkanRenderer::shader_compile_progress gives the host: -1 while the
    // frame's own shaders draw (or a set that holds all of them); else a simpler picture is up (the start-up set, or the nearest
    // kept set) until a set has compiled: 0..1, how far along by the time the last compile of its kind took (an estimate: the
    // driver's compile reports no progress; 0 while it waits for its turn). Written by the drawing thread, read by the host's.
    std::atomic<float> map_compile_notice{-1.f};
    std::array<double, 2> map_compile_estimate_ms{60000.0, 180000.0}; // a frame's set, the whole base set
    std::uint64_t map_variant_clock = 0;  // select_map_variant calls: MapVariant::used
    bool map_sun_lit = false;     // the map has FLAG_HOST_SUN_LIT materials: host_dynamic is not the frame's alone
    // ==== performance ==== (2026-12-11, research/PERFORMANCE.md section 16) the map's material census: a map.frag block that needs a
    // material flag no material of the map (and of a live model) has cannot run on any pixel, so map_frame_off leaves it out of the
    // frame's variant (the picture is the same). Surface Detail (host_detail: custom / Skater XL maps only) alone held the world
    // shader at 168 registers instead of 128 and the character shader at 247 instead of 168. SKATE3_MAP_CENSUS=0: the old masks.
    bool map_host_detail = false; // the map has visual_material_flags::host_detail materials (map.frag OFF_DETAIL can run)
    bool map_skate1_programs = false, map_skate2_programs = false; // ==== per-game programs ==== VisualMapData's (map_frame_off)
    // The base set too is compiled without the programs of a game the map in hand does not need (the same bits of s3_frame_off):
    // map_base_off = the bits the present base set was compiled with (0: all games, or the stand-in set), map_base_want_off = the
    // bits a new one takes: the present map's (0x6000000 = Skate 3's programs alone; a set with more games than the map needs
    // stays). Never every game's at once: that set took a quarter of an hour to compile. research/SHADER_LEAN.md 27.
    static constexpr std::uint32_t map_game_bits = 0x6000000u;
    std::uint32_t map_base_off = 0, map_base_want_off = map_game_bits;
    bool map_census_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_MAP_CENSUS") == 0 && v && *v == '0'; std::free(v); return !off; }();
    // compile_map_pipelines' variant mask for the make_pipeline calls of its worker threads (nullptr: none)
    static inline thread_local const VkSpecializationInfo* map_fragment_specialization = nullptr;
    // ==== memory ==== this thread's make_pipeline calls take the pipeline from the cache or return VK_NULL_HANDLE (no compile)
    static inline thread_local bool map_cache_only = false;
    // ==== performance ==== (research/PERFORMANCE.md section 17) make_pipeline on this thread: depth write and compare dynamic (as a
    // linked pipeline's are, from its fragment library) for the world opaque and lean pipelines, so the world pass can draw the
    // alpha pre-pass's clusters with depth EQUAL; recorded with their own states for bind_map_pipeline
    static inline thread_local bool map_dynamic_depth = false;
    bool pipeline_cache_control = false; // VkPhysicalDeviceVulkan13Features::pipelineCreationCacheControl enabled
    // ==== shader libraries ==== (research/PERFORMANCE.md "Shader libraries") VK_EXT_graphics_pipeline_library: compile_map_pipelines
    // compiles each of the two heavy map fragment shaders once a set, as a fragment-shader library, and every map pipeline that uses
    // it links it with a small library of its own states (make_pipeline): 2 driver compiles of the map shader a set instead of 12.
    // The shared library cannot hold a depth state of its own (the pipelines that share it differ in depth write and compare): those
    // two are dynamic in it, and bind_map_pipeline sets them from the pipeline's record here. A library lives as long as the last
    // pipeline linked from it (destroy_map_pipeline).
    bool pipeline_libraries = false; // the extension (with fast linking) enabled; SKATE3_PIPELINE_LIBRARIES=0: whole compiles
    // ==== shader safety ==== (2026-12-10, a tester on the build with the shader libraries and the every-thread compile: "new version
    // insta crashes and my graphics driver gives crash report now", exit 0xC0000005; user: "it did touch the renderer you changed
    // shader compilation") Neither was tried on any card but an NVIDIA one, and a driver that faults in them takes the game down at the
    // start-up compile. So:
    //  - the shader libraries are used on NVIDIA only (SKATE3_PIPELINE_LIBRARIES=1 asks for them on any card that offers fast linking,
    //    =0 never);
    //  - local/cache/shader-compile-running-<process id>.txt exists while the device is made and while any map pipeline compile runs
    //    (shader_guard_enter / _leave, process-wide; a closing game drops it). Found at a later start with its process gone, that game
    //    ended inside the driver's work: local/cache/shader-safe-mode.txt is written for this GPU + driver, and while it holds (a new
    //    driver tries again) the game compiles as the build before them did: no shader libraries, half the hardware threads at
    //    start-up, one for a variant. (One file a process: two games at once, or a second renderer in one, are no crash.)
    bool shader_safe_mode = false;
    static inline std::mutex shader_guard_lock;
    static inline int shader_guard_count = 0;
    static std::filesystem::path shader_cache_folder() { return std::filesystem::path("local/cache"); }
    static std::filesystem::path shader_guard_file() {
        return shader_cache_folder() / ("shader-compile-running-" + std::to_string(GetCurrentProcessId()) + ".txt");
    }
    static std::filesystem::path shader_safe_file() { return shader_cache_folder() / "shader-safe-mode.txt"; }
    static void shader_guard_enter(const std::string& what) {
        std::lock_guard lock(shader_guard_lock);
        if (shader_guard_count++ != 0 || game_closing()) return;
        std::error_code ec;
        skate3::io::create_directories(shader_cache_folder(), ec);
        skate3::io::ofstream file(shader_guard_file());
        file << what << '\n';
    }
    static void shader_guard_leave() {
        std::lock_guard lock(shader_guard_lock);
        if (shader_guard_count > 0 && --shader_guard_count == 0) { std::error_code ec; skate3::io::remove(shader_guard_file(), ec); }
    }
    static void shader_guard_drop() { // the game is closing: a compile it leaves running is no crash
        std::lock_guard lock(shader_guard_lock);
        std::error_code ec;
        skate3::io::remove(shader_guard_file(), ec);
    }
    // At the device pick, before anything of this start touches the driver: a guard left by a game that is gone (a fault inside the
    // driver's work) turns safe mode on for this GPU + driver; a safe-mode file for another driver is dropped (the new driver tries
    // the fast way).
    void read_shader_safe_mode(const VkPhysicalDeviceProperties& props) {
        const std::string key = std::to_string(props.vendorID) + "-" + std::to_string(props.deviceID) + "-" + std::to_string(props.driverVersion);
        const auto running = [](unsigned long pid) {
            if (pid == GetCurrentProcessId()) return true;
            HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, static_cast<DWORD>(pid));
            if (!process) return GetLastError() == ERROR_ACCESS_DENIED; // (there, but not ours to open)
            const bool alive = WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
            CloseHandle(process);
            return alive;
        };
        std::error_code ec;
        std::string what;
        static constexpr std::string_view kPrefix = "shader-compile-running-";
        for (const auto& entry : skate3::io::directory_iterator(shader_cache_folder(), ec)) {
            const std::string name = entry.path().filename().string();
            if (!name.starts_with(kPrefix) || !name.ends_with(".txt")) continue;
            if (running(std::strtoul(name.c_str() + kPrefix.size(), nullptr, 10))) continue;
            const auto guard = shader_cache_folder() / name;
            { skate3::io::ifstream file(guard); std::getline(file, what); }
            if (what.empty()) what = "the driver's work";
            skate3::io::remove(guard, ec);
        }
        if (!what.empty()) {
            skate3::io::ofstream safe(shader_safe_file());
            safe << key << '\n' << "the game ended during: " << what << '\n';
            std::cout << "SHADER_SAFE_MODE a game ended during \"" << what << "\": safe compiles from now on with this driver ("
                      << shader_safe_file().generic_string() << ")\n";
        }
        if (skate3::io::exists(shader_safe_file(), ec)) {
            std::string saved;
            { skate3::io::ifstream safe(shader_safe_file()); std::getline(safe, saved); }
            if (saved == key) shader_safe_mode = true;
            else { skate3::io::remove(shader_safe_file(), ec); std::cout << "SHADER_SAFE_MODE dropped: another GPU or driver than the one it was for\n"; }
        }
        std::cout << "SHADER_SAFE_MODE " << (shader_safe_mode ? "on: no shader libraries, half the threads at start-up, one for a variant (delete "
                                                               + shader_safe_file().generic_string() + " to try the fast way)" : std::string("off")) << '\n';
    }
    using PipelineLibrary = std::shared_ptr<VkPipeline_T>;
    // (words, spec): the shader and its specialisation (the lean world pipeline's differs from the set's: mp_world_lean)
    struct MapFragmentLibrary { const std::uint32_t* words = nullptr; std::shared_future<PipelineLibrary> library; const VkSpecializationInfo* spec = nullptr; };
    static inline thread_local const std::array<MapFragmentLibrary, 3>* map_fragment_libraries = nullptr; // compile_map_pipelines' workers
    struct LinkedPipeline { PipelineLibrary fragment, rest; VkBool32 depth_write = VK_TRUE; VkCompareOp depth_compare = VK_COMPARE_OP_GREATER_OR_EQUAL; };
    std::mutex linked_lock;
    std::unordered_map<VkPipeline, LinkedPipeline> linked_pipelines;
    std::atomic<bool> any_linked{false};
    PipelineLibrary own_library(VkPipeline library) const {
        return PipelineLibrary(library, [d = device](VkPipeline l) { vkDestroyPipeline(d, l, nullptr); });
    }
    // A map pipeline: linked from libraries or whole. Its record goes first (a new pipeline cannot reuse the handle while it is
    // still alive), then the pipeline, then its libraries when no other pipeline holds them.
    void destroy_map_pipeline(VkPipeline pipeline) {
        if (!pipeline) return;
        LinkedPipeline gone;
        {
            std::lock_guard lock(linked_lock);
            const auto it = linked_pipelines.find(pipeline);
            if (it != linked_pipelines.end()) { gone = std::move(it->second); linked_pipelines.erase(it); }
        }
        vkDestroyPipeline(device, pipeline, nullptr);
    }
    // ==== performance ==== the pipeline's depth write / compare are dynamic (linked, or made with map_dynamic_depth)
    bool map_dynamic_depth_pipeline(VkPipeline pipeline) {
        if (!pipeline || !any_linked.load(std::memory_order_acquire)) return false;
        std::lock_guard lock(linked_lock);
        return linked_pipelines.contains(pipeline);
    }
    // Binds a map pipeline; a linked one also gets its depth write / compare (dynamic in the shared fragment library).
    void bind_map_pipeline(VkCommandBuffer cb, VkPipeline pipeline) {
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        if (!any_linked.load(std::memory_order_acquire)) return;
        VkBool32 write = VK_TRUE;
        VkCompareOp compare = VK_COMPARE_OP_GREATER_OR_EQUAL;
        {
            std::lock_guard lock(linked_lock);
            const auto it = linked_pipelines.find(pipeline);
            if (it == linked_pipelines.end()) return;
            write = it->second.depth_write;
            compare = it->second.depth_compare;
        }
        vkCmdSetDepthWriteEnable(cb, write);
        vkCmdSetDepthCompareOp(cb, compare);
    }
    struct RetainedMapPipelines {
        VkPipeline opaque{},blend{},hair_back{},hair_front{};
        VkPipelineLayout layout{};
        VkDescriptorSetLayout descriptors{};
        VkPipeline char_opaque{},char_blend{},char_blend_depth{}; // the character variant's (map shader variants)
        VkPipeline park_foreground{},park_mask{},park_char_mark{},ghost_depth{},ghost_blend{}; // built on the same layout
        VkPipeline reflect{}; // HOST mod Live Reflections
        VkPipeline depth_prepass{}; // ==== optimize ==== / ==== performance mode ====
    };
    std::map<std::pair<std::size_t,std::size_t>,RetainedMapPipelines> retained_map_pipelines;
    void destroy_retained_map_pipelines(RetainedMapPipelines& p){
        for(auto pipeline:{p.opaque,p.blend,p.hair_back,p.hair_front,p.char_opaque,p.char_blend,p.char_blend_depth,p.park_foreground,p.park_mask,p.park_char_mark,p.ghost_depth,p.ghost_blend,p.reflect,p.depth_prepass})
            destroy_map_pipeline(pipeline);
        forget_map_layout(p.layout);
        if(p.layout)vkDestroyPipelineLayout(device,p.layout,nullptr);
        if(p.descriptors)vkDestroyDescriptorSetLayout(device,p.descriptors,nullptr);
        p={};
    }
    // Map shader variants: map_opaque / map_blend (and the park / ghost pipelines below) are built from the world variant and draw
    // the map and prop buffers; char_opaque / char_blend and the hair passes from the character variant draw the actor and board ranges.
    VkPipeline map_opaque_pipeline = VK_NULL_HANDLE, map_blend_pipeline = VK_NULL_HANDLE;
    // ==== performance ==== (research/PERFORMANCE.md section 16) the set's lean world opaque pipeline (mp_world_lean: map.frag with
    // S3_CLASS_* too), drawn for the ranges without DrawCluster::full_class when this frame's cull split them (map_opaque_split)
    VkPipeline map_lean_pipeline = VK_NULL_HANDLE;
    bool map_opaque_split = false;
    bool map_alpha_split = false; // ==== performance ==== this frame's cull split the ranges by DrawCluster::alpha_prepass (Range::alpha)
    bool map_lean_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_LEAN_WORLD") == 0 && v && *v == '0'; std::free(v); return !off; }();
    VkPipeline char_opaque_pipeline = VK_NULL_HANDLE, char_blend_pipeline = VK_NULL_HANDLE;
    VkPipeline char_blend_depth_pipeline = VK_NULL_HANDLE; // TU3 cac_alpha: blend 8307DE98 + depth write 8307DDAC
    VkPipeline hair_back_faces = VK_NULL_HANDLE, hair_front_faces = VK_NULL_HANDLE;
    // ==== hair depth ==== (HOST, user 2026-12-01: "rewrite the shader so it actually does zdepth checks on hair so they dont overlap")
    // The hair range in three passes: the strands' solid core first, opaque WITH depth write (the char blend-depth pipeline; map.frag
    // pc.mode.w == 2 keeps alpha 0.7 and up), then TU3's two blended passes (far faces, then near) with a strict depth test, so only the
    // soft edges and what lies in front of the core blend. Before, the blended passes wrote no depth and a card behind painted over the
    // one in front when it came later in the mesh. `push`: the range's push constants (put back after). `draw`: the range's draw.
    // HOST diagnostic SKATE3_HAIR_CORE=0: no core pass (the A / B of the change; the blended passes keep their strict test).
    // ==== performance mode ==== hair (user 2026-12-09: "performance mode can we change the hair to render with a harsh threshold
    // alpha"): one pass on the core pipeline (depth write), map.frag cuts the strands at alpha 0.5 and draws them opaque (pc.mode.w
    // 3), no blended passes. Before, the simple shader had no cut in the core pass: it blended every card at its own alpha and wrote
    // depth over all of it (thin, patchy strands with a grey fringe; the blended passes then found nothing in front of it).
    // SKATE3_PERFORMANCE_HAIR=0: the old way; =ab: the two by turns, a GPU_PASSES window (120 frames) each, the line says which.
    int performance_hair = -1; // 0 the old way, 1 the cut, 2 by turns
    std::uint64_t performance_hair_frames = 0; // drawn frames (by turns without GPU_PASSES)
    bool performance_hair_cut() {
        if (performance_hair < 0) {
            char* e = nullptr;
            std::size_t n = 0;
            performance_hair = 1;
            if (_dupenv_s(&e, &n, "SKATE3_PERFORMANCE_HAIR") == 0 && e) {
                if (*e == '0') performance_hair = 0;
                else if (std::strcmp(e, "ab") == 0) performance_hair = 2;
            }
            std::free(e);
        }
        if (performance_hair != 2) return performance_hair == 1;
        return (passes_pool ? passes_windows : performance_hair_frames / 120) % 2 == 0;
    }
    template <class Draw> void hair_passes(VkCommandBuffer cb, const PushConstants& push, VkShaderStageFlags stages, Draw&& draw) {
        static const bool core = [] { char* e = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&e, &n, "SKATE3_HAIR_CORE") == 0 && e && *e == '0'; std::free(e); return !off; }();
        PushConstants pass = push;
        if (char_blend_depth_pipeline && host_performance_mode() && performance_hair_cut()) { // ==== performance mode ==== (above)
            pass.mode[3] = 3u;
            bind_map_pipeline(cb, char_blend_depth_pipeline);
            vkCmdPushConstants(cb, map_layout, stages, 0, sizeof pass, &pass);
            draw();
            vkCmdPushConstants(cb, map_layout, stages, 0, sizeof push, &push);
            return;
        }
        if (char_blend_depth_pipeline && core) {
            pass.mode[3] = 2u;
            bind_map_pipeline(cb, char_blend_depth_pipeline);
            vkCmdPushConstants(cb, map_layout, stages, 0, sizeof pass, &pass);
            draw();
        }
        pass.mode[3] = 0u;
        vkCmdPushConstants(cb, map_layout, stages, 0, sizeof pass, &pass);
        bind_map_pipeline(cb, hair_back_faces);
        draw();
        bind_map_pipeline(cb, hair_front_faces);
        draw();
        vkCmdPushConstants(cb, map_layout, stages, 0, sizeof push, &push);
    }
    // skate.Park item states: `foreground` pass 0 (depth ALWAYS + write, back faces culled; pass 1 is map_opaque_pipeline) and
    // the 0x14D5E4F4 stencil mark (park_mask.frag, single-sampled into blur_images[1]); park_edge_pipeline is the edge pass.
    VkPipeline park_foreground_pipeline = VK_NULL_HANDLE, park_mask_pipeline = VK_NULL_HANDLE, park_edge_pipeline = VK_NULL_HANDLE;
    // Post-effect set 286 (park worlds; park_postfx.frag, research/park_editor/remaining.md 6.2.4): [0] the offscreen target
    // (PostFX+0xEC, visualfx output, full size), [1] / [2] the DOF target (PostFX+0x1F0 = +0x1F4, half size; Xenos resolves into
    // the texture it reads, the port ping-pongs). park_depth_*: the single-sampled depth the passes read when the scene is
    // multisampled (the scene pass resolves into it); single-sampled scenes read depth_image itself.
    std::array<VkImage, 3> park_post_images{};
    std::array<VkDeviceMemory, 3> park_post_memory{};
    std::array<VkImageView, 3> park_post_views{};
    Extent park_post_half{};
    VkImage park_depth_image = VK_NULL_HANDLE;
    VkDeviceMemory park_depth_memory = VK_NULL_HANDLE;
    VkImageView park_depth_view = VK_NULL_HANDLE;
    VkResolveModeFlagBits park_depth_resolve = VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
    VkSampler park_point_sampler = VK_NULL_HANDLE;
    VkDescriptorSetLayout park_post_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool park_post_pool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 5> park_post_sets{}; // per stage: visualfx, downsample, tap9dofMotionBlur, tap9dof, uber
    VkPipelineLayout park_post_layout = VK_NULL_HANDLE;
    VkPipeline park_post_pipeline = VK_NULL_HANDLE;
    // HOST ambient occlusion (FrameParams::ambient_occlusion, ambient_occlusion.frag): two half-size R16G16 targets (occlusion,
    // distance), the sets [0] (depth, ao_images[1]) and [1] (depth, ao_images[0]), a pipeline for the half-size stages and one that
    // multiplies the scene by the result. The depth: depth_image when single-sampled, else the scene pass's resolve (park_depth_image).
    std::array<VkImage, 2> ao_images{};
    std::array<VkDeviceMemory, 2> ao_memory{};
    std::array<VkImageView, 2> ao_views{};
    Extent ao_half{};
    VkDescriptorSetLayout ao_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool ao_pool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 2> ao_sets{};
    VkPipelineLayout ao_layout = VK_NULL_HANDLE;
    VkPipeline ao_pipeline = VK_NULL_HANDLE, ao_multiply_pipeline = VK_NULL_HANDLE;
    std::uint32_t ao_frame_counter = 0;
    // ==== depth of field ==== (HOST, the Graphics Overhaul's; depth_of_field.frag): two half-size RGBA16F targets (the picture, the blur
    // amount in alpha); sets [0] (depth, colour_image) [1] (depth, dof_images[0]) [2] (depth, dof_images[1]); the half-size pipeline and
    // the composite (alpha blended over colour_image). The depth as for the ambient occlusion.
    std::array<VkImage, 2> dof_images{};
    std::array<VkDeviceMemory, 2> dof_memory{};
    std::array<VkImageView, 2> dof_views{};
    Extent dof_half{};
    VkDescriptorSetLayout dof_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool dof_pool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, 3> dof_sets{};
    VkPipelineLayout dof_layout = VK_NULL_HANDLE;
    VkPipeline dof_pipeline = VK_NULL_HANDLE, dof_composite_pipeline = VK_NULL_HANDLE;
    // ==== sun rays ==== (HOST, sun_rays.frag): the same stages on the depth of field's targets, sets and layout, before it
    VkPipeline rays_pipeline = VK_NULL_HANDLE, rays_composite_pipeline = VK_NULL_HANDLE;
    // ==== god rays ==== (HOST, god_rays.frag): the same stages again, with a sun shadow map of their own at binding 2 (the map's casters,
    // leaves cut out, god_ray_half metres round the camera; made when the rays are first on, redrawn only when the camera has moved on a
    // grid cell, the sun or the casters have changed). The retail shadow maps are not touched.
    static constexpr std::uint32_t god_ray_size = 2048;
    static constexpr float god_ray_half = 60.f, god_ray_snap = 8.f;
    struct GodRayPush { float ivp[16]; float rows[3][4]; float b[4]; }; // b: size, stage, the packed colour and strength
    static_assert(sizeof(GodRayPush) == 128);
    VkPipeline god_ray_pipeline = VK_NULL_HANDLE, god_ray_composite_pipeline = VK_NULL_HANDLE;
    VkImage god_ray_image = VK_NULL_HANDLE;
    VkDeviceMemory god_ray_memory = VK_NULL_HANDLE;
    VkImageView god_ray_ds_view = VK_NULL_HANDLE, god_ray_depth_view = VK_NULL_HANDLE;
    struct GodRayMap {
        bool valid = false, redraw = false;
        Vec3 centre{}, sun{};
        std::uint64_t geometry = 0;
        std::vector<std::uint8_t> sets; // the drawn residency sets
        Mat4 caster{};
        std::array<std::array<float, 4>, 3> rows{};
        std::vector<CullRun> runs;
    } god_ray_map;
    GodRayPush god_ray_push{};
    bool god_rays_now = false;
    // ==== lamp rays ==== (HOST, lamp_rays.frag) the God Rays at night: shafts under the street lamps nearest the camera. The god ray
    // image then holds 4 x 4 downward depth tiles, one a lamp (redrawn only when the chosen lamps or the casters change).
    static constexpr std::size_t lamp_ray_count = 16;
    static constexpr std::uint32_t lamp_ray_tile = god_ray_size / 4;
    static constexpr float lamp_ray_tan = 2.747f, lamp_ray_near = 0.5f, lamp_ray_far = 20.f, lamp_ray_reach = 45.f;
    struct LampRayUniform { float lamp[lamp_ray_count][5][4]; std::uint32_t count[4]; }; // lamp_rays.frag Lamps
    struct LampRaySource { std::array<float, 4> at, dir; std::uint32_t colour; }; // write_shadow_uniform's lamps, nearest first
    std::vector<LampRaySource> lamp_ray_sources;
    struct LampRayMap {
        bool valid = false, redraw = false;
        std::uint64_t geometry = 0;
        std::vector<std::uint8_t> sets;
        std::vector<std::array<float, 6>> key; // the tiles' lamps: position and axis
        std::array<std::array<float, 16>, lamp_ray_count> caster{};
        std::array<std::vector<CullRun>, lamp_ray_count> runs;
    } lamp_ray_map;
    LampRayUniform lamp_ray_data{};
    Buffer lamp_ray_uniform;
    VkPipeline lamp_ray_pipeline = VK_NULL_HANDLE, lamp_ray_composite_pipeline = VK_NULL_HANDLE;
    bool lamp_rays_now = false;
    VkPipeline park_char_mark_pipeline = VK_NULL_HANDLE; // with the map pipelines (map_layout)
    // ==== DMO ghost ==== `ghost` 0xEFCD14BE of the dynamicobject effect (DynamicPropRanges::ghost_first): pass 0 depth only, pass 1
    // the alpha blend (with the map pipelines, map_layout)
    VkPipeline dmo_ghost_depth_pipeline = VK_NULL_HANDLE, dmo_ghost_blend_pipeline = VK_NULL_HANDLE;
    Buffer park_post_uniforms;
    void* park_post_mapped = nullptr;
    std::array<double, 16> park_prev_view_projection{};
    bool park_prev_valid = false;
    bool colour_grade_enabled = true; // ==== colour grade toggle ==== VulkanRenderer::set_colour_grade_enabled
    bool park_prev_from_tick = false; // the previous frame drew the host's tick camera (FrameParams::has_motion_previous)
    // HOST diagnostic (SKATE3_GPU_CHECKPOINTS=1): VK_NV_device_diagnostic_checkpoints marks draw()'s passes; on a device loss the
    // queue's last markers are printed (GPU_CHECKPOINT lines) to name the frame and pass that hung or faulted.
    PFN_vkCmdSetCheckpointNV cmd_set_checkpoint = nullptr;
    // HOST diagnostic (SKATE3_SHADER_STATS=1, research/PERFORMANCE.md "Shader statistics"): VK_KHR_pipeline_executable_properties,
    // the driver's own figures (registers, spills, instructions) for each large pipeline make_pipeline creates.
    PFN_vkGetPipelineExecutablePropertiesKHR get_pipeline_executables = nullptr;
    PFN_vkGetPipelineExecutableStatisticsKHR get_pipeline_statistics = nullptr;
    PFN_vkGetQueueCheckpointDataNV get_checkpoint_data = nullptr;
    std::uint64_t checkpoint_frame = 0;
    VkDescriptorSetLayout ui_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool ui_pool = VK_NULL_HANDLE;
    VkDescriptorSet ui_set = VK_NULL_HANDLE;
    VkPipelineLayout ui_layout = VK_NULL_HANDLE;
    VkPipeline ui_pipeline = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> ui_vertices{};
    // ==== TAS tools ==== (HOST) UI drawn straight into a swapchain image (FrameParams::window, the second window's FrameParams::aux):
    // the UI pipeline made for that swapchain's format when first needed (dropped with the UI pipelines), and their vertices.
    std::vector<std::pair<VkFormat, VkPipeline>> ui_format_pipelines;
    std::array<Buffer, frames_in_flight> window_ui_vertices{}, aux_ui_vertices{};
    std::array<float, 4> present_area{0.f, 0.f, 1.f, 1.f}; // set_present_area (host thread): presented_rect's part of the window
    // The second window ("Pop out"): its surface, swapchain and semaphores (set_aux_window / clear_aux_window, host thread, no draw
    // in flight); its swapchain is (re)made in draw when dirty or resized.
    struct AuxWindow {
        VkSurfaceKHR surface = VK_NULL_HANDLE;
        VkSwapchainKHR swapchain = VK_NULL_HANDLE;
        VkFormat format = VK_FORMAT_UNDEFINED;
        VkExtent2D extent{};
        std::vector<VkImage> images;
        std::vector<VkImageView> views;
        std::vector<VkSemaphore> finished; // one per image
        std::array<VkSemaphore, frames_in_flight> available{};
        bool dirty = true;
    } aux;
    VkPipelineLayout ribbon_layout = VK_NULL_HANDLE; // visual-indicator ribbons (set 0 = the APT texture table)
    VkPipeline ribbon_blend = VK_NULL_HANDLE, ribbon_add = VK_NULL_HANDLE;
    VkPipeline particle_pipeline = VK_NULL_HANDLE; // RibbonProgram::particle: lionREC `default` (ribbon layout / vertex shader)
    // skate.Park location ribbons (RibbonProgram::spline_*): set 0 the APT table, set 1 the stencil-128 mark (blur_sets[1]);
    // [program - 1][depth-stencil: 0 = 8307DDE4 / 8307DDF0 (the mask in the push constants), 1 = 8307DDB8]; ribbon_mark_pipeline
    // writes the foreground ones' stencil 128 into the colour mark (single-sampled, ribbon_layout).
    VkPipelineLayout ribbon_spline_layout = VK_NULL_HANDLE;
    VkPipeline ribbon_spline_pipelines[2][2]{};
    VkPipeline ribbon_mark_pipeline = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> ribbon_vertices{};
    VkPipeline gizmo_pipeline = VK_NULL_HANDLE;             // the skate.Park axis gizmo pass (ribbon layout / shaders)
    std::array<Buffer, frames_in_flight> gizmo_vertices{};
    VkPipeline overlay_pipeline = VK_NULL_HANDLE;           // ==== replay-camera-menu ==== FrameParams::scene_overlay
    std::array<Buffer, frames_in_flight> overlay_vertices{};
    std::array<Buffer, frames_in_flight> backdrop_vertices{}; // ==== skater photo ==== FrameParams::backdrop
    // TU3's spline_defaultVS (RibbonBatch::spline_block, ribbon_spline.vert): set 2 = the frame's SplineBlock storage buffer;
    // the same [program - 1][foreground] pipelines as above as triangle strips, and the strip version of the stencil-128 mark.
    VkDescriptorSetLayout spline_block_set_layout = VK_NULL_HANDLE;
    VkDescriptorPool spline_block_pool = VK_NULL_HANDLE;
    std::array<VkDescriptorSet, frames_in_flight> spline_block_sets{};
    std::array<Buffer, frames_in_flight> spline_blocks{};
    VkPipelineLayout ribbon_spline_vs_layout = VK_NULL_HANDLE;
    VkPipeline ribbon_spline_vs_pipelines[2][2]{};
    VkPipeline ribbon_spline_vs_mark_pipeline = VK_NULL_HANDLE;
    // HOST (Graphics Overhaul's Neon Indicators, HostLighting::neon_indicators): each location ribbon's curve as a glowing tube
    // (ribbon_tube.vert / .frag) in ribbon_spline_vs_layout, drawn after every ribbon pass, then their bloom shells.
    VkPipeline ribbon_tube_pipeline = VK_NULL_HANDLE;
    VkPipeline ribbon_tube_bloom_pipeline = VK_NULL_HANDLE; // the tubes' bloom shells: additive, depth tested, no depth write
    // HOST neon paths (FrameParams::neon_paths): their tubes from the CPU (append_neon_path) in neon_path_layout (set 0 = the UI
    // textures; push = RibbonPush + the camera and the bloom), shaded and bloomed as the tubes above.
    VkPipelineLayout neon_path_layout = VK_NULL_HANDLE;
    VkPipeline neon_path_pipeline = VK_NULL_HANDLE, neon_path_bloom_pipeline = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> neon_path_vertices{};
    std::vector<NeonVertex> neon_mesh; // this frame's (render worker)
    // The skate.Park ribbon labels (FrameParams::park_labels, font_label.vert / .frag, ribbon_layout's set 0 and push range).
    VkPipeline label_pipeline = VK_NULL_HANDLE;
    std::array<Buffer, frames_in_flight> label_vertices{};

    Impl(NativeWindow w, std::uint32_t width, std::uint32_t height, Options o)
        : options(o), window(w), requested_width(width), requested_height(height) {}

    void create_instance() {
        std::vector<const char*> extensions{VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME};
        { // VK_EXT_full_screen_exclusive (device) needs it: the borderless window must not be promoted to exclusive fullscreen
            std::uint32_t n = 0;
            vkEnumerateInstanceExtensionProperties(nullptr, &n, nullptr);
            std::vector<VkExtensionProperties> available(n);
            vkEnumerateInstanceExtensionProperties(nullptr, &n, available.data());
            surface_capabilities2 = std::any_of(available.begin(), available.end(), [](const VkExtensionProperties& e) {
                return std::strcmp(e.extensionName, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME) == 0;
            });
            if (surface_capabilities2) extensions.push_back(VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME);
        }
        std::vector<const char*> layers;
        if (options.validation) {
            std::uint32_t n = 0;
            vkEnumerateInstanceLayerProperties(&n, nullptr);
            std::vector<VkLayerProperties> available(n);
            vkEnumerateInstanceLayerProperties(&n, available.data());
            const bool found = std::any_of(available.begin(), available.end(), [](const VkLayerProperties& p) {
                return std::strcmp(p.layerName, "VK_LAYER_KHRONOS_validation") == 0;
            });
            if (found) {
                layers.push_back("VK_LAYER_KHRONOS_validation");
                extensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
            } else {
                std::fprintf(stderr, "[viewer] validation requested but VK_LAYER_KHRONOS_validation is not installed\n");
                options.validation = false;
            }
        }
        VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};
        app.pApplicationName = "skate3_viewer (diagnostic)";
        app.apiVersion = VK_API_VERSION_1_3;
        VkInstanceCreateInfo info{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};
        info.pApplicationInfo = &app;
        info.enabledExtensionCount = static_cast<std::uint32_t>(extensions.size());
        info.ppEnabledExtensionNames = extensions.data();
        info.enabledLayerCount = static_cast<std::uint32_t>(layers.size());
        info.ppEnabledLayerNames = layers.data();
        // the playtest's message box shows this: a tester's "vkCreateInstance failed (VkResult -3)" told them nothing (2026-12-13)
        if (const VkResult r = vkCreateInstance(&info, nullptr, &instance); r != VK_SUCCESS)
            throw std::runtime_error("Vulkan could not start on this PC (vkCreateInstance, VkResult " + std::to_string(static_cast<int>(r)) + "). "
                "The game draws with Vulkan, so:\n"
                "- install the latest graphics driver from NVIDIA, AMD or Intel's own site (not the one Windows Update installs);\n"
                "- close overlay and recording programs (RivaTuner / MSI Afterburner, ReShade, screen recorders) and try again;\n"
                "- it does not run over Remote Desktop or in a virtual machine;\n"
                "- a graphics card without Vulkan support (an Intel laptop chip from before about 2015, say) cannot run it.");

        if (options.validation) {
            VkDebugUtilsMessengerCreateInfoEXT m{VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT};
            m.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
            m.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT |
                            VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
            m.pfnUserCallback = debug_callback;
            m.pUserData = &validation_count;
            auto create = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkCreateDebugUtilsMessengerEXT"));
            if (create) check(create(instance, &m, nullptr, &messenger), "vkCreateDebugUtilsMessengerEXT");
        }

        VkWin32SurfaceCreateInfoKHR s{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        s.hinstance = static_cast<HINSTANCE>(window.hinstance);
        s.hwnd = static_cast<HWND>(window.hwnd);
        check(vkCreateWin32SurfaceKHR(instance, &s, nullptr, &surface), "vkCreateWin32SurfaceKHR");
    }

    void pick_device() {
        std::uint32_t n = 0;
        vkEnumeratePhysicalDevices(instance, &n, nullptr);
        std::vector<VkPhysicalDevice> devices(n);
        vkEnumeratePhysicalDevices(instance, &n, devices.data());
        int best_score = -1;
        for (VkPhysicalDevice d : devices) {
            VkPhysicalDeviceProperties props;
            vkGetPhysicalDeviceProperties(d, &props);
            if (props.apiVersion < VK_API_VERSION_1_3) continue;
            std::uint32_t qn = 0;
            vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, nullptr);
            std::vector<VkQueueFamilyProperties> families(qn);
            vkGetPhysicalDeviceQueueFamilyProperties(d, &qn, families.data());
            std::optional<std::uint32_t> family;
            for (std::uint32_t i = 0; i < qn && !family; ++i) {
                VkBool32 present = VK_FALSE;
                vkGetPhysicalDeviceSurfaceSupportKHR(d, i, surface, &present);
                if ((families[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) family = i;
            }
            if (!family) continue;
            const int score = props.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2
                            : props.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0;
            if (score > best_score) {
                best_score = score;
                physical = d;
                queue_family = *family;
                device_name = props.deviceName;
            }
        }
        if (!physical) throw std::runtime_error("Vulkan: no Vulkan 1.3 device with graphics+present support");
        vkGetPhysicalDeviceMemoryProperties(physical, &memory_properties);
        VkDeviceSize local_heap=0;
        for(std::uint32_t i=0;i<memory_properties.memoryHeapCount;++i)if(memory_properties.memoryHeaps[i].flags&VK_MEMORY_HEAP_DEVICE_LOCAL_BIT)local_heap=std::max(local_heap,memory_properties.memoryHeaps[i].size);
        if(local_heap)retained_texture_limit=std::min<std::uint64_t>(retained_texture_limit,local_heap/4);

        const float priority = 1.f;
        VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};
        q.queueFamilyIndex = queue_family;
        q.queueCount = 1;
        q.pQueuePriorities = &priority;
        VkPhysicalDeviceVulkan13Features v13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
        v13.dynamicRendering = VK_TRUE;
        v13.synchronization2 = VK_TRUE;
        v13.shaderDemoteToHelperInvocation = VK_TRUE; // glslc lowers `discard` to demote for vulkan1.3
        { // ==== memory ==== pipelineCreationCacheControl: a remembered map variant compiled ahead comes from the pipeline cache or not at all
            VkPhysicalDeviceVulkan13Features have13{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES};
            VkPhysicalDeviceFeatures2 have{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
            have.pNext = &have13;
            vkGetPhysicalDeviceFeatures2(physical, &have);
            pipeline_cache_control = have13.pipelineCreationCacheControl == VK_TRUE;
            v13.pipelineCreationCacheControl = have13.pipelineCreationCacheControl;
        }
        // Visual map: one large texture array indexed per material.
        VkPhysicalDeviceVulkan12Features v12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
        VkPhysicalDeviceFeatures2 supported{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        supported.pNext = &v12;
        vkGetPhysicalDeviceFeatures2(physical, &supported);
        if (!v12.runtimeDescriptorArray || !v12.shaderSampledImageArrayNonUniformIndexing || !supported.features.samplerAnisotropy)
            throw std::runtime_error("Vulkan: device lacks descriptor indexing or sampler anisotropy");
        const bool uab_images = v12.descriptorBindingSampledImageUpdateAfterBind == VK_TRUE; // ==== texture limits ====
        v12 = {VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
        v12.descriptorIndexing = VK_TRUE;
        v12.runtimeDescriptorArray = VK_TRUE;
        v12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
        v12.pNext = &v13;
        VkPhysicalDeviceFeatures2 enabled{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
        enabled.features.samplerAnisotropy = VK_TRUE;
        // The culled map's visible ranges go out as one indirect call per cull mode when the device takes several draws per call;
        // otherwise one indirect call per range (research/RENDER_CULL_LOD.md).
        physical_features = supported.features;
        multi_draw_indirect = supported.features.multiDrawIndirect == VK_TRUE;
        enabled.features.multiDrawIndirect = supported.features.multiDrawIndirect;
        enabled.features.pipelineStatisticsQuery = supported.features.pipelineStatisticsQuery; // RENDER_STATS primitives
        // World textures keep the game's BC1/2/3/5 blocks (world_texture_stream.hpp); without the feature they are decoded on the CPU.
        bc_supported = supported.features.textureCompressionBC == VK_TRUE;
        enabled.features.textureCompressionBC = bc_supported ? VK_TRUE : VK_FALSE;
        enabled.pNext = &v12;
        VkPhysicalDeviceProperties props;
        vkGetPhysicalDeviceProperties(physical, &props);
        limits = props.limits;
        { // ==== texture limits ==== plain sets while they hold the map's fixed layout, else update-after-bind ones when those hold more
            VkPhysicalDeviceVulkan12Properties p12{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES};
            VkPhysicalDeviceProperties2 p2{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
            p2.pNext = &p12;
            vkGetPhysicalDeviceProperties2(physical, &p2);
            std::uint64_t plain = std::min<std::uint64_t>(limits.maxPerStageDescriptorSampledImages, limits.maxDescriptorSetSampledImages);
            { char* v = nullptr; std::size_t env_len = 0;
              if (_dupenv_s(&v, &env_len, "SKATE3_SAMPLED_IMAGE_LIMIT") == 0 && v && std::atoll(v) > 0) plain = std::min<std::uint64_t>(plain, static_cast<std::uint64_t>(std::atoll(v)));
              std::free(v); }
            bool uab_allowed = true; // SKATE3_UPDATE_AFTER_BIND=0 (test aid / a driver that misbehaves): plain sets whatever the limits
            { char* v = nullptr; std::size_t env_len = 0; if (_dupenv_s(&v, &env_len, "SKATE3_UPDATE_AFTER_BIND") == 0 && v && *v == '0') uab_allowed = false; std::free(v); }
            // maxPerStageUpdateAfterBindResources counts every descriptor of a stage (the other bindings, the attachments): 64 kept for them
            const std::uint64_t uab = uab_images && uab_allowed ? std::min<std::uint64_t>({p12.maxPerStageDescriptorUpdateAfterBindSampledImages, p12.maxDescriptorSetUpdateAfterBindSampledImages,
                                                                             p12.maxPerStageUpdateAfterBindResources > 64 ? p12.maxPerStageUpdateAfterBindResources - 64u : 0u})
                                                 : 0;
            const std::uint64_t fixed_layout = map_fixed_slots_wanted + map_fixed_cubes_wanted + map_extra_sampled_images;
            texture_arrays_uab = plain < fixed_layout && uab > plain;
            texture_array_limit = texture_arrays_uab ? uab : plain;
            texture_array_samplers = texture_arrays_uab ? std::min(p12.maxPerStageDescriptorUpdateAfterBindSamplers, p12.maxDescriptorSetUpdateAfterBindSamplers)
                                                        : std::min(limits.maxPerStageDescriptorSamplers, limits.maxDescriptorSetSamplers);
            v12.descriptorBindingSampledImageUpdateAfterBind = texture_arrays_uab ? VK_TRUE : VK_FALSE; // the device below is made with it
            std::cout << "TEXTURE_LIMITS sampled images a stage: plain " << plain << ", update-after-bind "
                      << (!uab_allowed ? std::string("off (SKATE3_UPDATE_AFTER_BIND=0)") : uab_images ? std::to_string(uab) : std::string("unsupported"))
                      << ": " << (texture_arrays_uab ? "update-after-bind" : "plain") << " texture arrays of up to " << texture_array_limit << '\n';
        }
        if (limits.maxUniformBufferRange < sizeof(ShadowUniform))
            throw std::runtime_error("the GPU's uniform buffers are too small for the frame block (maxUniformBufferRange " +
                                     std::to_string(limits.maxUniformBufferRange) + " < " + std::to_string(sizeof(ShadowUniform)) + ")");
        // Largest supported power of two not above the request, for colour and depth together.
        supported_samples_mask = (limits.framebufferColorSampleCounts & limits.framebufferDepthSampleCounts) | VK_SAMPLE_COUNT_1_BIT;
        samples = pick_samples(options.msaa_samples, supported_samples_mask);
        std::vector<const char*> device_extensions{VK_KHR_SWAPCHAIN_EXTENSION_NAME};
        if (surface_capabilities2) {
            std::uint32_t extension_count = 0;
            vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, nullptr);
            std::vector<VkExtensionProperties> available(extension_count);
            vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, available.data());
            full_screen_exclusive = std::any_of(available.begin(), available.end(), [](const VkExtensionProperties& e) {
                return std::strcmp(e.extensionName, VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME) == 0;
            });
            if (full_screen_exclusive) device_extensions.push_back(VK_EXT_FULL_SCREEN_EXCLUSIVE_EXTENSION_NAME);
        }
        bool checkpoints = false; // HOST diagnostic: SKATE3_GPU_CHECKPOINTS=1 (see cmd_set_checkpoint)
        {
            char* env = nullptr;
            std::size_t env_size = 0;
            const bool wanted = _dupenv_s(&env, &env_size, "SKATE3_GPU_CHECKPOINTS") == 0 && env && *env == '1';
            std::free(env);
            if (wanted) {
                std::uint32_t extension_count = 0;
                vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, nullptr);
                std::vector<VkExtensionProperties> available(extension_count);
                vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, available.data());
                checkpoints = std::any_of(available.begin(), available.end(), [](const VkExtensionProperties& e) {
                    return std::strcmp(e.extensionName, VK_NV_DEVICE_DIAGNOSTIC_CHECKPOINTS_EXTENSION_NAME) == 0;
                });
                if (checkpoints) device_extensions.push_back(VK_NV_DEVICE_DIAGNOSTIC_CHECKPOINTS_EXTENSION_NAME);
                std::cout << "GPU_CHECKPOINTS " << (checkpoints ? "on" : "requested, but VK_NV_device_diagnostic_checkpoints is missing") << '\n';
            }
        }
        VkPhysicalDevicePipelineExecutablePropertiesFeaturesKHR executable_info{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PIPELINE_EXECUTABLE_PROPERTIES_FEATURES_KHR};
        bool shader_stats = false; // HOST diagnostic: SKATE3_SHADER_STATS=1 (see get_pipeline_statistics)
        {
            char* env = nullptr;
            std::size_t env_size = 0;
            const bool wanted = _dupenv_s(&env, &env_size, "SKATE3_SHADER_STATS") == 0 && env && *env == '1';
            std::free(env);
            if (wanted) {
                std::uint32_t extension_count = 0;
                vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, nullptr);
                std::vector<VkExtensionProperties> available(extension_count);
                vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, available.data());
                shader_stats = std::any_of(available.begin(), available.end(), [](const VkExtensionProperties& e) {
                    return std::strcmp(e.extensionName, VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME) == 0;
                });
                if (shader_stats) {
                    device_extensions.push_back(VK_KHR_PIPELINE_EXECUTABLE_PROPERTIES_EXTENSION_NAME);
                    executable_info.pipelineExecutableInfo = VK_TRUE;
                    executable_info.pNext = enabled.pNext;
                    enabled.pNext = &executable_info;
                }
                std::cout << "SHADER_STATS " << (shader_stats ? "on" : "requested, but VK_KHR_pipeline_executable_properties is missing") << '\n';
            }
        }
        // ==== shader libraries ==== (research/PERFORMANCE.md "Shader libraries") with fast linking only: a driver that compiles at
        // link time would compile every pipeline whole again
        VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT library_features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT};
        VkPhysicalDeviceProperties picked{};
        vkGetPhysicalDeviceProperties(physical, &picked);
        read_shader_safe_mode(picked); // ==== shader safety ====
        {
            char* env = nullptr;
            std::size_t env_size = 0;
            const bool asked = _dupenv_s(&env, &env_size, "SKATE3_PIPELINE_LIBRARIES") == 0 && env && *env == '1';
            const bool off = env && *env == '0';
            std::free(env);
            constexpr std::uint32_t kNvidia = 0x10DE;
            std::uint32_t extension_count = 0;
            vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, nullptr);
            std::vector<VkExtensionProperties> available(extension_count);
            vkEnumerateDeviceExtensionProperties(physical, nullptr, &extension_count, available.data());
            const auto has = [&](const char* name) {
                return std::any_of(available.begin(), available.end(), [&](const VkExtensionProperties& e) { return std::strcmp(e.extensionName, name) == 0; });
            };
            const char* why = nullptr;
            if (off) why = "off (SKATE3_PIPELINE_LIBRARIES=0)";
            else if (!asked && shader_safe_mode) why = "off (shader safe mode)";
            else if (!asked && picked.vendorID != kNvidia) why = "off (tried on NVIDIA only; SKATE3_PIPELINE_LIBRARIES=1 to use them)";
            else if (!has(VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME) || !has(VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME)) why = "unsupported";
            else {
                VkPhysicalDeviceGraphicsPipelineLibraryFeaturesEXT have{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_FEATURES_EXT};
                VkPhysicalDeviceFeatures2 features{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2};
                features.pNext = &have;
                vkGetPhysicalDeviceFeatures2(physical, &features);
                VkPhysicalDeviceGraphicsPipelineLibraryPropertiesEXT library_props{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_GRAPHICS_PIPELINE_LIBRARY_PROPERTIES_EXT};
                VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
                properties.pNext = &library_props;
                vkGetPhysicalDeviceProperties2(physical, &properties);
                if (!have.graphicsPipelineLibrary) why = "unsupported (no graphicsPipelineLibrary)";
                else if (!library_props.graphicsPipelineLibraryFastLinking) why = "off (no fast linking)";
            }
            pipeline_libraries = why == nullptr;
            if (pipeline_libraries) {
                device_extensions.push_back(VK_KHR_PIPELINE_LIBRARY_EXTENSION_NAME);
                device_extensions.push_back(VK_EXT_GRAPHICS_PIPELINE_LIBRARY_EXTENSION_NAME);
                library_features.graphicsPipelineLibrary = VK_TRUE;
                library_features.pNext = enabled.pNext;
                enabled.pNext = &library_features;
            }
            std::cout << "PIPELINE_LIBRARIES " << (why ? why : "on") << '\n';
        }
        VkDeviceCreateInfo info{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};
        info.pNext = &enabled;
        info.queueCreateInfoCount = 1;
        info.pQueueCreateInfos = &q;
        info.enabledExtensionCount = static_cast<std::uint32_t>(device_extensions.size());
        info.ppEnabledExtensionNames = device_extensions.data();
        shader_guard_enter(std::string("creating the device") + (pipeline_libraries ? " (shader libraries on)" : "")); // ==== shader safety ====
        const VkResult device_made = vkCreateDevice(physical, &info, nullptr, &device);
        shader_guard_leave(); // (a failure that returns is no fault in the driver)
        check(device_made, "vkCreateDevice");
        vkGetDeviceQueue(device, queue_family, 0, &queue);
        if (checkpoints) {
            cmd_set_checkpoint = reinterpret_cast<PFN_vkCmdSetCheckpointNV>(vkGetDeviceProcAddr(device, "vkCmdSetCheckpointNV"));
            get_checkpoint_data = reinterpret_cast<PFN_vkGetQueueCheckpointDataNV>(vkGetDeviceProcAddr(device, "vkGetQueueCheckpointDataNV"));
            if (!cmd_set_checkpoint || !get_checkpoint_data) cmd_set_checkpoint = nullptr, get_checkpoint_data = nullptr;
        }
        if (shader_stats) {
            get_pipeline_executables = reinterpret_cast<PFN_vkGetPipelineExecutablePropertiesKHR>(vkGetDeviceProcAddr(device, "vkGetPipelineExecutablePropertiesKHR"));
            get_pipeline_statistics = reinterpret_cast<PFN_vkGetPipelineExecutableStatisticsKHR>(vkGetDeviceProcAddr(device, "vkGetPipelineExecutableStatisticsKHR"));
            if (!get_pipeline_executables || !get_pipeline_statistics) get_pipeline_executables = nullptr, get_pipeline_statistics = nullptr;
        }
        std::cout << "FULLSCREEN_EXCLUSIVE " << (full_screen_exclusive ? "disallowed" : "not controllable (no VK_EXT_full_screen_exclusive)") << '\n';
    }

    // The map fragment shaders: with the subgroup-vote skip when the fragment stage has subgroup vote operations (every current
    // desktop driver), else the *plain build of the same source (research/PERFORMANCE.md).
    bool fragment_subgroup_vote() const {
        VkPhysicalDeviceSubgroupProperties subgroup{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES};
        VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        properties.pNext = &subgroup;
        vkGetPhysicalDeviceProperties2(physical, &properties);
        char* v = nullptr; std::size_t n = 0; // SKATE3_SUBGROUP_VOTE=0: the plain shaders (A / B, tests)
        const bool off = _dupenv_s(&v, &n, "SKATE3_SUBGROUP_VOTE") == 0 && v && *v == '0'; std::free(v);
        // (and arithmetic: map.frag host_lamp_mask's subgroupOr; quad: the early alpha test's 2 x 2 vote, ==== performance ====)
        return !off && (subgroup.supportedStages & VK_SHADER_STAGE_FRAGMENT_BIT) && (subgroup.supportedOperations & VK_SUBGROUP_FEATURE_VOTE_BIT) &&
               (subgroup.supportedOperations & VK_SUBGROUP_FEATURE_ARITHMETIC_BIT) && (subgroup.supportedOperations & VK_SUBGROUP_FEATURE_QUAD_BIT);
    }
    std::span<const std::uint32_t> map_world_frag() const {
        static const bool vote = fragment_subgroup_vote();
        return vote ? std::span<const std::uint32_t>(map_world_frag_spv) : std::span<const std::uint32_t>(map_worldplain_frag_spv);
    }
    std::span<const std::uint32_t> map_character_frag() const {
        static const bool vote = fragment_subgroup_vote();
        return vote ? std::span<const std::uint32_t>(map_character_frag_spv) : std::span<const std::uint32_t>(map_characterplain_frag_spv);
    }

    std::uint32_t memory_type(std::uint32_t bits, VkMemoryPropertyFlags wanted) const {
        for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i)
            if ((bits & (1u << i)) && (memory_properties.memoryTypes[i].propertyFlags & wanted) == wanted) return i;
        throw std::runtime_error("Vulkan: no suitable memory type");
    }

    // HOST performance (research/PERFORMANCE.md): host-written buffers the GPU reads every frame (the dynamic board / character /
    // actor vertex stream) go to device-local memory the CPU can map (ReBAR / the 256 MB BAR window) when there is one: the shadow
    // and scene passes then read them from VRAM instead of across PCIe. The same bytes either way. SKATE3_DEVICE_MAPPED=0: never.
    Buffer make_buffer_device_mapped(VkDeviceSize size, VkBufferUsageFlags usage) {
        static const bool allowed = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_DEVICE_MAPPED") == 0 && v && *v == '0'; std::free(v); return !off; }();
        constexpr VkMemoryPropertyFlags mapped = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT;
        if (allowed) {
            Buffer b;
            b.size = size;
            VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
            info.size = size;
            info.usage = usage;
            info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
            check(vkCreateBuffer(device, &info, nullptr, &b.buffer), "vkCreateBuffer");
            VkMemoryRequirements req;
            vkGetBufferMemoryRequirements(device, b.buffer, &req);
            for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i) {
                const auto flags = memory_properties.memoryTypes[i].propertyFlags;
                if (!(req.memoryTypeBits & (1u << i)) || (flags & (mapped | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) != (mapped | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT)) continue;
                VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                alloc.allocationSize = req.size;
                alloc.memoryTypeIndex = i;
                if (vkAllocateMemory(device, &alloc, nullptr, &b.memory) != VK_SUCCESS) { b.memory = VK_NULL_HANDLE; break; } // heap full: host memory
                check(vkBindBufferMemory(device, b.buffer, b.memory, 0), "vkBindBufferMemory");
                return b;
            }
            vkDestroyBuffer(device, b.buffer, nullptr);
        }
        return make_buffer(size, usage, mapped);
    }

    Buffer make_buffer(VkDeviceSize size, VkBufferUsageFlags usage, VkMemoryPropertyFlags props) {
        Buffer b;
        b.size = size;
        VkBufferCreateInfo info{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};
        info.size = size;
        info.usage = usage;
        info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
        check(vkCreateBuffer(device, &info, nullptr, &b.buffer), "vkCreateBuffer");
        VkMemoryRequirements req;
        vkGetBufferMemoryRequirements(device, b.buffer, &req);
        if (props & VK_MEMORY_PROPERTY_HOST_CACHED_BIT) { // a preference: without such a type for this buffer, uncached host memory serves
            bool found = false;
            for (std::uint32_t i = 0; i < memory_properties.memoryTypeCount; ++i)
                found = found || ((req.memoryTypeBits & (1u << i)) && (memory_properties.memoryTypes[i].propertyFlags & props) == props);
            if (!found) props &= ~static_cast<VkMemoryPropertyFlags>(VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
        }
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, props);
        check(vkAllocateMemory(device, &alloc, nullptr, &b.memory), "vkAllocateMemory(buffer)");
        check(vkBindBufferMemory(device, b.buffer, b.memory, 0), "vkBindBufferMemory");
        return b;
    }

    void destroy(Buffer& b) {
        if (b.buffer) vkDestroyBuffer(device, b.buffer, nullptr);
        if (b.memory) vkFreeMemory(device, b.memory, nullptr);
        b = {};
    }

    template <class F> void one_time_submit(F&& record) {
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = command_pool;
        a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        a.commandBufferCount = 1;
        VkCommandBuffer cb;
        check(vkAllocateCommandBuffers(device, &a, &cb), "vkAllocateCommandBuffers(upload)");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        vkBeginCommandBuffer(cb, &begin);
        record(cb);
        vkEndCommandBuffer(cb);
        VkSubmitInfo submit{VK_STRUCTURE_TYPE_SUBMIT_INFO};
        submit.commandBufferCount = 1;
        submit.pCommandBuffers = &cb;
        check(vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE), "vkQueueSubmit(upload)");
        check(vkQueueWaitIdle(queue), "vkQueueWaitIdle(upload)");
        vkFreeCommandBuffers(device, command_pool, 1, &cb);
    }

    // HOST performance (research/PERFORMANCE.md): uploads made between frames (the object dropper / world DMO props) without draining
    // the GPU. The data goes to a staging buffer now; the next draw copies it into the target at the start of its command buffer,
    // behind a barrier on the earlier frames' vertex / index reads (queue order, as update_dynamic_prop_vertices). The target keeps
    // its memory while the data fits and is re-made 1.5x larger otherwise; the replaced buffer and the used staging buffers are freed
    // once the frames that may read them have completed (retired[slot], after that slot's fence). The next frame draws the same bytes
    // the old wait-idle upload gave it. SKATE3_PROP_UPLOAD=sync keeps the old upload.
    struct PendingCopy { Buffer staging; VkBuffer target{}; VkDeviceSize size{}; };
    std::vector<PendingCopy> pending_copies;
    std::array<std::vector<Buffer>, frames_in_flight> retired;
    static bool sync_prop_upload() {
        static const bool sync = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_PROP_UPLOAD") == 0 && v && std::string_view(v) == "sync"; std::free(v); return on; }();
        return sync;
    }
    void upload_deferred(Buffer& target, const void* data, VkDeviceSize size, std::uint32_t count, VkBufferUsageFlags usage) {
        if (sync_prop_upload()) { upload(target, data, size, count, usage); return; }
        const std::size_t last_submitted = (frame + frames_in_flight - 1) % frames_in_flight; // its fence covers every frame before it
        if (size == 0) {
            if (target.buffer) retired[last_submitted].push_back(target);
            target = {};
            return;
        }
        if (!target.buffer || target.size < size) {
            if (target.buffer) retired[last_submitted].push_back(target);
            target = make_buffer(size + size / 2, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        }
        target.count = count;
        Buffer staging = make_buffer(size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, size, 0, &mapped), "vkMapMemory(staging)");
        std::memcpy(mapped, data, static_cast<std::size_t>(size));
        vkUnmapMemory(device, staging.memory);
        pending_copies.push_back({staging, target.buffer, size});
    }
    void release_pending_uploads() { // with the device idle
        for (auto& c : pending_copies) destroy(c.staging);
        pending_copies.clear();
        for (auto& list : retired) { for (auto& b : list) destroy(b); list.clear(); }
    }

    // reserve: bytes of room kept after the data (==== live looks ==== update_visual_model writes there later; never read before)
    void upload(Buffer& target, const void* data, VkDeviceSize size, std::uint32_t count,
                VkBufferUsageFlags usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, const std::function<void()>& progress = {}, VkDeviceSize reserve = 0) {
        vkDeviceWaitIdle(device);
        destroy(target);
        if (size == 0) return;
        target = make_buffer(size + reserve, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        target.count = count;
        const VkDeviceSize limit=progress?(16ull<<20):size;
        for(VkDeviceSize offset=0;offset<size;){
            const VkDeviceSize bytes=std::min(limit,size-offset);
            Buffer staging=make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            void* mapped=nullptr;
            check(vkMapMemory(device,staging.memory,0,bytes,0,&mapped),"vkMapMemory(staging)");
            std::memcpy(mapped,static_cast<const std::uint8_t*>(data)+offset,static_cast<std::size_t>(bytes));
            vkUnmapMemory(device,staging.memory);
            one_time_submit([&](VkCommandBuffer cb){VkBufferCopy region{0,offset,bytes};vkCmdCopyBuffer(cb,staging.buffer,target.buffer,1,&region);});
            destroy(staging);offset+=bytes;
            if(progress)progress();
        }
    }

    void create_frames() {
        VkCommandPoolCreateInfo pool{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
        pool.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pool.queueFamilyIndex = queue_family;
        check(vkCreateCommandPool(device, &pool, nullptr, &command_pool), "vkCreateCommandPool");
        VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
        a.commandPool = command_pool;
        a.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        a.commandBufferCount = frames_in_flight;
        check(vkAllocateCommandBuffers(device, &a, commands.data()), "vkAllocateCommandBuffers");
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VkFenceCreateInfo f{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
        f.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        for (std::uint32_t i = 0; i < frames_in_flight; ++i) {
            check(vkCreateSemaphore(device, &s, nullptr, &image_available[i]), "vkCreateSemaphore");
            check(vkCreateFence(device, &f, nullptr, &in_flight[i]), "vkCreateFence");
        }
    }

    void destroy_swapchain_resources() {
        for (VkSemaphore s : render_finished) vkDestroySemaphore(device, s, nullptr);
        render_finished.clear();
        for (VkImageView v : image_views) vkDestroyImageView(device, v, nullptr);
        image_views.clear();
        images.clear();
    }

    // ---- ==== TAS tools ==== (HOST) UI straight into a swapchain image, and the second window ("Pop out")
    VkPipeline ui_pipeline_for(VkFormat format) { // the UI pipeline for a target of this format (made once, while the UI is uploaded)
        if (!ui_layout || !ui_set) return VK_NULL_HANDLE;
        for (const auto& [f, p] : ui_format_pipelines) if (f == format) return p;
        const VkVertexInputBindingDescription binding{0, sizeof(UiVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription attributes[] = {
            {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, position)},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, uv)},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(UiVertex, colour)},
            {3, 0, VK_FORMAT_R32_UINT, offsetof(UiVertex, texture)}};
        const VkPipeline p = make_pipeline(ui_vert_spv, ui_frag_spv, binding, attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, false, true, ui_layout, true,
                                           false, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false, VK_COMPARE_OP_GREATER_OR_EQUAL,
                                           VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT, nullptr,
                                           false, VK_FRONT_FACE_COUNTER_CLOCKWISE, format);
        ui_format_pipelines.push_back({format, p});
        return p;
    }
    // A UI frame's vertices into this frame's buffer; false (count 0): nothing to draw (none, no UI textures, or a bad batch / texture)
    bool upload_ui_frame(Buffer& b, const UiFrame& ui) {
        b.count = 0;
        if (ui.vertices.empty() || ui.batches.empty() || !ui_set || ui_textures.empty()) return false;
        const std::size_t texture_count = ui_textures.size() - 1;
        for (const UiVertex& v : ui.vertices)
            if (v.texture != std::numeric_limits<std::uint32_t>::max() && (v.texture & ~ui_recolour_mask) >= texture_count) return false;
        for (const UiBatch& batch : ui.batches)
            if (batch.vertex_count % 3 || std::uint64_t{batch.first_vertex} + batch.vertex_count > ui.vertices.size()) return false;
        const VkDeviceSize need = ui.vertices.size_bytes();
        if (b.size < need) {
            destroy(b);
            b = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                            VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
        void* mapped = nullptr;
        check(vkMapMemory(device, b.memory, 0, need, 0, &mapped), "vkMapMemory(window UI vertices)");
        std::memcpy(mapped, ui.vertices.data(), static_cast<std::size_t>(need));
        vkUnmapMemory(device, b.memory);
        b.count = static_cast<std::uint32_t>(ui.vertices.size());
        return true;
    }
    // A UI pass into `view` (COLOR_ATTACHMENT_OPTIMAL): cleared first when `clear` is given, the uploaded frame `b` (count 0: none)
    // `area`: the viewport inside `size` the UI's clip space maps to (the presented picture's rectangle); null: all of it.
    void record_ui_pass(VkCommandBuffer cb, VkImageView view, VkExtent2D size, VkFormat format, const UiFrame& ui, const Buffer& b, const float* clear,
                        const Rect* area = nullptr) {
        VkRenderingAttachmentInfo target{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        target.imageView = view;
        target.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        target.loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        target.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        if (clear) target.clearValue.color = {{clear[0], clear[1], clear[2], clear[3]}};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, size};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &target;
        vkCmdBeginRendering(cb, &rendering);
        const VkPipeline pipeline = b.count ? ui_pipeline_for(format) : VK_NULL_HANDLE;
        if (pipeline) {
            const VkViewport vp = area ? VkViewport{static_cast<float>(area->x), static_cast<float>(area->y), static_cast<float>(area->width),
                                                    static_cast<float>(area->height), 0.f, 1.f}
                                       : VkViewport{0.f, 0.f, static_cast<float>(size.width), static_cast<float>(size.height), 0.f, 1.f};
            const VkRect2D scissor = area ? VkRect2D{{area->x, area->y}, {area->width, area->height}} : VkRect2D{{0, 0}, size};
            const VkDeviceSize zero = 0;
            vkCmdSetViewport(cb, 0, 1, &vp);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdSetDepthTestEnable(cb, VK_FALSE);
            vkCmdBindVertexBuffers(cb, 0, 1, &b.buffer, &zero);
            for (const UiBatch& batch : ui.batches) {
                struct { std::uint32_t sampler_id, pad[3]; float palette[8]; } ui_push{batch.wrapped ? 1u : 0u, {}, {}};
                for (std::size_t k = 0; k < 8; ++k) ui_push.palette[k] = ui_palette()[k];
                vkCmdPushConstants(cb, ui_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof ui_push, &ui_push);
                vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
            }
        }
        vkCmdEndRendering(cb);
    }
    bool aux_open(NativeWindow w) {
        aux_close();
        VkWin32SurfaceCreateInfoKHR s{VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR};
        s.hinstance = static_cast<HINSTANCE>(w.hinstance);
        s.hwnd = static_cast<HWND>(w.hwnd);
        if (vkCreateWin32SurfaceKHR(instance, &s, nullptr, &aux.surface) != VK_SUCCESS) { aux.surface = VK_NULL_HANDLE; return false; }
        VkBool32 present = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(physical, queue_family, aux.surface, &present);
        if (!present) { vkDestroySurfaceKHR(instance, aux.surface, nullptr); aux.surface = VK_NULL_HANDLE; return false; }
        VkSemaphoreCreateInfo info{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (auto& sem : aux.available) check(vkCreateSemaphore(device, &info, nullptr, &sem), "vkCreateSemaphore(aux)");
        aux.dirty = true;
        return true;
    }
    void aux_drop_images() { // (the device idle)
        for (VkSemaphore s : aux.finished) vkDestroySemaphore(device, s, nullptr);
        aux.finished.clear();
        for (VkImageView v : aux.views) vkDestroyImageView(device, v, nullptr);
        aux.views.clear();
        aux.images.clear();
    }
    void aux_close() {
        if (!aux.surface) return;
        vkDeviceWaitIdle(device);
        aux_drop_images();
        if (aux.swapchain) vkDestroySwapchainKHR(device, aux.swapchain, nullptr);
        aux.swapchain = VK_NULL_HANDLE;
        for (auto& sem : aux.available) if (sem) { vkDestroySemaphore(device, sem, nullptr); sem = VK_NULL_HANDLE; }
        vkDestroySurfaceKHR(instance, aux.surface, nullptr);
        aux.surface = VK_NULL_HANDLE;
        aux.extent = {};
    }
    // (Re)makes the second window's swapchain at its window's size: mailbox (or immediate), so presenting to it never paces the game.
    void aux_recreate() {
        vkDeviceWaitIdle(device);
        aux_drop_images();
        aux.dirty = false;
        VkSurfaceCapabilitiesKHR caps{};
        const auto drop = [&] { if (aux.swapchain) vkDestroySwapchainKHR(device, aux.swapchain, nullptr); aux.swapchain = VK_NULL_HANDLE; aux.extent = {}; };
        if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, aux.surface, &caps) != VK_SUCCESS) { drop(); return; }
        VkExtent2D e = caps.currentExtent;
        if (e.width == 0xffffffffu) e = {std::clamp(960u, caps.minImageExtent.width, caps.maxImageExtent.width), std::clamp(540u, caps.minImageExtent.height, caps.maxImageExtent.height)};
        if (e.width == 0 || e.height == 0 || !(caps.supportedUsageFlags & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)) { drop(); return; } // minimised: later
        std::uint32_t n = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical, aux.surface, &n, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(n);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical, aux.surface, &n, formats.data());
        if (formats.empty()) { drop(); return; }
        VkSurfaceFormatKHR chosen = formats.front();
        for (const auto& f : formats)
            if ((f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) && f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { chosen = f; break; }
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical, aux.surface, &n, nullptr);
        std::vector<VkPresentModeKHR> modes(n);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical, aux.surface, &n, modes.data());
        VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
        for (VkPresentModeKHR m : modes) if (m == VK_PRESENT_MODE_MAILBOX_KHR) mode = m;
        if (mode == VK_PRESENT_MODE_FIFO_KHR) for (VkPresentModeKHR m : modes) if (m == VK_PRESENT_MODE_IMMEDIATE_KHR) mode = m;
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = aux.surface;
        info.minImageCount = caps.maxImageCount ? std::min(caps.minImageCount + 1, caps.maxImageCount) : caps.minImageCount + 1;
        info.imageFormat = chosen.format;
        info.imageColorSpace = chosen.colorSpace;
        info.imageExtent = e;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = caps.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = mode;
        info.clipped = VK_TRUE;
        const VkSwapchainKHR old = aux.swapchain;
        info.oldSwapchain = old;
        VkSwapchainKHR made = VK_NULL_HANDLE;
        const VkResult r = vkCreateSwapchainKHR(device, &info, nullptr, &made);
        if (old) vkDestroySwapchainKHR(device, old, nullptr);
        aux.swapchain = r == VK_SUCCESS ? made : VK_NULL_HANDLE;
        if (!aux.swapchain) { aux.extent = {}; aux.dirty = true; return; }
        aux.format = chosen.format;
        aux.extent = e;
        vkGetSwapchainImagesKHR(device, aux.swapchain, &n, nullptr);
        aux.images.resize(n);
        vkGetSwapchainImagesKHR(device, aux.swapchain, &n, aux.images.data());
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (VkImage image : aux.images) {
            aux.views.push_back(make_view(image, aux.format, VK_IMAGE_ASPECT_COLOR_BIT));
            VkSemaphore done = VK_NULL_HANDLE;
            check(vkCreateSemaphore(device, &s, nullptr, &done), "vkCreateSemaphore(aux finished)");
            aux.finished.push_back(done);
        }
    }

    void destroy_image(VkImage& image, VkDeviceMemory& memory, VkImageView& view) {
        if (view) vkDestroyImageView(device, view, nullptr);
        if (image) vkDestroyImage(device, image, nullptr);
        if (memory) vkFreeMemory(device, memory, nullptr);
        view = VK_NULL_HANDLE;
        image = VK_NULL_HANDLE;
        memory = VK_NULL_HANDLE;
    }

    void destroy_render_targets() {
        destroy_image(paint_emission_image,paint_emission_memory,paint_emission_view);
        for(std::size_t i=0;i<4;++i)destroy_image(bloom_images[i],bloom_memory[i],bloom_views[i]);
        for (std::size_t i = 0; i < blur_images.size(); ++i) destroy_image(blur_images[i], blur_memory[i], blur_views[i]);
        destroy_image(colour_image, colour_memory, colour_view);
        destroy_image(msaa_image, msaa_memory, msaa_view);
        destroy_image(depth_image, depth_memory, depth_view);
        for (std::size_t i = 0; i < park_post_images.size(); ++i) destroy_image(park_post_images[i], park_post_memory[i], park_post_views[i]);
        destroy_image(park_depth_image, park_depth_memory, park_depth_view);
        for (std::size_t i = 0; i < ao_images.size(); ++i) destroy_image(ao_images[i], ao_memory[i], ao_views[i]);
        for (std::size_t i = 0; i < dof_images.size(); ++i) destroy_image(dof_images[i], dof_memory[i], dof_views[i]);
        park_prev_valid = false;
        render_size = {};
    }

    void make_image(Extent size, VkFormat format, VkImageUsageFlags usage, VkImageAspectFlags aspect,
                    VkImage& image, VkDeviceMemory& memory, VkImageView& view,
                    VkSampleCountFlagBits image_samples = VK_SAMPLE_COUNT_1_BIT) {
        VkImageCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        d.imageType = VK_IMAGE_TYPE_2D;
        d.format = format;
        d.extent = {size.width, size.height, 1};
        d.mipLevels = 1;
        d.arrayLayers = 1;
        d.samples = image_samples;
        d.tiling = VK_IMAGE_TILING_OPTIMAL;
        d.usage = usage;
        check(vkCreateImage(device, &d, nullptr, &image), "vkCreateImage(render target)");
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(device, image, &req);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device, &alloc, nullptr, &memory), "vkAllocateMemory(render target)");
        check(vkBindImageMemory(device, image, memory, 0), "vkBindImageMemory(render target)");
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = image;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.format = format;
        v.subresourceRange = {aspect, 0, 1, 0, 1};
        check(vkCreateImageView(device, &v, nullptr, &view), "vkCreateImageView(render target)");
    }

    // Recreates the internal targets when the resolution policy asks for a new size.
    void ensure_render_targets(float supersample = 1.f) { // (FrameParams::replay_fx.supersample)
        RenderResolution r = options.resolution;
        if (supersample > 1.f) r.scale = (r.scale > 0.f ? r.scale : 1.f) * supersample;
        const Extent want = internal_extent(r, {extent.width, extent.height});
        if (want.width == render_size.width && want.height == render_size.height && colour_image) return;
        vkDeviceWaitIdle(device);
        destroy_render_targets();
        make_image(want, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, colour_image, colour_memory, colour_view);
        if (samples != VK_SAMPLE_COUNT_1_BIT)
            make_image(want, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, msaa_image, msaa_memory, msaa_view, samples);
        // Single-sampled: the park post effects (park_postfx.frag) sample depth_image itself (set 286, 6.2.4).
        make_image(want, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | // (==== weather ==== its copy)
                                       (samples == VK_SAMPLE_COUNT_1_BIT ? VK_IMAGE_USAGE_SAMPLED_BIT : 0u),
                   VK_IMAGE_ASPECT_DEPTH_BIT, depth_image, depth_memory, depth_view, samples);
        for (std::size_t i = 0; i < blur_images.size(); ++i)
            make_image(want, render_format,
                       VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, blur_images[i], blur_memory[i], blur_views[i]);
        for (std::size_t i = 0; i <= blur_sets.size(); ++i) { // [2]: the presentation upscale reads colour_image
            const bool present = i == blur_sets.size();
            const VkDescriptorImageInfo image{blur_sampler, present ? colour_view : blur_views[i], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = present ? present_set : blur_sets[i];
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
        for (std::uint32_t b = 0; b < 2; ++b) { // the masked FE blur: the scene copy [0], the stencil-128 mark [1]
            const VkDescriptorImageInfo image{blur_sampler, blur_views[b], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = masked_blur_set;
            write.dstBinding = b;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
        write_fisheye_descriptors(); // the fisheye pass reads the scene copy blur_images[0]
        write_replay_fx_descriptors(); // ==== replay studio ==== so does the replay look
        for(std::size_t i=0;i<4;++i){const std::uint32_t divisor=i<2?4u:16u;bloom_sizes[i]={std::max(1u,want.width/divisor),std::max(1u,want.height/divisor)};
            make_image(bloom_sizes[i],render_format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT|VK_IMAGE_USAGE_SAMPLED_BIT,VK_IMAGE_ASPECT_COLOR_BIT,bloom_images[i],bloom_memory[i],bloom_views[i]);}
        ensure_park_post_targets(want);
        ensure_ao_targets(want);
        ensure_dof_targets(want);
        const VkImageView sources[6][2]={{colour_view,colour_view},{bloom_views[0],bloom_views[0]},
          {bloom_views[2],bloom_views[2]},{bloom_views[3],bloom_views[3]},{bloom_views[1],bloom_views[2]},{colour_view,bloom_views[0]}};
        for(std::size_t i=0;i<6;++i)for(std::uint32_t b=0;b<3;++b){const VkDescriptorImageInfo image{blur_sampler,b==2?colour_lut_textures.back().view:sources[i][b],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=bloom_sets[i];write.dstBinding=b;write.descriptorCount=1;write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;vkUpdateDescriptorSets(device,1,&write,0,nullptr);}
        render_size = want;
    }

    // ==== skater photo ==== the off-screen targets (draw_offscreen): created at `size`, used by that draw, released after it.
    void ensure_offscreen_targets(Extent size) {
        auto& t = offscreen_targets;
        if (t.colour && t.size.width == size.width && t.size.height == size.height) return;
        release_offscreen_targets();
        make_image(size, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, t.colour, t.colour_memory, t.colour_view);
        if (samples != VK_SAMPLE_COUNT_1_BIT)
            make_image(size, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, t.msaa, t.msaa_memory, t.msaa_view, samples);
        make_image(size, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, t.depth, t.depth_memory,
                   t.depth_view, samples);
        t.size = size;
    }
    // Only once the GPU is done with them (draw_offscreen waits for its fence before the read back).
    void release_offscreen_targets() {
        auto& t = offscreen_targets;
        destroy_image(t.colour, t.colour_memory, t.colour_view);
        destroy_image(t.msaa, t.msaa_memory, t.msaa_view);
        destroy_image(t.depth, t.depth_memory, t.depth_view);
        t.size = {};
    }
    // The scene pass records against colour_image / msaa_image / depth_image at render_size: exchanging them with the off-screen
    // set makes the same recording draw into the photo's targets. Called twice per draw_offscreen (in, then back out).
    void swap_offscreen_targets() {
        auto& t = offscreen_targets;
        std::swap(colour_image, t.colour); std::swap(colour_memory, t.colour_memory); std::swap(colour_view, t.colour_view);
        std::swap(msaa_image, t.msaa); std::swap(msaa_memory, t.msaa_memory); std::swap(msaa_view, t.msaa_view);
        std::swap(depth_image, t.depth); std::swap(depth_memory, t.depth_memory); std::swap(depth_view, t.depth_view);
        std::swap(render_size, t.size);
        offscreen_swapped = !offscreen_swapped;
    }
    bool offscreen_swapped = false; // the photo's targets are in (the AO pass reads the screen's own depth: not drawn then)

    // Returns false when the surface currently has zero area.
    bool create_swapchain() {
        VkSurfaceCapabilitiesKHR caps;
        check(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, surface, &caps), "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
        VkExtent2D e = caps.currentExtent;
        if (e.width == 0xffffffffu) {
            e.width = std::clamp(requested_width, caps.minImageExtent.width, caps.maxImageExtent.width);
            e.height = std::clamp(requested_height, caps.minImageExtent.height, caps.maxImageExtent.height);
        }
        if (e.width == 0 || e.height == 0) return false;

        std::uint32_t n = 0;
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, nullptr);
        std::vector<VkSurfaceFormatKHR> formats(n);
        vkGetPhysicalDeviceSurfaceFormatsKHR(physical, surface, &n, formats.data());
        // UNORM swapchain: the internal image is blitted without a colour-space change.
        VkSurfaceFormatKHR chosen = formats.front();
        for (const auto& f : formats)
            if ((f.format == VK_FORMAT_B8G8R8A8_UNORM || f.format == VK_FORMAT_R8G8B8A8_UNORM) &&
                f.colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) {
                chosen = f;
                break;
            }
        colour_format = chosen.format;
        VkFormatProperties blit{};
        vkGetPhysicalDeviceFormatProperties(physical, colour_format, &blit);
        if (!(blit.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) ||
            !(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
            throw std::runtime_error("Vulkan: swapchain cannot be a blit destination; presentation unavailable");

        VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &n, nullptr);
        std::vector<VkPresentModeKHR> modes(n);
        vkGetPhysicalDeviceSurfacePresentModesKHR(physical, surface, &n, modes.data());
        // Uncapped: IMMEDIATE, else MAILBOX. In a visible 2560x1377 window (RTX 4070 Ti SUPER, 2026-11-03) IMMEDIATE ran
        // 346 fps against MAILBOX's 332 at native resolution; windowed presentation goes through the compositor either way.
        if (!options.vsync) {
            for (VkPresentModeKHR m : modes)
                if (m == VK_PRESENT_MODE_IMMEDIATE_KHR || (m == VK_PRESENT_MODE_MAILBOX_KHR && mode == VK_PRESENT_MODE_FIFO_KHR))
                    mode = m;
        }
        // SKATE3_PRESENT_MODE=fifo|fifo_relaxed|mailbox|immediate: diagnostic override when the surface supports it.
        char* forced = nullptr;
        std::size_t forced_length = 0;
        if (_dupenv_s(&forced, &forced_length, "SKATE3_PRESENT_MODE") == 0 && forced && *forced) {
            const std::string name = forced;
            const VkPresentModeKHR want = name == "immediate" ? VK_PRESENT_MODE_IMMEDIATE_KHR : name == "mailbox" ? VK_PRESENT_MODE_MAILBOX_KHR
                                        : name == "fifo_relaxed" ? VK_PRESENT_MODE_FIFO_RELAXED_KHR : VK_PRESENT_MODE_FIFO_KHR;
            const bool supported = std::find(modes.begin(), modes.end(), want) != modes.end();
            if (supported) mode = want;
            std::cout << "PRESENT_MODE override " << name << (supported ? " applied" : " unsupported") << " (surface modes";
            for (VkPresentModeKHR m : modes) std::cout << ' ' << static_cast<int>(m);
            std::cout << ")\n";
        }
        std::free(forced);

        // The swapchain is presentation only: nothing renders into it directly.
        VkSwapchainCreateInfoKHR info{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};
        info.surface = surface;
        // A borderless window covering its monitor (Alt+Enter) stays a window: the driver may not switch to exclusive fullscreen.
        VkSurfaceFullScreenExclusiveInfoEXT no_exclusive{VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_INFO_EXT};
        no_exclusive.fullScreenExclusive = VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT;
        if (full_screen_exclusive) info.pNext = &no_exclusive;
        // Uncapped modes get one more image: the compositor holds the shown (and the queued) image, and every frame's GPU work
        // waits for a free one (image_available gates the whole command buffer), so with minImageCount + 1 the GPU stalled.
        // SKATE3_SWAPCHAIN_IMAGES=N overrides the request (diagnostic).
        std::uint32_t image_request = caps.minImageCount + (mode == VK_PRESENT_MODE_FIFO_KHR || mode == VK_PRESENT_MODE_FIFO_RELAXED_KHR ? 1u : 2u);
        char* images_env = nullptr;
        std::size_t images_env_length = 0;
        if (_dupenv_s(&images_env, &images_env_length, "SKATE3_SWAPCHAIN_IMAGES") == 0 && images_env && *images_env)
            image_request = static_cast<std::uint32_t>(std::max(1, std::atoi(images_env)));
        std::free(images_env);
        image_request = std::max(image_request, caps.minImageCount);
        info.minImageCount = caps.maxImageCount ? std::min(image_request, caps.maxImageCount) : image_request;
        info.imageFormat = chosen.format;
        info.imageColorSpace = chosen.colorSpace;
        info.imageExtent = e;
        info.imageArrayLayers = 1;
        info.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        // We present by blit or by the bicubic upscale pass (a colour attachment);
        // installed overlays may also render into acquired images. Transfer source
        // only serves Capture::window.
        info.imageUsage |= caps.supportedUsageFlags & (VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
        swapchain_readable = (info.imageUsage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
        info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
        info.preTransform = caps.currentTransform;
        info.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
        info.presentMode = present_mode = mode;
        info.clipped = VK_TRUE;
        VkSwapchainKHR old = swapchain;
        info.oldSwapchain = old;
        check(vkCreateSwapchainKHR(device, &info, nullptr, &swapchain), "vkCreateSwapchainKHR");
        if (old) vkDestroySwapchainKHR(device, old, nullptr);
        extent = e;

        vkGetSwapchainImagesKHR(device, swapchain, &n, nullptr);
        images.resize(n);
        vkGetSwapchainImagesKHR(device, swapchain, &n, images.data());
        if (info.imageUsage & VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT)
            for (VkImage image : images) image_views.push_back(make_view(image, colour_format, VK_IMAGE_ASPECT_COLOR_BIT));
        VkSemaphoreCreateInfo s{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        for (std::size_t i = 0; i < images.size(); ++i) {
            VkSemaphore done;
            check(vkCreateSemaphore(device, &s, nullptr, &done), "vkCreateSemaphore(render_finished)");
            render_finished.push_back(done);
        }
        return true;
    }

    bool recreate_swapchain() {
        vkDeviceWaitIdle(device);
        destroy_swapchain_resources();
        ++recreations;
        swapchain_dirty = false;
        if (!create_swapchain()) {
            swapchain_dirty = true; // try again once the window has area
            return false;
        }
        return true;
    }

    VkShaderModule module(std::span<const std::uint32_t> code) {
        VkShaderModuleCreateInfo info{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
        info.codeSize = code.size_bytes();
        info.pCode = code.data();
        VkShaderModule m;
        check(vkCreateShaderModule(device, &info, nullptr, &m), "vkCreateShaderModule");
        return m;
    }

    VkPipeline make_pipeline(std::span<const std::uint32_t> vs, std::span<const std::uint32_t> fs,
                             const VkVertexInputBindingDescription& binding,
                             std::span<const VkVertexInputAttributeDescription> attributes,
                             VkPrimitiveTopology topology, bool depth_write, bool dynamic_depth_test,
                             VkPipelineLayout pipeline_layout = VK_NULL_HANDLE, bool alpha_blend = false,
                             bool scene = true, VkCullModeFlags cull = VK_CULL_MODE_NONE,
                             bool hair_blend = false, VkPipelineCache cache=VK_NULL_HANDLE, bool dynamic_cull = false,
                             bool additive = false, VkCompareOp depth_compare = VK_COMPARE_OP_GREATER_OR_EQUAL,
                             VkColorComponentFlags colour_write = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                                                  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                             const VkPipelineColorBlendAttachmentState* blend_state = nullptr, // exact blend (the spline ribbons)
                             bool single_sampled = false, VkFrontFace front_face = VK_FRONT_FACE_COUNTER_CLOCKWISE, // HOST: the reflection cube
                             VkFormat colour_attachment = VK_FORMAT_UNDEFINED) { // ==== TAS tools ==== another target's format (a swapchain's)
        // ==== shader libraries ==== a heavy map fragment shader this set compiles once (compile_map_pipelines): wait for it here
        // (another worker compiles it) and link it below; none (a cache-only check that missed it): no pipeline either
        PipelineLibrary fragment_library;
        if (map_fragment_libraries && !dynamic_depth_test)
            for (const auto& shared : *map_fragment_libraries)
                if (shared.words == fs.data() && shared.spec == map_fragment_specialization) {
                    fragment_library = shared.library.get();
                    if (!fragment_library) return VK_NULL_HANDLE;
                    break;
                }
        VkShaderModule v = module(vs), f = fragment_library ? VK_NULL_HANDLE : module(fs);
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, v, "main", nullptr};
        // map.frag's s3_frame_off while compile_map_pipelines builds a variant on this thread (nullptr otherwise; a shader without
        // the constant ignores it)
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main", map_fragment_specialization};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());
        input.pVertexAttributeDescriptions = attributes.data();
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = topology;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = 1;
        viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = cull; // generic/collision paths remain uncull(ed); dynamic_cull: set per draw (vkCmdSetCullMode)
        // With the projection's Y flip, VK_FRONT_FACE_COUNTER_CLOCKWISE classifies
        // triangles whose authored corners are CCW in right-handed view space as front.
        // TU3's Xenos cullmode 5 (removes window-space CW triangles) is VK_CULL_MODE_BACK_BIT here, 6 is FRONT (research/CULLING.md).
        raster.frontFace = front_face;
        raster.lineWidth = 1.f;
        // Scene pipelines draw into the multisampled pass; the UI draws after the
        // resolve, single-sampled and without a depth attachment.
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = scene && !single_sampled ? samples : VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = depth_write ? VK_TRUE : VK_FALSE;
        depth.depthCompareOp = depth_compare; // default GREATER_OR_EQUAL: reverse-Z
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = colour_write; // default RGBA; the DMO ghost passes: none (8307DE88) / RGB (8307DE9C)
        if (alpha_blend) {
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend.colorBlendOp = VK_BLEND_OP_ADD;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        if (additive) {
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.colorBlendOp = blend.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        if(hair_blend) {
            blend.srcAlphaBlendFactor=VK_BLEND_FACTOR_SRC_ALPHA;
            blend.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT;
        }
        if (blend_state) blend = *blend_state;
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colour.attachmentCount = 1;
        colour.pAttachments = &blend;
        std::vector<VkDynamicState> dynamic{VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        if (dynamic_depth_test) dynamic.push_back(VK_DYNAMIC_STATE_DEPTH_TEST_ENABLE);
        if (dynamic_cull) dynamic.push_back(VK_DYNAMIC_STATE_CULL_MODE); // core in Vulkan 1.3
        const bool dynamic_depth = map_dynamic_depth && !fragment_library; // ==== performance ==== (a linked one has them from its library)
        if (dynamic_depth) { dynamic.push_back(VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE); dynamic.push_back(VK_DYNAMIC_STATE_DEPTH_COMPARE_OP); } // core in 1.3
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = static_cast<std::uint32_t>(dynamic.size());
        dyn.pDynamicStates = dynamic.data();
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        const VkFormat attachment_format = colour_attachment != VK_FORMAT_UNDEFINED ? colour_attachment : render_format; // internal target, not the swapchain
        rendering.pColorAttachmentFormats = &attachment_format;
        rendering.depthAttachmentFormat = scene ? depth_format : VK_FORMAT_UNDEFINED;

        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pDepthStencilState = &depth;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = pipeline_layout ? pipeline_layout : layout;
        // SKATE3_SHADER_STATS: only the large shaders (the map / character programs), not every small helper pipeline.
        const bool stats = get_pipeline_executables && fs.size() > 20000;
        if (stats) info.flags |= VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR;
        if (map_cache_only && pipeline_cache_control) info.flags |= VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT;
        if (fragment_library) {
            // ==== shader libraries ==== this pipeline's own states (vertex input, vertex shader, rasterizer, blend, formats) as a
            // small library, linked with the shared fragment library (fast linking: no compile of the fragment shader here)
            const auto link_began = std::chrono::steady_clock::now();
            VkGraphicsPipelineLibraryCreateInfoEXT part{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT, &rendering,
                VK_GRAPHICS_PIPELINE_LIBRARY_VERTEX_INPUT_INTERFACE_BIT_EXT | VK_GRAPHICS_PIPELINE_LIBRARY_PRE_RASTERIZATION_SHADERS_BIT_EXT |
                VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_OUTPUT_INTERFACE_BIT_EXT};
            VkGraphicsPipelineCreateInfo own = info;
            own.pNext = &part;
            own.flags |= VK_PIPELINE_CREATE_LIBRARY_BIT_KHR;
            own.stageCount = 1; // the vertex stage
            own.pDepthStencilState = nullptr; // the fragment library's
            VkPipeline own_part = VK_NULL_HANDLE;
            const VkResult made = vkCreateGraphicsPipelines(device, cache, 1, &own, nullptr, &own_part);
            vkDestroyShaderModule(device, v, nullptr);
            if (made == VK_PIPELINE_COMPILE_REQUIRED) return VK_NULL_HANDLE; // map_cache_only: not in the cache
            check(made, "vkCreateGraphicsPipelines(map pipeline library)");
            PipelineLibrary rest = own_library(own_part);
            const VkPipeline parts[2] = {fragment_library.get(), own_part};
            const VkPipelineLibraryCreateInfoKHR link{VK_STRUCTURE_TYPE_PIPELINE_LIBRARY_CREATE_INFO_KHR, nullptr, 2, parts};
            VkGraphicsPipelineCreateInfo whole{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
            whole.pNext = &link;
            whole.layout = info.layout;
            VkPipeline pipeline = VK_NULL_HANDLE;
            check(vkCreateGraphicsPipelines(device, cache, 1, &whole, nullptr, &pipeline), "vkCreateGraphicsPipelines(link map pipeline)");
            {
                std::lock_guard lock(linked_lock);
                linked_pipelines[pipeline] = LinkedPipeline{std::move(fragment_library), std::move(rest), depth.depthWriteEnable, depth.depthCompareOp};
            }
            any_linked.store(true, std::memory_order_release);
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - link_began).count();
            if (ms > 25.) std::cout << "LOADING pipeline_link ms=" << ms << " vs_words=" << vs.size() << " fs_words=" << fs.size() << '\n';
            return pipeline;
        }
        VkPipeline pipeline = VK_NULL_HANDLE;
        const auto create_began = std::chrono::steady_clock::now();
        const VkResult r = vkCreateGraphicsPipelines(device, cache, 1, &info, nullptr, &pipeline);
        if (stats && r == VK_SUCCESS)
            print_shader_stats(pipeline, fs.size(), map_fragment_specialization ? *static_cast<const std::uint32_t*>(map_fragment_specialization->pData) : 0u);
        { // ==== loading times ==== a pipeline the driver had to compile (no cache hit) shows here
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - create_began).count();
            if (ms > 25.) std::cout << "LOADING pipeline_create ms=" << ms << " vs_words=" << vs.size() << " fs_words=" << fs.size() << " app_cache=" << (cache != VK_NULL_HANDLE) << '\n';
        }
        vkDestroyShaderModule(device, v, nullptr);
        vkDestroyShaderModule(device, f, nullptr);
        if (r == VK_PIPELINE_COMPILE_REQUIRED) return VK_NULL_HANDLE; // map_cache_only: not in the cache
        check(r, "vkCreateGraphicsPipelines");
        if (dynamic_depth) { // ==== performance ==== bind_map_pipeline sets its own depth states, as for a linked pipeline
            { std::lock_guard lock(linked_lock); linked_pipelines[pipeline] = LinkedPipeline{PipelineLibrary{}, PipelineLibrary{}, depth.depthWriteEnable, depth.depthCompareOp}; }
            any_linked.store(true, std::memory_order_release);
        }
        return pipeline;
    }

    void create_pipelines() {
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushConstants)};
        VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        l.pushConstantRangeCount = 1;
        l.pPushConstantRanges = &range;
        check(vkCreatePipelineLayout(device, &l, nullptr, &layout), "vkCreatePipelineLayout");

        const VkVertexInputBindingDescription cb{0, sizeof(CollisionVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription ca[] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(CollisionVertex, position)},
            {1, 0, VK_FORMAT_R32G32B32_UINT, offsetof(CollisionVertex, surface_group)}};
        collision_pipeline = make_pipeline(collision_vert_spv, collision_frag_spv, cb, ca,
                                           VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, true, false);
        const VkVertexInputBindingDescription lb{0, sizeof(LineVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription la[] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(LineVertex, position)},
            {1, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(LineVertex, rgba)}};
        lines_pipeline = make_pipeline(lines_vert_spv, lines_frag_spv, lb, la,
                                       VK_PRIMITIVE_TOPOLOGY_LINE_LIST, false, true);
        create_blur_pipeline();
        create_bloom_pipeline();
        create_park_postfx();
        create_ambient_occlusion();
        create_depth_of_field();
        create_shadow_resources();
        char* timing = nullptr;
        std::size_t timing_length = 0;
        if (_dupenv_s(&timing, &timing_length, "SKATE3_GPU_TIMING") == 0 && timing && *timing && *timing != '0') {
            if (limits.timestampComputeAndGraphics) {
                VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
                q.queryType = VK_QUERY_TYPE_TIMESTAMP;
                q.queryCount = frames_in_flight * 3;
                check(vkCreateQueryPool(device, &q, nullptr, &timing_pool), "vkCreateQueryPool(GPU timing)");
            } else std::cout << "GPU_TIMING unavailable: no graphics-queue timestamps\n";
        }
        render_stats = timing && *timing && *timing != '0';
        if (limits.timestampComputeAndGraphics) { // ==== gpu load ==== last_frame_gpu_ms
            VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
            q.queryType = VK_QUERY_TYPE_TIMESTAMP;
            q.queryCount = frames_in_flight * 2;
            if (vkCreateQueryPool(device, &q, nullptr, &budget_pool) != VK_SUCCESS) budget_pool = VK_NULL_HANDLE;
        }
        {
            char* passes = nullptr;
            std::size_t passes_length = 0;
            if (_dupenv_s(&passes, &passes_length, "SKATE3_GPU_PASSES") == 0 && passes && *passes == '1' && limits.timestampComputeAndGraphics) {
                VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
                q.queryType = VK_QUERY_TYPE_TIMESTAMP;
                q.queryCount = frames_in_flight * pass_marks;
                check(vkCreateQueryPool(device, &q, nullptr, &passes_pool), "vkCreateQueryPool(GPU passes)");
            }
            std::free(passes);
        }
        std::free(timing);
        char* stats = nullptr;
        std::size_t stats_length = 0;
        if (_dupenv_s(&stats, &stats_length, "SKATE3_RENDER_STATS") == 0 && stats && *stats == '1') render_stats = true;
        std::free(stats);
        char* ab = nullptr;
        std::size_t ab_length = 0;
        cull_ab = _dupenv_s(&ab, &ab_length, "SKATE3_CULL_AB") == 0 && ab && *ab == '1';
        std::free(ab);
        ab = nullptr;
        proxy_ab = _dupenv_s(&ab, &ab_length, "SKATE3_PROXY_AB") == 0 && ab && *ab == '1';
        std::free(ab);
        ab = nullptr;
        weather_ab = _dupenv_s(&ab, &ab_length, "SKATE3_WEATHER_AB") == 0 && ab && *ab == '1';
        std::free(ab);
        ab = nullptr;
        alpha_ab = _dupenv_s(&ab, &ab_length, "SKATE3_EARLY_ALPHA") == 0 && ab && ab[0] == 'a' && ab[1] == 'b';
        std::free(ab);
        ab = nullptr;
        prepass_ab = _dupenv_s(&ab, &ab_length, "SKATE3_ALPHA_PREPASS") == 0 && ab && ab[0] == 'a' && ab[1] == 'b';
        std::free(ab);
        if (cull_ab || proxy_ab || weather_ab || alpha_ab || prepass_ab) render_stats = true;
        if (render_stats && physical_features.pipelineStatisticsQuery) {
            VkQueryPoolCreateInfo q{VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO};
            q.queryType = VK_QUERY_TYPE_PIPELINE_STATISTICS;
            q.queryCount = frames_in_flight;
            q.pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_PRIMITIVES_BIT;
            // SKATE3_MAP_FRAGMENTS=1: the opaque map draws' fragment shader invocations instead of the frame's primitives (two
            // pipeline statistics queries cannot be active at once)
            char* mf = nullptr;
            std::size_t mf_length = 0;
            const bool map_fragments = _dupenv_s(&mf, &mf_length, "SKATE3_MAP_FRAGMENTS") == 0 && mf && (*mf == '1' || *mf == '2');
            map_fragments_main_only = map_fragments && *mf == '2'; // =2: the world pass alone (not its depth pre-pass)
            std::free(mf);
            if (map_fragments) {
                q.pipelineStatistics = VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT;
                check(vkCreateQueryPool(device, &q, nullptr, &map_fragment_pool), "vkCreateQueryPool(map fragments)");
            } else check(vkCreateQueryPool(device, &q, nullptr, &stats_pool), "vkCreateQueryPool(render stats)");
        }
    }

    // RENDER_STATS: the frame slot's previous primitive count (its fence has signalled), then the window's averages every 120 frames.
    void read_render_stats(double cull_ms, std::uint64_t recorded_calls, std::uint64_t recorded_items) {
        if (!render_stats) return;
        if (stats_pool && stats_written[frame]) {
            std::uint64_t primitives = 0;
            if (vkGetQueryPoolResults(device, stats_pool, frame, 1, sizeof primitives, &primitives, sizeof primitives, VK_QUERY_RESULT_64_BIT) ==
                VK_SUCCESS)
                stats_primitives += static_cast<double>(primitives);
        }
        if (map_fragment_pool && map_fragments_written[frame]) {
            std::uint64_t fragments = 0;
            if (vkGetQueryPoolResults(device, map_fragment_pool, frame, 1, sizeof fragments, &fragments, sizeof fragments, VK_QUERY_RESULT_64_BIT) == VK_SUCCESS)
                stats_map_fragments += static_cast<double>(fragments);
            map_fragments_written[frame] = false;
        }
        stats_draw_calls += static_cast<double>(recorded_calls);
        stats_draw_items += static_cast<double>(recorded_items);
        stats_map_triangles += map_opaque_visible.triangles;
        stats_map_ranges += static_cast<double>(map_opaque_visible.ranges.size());
        stats_visible_clusters += map_opaque_visible.visible_clusters;
        stats_area_culled += map_opaque_visible.area_culled;
        stats_curtain_culled += map_opaque_visible.curtain_culled + map_blend_visible.curtain_culled;
        stats_distance_culled += map_opaque_visible.distance_culled + map_blend_visible.distance_culled; // ==== performance mode ====
        stats_anti += static_cast<double>(anti_frustums.size());
        if (map_residency_on) {
            stats_resident_cells += residency_frame.resident_cells;
            stats_proxy_sets += residency_frame.proxy_sets_drawn;
            stats_full_sets += residency_frame.full_sets_drawn;
            stats_residency_hidden += map_opaque_visible.residency_hidden;
        }
        stats_blend_triangles += map_blend_drawn / 3;
        stats_cull_ms += cull_ms;
        stats_record_ms += last_record_ms;
        if (++stats_frames < 120) return;
        const double n = stats_frames;
        std::cout << "RENDER_STATS" << (cull_ab ? (ab_off ? " mode nocull" : " mode cull") : "") << (proxy_ab ? (ab_off ? " mode full" : " mode proxy") : "") << (weather_ab ? (ab_off ? " mode clear" : " mode weather") : "") << (alpha_ab ? (ab_off ? " mode late_alpha" : " mode early_alpha") : "") << (prepass_ab ? (ab_off ? " mode no_alpha_prepass" : " mode alpha_prepass") : "") << " gpu_ms "
                  << (stats_gpu_frames ? stats_gpu_ms / stats_gpu_frames : 0.0) << " cpu_record_ms " << stats_record_ms / n << " draw_calls " << stats_draw_calls / n << " draws " << stats_draw_items / n << " primitives "
                  << stats_primitives / n << " map_opaque_triangles " << stats_map_triangles / n << " of " << map_opaque_indices / 3
                  << " map_ranges " << stats_map_ranges / n << " clusters " << stats_visible_clusters / n << " of " << map_opaque_clusters.size()
                  << " area_culled " << stats_area_culled / n << " curtain_culled " << stats_curtain_culled / n << " distance_culled " << stats_distance_culled / n << " anti_frustums " << stats_anti / n
                  << " of " << map_curtains.size() << " actors_drawn " << actor_drawn_scene << " actors_hidden " << actor_hidden << " actors_culled "
                  << actor_culled_scene << " actor_tile_culls " << actor_culled_tiles << " map_blend_triangles " << stats_blend_triangles / n << " of "
                  << map_blend_indices / 3 << " cull_ms " << stats_cull_ms / n << (map_islands ? " islands" : " host_blocks");
        if (map_fragment_pool && stats_pixels > 0)
            std::cout << " map_fragments " << stats_map_fragments / n << " per_pixel " << stats_map_fragments / stats_pixels;
        if (map_residency.active())
            std::cout << " resident_cells " << stats_resident_cells / n << " of " << map_residency.cells.size() << " full_sets " << stats_full_sets / n
                      << " proxy_cells " << stats_proxy_sets / n << " residency_hidden " << stats_residency_hidden / n << " focus_cell "
                      << residency_frame.focus_cell.x << ',' << residency_frame.focus_cell.z;
        std::cout << '\n';
        stats_resident_cells = stats_proxy_sets = stats_full_sets = stats_residency_hidden = 0;
        stats_frames = 0;
        stats_draw_calls = stats_draw_items = stats_map_triangles = stats_map_ranges = stats_visible_clusters = stats_area_culled =
            stats_blend_triangles = stats_cull_ms = stats_primitives = stats_curtain_culled = stats_distance_culled = stats_anti = stats_gpu_ms = stats_record_ms = 0;
        stats_map_fragments = stats_pixels = 0;
        stats_gpu_frames = 0;
        if (cull_ab || proxy_ab || weather_ab || alpha_ab || prepass_ab) ab_off = !ab_off;
    }

    // SKATE3_GPU_TIMING: the frame slot's previous timestamps (its fence has signalled).
    double read_timing() {
        if (!timing_pool || !timing_written[frame]) return -1.0;
        std::array<std::uint64_t, 3> t{};
        if (vkGetQueryPoolResults(device, timing_pool, frame * 3, 3, sizeof t, t.data(), sizeof(std::uint64_t),
                                  VK_QUERY_RESULT_64_BIT) != VK_SUCCESS) return -1.0;
        const double ms = static_cast<double>(limits.timestampPeriod) * 1e-6;
        timing_frame_ms += static_cast<double>(t[2] - t[0]) * ms;
        last_gpu_ms = static_cast<double>(t[2] - t[0]) * ms;
        stats_gpu_ms += last_gpu_ms;
        ++stats_gpu_frames;
        timing_present_ms += static_cast<double>(t[2] - t[1]) * ms;
        if (++timing_frames < 120) return last_gpu_ms;
        std::cout << "GPU_TIMING frame_ms " << timing_frame_ms / timing_frames << " present_ms " << timing_present_ms / timing_frames
                  << " present " << present_path << ' ' << render_size.width << 'x' << render_size.height << " -> " << extent.width << 'x'
                  << extent.height << '\n';
        timing_frame_ms = timing_present_ms = 0.0;
        timing_frames = 0;
        if (!timing_intervals) return last_gpu_ms;
        const double n = timing_intervals;
        const char* mode = present_mode == VK_PRESENT_MODE_MAILBOX_KHR ? "mailbox" : present_mode == VK_PRESENT_MODE_IMMEDIATE_KHR ? "immediate"
                         : present_mode == VK_PRESENT_MODE_FIFO_RELAXED_KHR ? "fifo_relaxed" : "fifo";
        std::cout << "FRAME_TIMING interval_ms " << timing_interval_ms / n << " (" << 1000.0 * n / timing_interval_ms << " fps) draw_ms "
                  << timing_draw_ms / n << " fence_ms " << timing_fence_ms / n << " acquire_ms " << timing_acquire_ms / n
                  << " queue_present_ms " << timing_queue_present_ms / n << " host_ms " << (timing_interval_ms - timing_draw_ms) / n
                  << " mode " << mode << " images " << images.size() << '\n';
        timing_interval_ms = timing_fence_ms = timing_acquire_ms = timing_queue_present_ms = timing_draw_ms = 0.0;
        timing_intervals = 0;
        return last_gpu_ms;
    }

    // ---- Skate 3 dynamic shadows (research/SHADOWS.md) ----
    bool depth_stencil_sampleable(VkFormat f) const {
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(physical, f, &props);
        const VkFormatFeatureFlags need = VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
        return (props.optimalTilingFeatures & need) == need;
    }

    VkImageView make_view(VkImage image, VkFormat format, VkImageAspectFlags aspect) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = image;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D;
        v.format = format;
        v.subresourceRange = {aspect, 0, 1, 0, 1};
        VkImageView view;
        check(vkCreateImageView(device, &v, nullptr, &view), "vkCreateImageView(shadow)");
        return view;
    }

    VkPipeline make_shadow_fullscreen(std::span<const std::uint32_t> fs, VkPipelineLayout pipeline_layout, VkFormat format,
                                      bool additive = false, bool multiply = false, bool scale_up = false, bool alpha_blend = false) {
        const VkShaderModule v = module(shadow_quad_vert_spv), f = module(fs);
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, v, "main", nullptr};
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main", nullptr};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (additive) {
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.colorBlendOp = blend.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (scale_up) { // HOST ==== performance mode ==== the target + the target x the shader's colour (every factor in
            // 0..1, so an 8-bit target scales up and clamps as a shader would), its alpha kept
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = VK_BLEND_FACTOR_DST_COLOR;
            blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.colorBlendOp = VK_BLEND_OP_ADD;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (alpha_blend) { // HOST (depth of field): the shader's colour over the target by its alpha, the target's alpha kept
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            blend.colorBlendOp = VK_BLEND_OP_ADD;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.alphaBlendOp = VK_BLEND_OP_ADD;
        } else if (multiply) { // HOST (ambient occlusion): the target x the shader's colour, its alpha kept
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstColorBlendFactor = VK_BLEND_FACTOR_SRC_COLOR;
            blend.colorBlendOp = VK_BLEND_OP_ADD;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colour.attachmentCount = 1;
        colour.pAttachments = &blend;
        const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2;
        dyn.pDynamicStates = dynamic;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = pipeline_layout;
        VkPipeline pipeline;
        const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, v, nullptr);
        vkDestroyShaderModule(device, f, nullptr);
        check(r, "vkCreateGraphicsPipelines(shadow post)");
        return pipeline;
    }

    // ==== weather ==== (research/modding/WEATHER.md) the occlusion map, the drops' and the bolt's set and pipelines (created with the
    // shadow resources), and the previous frame's picture / depth at `size` (placeholders until the internal size is known). Every
    // image starts, and stays between its own writes, in the layout the map / weather descriptors name, so a draw may always bind them.
    void create_weather_resources() {
        make_image(Extent{weather_occlusion_size, weather_occlusion_size}, shadow_ds_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, weather_occl_image, weather_occl_memory, weather_occl_ds_view);
        weather_occl_depth_view = make_view(weather_occl_image, shadow_ds_format, VK_IMAGE_ASPECT_DEPTH_BIT);
        weather_occl = {};
        create_weather_history(Extent{16, 16});
        create_weather_track_image(4);
        create_probe_image(4, 1, 1); // ==== baked reflections ==== (one empty layer until a pack is set: apply_probe_pack)
        upload_textures({}, false, false, &weather_print_textures); // (white until the Weather pack's print is loaded: ensure_weather_print)
        weather_print_loaded = false;
        one_time_submit([&](VkCommandBuffer cb) {
            image_barrier(cb, weather_occl_image, VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT,
                          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        });
        const VkDescriptorSetLayoutBinding bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        sl.bindingCount = 2;
        sl.pBindings = bindings;
        check(vkCreateDescriptorSetLayout(device, &sl, nullptr, &weather_set_layout), "vkCreateDescriptorSetLayout(weather)");
        const VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
        VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        pl.setLayoutCount = 1;
        pl.pSetLayouts = &weather_set_layout;
        pl.pushConstantRangeCount = 1;
        pl.pPushConstantRanges = &range;
        check(vkCreatePipelineLayout(device, &pl, nullptr, &weather_layout), "vkCreatePipelineLayout(weather)");
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1}};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pi.maxSets = 1;
        pi.poolSizeCount = 2;
        pi.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pi, nullptr, &weather_pool), "vkCreateDescriptorPool(weather)");
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = weather_pool;
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &weather_set_layout;
        check(vkAllocateDescriptorSets(device, &ai, &weather_set), "vkAllocateDescriptorSets(weather)");
        weather_ubo = make_buffer(weather_ubo_stride * frames_in_flight, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check(vkMapMemory(device, weather_ubo.memory, 0, VK_WHOLE_SIZE, 0, &weather_ubo_mapped), "vkMapMemory(weather)");
        std::memset(weather_ubo_mapped, 0, static_cast<std::size_t>(weather_ubo_stride * frames_in_flight));
        const VkDescriptorImageInfo occlusion{shadow_receiver_point, weather_occl_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorBufferInfo block{weather_ubo.buffer, 0, sizeof(WeatherUniform)};
        const VkWriteDescriptorSet writes[] = {
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, weather_set, 0, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &occlusion, nullptr, nullptr},
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, weather_set, 1, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, nullptr, &block, nullptr}};
        vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);
        // (the drops' and the bolt's pipelines are made when the weather first needs them, from the Weather pack's shaders:
        // ensure_weather_pipelines)
    }
    // The drops' and the bolt's pipelines from the Weather pack's SPIR-V (render/host_sky.hpp host_weather_shaders: the pack the game
    // found, tools/deck_viewer/weather_pack.hpp), made once when the weather first needs them; none without the pack. The drops: no
    // vertex buffer (a binding with no attributes), blended SRC_ALPHA / ONE_MINUS_SRC_ALPHA with the scene's depth test, no depth write,
    // no culling; the bolt: its quads (position, across / brightness) added ONE / ONE.
    void ensure_weather_pipelines() {
        if (weather_fall_pipeline || weather_pipelines_tried || !weather_layout) return;
        const auto shaders = host_weather_shaders();
        if (!shaders || !shaders->complete()) return;
        weather_pipelines_tried = true;
        try {
            const VkVertexInputBindingDescription none{0, 16, VK_VERTEX_INPUT_RATE_VERTEX};
            weather_fall_pipeline = make_pipeline(shaders->fall_vert, shaders->fall_frag, none, {}, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                                  false, false, weather_layout, true, true);
            const VkVertexInputBindingDescription bolt{0, 5 * sizeof(float), VK_VERTEX_INPUT_RATE_VERTEX};
            const VkVertexInputAttributeDescription bolt_attributes[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
                                                                        {1, 0, VK_FORMAT_R32G32_SFLOAT, 3 * sizeof(float)}};
            weather_bolt_pipeline = make_pipeline(shaders->bolt_vert, shaders->bolt_frag, bolt, bolt_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                                  false, false, weather_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, true);
            if (shaders->splash()) { // the wheels' spray: one instance a drop (position, velocity, age / size), blended as the drops are
                const VkVertexInputBindingDescription drop{0, 8 * sizeof(float), VK_VERTEX_INPUT_RATE_INSTANCE};
                const VkVertexInputAttributeDescription drop_attributes[] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0},
                                                                            {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 3 * sizeof(float)},
                                                                            {2, 0, VK_FORMAT_R32G32_SFLOAT, 6 * sizeof(float)}};
                weather_splash_pipeline = make_pipeline(shaders->splash_vert, shaders->splash_frag, drop, drop_attributes,
                                                        VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, false, false, weather_layout, true, true);
            }
            std::cout << "WEATHER drops and bolt pipelines made from the Weather pack's shaders\n";
        } catch (const std::exception& e) {
            std::cout << "WEATHER the Weather pack's shaders could not be used: " << e.what() << " (no drops or bolt)\n";
            for (VkPipeline* pipeline : {&weather_fall_pipeline, &weather_bolt_pipeline, &weather_splash_pipeline})
                if (*pipeline) { vkDestroyPipeline(device, *pipeline, nullptr); *pipeline = VK_NULL_HANDLE; }
        }
    }
    // The wheels' track image, `side` texels square, all zero, in the layout map binding 23 names; at the full size also this frame slot's
    // staging buffers (mapped) the changed rectangles are copied through.
    void create_weather_track_image(std::uint32_t side) {
        destroy_image(weather_track_image, weather_track_memory, weather_track_view);
        make_image(Extent{side, side}, VK_FORMAT_R8G8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                   weather_track_image, weather_track_memory, weather_track_view);
        one_time_submit([&](VkCommandBuffer cb) {
            image_barrier(cb, weather_track_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            const VkClearColorValue zero{};
            const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
            vkCmdClearColorImage(cb, weather_track_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &zero, 1, &range);
            image_barrier(cb, weather_track_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });
        weather_tracks_full = side == static_cast<std::uint32_t>(render::WeatherTracks::size);
        for (std::size_t f = 0; f < frames_in_flight; ++f) {
            if (weather_track_mapped[f]) { vkUnmapMemory(device, weather_track_staging[f].memory); weather_track_mapped[f] = nullptr; }
            destroy(weather_track_staging[f]);
            weather_track_copies[f].clear();
            if (!weather_tracks_full) continue;
            const VkDeviceSize bytes = VkDeviceSize{render::WeatherTracks::size} * render::WeatherTracks::size * render::WeatherTracks::texel_bytes;
            weather_track_staging[f] = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            check(vkMapMemory(device, weather_track_staging[f].memory, 0, VK_WHOLE_SIZE, 0, &weather_track_mapped[f]), "vkMapMemory(weather tracks)");
        }
        weather_tracks.clear(); // (everything uploaded again)
        weather_print_table = {};
        weather_next_print = 1;
    }
    // The Weather pack's shoe print (render/host_sky.hpp HostWeatherShaders::print: RGBA8, R with its tread), uploaded with its mips
    // once the pack is read; until then map.frag draws an oval sole.
    void ensure_weather_print() {
        if (weather_print_loaded) return;
        const auto shaders = host_weather_shaders();
        if (!shaders || shaders->print.empty() || !shaders->print_width || !shaders->print_height) return;
        weather_print_loaded = true;
        assets::SkateTexture t;
        t.name = "weather_footprint";
        t.width = shaders->print_width;
        t.height = shaders->print_height;
        t.rgba = shaders->print;
        vkDeviceWaitIdle(device);
        for (Texture& old : weather_print_textures) destroy_image(old.image, old.memory, old.view);
        weather_print_textures.clear();
        upload_textures(std::span(&t, 1), false, false, &weather_print_textures);
        write_map_shadow_descriptors();
        std::cout << "WEATHER shoe print " << t.width << "x" << t.height << " from the Weather pack\n";
    }
    void destroy_weather_history() {
        for (std::size_t f = 0; f < frames_in_flight; ++f) {
            destroy_image(weather_prev_colour[f], weather_prev_colour_memory[f], weather_prev_colour_view[f]);
            destroy_image(weather_prev_depth[f], weather_prev_depth_memory[f], weather_prev_depth_view[f]);
            weather_history_valid[f] = false;
        }
    }
    // Both pairs (at rest: the picture SHADER_READ_ONLY, the depth DEPTH_STENCIL_READ_ONLY; the depth is also a resolve target)
    void create_weather_history(Extent size) {
        destroy_weather_history();
        for (std::size_t f = 0; f < frames_in_flight; ++f) {
            make_image(size, render_format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                       weather_prev_colour[f], weather_prev_colour_memory[f], weather_prev_colour_view[f]);
            make_image(size, depth_format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
                       VK_IMAGE_ASPECT_DEPTH_BIT, weather_prev_depth[f], weather_prev_depth_memory[f], weather_prev_depth_view[f]);
        }
        one_time_submit([&](VkCommandBuffer cb) {
            for (std::size_t f = 0; f < frames_in_flight; ++f) {
                image_barrier(cb, weather_prev_colour[f], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                              VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                image_barrier(cb, weather_prev_depth[f], VK_IMAGE_ASPECT_DEPTH_BIT, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                              VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
            }
        });
        weather_prev_size = size;
    }
    void destroy_weather_resources() {
        for (VkPipeline* pipeline : {&weather_fall_pipeline, &weather_bolt_pipeline, &weather_splash_pipeline})
            if (*pipeline) { vkDestroyPipeline(device, *pipeline, nullptr); *pipeline = VK_NULL_HANDLE; }
        for (auto& b : weather_splash_vertices) destroy(b);
        for (std::size_t f = 0; f < frames_in_flight; ++f) {
            if (weather_track_mapped[f]) { vkUnmapMemory(device, weather_track_staging[f].memory); weather_track_mapped[f] = nullptr; }
            destroy(weather_track_staging[f]);
            weather_track_copies[f].clear();
        }
        destroy_image(weather_track_image, weather_track_memory, weather_track_view);
        weather_tracks_full = false;
        for (Texture& t : weather_print_textures) destroy_image(t.image, t.memory, t.view);
        weather_print_textures.clear();
        weather_print_loaded = false;
        destroy_probe_resources(); // ==== baked reflections ====
        if (weather_layout) { vkDestroyPipelineLayout(device, weather_layout, nullptr); weather_layout = VK_NULL_HANDLE; }
        if (weather_pool) { vkDestroyDescriptorPool(device, weather_pool, nullptr); weather_pool = VK_NULL_HANDLE; weather_set = VK_NULL_HANDLE; }
        if (weather_set_layout) { vkDestroyDescriptorSetLayout(device, weather_set_layout, nullptr); weather_set_layout = VK_NULL_HANDLE; }
        if (weather_ubo_mapped) { vkUnmapMemory(device, weather_ubo.memory); weather_ubo_mapped = nullptr; }
        destroy(weather_ubo);
        for (auto& b : weather_bolt_vertices) destroy(b);
        if (weather_occl_depth_view) { vkDestroyImageView(device, weather_occl_depth_view, nullptr); weather_occl_depth_view = VK_NULL_HANDLE; }
        destroy_image(weather_occl_image, weather_occl_memory, weather_occl_ds_view);
        destroy_weather_history();
        weather_occl = {};
        weather_pipelines_tried = false;
    }
    // This frame's weather (render/host_sky.hpp host_weather: none for a picture or in Performance Mode), the occlusion map's square
    // (snapped to 16 m, its top to 50 m) and its casters (the world-shadow pass's blocks over the square); drawn again only when those
    // change. Then the drops' block for this frame slot.
    void fit_weather_frame(const FrameParams& p, bool offscreen) {
        weather_occl_draw = false;
        weather_now = offscreen || !map_set || !p.show_map || p.map_view != MapView::lit || !weather_ubo_mapped || (weather_ab && ab_off) ? HostWeatherFrame{} : host_weather();
        const bool ground = weather_now.amount > 0.f || weather_now.snow > 0.f || weather_now.watery();
        if (!(ground || weather_now.overcast > 0.f || weather_now.sunshine > 0.f)) weather_now = {};
        if (weather_now.snow <= 0.f && weather_tracks.placed()) { // melted: its tracks and prints with it
            weather_tracks.clear();
            weather_print_table = {};
            weather_next_print = 1;
        }
        if (!ground) return; // only the sky (cloudy, sunny, the clouds still clearing): no drops, tracks or occlusion map to keep
        ensure_weather_pipelines();
        if (weather_now.snow > 0.f) ensure_weather_print();
        // the wheels' tracks and the footprints while snow lies (the image at its full size the first time: none while there is no snow,
        // no board and no one walking); the square follows the walker's feet, else the board
        const auto& wheels = weather_now.wheels;
        const auto& feet = weather_now.feet;
        if (weather_now.snow > 0.f && (wheels.valid || feet.walking)) {
            if (!weather_tracks_full) {
                vkDeviceWaitIdle(device);
                create_weather_track_image(static_cast<std::uint32_t>(render::WeatherTracks::size));
                write_map_shadow_descriptors();
            }
            float x = 0.f, z = 0.f;
            if (feet.walking) { x = 0.5f * (feet.toe[0][0] + feet.toe[1][0]); z = 0.5f * (feet.toe[0][2] + feet.toe[1][2]); }
            else for (const auto& w : wheels.position) { x += 0.25f * w[0]; z += 0.25f * w[2]; }
            weather_tracks.follow(x, z);
            if (wheels.valid)
                for (std::size_t i = 0; i < 4; ++i) weather_tracks.wheel(i, wheels.position[i], wheels.down[i]);
            const auto& prints = weather_now.footprints;
            if (!prints.empty() && prints.back().id < weather_footprint_id) weather_footprint_id = 0; // (a new scene's weather counts again)
            for (const auto& f : prints) {
                if (f.id <= weather_footprint_id) continue;
                weather_footprint_id = f.id;
                // a print-table entry (1..255, round and round: the oldest print's cells let go of it first)
                const std::uint32_t id = weather_next_print;
                weather_next_print = weather_next_print % 255u + 1u;
                auto& entry = weather_print_table[id];
                if (entry[3] != 0.f) weather_tracks.forget_print(static_cast<std::uint8_t>(id), {entry[0], entry[1]});
                entry = {f.centre[0], f.centre[1], std::atan2(f.heading[0], f.heading[1]), f.left ? 1.f : -1.f};
                weather_tracks.footprint(f.centre, f.heading, static_cast<std::uint8_t>(id));
            }
        }
        if (weather_now.watery() && (weather_prev_size.width != render_size.width || weather_prev_size.height != render_size.height) &&
            render_size.width && render_size.height) {
            // the wet ground's reflections need the previous picture at the internal size: made when the ground first gets wet (16 x 16
            // placeholders until then: no memory while it is dry) and again after a resize
            vkDeviceWaitIdle(device);
            create_weather_history(Extent{render_size.width, render_size.height});
            write_map_shadow_descriptors();
        }
        const float cx = std::round(p.camera_position.x / weather_occlusion_snap) * weather_occlusion_snap;
        const float cz = std::round(p.camera_position.z / weather_occlusion_snap) * weather_occlusion_snap;
        const float top = std::round((p.camera_position.y + weather_occlusion_up) / 50.f) * 50.f;
        const float h = weather_occlusion_half;
        std::vector<CullRun> runs;
        for (const auto& b : weather_occl_blocks) {
            if (map_residency_on && b.residency && !(b.residency < residency_frame.set_drawn.size() && residency_frame.set_drawn[b.residency])) continue;
            if (b.maximum.x < cx - h || b.minimum.x > cx + h || b.maximum.z < cz - h || b.minimum.z > cz + h || b.minimum.y > top) continue;
            if (!runs.empty() && runs.back().first + runs.back().count == b.first) runs.back().count += b.count;
            else runs.push_back({b.first, b.count, false});
        }
        const auto same = [&] {
            if (runs.size() != weather_occl.runs.size()) return false;
            for (std::size_t i = 0; i < runs.size(); ++i) if (runs[i].first != weather_occl.runs[i].first || runs[i].count != weather_occl.runs[i].count) return false;
            return true;
        };
        if (!(weather_occl.valid && weather_occl.x == cx && weather_occl.z == cz && weather_occl.top == top &&
              weather_occl.geometry == map_geometry_generation && same())) {
            weather_occl = {true, false, cx, cz, top, map_geometry_generation, std::move(runs)};
            weather_occl_draw = map_vertices.count && map_indices.count;
            // clip x from world x, clip y from world z (the map's rows follow +z), depth 0 at the top .. 1 at top - range
            weather_occl_matrix = {};
            weather_occl_matrix[0] = 1.f / h; weather_occl_matrix[12] = -cx / h;
            weather_occl_matrix[9] = 1.f / h; weather_occl_matrix[13] = -cz / h;
            weather_occl_matrix[6] = -1.f / weather_occlusion_range; weather_occl_matrix[14] = top / weather_occlusion_range;
            weather_occl_matrix[15] = 1.f;
        }
    }
    void record_weather_occlusion(VkCommandBuffer cb) {
        if (!weather_occl_draw || !shadow_caster_two_sided_pipeline) return;
        weather_occl_draw = false;
        constexpr VkImageAspectFlags aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        constexpr VkPipelineStageFlags2 tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr VkAccessFlags2 write = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        constexpr VkPipelineStageFlags2 readers = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
        image_barrier(cb, weather_occl_image, aspect, readers, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                      tests, write, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ds{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        ds.imageView = weather_occl_ds_view;
        ds.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ds.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ds.clearValue.depthStencil = {1.f, 0};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {weather_occlusion_size, weather_occlusion_size}};
        rendering.layerCount = 1;
        rendering.pDepthAttachment = &ds;
        rendering.pStencilAttachment = &ds;
        vkCmdBeginRendering(cb, &rendering);
        const VkViewport viewport{0.f, 0.f, static_cast<float>(weather_occlusion_size), static_cast<float>(weather_occlusion_size), 0.f, 1.f};
        const VkRect2D scissor{{0, 0}, {weather_occlusion_size, weather_occlusion_size}};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_caster_two_sided_pipeline);
        PushConstants push{};
        std::memcpy(push.view_projection, weather_occl_matrix.data(), sizeof push.view_projection);
        vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        const VkDeviceSize origin = 0;
        vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &origin);
        vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
        for (const CullRun& run : weather_occl.runs) vkCmdDrawIndexed(cb, run.count, 1, run.first, 0, 0);
        vkCmdEndRendering(cb);
        image_barrier(cb, weather_occl_image, aspect, tests, write, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, readers,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        weather_occl.drawn = true;
        static bool said = false;
        if (!said) {
            said = true;
            std::size_t triangles = 0;
            for (const auto& r : weather_occl.runs) triangles += r.count / 3;
            std::cout << "WEATHER occlusion map " << weather_occlusion_size << "x" << weather_occlusion_size << " over " << 2.f * weather_occlusion_half
                      << " m at " << weather_occl.x << "," << weather_occl.z << " top " << weather_occl.top << ": " << weather_occl.runs.size()
                      << " draws, " << triangles << " triangles\n";
        }
    }
    // After the scene pass: this frame's pair (weather_prev_*[frame]), which the next frame's wet ground reflects (host_weather_ssr):
    // the picture copied in; the depth already resolved into it (weather_depth_direct: the scene pass's resolve target) or copied from
    // the stored / resolved scene depth. Every image comes back to the layout the passes after expect (the pair to its resting layouts).
    void record_weather_history(VkCommandBuffer cb, VkExtent2D internal, const FrameParams& p) {
        const bool direct = weather_depth_direct;
        weather_depth_direct = false;
        const VkImage depth_source = direct ? VK_NULL_HANDLE : msaa_image ? park_depth_image : depth_image;
        weather_history_valid[frame] = false;
        if (!direct && !depth_source) return;
        if (weather_prev_size.width != internal.width || weather_prev_size.height != internal.height)
            return; // recreated between frames (ensure_render_targets): skip this one (direct needs the size too: never set then)
        constexpr VkPipelineStageFlags2 copy = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        constexpr VkPipelineStageFlags2 tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr VkPipelineStageFlags2 after = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        constexpr VkAccessFlags2 any = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        const VkImage colour_to = weather_prev_colour[frame], depth_to = weather_prev_depth[frame];
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        image_barrier(cb, colour_to, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        if (!direct) {
            image_barrier(cb, depth_source, VK_IMAGE_ASPECT_DEPTH_BIT, tests | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                          copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            image_barrier(cb, depth_to, VK_IMAGE_ASPECT_DEPTH_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL, copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        }
        VkImageCopy region{};
        region.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        region.dstSubresource = region.srcSubresource;
        region.extent = {internal.width, internal.height, 1};
        vkCmdCopyImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, colour_to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        if (!direct) {
            region.srcSubresource.aspectMask = region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
            vkCmdCopyImage(cb, depth_source, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, depth_to, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        }
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      after, any, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        image_barrier(cb, colour_to, VK_IMAGE_ASPECT_COLOR_BIT, copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (direct) { // the scene pass's depth resolve wrote it (COLOR_ATTACHMENT_OUTPUT, as resolves are)
            image_barrier(cb, depth_to, VK_IMAGE_ASPECT_DEPTH_BIT, tests | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        } else {
            image_barrier(cb, depth_source, VK_IMAGE_ASPECT_DEPTH_BIT, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          after, any, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
            image_barrier(cb, depth_to, VK_IMAGE_ASPECT_DEPTH_BIT, copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        }
        std::memcpy(weather_prev_vp[frame].data(), p.view_projection.data(), sizeof(float) * 16);
        weather_history_valid[frame] = true;
    }
    // ==== weather ==== this frame's weather into the frame block (map.frag host_weather_*) and the drops' block, and the bolt's quads.
    // The overcast: the sun dimmed and the sky's light greyed (map.frag relights the baked world by them, or host_dynamic_light with
    // Dynamic Lighting on); a custom sky keeps its light level (a night sky stays night), its clouds that level's grey with a warm glow
    // of the town under them at night. HOST display choices, not retail data.
    // SKATE3_WEATHER_PARTS (diagnostic, the cost of each part): 1 no reflections (SSR), 2 no drops, 8 no history copy, 16 no burial in
    // the snow's layer (map.frag host_snow_buries), 32 no sky-cover lookups, 64 no wet ground, 128 no overcast relight (map.frag
    // host_weather_parts: the same shader, the part skipped)
    static std::uint32_t weather_parts_off() {
        static const std::uint32_t off = [] { char* v = nullptr; std::size_t n = 0; std::uint32_t o = 0; if (_dupenv_s(&v, &n, "SKATE3_WEATHER_PARTS") == 0 && v) o = static_cast<std::uint32_t>(std::strtoul(v, nullptr, 10)); std::free(v); return o; }();
        return off;
    }
    void write_weather(const FrameParams& p, ShadowUniform& u) {
        weather_fall_count[frame] = 0;
        weather_bolt_count[frame] = 0;
        weather_splash_count[frame] = 0;
        weather_track_copies[frame].clear();
        const HostWeatherFrame& w = weather_now;
        if (!(w.amount > 0.f || w.snow > 0.f || w.watery() || w.overcast > 0.f || w.sunshine > 0.f)) return;
        // the wheels' tracks: the rectangles changed since the last upload, packed into this slot's staging buffer (copied in before the
        // scene pass: record_weather_tracks)
        if (weather_tracks_full && weather_tracks.placed() && weather_track_mapped[frame]) {
            auto* out = static_cast<std::uint8_t*>(weather_track_mapped[frame]);
            VkDeviceSize at = 0;
            const std::uint8_t* texels = weather_tracks.data();
            auto rects = weather_tracks.take_dirty();
            VkDeviceSize total = 0;
            for (const auto& r : rects) total += static_cast<VkDeviceSize>(r.w) * r.h;
            if (total > VkDeviceSize{render::WeatherTracks::size} * render::WeatherTracks::size) // (overlapping rectangles: the whole square)
                rects = {render::WeatherTracks::Rect{0, 0, render::WeatherTracks::size, render::WeatherTracks::size}};
            for (const auto& r : rects) {
                constexpr std::size_t bytes = render::WeatherTracks::texel_bytes;
                for (int row = 0; row < r.h; ++row)
                    std::memcpy(out + at + static_cast<VkDeviceSize>(row) * r.w * bytes,
                                texels + (static_cast<std::size_t>(r.z + row) * render::WeatherTracks::size + r.x) * bytes, static_cast<std::size_t>(r.w) * bytes);
                VkBufferImageCopy c{};
                c.bufferOffset = at;
                c.bufferRowLength = static_cast<std::uint32_t>(r.w);
                c.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                c.imageOffset = {r.x, r.z, 0};
                c.imageExtent = {static_cast<std::uint32_t>(r.w), static_cast<std::uint32_t>(r.h), 1};
                weather_track_copies[frame].push_back(c);
                at += static_cast<VkDeviceSize>(r.w) * r.h * render::WeatherTracks::texel_bytes;
            }
            u.host_weather_tracks[0] = weather_tracks.origin_x();
            u.host_weather_tracks[1] = weather_tracks.origin_z();
            u.host_weather_tracks[2] = render::WeatherTracks::inverse_span();
            u.host_weather_tracks[3] = w.snow > 0.f ? 1.f : 0.f;
            u.host_weather_print[0] = 0.11f; u.host_weather_print[1] = 0.29f; u.host_weather_print[2] = 0.9f;
            u.host_weather_print[3] = weather_print_loaded ? 1.f : 0.f;
            std::memcpy(u.host_weather_prints, weather_print_table.data(), sizeof u.host_weather_prints);
            // the ground under the player: what stands in the snow's layer there is buried in it (map.frag host_snow_buries)
            if (w.ground.valid && w.snow > 0.f && !(weather_parts_off() & 16u)) {
                for (std::size_t c = 0; c < 3; ++c) u.host_snow_ground[c] = w.ground.normal[c];
                u.host_snow_ground[3] = w.ground.d;
                u.host_snow_reach[0] = w.ground.centre[0];
                u.host_snow_reach[1] = w.ground.centre[1];
                u.host_snow_reach[2] = w.ground.reach;
                u.host_snow_reach[3] = 1.f;
            }
        }
        const HostLighting l = host_lighting();
        const int kind = std::clamp(w.kind, 0, 3);
        const float i = std::clamp(w.intensity, 0.1f, 1.f);
        const float a = std::clamp(w.amount, 0.f, 1.f);
        const float level = u.host_sky[0] != 0.f ? std::clamp(l.sky_median * l.sky_scale / 0.35f, 0.02f, 1.f) : 1.f;
        const float dusk = std::clamp((level - 0.25f) / 0.25f, 0.f, 1.f);
        const float night = 1.f - dusk * dusk * (3.f - 2.f * dusk);
        // the clouds' look (WeatherSystem: each weather's own, moving to the next on a change) at the scene's light level
        std::array<float, 3> cloud = w.cloud;
        const std::array<float, 3> glow{0.075f, 0.055f, 0.04f};
        // (the colours above are as seen: the scene's picture takes the post pass's 1.41 gain, bloom.frag, so they go in divided by it)
        constexpr float post_gain = 1.41f;
        for (std::size_t c = 0; c < 3; ++c) cloud[c] = (cloud[c] * std::sqrt(level) + glow[c] * night) / post_gain;
        // The sky's weight (map.frag host_weather.y: the relight's, the clouds' and the characters' share) is the overcast's or a sunny
        // day's, whichever is more; the light's scales carry both (cloud takes the sun away and lifts the sky's light, sunshine adds sun
        // and thins the sky's fill a little: deeper shadows). Only one of them is wanted at a time: both show only while one gives way.
        const float o = std::clamp(w.overcast, 0.f, 1.f), shine = std::clamp(w.sunshine, 0.f, 1.f);
        const float weight = std::max(o, shine);
        u.host_weather[0] = static_cast<float>(kind);
        u.host_weather[1] = weight;
        u.host_weather[2] = w.time;
        u.host_weather[3] = w.flash;
        u.host_weather_ground[0] = w.snow;
        u.host_weather_ground[1] = w.wet;
        u.host_weather_ground[2] = weather_history_valid[(frame + 1) % frames_in_flight] && !(weather_parts_off() & 1u) ? 1.f : 0.f; // the other slot's pair (the last frame's)
        u.host_weather_ground[3] = i;
        for (std::size_t c = 0; c < 3; ++c) u.host_weather_sky[c] = cloud[c];
        u.host_weather_sky[3] = weight > 0.f ? std::clamp(w.cover, 0.f, 1.f) * o / weight : 0.f;
        const float sun = 1.f - o * std::clamp(w.sun_loss, 0.f, 1.f) + shine * (0.10f + 0.20f * i) * (1.f - night); // (no sunny night)
        const float sky = 1.f + o * w.sky_lift - shine * 0.08f; // snow: the white ground throws the light back up
        u.host_weather_light[0] = sun;
        u.host_weather_light[1] = sky;
        u.host_weather_light[2] = std::clamp((0.45f * sun + 0.16f * sky) / 0.61f, 0.3f, 1.25f);
        u.host_weather_light[3] = 0.85f * o;
        u.host_weather_extra[0] = a;
        u.host_weather_extra[1] = std::clamp(w.broken, 0.f, 1.f);
        u.host_weather_extra[2] = shine * (1.f - night) * (0.6f + 0.4f * i); // a sunny day's deeper blue sky
        u.host_weather_extra[3] = std::clamp(w.puddles, 0.f, 1.f); // After Rain's puddles on ground that has dried
        u.host_weather_parts[0] = weather_parts_off();
        for (std::size_t c = 0; c < 3; ++c) u.host_weather_flash[c] = w.flash_dir[c];
        if (weather_occl.valid) {
            u.host_weather_occl[0] = weather_occl.x - weather_occlusion_half;
            u.host_weather_occl[1] = weather_occl.z - weather_occlusion_half;
            u.host_weather_occl[2] = 1.f / (2.f * weather_occlusion_half);
            u.host_weather_occl[3] = weather_occl.drawn || weather_occl_draw ? 1.f : 0.f;
            u.host_weather_occl_depth[0] = weather_occl.top;
            u.host_weather_occl_depth[1] = weather_occlusion_range;
        }
        for (std::size_t c = 0; c < 3; ++c) u.host_weather_fog[c] = std::min(1.f, cloud[c] * 1.04f);
        u.host_weather_fog[3] = 0.9f * o * (1.f - 0.6f * std::clamp(w.broken, 0.f, 1.f)); // (scattered clouds: the air stays clear)
        // the falling rain / snow's own haze: rain thins the far view, a storm more, snow most
        u.host_weather_haze[0] = kind == 1 ? 420.f - 330.f * i : kind == 3 ? 520.f - 360.f * i : 700.f - 480.f * i;
        u.host_weather_haze[1] = kind == 0 ? 0.f : a * (kind == 1 ? 0.6f + 0.35f * i : kind == 3 ? 0.62f + 0.28f * i : 0.5f + 0.32f * i);
        u.host_weather_haze[2] = 6.f;
        { // diagnostic SKATE3_WEATHER_DEBUG=1 / 2 / 3 (map.frag's weather block: open / under cover, the light level, the wheels' track map)
            static const float debug = [] { char* v = nullptr; std::size_t n = 0; float d = 0.f; if (_dupenv_s(&v, &n, "SKATE3_WEATHER_DEBUG") == 0 && v) d = static_cast<float>(std::atoi(v)); std::free(v); return d; }();
            u.host_weather_haze[3] = debug;
        }
        std::memcpy(u.host_prev_view_projection, weather_prev_vp[(frame + 1) % frames_in_flight].data(), sizeof u.host_prev_view_projection);
        // (the overcast relights the baked world in map.frag's weather block; with Dynamic Lighting on, host_dynamic_light does it)
        if (!weather_ubo_mapped) return;
        WeatherUniform d{};
        std::memcpy(d.view_projection, p.view_projection.data(), sizeof d.view_projection);
        d.camera[0] = p.camera_position.x; d.camera[1] = p.camera_position.y; d.camera[2] = p.camera_position.z;
        { // metres per pixel at 1 m: 2 / (the projection's y scale x the picture's height); the y scale is the length of the clip-y row
            const auto& m = p.view_projection;
            const float f = std::sqrt(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]);
            const float height = static_cast<float>(render_size.height ? render_size.height : 1080u);
            d.camera[3] = f > 0.f ? 2.f / (f * height) : 0.001f;
        }
        d.params[0] = w.time;
        d.params[1] = kind == 1 ? 1.f : 2.f;
        d.params[3] = a;
        const bool snow = kind == 1;
        d.box[0] = snow ? 22.f : 24.f; d.box[1] = snow ? 12.f : 14.f; d.box[2] = snow ? 8.f : 10.f;
        std::copy(u.host_weather_occl, u.host_weather_occl + 4, d.occl);
        std::copy(u.host_weather_occl_depth, u.host_weather_occl_depth + 4, d.occl_depth);
        // the drops' light: rain a little lighter than the clouds, snow the white of snow at the sky's level; the flash lights both
        const float flash = std::min(w.flash, 1.2f);
        for (std::size_t c = 0; c < 3; ++c)
            d.light[c] = std::min(1.f, (snow ? ((c == 2 ? 0.97f : 0.93f) * std::sqrt(0.85f * level + 0.15f) + glow[c] * night) / post_gain
                                              : cloud[c] * 1.4f + 0.03f) + flash * 0.4f);
        if (snow) for (std::size_t c = 0; c < 3; ++c) d.light[c] *= 0.85f; // (flakes a little under the snow's white: user, 2026-12-05)
        d.light[3] = snow ? 0.75f : 0.3f + 0.25f * i;
        d.wind[0] = snow ? 0.5f : kind == 3 ? 2.6f : 1.0f;
        d.wind[1] = snow ? 1.1f : kind == 3 ? 10.5f : 9.0f;
        d.wind[2] = snow ? 0.3f : kind == 3 ? 1.3f : 0.5f;
        d.wind[3] = i;
        d.bolt[0] = 0.72f; d.bolt[1] = 0.8f; d.bolt[2] = 1.f;
        d.bolt[3] = w.bolt ? w.bolt_light : 0.f;
        if (kind != 0 && a > 0.005f && !(weather_parts_off() & 2u))
            weather_fall_count[frame] = static_cast<std::uint32_t>(snow ? 5000.f + 17000.f * i : 6000.f + 18000.f * i);
        d.params[2] = static_cast<float>(weather_fall_count[frame]);
        std::memcpy(static_cast<std::uint8_t*>(weather_ubo_mapped) + frame * weather_ubo_stride, &d, sizeof d);
        if (!w.splashes.empty() && weather_splash_pipeline && !(weather_parts_off() & 2u)) { // the wheels' spray: 8 floats a drop
            Buffer& b = weather_splash_vertices[frame];
            const VkDeviceSize need = w.splashes.size() * 8 * sizeof(float);
            if (b.size < need) {
                destroy(b);
                b = make_buffer(std::max<VkDeviceSize>(need, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, b.memory, 0, need, 0, &mapped), "vkMapMemory(weather spray)");
            auto* f = static_cast<float*>(mapped);
            for (const auto& drop : w.splashes) {
                *f++ = drop.position[0]; *f++ = drop.position[1]; *f++ = drop.position[2];
                *f++ = drop.velocity[0]; *f++ = drop.velocity[1]; *f++ = drop.velocity[2];
                *f++ = drop.age; *f++ = drop.size;
            }
            vkUnmapMemory(device, b.memory);
            weather_splash_count[frame] = static_cast<std::uint32_t>(w.splashes.size());
        }
        if (w.bolt && w.bolt_light > 0.f) { // the bolt: six vertices (position, across, brightness) round each segment, facing the camera
            const auto segments = weather_bolt(w.bolt_seed, w.bolt_foot, w.bolt_top);
            std::vector<float> v;
            v.reserve(segments.size() * 30);
            const float dx = w.bolt_foot[0] - p.camera_position.x, dz = w.bolt_foot[2] - p.camera_position.z;
            const float base = std::max(2.5f, 0.004f * std::sqrt(dx * dx + dz * dz)); // ~6 px wide whatever its distance
            for (const auto& s : segments) {
                const Vec3 a3{s.a[0], s.a[1], s.a[2]}, b3{s.b[0], s.b[1], s.b[2]};
                const Vec3 axis = b3 - a3;
                const Vec3 to_eye = p.camera_position - (a3 + b3) * 0.5f;
                Vec3 side{axis.y * to_eye.z - axis.z * to_eye.y, axis.z * to_eye.x - axis.x * to_eye.z, axis.x * to_eye.y - axis.y * to_eye.x};
                const float len = std::sqrt(dot(side, side));
                if (len <= 0.f) continue;
                side = side * (base * s.width / len);
                const Vec3 corners[6] = {a3 - side, a3 + side, b3 + side, a3 - side, b3 + side, b3 - side};
                const float across[6] = {-1.f, 1.f, 1.f, -1.f, 1.f, -1.f};
                for (int k = 0; k < 6; ++k) v.insert(v.end(), {corners[k].x, corners[k].y, corners[k].z, across[k], s.light});
            }
            Buffer& b = weather_bolt_vertices[frame];
            const VkDeviceSize need = v.size() * sizeof(float);
            if (need) {
                if (b.size < need) {
                    destroy(b);
                    b = make_buffer(std::max<VkDeviceSize>(need, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                    VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                }
                void* mapped = nullptr;
                check(vkMapMemory(device, b.memory, 0, need, 0, &mapped), "vkMapMemory(weather bolt)");
                std::memcpy(mapped, v.data(), static_cast<std::size_t>(need));
                vkUnmapMemory(device, b.memory);
                weather_bolt_count[frame] = static_cast<std::uint32_t>(v.size() / 5);
            }
        }
    }
    // The wheels' changed track rectangles into their image (before the scene pass that samples it).
    void record_weather_tracks(VkCommandBuffer cb) {
        auto& copies = weather_track_copies[frame];
        if (copies.empty() || !weather_tracks_full || !weather_track_staging[frame].buffer) return;
        image_barrier(cb, weather_track_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        vkCmdCopyBufferToImage(cb, weather_track_staging[frame].buffer, weather_track_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                               static_cast<std::uint32_t>(copies.size()), copies.data());
        image_barrier(cb, weather_track_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                      VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                      VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        copies.clear();
    }
    // The drops, the wheels' spray and the bolt, in the scene pass after the world and the characters (blended over them, depth tested).
    void record_weather_draws(VkCommandBuffer cb) {
        if (!weather_fall_pipeline || !weather_set || (!weather_fall_count[frame] && !weather_bolt_count[frame] && !weather_splash_count[frame])) return;
        const std::uint32_t offset = static_cast<std::uint32_t>(frame * weather_ubo_stride);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, weather_layout, 0, 1, &weather_set, 1, &offset);
        if (weather_bolt_count[frame] && weather_bolt_pipeline) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, weather_bolt_pipeline);
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(cb, 0, 1, &weather_bolt_vertices[frame].buffer, &origin);
            vkCmdDraw(cb, weather_bolt_count[frame], 1, 0, 0);
        }
        if (weather_fall_count[frame]) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, weather_fall_pipeline);
            vkCmdDraw(cb, 6, weather_fall_count[frame], 0, 0);
        }
        if (weather_splash_count[frame] && weather_splash_pipeline) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, weather_splash_pipeline);
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(cb, 0, 1, &weather_splash_vertices[frame].buffer, &origin);
            vkCmdDraw(cb, 6, weather_splash_count[frame], 0, 0);
        }
    }
    void create_shadow_resources() {
        shadow_atlases_idle = false; // ==== performance mode ==== new images: cleared again
        // The game's atlas is D24S8 (0x2D200196). D32S8 is the fallback where D24S8
        // cannot be sampled; the alias pass quantises it to 24 bits either way.
        if (depth_stencil_sampleable(VK_FORMAT_D24_UNORM_S8_UINT)) shadow_ds_format = VK_FORMAT_D24_UNORM_S8_UINT;
        else if (depth_stencil_sampleable(VK_FORMAT_D32_SFLOAT_S8_UINT)) shadow_ds_format = VK_FORMAT_D32_SFLOAT_S8_UINT;
        else throw std::runtime_error("Vulkan: no sampleable depth/stencil format for the shadow atlas");
        const Extent atlas{shadow_atlas_width, shadow_tile}, tile{shadow_tile, shadow_tile};
        make_image(atlas, shadow_ds_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, shadow_ds, shadow_ds_memory, shadow_ds_view);
        shadow_depth_view = make_view(shadow_ds, shadow_ds_format, VK_IMAGE_ASPECT_DEPTH_BIT);
        shadow_stencil_view = make_view(shadow_ds, shadow_ds_format, VK_IMAGE_ASPECT_STENCIL_BIT);
        const VkImageUsageFlags colour_use = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        make_image(atlas, shadow_raw_format, colour_use, VK_IMAGE_ASPECT_COLOR_BIT, shadow_raw, shadow_raw_memory, shadow_raw_view);
        make_image(tile, shadow_blur_format, colour_use, VK_IMAGE_ASPECT_COLOR_BIT, shadow_tile_image, shadow_tile_memory, shadow_tile_view);
        make_image(atlas, shadow_blur_format, colour_use, VK_IMAGE_ASPECT_COLOR_BIT, shadow_blurred, shadow_blurred_memory, shadow_blurred_view);
        // 827F7CA8: the shadow manager's +36 is a 512 x 512 D24S8 depth-stencil render target used as a texture (zCull index 5,
        // no colour target): shadowWorld. Same format choice as the atlas.
        make_image(tile, shadow_ds_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, world_shadow_ds, world_shadow_ds_memory, world_shadow_ds_view);
        world_shadow_depth_view = make_view(world_shadow_ds, shadow_ds_format, VK_IMAGE_ASPECT_DEPTH_BIT);
        make_image(Extent{host_lamp_shadow_tiles * shadow_tile, shadow_tile}, shadow_ds_format,
                   VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, lamp_shadow_ds, lamp_shadow_memory, lamp_shadow_ds_view);
        lamp_shadow_depth_view = make_view(lamp_shadow_ds, shadow_ds_format, VK_IMAGE_ASPECT_DEPTH_BIT);
        world_shadow_kept.valid = false; // a new image: nothing drawn into it yet
        // 827F7F90 (created when S+0 turns 1, 827FFFB0): the shadow manager's +128, 1024 x 512 G16R16 (EDRAM G16R16_EDRAM, texture
        // G16R16), linear filter, no depth: shadowAtlasExponential. HOST: allocated once and cleared while the far set is off.
        make_image(Extent{2 * shadow_tile, shadow_tile}, shadow_blur_format, colour_use | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, shadow_exp, shadow_exp_memory, shadow_exp_view);
        {
            char* value = nullptr;
            std::size_t length = 0;
            if (_dupenv_s(&value, &length, "SKATE3_PARK_SHADOW_DUMP") == 0 && value && *value) park_shadow_dump_path = value;
            std::free(value);
            if (!park_shadow_dump_path.empty())
                park_shadow_dump = make_buffer(VkDeviceSize{2 * shadow_tile} * shadow_tile * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
        {
            char* value = nullptr;
            std::size_t length = 0;
            if (_dupenv_s(&value, &length, "SKATE3_WORLD_SHADOW_DUMP") == 0 && value && *value) world_shadow_dump_path = value;
            std::free(value);
            value = nullptr;
            if (_dupenv_s(&value, &length, "SKATE3_WORLD_SHADOW_DUMP_FRAME") == 0 && value && *value)
                world_shadow_dump_at = static_cast<std::uint32_t>(std::strtoul(value, nullptr, 10));
            std::free(value);
            if (!world_shadow_dump_path.empty())
                world_shadow_dump = make_buffer(VkDeviceSize{shadow_tile} * shadow_tile * 4, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }

        VkSamplerCreateInfo point{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        point.magFilter = point.minFilter = VK_FILTER_NEAREST;
        point.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        point.addressModeU = point.addressModeV = point.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device, &point, nullptr, &shadow_point), "vkCreateSampler(shadow point)");
        VkSamplerCreateInfo border = point;
        // Blurred atlas receiver: RECOVERED (round 12) as TU3's sampler state 8307E024 (82CF5A10 82CF7F58..82CF7FBC: addressU / V
        // D3DTADDRESS_BORDER 6, mag / min LINEAR, mip NONE, bordercolorWhite false), bound to the environment programs'
        // shadowAtlasBlurred fetch (defaultenvironment 82CCC848 / environmentparkdiffuse 82CD61C8, id 0). The border's alpha: I.
        // Raw depth PCF and blur taps retain their separate point sampler.
        border.magFilter = border.minFilter = VK_FILTER_LINEAR;
        border.addressModeU = border.addressModeV = border.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        border.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
        check(vkCreateSampler(device, &border, nullptr, &shadow_border), "vkCreateSampler(shadow border)");
        // RECOVERED (round 12): the depth receivers' sampler state 8307E02C (82CF5A10 82CF8044..82CF8098: addressU / V BORDER, mag / min
        // POINT, mip NONE, bordercolorWhite true), which the DMO / character effects bind to shadowAtlasDepth and shadowWorld (e.g.
        // dynamicobject 82CD1098 ids 0 / 1, character_skin 82CC2070): a lookup outside the 512 x 512 world-shadow map (or the atlas)
        // reads white = depth 1.0, i.e. lit. And 8307E028 (82CF7FCC..82CF8030: BORDER, LINEAR, bordercolorWhite true) for
        // shadowAtlasExponential (environmentparkdiffuse 82CD61C8 id 2).
        VkSamplerCreateInfo receiver = point;
        receiver.addressModeU = receiver.addressModeV = receiver.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
        receiver.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
        check(vkCreateSampler(device, &receiver, nullptr, &shadow_receiver_point), "vkCreateSampler(shadow receiver)");
        receiver.magFilter = receiver.minFilter = VK_FILTER_LINEAR;
        check(vkCreateSampler(device, &receiver, nullptr, &shadow_exp_sampler), "vkCreateSampler(shadow exponential)");
        VkSamplerCreateInfo board = point;
        board.magFilter = board.minFilter = VK_FILTER_LINEAR;
        check(vkCreateSampler(device, &board, nullptr, &board_sampler), "vkCreateSampler(board occlusion)");

        const VkDescriptorSetLayoutBinding alias_bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {2, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 3;
        set_info.pBindings = alias_bindings;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &shadow_alias_set_layout), "vkCreateDescriptorSetLayout(shadow alias)");
        const VkDescriptorSetLayoutBinding post_bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        set_info.bindingCount = 2;
        set_info.pBindings = post_bindings;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &shadow_post_set_layout), "vkCreateDescriptorSetLayout(shadow post)");
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 4}, {VK_DESCRIPTOR_TYPE_SAMPLER, 3}};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 3;
        pool_info.poolSizeCount = 2;
        pool_info.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &shadow_pool), "vkCreateDescriptorPool(shadow)");
        const VkDescriptorSetLayout set_layouts[] = {shadow_alias_set_layout, shadow_post_set_layout, shadow_post_set_layout};
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = shadow_pool;
        allocate.descriptorSetCount = 3;
        allocate.pSetLayouts = set_layouts;
        VkDescriptorSet sets[3];
        check(vkAllocateDescriptorSets(device, &allocate, sets), "vkAllocateDescriptorSets(shadow)");
        shadow_alias_set = sets[0];
        shadow_post_sets = {sets[1], sets[2]};
        const VkDescriptorImageInfo depth_info{VK_NULL_HANDLE, shadow_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo stencil_info{VK_NULL_HANDLE, shadow_stencil_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo point_info{shadow_point, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorImageInfo raw_info{VK_NULL_HANDLE, shadow_raw_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo tile_info{VK_NULL_HANDLE, shadow_tile_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const auto write = [](VkDescriptorSet set, std::uint32_t binding, VkDescriptorType type, const VkDescriptorImageInfo* info) {
            return VkWriteDescriptorSet{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, binding, 0, 1, type, info, nullptr, nullptr};
        };
        const VkWriteDescriptorSet writes[] = {
            write(shadow_alias_set, 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &depth_info),
            write(shadow_alias_set, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &stencil_info),
            write(shadow_alias_set, 2, VK_DESCRIPTOR_TYPE_SAMPLER, &point_info),
            write(shadow_post_sets[0], 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &raw_info),
            write(shadow_post_sets[0], 1, VK_DESCRIPTOR_TYPE_SAMPLER, &point_info),
            write(shadow_post_sets[1], 0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &tile_info),
            write(shadow_post_sets[1], 1, VK_DESCRIPTOR_TYPE_SAMPLER, &point_info)};
        vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(std::size(writes)), writes, 0, nullptr);

        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &shadow_alias_set_layout;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &shadow_alias_layout), "vkCreatePipelineLayout(shadow alias)");
        const VkPushConstantRange post_range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ShadowPostPush)};
        layout_info.pSetLayouts = &shadow_post_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &post_range;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &shadow_post_layout), "vkCreatePipelineLayout(shadow post)");
        shadow_alias_pipeline = make_shadow_fullscreen(shadow_alias_frag_spv, shadow_alias_layout, shadow_raw_format);
        shadow_post_pipeline = make_shadow_fullscreen(shadow_post_frag_spv, shadow_post_layout, shadow_blur_format);
        // RECOVERED (research/CULLING.md): the CSM caster loop 827FC8E8 draws every caster with technique "shadow", whose pass uses
        // Xenos cullmode 6 (culls CCW) in every character / hair / board / living-world effect. The caster matrices negate clip y so
        // the atlas has TU3's orientation (shadows.hpp), so that is FRONT culling with the default CCW front face: back faces cast.
        shadow_caster_pipeline = create_shadow_caster_pipeline(VK_CULL_MODE_FRONT_BIT);
        // RECOVERED: WorldShadowView's render 827FD170 applies the WorldShadow effect (device +0x4421C, FNV-1 0x0386FA83, created by
        // 826DD6B8) with 82CA5D10(effect, 3): its `default` pass (SetTechnique 82CF4720) binds depth-stencil 8307DDAC (LESSEQUAL, z
        // write, stencil ALWAYS / REPLACE ref 0xFF, masks 0xFF: the atlas caster state below), blend 8307DEF8 (no colour target) and
        // rasterizer 830782E0 (cullmode 5 = BACK here, the same mapping as the scene's), then sets the pixel shader to null (depth
        // only) and runs each mesh with WorldShadow_defaultVS (four dp4 with g_matVP = the camera-10 projection, i.e. this matrix).
        world_shadow_caster_pipeline = create_shadow_caster_pipeline(VK_CULL_MODE_BACK_BIT);
        // RECOVERED (cull/techs.json, technique `shadow` 0xBB34865D): environmentparkalphatest / alphatestdynamicobject bind rasterizer
        // 830782E4 (Xenos cullmode 4: none) where every other caster effect binds 830782EC (raw 6 = FRONT above); the park far set
        // draws those two-sided pieces with this one. Both use depth-stencil 8307DDAC (the atlas caster state).
        shadow_caster_two_sided_pipeline = create_shadow_caster_pipeline(VK_CULL_MODE_NONE);

        shadow_uniforms = make_buffer(shadow_uniform_stride * frames_in_flight, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check(vkMapMemory(device, shadow_uniforms.memory, 0, VK_WHOLE_SIZE, 0, &shadow_uniform_mapped), "vkMapMemory(shadow uniforms)");
        std::memset(shadow_uniform_mapped, 0, static_cast<std::size_t>(shadow_uniform_stride * frames_in_flight));
        for (std::size_t i = 0; i < glow_buffers.size(); ++i) {
            glow_buffers[i] = make_buffer(glow_lookup_bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                          VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            check(vkMapMemory(device,glow_buffers[i].memory,0,VK_WHOLE_SIZE,0,&glow_mapped[i]), "vkMapMemory(glow paint)");
        }
        upload_textures({}, false, false, &colour_lut_textures);
        upload_textures({}, false, false, &ocean_shore_textures); // ==== the ocean ==== white: no shore anywhere until a map has one
        upload_textures({}, false, false, &board_occlusion_textures); // [0] = white until the retail sprite is set
        ensure_host_sky(); // map binding 14 (render/host_sky.hpp)
        create_reflect_cube(); // map binding 15
        create_water_reflection_images();
        create_weather_resources(); // ==== weather ==== map bindings 20..22, the drops' set
    }
    // The planar water reflection's render target, sampled atlas (max_water_reflections tiles) and depth at water_reflection_extent.
    void create_water_reflection_images() {
        const Extent water_size{water_reflection_capacity.width, water_reflection_capacity.height};
        make_image(water_size, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, water_reflection_target, water_reflection_target_memory, water_reflection_target_view);
        const Extent water_atlas{water_size.width * max_water_reflections, water_size.height};
        make_image(water_atlas, render_format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
                   VK_IMAGE_ASPECT_COLOR_BIT, water_reflection, water_reflection_memory, water_reflection_view);
        make_image(water_size, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                   water_reflection_depth, water_reflection_depth_memory, water_reflection_depth_view);
        one_time_submit([&](VkCommandBuffer cb) {
            image_barrier(cb, water_reflection, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_NONE, 0,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });
    }
    // ==== the ocean ==== the Water section's Reflection Detail: this frame's size of the planar reflection (no image is made again)
    void ensure_water_reflection_extent() {
        static constexpr VkExtent2D sizes[] = {{640, 360}, {960, 540}, {1280, 720}, {1920, 1080}};
        const VkExtent2D want = sizes[std::clamp(host_lighting().water.reflection_detail, 0, 3)];
        if (want.width == water_reflection_extent.width && want.height == water_reflection_extent.height) return;
        water_reflection_extent = want;
        std::cout << "WATER_REFLECTION size " << want.width << 'x' << want.height << '\n';
    }

    // HOST mod Live Reflections: the cube (render_format, six layers, cleared to black, shader-readable) and its depth target.
    void create_reflect_cube() {
        VkImageCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        d.flags = VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT;
        d.imageType = VK_IMAGE_TYPE_2D;
        d.format = render_format;
        d.extent = {reflect_size, reflect_size, 1};
        d.mipLevels = 1;
        d.arrayLayers = 6;
        d.samples = VK_SAMPLE_COUNT_1_BIT;
        d.tiling = VK_IMAGE_TILING_OPTIMAL;
        d.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                  VK_IMAGE_USAGE_TRANSFER_SRC_BIT; // (source: read_reflect_cube, the bake)
        check(vkCreateImage(device, &d, nullptr, &reflect_image), "vkCreateImage(reflection cube)");
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(device, reflect_image, &req);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device, &alloc, nullptr, &reflect_memory), "vkAllocateMemory(reflection cube)");
        check(vkBindImageMemory(device, reflect_image, reflect_memory, 0), "vkBindImageMemory(reflection cube)");
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = reflect_image;
        v.viewType = VK_IMAGE_VIEW_TYPE_CUBE;
        v.format = render_format;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 6};
        check(vkCreateImageView(device, &v, nullptr, &reflect_cube_view), "vkCreateImageView(reflection cube)");
        for (std::uint32_t f = 0; f < 6; ++f) {
            v.viewType = VK_IMAGE_VIEW_TYPE_2D;
            v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, f, 1};
            check(vkCreateImageView(device, &v, nullptr, &reflect_face_views[f]), "vkCreateImageView(reflection face)");
        }
        make_image({reflect_size, reflect_size}, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT,
                   reflect_depth_image, reflect_depth_memory, reflect_depth_view);
        const VkImage target = reflect_image;
        one_time_submit([&](VkCommandBuffer cb) {
            VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            b.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
            b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            b.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.image = target;
            b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 6};
            VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            dep.imageMemoryBarrierCount = 1;
            dep.pImageMemoryBarriers = &b;
            vkCmdPipelineBarrier2(cb, &dep);
            const VkClearColorValue black{{0.f, 0.f, 0.f, 1.f}};
            const VkImageSubresourceRange all{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 6};
            vkCmdClearColorImage(cb, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &all);
            b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
            b.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
            b.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
            b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            vkCmdPipelineBarrier2(cb, &dep);
        });
    }
    void destroy_reflect_cube() {
        for (VkImageView& f : reflect_face_views) { if (f) vkDestroyImageView(device, f, nullptr); f = VK_NULL_HANDLE; }
        destroy_image(reflect_image, reflect_memory, reflect_cube_view);
        destroy_image(reflect_depth_image, reflect_depth_memory, reflect_depth_view);
        destroy_image(water_reflection_target, water_reflection_target_memory, water_reflection_target_view);
        destroy_image(water_reflection, water_reflection_memory, water_reflection_view);
        destroy_image(water_reflection_depth, water_reflection_depth_memory, water_reflection_depth_view);
        for (Buffer& b : reflect_indirect) destroy(b);
        reflect_indirect_mapped = {};
    }
    // ==== baked reflections ==== every mip and layer of `image` from one layout to another
    static void whole_image_barrier(VkCommandBuffer cb, VkImage image, VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkImageLayout old_layout,
                                    VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access, VkImageLayout new_layout) {
        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        b.srcStageMask = src_stage, b.srcAccessMask = src_access, b.dstStageMask = dst_stage, b.dstAccessMask = dst_access;
        b.oldLayout = old_layout, b.newLayout = new_layout;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image;
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, VK_REMAINING_MIP_LEVELS, 0, VK_REMAINING_ARRAY_LAYERS};
        VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dep.imageMemoryBarrierCount = 1;
        dep.pImageMemoryBarriers = &b;
        vkCmdPipelineBarrier2(cb, &dep);
    }
    // The live cube's six faces as they are now, for the bake (Capture::reflect_cube; the caller has waited for the frame).
    void read_reflect_cube(Capture& out) {
        const VkDeviceSize bytes = VkDeviceSize{reflect_size} * reflect_size * 4 * 6;
        Buffer staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        const auto shader = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, copy = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        one_time_submit([&](VkCommandBuffer cb) {
            whole_image_barrier(cb, reflect_image, shader, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                                copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 6};
            region.imageExtent = {reflect_size, reflect_size, 1};
            vkCmdCopyImageToBuffer(cb, reflect_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.buffer, 1, &region);
            whole_image_barrier(cb, reflect_image, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                shader, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(reflection cube)");
        out.cube.resize(static_cast<std::size_t>(bytes));
        std::memcpy(out.cube.data(), mapped, out.cube.size());
        vkUnmapMemory(device, staging.memory);
        destroy(staging);
        out.cube_size = reflect_size;
    }
    // The probes' array (map binding 26): `size` across with `mips` levels, `layer_count` layers; BC1 where the device has it (a
    // pack is only read there), never cleared (a slot is read only once it is loaded: host_probe_slots' w).
    void create_probe_image(std::uint32_t size, std::uint32_t mips, std::uint32_t layer_count) {
        destroy_image(probe_image, probe_memory, probe_view);
        VkImageCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        d.imageType = VK_IMAGE_TYPE_2D;
        d.format = bc_supported ? VK_FORMAT_BC1_RGB_UNORM_BLOCK : VK_FORMAT_R8G8B8A8_UNORM;
        d.extent = {size, size, 1};
        d.mipLevels = mips;
        d.arrayLayers = layer_count;
        d.samples = VK_SAMPLE_COUNT_1_BIT;
        d.tiling = VK_IMAGE_TILING_OPTIMAL;
        d.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        check(vkCreateImage(device, &d, nullptr, &probe_image), "vkCreateImage(reflection probes)");
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(device, probe_image, &req);
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = req.size;
        alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        check(vkAllocateMemory(device, &alloc, nullptr, &probe_memory), "vkAllocateMemory(reflection probes)");
        check(vkBindImageMemory(device, probe_image, probe_memory, 0), "vkBindImageMemory(reflection probes)");
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = probe_image;
        v.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        v.format = d.format;
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, layer_count};
        check(vkCreateImageView(device, &v, nullptr, &probe_view), "vkCreateImageView(reflection probes)");
        one_time_submit([&](VkCommandBuffer cb) {
            whole_image_barrier(cb, probe_image, VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                                VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });
    }
    void destroy_probe_staging() {
        for (std::size_t f = 0; f < frames_in_flight; ++f) {
            if (probe_staging_mapped[f]) { vkUnmapMemory(device, probe_staging[f].memory); probe_staging_mapped[f] = nullptr; }
            destroy(probe_staging[f]);
        }
    }
    void destroy_probe_resources() {
        if (probe_read.valid()) probe_read.wait();
        probe_read = {};
        destroy_probe_staging();
        destroy_image(probe_image, probe_memory, probe_view);
        probe_pack = {};
        probe_slot_loaded = {};
        probe_upload_slot = -1;
    }
    void set_probe_pack(const std::string& file) {
        std::scoped_lock lock(probe_lock);
        probe_pack_wanted = file;
        probe_pack_dirty = true;
    }
    // A new pack (or none): its header and nodes read and checked, the array and the staging buffers made for it.
    void apply_probe_pack() {
        std::string wanted;
        {
            std::scoped_lock lock(probe_lock);
            if (!probe_pack_dirty) return;
            probe_pack_dirty = false;
            wanted = probe_pack_wanted;
        }
        const bool had = probe_pack.file.is_open();
        if (probe_read.valid()) probe_read.wait(); // (a read in flight is the old pack's)
        probe_read = {};
        probe_pack = {};
        probe_slot_loaded = {};
        probe_upload_slot = -1;
        if (!wanted.empty() && bc_supported) {
            ProbePack pack;
            pack.file.open(std::filesystem::path(wanted), std::ios::binary);
            auto& h = pack.header;
            bool ok = pack.file.read(reinterpret_cast<char*>(&h), sizeof h) && h.magic == probes::file_magic && h.version == probes::file_version &&
                      h.size >= 4 && h.size <= 2048 && (h.size & (h.size - 1)) == 0 && h.mips == probes::mip_count(h.size) && h.spacing > 0.f &&
                      h.grid_w && h.grid_h && std::uint64_t{h.grid_w} * h.grid_h <= (1u << 22);
            if (ok) {
                pack.nodes.resize(std::size_t{h.grid_w} * h.grid_h);
                ok = static_cast<bool>(pack.file.read(reinterpret_cast<char*>(pack.nodes.data()), static_cast<std::streamsize>(pack.nodes.size() * sizeof(probes::Node))));
                pack.first = sizeof h + pack.nodes.size() * sizeof(probes::Node);
                pack.bytes = probes::probe_bytes(h.size, h.mips);
                std::error_code ec;
                const auto length = skate3::io::file_size(std::filesystem::path(wanted), ec);
                ok = ok && !ec && length >= pack.first + std::uint64_t{h.count} * pack.bytes;
                for (const auto& n : pack.nodes) ok = ok && n.probe < static_cast<std::int32_t>(h.count);
            }
            pack.path = wanted;
            if (ok) {
                std::cout << "REFLECTION_PROBES " << wanted << ": " << h.count << " probes, " << h.size << " texels across, a node every " << h.spacing
                          << " m (" << h.grid_w << " x " << h.grid_h << " nodes from " << h.origin_x << ',' << h.origin_z << ")\n";
                probe_pack = std::move(pack);
            } else std::cout << "REFLECTION_PROBES " << wanted << " is not a probe pack this build reads: none\n";
        }
        const bool have = probe_pack.file.is_open();
        if (!have && !had) return; // (still the one empty layer)
        vkDeviceWaitIdle(device);
        destroy_probe_staging();
        if (have) {
            create_probe_image(probe_pack.header.size, probe_pack.header.mips, probe_window * probe_window * probes::layers);
            for (std::size_t f = 0; f < frames_in_flight; ++f) {
                probe_staging[f] = make_buffer(probe_pack.bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                check(vkMapMemory(device, probe_staging[f].memory, 0, VK_WHOLE_SIZE, 0, &probe_staging_mapped[f]), "vkMapMemory(reflection probes)");
            }
        } else create_probe_image(4, 1, 1);
        write_map_shadow_descriptors();
    }
    // Once a frame: the block of nodes round the camera, and its probes that are not loaded yet read one at a time, nearest first,
    // on another thread (a probe is some hundred KB of file: never a wait in a frame); the one that has arrived goes into this
    // frame's staging buffer (record_probe_upload copies it before the scene pass). Nothing is read while nothing shows them: no
    // Live Reflections and no wet ground (Performance Mode has neither).
    void update_probes(Vec3 camera) {
        apply_probe_pack();
        probe_upload_slot = -1;
        if (!probe_pack.file.is_open() || !(host_lighting().live_reflections || host_weather().watery())) return;
        const auto& h = probe_pack.header;
        const auto wrap = [](int v) { return ((v % probe_window) + probe_window) % probe_window; };
        const auto slot_of = [&](const std::array<int, 2>& node) { return wrap(node[0]) + probe_window * wrap(node[1]); };
        const int half = probe_window / 2;
        probe_window_first = {static_cast<int>(std::lround((camera.x - h.origin_x) / h.spacing)) - half,
                              static_cast<int>(std::lround((camera.z - h.origin_z) / h.spacing)) - half};
        const auto in_block = [&](const std::array<int, 2>& node) {
            return node[0] >= probe_window_first[0] && node[1] >= probe_window_first[1] && node[0] < probe_window_first[0] + probe_window &&
                   node[1] < probe_window_first[1] + probe_window; };
        int best_distance = 1 << 30, best_probe = -1;
        std::array<int, 2> best_node{};
        for (int j = 0; j < probe_window; ++j)
            for (int i = 0; i < probe_window; ++i) {
                const std::array<int, 2> node{probe_window_first[0] + i, probe_window_first[1] + j};
                const int slot = slot_of(node);
                if (probe_slot_loaded[slot] && probe_slot_node[slot] == node) continue;
                probe_slot_loaded[slot] = false; // (it held a node that has left the block)
                if (node[0] < 0 || node[1] < 0 || node[0] >= static_cast<int>(h.grid_w) || node[1] >= static_cast<int>(h.grid_h)) continue;
                const int probe = probe_pack.nodes[std::size_t{static_cast<std::uint32_t>(node[1])} * h.grid_w + static_cast<std::uint32_t>(node[0])].probe;
                const int distance = (i - half) * (i - half) + (j - half) * (j - half);
                if (probe >= 0 && distance < best_distance) best_distance = distance, best_probe = probe, best_node = node;
            }
        if (probe_read.valid()) {
            if (probe_read.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return;
            const std::vector<std::uint8_t> bytes = probe_read.get();
            if (bytes.size() != probe_pack.bytes) {
                std::cout << "REFLECTION_PROBES a probe could not be read: the pack is dropped\n";
                set_probe_pack({});
            } else if (in_block(probe_read_node) && probe_staging_mapped[frame]) { // (else the camera has left it behind)
                std::memcpy(probe_staging_mapped[frame], bytes.data(), bytes.size());
                probe_upload_slot = slot_of(probe_read_node);
                probe_slot_node[probe_upload_slot] = probe_read_node;
            }
            return; // (the next read starts with the next frame, which sees this one loaded)
        }
        if (best_probe < 0) return;
        probe_read_node = best_node;
        probe_read = std::async(std::launch::async, [path = probe_pack.path, bytes = probe_pack.bytes,
                                                     at = probe_pack.first + std::uint64_t{static_cast<std::uint32_t>(best_probe)} * probe_pack.bytes] {
            std::vector<std::uint8_t> out(bytes);
            skate3::io::ifstream file(std::filesystem::path(path), std::ios::binary);
            if (!file.seekg(static_cast<std::streamoff>(at)) || !file.read(reinterpret_cast<char*>(out.data()), static_cast<std::streamsize>(bytes))) out.clear();
            return out; });
    }
    void record_probe_upload(VkCommandBuffer cb) {
        if (probe_upload_slot < 0) return;
        const auto shader = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, copy = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        whole_image_barrier(cb, probe_image, shader, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                            copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        std::vector<VkBufferImageCopy> regions;
        VkDeviceSize at = 0;
        for (std::uint32_t layer = 0; layer < probes::layers; ++layer)
            for (std::uint32_t m = 0; m < probe_pack.header.mips; ++m) {
                const std::uint32_t size = probe_pack.header.size >> m;
                VkBufferImageCopy r{};
                r.bufferOffset = at;
                r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, static_cast<std::uint32_t>(probe_upload_slot) * probes::layers + layer, 1};
                r.imageExtent = {size, size, 1};
                regions.push_back(r);
                at += probes::level_bytes(size);
            }
        vkCmdCopyBufferToImage(cb, probe_staging[frame].buffer, probe_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<std::uint32_t>(regions.size()), regions.data());
        whole_image_barrier(cb, probe_image, copy, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                            shader, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        probe_slot_loaded[probe_upload_slot] = true;
        probe_upload_slot = -1;
    }
    // (write_shadow_uniform) the frame block's part: the slot being filled this frame counts as loaded (its copy is recorded first)
    // SKATE3_WEATHER_PARTS (the weather's diagnostic, an A / B aid here in any weather): 16384 no probes, 32768 the probes' own
    // pictures where the live cube would be read.
    void write_probe_uniform(ShadowUniform& u) const {
        if (!probe_pack.file.is_open() || (weather_parts_off() & 16384u)) return;
        const auto& h = probe_pack.header;
        u.host_probe_window[2] = weather_parts_off() & 32768u ? 1.f : 0.f;
        u.host_probe_grid[0] = h.origin_x, u.host_probe_grid[1] = h.origin_z, u.host_probe_grid[2] = 1.f / h.spacing, u.host_probe_grid[3] = 1.f;
        u.host_probe_window[0] = static_cast<float>(probe_window_first[0]), u.host_probe_window[1] = static_cast<float>(probe_window_first[1]);
        for (int slot = 0; slot < probe_window * probe_window; ++slot) {
            if (!probe_slot_loaded[slot] && slot != probe_upload_slot) continue;
            const auto& node = probe_slot_node[slot];
            u.host_probe_slots[slot][0] = static_cast<float>(node[0]), u.host_probe_slots[slot][1] = static_cast<float>(node[1]);
            u.host_probe_slots[slot][2] = probe_pack.nodes[std::size_t{static_cast<std::uint32_t>(node[1])} * h.grid_w + static_cast<std::uint32_t>(node[0])].y;
            u.host_probe_slots[slot][3] = 1.f;
        }
    }

    // The view-projection of cube face f around `eye`: 90 degrees, mirrored in x so the image's columns run as the cube layout's
    // (Vulkan cube faces are left-handed; the pipeline's front faces are clockwise to match). Faces +X, -X, +Y, -Y, +Z, -Z.
    static Mat4 reflect_face_view_projection(std::uint32_t f, Vec3 eye) {
        static constexpr Vec3 forward[6] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
        static constexpr Vec3 up[6] = {{0, 1, 0}, {0, 1, 0}, {0, 0, -1}, {0, 0, 1}, {0, 1, 0}, {0, 1, 0}};
        Mat4 proj = perspective_reverse_z(1.5707963f, 1.f, 0.1f);
        proj[0] = -proj[0];
        return multiply(proj, look_to_rh(eye, forward[f], up[f]));
    }

    // HOST mod: uploads render::host_sky_image() when it changed (map binding 14; 1 x 1 black without one). Waits for the device:
    // the frames in flight read the previous image through their descriptor sets.
    void ensure_host_sky() {
        const auto image = host_sky_image();
        const std::uint64_t id = image && image->width && image->height ? image->id : 0;
        if (host_sky_texture.view && id == host_sky_uploaded) return;
        const std::uint32_t w = id ? image->width : 1u, h = id ? image->height : 1u;
        const std::uint32_t black = 0;
        const std::uint32_t* texels = id ? image->texels.data() : &black;
        if (id && image->texels.size() != std::size_t{w} * h) return;
        constexpr VkFormat format = VK_FORMAT_E5B9G9R9_UFLOAT_PACK32;
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(physical, format, &props);
        if (!(props.optimalTilingFeatures & VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT)) {
            if (!host_sky_texture.view) throw std::runtime_error("Vulkan: RGB9E5 textures are not filterable on this device");
            host_sky_uploaded = 0; // keep the stand-in: the frame block keeps the custom sky off (the retail sky shows)
            return;
        }
        vkDeviceWaitIdle(device);
        destroy_image(host_sky_texture.image, host_sky_texture.memory, host_sky_texture.view);
        make_image({w, h}, format, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                   host_sky_texture.image, host_sky_texture.memory, host_sky_texture.view);
        const VkDeviceSize bytes = VkDeviceSize{w} * h * 4;
        Buffer staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(host sky)");
        std::memcpy(mapped, texels, static_cast<std::size_t>(bytes));
        vkUnmapMemory(device, staging.memory);
        const VkImage target = host_sky_texture.image;
        one_time_submit([&](VkCommandBuffer cb) {
            const auto barrier = [&](VkPipelineStageFlags2 ss, VkAccessFlags2 sa, VkImageLayout ol, VkPipelineStageFlags2 ds, VkAccessFlags2 da, VkImageLayout nl) {
                VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
                b.srcStageMask = ss, b.srcAccessMask = sa, b.dstStageMask = ds, b.dstAccessMask = da;
                b.oldLayout = ol, b.newLayout = nl;
                b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                b.image = target;
                b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
                dep.imageMemoryBarrierCount = 1;
                dep.pImageMemoryBarriers = &b;
                vkCmdPipelineBarrier2(cb, &dep);
            };
            barrier(VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                    VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageExtent = {w, h, 1};
            vkCmdCopyBufferToImage(cb, staging.buffer, target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
            barrier(VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                    VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        });
        destroy(staging);
        host_sky_uploaded = id;
        if (map_set) write_map_shadow_descriptors();
        if (id) std::cout << "HOST_SKY uploaded " << w << " x " << h << " RGB9E5\n";
    }

    // Depth / stencil-only caster pipeline over world-space SkateVertex positions (shadow_caster.vert: clip = M * (p, 1), the
    // math of the casters' vertex programs, e.g. WorldShadow_defaultVS's four dp4 with g_matVP).
    VkPipeline create_shadow_caster_pipeline(VkCullModeFlags cull_mode) {
        const VkShaderModule v = module(shadow_caster_vert_spv);
        const VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0,
                                                    VK_SHADER_STAGE_VERTEX_BIT, v, "main", nullptr};
        const VkVertexInputBindingDescription binding{0, sizeof(assets::SkateVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription position{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(assets::SkateVertex, position)};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = 1;
        input.pVertexAttributeDescriptions = &position;
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = cull_mode; // per caster technique (create_shadow_resources)
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = VK_TRUE;
        depth.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL; // D3D default ZFUNC (INFERRED); cleared to 1.0
        // Blur coverage: covered texels carry stencil 0xFF over the cleared 0
        // (INFERRED ref; the blur ucode reads the stencil byte / 255 as coverage).
        depth.stencilTestEnable = VK_TRUE;
        depth.front = {VK_STENCIL_OP_KEEP, VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_ALWAYS, 0xff, 0xff, 0xff};
        depth.back = depth.front;
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2;
        dyn.pDynamicStates = dynamic;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.depthAttachmentFormat = shadow_ds_format;
        rendering.stencilAttachmentFormat = shadow_ds_format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 1;
        info.pStages = &stage;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pDepthStencilState = &depth;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = layout;
        VkPipeline pipeline = VK_NULL_HANDLE;
        const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, v, nullptr);
        check(r, "vkCreateGraphicsPipelines(shadow caster)");
        return pipeline;
    }

    // The alpha-tested casters' `shadow` technique (research/SHADOWS.md 10, RECOVERED, cull/techs.json): environmentparkalphatest /
    // alphatestdynamicobject bind depth-stencil 8307DDAC (the atlas caster state above), blend 8307DE88 (colour writes off),
    // rasterizer 830782E4 (raw 4: no culling), their simpleVS and the 21-dword *_shadowPS that kills pixels with diffuse alpha < 0.12
    // (shadow_caster_alpha.vert / .frag). The fragment program reads the map's materials / textures, so the pipeline uses the map's
    // layout (created on first use for each map layout). VK_NULL_HANDLE without a map.
    // The alpha casters are looked up by the map layout's handle: they go with the layout (a later layout can get the same handle).
    void forget_map_layout(VkPipelineLayout gone) {
        if (!gone) return;
        std::erase_if(shadow_alpha_casters, [&](const std::pair<VkPipelineLayout, VkPipeline>& c) {
            if (c.first != gone) return false;
            vkDestroyPipeline(device, c.second, nullptr);
            return true;
        });
    }
    VkPipeline shadow_alpha_caster_pipeline() {
        if (!map_layout) return VK_NULL_HANDLE;
        for (const auto& [l, p] : shadow_alpha_casters) if (l == map_layout) return p;
        const VkShaderModule v = module(shadow_caster_alpha_vert_spv), f = module(shadow_caster_alpha_frag_spv);
        const VkPipelineShaderStageCreateInfo stages[] = {
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, v, "main", nullptr},
            {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main", nullptr}};
        const VkVertexInputBindingDescription binding{0, sizeof(assets::SkateVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription attributes[] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(assets::SkateVertex, position)},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(assets::SkateVertex, uv)},
            {3, 0, VK_FORMAT_R32_UINT, offsetof(assets::SkateVertex, material)}};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(std::size(attributes));
        input.pVertexAttributeDescriptions = attributes;
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE; // 830782E4, raw 4
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = VK_TRUE;
        depth.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL; // 8307DDAC, as create_shadow_caster_pipeline
        depth.stencilTestEnable = VK_TRUE;
        depth.front = {VK_STENCIL_OP_KEEP, VK_STENCIL_OP_REPLACE, VK_STENCIL_OP_KEEP, VK_COMPARE_OP_ALWAYS, 0xff, 0xff, 0xff};
        depth.back = depth.front;
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2;
        dyn.pDynamicStates = dynamic;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.depthAttachmentFormat = shadow_ds_format;
        rendering.stencilAttachmentFormat = shadow_ds_format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pDepthStencilState = &depth;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = map_layout;
        VkPipeline pipeline = VK_NULL_HANDLE;
        const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, v, nullptr);
        vkDestroyShaderModule(device, f, nullptr);
        check(r, "vkCreateGraphicsPipelines(shadow alpha caster)");
        shadow_alpha_casters.emplace_back(map_layout, pipeline);
        return pipeline;
    }

    // HOST A / B switch: SKATE3_SHADOW_ALPHA_SOLID=1 draws the alpha-tested casters solid (round 12's far set; the near set's props in
    // one FRONT-culled draw), without their `shadow` pixel program.
    static bool shadow_alpha_solid() {
        static const bool on = [] { char* v = nullptr; std::size_t n = 0; const bool r = _dupenv_s(&v, &n, "SKATE3_SHADOW_ALPHA_SOLID") == 0 && v && *v == '1'; std::free(v); return r; }();
        return on;
    }

    // One caster run of the far / near sets (each with its effect's `shadow` technique): FRONT culling, or the alpha-tested pass
    // (no culling, alpha < 0.12 killed) for the effects that do not cull. `alpha` = shadow_alpha_caster_pipeline(), bound together
    // with the map descriptor set (frame block offset `frame_offset`) by the caller's first use.
    void draw_caster_run(VkCommandBuffer c, const CullRun& run, VkPipeline alpha, std::uint32_t frame_offset, std::int32_t vertex_base = 0) {
        if (!run.cull_back && alpha) {
            vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, alpha);
            vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &frame_offset);
        } else
            vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, run.cull_back ? shadow_caster_pipeline : shadow_caster_two_sided_pipeline);
        vkCmdDrawIndexed(c, run.count, 1, run.first, vertex_base, 0);
    }

    void destroy_shadows() {
        for (auto& [l, p] : shadow_alpha_casters) vkDestroyPipeline(device, p, nullptr);
        shadow_alpha_casters.clear();
        for (VkPipeline* pipeline : {&shadow_caster_pipeline, &world_shadow_caster_pipeline, &shadow_caster_two_sided_pipeline,
                                     &shadow_alias_pipeline, &shadow_post_pipeline})
            if (*pipeline) { vkDestroyPipeline(device, *pipeline, nullptr); *pipeline = VK_NULL_HANDLE; }
        for (VkPipelineLayout* l : {&shadow_alias_layout, &shadow_post_layout})
            if (*l) { vkDestroyPipelineLayout(device, *l, nullptr); *l = VK_NULL_HANDLE; }
        if (shadow_pool) { vkDestroyDescriptorPool(device, shadow_pool, nullptr); shadow_pool = VK_NULL_HANDLE; }
        for (VkDescriptorSetLayout* l : {&shadow_alias_set_layout, &shadow_post_set_layout})
            if (*l) { vkDestroyDescriptorSetLayout(device, *l, nullptr); *l = VK_NULL_HANDLE; }
        for (VkSampler* sampler : {&shadow_point, &shadow_border, &board_sampler, &shadow_receiver_point, &shadow_exp_sampler})
            if (*sampler) { vkDestroySampler(device, *sampler, nullptr); *sampler = VK_NULL_HANDLE; }
        if (shadow_uniform_mapped) { vkUnmapMemory(device, shadow_uniforms.memory); shadow_uniform_mapped = nullptr; }
        destroy(shadow_uniforms);
        for (std::size_t i = 0; i < glow_buffers.size(); ++i) {
            if (glow_mapped[i]) { vkUnmapMemory(device,glow_buffers[i].memory); glow_mapped[i] = nullptr; }
            destroy(glow_buffers[i]);
        }
        for (auto& b : meter_buffers) destroy(b); // ==== skate 2 exposure ====
        if (meter_image) destroy_image(meter_image, meter_memory, meter_view);
        meter_written = {};
        for (VkImageView* view : {&shadow_depth_view, &shadow_stencil_view, &world_shadow_depth_view, &lamp_shadow_depth_view})
            if (*view) { vkDestroyImageView(device, *view, nullptr); *view = VK_NULL_HANDLE; }
        destroy_image(shadow_ds, shadow_ds_memory, shadow_ds_view);
        destroy_image(world_shadow_ds, world_shadow_ds_memory, world_shadow_ds_view);
        destroy_image(lamp_shadow_ds, lamp_shadow_memory, lamp_shadow_ds_view);
        lamp_shadow_ready = false;
        world_shadow_kept.valid = false;
        destroy(world_shadow_dump);
        destroy_image(shadow_raw, shadow_raw_memory, shadow_raw_view);
        destroy_image(shadow_tile_image, shadow_tile_memory, shadow_tile_view);
        destroy_image(shadow_blurred, shadow_blurred_memory, shadow_blurred_view);
        destroy_image(shadow_exp, shadow_exp_memory, shadow_exp_view);
        destroy(park_shadow_dump);
        for (Texture& t : board_occlusion_textures) destroy_image(t.image, t.memory, t.view);
        board_occlusion_textures.clear();
        destroy_image(host_sky_texture.image, host_sky_texture.memory, host_sky_texture.view);
        host_sky_uploaded = ~std::uint64_t{0};
        destroy_reflect_cube();
        destroy_weather_resources(); // ==== weather ====
        for(Texture& t:colour_lut_textures)destroy_image(t.image,t.memory,t.view);
        colour_lut_textures.clear();
        for(Texture& t:ocean_shore_textures)destroy_image(t.image,t.memory,t.view);
        ocean_shore_textures.clear();
        for (auto& staging : colour_lut_staging) destroy(staging);
        colour_lut_uploaded.reset();
    }

    void set_colour_lut(const assets::SkateTexture& texture){
        if(texture.width!=1024||texture.height!=32||texture.rgba.size()!=1024*32*4)throw std::invalid_argument("colour LUT must contain original32^3 RGB");
        vkDeviceWaitIdle(device);for(Texture& t:colour_lut_textures)destroy_image(t.image,t.memory,t.view);upload_textures(std::span(&texture,1),false,false,&colour_lut_textures);
        // Reset internal targets to refresh all descriptors before the next draw.
        destroy_render_targets();
    }
    // ==== skate 1 world ==== set_colour_lut without destroy_render_targets(): the six bloom sets' binding 2 is the only descriptor that holds the LUT view.
    void update_colour_lut(const assets::SkateTexture& texture){
        if(texture.width!=1024||texture.height!=32||texture.rgba.size()!=1024*32*4)throw std::invalid_argument("colour LUT must contain original32^3 RGB");
        vkDeviceWaitIdle(device);for(Texture& t:colour_lut_textures)destroy_image(t.image,t.memory,t.view);upload_textures(std::span(&texture,1),false,false,&colour_lut_textures);
        for(const VkDescriptorSet set:bloom_sets){
            if(!set)continue;
            const VkDescriptorImageInfo image{blur_sampler,colour_lut_textures.back().view,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};write.dstSet=set;write.dstBinding=2;write.descriptorCount=1;
            write.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;write.pImageInfo=&image;vkUpdateDescriptorSets(device,1,&write,0,nullptr);
        }
        write_park_post_lut(); // ==== colour grade toggle ==== the ICE uber's binding 5 too
    }
    void set_board_occlusion(const assets::SkateTexture& texture) {
        if (!texture.width || !texture.height || texture.rgba.size() != std::size_t{texture.width} * texture.height * 4)
            throw std::invalid_argument("Vulkan: board occlusion texture has no decoded pixels");
        vkDeviceWaitIdle(device);
        for (Texture& t : board_occlusion_textures) destroy_image(t.image, t.memory, t.view);
        upload_textures(std::span(&texture, 1), false, false, &board_occlusion_textures);
        if (map_set) write_map_shadow_descriptors();
    }
    // The fisheye pass's f_vignette_texture (FrameParams::lens; research/PARTY_PLAY.md section 13).
    void set_vignette(const assets::SkateTexture& texture) {
        if (!texture.width || !texture.height || texture.rgba.size() != std::size_t{texture.width} * texture.height * 4)
            throw std::invalid_argument("Vulkan: vignette texture has no decoded pixels");
        vkDeviceWaitIdle(device);
        for (Texture& t : vignette_textures) destroy_image(t.image, t.memory, t.view);
        vignette_textures.clear();
        upload_textures(std::span(&texture, 1), false, false, &vignette_textures);
        write_fisheye_descriptors();
    }
    // ==== replay studio ==== the replay look's LUT and overlay (replay_fx.frag bindings 1 / 2).
    void set_replay_fx_textures(const assets::SkateTexture* lut, const assets::SkateTexture* overlay) {
        const auto valid = [](const assets::SkateTexture* t) {
            return t && t->width && t->height && t->rgba.size() == std::size_t{t->width} * t->height * 4;
        };
        vkDeviceWaitIdle(device);
        for (Texture& t : replay_fx_lut) destroy_image(t.image, t.memory, t.view);
        for (Texture& t : replay_fx_overlay) destroy_image(t.image, t.memory, t.view);
        replay_fx_lut.clear();
        replay_fx_overlay.clear();
        if (valid(lut)) upload_textures(std::span(lut, 1), false, false, &replay_fx_lut);
        if (valid(overlay)) upload_textures(std::span(overlay, 1), false, false, &replay_fx_overlay);
        write_replay_fx_descriptors();
    }
    void write_replay_fx_descriptors() {
        if (!replay_fx_set || !blur_views[0]) return;
        const VkDescriptorImageInfo scene{blur_sampler, blur_views[0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo lut{blur_sampler, replay_fx_lut.empty() ? blur_views[0] : replay_fx_lut.back().view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo overlay{blur_sampler, replay_fx_overlay.empty() ? blur_views[0] : replay_fx_overlay.back().view,
                                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkWriteDescriptorSet writes[3] = {
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, replay_fx_set, 0, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &scene, nullptr, nullptr},
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, replay_fx_set, 1, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &lut, nullptr, nullptr},
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, replay_fx_set, 2, 0, 1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &overlay, nullptr, nullptr}};
        vkUpdateDescriptorSets(device, 3, writes, 0, nullptr);
        replay_fx_scene_written = true;
    }
    void write_fisheye_descriptors() {
        if (!fisheye_set) return;
        if (blur_views[0]) {
            const VkDescriptorImageInfo scene{blur_sampler, blur_views[0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, fisheye_set, 0, 0, 1,
                                             VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &scene, nullptr, nullptr};
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            fisheye_scene_written = true;
        }
        if (!vignette_textures.empty()) {
            const VkDescriptorImageInfo vignette{blur_sampler, vignette_textures.back().view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, fisheye_set, 1, 0, 1,
                                             VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, &vignette, nullptr, nullptr};
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }

    // ==== the ocean ==== the shore field of a map with a sea (ocean.default, not the horizon backdrop): where the map's solid opaque
    // triangles cross the sea level (5 cm up), rasterised onto a grid over those crossings (12 m round them, cells >= 0.5 m, <= 2048
    // a side), then each cell's distance to the nearest crossing (two-pass chamfer). map.frag: foam along the shore and round the
    // pilings, the caustics on what stands in the water. HOST display data, built from the map's own geometry.
    void build_ocean_field(const VisualMapData& data) {
        ocean_has_field = false;
        ocean_lift = 0.f;
        std::unordered_map<int, std::size_t> heights;
        for (const auto& vertex : data.vertices) {
            if (vertex.material >= data.materials.size()) continue;
            const auto flags = data.materials[vertex.material].flags;
            if (!(flags & visual_material_flags::water_surface) || !(flags & visual_material_flags::water_ocean) || (flags & visual_material_flags::water_horizon)) continue;
            ++heights[static_cast<int>(std::lround(vertex.position[1] * 100.f))];
        }
        if (heights.empty()) return;
        const auto most = std::max_element(heights.begin(), heights.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        ocean_level = static_cast<float>(most->first) / 100.f;
        {
            std::unordered_map<std::uint32_t, float> tops; // per ocean.reflection material (family 32): its highest vertex
            for (const auto& vertex : data.vertices)
                if (vertex.material < data.materials.size() && data.materials[vertex.material].family == 32u) {
                    auto [it, fresh] = tops.try_emplace(vertex.material, vertex.position[1]);
                    if (!fresh) it->second = std::max(it->second, vertex.position[1]);
                }
            std::vector<float> waterlines;
            for (const auto& [material, top] : tops) waterlines.push_back(top);
            ocean_lift = 0.f;
            if (!waterlines.empty()) {
                std::nth_element(waterlines.begin(), waterlines.begin() + waterlines.size() / 2, waterlines.end());
                const float lift = waterlines[waterlines.size() / 2] - ocean_level;
                if (lift > 0.05f && lift < 3.f) ocean_lift = lift;
            }
        }
        const float cut = ocean_level + ocean_lift + 0.15f;
        struct Segment { float x0, z0, x1, z1; };
        std::vector<Segment> segments;
        float low_x = 1e30f, low_z = 1e30f, high_x = -1e30f, high_z = -1e30f;
        const auto solid = [&](std::uint32_t material) {
            if (material >= data.materials.size()) return false;
            const auto& m = data.materials[material];
            return !(m.flags & visual_material_flags::water_surface) && !(m.flags & 128u) && m.family != 32u; // not water, the sky, ocean.reflection
        };
        const auto opaque = std::span(data.opaque_indices).first(data.map_opaque_count);
        for (std::size_t t = 0; t + 2 < opaque.size(); t += 3) {
            const auto& a = data.vertices[opaque[t]];
            if (!solid(a.material)) continue;
            const float* p[3] = {a.position, data.vertices[opaque[t + 1]].position, data.vertices[opaque[t + 2]].position};
            const float d[3] = {p[0][1] - cut, p[1][1] - cut, p[2][1] - cut};
            float hit[2][2];
            int hits = 0;
            for (int e = 0; e < 3 && hits < 2; ++e) {
                const int f = (e + 1) % 3;
                if ((d[e] < 0.f) == (d[f] < 0.f)) continue;
                const float s0 = d[e] / (d[e] - d[f]);
                hit[hits][0] = p[e][0] + (p[f][0] - p[e][0]) * s0;
                hit[hits][1] = p[e][2] + (p[f][2] - p[e][2]) * s0;
                ++hits;
            }
            if (hits < 2) continue;
            segments.push_back({hit[0][0], hit[0][1], hit[1][0], hit[1][1]});
            low_x = std::min({low_x, hit[0][0], hit[1][0]}); high_x = std::max({high_x, hit[0][0], hit[1][0]});
            low_z = std::min({low_z, hit[0][1], hit[1][1]}); high_z = std::max({high_z, hit[0][1], hit[1][1]});
        }
        if (segments.empty()) return;
        constexpr float pad = 12.f;
        low_x -= pad; low_z -= pad; high_x += pad; high_z += pad;
        { // at most 1280 m round the middle of the shore (the median crossing): far cliffs would only coarsen the cells
            std::vector<float> xs, zs;
            for (const auto& g : segments) { xs.push_back(0.5f * (g.x0 + g.x1)); zs.push_back(0.5f * (g.z0 + g.z1)); }
            std::nth_element(xs.begin(), xs.begin() + xs.size() / 2, xs.end());
            std::nth_element(zs.begin(), zs.begin() + zs.size() / 2, zs.end());
            constexpr float half = 640.f;
            low_x = std::max(low_x, xs[xs.size() / 2] - half); high_x = std::min(high_x, xs[xs.size() / 2] + half);
            low_z = std::max(low_z, zs[zs.size() / 2] - half); high_z = std::min(high_z, zs[zs.size() / 2] + half);
        }
        const float cell = std::max(0.5f, std::max(high_x - low_x, high_z - low_z) / 2048.f);
        const std::uint32_t w = std::min<std::uint32_t>(2048, static_cast<std::uint32_t>(std::ceil((high_x - low_x) / cell)));
        const std::uint32_t h = std::min<std::uint32_t>(2048, static_cast<std::uint32_t>(std::ceil((high_z - low_z) / cell)));
        constexpr float unreached = 1e9f;
        std::vector<float> dist(static_cast<std::size_t>(w) * h, unreached);
        // the exact distance (in cells) from each cell centre within three cells of a crossing; the chamfer passes carry it further
        for (const auto& g : segments) {
            const float ax = (g.x0 - low_x) / cell - 0.5f, az = (g.z0 - low_z) / cell - 0.5f, bx = (g.x1 - low_x) / cell - 0.5f, bz = (g.z1 - low_z) / cell - 0.5f;
            const float ex = bx - ax, ez = bz - az, length2 = std::max(ex * ex + ez * ez, 1e-12f);
            const int x0 = std::max(0, static_cast<int>(std::floor(std::min(ax, bx))) - 3), x1 = std::min(static_cast<int>(w) - 1, static_cast<int>(std::ceil(std::max(ax, bx))) + 3);
            const int z0 = std::max(0, static_cast<int>(std::floor(std::min(az, bz))) - 3), z1 = std::min(static_cast<int>(h) - 1, static_cast<int>(std::ceil(std::max(az, bz))) + 3);
            for (int z = z0; z <= z1; ++z)
                for (int x = x0; x <= x1; ++x) {
                    const float t = std::clamp(((x - ax) * ex + (z - az) * ez) / length2, 0.f, 1.f);
                    const float dx = x - (ax + ex * t), dz = z - (az + ez * t);
                    float& d = dist[static_cast<std::size_t>(z) * w + x];
                    d = std::min(d, std::sqrt(dx * dx + dz * dz));
                }
        }
        const auto at = [&](int x, int z) -> float& { return dist[static_cast<std::size_t>(z) * w + x]; };
        constexpr float diagonal = 1.41421356f;
        for (int z = 0; z < static_cast<int>(h); ++z)
            for (int x = 0; x < static_cast<int>(w); ++x) {
                float v = at(x, z);
                if (x > 0) v = std::min(v, at(x - 1, z) + 1.f);
                if (z > 0) {
                    v = std::min(v, at(x, z - 1) + 1.f);
                    if (x > 0) v = std::min(v, at(x - 1, z - 1) + diagonal);
                    if (x + 1 < static_cast<int>(w)) v = std::min(v, at(x + 1, z - 1) + diagonal);
                }
                at(x, z) = v;
            }
        for (int z = static_cast<int>(h) - 1; z >= 0; --z)
            for (int x = static_cast<int>(w) - 1; x >= 0; --x) {
                float v = at(x, z);
                if (x + 1 < static_cast<int>(w)) v = std::min(v, at(x + 1, z) + 1.f);
                if (z + 1 < static_cast<int>(h)) {
                    v = std::min(v, at(x, z + 1) + 1.f);
                    if (x + 1 < static_cast<int>(w)) v = std::min(v, at(x + 1, z + 1) + diagonal);
                    if (x > 0) v = std::min(v, at(x - 1, z + 1) + diagonal);
                }
                at(x, z) = v;
            }
        assets::SkateTexture field;
        field.name = "ocean shore field";
        field.width = w;
        field.height = h;
        field.rgba.resize(static_cast<std::size_t>(w) * h * 4, 255);
        for (std::size_t i = 0; i < dist.size(); ++i)
            field.rgba[i * 4] = static_cast<std::uint8_t>(std::lround(std::clamp(dist[i] * cell / 16.f, 0.f, 1.f) * 255.f));
        vkDeviceWaitIdle(device);
        for (Texture& t : ocean_shore_textures) destroy_image(t.image, t.memory, t.view);
        ocean_shore_textures.clear();
        upload_textures(std::span(&field, 1), false, false, &ocean_shore_textures);
        ocean_cell = cell;
        ocean_field_box = {low_x, low_z, static_cast<float>(w) * cell, static_cast<float>(h) * cell};
        ocean_has_field = true;
        std::cout << "OCEAN_FIELD sea level " << ocean_level << " m (waterline +" << ocean_lift << "), " << segments.size() << " shore crossings, " << w << " x " << h << " cells of "
                  << cell << " m from " << low_x << ',' << low_z << '\n';
    }

    // map.frag bindings 4..14: shadow atlas, blurred atlas, samplers, board sprite, frame block, static world-shadow map, the park
    // far set's exponential atlas.
    void write_map_shadow_descriptors() {
        const VkDescriptorImageInfo depth{VK_NULL_HANDLE, shadow_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo world{VK_NULL_HANDLE, world_shadow_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo exponential{VK_NULL_HANDLE, shadow_exp_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo blurred{VK_NULL_HANDLE, shadow_blurred_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        // binding 6 = the depth receivers' 8307E02C (point, white border), 13 = the exponential atlas's 8307E028 (linear, white border)
        const VkDescriptorImageInfo point{shadow_receiver_point, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorImageInfo exp_sampler{shadow_exp_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorImageInfo border{shadow_border, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorImageInfo board{VK_NULL_HANDLE, board_occlusion_textures.back().view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo board_s{board_sampler, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED};
        const VkDescriptorBufferInfo frame_block{shadow_uniforms.buffer, 0, sizeof(ShadowUniform)};
        const VkDescriptorImageInfo host_sky{VK_NULL_HANDLE, host_sky_texture.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo host_reflect{VK_NULL_HANDLE, reflect_cube_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo lamp_depth{VK_NULL_HANDLE, lamp_shadow_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo water{VK_NULL_HANDLE, water_reflection_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo shore{VK_NULL_HANDLE, ocean_shore_textures.back().view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo weather_occlusion{VK_NULL_HANDLE, weather_occl_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo weather_tracks_info{VK_NULL_HANDLE, weather_track_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo weather_print_info{VK_NULL_HANDLE, weather_print_textures.empty() ? VK_NULL_HANDLE : weather_print_textures.back().view,
                                                       VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo probe_info{VK_NULL_HANDLE, probe_view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}; // ==== baked reflections ====
        ensure_map_frame_set(); // ==== texture limits ==== the frame block is map_layout's set 1
        const VkWriteDescriptorSet frame_write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, map_frame_set, 0, 0, 1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC,
                                               nullptr, &frame_block, nullptr};
        vkUpdateDescriptorSets(device, 1, &frame_write, 0, nullptr);
        for (std::size_t slot = 0; slot < map_sets.size(); ++slot) { // every frame's set (callers have waited for the device)
        const VkDescriptorSet set = map_sets[slot];
        if (!set) continue;
        // ==== weather ==== the wet ground's reflections: the other slot's pair (the previous frame's picture and depth)
        const std::size_t other = (slot + 1) % frames_in_flight;
        const VkDescriptorImageInfo weather_colour{VK_NULL_HANDLE, weather_prev_colour_view[other], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorImageInfo weather_depth{VK_NULL_HANDLE, weather_prev_depth_view[other], VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        const auto image = [&](std::uint32_t binding, VkDescriptorType type, const VkDescriptorImageInfo* info) {
            return VkWriteDescriptorSet{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, binding, 0, 1, type, info, nullptr, nullptr};
        };
        const VkWriteDescriptorSet writes[] = {
            image(4, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &depth), image(5, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &blurred),
            image(6, VK_DESCRIPTOR_TYPE_SAMPLER, &point), image(7, VK_DESCRIPTOR_TYPE_SAMPLER, &border),
            image(8, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &board), image(9, VK_DESCRIPTOR_TYPE_SAMPLER, &board_s),
            image(11, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &world), image(12, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &exponential),
            image(13, VK_DESCRIPTOR_TYPE_SAMPLER, &exp_sampler), image(14, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &host_sky),
            image(15, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &host_reflect), image(16, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &lamp_depth),
            image(18, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &water), image(19, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &shore),
            image(20, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &weather_occlusion), image(21, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &weather_colour),
            image(22, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &weather_depth), image(23, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &weather_tracks_info),
            image(24, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &weather_print_info), image(26, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &probe_info)};
        vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(std::size(writes)), writes, 0, nullptr);
        }
    }

    static void build_lamp_grid(ShadowUniform& u, Vec3 camera) {
        const int lights = static_cast<int>(u.host_lamp_params[0]);
        const int heads = static_cast<int>(u.host_lamp_params[3]);
        std::array<float, host_max_lamps> ranges{};
        for (int i = 0; i < lights; ++i) {
            const auto& dir = u.host_lamp_dirs[i];
            const bool spot = dir[3] > -0.5f;
            const float size = spot ? std::sqrt(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]) : -dir[3] - 1.f;
            ranges[i] = lamp_range(u, i, spot, size) + (lamp_form(u, i) == HostLampForm::tube ? size : 0.f) + 0.05f;
            if (lamp_physical(u, i) && lamp_form(u, i) == HostLampForm::softbox) { // an area light reaches from its rectangle's edge
                const auto& shape = u.host_lamp_shapes[i];
                ranges[i] += std::sqrt(shape[0] * shape[0] + shape[1] * shape[1] + shape[2] * shape[2] + shape[3] * shape[3]);
            }
        }
        constexpr float head_range = 0.95f;
        float half_width = 48.f;
        const auto extend = [&](const float* at, float range) {
            half_width = std::max(half_width, std::max(std::abs(at[0] - camera.x), std::abs(at[2] - camera.z)) + range + 0.05f);
        };
        for (int i = 0; i < lights; ++i) if (u.host_lamps[i][3] > 0.f) extend(u.host_lamps[i], ranges[i]);
        const float light_half_width = half_width;
        for (int i = 0; i < heads; ++i) if (u.host_lamp_heads[i][3] > 0.f) extend(u.host_lamp_heads[i], head_range);
        u.host_lamp_grid[0] = camera.x - light_half_width;
        u.host_lamp_grid[1] = camera.z - light_half_width;
        u.host_lamp_grid[2] = host_lamp_grid_size / (2.f * light_half_width);
        u.host_lamp_grid[3] = host_lamp_grid_size / (2.f * half_width);
        const auto stamp = [&](const float* at, float range, int slot, int group) {
            if (at[3] <= 0.f) return;
            const float width = group == 0 ? light_half_width : half_width;
            const float scale = u.host_lamp_grid[group == 0 ? 2 : 3];
            const auto cell = [&](float position, float centre) {
                const float coord = (position - (centre - width)) * scale;
                return std::clamp(static_cast<int>(std::floor(coord)), 0, host_lamp_grid_size - 1);
            };
            const int min_x = cell(at[0] - range, camera.x), max_x = cell(at[0] + range, camera.x);
            const int min_z = cell(at[2] - range, camera.z), max_z = cell(at[2] + range, camera.z);
            const auto bit = std::uint32_t{1} << (slot % 32);
            // ==== optimize ==== only the cells the lamp's range circle (x / z) reaches: the shader's own test is the 3D distance, so
            // a cell outside the circle never takes its light (same picture, fewer lamps looped per pixel)
            const float cell_size = 1.f / scale, origin_x = camera.x - width, origin_z = camera.z - width, r2 = range * range;
            for (int z = min_z; z <= max_z; ++z)
                for (int x = min_x; x <= max_x; ++x) {
                    const float x0 = origin_x + x * cell_size, z0 = origin_z + z * cell_size;
                    const float dx = std::max({x0 - at[0], 0.f, at[0] - (x0 + cell_size)});
                    const float dz = std::max({z0 - at[2], 0.f, at[2] - (z0 + cell_size)});
                    if (dx * dx + dz * dz > r2 && !(z == 0 || x == 0 || z == host_lamp_grid_size - 1 || x == host_lamp_grid_size - 1)) continue;
                    u.host_lamp_cells[z * host_lamp_grid_size + x][group + slot / 32] |= bit;
                }
        };
        for (int i = 0; i < lights; ++i) stamp(u.host_lamps[i], ranges[i], i, 0);
        for (int i = 0; i < heads; ++i) stamp(u.host_lamp_heads[i], head_range, i, 2);
        { // HOST diagnostic (SKATE3_LAMP_STATS=1): every 600 grids, the lamps per cell and the lamp kinds
            static const bool stats = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_LAMP_STATS") == 0 && v && *v == '1'; std::free(v); return on; }();
            static std::uint64_t built = 0;
            if (stats && built++ % 600 == 0) {
                int spots = 0, physical = 0, forms[4]{};
                for (int i = 0; i < lights; ++i) {
                    spots += u.host_lamp_dirs[i][3] > -0.5f;
                    physical += lamp_physical(u, i);
                    ++forms[static_cast<int>(lamp_form(u, i)) & 3];
                }
                std::size_t used = 0, sum = 0, most = 0, heads_sum = 0;
                for (const auto& cell : u.host_lamp_cells) {
                    const std::size_t k = std::popcount(cell[0]) + std::popcount(cell[1]);
                    if (k) ++used;
                    sum += k;
                    most = std::max(most, k);
                    heads_sum += std::popcount(cell[2]) + std::popcount(cell[3]);
                }
                float range_sum = 0.f;
                for (int i = 0; i < lights; ++i) range_sum += ranges[i];
                std::cout << "LAMP_STATS lights " << lights << " (spots " << spots << ", physical " << physical << ", forms " << forms[0] << '/' << forms[1]
                          << '/' << forms[2] << '/' << forms[3] << ") heads " << heads << " grid half width " << light_half_width << " m cell "
                          << 2.f * light_half_width / host_lamp_grid_size << " m, mean range " << (lights ? range_sum / lights : 0.f) << " m; lamps per cell mean "
                          << static_cast<double>(sum) / (host_lamp_grid_size * host_lamp_grid_size) << " (lit cells " << used << ", mean there "
                          << (used ? static_cast<double>(sum) / used : 0.0) << ", most " << most << "), heads per cell mean "
                          << static_cast<double>(heads_sum) / (host_lamp_grid_size * host_lamp_grid_size) << '\n';
            }
        }
    }

    void build_halo_bands(ShadowUniform& u, const FrameParams& p) const {
        u.host_halo_screen[0] = static_cast<float>(host_halo_bands) / render_size.width;
        u.host_halo_screen[1] = static_cast<float>(host_halo_bands) / render_size.height;
        const auto& m = p.view_projection;
        const int heads = static_cast<int>(u.host_lamp_params[3]);
        std::array<float, host_max_lamp_heads> radii{};
        // A head can only contribute inside the halo's four-radius cutoff. Use a sphere that
        // covers that cutoff along every ray, then intersect it with each pair of clip planes.
        for (int i = 0; i < heads; ++i) {
            const auto& at = u.host_lamp_heads[i];
            const float dx = at[0] - p.camera_position.x, dy = at[1] - p.camera_position.y, dz = at[2] - p.camera_position.z;
            radii[i] = 4.f * (0.22f + 0.008f * std::sqrt(dx * dx + dy * dy + dz * dz)) + 0.02f;
        }
        for (int axis = 0; axis < 2; ++axis) {
            for (int band = 0; band < host_halo_bands; ++band) {
                const float lo = 2.f * band / host_halo_bands - 1.f;
                const float hi = 2.f * (band + 1) / host_halo_bands - 1.f;
                const std::array<float, 4> near_edge{m[axis] - lo * m[3], m[4 + axis] - lo * m[7],
                                                       m[8 + axis] - lo * m[11], m[12 + axis] - lo * m[15]};
                const std::array<float, 4> far_edge{hi * m[3] - m[axis], hi * m[7] - m[4 + axis],
                                                      hi * m[11] - m[8 + axis], hi * m[15] - m[12 + axis]};
                const auto normal_length = [](const auto& plane) {
                    return std::sqrt(plane[0] * plane[0] + plane[1] * plane[1] + plane[2] * plane[2]);
                };
                const float near_length = normal_length(near_edge), far_length = normal_length(far_edge);
                for (int i = 0; i < heads; ++i) {
                    const auto& at = u.host_lamp_heads[i];
                    if (at[3] <= 0.f) continue;
                    const float radius = radii[i];
                    const auto side = [&](const auto& plane) {
                        return plane[0] * at[0] + plane[1] * at[1] + plane[2] * at[2] + plane[3];
                    };
                    if (side(near_edge) < -radius * near_length || side(far_edge) < -radius * far_length) continue;
                    u.host_halo_masks[band][2 * axis + i / 32] |= std::uint32_t{1} << (i % 32);
                }
            }
        }
    }

    bool write_glow_paint(bool sign_glow_enabled) {
        // ==== performance mode ==== no glow paint (the Graphics Overhaul's): no emission pass, flags.w 0 (map.frag's block out)
        auto layers = host_performance_mode() ? nullptr : glow_paint_layers();
        if (sign_glow_enabled && automatic_glow) {
            if (layers && (merged_manual_glow != layers || !merged_glow)) {
                auto combined = std::make_shared<GlowPaintLayers>(*automatic_glow);
                for (auto& [name,mask] : *combined) {
                    const auto original = layers->find(std::string_view(name).substr(0,name.rfind('@')));
                    const auto local = layers->find(name);
                    if (original == layers->end() && local == layers->end()) continue;
                    auto merged = std::make_shared<GlowMask>(*mask);
                    const auto overlay = [&](const auto& layer) {
                        if (layer == layers->end()) return;
                        for (std::size_t i = 0; i < merged->size(); ++i)
                            if ((*layer->second)[i]) (*merged)[i] = (*layer->second)[i];
                    };
                    if (original != local) overlay(original);
                    overlay(local);
                    mask = std::move(merged);
                }
                combined->insert(layers->begin(),layers->end());
                merged_manual_glow = layers;
                merged_glow = std::move(combined);
            }
            layers = layers ? merged_glow : automatic_glow;
        }
        auto& emission_slots = paint_emission_slots[frame];
        auto& previous = glow_uploaded[frame];
        if (!layers || !map_sets[frame] || glow_texture_keys.empty()) {
            emission_slots.clear();
            previous.reset();
            return false;
        }
        const auto lamp_textures = glow_lamp_textures();
        auto& previous_lamps = glow_lamps_uploaded[frame];
        if (layers == previous && lamp_textures == previous_lamps) return true;
        previous_lamps = lamp_textures;
        // Only allocate mask storage when a district has paint. This frame's fence has
        // completed, so its buffer and descriptor can grow without waiting for the other frame.
        auto& buffer = glow_buffers[frame];
        const auto capacity = std::min(std::bit_ceil(std::min(layers->size(),runtime_glow_limit)),runtime_glow_limit);
        const auto bytes = glow_lookup_bytes + capacity*sizeof(GlowMask);
        if (buffer.size < bytes) {
            vkUnmapMemory(device,buffer.memory);
            glow_mapped[frame] = nullptr;
            destroy(buffer);
            buffer = make_buffer(bytes,VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            check(vkMapMemory(device,buffer.memory,0,VK_WHOLE_SIZE,0,&glow_mapped[frame]),"vkMapMemory(coloured glow)");
            glow_masks[frame].fill(nullptr);
            const VkDescriptorBufferInfo info{buffer.buffer,0,buffer.size};
            const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,map_sets[frame],17,0,1,
                                             VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,nullptr,&info,nullptr};
            vkUpdateDescriptorSets(device,1,&write,0,nullptr);
        }
        previous = layers;
        emission_slots.clear();
        auto* mapped = static_cast<std::uint8_t*>(glow_mapped[frame]);
        auto* lookup = reinterpret_cast<std::uint32_t*>(mapped);
        std::memset(mapped,0,glow_lookup_bytes);
        std::size_t layer = 0;
        for (const auto& [key, pixels] : *layers) {
            const auto slots = glow_texture_keys.find(key);
            if (!pixels || slots == glow_texture_keys.end()) continue;
            if (layer == runtime_glow_limit) break;
            // Bit 31: a Glow Painter lamp texture (lit with the street lamps, paint_glow.glsl painted_lamp).
            const bool lamp = lamp_textures && lamp_textures->contains(key);
            for (const auto slot : slots->second) {
                lookup[slot] = static_cast<std::uint32_t>(layer+1) | (lamp ? 0x80000000u : 0u);
                const auto& ranges = paint_emission_ranges[slot];
                if (!ranges[0].empty() || !ranges[1].empty()) emission_slots.push_back(slot);
            }
            if (auto& resident = glow_masks[frame][layer]; resident != pixels) {
                std::memcpy(mapped+glow_lookup_bytes+layer*sizeof(GlowMask),pixels->data(),sizeof(GlowMask));
                resident = pixels;
            }
            ++layer;
        }
        return layer != 0;
    }

    LampShadowFrame write_shadow_uniform(const FrameParams& p, bool draw_lamp_casters) {
        lamp_ray_sources.clear();
        ShadowUniform u{};
        LampShadowFrame lamp_frame;
        std::memcpy(u.csm_row0, p.shadows.csm_row0.data(), sizeof u.csm_row0);
        std::memcpy(u.csm_row1, p.shadows.csm_row1.data(), sizeof u.csm_row1);
        std::memcpy(u.csm_row2, p.shadows.csm_row2.data(), sizeof u.csm_row2);
        std::memcpy(u.self_bias, p.shadows.self_bias.data(), sizeof u.self_bias);
        std::memcpy(u.blur_bias, p.shadows.blur_bias.data(), sizeof u.blur_bias);
        std::memcpy(u.deck_row, p.deck_occlusion.rows.data(), sizeof u.deck_row);
        std::memcpy(u.deck_params, p.deck_occlusion.params.data(), sizeof u.deck_params);
        std::memcpy(u.deck_colour, p.deck_occlusion.colour.data(), sizeof u.deck_colour);
        u.flags[0] = p.shadows.enabled ? 1u : 0u;
        u.flags[1] = p.deck_occlusion.enabled ? 1u : 0u;
        { // ==== performance ==== map.frag host_lamp_mask: the subgroup's lamps in one order (SKATE3_LAMP_UNION=0: each pixel's own)
            static const bool lamp_union = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_LAMP_UNION") == 0 && v && *v == '0'; std::free(v); return !off; }();
            // bit 1: the early alpha test (map.frag, after the back-face discard; SKATE3_EARLY_ALPHA=0: only the late one)
            static const bool early_alpha = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_EARLY_ALPHA") == 0 && v && *v == '0'; std::free(v); return !off; }();
            u.flags[2] = (lamp_union ? 1u : 0u) | (early_alpha && !(alpha_ab && ab_off) ? 2u : 0u); // (=ab: by RENDER_STATS window)
        }
        { // ==== online ==== the other players' boards (only with the deck's own shade on: the same setting)
            const std::size_t others = p.deck_occlusion.enabled ? std::min(p.deck_occlusion.others.size(), DeckOcclusionParams::kMaxOtherDecks) : 0;
            for (std::size_t d = 0; d < others; ++d)
                for (std::size_t r = 0; r < 3; ++r) std::memcpy(u.host_other_decks[d * 3 + r], p.deck_occlusion.others[d][r].data(), sizeof u.host_other_decks[0]);
            u.host_other_deck_count[0] = static_cast<std::uint32_t>(others);
        }
        const bool sign_glow_enabled = automatic_sign_glow_enabled() && !host_performance_mode();
        u.flags[3] = write_glow_paint(sign_glow_enabled) ? 1u : 0u;
        if (p.show_map && sign_glow_enabled && !automatic_sign_lights.empty()) {
            std::vector<std::pair<float,std::size_t>> nearby;
            for (std::size_t i = 0; i < automatic_sign_lights.size(); ++i) {
                const auto delta = automatic_sign_lights[i].position-p.camera_position;
                const float d2 = dot(delta,delta);
                if (d2 < 45.f*45.f) nearby.emplace_back(d2,i);
            }
            const auto count = std::min(nearby.size(), host_sign_light_limit);
            const auto sorted = std::min(nearby.size(), count + 1);
            std::partial_sort(nearby.begin(), nearby.begin() + sorted, nearby.end());
            const float cut = nearby.size() > count ? std::sqrt(nearby[count].first) : 45.f;
            u.host_glow_params[1] = static_cast<float>(count);
            for (std::size_t i = 0; i < count; ++i) {
                const auto& light = automatic_sign_lights[nearby[i].second];
                const auto slot = host_max_glows-1-i;
                const auto put = [](float* dest,Vec3 v) { dest[0] = v.x; dest[1] = v.y; dest[2] = v.z; };
                const auto encode = [](float v) {
                    return static_cast<std::uint32_t>(std::lround((std::clamp(v,-1.f,1.f)+1.f)*63.5f));
                };
                put(u.host_glows[slot],light.position);
                u.host_glows[slot][3] = light.range;
                // Sign spill also fades to zero where the camera's light list ends.
                const float x = std::clamp((cut - std::sqrt(nearby[i].first)) / std::max(0.3f * cut, 0.001f),
                                           0.f, 1.f);
                put(u.host_glow_colours[slot], light.radiance * (x * x * (3.f - 2.f * x)));
                // Three 7-bit components fit exactly in a float and share the custom halo's strength channel.
                u.host_glow_colours[slot][3] = static_cast<float>(encode(light.normal.x) |
                    (encode(light.normal.y) << 7) | (encode(light.normal.z) << 14));
            }
        }
        std::memcpy(u.view_light,p.view_light.data(),sizeof u.view_light);
        std::memcpy(u.water_pca,p.water_pca.data(),sizeof u.water_pca);
        std::memcpy(u.water_time,p.water_time.data(),sizeof u.water_time);
        for (std::size_t s = 0; s < max_actor_looks; ++s) {
            if (s < p.actor_looks.size()) std::memcpy(u.actor_look[3 * s], p.actor_looks[s].data(), sizeof(float) * 12);
            else { u.actor_look[3 * s][0] = 1.f; u.actor_look[3 * s + 1][2] = 1.f; u.actor_look[3 * s + 2][0] = 1.f; }
        }
        for (std::size_t z = 0; z < p.cas_graphics.size(); ++z) {
            const auto& g = p.cas_graphics[z];
            u.cas_graphic[2 * z][0] = g.map[0]; u.cas_graphic[2 * z][1] = g.map[1]; u.cas_graphic[2 * z][2] = g.map[2];
            u.cas_graphic[2 * z][3] = g.live ? 1.f : 0.f;
            u.cas_graphic[2 * z + 1][0] = g.map[3]; u.cas_graphic[2 * z + 1][1] = g.map[4]; u.cas_graphic[2 * z + 1][2] = g.map[5];
            u.cas_graphic[2 * z + 1][3] = 0.f;
        }
        std::memcpy(u.park_highlight, p.park_items.highlight.data(), sizeof u.park_highlight);
        u.park_flags[0] = p.park_items.skatepark ? 1u : 0u;
        if (world_shadow.pass) std::memcpy(u.world_row, world_shadow.rows.data(), sizeof u.world_row);
        // Park-world set (research/SHADOWS.md 9): the rows of the far set while it is drawn (zero otherwise: the atlas is cleared);
        // g_CSMExpBias / the three shadow colours are S-block values: the park world's (csm_park_edit, the world collection) or
        // TU3's S+0 != 1 values (0; (0.2, 0.2, 0.2, 1)).
        if (park_shadow.draw) {
            std::memcpy(u.exp_row0, park_shadow.fit.row0.data(), sizeof u.exp_row0);
            std::memcpy(u.exp_row1, park_shadow.fit.row1.data(), sizeof u.exp_row1);
            std::memcpy(u.exp_row2, park_shadow.fit.row2.data(), sizeof u.exp_row2);
        }
        std::memcpy(u.exp_bias, park_shadow.exp_bias.data(), sizeof u.exp_bias);
        std::memcpy(u.dynamic_shadow_colour, park_shadow.colours[0].data(), sizeof u.dynamic_shadow_colour);
        std::memcpy(u.exp_shadow_colour, park_shadow.colours[1].data(), sizeof u.exp_shadow_colour);
        std::memcpy(u.self_shadow_colour, park_shadow.colours[2].data(), sizeof u.self_shadow_colour);
        // The characters' `skatepark` programs (research/SHADOWS.md 10): the world's projected lightmap and its transform.
        u.park_flags[1] = p.park_shadow.projected_texture < map_texture_capacity ? p.park_shadow.projected_texture : 0u;
        std::memcpy(u.park_projected, p.park_shadow.projected_rows.data(), sizeof u.park_projected);
        u.host_exposure[0] = p.user_exposure; u.host_exposure[1] = std::sqrt(p.user_exposure); // HOST user exposure (1, 1 = retail)
        { // HOST mod: the custom HDRI sky (render/host_sky.hpp); zero (off) unless its image is the one uploaded
            const HostLighting l = host_lighting();
            const auto image = host_sky_image();
            if (l.sky && image && image->id == host_sky_uploaded) {
                u.host_sky[0] = 1.f; u.host_sky[1] = l.sky_rotation; u.host_sky[2] = l.sky_scale * p.user_exposure; u.host_sky[3] = l.sky_light;
                for (std::size_t k = 0; k < 9; ++k) for (std::size_t c = 0; c < 3; ++c) u.host_sky_sh[k][c] = l.sh[k][c];
                u.host_sky_sh[0][3] = l.sh_norm;
                for (std::size_t c = 0; c < 3; ++c) u.host_sky_sun[c] = l.sky_sun[c];
                u.host_sky_sun[3] = l.sky_scale;
                u.host_light[2] = l.sky_median; // map.frag host_sky_level
            }
            // FLAG_HOST_SUN_LIT materials (custom maps) are lit live whatever the setting: the world's sun, shadowed by the world-shadow
            // map when it is drawn (the map's own geometry is its caster), else unshadowed.
            u.host_light[3] = world_shadow.draw ? 1.f : 2.f;
            {
                const Vec3 s = p.world_shadow.sun;
                const float len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
                if (len > 0.f) { u.host_sun[0] = s.x / len; u.host_sun[1] = s.y / len; u.host_sun[2] = s.z / len; }
                else { u.host_sun[0] = .35f; u.host_sun[1] = .85f; u.host_sun[2] = .4f; }
            }
            if (l.dynamic_lighting) {
                u.host_light[0] = 1.f;
                u.host_light[1] = l.sun_from_sky && world_shadow.draw ? 1.f : l.sun_from_sky ? 2.f : 0.f; // map.frag: 1 map, 2 unshadowed
                const Vec3 s = p.world_shadow.sun;
                const float len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
                if (l.sun_from_sky) { u.host_sun[0] = l.sky_sun_dir[0]; u.host_sun[1] = l.sky_sun_dir[1]; u.host_sun[2] = l.sky_sun_dir[2]; }
                else if (len > 0.f) { u.host_sun[0] = s.x / len; u.host_sun[1] = s.y / len; u.host_sun[2] = s.z / len; }
                else { u.host_sun[0] = .35f; u.host_sun[1] = .85f; u.host_sun[2] = .4f; } // no world sun: the stand-in's (map.frag)
            }
            // ==== skate 2 world ==== FrameParams::world_sun: host_sun.w = 1 tells map.frag to light the characters' native programs and
            // Skate 2's sky with it in place of their banks' g_vLightDir (an HDRI sun of the Graphics Overhaul keeps the lead).
            if (const Vec3 s = p.world_sun; (s.x != 0.f || s.y != 0.f || s.z != 0.f) && !(l.dynamic_lighting && l.sun_from_sky)) {
                const float len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
                u.host_sun[0] = s.x / len; u.host_sun[1] = s.y / len; u.host_sun[2] = s.z / len; u.host_sun[3] = 1.f;
            }
            std::fill(&u.skate2_environment[0][0], &u.skate2_environment[0][0] + 20, 0.f);
            if (p.skate2_environment) {
                std::copy(p.skate2_fog_k1.begin(), p.skate2_fog_k1.end(), u.skate2_environment[0]);
                u.skate2_environment[0][3] = 1.f;
                std::copy(p.skate2_fog_colour.begin(), p.skate2_fog_colour.end(), u.skate2_environment[1]);
                std::copy(p.skate2_sky[0].begin(), p.skate2_sky[0].end(), u.skate2_environment[2]);
                std::copy(p.skate2_sky[1].begin(), p.skate2_sky[1].end(), u.skate2_environment[3]);
                u.skate2_environment[4][0] = 1.f;
                u.skate2_environment[4][1] = p.skate2_tone ? 1.f : 0.f;
            }
            if (const auto glow_lamps = host_lamps(); glow_lamps && !glow_lamps->glows.empty()) {
                // custom maps: the emissive objects' halos (whatever the Street Lamps setting): the nearest 16 within 400 m
                std::vector<std::pair<float, std::size_t>> near_glows;
                for (std::size_t i = 0; i < glow_lamps->glows.size(); ++i) {
                    const auto& g = glow_lamps->glows[i];
                    const float dx = g[0] - p.camera_position.x, dy = g[1] - p.camera_position.y, dz = g[2] - p.camera_position.z;
                    const float d2 = dx * dx + dy * dy + dz * dz;
                    if (d2 < 400.f * 400.f) near_glows.push_back({d2, i});
                }
                std::sort(near_glows.begin(), near_glows.end());
                const auto sign_count = static_cast<std::size_t>(u.host_glow_params[1]);
                const std::size_t ng = std::min(near_glows.size(), host_max_glows-sign_count);
                for (std::size_t k = 0; k < ng; ++k) {
                    const auto& g = glow_lamps->glows[near_glows[k].second];
                    for (std::size_t c = 0; c < 4; ++c) { u.host_glows[k][c] = g[c]; u.host_glow_colours[k][c] = g[4 + c]; }
                }
                u.host_glow_params[0] = static_cast<float>(ng);
            }
            // Street Lamps: lit by the setting (Auto: while a custom sky's light level is below dusk, map.frag host_lamp_strength; On:
            // always). A custom map's Blender lights lit day and night (HostLampStyle::day) are sent whatever the setting and the time
            // of day; the others (every street lamp, a night-only light) only while the street lamps are lit, so a day's 64 lights are
            // the day lights (map.frag host_lamp_level: a day light at full strength, the others at the street lamps').
            auto lit_lamps = host_lamps();
            if (host_studio_light()) // ==== Edit Skater light ==== (a day light: it is sent whatever the time of day)
                lit_lamps = with_studio_light(lit_lamps, p.view_projection, p.camera_position, p.host_studio_target,
                                              u.host_sky[0] != 0.f ? std::clamp(l.sky_median * l.sky_scale / 0.35f, 0.02f, 1.f) : 1.f);
            // Auto: only while map.frag host_lamp_strength() can be above zero, 1 - smoothstep(0.25, 0.5, level), level = clamp(median x
            // scale / 0.35, 0.02, 1): zero from level 0.5 on. (Was median x scale <= 0.1751: every custom sky at Sky Brightness -1 sits at
            // exactly 0.175 (the automatic level 0.35, halved), so every lamp was sent and shaded at strength 0 on every pixel: 2.6 ms of
            // GPU at 1440p on an RTX 3070 for no change in the picture. The 1e-6 margin is far inside the band where smoothstep still
            // rounds to exactly 1 (level > 0.49996), so a frame left out here has strength exactly 0 on the GPU too.)
            const bool night_lit = l.street_lamps == 2 ||
                                   (l.street_lamps == 1 && u.host_sky[0] != 0.f && std::clamp(l.sky_median * l.sky_scale / 0.35f, 0.02f, 1.f) < 0.5f - 1e-6f);
            const auto day_style = [](const HostLampStyle& style) { return style.day; };
            const bool day_lamps = lit_lamps && (std::any_of(lit_lamps->light_styles.begin(), lit_lamps->light_styles.end(), day_style) ||
                                                 std::any_of(lit_lamps->spot_styles.begin(), lit_lamps->spot_styles.end(), day_style));
            if (night_lit || day_lamps) {
                // A lamp crossing the selection boundary must have zero weight.
                // Use the current camera's first excluded distance for the fade.
                const auto pick = [&](auto&& points, std::size_t count, std::size_t most, bool heads, auto&& write) {
                    constexpr float head_limit = 320.f;
                    constexpr float light_limit = 150.f;
                    const float limit = heads ? head_limit : light_limit;
                    const auto& vp = p.view_projection;
                    const auto clip = [&](const auto& q, int row) {
                        return vp[row] * q[0] + vp[4 + row] * q[1] + vp[8 + row] * q[2] + vp[12 + row];
                    };
                    struct Candidate { float priority, distance; std::size_t index; };
                    std::vector<Candidate> nearby;
                    for (std::size_t i = 0; i < count; ++i) {
                        const auto& q = points(i);
                        const float dx = q[0] - p.camera_position.x, dy = q[1] - p.camera_position.y, dz = q[2] - p.camera_position.z;
                        const float d2 = dx * dx + dy * dy + dz * dz;
                        if (d2 >= limit * limit) continue;
                        const float distance = std::sqrt(d2);
                        float priority = distance;
                        if (heads && distance > 24.f) {
                            // Keep nearby fixtures for reflections. At a distance, prefer lamps in view over
                            // fixtures behind the camera. The ranking changes continuously as the camera turns.
                            const float outside = std::max(std::abs(clip(q, 0)), std::abs(clip(q, 1))) - clip(q, 3);
                            const float offscreen = std::clamp(outside / distance, 0.f, 1.f);
                            priority += 3.f * offscreen * (distance - 24.f);
                        }
                        nearby.push_back({priority, distance, i});
                    }
                    const std::size_t n = std::min(nearby.size(), most);
                    const std::size_t sorted = std::min(nearby.size(), n + 1);
                    std::partial_sort(nearby.begin(), nearby.begin() + static_cast<std::ptrdiff_t>(sorted), nearby.end(),
                                      [](const Candidate& a, const Candidate& b) {
                                          return a.priority == b.priority ? a.index < b.index : a.priority < b.priority;
                                      });
                    const auto fade = [](float distance, float cutoff, float fraction) {
                        const float x = std::clamp((cutoff - distance) / std::max(fraction * cutoff, 0.001f), 0.f, 1.f);
                        return x * x * (3.f - 2.f * x);
                    };
                    const bool budget_limited = nearby.size() > n;
                    const float cut = budget_limited ? nearby[n].priority : limit;
                    for (std::size_t k = 0; k < n; ++k) {
                        const auto& q = nearby[k];
                        const float weight = heads
                            ? fade(q.distance, limit, 0.30f) * (budget_limited ? fade(q.priority, cut, 0.32f) : 1.f)
                            : fade(q.distance, cut, 0.60f);
                        write(k, q.index, weight);
                    }
                    return n;
                };
                if (const auto& lamps = lit_lamps) {
                    // the lamps and the spotlights (weight 12, a 35 degree cone) as one list of lights; their heads and the spots glow
                    // (at night only: map.frag's glow and halo follow the street lamps). A Blender light's weight is its Power's
                    // (style.intensity, debug_viewer.cpp custom_map_lamp), its size the inverse square's softening.
                    struct Light { std::array<float, 4> at; std::array<float, 4> dir; HostLampStyle style; };
                    std::vector<Light> lights;
                    lights.reserve(lamps->lights.size() + lamps->spots.size());
                    // a light's strength x its size^2 (its reach x size: map.frag)
                    for (std::size_t i = 0; i < lamps->lights.size(); ++i) {
                        const float size = i < lamps->light_sizes.size() ? lamps->light_sizes[i] : 1.f;
                        const auto& q = lamps->lights[i];
                        const HostLampStyle style = i < lamps->light_styles.size() ? lamps->light_styles[i] : HostLampStyle{};
                        if (!night_lit && !style.day) continue;
                        lights.push_back({{q[0], q[1], q[2], style.physical ? 1.f : q[3] * size * size}, {0.f, 0.f, 0.f, -(1.f + size)}, style});
                    }
                    for (std::size_t i = 0; i < lamps->spots.size(); ++i) {
                        const auto& s = lamps->spots[i];
                        const HostLampStyle style = i < lamps->spot_styles.size() ? lamps->spot_styles[i] : HostLampStyle{};
                        if (!night_lit && !style.day) continue;
                        lights.push_back({{s[0], s[1], s[2], style.physical ? 1.f : 12.f * s[6] * s[6]},
                                          {s[3] * s[6], s[4] * s[6], s[5] * s[6], style.cone}, style});
                    }
                    // (a custom map's Blender light has no glow: it is not seen in a render, only its light)
                    std::vector<std::array<float, 3>> glows;
                    std::vector<HostLampStyle> glow_styles;
                    if (night_lit) {
                        glows = lamps->heads;
                        for (std::size_t i = 0; i < lamps->heads.size(); ++i)
                            glow_styles.push_back(i < lamps->head_styles.size() ? lamps->head_styles[i] : HostLampStyle{});
                        for (std::size_t i = 0; i < lamps->spots.size(); ++i) {
                            const HostLampStyle style = i < lamps->spot_styles.size() ? lamps->spot_styles[i] : HostLampStyle{};
                            if (style.physical) continue;
                            glows.push_back({lamps->spots[i][0], lamps->spots[i][1], lamps->spots[i][2]});
                            glow_styles.push_back(style);
                        }
                    }
                    const std::size_t n = pick([&](std::size_t i) { return lights[i].at; }, lights.size(), host_max_lamps, false,
                                               [&](std::size_t k, std::size_t i, float fade) {
                                                   const auto& q = lights[i];
                                                   u.host_lamps[k][0] = q.at[0]; u.host_lamps[k][1] = q.at[1]; u.host_lamps[k][2] = q.at[2]; u.host_lamps[k][3] = q.at[3] * fade * q.style.intensity;
                                                   u.host_lamp_colours[k / 4][k % 4] = pack_lamp_colour(q.style);
                                                   set_lamp_range(u, k, q.style.range);
                                                   std::memcpy(u.host_lamp_dirs[k], q.dir.data(), sizeof u.host_lamp_dirs[k]);
                                                   std::memcpy(u.host_lamp_shapes[k], q.style.shape.data(), sizeof u.host_lamp_shapes[k]);
                                               });
                    const std::size_t h = pick([&](std::size_t i) { return glows[i]; }, glows.size(), host_max_lamp_heads, true,
                                               [&](std::size_t k, std::size_t i, float fade) {
                                                   const auto& q = glows[i];
                                                   u.host_lamp_heads[k][0] = q[0]; u.host_lamp_heads[k][1] = q[1]; u.host_lamp_heads[k][2] = q[2];
                                                   const HostLampStyle& style = glow_styles[i];
                                                   u.host_lamp_heads[k][3] = fade * style.intensity;
                                                   u.host_head_colours[k / 4][k % 4] = pack_lamp_colour(style);
                                               });
                    if (l.god_rays > 0.f) // ==== lamp rays ====
                        for (std::size_t k = 0; k < n; ++k)
                            lamp_ray_sources.push_back({{u.host_lamps[k][0], u.host_lamps[k][1], u.host_lamps[k][2], u.host_lamps[k][3]},
                                                        {u.host_lamp_dirs[k][0], u.host_lamp_dirs[k][1], u.host_lamp_dirs[k][2], u.host_lamp_dirs[k][3]},
                                                        u.host_lamp_colours[k / 4][k % 4]});
                    std::size_t nl = n, nh = h;
                    if (const auto c = host_lamp_cursor()) { // a lamp editor's cursor (set_host_lamp_cursor): one more, dimmer light
                        const std::size_t kl = std::min(nl, host_max_lamps - 1), kh = std::min(nh, host_max_lamp_heads - 1);
                        u.host_lamps[kl][0] = (*c)[0]; u.host_lamps[kl][1] = (*c)[1]; u.host_lamps[kl][2] = (*c)[2]; u.host_lamps[kl][3] = 0.5f * (*c)[3] * (*c)[3];
                        u.host_lamp_dirs[kl][0] = u.host_lamp_dirs[kl][1] = u.host_lamp_dirs[kl][2] = 0.f; u.host_lamp_dirs[kl][3] = -(1.f + (*c)[3]);
                        u.host_lamp_heads[kh][0] = (*c)[0]; u.host_lamp_heads[kh][1] = (*c)[1]; u.host_lamp_heads[kh][2] = (*c)[2]; u.host_lamp_heads[kh][3] = 1.f;
                        u.host_lamp_colours[kl / 4][kl % 4] = 0;
                        std::fill(std::begin(u.host_lamp_shapes[kl]), std::end(u.host_lamp_shapes[kl]), 0.f);
                        set_lamp_range(u, kl, 0.f);
                        u.host_head_colours[kh / 4][kh % 4] = 0;
                        nl = kl + 1; nh = kh + 1;
                    }
                    u.host_lamp_params[0] = static_cast<float>(nl);
                    u.host_lamp_params[3] = static_cast<float>(nh);
                }
                u.host_lamp_params[1] = static_cast<float>(l.street_lamps);
                u.host_lamp_params[2] = l.lamp_brightness;
                const bool lamps_lit = l.street_lamps == 2 || (u.host_sky[0] != 0.f && l.sky_median * l.sky_scale < 0.175f);
                if (u.host_lamp_params[0] > 0.f || u.host_lamp_params[3] > 0.f) {
                    build_lamp_grid(u, p.camera_position);
                    if (night_lit && l.light_bloom > 0.f) build_halo_bands(u, p);
                }
                if (draw_lamp_casters && (lamps_lit || (day_lamps && !night_lit)) && l.lamp_brightness > 0.f && u.host_lamp_params[0] > 0.f)
                    lamp_frame = fit_lamp_shadows(p.host_skater_bounds, u);
            }
            if (!ui_hues.empty() && ((l.neon_indicators && !p.ribbon_splines.empty()) || !p.neon_paths.empty())) {
                // ==== Neon Indicators ==== the glowing indicators nearest the camera as lights (map.frag host_neon_light): each location
                // ribbon's tube (Neon Indicators) and each neon path (FrameParams::neon_paths) with a light, host_neon_points_per points
                // along it, nearest first. Colour: the tube's (its texture's, the HUD colour swapped in; a path's own colour as it is),
                // squared: the lit result is the square root of the light, so the ground takes the tube's own colour (unsquared it came
                // out near white). A colour brighter to the eye than the retail one (lime, yellow, white against the blue) lights at
                // most 1.5 x as brightly: uncapped (2.8 x for lime) the pool round the camera clipped near white (the user's Lighting
                // folder, HUD glow Lime); at 1 x lime read olive. A location ribbon's light is dimmed only by TU3's FAR fade: one faded
                // out over the camera (its near fade, a sign-up you stand under) still lights the ground round you.
                struct NeonLight { float d2 = 0.f; float centre[3]{}; float points[host_neon_points_per][3]{}; float colour[3]{}; };
                std::vector<NeonLight> lights;
                const float* picked = neon_tint();
                const auto luminance = [](const std::array<float, 3>& c) { return 0.2126f * c[0] * c[0] + 0.7152f * c[1] * c[1] + 0.0722f * c[2] * c[2]; };
                const auto colour_of = [&](const std::array<float, 3>& retail, bool own, float strength, float (&out)[3]) {
                    const auto hue = !own && picked ? neon_recolour(retail, picked) : retail;
                    const float have = luminance(hue), limit = 1.5f * luminance(own ? neon_reference_hue : retail);
                    const float cap = have > limit && have > 0.f ? limit / have : 1.f;
                    for (int k = 0; k < 3; ++k) out[k] = hue[static_cast<std::size_t>(k)] * hue[static_cast<std::size_t>(k)] * cap * strength;
                };
                const auto texture_hue = [&](std::uint32_t texture) {
                    return texture < ui_hues.size() ? ui_hues[texture] : neon_reference_hue;
                };
                const auto place = [&](NeonLight& light) {
                    const float dx = light.centre[0] - p.camera_position.x, dy = light.centre[1] - p.camera_position.y, dz = light.centre[2] - p.camera_position.z;
                    light.d2 = dx * dx + dy * dy + dz * dz;
                };
                if (l.neon_indicators) {
                    const auto& m = p.view_projection;
                    const auto sat_div = [](float a, float b) { return b == 0.f ? (a > 0.f ? 1.f : 0.f) : std::clamp(a / b, 0.f, 1.f); };
                    for (const NeonTube& tube : neon_tube_list(p, ui_textures.size() - 1)) {
                        const SplineBlock& b = p.ribbon_splines[tube.block];
                        NeonLight light;
                        for (int r = 0; r < 3; ++r) light.centre[r] = b.mat_world[r][3];
                        const float z = m[3] * light.centre[0] + m[7] * light.centre[1] + m[11] * light.centre[2] + m[15] - m[14]; // ribbon_spline.vert z_clip
                        const float fade = 1.f - sat_div(z - b.clip_values[2], b.clip_values[3]);
                        if (!(fade > 0.f)) continue;
                        colour_of(texture_hue(tube.texture), false, neon_light_strength * fade / static_cast<float>(host_neon_points_per), light.colour);
                        for (std::size_t j = 0; j < host_neon_points_per; ++j) {
                            const float x = tube.first + (tube.last - tube.first) * (static_cast<float>(j) + 0.5f) / host_neon_points_per;
                            const auto q = neon_curve_point(b, x);
                            for (int r = 0; r < 3; ++r) light.points[j][r] = q[static_cast<std::size_t>(r)];
                        }
                        place(light);
                        lights.push_back(light);
                    }
                }
                for (const NeonPath& path : p.neon_paths) {
                    // the lit part of the path (a point with any fade), its points spread evenly along it, its mean fade as the strength
                    const auto& q = path.points;
                    if (!(path.light > 0.f) || q.size() < 2) continue;
                    std::size_t i0 = q.size(), i1 = 0;
                    for (std::size_t i = 0; i < q.size(); ++i) if (q[i].fade > 0.02f) { i0 = std::min(i0, i); i1 = i; }
                    if (i0 > i1) continue;
                    std::vector<float> run(1, 0.f);
                    for (std::size_t i = i0 + 1; i <= i1; ++i)
                        run.push_back(run.back() + std::hypot(q[i].position[0] - q[i - 1].position[0], q[i].position[1] - q[i - 1].position[1],
                                                              q[i].position[2] - q[i - 1].position[2]));
                    NeonLight light;
                    float fade_sum = 0.f;
                    for (std::size_t j = 0; j < host_neon_points_per; ++j) {
                        const float want = run.back() * (static_cast<float>(j) + 0.5f) / host_neon_points_per;
                        std::size_t s = 0;
                        while (s + 1 < run.size() && run[s + 1] < want) ++s;
                        const std::size_t a = i0 + s, c = std::min(a + 1, i1);
                        const float span = s + 1 < run.size() ? run[s + 1] - run[s] : 0.f;
                        const float t = span > 1e-6f ? std::clamp((want - run[s]) / span, 0.f, 1.f) : 0.f;
                        for (int r = 0; r < 3; ++r) {
                            light.points[j][r] = q[a].position[r] + (q[c].position[r] - q[a].position[r]) * t;
                            light.centre[r] += light.points[j][r] / host_neon_points_per;
                        }
                        fade_sum += q[a].fade + (q[c].fade - q[a].fade) * t;
                    }
                    const bool own = path.colour[3] > 0.f;
                    std::array<float, 3> hue = own ? std::array<float, 3>{path.colour[0], path.colour[1], path.colour[2]} : texture_hue(path.texture);
                    if (own) { const float top = std::max({hue[0], hue[1], hue[2], 1e-3f}); for (float& c : hue) c /= top; }
                    colour_of(hue, own, neon_light_strength * path.light * (fade_sum / host_neon_points_per) / static_cast<float>(host_neon_points_per),
                              light.colour);
                    place(light);
                    lights.push_back(light);
                }
                std::sort(lights.begin(), lights.end(), [](const NeonLight& a, const NeonLight& b) { return a.d2 < b.d2; });
                std::size_t count = 0;
                for (const NeonLight& light : lights) {
                    if (count >= host_max_neon) break;
                    float reach = 0.f;
                    for (std::size_t j = 0; j < host_neon_points_per; ++j) {
                        float* out = u.host_neon_points[count * host_neon_points_per + j];
                        for (int r = 0; r < 3; ++r) out[r] = light.points[j][r];
                        reach = std::max(reach, std::hypot(out[0] - light.centre[0], out[1] - light.centre[1], out[2] - light.centre[2]));
                    }
                    for (int r = 0; r < 3; ++r) { u.host_neon_arrows[count][r] = light.centre[r]; u.host_neon_colours[count][r] = light.colour[r]; }
                    u.host_neon_arrows[count][3] = reach + neon_light_range;
                    ++count;
                }
                u.host_neon_params[0] = static_cast<float>(count);
                u.host_neon_params[1] = neon_light_range;
                u.host_neon_params[2] = neon_light_soft;
            }
            if (reflect_capture && reflect_faces_done >= 6 && !reflect_bake) u.host_reflect[0] = 1.f; // every face drawn at least once (==== baked reflections ==== the bake's own scene keeps the game's cubes: one feature mask for the whole run)
            u.host_water_planes[0] = static_cast<float>(water_reflection_count);
            for (std::uint32_t i = 0; i < water_reflection_count; ++i)
                u.host_water_planes[i + 1] = water_reflections[i].height;
            u.host_reflect[3] = l.live_reflections && l.water.shader ? 1.f : 0.f; // the planar water block (Water Shader off: retail water)
            write_probe_uniform(u); // ==== baked reflections ====
            u.host_atmos[0] = static_cast<float>(l.fog);
            if (l.fog_look.custom()) {
                u.host_fog_look[0] = l.fog_look.density; u.host_fog_look[1] = l.fog_look.start; u.host_fog_look[2] = l.fog_look.brightness;
                u.host_fog_look[3] = 1.f;
                if (l.fog_look.tint > 0 && l.fog_look.tint < host_fog_tint_count) {
                    const auto& rgb = host_fog_tints[l.fog_look.tint].rgb;
                    u.host_fog_tint[0] = rgb[0]; u.host_fog_tint[1] = rgb[1]; u.host_fog_tint[2] = rgb[2]; u.host_fog_tint[3] = 1.f;
                } else std::fill(std::begin(u.host_fog_tint), std::end(u.host_fog_tint), 0.f);
            } else {
                std::fill(std::begin(u.host_fog_look), std::end(u.host_fog_look), 0.f);
                std::fill(std::begin(u.host_fog_tint), std::end(u.host_fog_tint), 0.f);
            }
            u.host_atmos[1] = l.skin_scatter;
            u.host_atmos[2] = l.light_bloom;
            u.host_atmos[3] = l.scene_refinements ? 1.f : 0.f;
            u.host_glow_params[2] = static_cast<float>(l.foliage_season);
            u.host_glow_params[3] = l.surface_detail ? 1.f : 0.f; // map.frag host_detail (host_atmos.w is Scene Refinements)
            std::copy(l.sun_temperature.begin(), l.sun_temperature.end(), u.host_sun_temperature);
            std::copy(l.lamp_temperature.begin(), l.lamp_temperature.end(), u.host_lamp_temperature);
            // Painted lamp bulbs glow as lit as the street lamps (map.frag host_lamp_strength: Off 0, On 1, Auto by the custom sky's
            // light level, 0 under the retail sky). Lamp Brightness 0 still glows, as the street lamps' heads do.
            painted_lamp_glow = 0.f;
            if (l.street_lamps == 2) painted_lamp_glow = 1.f;
            else if (l.street_lamps == 1 && u.host_sky[0] != 0.f) {
                const float level = std::clamp(u.host_light[2] * u.host_sky_sun[3] / 0.35f, 0.02f, 1.f);
                const float t = std::clamp((level - 0.25f) / 0.25f, 0.f, 1.f);
                painted_lamp_glow = 1.f - t * t * (3.f - 2.f * t);
            }
        }
        u.host_ocean[0] = ocean_level; u.host_ocean[1] = ocean_has_field ? 1.f : 0.f; u.host_ocean[2] = ocean_cell; // ==== the ocean ====
        const auto& water = host_lighting().water;
        u.host_ocean[3] = host_lighting().live_reflections && water.shader && water.ocean ? ocean_lift : 0.f; // map.vert lifts the sea to its waterline
        u.host_water[1] = water_reflection_extent.width; u.host_water[2] = water_reflection_extent.height; // the atlas tiles' used corner
        u.host_water[3] = host_performance_mode() ? 1u : 0u; // ==== performance mode ==== map.frag OFF_PROGRAMS
        // Water Shader off (HostLighting::Water::shader): no ocean or part; bit 128 keeps the water programs on their own cube maps
        u.host_water[0] = water.shader ? (water.ocean ? 1u : 0u) | (water.shore_foam ? 2u : 0u) | (water.caustics ? 4u : 0u) | (water.glitter ? 8u : 0u) |
                                         (water.whitecaps ? 16u : 0u) | (water.fine_waves ? 32u : 0u) | (water.crest_light ? 64u : 0u)
                                       : 128u;
        std::copy(ocean_field_box.begin(), ocean_field_box.end(), u.host_ocean_field);
        write_weather(p, u); // ==== weather ====
        frame_off = map_frame_off(u, p.glass_response); // ==== frame feature variants ====
        { // HOST measurement (SKATE3_FORCE_OFF=<hex mask>): these map.frag blocks compiled out whatever the frame says (changes the
          // picture: for costing a block, research/PERFORMANCE.md section 16)
            static const std::uint32_t forced = [] { char* v = nullptr; std::size_t n = 0; std::uint32_t m = 0;
                if (_dupenv_s(&v, &n, "SKATE3_FORCE_OFF") == 0 && v) m = static_cast<std::uint32_t>(std::strtoul(v, nullptr, 16)); std::free(v); return m; }();
            frame_off |= forced;
        }
        // ==== performance ==== (research/PERFORMANCE.md section 17) the alpha-tested pre-pass this frame: with the world's depth pre-pass
        // (draw_scene's conditions) and not in a skate.Park session (its static materials switch to their `skatepark` programs, which
        // map_depth.frag does not take). Bit 5: host_scene_refinements (map_depth.frag's distant leaves).
        alpha_prepass_frame = alpha_prepass_on && !(prepass_ab && ab_off) && depth_prepass_on && !host_performance_mode() && (frame_off & 262144u) == 0u &&
                              p.map_view == MapView::lit && !p.park_items.skatepark;
        if (u.host_atmos[3] > 0.f) u.flags[2] |= 32u;
        if (u.flags[3] && glow_mapped[frame]) std::memcpy(glow_mapped[frame], &painted_lamp_glow, sizeof painted_lamp_glow);
        std::memcpy(static_cast<std::uint8_t*>(shadow_uniform_mapped) + frame * shadow_uniform_stride, &u, sizeof u);
        return lamp_frame;
    }

    static LampShadowFrame fit_lamp_shadows(const std::array<float, 4>& skater, ShadowUniform& u) {
        LampShadowFrame fitted;
        const Vec3 centre{skater[0], skater[1], skater[2]};
        const float radius = skater[3];
        std::array<std::pair<float, std::uint32_t>, host_max_lamps> candidates;
        std::size_t count = 0;
        const auto lamp_count = static_cast<std::uint32_t>(u.host_lamp_params[0]);
        for (std::uint32_t i = 0; i < lamp_count; ++i) {
            const auto& lamp = u.host_lamps[i];
            const auto& dir = u.host_lamp_dirs[i];
            const Vec3 delta = centre - Vec3{lamp[0], lamp[1], lamp[2]};
            const float d2 = dot(delta, delta);
            if (d2 <= radius * radius || lamp[3] <= 0.f) continue;
            const bool spot = dir[3] > -0.5f;
            const Vec3 axis{dir[0], dir[1], dir[2]};
            const float size = spot ? length(axis) : -dir[3] - 1.f;
            const auto form = lamp_form(u, i);
            if (form == HostLampForm::tube || form == HostLampForm::softbox) continue; // no hard point-source shadow for area fills
            const float range = lamp_range(u, i, spot, size);
            if (d2 >= range * range) continue;
            const float x = d2 / (range * range);
            const float fade = 1.f - x * x;
            float cosine = spot ? dot(axis, delta) / (size * std::sqrt(d2)) : 1.f;
            if (form == HostLampForm::flood && cosine > 0.f) {
                const Vec3 unit_axis = axis * (1.f / size);
                const Vec3 up = std::abs(unit_axis.y) > .96f ? Vec3{0.f, 0.f, 1.f} : Vec3{0.f, 1.f, 0.f};
                const Vec3 right = normalize(cross(unit_axis, up));
                const float lateral = dot(right, delta) / std::sqrt(d2);
                const float off_axis = std::sqrt(std::max(0.f, 1.f - cosine * cosine - .79f * lateral * lateral));
                cosine = cosine / std::sqrt(cosine * cosine + off_axis * off_axis);
            }
            const bool physical = lamp_physical(u, i); // a custom map's Blender light (map.frag host_lamp_reach)
            const float edge = physical ? std::max(u.host_lamp_shapes[i][3], 0.01f) : form == HostLampForm::flood ? 0.58f : 0.35f;
            const float cone = spot ? std::clamp((cosine - dir[3]) / (edge * (1.f - dir[3])), 0.f, 1.f) : 1.f;
            const float falloff = physical ? 1.f / (d2 + size * size)
                                : spot ? 0.004f / (1.f + d2 / (625.f * size * size))
                                       : 1.f / (d2 + 16.f * size * size);
            const float score = lamp[3] * fade * fade * falloff * cone;
            if (score > 0.f) candidates[count++] = {score, i};
        }
        const auto tiles = std::min<std::size_t>(count, host_lamp_shadow_tiles);
        std::partial_sort(candidates.begin(), candidates.begin() + tiles, candidates.begin() + count, std::greater{});
        fitted.count = static_cast<std::uint32_t>(tiles);
        if (tiles == 0) return fitted;
        std::memcpy(u.host_skater_bounds, skater.data(), sizeof u.host_skater_bounds);
        for (std::size_t i = 0; i < tiles; ++i) {
            const auto index = candidates[i].second;
            const auto& lamp = u.host_lamps[index];
            const Vec3 eye{lamp[0], lamp[1], lamp[2]};
            const float distance = length(centre - eye);
            const Vec3 forward = (centre - eye) * (1.f / distance);
            const Vec3 up = std::abs(forward.y) < 0.98f ? Vec3{0.f, 1.f, 0.f} : Vec3{0.f, 0.f, 1.f};
            const float near_plane = std::max(0.05f, 0.75f * (distance - radius));
            const float fov = 2.f * std::asin(std::min(0.98f, radius / distance));
            Mat4 projection = perspective_reverse_z(fov, 1.f, near_plane);
            // The shared depth-only caster uses conventional LESS_OR_EQUAL depth.
            projection[10] = -1.f;
            projection[14] = -near_plane;
            fitted.transforms[i] = multiply(projection, look_to_rh(eye, forward, up));
            u.host_lamp_shadow_indices[i] = index + 1u;
            u.host_lamp_shadow_near[i] = near_plane;
            std::memcpy(u.host_lamp_shadow_transform[i], fitted.transforms[i].data(), sizeof u.host_lamp_shadow_transform[i]);
        }
        return fitted;
    }

    // One translated shadow program over one 512x512 tile of `target` at x.
    void shadow_post(VkCommandBuffer cb, VkDescriptorSet source, VkImageView target, std::int32_t x, std::uint32_t program,
                     const float scale_offset[4], const std::array<float, 4>& weights, const std::array<float, 4>& exp_bias = {}) {
        VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        attachment.imageView = target;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{x, 0}, {shadow_tile, shadow_tile}};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRendering(cb, &rendering);
        const VkViewport viewport{static_cast<float>(x), 0.f, static_cast<float>(shadow_tile), static_cast<float>(shadow_tile), 0.f, 1.f};
        const VkRect2D scissor{{x, 0}, {shadow_tile, shadow_tile}};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_post_pipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_post_layout, 0, 1, &source, 0, nullptr);
        ShadowPostPush push{};
        std::memcpy(push.uv_scale_offset, scale_offset, sizeof push.uv_scale_offset);
        std::memcpy(push.blur_weights, weights.data(), sizeof push.blur_weights);
        std::memcpy(push.exp_bias, exp_bias.data(), sizeof push.exp_bias);
        push.program = program;
        vkCmdPushConstants(cb, shadow_post_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRendering(cb);
    }

    // 827F82F8: three cascade tiles, then the 5-tap (cascade 0) / 3-tap (cascade 1)
    // separable blurs through the 512x512 tile, and cascade 2's format conversion
    // (never blurred). `casters(cb, tile)` draws the shadow casters for one tile. Park worlds (research/SHADOWS.md 9): the loop's
    // iteration 0 first draws the far set (`far_casters(cb, tile)`, two tiles) into the same atlas and blurs it with the
    // shadow_*blur_exp_* programs into shadowAtlasExponential; iteration 1 is the near set.
    // Both reflected views use the same single-sampled, mirrored world pipeline.
    // The pass number in camera_position.w disables reflection sampling during capture.
    void record_reflection(VkCommandBuffer cb, const FrameParams& p, const WaterReflectionPass* water = nullptr,
                           std::uint32_t water_index = 0) {
        const bool planar = water != nullptr;
        const VkExtent2D capture_size = planar ? water_reflection_extent : VkExtent2D{reflect_size, reflect_size};
        const VkImage capture_depth_image = planar ? water_reflection_depth : reflect_depth_image;
        const auto shader = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        const auto attach = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        const auto copied = VK_PIPELINE_STAGE_2_COPY_BIT;
        const auto read = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        const auto written = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        constexpr auto colour_aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        const VkImageSubresourceRange face{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, reflect_face, 1};
        const auto layout_change = [&](VkPipelineStageFlags2 ss, VkAccessFlags2 sa, VkImageLayout ol, VkPipelineStageFlags2 ds, VkAccessFlags2 da, VkImageLayout nl) {
            VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
            b.srcStageMask = ss, b.srcAccessMask = sa, b.dstStageMask = ds, b.dstAccessMask = da;
            b.oldLayout = ol, b.newLayout = nl;
            b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            b.image = reflect_image;
            b.subresourceRange = face;
            VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
            dep.imageMemoryBarrierCount = 1;
            dep.pImageMemoryBarriers = &b;
            vkCmdPipelineBarrier2(cb, &dep);
        };
        if (planar)
            image_barrier(cb, water_reflection_target, colour_aspect, copied, VK_ACCESS_2_TRANSFER_READ_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, attach, written, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        else
            layout_change(shader, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, attach, written, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        image_barrier(cb, capture_depth_image, VK_IMAGE_ASPECT_DEPTH_BIT,
                      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        colour.imageView = planar ? water_reflection_target_view : reflect_face_views[reflect_face];
        colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colour.clearValue.color = {{p.clear_colour[0], p.clear_colour[1], p.clear_colour[2], 1.f}};
        if (p.map_view == MapView::distance) colour.clearValue.color = {{0.f, 0.f, 0.f, 1.f}}; // ==== baked reflections ==== nothing there: the sky
        VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        depth.imageView = planar ? water_reflection_depth_view : reflect_depth_view;
        depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.clearValue.depthStencil = {0.f, 0};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, capture_size};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &colour;
        rendering.pDepthAttachment = &depth;
        vkCmdBeginRendering(cb, &rendering);
        const VkViewport viewport{0.f, 0.f, static_cast<float>(capture_size.width), static_cast<float>(capture_size.height), 0.f, 1.f};
        const VkRect2D scissor{{0, 0}, capture_size};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        PushConstants push{};
        const auto& matrix = planar ? water->matrix : reflect_view_projection;
        const Vec3 eye = planar ? water->eye : p.camera_position;
        std::memcpy(push.view_projection, matrix.data(), sizeof push.view_projection);
        push.camera_position[0] = eye.x;
        push.camera_position[1] = eye.y;
        push.camera_position[2] = eye.z;
        push.camera_position[3] = planar ? 2.f + static_cast<float>(water_index) : 1.f;
        push.mode[0] = static_cast<std::uint32_t>(p.map_view);
        push.mode[1] = static_cast<std::uint32_t>(p.wire);
        push.mode[2] = p.picked_triangle;
        push.mode[3] = static_cast<std::uint32_t>(p.filter);
        push.extra[0] = planar ? capture_size.width : (reflect_size * 16u + 4u) / 9u;
        push.extra[1] = std::bit_cast<std::uint32_t>(p.exposure);
        push.extra[2] = std::bit_cast<std::uint32_t>(p.world_exposure * p.user_exposure);
        push.extra[3] = p.glass_response ? 1u : 0u;
        const VkDeviceSize zero = 0;
        bind_map_pipeline(cb, reflect_pipeline);
        vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
        vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
        const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &frame_offset);
        vkCmdPushConstants(cb, map_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        const auto& ranges = planar ? water->visible.ranges : reflect_visible.ranges;
        const std::size_t first = planar ? water_indirect_stride * (water_index + 1) : 0;
        const VkDeviceSize stride = sizeof(VkDrawIndexedIndirectCommand);
        for (std::size_t r = 0; r < ranges.size();) {
            std::size_t end = r + 1;
            while (end < ranges.size() && ranges[end].cull_back == ranges[r].cull_back) ++end;
            vkCmdSetCullMode(cb, ranges[r].cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
            if (multi_draw_indirect)
                vkCmdDrawIndexedIndirect(cb, reflect_indirect[frame].buffer, (first + r) * stride, static_cast<std::uint32_t>(end - r), static_cast<std::uint32_t>(stride));
            else
                for (std::size_t k = r; k < end; ++k) vkCmdDrawIndexedIndirect(cb, reflect_indirect[frame].buffer, (first + k) * stride, 1, static_cast<std::uint32_t>(stride));
            r = end;
        }
        vkCmdEndRendering(cb);
        if (!planar) {
            layout_change(attach, written, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, shader, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            return;
        }
        image_barrier(cb, water_reflection_target, colour_aspect, attach, written, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      copied, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        image_barrier(cb, water_reflection, colour_aspect, shader, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      copied, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy region{};
        region.srcSubresource = region.dstSubresource = {colour_aspect, 0, 0, 1};
        region.dstOffset.x = static_cast<std::int32_t>(water_index * water_reflection_capacity.width); // the tiles are the capacity wide
        region.extent = {capture_size.width, capture_size.height, 1};
        vkCmdCopyImage(cb, water_reflection_target, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                       water_reflection, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
        image_barrier(cb, water_reflection, colour_aspect, copied, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      shader, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    template <class Casters, class FarCasters>
    void record_shadow_passes(VkCommandBuffer cb, const FrameParams& p, Casters&& casters, FarCasters&& far_casters) {
        // ==== performance mode ==== no shadows: the atlases are cleared once and then left as they are (in their read layouts);
        // nothing reads them meanwhile (map.frag's receivers test flags.x, the characters are on the plain path too)
        const bool idle = host_performance_mode() && !p.shadows.enabled && !park_shadow.draw;
        if (idle && shadow_atlases_idle) return;
        shadow_atlases_idle = idle;
        const VkPipelineStageFlags2 fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        const VkPipelineStageFlags2 out = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        const VkAccessFlags2 colour_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
        const VkAccessFlags2 read = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        const float atlas_w = static_cast<float>(shadow_atlas_width), size = static_cast<float>(shadow_tile);
        image_barrier(cb, shadow_exp, VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, out, colour_access,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (park_shadow.draw) {
            // 827F82F8 v262 = 1: tiles 0 / 1 of the atlas (+28) with the far cascades' casters, then per tile the horizontal pass
            // (technique a1[41 + i]: 0xF279726B / 0x44A821D9 = shadow_hblur_exp_5PS / _3PS, PS 83084BE4 / 83084BEC) into the 512 x 512
            // tile (+40) and the vertical pass (a1[43 + i]: 0x72BD0AB1 / 0xEB398EE3 = shadow_vblur_exp_5PS / _3PS, 83084BE8 / 83084BF0)
            // into +128 at x = 512 i, with the S+204 / S+208 weights (param 0x74A3A0C9) and g_CSMExpBias.
            record_shadow_atlas(cb, park_shadow.fit.caster_view_projection.data(), 2, far_casters);
            for (std::uint32_t i = 0; i < 2; ++i) {
                const auto& weights = i ? park_shadow.fit.weights_3 : park_shadow.fit.weights_5;
                image_barrier(cb, shadow_tile_image, VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, out, colour_access,
                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                const float horizontal[4]{1.f / atlas_w, 1.f / size, static_cast<float>(i) / 3.f, 0.f};
                shadow_post(cb, shadow_post_sets[0], shadow_tile_view, 0, 5 + i * 2, horizontal, weights, park_shadow.exp_bias);
                image_barrier(cb, shadow_tile_image, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                              fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                const float vertical[4]{1.f / size, 1.f / size, -static_cast<float>(i), 0.f};
                shadow_post(cb, shadow_post_sets[1], shadow_exp_view, static_cast<std::int32_t>(i * shadow_tile), 6 + i * 2, vertical,
                            weights, park_shadow.exp_bias);
            }
        } else {
            // Off (open worlds; TU3 frees +128 when S+0 leaves 1): cleared, read by no receiver whose term it changes (g_CSMExpBias 0).
            VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            attachment.imageView = shadow_exp_view;
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
            attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo clear{VK_STRUCTURE_TYPE_RENDERING_INFO};
            clear.renderArea = {{0, 0}, {2 * shadow_tile, shadow_tile}};
            clear.layerCount = 1;
            clear.colorAttachmentCount = 1;
            clear.pColorAttachments = &attachment;
            vkCmdBeginRendering(cb, &clear);
            vkCmdEndRendering(cb);
        }
        if (park_shadow.draw && park_shadow_dump.buffer && ++park_shadow_drawn == world_shadow_dump_at) {
            const VkPipelineStageFlags2 copy = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            image_barrier(cb, shadow_exp, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageExtent = {2 * shadow_tile, shadow_tile, 1};
            vkCmdCopyImageToBuffer(cb, shadow_exp, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, park_shadow_dump.buffer, 1, &region);
            image_barrier(cb, shadow_exp, VK_IMAGE_ASPECT_COLOR_BIT, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            park_shadow_dump_slot = static_cast<int>(frame);
            std::cout << "PARK_SHADOW dump rows";
            for (const auto& r : park_shadow.fit.row0) std::cout << ' ' << r[0] << ',' << r[1] << ',' << r[2] << ',' << r[3];
            for (const auto& r : {park_shadow.fit.row1, park_shadow.fit.row2}) std::cout << ' ' << r[0] << ',' << r[1] << ',' << r[2] << ',' << r[3];
            std::cout << '\n';
        } else
            image_barrier(cb, shadow_exp, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

        record_shadow_atlas(cb, p.shadows.caster_view_projection.data(), p.shadows.enabled ? 3u : 0u, casters);
        image_barrier(cb, shadow_blurred, VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, out, colour_access,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        for (std::uint32_t i = 0; i < 2; ++i) {
            const auto& weights = i ? p.shadows.weights_3 : p.shadows.weights_5;
            image_barrier(cb, shadow_tile_image, VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, out, colour_access,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            const float horizontal[4]{1.f / atlas_w, 1.f / size, static_cast<float>(i) / 3.f, 0.f};
            shadow_post(cb, shadow_post_sets[0], shadow_tile_view, 0, i * 2, horizontal, weights);
            image_barrier(cb, shadow_tile_image, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            const float vertical[4]{1.f / size, 1.f / size, -static_cast<float>(i), 0.f};
            shadow_post(cb, shadow_post_sets[1], shadow_blurred_view, static_cast<std::int32_t>(i * shadow_tile), i * 2 + 1, vertical, weights);
        }
        const float convert[4]{1.f / atlas_w, 1.f / size, 0.f, 0.f};
        shadow_post(cb, shadow_post_sets[0], shadow_blurred_view, static_cast<std::int32_t>(2 * shadow_tile), 4, convert, {});
        image_barrier(cb, shadow_blurred, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // The 1536 x 512 depth atlas (+28) with `count` cascade tiles (each cleared by the default clear 82A7BDE8: depth 1.0, stencil 0;
    // the far cascades' mode-1 clear to the depth of height S+240 is 1.0 too, S+240 being their near plane), then the HOST alias pass.
    template <class Draw> void record_shadow_atlas(VkCommandBuffer cb, const Mat4* tiles, std::uint32_t count, Draw&& draw) {
        constexpr VkImageAspectFlags depth_aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        const VkPipelineStageFlags2 ds_stages = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        const VkAccessFlags2 ds_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        const VkPipelineStageFlags2 fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        const VkPipelineStageFlags2 out = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        const VkAccessFlags2 colour_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT;
        const VkAccessFlags2 read = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        image_barrier(cb, shadow_ds, depth_aspect, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, ds_stages, ds_access,
                      VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ds{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        ds.imageView = shadow_ds_view;
        ds.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ds.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ds.clearValue.depthStencil = {1.f, 0}; // 82A7BDE8 default clear: depth 1.0, stencil 0
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {shadow_atlas_width, shadow_tile}};
        rendering.layerCount = 1;
        rendering.pDepthAttachment = &ds;
        rendering.pStencilAttachment = &ds;
        vkCmdBeginRendering(cb, &rendering);
        for (std::uint32_t i = 0; i < count; ++i) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_caster_pipeline);
            const VkViewport viewport{static_cast<float>(i * shadow_tile), 0.f, static_cast<float>(shadow_tile),
                                      static_cast<float>(shadow_tile), 0.f, 1.f};
            const VkRect2D scissor{{static_cast<std::int32_t>(i * shadow_tile), 0}, {shadow_tile, shadow_tile}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            PushConstants push{};
            std::memcpy(push.view_projection, tiles[i].data(), sizeof push.view_projection);
            vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            draw(cb, i);
        }
        vkCmdEndRendering(cb);
        image_barrier(cb, shadow_ds, depth_aspect, ds_stages, ds_access, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                      fs, read, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);

        // HOST alias pass: the D24S8 surface as the 8888 view the blur ucode reads.
        image_barrier(cb, shadow_raw, VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, out, colour_access,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        {
            VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            attachment.imageView = shadow_raw_view;
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo alias{VK_STRUCTURE_TYPE_RENDERING_INFO};
            alias.renderArea = {{0, 0}, {shadow_atlas_width, shadow_tile}};
            alias.layerCount = 1;
            alias.colorAttachmentCount = 1;
            alias.pColorAttachments = &attachment;
            vkCmdBeginRendering(cb, &alias);
            const VkViewport viewport{0.f, 0.f, static_cast<float>(shadow_atlas_width), static_cast<float>(shadow_tile), 0.f, 1.f};
            const VkRect2D scissor{{0, 0}, {shadow_atlas_width, shadow_tile}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_alias_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_alias_layout, 0, 1, &shadow_alias_set, 0, nullptr);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        }
        image_barrier(cb, shadow_raw, VK_IMAGE_ASPECT_COLOR_BIT, out, colour_access, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      fs, read, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // The park far set's fit for this frame (research/SHADOWS.md 9): 827FBDC8 / 827FC4D0 with S+0 = 1. The highest top scanned by
    // 827FC4D0 covers every renderable entity of the shadow view: here the far caster blocks, the casting props and the host's
    // characters (HOST: block / vertex AABBs for TU3's entity AABBs).
    void fit_park_shadow_frame(const ParkShadowParams& w) {
        if (park_shadow_dump_slot == static_cast<int>(frame)) { // this slot's fence has completed: the copy is in the buffer
            park_shadow_dump_slot = -1;
            void* mapped = nullptr;
            check(vkMapMemory(device, park_shadow_dump.memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory(park shadow dump)");
            const std::size_t texels = std::size_t{2 * shadow_tile} * shadow_tile;
            std::vector<std::uint8_t> rgba(texels * 4);
            for (std::size_t i = 0; i < texels; ++i) {
                std::uint16_t x = 0;
                std::memcpy(&x, static_cast<const std::uint8_t*>(mapped) + 4 * i, 2);
                const auto grey = static_cast<std::uint8_t>(std::clamp(1.f - x / 65535.f, 0.f, 1.f) * 255.f + 0.5f);
                rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = grey;
                rgba[4 * i + 3] = 255;
            }
            vkUnmapMemory(device, park_shadow_dump.memory);
            write_png_rgba(park_shadow_dump_path, rgba, 2 * shadow_tile, shadow_tile);
            std::cout << "PARK_SHADOW dump " << park_shadow_dump_path << '\n';
        }
        park_shadow.park = w.park;
        park_shadow.draw = w.park && w.draw && map_set && (w.sun.x != 0.f || w.sun.y != 0.f || w.sun.z != 0.f);
        // S+224 / S+256..S+288: csm_park_edit + the world collection in a park world, else the S+0 != 1 values (cascade_shadowmap
        // authors no g_CSMExpBias: Attrib's null 0.0; 827FFFB0 82800D60.. stores (0.2, 0.2, 0.2, 1) into the three colours).
        const ParkShadowSettings open_world{.exp_bias = {0.f, 0.f, 0.f, 0.f}};
        const ParkShadowSettings& s = w.park ? w.settings : open_world;
        park_shadow.exp_bias = s.exp_bias;
        park_shadow.colours[0] = s.dynamic_colour;
        park_shadow.colours[1] = s.exponential_colour;
        park_shadow.colours[2] = s.self_colour;
        if (!park_shadow.draw) { park_shadow.fit = {}; return; }
        const float top = std::max({w.character_top, prop_top, park_shadow_top});
        park_shadow.fit = fit_park_shadows(w.settings, w.centre_mask, w.sun, w.camera_row2, w.camera_position, top);
        if (++park_shadow_fits == 120) {
            std::size_t triangles = 0, props = 0;
            for (const auto& r : park_shadow_runs) triangles += r.count / 3;
            for (const auto& r : prop_shadow_runs) props += r.count / 3;
            std::size_t alpha_tested = 0; // the runs drawn with the alpha-tested `shadow` pass (research/SHADOWS.md 10)
            for (const auto* runs : {&park_shadow_runs, &prop_shadow_runs}) for (const auto& r : *runs) if (!r.cull_back) alpha_tested += r.count / 3;
            std::cout << "PARK_SHADOW far set 2 x 512 (half extents " << w.settings.half_extent[0] << ", " << w.settings.half_extent[1]
                      << ") casters " << triangles << " merged park triangles (" << park_shadow_runs.size() << " draws) + " << props
                      << " dynamic prop / live park triangles (" << prop_shadow_runs.size() << " draws), " << alpha_tested
                      << " alpha-tested (" << (shadow_alpha_solid() ? "solid, SKATE3_SHADOW_ALPHA_SOLID" : "*_shadowPS, alpha >= 0.12")
                      << "), height " << park_shadow.fit.depth_near << ".." << park_shadow.fit.depth_far << " (top " << top << "), exp_bias "
                      << s.exp_bias[0] << ',' << s.exp_bias[1] << ',' << s.exp_bias[2] << " [RECOVERED 827FBDC8 / 827FC4D0 S+0 = 1]\n";
        }
    }

    // WorldShadowView 827FCC60 (fit, cull, depth range) for this frame (research/SHADOWS.md 8). The rows reach the receivers
    // through write_shadow_uniform; the visible blocks become the caster draw ranges of record_world_shadow_pass.
    void fit_world_shadow_frame(const WorldShadowParams& w) {
        if (world_shadow_dump_slot == static_cast<int>(frame)) { // this slot's fence has completed: the copy is in the buffer
            world_shadow_dump_slot = -1;
            void* mapped = nullptr;
            check(vkMapMemory(device, world_shadow_dump.memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory(world shadow dump)");
            std::vector<std::uint8_t> rgba(std::size_t{shadow_tile} * shadow_tile * 4);
            for (std::size_t i = 0; i < std::size_t{shadow_tile} * shadow_tile; ++i) {
                std::uint32_t raw = 0;
                std::memcpy(&raw, static_cast<const std::uint8_t*>(mapped) + 4 * i, 4);
                const float depth = shadow_ds_format == VK_FORMAT_D24_UNORM_S8_UINT ? static_cast<float>(raw & 0xffffffu) / 16777215.f
                                                                                   : std::bit_cast<float>(raw);
                const auto grey = static_cast<std::uint8_t>(std::clamp(1.f - depth, 0.f, 1.f) * 255.f + 0.5f);
                rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = grey;
                rgba[4 * i + 3] = 255;
            }
            vkUnmapMemory(device, world_shadow_dump.memory);
            write_png_rgba(world_shadow_dump_path, rgba, shadow_tile, shadow_tile);
            std::cout << "WORLD_SHADOW dump " << world_shadow_dump_path << '\n';
        }
        world_shadow.pass = w.pass && map_set && (w.sun.x != 0.f || w.sun.y != 0.f || w.sun.z != 0.f);
        world_shadow.draw = false;
        world_shadow.rows = {};
        world_shadow.runs.clear();
        if (!world_shadow.pass) return;
        // ==== proxy world ==== only the drawn sets' blocks cast (the WorldPresentation entities of the registered collections)
        const std::vector<WorldShadowBlock>& casters = map_residency_on ? world_shadow_resident : world_shadow_blocks;
        const auto fit = fit_world_shadow(w.settings, w.sun, w.camera_row2, w.camera_position, casters);
        world_shadow.rows = fit.rows;
        world_shadow.caster = fit.caster_view_projection;
        for (const std::uint32_t i : fit.visible) {
            const auto& b = casters[i];
            if (!world_shadow.runs.empty() && world_shadow.runs.back().first + world_shadow.runs.back().count == b.first)
                world_shadow.runs.back().count += b.count;
            else world_shadow.runs.push_back({b.first, b.count, true});
        }
        world_shadow.draw = w.draw && !world_shadow.runs.empty() && map_vertices.count;
        if (++world_shadow_fits == 120) {
            std::size_t triangles = 0;
            for (const auto& r : world_shadow.runs) triangles += r.count / 3;
            std::cout << "WORLD_SHADOW 512x512 half_extent " << w.settings.half_extent << " blocks " << world_shadow_blocks.size()
                      << " visible " << fit.visible.size() << " (" << world_shadow.runs.size() << " draws, " << triangles
                      << " triangles) height " << fit.depth_near << ".." << fit.depth_far << (world_shadow.draw ? " drawn" : " cleared only")
                      << " [827FCC60 fit/cull, 827FD170 casters; HOST: 256-triangle caster blocks]\n";
        }
    }

    // 827F82F8 827F92CC..827F9470 (RECOVERED): viewport and scissor 0, 0, 512, 512 (z 0..1); the +36 target begun without its
    // own clear (827E8C48(rt, 0)); XBox2GraphicsMan::Clear in mode 0, i.e. the device's default clear 82A7BDE8 (depth 1.0,
    // stencil 0: the depth of world height S+240 computed just before goes to an argument that mode ignores); camera 10 = identity
    // view and this matrix; WorldShadowView vt+16 827FD170 while drawing; Resolve(depth). Recorded every frame so the image keeps
    // a valid layout; with the pass off it stays cleared (every shadowWorld tap lit).
    void record_lamp_shadow_pass(VkCommandBuffer cb, const LampShadowFrame& lamps, std::int32_t board_base) {
        constexpr auto aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        constexpr auto read_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
        constexpr auto draw_layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        constexpr auto fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        constexpr auto read = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        if (!lamps.count) {
            if (!lamp_shadow_ready) {
                image_barrier(cb, lamp_shadow_ds, aspect, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, fs, read, read_layout);
                lamp_shadow_ready = true;
            }
            return;
        }
        constexpr auto tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto write = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        image_barrier(cb, lamp_shadow_ds, aspect, fs, lamp_shadow_ready ? read : 0,
                      lamp_shadow_ready ? read_layout : VK_IMAGE_LAYOUT_UNDEFINED, tests, write, draw_layout);
        lamp_shadow_ready = true;
        VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        depth.imageView = lamp_shadow_ds_view;
        depth.imageLayout = draw_layout;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        depth.clearValue.depthStencil = {1.f, 0};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {lamps.count * shadow_tile, shadow_tile}};
        rendering.layerCount = 1;
        rendering.pDepthAttachment = &depth;
        rendering.pStencilAttachment = &depth;
        const VkPipeline pipeline = shadow_alpha_caster_pipeline();
        vkCmdBeginRendering(cb, &rendering);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
        const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &frame_offset);
        const VkDeviceSize origin = 0;
        vkCmdBindVertexBuffers(cb, 0, 1, &board_vertices[frame].buffer, &origin);
        vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
        for (std::uint32_t tile = 0; tile < lamps.count; ++tile) {
            const auto x = static_cast<std::int32_t>(tile * shadow_tile);
            const VkViewport viewport{static_cast<float>(x), 0.f, static_cast<float>(shadow_tile), static_cast<float>(shadow_tile), 0.f, 1.f};
            const VkRect2D scissor{{x, 0}, {shadow_tile, shadow_tile}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            PushConstants push{};
            push.mode[0] = 1; // shadow_caster_alpha.frag: use the skater material's coverage
            std::memcpy(push.view_projection, lamps.transforms[tile].data(), sizeof push.view_projection);
            vkCmdPushConstants(cb, map_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            for (const IndexRun& run : player_shadow_runs)
                vkCmdDrawIndexed(cb, run.count, 1, run.first, board_base, 0);
        }
        vkCmdEndRendering(cb);
        image_barrier(cb, lamp_shadow_ds, aspect, tests, write, draw_layout, fs, read, read_layout);
    }

    void record_world_shadow_pass(VkCommandBuffer cb) {
        static const bool reuse = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_WORLD_SHADOW_REUSE") == 0 && v && *v == '0'; std::free(v); return !off; }();
        const auto same_runs = [this] {
            const auto& a = world_shadow_kept.runs;
            const auto& b = world_shadow.runs;
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (a[i].first != b[i].first || a[i].count != b[i].count || a[i].cull_back != b[i].cull_back) return false;
            return true;
        };
        auto& kept = world_shadow_kept;
        if (world_shadow_recorded + world_shadow_reused == 1999)
            std::printf("WORLD_SHADOW reuse: %llu of the first 1999 passes kept the map (SKATE3_WORLD_SHADOW_REUSE=0 draws every one)\n",
                        static_cast<unsigned long long>(world_shadow_reused));
        if (reuse && world_shadow_dump_path.empty() && kept.valid && kept.draw == world_shadow.draw && kept.geometry == map_geometry_generation &&
            kept.pipeline == world_shadow_caster_pipeline && kept.image == world_shadow_ds &&
            (!world_shadow.draw || (std::memcmp(kept.caster.data(), world_shadow.caster.data(), sizeof(float) * 16) == 0 && same_runs()))) {
            ++world_shadow_reused; // the image holds these depths, in DEPTH_STENCIL_READ_ONLY_OPTIMAL since that pass
            return;
        }
        kept.valid = true;
        kept.draw = world_shadow.draw;
        kept.caster = world_shadow.caster;
        kept.runs = world_shadow.runs;
        kept.geometry = map_geometry_generation;
        kept.pipeline = world_shadow_caster_pipeline;
        kept.image = world_shadow_ds;
        ++world_shadow_recorded;
        constexpr VkImageAspectFlags depth_aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        const VkPipelineStageFlags2 ds_stages = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        const VkAccessFlags2 ds_access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        const VkPipelineStageFlags2 fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        image_barrier(cb, world_shadow_ds, depth_aspect, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, ds_stages, ds_access,
                      VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ds{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        ds.imageView = world_shadow_ds_view;
        ds.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ds.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ds.clearValue.depthStencil = {1.f, 0};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {shadow_tile, shadow_tile}};
        rendering.layerCount = 1;
        rendering.pDepthAttachment = &ds;
        rendering.pStencilAttachment = &ds;
        vkCmdBeginRendering(cb, &rendering);
        if (world_shadow.draw) {
            const VkViewport viewport{0.f, 0.f, static_cast<float>(shadow_tile), static_cast<float>(shadow_tile), 0.f, 1.f};
            const VkRect2D scissor{{0, 0}, {shadow_tile, shadow_tile}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, world_shadow_caster_pipeline);
            PushConstants push{};
            std::memcpy(push.view_projection, world_shadow.caster.data(), sizeof push.view_projection);
            vkCmdPushConstants(cb, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &origin);
            vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            for (const CullRun& run : world_shadow.runs) vkCmdDrawIndexed(cb, run.count, 1, run.first, 0, 0);
        }
        vkCmdEndRendering(cb);
        if (world_shadow.draw && world_shadow_dump.buffer && ++world_shadow_drawn == world_shadow_dump_at) {
            const VkPipelineStageFlags2 copy = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            image_barrier(cb, world_shadow_ds, depth_aspect, ds_stages, ds_access, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                          copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 0, 1};
            region.imageExtent = {shadow_tile, shadow_tile, 1};
            vkCmdCopyImageToBuffer(cb, world_shadow_ds, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, world_shadow_dump.buffer, 1, &region);
            image_barrier(cb, world_shadow_ds, depth_aspect, copy, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
            world_shadow_dump_slot = static_cast<int>(frame);
            std::cout << "WORLD_SHADOW dump rows";
            for (const auto& r : world_shadow.rows) std::cout << ' ' << r[0] << ',' << r[1] << ',' << r[2] << ',' << r[3];
            std::cout << '\n';
            return;
        }
        image_barrier(cb, world_shadow_ds, depth_aspect, ds_stages, ds_access, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL,
                      fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    }


    void create_bloom_pipeline(){
        VkDescriptorSetLayoutBinding bindings[3]={{0,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},{1,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr},{2,VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,1,VK_SHADER_STAGE_FRAGMENT_BIT,nullptr}};
        VkDescriptorSetLayoutCreateInfo set{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};set.bindingCount=3;set.pBindings=bindings;check(vkCreateDescriptorSetLayout(device,&set,nullptr,&bloom_set_layout),"bloom set layout");
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,27};VkDescriptorPoolCreateInfo pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};pool.maxSets=9;pool.poolSizeCount=1;pool.pPoolSizes=&size;check(vkCreateDescriptorPool(device,&pool,nullptr,&bloom_pool),"bloom pool");
        const std::array<VkDescriptorSetLayout,6> layouts{bloom_set_layout,bloom_set_layout,bloom_set_layout,bloom_set_layout,bloom_set_layout,bloom_set_layout};
        VkDescriptorSetAllocateInfo alloc{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};alloc.descriptorPool=bloom_pool;alloc.descriptorSetCount=6;alloc.pSetLayouts=layouts.data();check(vkAllocateDescriptorSets(device,&alloc,bloom_sets.data()),"bloom sets");
        alloc.descriptorSetCount=static_cast<std::uint32_t>(paint_bloom_sets.size());
        check(vkAllocateDescriptorSets(device,&alloc,paint_bloom_sets.data()),"paint bloom sets");
        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT,0,80};VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};layout_info.setLayoutCount=1;layout_info.pSetLayouts=&bloom_set_layout;layout_info.pushConstantRangeCount=1;layout_info.pPushConstantRanges=&push;check(vkCreatePipelineLayout(device,&layout_info,nullptr,&bloom_layout),"bloom layout");
        bloom_pipeline=make_shadow_fullscreen(bloom_frag_spv,bloom_layout,render_format);
        paint_bloom_pipeline=make_shadow_fullscreen(bloom_frag_spv,bloom_layout,render_format,true);
        scale_in_place_pipeline=make_shadow_fullscreen(bloom_frag_spv,bloom_layout,render_format,false,false,true);
    }

    void bloom_pass(VkCommandBuffer cb, VkDescriptorSet source, VkImage target, VkImageView view,
                    Extent size, const std::array<float,20>& data, bool additive = false) {
        constexpr auto colour = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        constexpr auto fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        constexpr auto aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        image_barrier(cb,target,aspect,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                      VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                      additive ? VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,colour,
                      VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | (additive ? VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT : 0u),
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        attachment.imageView = view;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = additive ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
        info.renderArea = {{0,0},{size.width,size.height}};
        info.layerCount = info.colorAttachmentCount = 1;
        info.pColorAttachments = &attachment;
        vkCmdBeginRendering(cb,&info);
        const VkViewport viewport{0.f,0.f,float(size.width),float(size.height),0.f,1.f};
        const VkRect2D scissor{{0,0},{size.width,size.height}};
        vkCmdSetViewport(cb,0,1,&viewport);
        vkCmdSetScissor(cb,0,1,&scissor);
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,additive ? paint_bloom_pipeline : bloom_pipeline);
        vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&source,0,nullptr);
        vkCmdPushConstants(cb,bloom_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof data,data.data());
        vkCmdDraw(cb,3,1,0,0);
        vkCmdEndRendering(cb);
        if (!additive)
            image_barrier(cb,target,aspect,colour,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    // composite = false (set 286, park worlds): stop at the bloom result bloom_images[0] (f_bloom_texture of postfx_visualfxPS) and
    // leave colour_image in SHADER_READ_ONLY_OPTIMAL for record_park_postfx; the fast uber (stage 5) is not run.
    // ==== performance mode ==== the fast uber with nothing but its scale (no bloom, grade or Killed It): colour_image x 1.41 in
    // place (bloom.frag stage 7, blended target + target x 0.41; the 8-bit target clamps as the composite does), instead of the
    // composite into blur_images[0] and the copy back, two full-size reads and writes. colour_image stays in
    // COLOR_ATTACHMENT_OPTIMAL, as after the copy.
    void record_scale_in_place(VkCommandBuffer cb){
        const auto colour=VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,fs=VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        const auto aspect=VK_IMAGE_ASPECT_COLOR_BIT;
        const auto rw=VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
        image_barrier(cb,colour_image,aspect,colour,rw,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,colour,rw,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        // the set bound (bloom_sets[1]: the chain's images and the LUT, none read by stage 7) in a readable layout
        image_barrier(cb,bloom_images[0],aspect,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT,
                      VK_IMAGE_LAYOUT_UNDEFINED,fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        attachment.imageView=colour_view;
        attachment.imageLayout=VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp=VK_ATTACHMENT_LOAD_OP_LOAD;
        attachment.storeOp=VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
        info.renderArea={{0,0},{render_size.width,render_size.height}};
        info.layerCount=info.colorAttachmentCount=1;
        info.pColorAttachments=&attachment;
        vkCmdBeginRendering(cb,&info);
        const VkViewport viewport{0.f,0.f,float(render_size.width),float(render_size.height),0.f,1.f};
        const VkRect2D scissor{{0,0},{render_size.width,render_size.height}};
        vkCmdSetViewport(cb,0,1,&viewport);
        vkCmdSetScissor(cb,0,1,&scissor);
        vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,scale_in_place_pipeline);
        vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,bloom_layout,0,1,&bloom_sets[1],0,nullptr);
        const std::array<float,20> data{float(render_size.width),float(render_size.height),7.f,1.f};
        vkCmdPushConstants(cb,bloom_layout,VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof data,data.data());
        vkCmdDraw(cb,3,1,0,0);
        vkCmdEndRendering(cb);
        image_barrier(cb,colour_image,aspect,colour,rw,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,colour,rw,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    // ==== skate 2 exposure ==== the scene (colour_image, as the scene pass left it: before bloom, the x 1.41 and the grade) into
    // the 32 x 16 meter image by one linear blit (four texels a cell: a sparse sample, enough for a slow exposure control), then
    // into this slot's buffer. HOST: Skate 2 averages its bloom extract's luminance down a chain instead.
    void record_scene_meter(VkCommandBuffer cb) {
        if (!meter_image) {
            make_image({32, 16}, render_format, VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, meter_image, meter_memory, meter_view);
            for (auto& b : meter_buffers)
                b = make_buffer(2048, VK_BUFFER_USAGE_TRANSFER_DST_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
        const auto colour = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        const auto aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        image_barrier(cb, colour_image, aspect, colour, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      transfer, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        image_barrier(cb, meter_image, aspect, transfer, VK_ACCESS_2_TRANSFER_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                      transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageBlit blit{};
        blit.srcSubresource = blit.dstSubresource = {aspect, 0, 0, 1};
        blit.srcOffsets[1] = {static_cast<std::int32_t>(render_size.width), static_cast<std::int32_t>(render_size.height), 1};
        blit.dstOffsets[1] = {32, 16, 1};
        vkCmdBlitImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, meter_image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
        image_barrier(cb, meter_image, aspect, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                      transfer, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkBufferImageCopy copy{};
        copy.imageSubresource = {aspect, 0, 0, 1};
        copy.imageExtent = {32, 16, 1};
        vkCmdCopyImageToBuffer(cb, meter_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, meter_buffers[frame].buffer, 1, &copy);
        image_barrier(cb, colour_image, aspect, transfer, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      colour, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        meter_written[frame] = true;
    }
    // This slot's fence has completed: the copy it recorded last time round is in its buffer.
    void read_scene_meter() {
        if (!meter_written[frame]) return;
        meter_written[frame] = false;
        void* mapped = nullptr;
        if (vkMapMemory(device, meter_buffers[frame].memory, 0, 2048, 0, &mapped) != VK_SUCCESS) return;
        {
            std::lock_guard lock(meter_lock);
            std::memcpy(meter_latest.data(), mapped, meter_latest.size());
            ++meter_serial;
        }
        vkUnmapMemory(device, meter_buffers[frame].memory);
    }
    void record_bloom(VkCommandBuffer cb,const FrameParams& p,bool composite=true){
        const auto fs=VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,colour=VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,transfer=VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        const auto aspect=VK_IMAGE_ASPECT_COLOR_BIT;
        if(composite&&host_performance_mode()&&scale_in_place_pipeline&&!p.bloom.colour_grade&&!(p.killed_it_mix>0.f)){record_scale_in_place(cb);return;}
        image_barrier(cb,colour_image,aspect,colour,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        auto pass=[&](VkDescriptorSet source,VkImage target,VkImageView view,Extent size,float stage,float multiply){
            std::array<float,20> data{float(size.width),float(size.height),stage,multiply,p.bloom.threshold,p.bloom.saturation,p.bloom.medium,p.bloom.fine};
            for(int r=0;r<3;++r)for(int k=0;k<4;++k){const float id=(r==k)?1.f:0.f;data[8+4*r+k]=id+(p.killed_it_rows[static_cast<std::size_t>(r)][static_cast<std::size_t>(k)]-id)*p.killed_it_mix;}
            bloom_pass(cb,source,target,view,size,data);
        };
        // ==== performance mode ==== no bloom. The composite (stage 5) reads the chain only with bloom on (flags & 2, bloom.frag), so
        // without bloom the six chain passes are left out (the same picture: the colour grade alone); set 286 reads them itself.
        const bool bloom=p.bloom.enabled&&!host_performance_mode();
        if(bloom||!composite){
        pass(bloom_sets[0],bloom_images[0],bloom_views[0],bloom_sizes[0],0,1);
        pass(bloom_sets[1],bloom_images[2],bloom_views[2],bloom_sizes[2],1,1);
        pass(bloom_sets[1],bloom_images[1],bloom_views[1],bloom_sizes[1],2,1);
        pass(bloom_sets[2],bloom_images[3],bloom_views[3],bloom_sizes[3],2,p.bloom.medium);
        pass(bloom_sets[3],bloom_images[2],bloom_views[2],bloom_sizes[2],3,1);
        pass(bloom_sets[4],bloom_images[0],bloom_views[0],bloom_sizes[0],4,1);
        }else // the composite's set still names the chain's last image (not read): a readable layout, the contents left undefined
            image_barrier(cb,bloom_images[0],aspect,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED,fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if(!composite)return;
        pass(bloom_sets[5],blur_images[0],blur_views[0],render_size,5,float((p.bloom.colour_grade&&colour_grade_enabled?1u:0u)|(bloom?2u:0u)|(p.killed_it_mix>0.f?4u:0u)));
        image_barrier(cb,blur_images[0],aspect,fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,transfer,VK_ACCESS_2_TRANSFER_READ_BIT,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        image_barrier(cb,colour_image,aspect,fs,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
        VkImageCopy copy{};copy.srcSubresource=copy.dstSubresource={aspect,0,0,1};copy.extent={render_size.width,render_size.height,1};vkCmdCopyImage(cb,blur_images[0],VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,colour_image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);
        image_barrier(cb,colour_image,aspect,transfer,VK_ACCESS_2_TRANSFER_WRITE_BIT,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,colour,VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT|VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }

    void record_paint_bloom(VkCommandBuffer cb) {
        const Extent size = bloom_sizes[0];
        const float w = static_cast<float>(size.width), h = static_cast<float>(size.height);
        // Use the stock downsample and separable Gaussian, driven only by the authored emission.
        // Apply gain at full resolution after blurring the unclipped mask.
        bloom_pass(cb,paint_bloom_sets[0],bloom_images[0],bloom_views[0],size,{w,h,1.f,1.f});
        bloom_pass(cb,paint_bloom_sets[1],bloom_images[1],bloom_views[1],size,{w,h,2.f,1.f});
        bloom_pass(cb,paint_bloom_sets[2],bloom_images[0],bloom_views[0],size,{w,h,3.f,1.f});
        bloom_pass(cb,paint_bloom_sets[1],colour_image,colour_view,render_size,
                   {float(render_size.width),float(render_size.height),6.f,5.5f},true);
    }

    void ensure_paint_emission() {
        if (!paint_emission_image) {
            make_image(render_size,render_format,VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT,paint_emission_image,paint_emission_memory,paint_emission_view);
            const std::array<VkImageView,3> sources{paint_emission_view,bloom_views[0],bloom_views[1]};
            for (std::size_t i = 0; i < sources.size(); ++i) {
                const VkDescriptorImageInfo info{blur_sampler,sources[i],VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
                for (std::uint32_t b = 0; b < 3; ++b) {
                    const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,nullptr,paint_bloom_sets[i],b,0,1,
                                                     VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,&info,nullptr,nullptr};
                    vkUpdateDescriptorSets(device,1,&write,0,nullptr);
                }
            }
        }
        if (!paint_emission_pipelines[0]) {
            for (std::size_t i = 0; i < paint_emission_pipelines.size(); ++i) {
                const auto depth_compare = i == 0 ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL;
                paint_emission_pipelines[i] = make_pipeline(map_world_vert_spv,paint_emission_frag_spv,
                    map_vertex_binding,map_vertex_attributes,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,
                    map_layout,false,true,VK_CULL_MODE_NONE,false,VK_NULL_HANDLE,false,true,depth_compare);
            }
        }
    }

    void record_paint_emission(VkCommandBuffer cb, const FrameParams& p, VkExtent2D size) {
        constexpr auto ds = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto co = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        image_barrier(cb,depth_image,VK_IMAGE_ASPECT_DEPTH_BIT,ds,VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,ds,VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
        image_barrier(cb,paint_emission_image,VK_IMAGE_ASPECT_COLOR_BIT,VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,VK_ACCESS_2_MEMORY_READ_BIT,
                      VK_IMAGE_LAYOUT_UNDEFINED,co,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        colour.imageView = paint_emission_view;
        colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        if (msaa_image) {
            image_barrier(cb,msaa_image,VK_IMAGE_ASPECT_COLOR_BIT,co,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED,co,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            colour.imageView = msaa_view;
            colour.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
            colour.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            colour.resolveImageView = paint_emission_view;
            colour.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
        VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        depth.imageView = depth_view;
        depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
        info.renderArea = {{0,0},size};
        info.layerCount = info.colorAttachmentCount = 1;
        info.pColorAttachments = &colour;
        info.pDepthAttachment = &depth;
        vkCmdBeginRendering(cb,&info);
        const VkViewport viewport{0.f,0.f,float(size.width),float(size.height),0.f,1.f};
        const VkRect2D scissor{{0,0},size};
        vkCmdSetViewport(cb,0,1,&viewport);
        vkCmdSetScissor(cb,0,1,&scissor);
        const VkDeviceSize zero = 0;
        vkCmdBindVertexBuffers(cb,0,1,&map_vertices.buffer,&zero);
        vkCmdBindIndexBuffer(cb,map_indices.buffer,0,VK_INDEX_TYPE_UINT32);
        const auto uniform_offset = static_cast<std::uint32_t>(frame*shadow_uniform_stride);
        const VkDescriptorSet sets[2] = {map_sets[frame], map_frame_set}; // ==== texture limits ==== set 1: the frame block
        vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,map_layout,0,2,sets,1,&uniform_offset);
        PushConstants push{};
        std::memcpy(push.view_projection,p.view_projection.data(),sizeof push.view_projection);
        push.camera_position[0] = p.camera_position.x;
        push.camera_position[1] = p.camera_position.y;
        push.camera_position[2] = p.camera_position.z;
        constexpr auto stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        for (std::size_t kind = 0; kind < paint_emission_pipelines.size(); ++kind) {
            vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_GRAPHICS,paint_emission_pipelines[kind]);
            vkCmdPushConstants(cb,map_layout,stages,0,sizeof push,&push);
            for (const auto slot : paint_emission_slots[frame])
                for (const auto& run : paint_emission_ranges[slot][kind])
                    vkCmdDrawIndexed(cb,run.count,1,run.first,0,0);
        }
        vkCmdEndRendering(cb);
        image_barrier(cb,paint_emission_image,VK_IMAGE_ASPECT_COLOR_BIT,co,VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }

    // ---- Post-effect set 286: park worlds (research/park_editor/remaining.md 6.2.4) ----
    // PostFX 0x827F4D28 sets 286 while RenderMan+0x34786 (the world's IsSkatePark) and clears 0x10 at 0x827F4FFC; 827F50B0 then runs
    // bloom 827EFD98 (4), effect 0x100 827F2688 (visualfx: scene + bloom + depth / stencil -> the offscreen target +0xEC), effect 8
    // 827EE4D8 (offscreen -> the half-size DOF target, then its two 9-tap passes), the edge pass 827F7928 (0x200, on the offscreen
    // target: Begin / f_source_texture / End all +0xEC) and ApplyUber 827F2DC8 (offscreen, DOF, stencil -> the frame). Elsewhere
    // (set 21) the fast uber of record_bloom runs.
    bool park_post_on(const FrameParams& p) const {
        return (p.park_items.skatepark || p.ice_postfx) && p.park_postfx.loaded && park_post_pipeline && park_post_mapped && park_post_images[0] &&
               (p.bloom.enabled || p.bloom.native_output) && p.map_view == MapView::lit;
    }
    void create_park_postfx() {
        // Depth resolve of a multisampled scene: MIN (reverse-Z: the farthest sample, so a pixel the character covers passes its
        // own depth test in the mark pass) where supported, else SAMPLE_ZERO (always supported). HOST.
        VkPhysicalDeviceDepthStencilResolveProperties resolve{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_STENCIL_RESOLVE_PROPERTIES};
        VkPhysicalDeviceProperties2 properties{VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2};
        properties.pNext = &resolve;
        vkGetPhysicalDeviceProperties2(physical, &properties);
        park_depth_resolve = (resolve.supportedDepthResolveModes & VK_RESOLVE_MODE_MIN_BIT) ? VK_RESOLVE_MODE_MIN_BIT : VK_RESOLVE_MODE_SAMPLE_ZERO_BIT;
        VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO}; // f_depth_texture: point (a D24S8 texture is not filtered)
        sampler.magFilter = sampler.minFilter = VK_FILTER_NEAREST;
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device, &sampler, nullptr, &park_point_sampler), "vkCreateSampler(park post)");
        // binding 5: ==== colour grade toggle ==== the colour LUT (HOST: the Replay Editor's ICE uber grades the frame as the fast uber does)
        VkDescriptorSetLayoutBinding bindings[6]{};
        for (std::uint32_t b = 0; b < 6; ++b)
            bindings[b] = {b, b == 4 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                           VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 6;
        set_info.pBindings = bindings;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &park_post_set_layout), "vkCreateDescriptorSetLayout(park post)");
        const VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 5 * 5}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 5}};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 5;
        pool_info.poolSizeCount = 2;
        pool_info.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &park_post_pool), "vkCreateDescriptorPool(park post)");
        std::array<VkDescriptorSetLayout, 5> layouts;
        layouts.fill(park_post_set_layout);
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = park_post_pool;
        allocate.descriptorSetCount = 5;
        allocate.pSetLayouts = layouts.data();
        check(vkAllocateDescriptorSets(device, &allocate, park_post_sets.data()), "vkAllocateDescriptorSets(park post)");
        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 16};
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &park_post_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &push;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &park_post_layout), "vkCreatePipelineLayout(park post)");
        park_post_pipeline = make_shadow_fullscreen(park_postfx_frag_spv, park_post_layout, render_format);
        park_post_uniforms = make_buffer(park_postfx_uniform_stride * frames_in_flight, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        check(vkMapMemory(device, park_post_uniforms.memory, 0, VK_WHOLE_SIZE, 0, &park_post_mapped), "vkMapMemory(park post)");
        const VkDescriptorBufferInfo buffer{park_post_uniforms.buffer, 0, sizeof(ParkPostFxUniform)};
        for (VkDescriptorSet s : park_post_sets) {
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = s;
            write.dstBinding = 4;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
            write.pBufferInfo = &buffer;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }
    // ==== ambient occlusion ==== (HOST; the Skater XL maps' AmbientOcclusion, ambient_occlusion.frag)
    void create_ambient_occlusion() {
        VkDescriptorSetLayoutBinding bindings[2]{};
        for (std::uint32_t b = 0; b < 2; ++b) bindings[b] = {b, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 2;
        set_info.pBindings = bindings;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &ao_set_layout), "vkCreateDescriptorSetLayout(ambient occlusion)");
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 4};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 2;
        pool_info.poolSizeCount = 1;
        pool_info.pPoolSizes = &size;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &ao_pool), "vkCreateDescriptorPool(ambient occlusion)");
        const std::array<VkDescriptorSetLayout, 2> layouts{ao_set_layout, ao_set_layout};
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = ao_pool;
        allocate.descriptorSetCount = 2;
        allocate.pSetLayouts = layouts.data();
        check(vkAllocateDescriptorSets(device, &allocate, ao_sets.data()), "vkAllocateDescriptorSets(ambient occlusion)");
        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 96};
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &ao_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &push;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &ao_layout), "vkCreatePipelineLayout(ambient occlusion)");
        ao_pipeline = make_shadow_fullscreen(ambient_occlusion_frag_spv, ao_layout, VK_FORMAT_R16G16_SFLOAT);
        ao_multiply_pipeline = make_shadow_fullscreen(ambient_occlusion_frag_spv, ao_layout, render_format, false, true);
    }
    void destroy_ambient_occlusion() {
        if (ao_pipeline) vkDestroyPipeline(device, ao_pipeline, nullptr);
        if (ao_multiply_pipeline) vkDestroyPipeline(device, ao_multiply_pipeline, nullptr);
        if (ao_layout) vkDestroyPipelineLayout(device, ao_layout, nullptr);
        if (ao_pool) vkDestroyDescriptorPool(device, ao_pool, nullptr);
        if (ao_set_layout) vkDestroyDescriptorSetLayout(device, ao_set_layout, nullptr);
        ao_pipeline = ao_multiply_pipeline = VK_NULL_HANDLE;
    }
    // After ensure_park_post_targets (its park_depth_image is the multisampled scene's depth resolve, read here too).
    void ensure_ao_targets(Extent want) {
        if (!ao_set_layout || !park_point_sampler) return;
        ao_half = {std::max(1u, (want.width + 1) / 2), std::max(1u, (want.height + 1) / 2)};
        for (std::size_t i = 0; i < ao_images.size(); ++i)
            make_image(ao_half, VK_FORMAT_R16G16_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                       ao_images[i], ao_memory[i], ao_views[i]);
        const VkImageView depth = samples != VK_SAMPLE_COUNT_1_BIT ? park_depth_view : depth_view;
        if (!depth) return;
        for (std::size_t s = 0; s < ao_sets.size(); ++s) {
            const VkDescriptorImageInfo infos[2] = {{park_point_sampler, depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
                                                     {park_point_sampler, ao_views[s == 0 ? 1 : 0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            for (std::uint32_t b = 0; b < 2; ++b) {
                VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
                write.dstSet = ao_sets[s];
                write.dstBinding = b;
                write.descriptorCount = 1;
                write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                write.pImageInfo = &infos[b];
                vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            }
        }
    }
    // ==== depth of field ==== (HOST; the Graphics Overhaul's Depth of Field page, depth_of_field.frag)
    struct HalfPostPush { float ivp[16]; float a[4]; float b[4]; float c[4]; }; // depth_of_field.frag (without c) / sun_rays.frag
    void create_depth_of_field() {
        VkDescriptorSetLayoutBinding bindings[4]{};
        for (std::uint32_t b = 0; b < 3; ++b) bindings[b] = {b, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        bindings[3] = {3, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}; // the lamp rays' lamps
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 4; // (2, 3: the god rays' shadow map and lamps; the other shaders do not use them)
        set_info.pBindings = bindings;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &dof_set_layout), "vkCreateDescriptorSetLayout(depth of field)");
        const VkDescriptorPoolSize sizes[2] = {{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 9}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 3}};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 3;
        pool_info.poolSizeCount = 2;
        pool_info.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &dof_pool), "vkCreateDescriptorPool(depth of field)");
        const std::array<VkDescriptorSetLayout, 3> layouts{dof_set_layout, dof_set_layout, dof_set_layout};
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = dof_pool;
        allocate.descriptorSetCount = 3;
        allocate.pSetLayouts = layouts.data();
        check(vkAllocateDescriptorSets(device, &allocate, dof_sets.data()), "vkAllocateDescriptorSets(depth of field)");
        const VkPushConstantRange push{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(GodRayPush)}; // the largest of the three
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &dof_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &push;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &dof_layout), "vkCreatePipelineLayout(depth of field)");
        dof_pipeline = make_shadow_fullscreen(depth_of_field_frag_spv, dof_layout, VK_FORMAT_R16G16B16A16_SFLOAT);
        dof_composite_pipeline = make_shadow_fullscreen(depth_of_field_frag_spv, dof_layout, render_format, false, false, false, true);
        rays_pipeline = make_shadow_fullscreen(sun_rays_frag_spv, dof_layout, VK_FORMAT_R16G16B16A16_SFLOAT);
        rays_composite_pipeline = make_shadow_fullscreen(sun_rays_frag_spv, dof_layout, render_format, false, false, false, true);
        god_ray_pipeline = make_shadow_fullscreen(god_rays_frag_spv, dof_layout, VK_FORMAT_R16G16B16A16_SFLOAT);
        god_ray_composite_pipeline = make_shadow_fullscreen(god_rays_frag_spv, dof_layout, render_format, false, false, false, true);
        lamp_ray_pipeline = make_shadow_fullscreen(lamp_rays_frag_spv, dof_layout, VK_FORMAT_R16G16B16A16_SFLOAT);
        lamp_ray_composite_pipeline = make_shadow_fullscreen(lamp_rays_frag_spv, dof_layout, render_format, false, false, false, true);
        lamp_ray_uniform = make_buffer(sizeof(LampRayUniform), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                       VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        const VkDescriptorBufferInfo lamps_info{lamp_ray_uniform.buffer, 0, sizeof(LampRayUniform)};
        for (const VkDescriptorSet set : dof_sets) {
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = set;
            write.dstBinding = 3;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            write.pBufferInfo = &lamps_info;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }
    void destroy_depth_of_field() {
        if (god_ray_pipeline) vkDestroyPipeline(device, god_ray_pipeline, nullptr);
        if (god_ray_composite_pipeline) vkDestroyPipeline(device, god_ray_composite_pipeline, nullptr);
        god_ray_pipeline = god_ray_composite_pipeline = VK_NULL_HANDLE;
        if (lamp_ray_pipeline) vkDestroyPipeline(device, lamp_ray_pipeline, nullptr);
        if (lamp_ray_composite_pipeline) vkDestroyPipeline(device, lamp_ray_composite_pipeline, nullptr);
        lamp_ray_pipeline = lamp_ray_composite_pipeline = VK_NULL_HANDLE;
        destroy(lamp_ray_uniform);
        lamp_ray_uniform = {};
        lamp_ray_map = {};
        if (god_ray_depth_view) { vkDestroyImageView(device, god_ray_depth_view, nullptr); god_ray_depth_view = VK_NULL_HANDLE; }
        destroy_image(god_ray_image, god_ray_memory, god_ray_ds_view);
        god_ray_map = {};
        if (dof_pipeline) vkDestroyPipeline(device, dof_pipeline, nullptr);
        if (dof_composite_pipeline) vkDestroyPipeline(device, dof_composite_pipeline, nullptr);
        if (rays_pipeline) vkDestroyPipeline(device, rays_pipeline, nullptr);
        if (rays_composite_pipeline) vkDestroyPipeline(device, rays_composite_pipeline, nullptr);
        rays_pipeline = rays_composite_pipeline = VK_NULL_HANDLE;
        if (dof_layout) vkDestroyPipelineLayout(device, dof_layout, nullptr);
        if (dof_pool) vkDestroyDescriptorPool(device, dof_pool, nullptr);
        if (dof_set_layout) vkDestroyDescriptorSetLayout(device, dof_set_layout, nullptr);
        dof_pipeline = dof_composite_pipeline = VK_NULL_HANDLE;
        dof_layout = VK_NULL_HANDLE; dof_pool = VK_NULL_HANDLE; dof_set_layout = VK_NULL_HANDLE;
    }
    // After ensure_park_post_targets (park_depth_image) and the colour image's creation.
    void ensure_dof_targets(Extent want) {
        if (!dof_set_layout || !park_point_sampler || !blur_sampler) return;
        dof_half = {std::max(1u, (want.width + 1) / 2), std::max(1u, (want.height + 1) / 2)};
        for (std::size_t i = 0; i < dof_images.size(); ++i)
            make_image(dof_half, VK_FORMAT_R16G16B16A16_SFLOAT, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT,
                       dof_images[i], dof_memory[i], dof_views[i]);
        const VkImageView depth = samples != VK_SAMPLE_COUNT_1_BIT ? park_depth_view : depth_view;
        if (!depth || !colour_view) return;
        const VkImageView sources[3] = {colour_view, dof_views[0], dof_views[1]};
        for (std::size_t s = 0; s < dof_sets.size(); ++s) {
            const VkDescriptorImageInfo infos[2] = {{park_point_sampler, depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
                                                     {blur_sampler, sources[s], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            for (std::uint32_t b = 0; b < 2; ++b) {
                VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
                write.dstSet = dof_sets[s];
                write.dstBinding = b;
                write.descriptorCount = 1;
                write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                write.pImageInfo = &infos[b];
                vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            }
        }
        write_god_ray_descriptors();
    }
    bool dof_on(const FrameParams& p, bool park_post) const {
        return host_lighting().dof.on && host_lighting().dof.strength > 0.f && !park_post && !offscreen_swapped && p.map_view == MapView::lit &&
               dof_pipeline && dof_composite_pipeline && dof_images[0] && dof_images[1] && (samples == VK_SAMPLE_COUNT_1_BIT || park_depth_image);
    }
    void record_depth_of_field(VkCommandBuffer cb, const FrameParams& p, VkExtent2D internal, bool depth_read_only) {
        const HostLighting::DepthOfField dof = host_lighting().dof;
        HalfPostPush push{};
        float focus = dof.distance;
        if (dof.focus == 0 && p.dof_focus[3] > 0.f) {
            const float dx = p.dof_focus[0] - p.camera_position.x, dy = p.dof_focus[1] - p.camera_position.y, dz = p.dof_focus[2] - p.camera_position.z;
            focus = std::max(0.5f, std::sqrt(dx * dx + dy * dy + dz * dz));
        }
        push.a[0] = focus;
        push.a[1] = dof.range;
        push.a[2] = std::max(1.f, dof.strength * 0.02f * static_cast<float>(internal.height)); // the largest radius (full-size pixels)
        push.a[3] = dof.in_front ? 1.f : 0.f;
        static bool said = false;
        if (!said) { said = true; std::cout << "DEPTH_OF_FIELD drawn: focus " << focus << " m, range " << push.a[1] << " m, radius " << push.a[2] << " px, " << dof_half.width << "x" << dof_half.height << '\n'; }
        record_half_post(cb, p, internal, depth_read_only, dof_pipeline, dof_composite_pipeline, push);
    }
    // ==== god rays ==== (HOST; god_rays.frag) binding 2 of the three sets, once the shadow map exists
    void write_god_ray_descriptors() {
        if (!god_ray_depth_view || !dof_sets[0]) return;
        const VkDescriptorImageInfo info{park_point_sampler, god_ray_depth_view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL};
        for (const VkDescriptorSet set : dof_sets) {
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = set;
            write.dstBinding = 2;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &info;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }
    // Whether this frame has god rays, their numbers, and whether their shadow map is to be drawn again. The sun is the one the world's
    // shadows follow (FrameParams::world_shadow.sun; the custom sky's when its sun lights the map).
    void fit_god_ray_frame(const FrameParams& p, bool offscreen) {
        god_rays_now = lamp_rays_now = false;
        god_ray_map.redraw = lamp_ray_map.redraw = false;
        const HostLighting l = host_lighting();
        if (!(l.god_rays > 0.f) || offscreen || !p.show_map || p.map_view != MapView::lit || !map_set || host_performance_mode() || park_post_on(p) ||
            !god_ray_pipeline || !god_ray_composite_pipeline || !dof_images[0] || !dof_images[1] || (samples != VK_SAMPLE_COUNT_1_BIT && !park_depth_image)) return;
        // at night (a dark custom sky, the street lamps lit) the shafts come from the lamps instead
        if (l.street_lamps != 0 && l.sky && l.sky_median * l.sky_scale / 0.35f < 0.375f) return fit_lamp_rays(p, l);
        Vec3 sun = p.world_shadow.sun;
        const float len = std::sqrt(sun.x * sun.x + sun.y * sun.y + sun.z * sun.z);
        if (!(len > 0.f)) return;
        const float up = sun.y < 0.f ? -1.f : 1.f;
        sun = {up * sun.x / len, up * sun.y / len, up * sun.z / len};
        // The rays take the atmosphere's colour: the haze toward the sun (map.frag host_fog_colour_base: the custom sky's SH, else the
        // retail fog's grey), more saturated, then the hue of the Sun Temperature and, with fog on, of the Fog Colour.
        std::array<float, 3> colour{0.62f, 0.66f, 0.72f};
        float level = 1.f; // the sky's light level, as map.frag host_sky_level
        if (l.sky) {
            level = std::clamp(l.sky_median * l.sky_scale / 0.35f, 0.02f, 1.f);
            const float flat = 0.6f * std::sqrt(sun.x * sun.x + sun.z * sun.z) + 1e-3f; // toward the sun, tilted to the sky
            const float inv = 1.f / std::sqrt(sun.x * sun.x + flat * flat + sun.z * sun.z);
            const float c = std::cos(l.sky_rotation), s = std::sin(l.sky_rotation);
            const float x = (c * sun.x + s * sun.z) * inv, y = flat * inv, z = (c * sun.z - s * sun.x) * inv;
            const float basis[9] = {0.282095f, 0.488603f * y, 0.488603f * z, 0.488603f * x, 1.092548f * x * y, 1.092548f * y * z,
                                    0.315392f * (3.f * z * z - 1.f), 1.092548f * x * z, 0.546274f * (x * x - y * y)};
            for (std::size_t k = 0; k < 3; ++k) {
                float e = 0.f;
                for (std::size_t i = 0; i < 9; ++i) e += l.sh[i][k] * basis[i];
                const float xe = std::max(e, 0.f) / 3.14159265f * l.sky_scale * p.user_exposure; // map.frag tone_out
                const float t = std::clamp(1.f - xe, 0.f, 1.f), tm = std::max(xe * 0.25f + 0.75f, 1.f) - t * t;
                colour[k] = std::clamp(std::sqrt(std::max(tm * 0.5f, 0.f)) * 1.41f, 0.f, 1.f);
            }
        }
        const float luma = 0.2126f * colour[0] + 0.7152f * colour[1] + 0.0722f * colour[2];
        for (float& v : colour) v = std::max(luma + (v - luma) * 1.6f, 0.f);
        // a shaft is light: the hue at full brightness, the tints then take from it
        const float brightest = std::max({colour[0], colour[1], colour[2], 1e-3f});
        for (float& v : colour) v /= brightest;
        const auto hue = [&colour](float r, float g, float b) {
            const float top = std::max({r, g, b, 1e-3f});
            colour[0] *= r / top; colour[1] *= g / top; colour[2] *= b / top;
        };
        if (l.sun_temperature[3] > 0.f) hue(std::sqrt(l.sun_temperature[0]), std::sqrt(l.sun_temperature[1]), std::sqrt(l.sun_temperature[2]));
        if (l.fog > 0 && l.fog_look.tint > 0 && l.fog_look.tint < host_fog_tint_count) {
            const auto& rgb = host_fog_tints[l.fog_look.tint].rgb;
            hue(rgb[0], rgb[1], rgb[2]);
        }
        const float dark = std::clamp((level - 0.1f) / 0.5f, 0.f, 1.f); // none in a night sky
        const float strength = l.god_rays * dark * (1.f - std::clamp(weather_now.overcast, 0.f, 1.f));
        if (!(strength > 0.01f)) return;
        const auto snap = [](float v) { return std::round(v / god_ray_snap) * god_ray_snap; };
        const Vec3 centre{snap(p.camera_position.x), snap(p.camera_position.y), snap(p.camera_position.z)};
        std::vector<std::uint8_t> sets;
        if (map_residency_on) sets.assign(residency_frame.set_drawn.begin(), residency_frame.set_drawn.end());
        const auto moved = [](const Vec3& a, const Vec3& b) { return a.x != b.x || a.y != b.y || a.z != b.z; };
        if (!god_ray_map.valid || moved(god_ray_map.centre, centre) || moved(god_ray_map.sun, sun) || god_ray_map.geometry != map_geometry_generation ||
            god_ray_map.sets != sets) {
            make_god_ray_image();
            // the casters: the occlusion map's blocks (the whole map without its skies), the drawn sets' only
            std::vector<WorldShadowBlock> casters;
            casters.reserve(weather_occl_blocks.size());
            for (const auto& b : weather_occl_blocks)
                if (!map_residency_on || !b.residency || (b.residency < sets.size() && sets[b.residency])) casters.push_back(b);
            const auto fit = fit_world_shadow(WorldShadowSettings{god_ray_half, {}}, sun, p.world_shadow.camera_row2, centre, casters);
            lamp_ray_map.valid = false; // the image holds the sun's depths now
            god_ray_map = {true, true, centre, sun, map_geometry_generation, std::move(sets), fit.caster_view_projection, fit.rows, {}};
            for (const std::uint32_t i : fit.visible) {
                const auto& b = casters[i];
                if (!god_ray_map.runs.empty() && god_ray_map.runs.back().first + god_ray_map.runs.back().count == b.first)
                    god_ray_map.runs.back().count += b.count;
                else god_ray_map.runs.push_back({b.first, b.count, false});
            }
        }
        const Vec3 c = p.camera_position; // the rows take positions round the camera
        for (std::size_t k = 0; k < 3; ++k) {
            const auto& r = god_ray_map.rows[k];
            for (std::size_t i = 0; i < 3; ++i) god_ray_push.rows[k][i] = r[i];
            god_ray_push.rows[k][3] = r[0] * c.x + r[1] * c.y + r[2] * c.z + r[3];
        }
        const auto byte = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
        const std::uint32_t tint = byte(colour[0]) | byte(colour[1]) << 8 | byte(colour[2]) << 16 | byte(strength * 0.5f) << 24;
        std::memcpy(&god_ray_push.b[3], &tint, sizeof tint);
        god_rays_now = true;
        static bool said = false;
        if (!said) {
            said = true;
            std::size_t triangles = 0;
            for (const auto& r : god_ray_map.runs) triangles += r.count / 3;
            std::cout << "GOD_RAYS drawn: sun " << sun.x << ", " << sun.y << ", " << sun.z << ", strength " << strength << ", map "
                      << god_ray_map.runs.size() << " draws, " << triangles << " triangles\n";
        }
    }
    void make_god_ray_image() {
        if (god_ray_image) return;
        vkDeviceWaitIdle(device);
        make_image(Extent{god_ray_size, god_ray_size}, shadow_ds_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                   VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT, god_ray_image, god_ray_memory, god_ray_ds_view);
        god_ray_depth_view = make_view(god_ray_image, shadow_ds_format, VK_IMAGE_ASPECT_DEPTH_BIT);
        write_god_ray_descriptors();
    }
    // The shafts under the street lamps: the 16 nearest within lamp_ray_reach (fading out before they leave the set), their tiles, and
    // the lamps' numbers for lamp_rays.frag. A street lamp shines down, a spotlight along its own direction.
    void fit_lamp_rays(const FrameParams& p, const HostLighting& l) {
        const Vec3 c = p.camera_position;
        const auto distance = [&](const LampRaySource& s) { return std::hypot(s.at[0] - c.x, s.at[1] - c.y, s.at[2] - c.z); };
        std::vector<std::pair<float, const LampRaySource*>> closest;
        for (const auto& s : lamp_ray_sources)
            if (const float d = distance(s); s.at[3] > 0.f && d < lamp_ray_reach) closest.push_back({d, &s});
        std::sort(closest.begin(), closest.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        const float cut = closest.size() > lamp_ray_count ? closest[lamp_ray_count].first : lamp_ray_reach;
        if (closest.size() > lamp_ray_count) closest.resize(lamp_ray_count);
        if (closest.empty()) return;
        // by position, so the tiles stay theirs while only the order of nearness changes
        std::sort(closest.begin(), closest.end(), [](const auto& a, const auto& b) {
            return std::tie(a.second->at[0], a.second->at[2], a.second->at[1]) < std::tie(b.second->at[0], b.second->at[2], b.second->at[1]);
        });
        lamp_ray_data = {};
        lamp_ray_data.count[0] = static_cast<std::uint32_t>(closest.size());
        std::array<float, 3> lamp_base{1.f, 0.78f, 0.52f}; // map.frag host_lamp_light's warm white, linear
        if (l.lamp_temperature[3] > 0.f) {
            const float luma = 0.2126f * lamp_base[0] + 0.7152f * lamp_base[1] + 0.0722f * lamp_base[2];
            for (std::size_t k = 0; k < 3; ++k) lamp_base[k] = l.lamp_temperature[k] * luma;
        }
        std::vector<std::array<float, 6>> key;
        std::array<Vec3, lamp_ray_count> at{}, right{}, down{}, axis{};
        for (std::size_t i = 0; i < closest.size(); ++i) {
            const LampRaySource& s = *closest[i].second;
            const bool spot = s.dir[3] > -0.5f;
            Vec3 f{0.f, -1.f, 0.f};
            if (const float n = std::hypot(s.dir[0], s.dir[1], s.dir[2]); spot && n > 0.f) f = {s.dir[0] / n, s.dir[1] / n, s.dir[2] / n};
            const Vec3 side = std::abs(f.y) > 0.99f ? Vec3{1.f, 0.f, 0.f} : Vec3{0.f, 1.f, 0.f};
            Vec3 r{side.y * f.z - side.z * f.y, side.z * f.x - side.x * f.z, side.x * f.y - side.y * f.x};
            const float rn = std::hypot(r.x, r.y, r.z);
            r = {r.x / rn, r.y / rn, r.z / rn};
            const Vec3 d{f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x};
            at[i] = {s.at[0], s.at[1], s.at[2]}; axis[i] = f; right[i] = r; down[i] = d;
            key.push_back({s.at[0], s.at[1], s.at[2], f.x, f.y, f.z});
            std::array<float, 3> colour = lamp_base;
            if (s.colour & (1u << 27)) // HostLampStyle::custom_colour (pack_lamp_colour)
                for (std::size_t k = 0; k < 3; ++k) colour[k] = static_cast<float>((s.colour >> (9 * k)) & 511u) / 511.f;
            const float top = std::max({colour[0], colour[1], colour[2], 1e-3f});
            const float fade = std::clamp((cut - closest[i].first) / (0.3f * cut), 0.f, 1.f);
            auto& out = lamp_ray_data.lamp[i];
            const float cone = spot ? std::clamp(s.dir[3], 0.4f, 0.97f) : 0.82f;
            const float values[5][4] = {{s.at[0] - c.x, s.at[1] - c.y, s.at[2] - c.z, std::min(s.at[3], 1.5f) * fade},
                                        {f.x, f.y, f.z, spot ? cone * 0.9f : 0.55f},
                                        {r.x, r.y, r.z, cone},
                                        {d.x, d.y, d.z, 0.f},
                                        {std::sqrt(colour[0] / top), std::sqrt(colour[1] / top), std::sqrt(colour[2] / top), 0.f}};
            std::memcpy(out, values, sizeof values);
        }
        std::vector<std::uint8_t> sets;
        if (map_residency_on) sets.assign(residency_frame.set_drawn.begin(), residency_frame.set_drawn.end());
        if (!lamp_ray_map.valid || lamp_ray_map.geometry != map_geometry_generation || lamp_ray_map.sets != sets || lamp_ray_map.key != key) {
            make_god_ray_image();
            god_ray_map.valid = false; // the image holds the lamps' depths now
            lamp_ray_map = {true, true, map_geometry_generation, sets, key, {}, {}};
            const float a = lamp_ray_far / (lamp_ray_far - lamp_ray_near), b = -a * lamp_ray_near;
            for (std::size_t i = 0; i < closest.size(); ++i) {
                const Vec3 o = at[i];
                const auto row = [&](const Vec3& v, float scale) {
                    return std::array<float, 4>{v.x * scale, v.y * scale, v.z * scale, -(v.x * o.x + v.y * o.y + v.z * o.z) * scale};
                };
                const auto x = row(right[i], 1.f / lamp_ray_tan), y = row(down[i], 1.f / lamp_ray_tan), w = row(axis[i], 1.f);
                for (std::size_t col = 0; col < 4; ++col) {
                    lamp_ray_map.caster[i][col * 4 + 0] = x[col];
                    lamp_ray_map.caster[i][col * 4 + 1] = y[col];
                    lamp_ray_map.caster[i][col * 4 + 2] = a * w[col] + (col == 3 ? b : 0.f);
                    lamp_ray_map.caster[i][col * 4 + 3] = w[col];
                }
                auto& runs = lamp_ray_map.runs[i];
                for (const auto& block : weather_occl_blocks) {
                    if (map_residency_on && block.residency && !(block.residency < sets.size() && sets[block.residency])) continue;
                    const auto gap = [](float v, float lo, float hi) { return std::max({lo - v, 0.f, v - hi}); };
                    const float gx = gap(o.x, block.minimum.x, block.maximum.x), gy = gap(o.y, block.minimum.y, block.maximum.y),
                                gz = gap(o.z, block.minimum.z, block.maximum.z);
                    if (gx * gx + gy * gy + gz * gz > 10.f * 10.f) continue; // lamp_rays.frag radius
                    if (!runs.empty() && runs.back().first + runs.back().count == block.first) runs.back().count += block.count;
                    else runs.push_back({block.first, block.count, false});
                }
            }
        }
        const auto byte = [](float v) { return static_cast<std::uint32_t>(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
        const std::uint32_t tint = byte(l.god_rays * 0.5f) << 24;
        std::memcpy(&god_ray_push.b[3], &tint, sizeof tint);
        god_rays_now = lamp_rays_now = true;
        static bool said = false;
        if (!said) {
            said = true;
            std::size_t triangles = 0;
            for (const auto& runs : lamp_ray_map.runs)
                for (const auto& r : runs) triangles += r.count / 3;
            std::cout << "LAMP_RAYS drawn: " << closest.size() << " lamps, strength " << l.god_rays << ", tiles " << triangles << " triangles\n";
        }
    }
    // The god rays' shadow map, after the retail shadow passes: the map's casters with the alpha-tested `shadow` program's cut-outs
    // (shadow_caster_alpha.frag's material coverage, as the lamp shadow pass).
    void record_god_ray_shadow(VkCommandBuffer cb) {
        if (lamp_rays_now) { // the lamps' numbers follow the camera every frame
            const VkPipelineStageFlags2 fragment = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            const auto barrier = [&](VkPipelineStageFlags2 from, VkAccessFlags2 from_access, VkPipelineStageFlags2 to, VkAccessFlags2 to_access) {
                VkMemoryBarrier2 memory{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2, nullptr, from, from_access, to, to_access};
                VkDependencyInfo dependency{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
                dependency.memoryBarrierCount = 1;
                dependency.pMemoryBarriers = &memory;
                vkCmdPipelineBarrier2(cb, &dependency);
            };
            barrier(fragment, 0, transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT);
            vkCmdUpdateBuffer(cb, lamp_ray_uniform.buffer, 0, sizeof lamp_ray_data, &lamp_ray_data);
            barrier(transfer, VK_ACCESS_2_TRANSFER_WRITE_BIT, fragment, VK_ACCESS_2_UNIFORM_READ_BIT);
        }
        const bool lamps = lamp_ray_map.redraw;
        if (!god_ray_map.redraw && !lamps) return;
        god_ray_map.redraw = lamp_ray_map.redraw = false;
        const VkPipeline pipeline = shadow_alpha_caster_pipeline();
        constexpr VkImageAspectFlags aspect = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
        constexpr VkPipelineStageFlags2 tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr VkAccessFlags2 write = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
        constexpr VkPipelineStageFlags2 fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT;
        image_barrier(cb, god_ray_image, aspect, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, tests, write, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo ds{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        ds.imageView = god_ray_ds_view;
        ds.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        ds.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        ds.clearValue.depthStencil = {1.f, 0};
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, {god_ray_size, god_ray_size}};
        rendering.layerCount = 1;
        rendering.pDepthAttachment = &ds;
        rendering.pStencilAttachment = &ds;
        vkCmdBeginRendering(cb, &rendering);
        if (pipeline && map_vertices.count && map_indices.count) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
            const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &frame_offset);
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &origin);
            vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            const auto tile = [&](std::uint32_t x, std::uint32_t y, std::uint32_t size, const float* matrix, const std::vector<CullRun>& runs) {
                const VkViewport viewport{static_cast<float>(x), static_cast<float>(y), static_cast<float>(size), static_cast<float>(size), 0.f, 1.f};
                const VkRect2D scissor{{static_cast<std::int32_t>(x), static_cast<std::int32_t>(y)}, {size, size}};
                vkCmdSetViewport(cb, 0, 1, &viewport);
                vkCmdSetScissor(cb, 0, 1, &scissor);
                PushConstants push{};
                push.mode[0] = 1;
                std::memcpy(push.view_projection, matrix, sizeof push.view_projection);
                vkCmdPushConstants(cb, map_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
                for (const CullRun& run : runs) vkCmdDrawIndexed(cb, run.count, 1, run.first, 0, 0);
            };
            if (lamps)
                for (std::uint32_t i = 0; i < lamp_ray_data.count[0]; ++i)
                    tile((i % 4) * lamp_ray_tile, (i / 4) * lamp_ray_tile, lamp_ray_tile, lamp_ray_map.caster[i].data(), lamp_ray_map.runs[i]);
            else tile(0, 0, god_ray_size, god_ray_map.caster.data(), god_ray_map.runs);
        }
        vkCmdEndRendering(cb);
        image_barrier(cb, god_ray_image, aspect, tests, write, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL, fs,
                      VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
    }
    // ==== sun rays ==== (HOST; sun_rays.frag) whether the sun is in or near the picture and shines, and the pass's numbers. The sun: where
    // the custom sky shows it (none in a night sky), else the world's own.
    bool sun_rays_for(const FrameParams& p, bool park_post, VkExtent2D internal, HalfPostPush& push) const {
        const HostLighting l = host_lighting();
        if (!(l.sun_rays > 0.f) || park_post || offscreen_swapped || !p.show_map || p.map_view != MapView::lit || host_performance_mode() || !rays_pipeline ||
            !rays_composite_pipeline || !dof_images[0] || !dof_images[1] || (samples != VK_SAMPLE_COUNT_1_BIT && !park_depth_image)) return false;
        Vec3 s = p.world_shadow.sun;
        float level = 1.f; // the sky's light level, as map.frag host_sky_level
        if (l.sky) {
            s = {l.sky_sun_seen[0], l.sky_sun_seen[1], l.sky_sun_seen[2]};
            level = std::clamp(l.sky_median * l.sky_scale / 0.35f, 0.02f, 1.f);
        } else if (s.y < 0.f) s = {-s.x, -s.y, -s.z};
        // the rays take the sky's own colour (the shader); the Sun Temperature and the Fog Colour tint them
        std::array<float, 3> tint{1.f, 1.f, 1.f};
        const auto hue = [&tint](float r, float g, float b) {
            const float top = std::max({r, g, b, 1e-3f});
            tint[0] *= r / top; tint[1] *= g / top; tint[2] *= b / top;
        };
        if (l.sun_temperature[3] > 0.f) hue(std::sqrt(l.sun_temperature[0]), std::sqrt(l.sun_temperature[1]), std::sqrt(l.sun_temperature[2]));
        if (l.fog > 0 && l.fog_look.tint > 0 && l.fog_look.tint < host_fog_tint_count) {
            const auto& rgb = host_fog_tints[l.fog_look.tint].rgb;
            hue(rgb[0], rgb[1], rgb[2]);
        }
        const auto& m = p.view_projection; // a direction: w 0
        const float w = m[3] * s.x + m[7] * s.y + m[11] * s.z, len = std::sqrt(s.x * s.x + s.y * s.y + s.z * s.z);
        if (!(len > 0.f) || !(w > 0.05f * len)) return false; // none, or beside / behind the camera
        const float x = (m[0] * s.x + m[4] * s.y + m[8] * s.z) / w, y = (m[1] * s.x + m[5] * s.y + m[9] * s.z) / w;
        const float edge = std::clamp((1.6f - std::max(std::abs(x), std::abs(y))) / 0.6f, 0.f, 1.f); // fades out as the sun leaves the picture
        const float strength = l.sun_rays * edge * std::sqrt(level) * (1.f - std::clamp(weather_now.overcast, 0.f, 1.f));
        if (!(strength > 0.01f)) return false;
        push.a[0] = 0.5f + 0.5f * x; push.a[1] = 0.5f + 0.5f * y; push.a[2] = 0.9f; push.a[3] = 7.f * strength;
        for (std::size_t k = 0; k < 3; ++k) push.c[k] = tint[k];
        static bool said = false;
        if (!said) { said = true; std::cout << "SUN_RAYS drawn: sun at " << push.a[0] << ", " << push.a[1] << ", strength " << strength << ", " << internal.width << "x" << internal.height << '\n'; }
        return true;
    }
    // The depth of field's and the sun rays' pass: three half-size stages and the composite (the push's b: the picture's size, the stage).
    // After the scene pass and the ambient occlusion: depth_read_only = the ambient occlusion left the depth read-only (else it is in
    // DEPTH_ATTACHMENT_OPTIMAL and goes back there after). colour_image is a colour attachment before and after.
    template <class Push>
    void record_half_post(VkCommandBuffer cb, const FrameParams& p, VkExtent2D internal, bool depth_read_only, VkPipeline pipeline, VkPipeline composite,
                          Push push) {
        // clip -> world round the camera: the inverse of the view-projection with the camera's translation folded in
        double m[16], inv[16];
        {
            const auto& vp = p.view_projection;
            const double c[3] = {p.camera_position.x, p.camera_position.y, p.camera_position.z};
            for (int i = 0; i < 16; ++i) m[i] = vp[static_cast<std::size_t>(i)];
            for (int row = 0; row < 4; ++row) m[12 + row] = m[row] * c[0] + m[4 + row] * c[1] + m[8 + row] * c[2] + m[12 + row];
        }
        if (!invert4(m, inv)) return;
        for (int i = 0; i < 16; ++i) push.ivp[i] = static_cast<float>(inv[i]);
        push.b[0] = static_cast<float>(internal.width);
        push.b[1] = static_cast<float>(internal.height);
        const VkImage scene_depth = msaa_image ? park_depth_image : depth_image;
        constexpr auto tests = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
        constexpr auto fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, co = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        if (!depth_read_only)
            image_barrier(cb, scene_depth, VK_IMAGE_ASPECT_DEPTH_BIT, tests | co, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, co, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        const auto draw = [&](VkImageView target, Extent size, VkPipeline stage_pipeline, std::size_t set, float stage, VkAttachmentLoadOp load) {
            VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            attachment.imageView = target;
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = load;
            attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
            info.renderArea = {{0, 0}, {size.width, size.height}};
            info.layerCount = 1;
            info.colorAttachmentCount = 1;
            info.pColorAttachments = &attachment;
            vkCmdBeginRendering(cb, &info);
            const VkViewport viewport{0.f, 0.f, static_cast<float>(size.width), static_cast<float>(size.height), 0.f, 1.f};
            const VkRect2D scissor{{0, 0}, {size.width, size.height}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, stage_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, dof_layout, 0, 1, &dof_sets[set], 0, nullptr);
            push.b[2] = stage;
            vkCmdPushConstants(cb, dof_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        };
        const auto half = [&](std::size_t target, std::size_t set, float stage) {
            image_barrier(cb, dof_images[target], VK_IMAGE_ASPECT_COLOR_BIT, fs, 0, VK_IMAGE_LAYOUT_UNDEFINED, co, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            draw(dof_views[target], dof_half, pipeline, set, stage, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
            image_barrier(cb, dof_images[target], VK_IMAGE_ASPECT_COLOR_BIT, co, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        };
        half(0, 0, 0.f); // the scene + the depth -> [0]
        half(1, 1, 1.f); // [0] -> [1]
        half(0, 2, 2.f); // [1] -> [0]
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                      co, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        draw(colour_view, {internal.width, internal.height}, composite, 1, 3.f, VK_ATTACHMENT_LOAD_OP_LOAD);
        if (!depth_read_only)
            image_barrier(cb, scene_depth, VK_IMAGE_ASPECT_DEPTH_BIT, fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL,
                          tests, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    }
    static bool invert4(const double* m, double* out) { // column-major 4 x 4 (cofactors)
        double inv[16];
        inv[0] = m[5]*m[10]*m[15] - m[5]*m[11]*m[14] - m[9]*m[6]*m[15] + m[9]*m[7]*m[14] + m[13]*m[6]*m[11] - m[13]*m[7]*m[10];
        inv[4] = -m[4]*m[10]*m[15] + m[4]*m[11]*m[14] + m[8]*m[6]*m[15] - m[8]*m[7]*m[14] - m[12]*m[6]*m[11] + m[12]*m[7]*m[10];
        inv[8] = m[4]*m[9]*m[15] - m[4]*m[11]*m[13] - m[8]*m[5]*m[15] + m[8]*m[7]*m[13] + m[12]*m[5]*m[11] - m[12]*m[7]*m[9];
        inv[12] = -m[4]*m[9]*m[14] + m[4]*m[10]*m[13] + m[8]*m[5]*m[14] - m[8]*m[6]*m[13] - m[12]*m[5]*m[10] + m[12]*m[6]*m[9];
        inv[1] = -m[1]*m[10]*m[15] + m[1]*m[11]*m[14] + m[9]*m[2]*m[15] - m[9]*m[3]*m[14] - m[13]*m[2]*m[11] + m[13]*m[3]*m[10];
        inv[5] = m[0]*m[10]*m[15] - m[0]*m[11]*m[14] - m[8]*m[2]*m[15] + m[8]*m[3]*m[14] + m[12]*m[2]*m[11] - m[12]*m[3]*m[10];
        inv[9] = -m[0]*m[9]*m[15] + m[0]*m[11]*m[13] + m[8]*m[1]*m[15] - m[8]*m[3]*m[13] - m[12]*m[1]*m[11] + m[12]*m[3]*m[9];
        inv[13] = m[0]*m[9]*m[14] - m[0]*m[10]*m[13] - m[8]*m[1]*m[14] + m[8]*m[2]*m[13] + m[12]*m[1]*m[10] - m[12]*m[2]*m[9];
        inv[2] = m[1]*m[6]*m[15] - m[1]*m[7]*m[14] - m[5]*m[2]*m[15] + m[5]*m[3]*m[14] + m[13]*m[2]*m[7] - m[13]*m[3]*m[6];
        inv[6] = -m[0]*m[6]*m[15] + m[0]*m[7]*m[14] + m[4]*m[2]*m[15] - m[4]*m[3]*m[14] - m[12]*m[2]*m[7] + m[12]*m[3]*m[6];
        inv[10] = m[0]*m[5]*m[15] - m[0]*m[7]*m[13] - m[4]*m[1]*m[15] + m[4]*m[3]*m[13] + m[12]*m[1]*m[7] - m[12]*m[3]*m[5];
        inv[14] = -m[0]*m[5]*m[14] + m[0]*m[6]*m[13] + m[4]*m[1]*m[14] - m[4]*m[2]*m[13] - m[12]*m[1]*m[6] + m[12]*m[2]*m[5];
        inv[3] = -m[1]*m[6]*m[11] + m[1]*m[7]*m[10] + m[5]*m[2]*m[11] - m[5]*m[3]*m[10] - m[9]*m[2]*m[7] + m[9]*m[3]*m[6];
        inv[7] = m[0]*m[6]*m[11] - m[0]*m[7]*m[10] - m[4]*m[2]*m[11] + m[4]*m[3]*m[10] + m[8]*m[2]*m[7] - m[8]*m[3]*m[6];
        inv[11] = -m[0]*m[5]*m[11] + m[0]*m[7]*m[9] + m[4]*m[1]*m[11] - m[4]*m[3]*m[9] - m[8]*m[1]*m[7] + m[8]*m[3]*m[5];
        inv[15] = m[0]*m[5]*m[10] - m[0]*m[6]*m[9] - m[4]*m[1]*m[10] + m[4]*m[2]*m[9] + m[8]*m[1]*m[6] - m[8]*m[2]*m[5];
        const double det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
        if (!(std::abs(det) > 1e-30)) return false;
        for (int i = 0; i < 16; ++i) out[i] = inv[i] / det;
        return true;
    }
    bool ao_on(const FrameParams& p, bool park_post) const {
        return p.ambient_occlusion.intensity > 0.f && p.ambient_occlusion.radius > 0.f && !park_post && !offscreen_swapped && p.map_view == MapView::lit &&
               ao_pipeline && ao_multiply_pipeline && ao_images[0] && ao_images[1] && (samples == VK_SAMPLE_COUNT_1_BIT || park_depth_image) &&
               host_lighting().ambient_occlusion;
    }
    // The passes, after the scene pass (its depth stored or resolved, now in DEPTH_ATTACHMENT_OPTIMAL): occlusion, the two blurs,
    // then colour_image multiplied by it. The depth is left read-only (the next frame's scene pass starts it from UNDEFINED).
    void record_ambient_occlusion(VkCommandBuffer cb, const FrameParams& p, VkExtent2D internal) {
        const VkImage scene_depth = msaa_image ? park_depth_image : depth_image;
        image_barrier(cb, scene_depth, VK_IMAGE_ASPECT_DEPTH_BIT, VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT |
                      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
        // the view-projection round the camera (its translation folded in: positions stay small)
        std::array<float, 16> vp{};
        {
            const auto& m = p.view_projection;
            const double c[3] = {p.camera_position.x, p.camera_position.y, p.camera_position.z};
            for (int i = 0; i < 16; ++i) vp[static_cast<std::size_t>(i)] = m[static_cast<std::size_t>(i)];
            for (int row = 0; row < 4; ++row)
                vp[static_cast<std::size_t>(12 + row)] = static_cast<float>(m[static_cast<std::size_t>(row)] * c[0] + m[static_cast<std::size_t>(4 + row)] * c[1] +
                                                                            m[static_cast<std::size_t>(8 + row)] * c[2] + m[static_cast<std::size_t>(12 + row)]);
        }
        struct { float vp[16]; float a[4]; float b[4]; } push{};
        std::memcpy(push.vp, vp.data(), sizeof push.vp);
        // HDRP's radius is the hemisphere's in metres; its largest on screen 40 pixels of a 1080-line image (scaled with the height)
        push.a[0] = std::clamp(p.ambient_occlusion.radius, 0.1f, 4.f);
        // (x 2.5: this hemisphere estimate occludes less than HDRP's horizon-based GTAO at the same intensity; matched by eye on
        // BigCity's corners, curbs and trees, research/SKATERXL_MAPS.md "Ambient occlusion")
        push.a[1] = std::clamp(p.ambient_occlusion.intensity, 0.f, 4.f) * 2.5f;
        static const float debug_intensity = [] { char* e = nullptr; std::size_t n = 0; float v = 0.f; if (_dupenv_s(&e, &n, "SKATE3_AO_INTENSITY") == 0 && e) v = static_cast<float>(std::atof(e)); std::free(e); return v; }();
        if (debug_intensity > 0.f) push.a[1] = debug_intensity;
        static bool said = false;
        if (!said) { said = true; std::cout << "AMBIENT_OCCLUSION drawn: radius " << push.a[0] << " m, intensity " << push.a[1] << ", " << ao_half.width << "x" << ao_half.height << '\n'; }
        push.a[2] = std::max(8.f, 80.f * static_cast<float>(internal.height) / 1080.f);
        push.a[3] = 80.f;
        push.b[0] = static_cast<float>(internal.width);
        push.b[1] = static_cast<float>(internal.height);
        push.b[3] = static_cast<float>(ao_frame_counter++ % 64u);
        const auto pass = [&](std::size_t target, std::size_t set, float stage) { // a half-size stage into ao_images[target]
            image_barrier(cb, ao_images[target], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            attachment.imageView = ao_views[target];
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
            info.renderArea = {{0, 0}, {ao_half.width, ao_half.height}};
            info.layerCount = 1;
            info.colorAttachmentCount = 1;
            info.pColorAttachments = &attachment;
            vkCmdBeginRendering(cb, &info);
            const VkViewport viewport{0.f, 0.f, static_cast<float>(ao_half.width), static_cast<float>(ao_half.height), 0.f, 1.f};
            const VkRect2D scissor{{0, 0}, {ao_half.width, ao_half.height}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ao_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ao_layout, 0, 1, &ao_sets[set], 0, nullptr);
            push.b[2] = stage;
            vkCmdPushConstants(cb, ao_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
            image_barrier(cb, ao_images[target], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                          VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        };
        // set 0 binds ao_images[1]: it is in a sampled layout whenever a stage draws with it (the first stage does not read it)
        image_barrier(cb, ao_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                      VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        pass(0, 0, 0.f); // occlusion -> [0]
        pass(1, 1, 1.f); // across: [0] -> [1]
        pass(0, 0, 2.f); // down: [1] -> [0]
        // the scene x the occlusion
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                      VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        VkRenderingAttachmentInfo scene{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        scene.imageView = colour_view;
        scene.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        scene.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        scene.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
        info.renderArea = {{0, 0}, internal};
        info.layerCount = 1;
        info.colorAttachmentCount = 1;
        info.pColorAttachments = &scene;
        vkCmdBeginRendering(cb, &info);
        const VkViewport viewport{0.f, 0.f, static_cast<float>(internal.width), static_cast<float>(internal.height), 0.f, 1.f};
        const VkRect2D scissor{{0, 0}, internal};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ao_multiply_pipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ao_layout, 0, 1, &ao_sets[1], 0, nullptr);
        push.b[2] = 3.f;
        vkCmdPushConstants(cb, ao_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, &push);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRendering(cb);
    }
    void destroy_park_postfx() {
        if (park_post_mapped) vkUnmapMemory(device, park_post_uniforms.memory);
        park_post_mapped = nullptr;
        destroy(park_post_uniforms);
        if (park_post_pipeline) vkDestroyPipeline(device, park_post_pipeline, nullptr);
        if (park_post_layout) vkDestroyPipelineLayout(device, park_post_layout, nullptr);
        if (park_post_pool) vkDestroyDescriptorPool(device, park_post_pool, nullptr);
        if (park_post_set_layout) vkDestroyDescriptorSetLayout(device, park_post_set_layout, nullptr);
        if (park_point_sampler) vkDestroySampler(device, park_point_sampler, nullptr);
        park_post_pipeline = VK_NULL_HANDLE;
    }
    // The targets (render size W x H: TU3's 1152 x 640 scene and offscreen targets; W/2 x H/2 its DOF target, InitBuffers_Xbox360
    // 827EBEF0) and the per-stage descriptor sets. Every binding of every set is in a sampled layout whenever its stage draws.
    void ensure_park_post_targets(Extent want) {
        if (!park_post_set_layout) return;
        park_post_half = {std::max(1u, want.width / 2), std::max(1u, want.height / 2)};
        for (std::size_t i = 0; i < park_post_images.size(); ++i)
            make_image(i == 0 ? want : park_post_half, render_format, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
                       VK_IMAGE_ASPECT_COLOR_BIT, park_post_images[i], park_post_memory[i], park_post_views[i]);
        if (samples != VK_SAMPLE_COUNT_1_BIT)
            make_image(want, depth_format, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                       VK_IMAGE_ASPECT_DEPTH_BIT, park_depth_image, park_depth_memory, park_depth_view); // (TRANSFER_SRC: ==== weather ==== its copy)
        const VkImageView depth = samples != VK_SAMPLE_COUNT_1_BIT ? park_depth_view : depth_view;
        const VkImageView sources[5][2] = {{colour_view, bloom_views[0]},
                                           {park_post_views[0], park_post_views[0]},
                                           {park_post_views[1], park_post_views[1]},
                                           {park_post_views[2], park_post_views[2]},
                                           {park_post_views[0], park_post_views[1]}};
        for (std::size_t s = 0; s < park_post_sets.size(); ++s) {
            const VkDescriptorImageInfo infos[4] = {{blur_sampler, sources[s][0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                                     {blur_sampler, sources[s][1], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
                                                     {park_point_sampler, depth, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL},
                                                     {blur_sampler, blur_views[1], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
            for (std::uint32_t b = 0; b < 4; ++b) {
                VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
                write.dstSet = park_post_sets[s];
                write.dstBinding = b;
                write.descriptorCount = 1;
                write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
                write.pImageInfo = &infos[b];
                vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            }
        }
        write_park_post_lut();
        park_prev_valid = false;
    }
    // ==== colour grade toggle ==== binding 5 of every park / ICE post set: the colour LUT (set_colour_lut / update_colour_lut replace it)
    void write_park_post_lut() {
        if (colour_lut_textures.empty()) return;
        const VkDescriptorImageInfo image{blur_sampler, colour_lut_textures.back().view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        for (const VkDescriptorSet set : park_post_sets) {
            if (!set) continue;
            VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            write.dstSet = set;
            write.dstBinding = 5;
            write.descriptorCount = 1;
            write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            write.pImageInfo = &image;
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
        }
    }
    // The characters' stencil-255 mark (park_char_mark.frag): single-sampled into the mark target, depth test GREATER_OR_EQUAL
    // (reverse-Z LESSEQUAL, 8307DDAC) against the scene's (resolved) depth, no depth write, unculled.
    VkPipeline make_park_char_mark_pipeline(const VkVertexInputBindingDescription& binding,
                                            std::span<const VkVertexInputAttributeDescription> attributes, VkPipelineLayout pipeline_layout) {
        VkShaderModule v = module(map_vert_spv), f = module(park_char_mark_frag_spv);
        VkPipelineShaderStageCreateInfo stages[2]{};
        stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, v, "main", nullptr};
        stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main", nullptr};
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        input.vertexBindingDescriptionCount = 1;
        input.pVertexBindingDescriptions = &binding;
        input.vertexAttributeDescriptionCount = static_cast<std::uint32_t>(attributes.size());
        input.pVertexAttributeDescriptions = attributes.data();
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
        raster.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = VK_FALSE;
        depth.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colour.attachmentCount = 1;
        colour.pAttachments = &blend;
        const VkDynamicState dynamic[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2;
        dyn.pDynamicStates = dynamic;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        const VkFormat attachment_format = render_format;
        rendering.pColorAttachmentFormats = &attachment_format;
        rendering.depthAttachmentFormat = depth_format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pDepthStencilState = &depth;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = pipeline_layout;
        VkPipeline pipeline = VK_NULL_HANDLE;
        const VkResult r = vkCreateGraphicsPipelines(device, map_pipeline_cache, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, v, nullptr);
        vkDestroyShaderModule(device, f, nullptr);
        check(r, "vkCreateGraphicsPipelines(park character mark)");
        return pipeline;
    }
    // Column-major 4 x 4 (Mat4's convention) in double: r = a * b, and the inverse (Gauss-Jordan, partial pivoting).
    static void park_multiply(const double* a, const double* b, double* r) {
        double t[16];
        for (int c = 0; c < 4; ++c)
            for (int row = 0; row < 4; ++row) {
                double s = 0.0;
                for (int k = 0; k < 4; ++k) s += a[k * 4 + row] * b[c * 4 + k];
                t[c * 4 + row] = s;
            }
        std::memcpy(r, t, sizeof t);
    }
    static bool park_invert(const double* m, double* out) {
        double a[4][8];
        for (int row = 0; row < 4; ++row)
            for (int c = 0; c < 4; ++c) { a[row][c] = m[c * 4 + row]; a[row][4 + c] = row == c ? 1.0 : 0.0; }
        for (int c = 0; c < 4; ++c) {
            int pivot = c;
            for (int row = c + 1; row < 4; ++row) if (std::abs(a[row][c]) > std::abs(a[pivot][c])) pivot = row;
            if (std::abs(a[pivot][c]) < 1e-300) return false;
            if (pivot != c) for (int k = 0; k < 8; ++k) std::swap(a[c][k], a[pivot][k]);
            const double inv = 1.0 / a[c][c];
            for (int k = 0; k < 8; ++k) a[c][k] *= inv;
            for (int row = 0; row < 4; ++row)
                if (row != c && a[row][c] != 0.0) {
                    const double f = a[row][c];
                    for (int k = 0; k < 8; ++k) a[row][k] -= f * a[c][k];
                }
        }
        for (int row = 0; row < 4; ++row)
            for (int c = 0; c < 4; ++c) out[c * 4 + row] = a[row][4 + c];
        return true;
    }
    // The frame's ParkPostFx uniform: the host's constants (FrameParams::park_postfx) plus
    // * f_DOFCameraInfoX / Y (SetParameters 827F3F30: splat(-(f n) / (f - n)), splat(f / (f - n))), here the depth encoding's (n, f);
    // * the blur matrices (SetParameters_MotionBlur 827F3418, R): Z maps the current frame's (u, v, depth, 1) (row vector) to the same
    //   world point's previous-frame uv, homogeneous: Z = E2 Pj^-1 C P^-1 Pj E1 with the camera matrices of this and the previous frame;
    //   M = Z - Z33 I; XXX = (M00, M01, -M03), YYY = (M10, M11, -M13), ZZZ = (M20, M21, -M23), WWW = (M30, M31, 0). HOST: Z is built from
    //   the port's own view_projection of this frame and of the host's previous-tick camera with this frame's projection
    //   (FrameParams::motion_previous_view_projection; else the previous drawn frame), the same mapping, its projection and pixel centres;
    // * f_sampleOffsets4x4_1 (InitWeights_DirBlur9Quadratic 827EB278, R): tap k = (t c / w, t s / h, q_k / sum q, t / w) with
    //   t = (k - 4) 0.2222222, q = 1 - t^2 + 0.05, c / s = cos / sin of the angle (|c| < 0.001 -> 0, |s| > 0.999 -> 1), w x h the
    //   DOF target; angle 0 for tap9dofMotionBlur, 1.5707964 for 0x699192F3 (827EE4D8).
    void write_park_post_uniform(const FrameParams& p) {
        ParkPostFxUniform u{};
        const ParkPostFxParams& pp = p.park_postfx;
        for (std::size_t i = 0; i < 17; ++i) std::memcpy(u.vfx[i], pp.visualfx[i].data(), sizeof u.vfx[i]);
        for (std::size_t i = 0; i < 6; ++i) std::memcpy(u.uber[i], pp.uber[i].data(), sizeof u.uber[i]);
        if (p.killed_it_mix > 0.f) // VisualFX_Animation 827F607C: both FxMatrix sets (near 7..9, far 10..12) lerp to the Killed It rows
            for (std::size_t set : {std::size_t{7}, std::size_t{10}})
                for (std::size_t r = 0; r < 3; ++r)
                    for (std::size_t k = 0; k < 4; ++k)
                        u.vfx[set + r][k] = pp.visualfx[set + r][k] + (p.killed_it_rows[r][k] - pp.visualfx[set + r][k]) * p.killed_it_mix;
        const double n = pp.near_plane, f = pp.far_plane, X = -(f * n) / (f - n), Y = f / (f - n);
        for (int k = 0; k < 4; ++k) { u.vfx[3][k] = static_cast<float>(X); u.vfx[4][k] = static_cast<float>(Y); }
        double vp[16], previous[16];
        for (int i = 0; i < 16; ++i) vp[i] = p.view_projection[static_cast<std::size_t>(i)];
        // The previous camera (827F3418 -> GetMatrixPrevious 827E1E30, R): the camera sim's previous tick at this frame's phase (the
        // host's FrameParams::motion_previous_view_projection). HOST fallback without one: the previous drawn frame.
        // The editor's GodHand camera (research/SHADOWS.md 10, R): the render-side hand-off 0x8288DF10 (Presentation::Update 0x8279E350,
        // once per render tick) passes it to CameraPresentation::SetICEMatrix 0x82530C68, which moves the previous call's matrix (+0xF60)
        // into +0xFA0 before storing the new one, and GetMatrixPrevious returns +0xFA0 while the shot-camera byte +0xF52 (set on the
        // editor's entry) is set: the previous drawn frame's camera, as this fallback. The entry also sets +0xF53, which makes the
        // first SetICEMatrix store the new matrix as its own previous: no blur on the frame the camera source changes (here: the host's
        // tick camera stops being drawn; HOST for the other host cameras).
        if (p.has_motion_previous)
            for (int i = 0; i < 16; ++i) previous[i] = p.motion_previous_view_projection[static_cast<std::size_t>(i)];
        else std::memcpy(previous, park_prev_valid && !park_prev_from_tick ? park_prev_view_projection.data() : vp, sizeof previous);
        park_prev_from_tick = p.has_motion_previous;
        std::copy(vp, vp + 16, park_prev_view_projection.begin());
        park_prev_valid = true;
        const double port_near = vp[14]; // perspective_reverse_z: clip.z = near (column 3, row 2 of P V)
        // A: (u, v, d, 1) -> (2u - 1, 2v - 1, port depth = near (d - Y) / X, 1); B: clip -> (uv w, z, w)
        double A[16]{}, B[16]{};
        A[0] = 2.0; A[12] = -1.0; A[5] = 2.0; A[13] = -1.0; A[10] = port_near / X; A[14] = -port_near * Y / X; A[15] = 1.0;
        B[0] = 0.5; B[12] = 0.5; B[5] = 0.5; B[13] = 0.5; B[10] = 1.0; B[15] = 1.0;
        double inverse[16], Q[16];
        if (port_near > 0.0 && park_invert(vp, inverse)) {
            park_multiply(inverse, A, Q);
            park_multiply(previous, Q, Q);
            park_multiply(B, Q, Q);
        } else {
            for (int i = 0; i < 16; ++i) Q[i] = i % 5 == 0 ? 1.0 : 0.0; // no usable camera: Z = I, M = 0 (no motion)
        }
        const auto Z = [&](int i, int j) { return Q[i * 4 + j]; }; // row-vector Z[i][j] = column-vector Q(row j, column i)
        const double z33 = Z(3, 3);
        const auto M = [&](int i, int j) { return Z(i, j) - (i == j ? z33 : 0.0); };
        const float xxx[4] = {float(M(0, 0)), float(M(0, 1)), float(-M(0, 3)), 0.f};
        const float yyy[4] = {float(M(1, 0)), float(M(1, 1)), float(-M(1, 3)), 0.f};
        const float zzz[4] = {float(M(2, 0)), float(M(2, 1)), float(-M(2, 3)), 0.f};
        const float www[4] = {float(M(3, 0)), float(M(3, 1)), 0.f, 0.f};
        std::memcpy(u.blur_xxx, xxx, sizeof xxx);
        std::memcpy(u.blur_yyy, yyy, sizeof yyy);
        std::memcpy(u.blur_www, www, sizeof www);
        std::memcpy(u.vfx[6], zzz, sizeof zzz);
        const auto taps = [&](float angle, float (*out)[4]) {
            float c = std::cos(angle), s = std::sin(angle);
            if (std::abs(c) < 0.00100000005f) c = 0.f;
            if (std::abs(s) > 0.999000013f) s = 1.f;
            const float iw = 1.f / static_cast<float>(park_post_half.width), ih = 1.f / static_cast<float>(park_post_half.height);
            float sum = 0.f;
            for (int k = 0; k < 9; ++k) {
                const float t = (static_cast<float>(k) - 4.f) * 0.222222224f;
                out[k][0] = t * c * iw;
                out[k][1] = t * s * ih;
                out[k][2] = (1.f - t * t) + 0.0500000007f;
                out[k][3] = t * iw;
                sum += out[k][2];
            }
            const float scale = 1.f / sum;
            for (int k = 0; k < 9; ++k) out[k][2] *= scale;
        };
        taps(0.f, u.taps_mb);
        taps(1.57079637f, u.taps_dof);
        const float adapter[4] = {float(X), float(Y), float(port_near), 0.f};
        std::memcpy(u.depth_adapter, adapter, sizeof adapter);
        const float texel[4] = {1.f / float(render_size.width), 1.f / float(render_size.height),
                                1.f / float(park_post_half.width), 1.f / float(park_post_half.height)};
        std::memcpy(u.texel, texel, sizeof texel);
        u.misc[0] = p.bloom.enabled ? 1.f : 0.f; // HOST: --no-bloom comparison
        std::memcpy(static_cast<char*>(park_post_mapped) + frame * park_postfx_uniform_stride, &u, sizeof u);
    }
    // Effect 0x100, effect 8, the edge pass (on the offscreen target) and the full uber, after record_bloom(composite = false);
    // colour_image (the scene, SHADER_READ_ONLY_OPTIMAL) receives the uber's result and ends in COLOR_ATTACHMENT_OPTIMAL.
    void record_park_postfx(VkCommandBuffer cb, const FrameParams& p, bool edge_pass) {
        const auto fs = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, colour = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
        const auto aspect = VK_IMAGE_ASPECT_COLOR_BIT;
        const std::uint32_t offset = static_cast<std::uint32_t>(frame * park_postfx_uniform_stride);
        const Extent full = render_size;
        auto begin = [&](VkImageView view, Extent extent, VkAttachmentLoadOp load) {
            VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            attachment.imageView = view;
            attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            attachment.loadOp = load;
            attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo info{VK_STRUCTURE_TYPE_RENDERING_INFO};
            info.renderArea = {{0, 0}, {extent.width, extent.height}};
            info.layerCount = 1;
            info.colorAttachmentCount = 1;
            info.pColorAttachments = &attachment;
            vkCmdBeginRendering(cb, &info);
            const VkViewport viewport{0.f, 0.f, float(extent.width), float(extent.height), 0.f, 1.f};
            const VkRect2D scissor{{0, 0}, {extent.width, extent.height}};
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
        };
        auto pass = [&](int stage, VkImage target, VkImageView view, Extent extent, bool keep_attachment) {
            image_barrier(cb, target, aspect, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, colour, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            begin(view, extent, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
            // w: ==== colour grade toggle ==== 1 = the uber stage grades with the colour LUT (an ICE frame: the Replay Editor's look)
            const bool grade = stage == 4 && p.ice_postfx && p.bloom.colour_grade && colour_grade_enabled && !colour_lut_textures.empty();
            const float push[4] = {float(extent.width), float(extent.height), float(stage), grade ? 1.f : 0.f};
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_post_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_post_layout, 0, 1, &park_post_sets[static_cast<std::size_t>(stage)], 1, &offset);
            vkCmdPushConstants(cb, park_post_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof push, push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
            if (!keep_attachment)
                image_barrier(cb, target, aspect, colour, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                              fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        };
        write_park_post_uniform(p);
        pass(0, park_post_images[0], park_post_views[0], full, false);           // effect 0x100: visualfx -> offscreen
        pass(1, park_post_images[1], park_post_views[1], park_post_half, false); // effect 8: motion_blur_dof_downsample
        pass(2, park_post_images[2], park_post_views[2], park_post_half, false); // tap9dofMotionBlur (angle 0)
        pass(3, park_post_images[1], park_post_views[1], park_post_half, false); // 0x699192F3 (angle pi / 2)
        if (edge_pass) {
            // 0x200 (827F7928): postfx_edgedetectstencilPS on the offscreen target (park_edge.frag, additive = source + edge colour),
            // after effect 8, so the DOF target holds no edge colour (TU3's order).
            image_barrier(cb, park_post_images[0], aspect, fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
                          colour, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            begin(park_post_views[0], full, VK_ATTACHMENT_LOAD_OP_LOAD);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_edge_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, blur_layout, 0, 1, &blur_sets[1], 0, nullptr); // the mark
            // the same f_EdgeOffset / f_HighlightColour as the set-21 edge pass in draw_frame (HOST: scaled with the internal height)
            const float edge = std::max(1.f, std::round(p.park_items.edge_pixels * static_cast<float>(full.height) / 720.f));
            const auto& oc = p.park_items.outline_colour;
            const float edge_push[8] = {edge, edge, 0.f, 0.f, oc[0], oc[1], oc[2], oc[3]};
            vkCmdPushConstants(cb, blur_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof edge_push, edge_push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
            image_barrier(cb, park_post_images[0], aspect, colour, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          fs, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        pass(4, colour_image, colour_view, full, true);                          // ApplyUber: postfx_uberPS -> the frame
    }
    void create_blur_pipeline() {
        VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device, &sampler, nullptr, &blur_sampler), "vkCreateSampler(FE blur)");
        const VkDescriptorSetLayoutBinding binding{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 1;
        set_info.pBindings = &binding;
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &blur_set_layout), "vkCreateDescriptorSetLayout(FE blur)");
        const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        pool_info.maxSets = 3;
        pool_info.poolSizeCount = 1;
        pool_info.pPoolSizes = &size;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &blur_pool), "vkCreateDescriptorPool(FE blur)");
        const std::array<VkDescriptorSetLayout, 3> layouts{blur_set_layout, blur_set_layout, blur_set_layout};
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = blur_pool;
        allocate.descriptorSetCount = 3;
        allocate.pSetLayouts = layouts.data();
        std::array<VkDescriptorSet, 3> sets{};
        check(vkAllocateDescriptorSets(device, &allocate, sets.data()), "vkAllocateDescriptorSets(FE blur)");
        blur_sets = {sets[0], sets[1]};
        present_set = sets[2]; // the presentation upscale shares the layout
        const VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) * 24}; // blur.frag's BlurPush (+ the marker noise)
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &blur_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &range;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &blur_layout), "vkCreatePipelineLayout(FE blur)");
        blur_pipeline = make_fullscreen_pipeline(blur_frag_spv, render_format, "FE blur");
        park_edge_pipeline = make_fullscreen_pipeline(park_edge_frag_spv, render_format, "skate.Park edge", true);
        // The masked FE blur: the scene copy and the stencil-128 mark (ensure_render_targets writes the set).
        const VkDescriptorSetLayoutBinding masked[2] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
                                                        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        VkDescriptorSetLayoutCreateInfo masked_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        masked_info.bindingCount = 2;
        masked_info.pBindings = masked;
        check(vkCreateDescriptorSetLayout(device, &masked_info, nullptr, &masked_blur_set_layout), "vkCreateDescriptorSetLayout(masked FE blur)");
        const VkDescriptorPoolSize masked_size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2};
        VkDescriptorPoolCreateInfo masked_pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        masked_pool.maxSets = 1;
        masked_pool.poolSizeCount = 1;
        masked_pool.pPoolSizes = &masked_size;
        check(vkCreateDescriptorPool(device, &masked_pool, nullptr, &masked_blur_pool), "vkCreateDescriptorPool(masked FE blur)");
        VkDescriptorSetAllocateInfo masked_allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        masked_allocate.descriptorPool = masked_blur_pool;
        masked_allocate.descriptorSetCount = 1;
        masked_allocate.pSetLayouts = &masked_blur_set_layout;
        check(vkAllocateDescriptorSets(device, &masked_allocate, &masked_blur_set), "vkAllocateDescriptorSets(masked FE blur)");
        VkPipelineLayoutCreateInfo masked_layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        masked_layout_info.setLayoutCount = 1;
        masked_layout_info.pSetLayouts = &masked_blur_set_layout;
        masked_layout_info.pushConstantRangeCount = 1;
        masked_layout_info.pPushConstantRanges = &range;
        check(vkCreatePipelineLayout(device, &masked_layout_info, nullptr, &masked_blur_layout), "vkCreatePipelineLayout(masked FE blur)");
        masked_blur_pipeline = make_fullscreen_pipeline(blur_masked_frag_spv, render_format, "masked FE blur", false, masked_blur_layout);
        // The fisheye final pass (fisheye.frag): the scene copy and the vignette gradient, f_VignetteUVOffset / f_Fisheye_Warp / f_bTint.
        const VkDescriptorSetLayoutBinding fisheye[2] = {{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
                                                         {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        VkDescriptorSetLayoutCreateInfo fisheye_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        fisheye_info.bindingCount = 2;
        fisheye_info.pBindings = fisheye;
        check(vkCreateDescriptorSetLayout(device, &fisheye_info, nullptr, &fisheye_set_layout), "vkCreateDescriptorSetLayout(fisheye)");
        const VkDescriptorPoolSize fisheye_size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2};
        VkDescriptorPoolCreateInfo fisheye_pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        fisheye_pool_info.maxSets = 1;
        fisheye_pool_info.poolSizeCount = 1;
        fisheye_pool_info.pPoolSizes = &fisheye_size;
        check(vkCreateDescriptorPool(device, &fisheye_pool_info, nullptr, &fisheye_pool), "vkCreateDescriptorPool(fisheye)");
        VkDescriptorSetAllocateInfo fisheye_allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        fisheye_allocate.descriptorPool = fisheye_pool;
        fisheye_allocate.descriptorSetCount = 1;
        fisheye_allocate.pSetLayouts = &fisheye_set_layout;
        check(vkAllocateDescriptorSets(device, &fisheye_allocate, &fisheye_set), "vkAllocateDescriptorSets(fisheye)");
        const VkPushConstantRange fisheye_range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) * 12};
        VkPipelineLayoutCreateInfo fisheye_layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        fisheye_layout_info.setLayoutCount = 1;
        fisheye_layout_info.pSetLayouts = &fisheye_set_layout;
        fisheye_layout_info.pushConstantRangeCount = 1;
        fisheye_layout_info.pPushConstantRanges = &fisheye_range;
        check(vkCreatePipelineLayout(device, &fisheye_layout_info, nullptr, &fisheye_layout), "vkCreatePipelineLayout(fisheye)");
        fisheye_pipeline = make_fullscreen_pipeline(fisheye_frag_spv, render_format, "fisheye", false, fisheye_layout);
        { // ==== replay studio ==== the replay look (replay_fx.frag): the scene copy, the LUT, the overlay; 20 floats pushed
            VkDescriptorSetLayoutBinding fx_bindings[3]{};
            for (std::uint32_t i = 0; i < 3; ++i) fx_bindings[i] = {i, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
            VkDescriptorSetLayoutCreateInfo fx_set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            fx_set_info.bindingCount = 3;
            fx_set_info.pBindings = fx_bindings;
            check(vkCreateDescriptorSetLayout(device, &fx_set_info, nullptr, &replay_fx_set_layout), "vkCreateDescriptorSetLayout(replay fx)");
            const VkDescriptorPoolSize fx_size{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 3};
            VkDescriptorPoolCreateInfo fx_pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
            fx_pool_info.maxSets = 1;
            fx_pool_info.poolSizeCount = 1;
            fx_pool_info.pPoolSizes = &fx_size;
            check(vkCreateDescriptorPool(device, &fx_pool_info, nullptr, &replay_fx_pool), "vkCreateDescriptorPool(replay fx)");
            VkDescriptorSetAllocateInfo fx_allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            fx_allocate.descriptorPool = replay_fx_pool;
            fx_allocate.descriptorSetCount = 1;
            fx_allocate.pSetLayouts = &replay_fx_set_layout;
            check(vkAllocateDescriptorSets(device, &fx_allocate, &replay_fx_set), "vkAllocateDescriptorSets(replay fx)");
            const VkPushConstantRange fx_range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float) * 20};
            VkPipelineLayoutCreateInfo fx_layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
            fx_layout_info.setLayoutCount = 1;
            fx_layout_info.pSetLayouts = &replay_fx_set_layout;
            fx_layout_info.pushConstantRangeCount = 1;
            fx_layout_info.pPushConstantRanges = &fx_range;
            check(vkCreatePipelineLayout(device, &fx_layout_info, nullptr, &replay_fx_layout), "vkCreatePipelineLayout(replay fx)");
            replay_fx_pipeline = make_fullscreen_pipeline(replay_fx_frag_spv, render_format, "replay fx", false, replay_fx_layout);
        }
    }

    // Full-screen triangle (blur.vert) running `fs` into one `format` attachment with
    // blur_layout and no blending: the FE blur passes and the presentation upscale.
    // additive: colour ONE + ONE, alpha kept (the skate.Park edge pass: source + edge colour).
    VkPipeline make_fullscreen_pipeline(std::span<const std::uint32_t> fs, VkFormat format, const char* what, bool additive = false,
                                        VkPipelineLayout pipeline_layout = VK_NULL_HANDLE) {
        const std::string name = std::string("(") + what + ')';
        auto module = [&](std::span<const std::uint32_t> code) {
            VkShaderModuleCreateInfo m{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
            m.codeSize = code.size_bytes();
            m.pCode = code.data();
            VkShaderModule out;
            check(vkCreateShaderModule(device, &m, nullptr, &out), ("vkCreateShaderModule" + name).c_str());
            return out;
        };
        const VkShaderModule v = module(blur_vert_spv), f = module(fs);
        VkPipelineShaderStageCreateInfo stages[2]{};
        for (auto& stage : stages) { stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; stage.pName = "main"; }
        stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
        stages[0].module = v;
        stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
        stages[1].module = f;
        VkPipelineVertexInputStateCreateInfo input{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        VkPipelineInputAssemblyStateCreateInfo assembly{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
        assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
        VkPipelineViewportStateCreateInfo viewport{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
        viewport.viewportCount = viewport.scissorCount = 1;
        VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
        raster.polygonMode = VK_POLYGON_MODE_FILL;
        raster.cullMode = VK_CULL_MODE_NONE;
        raster.lineWidth = 1.f;
        VkPipelineMultisampleStateCreateInfo msaa{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
        msaa.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
        VkPipelineColorBlendAttachmentState blend{};
        blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
        if (additive) {
            blend.blendEnable = VK_TRUE;
            blend.srcColorBlendFactor = blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blend.colorBlendOp = blend.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        VkPipelineColorBlendStateCreateInfo colour{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
        colour.attachmentCount = 1;
        colour.pAttachments = &blend;
        const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
        VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
        dyn.dynamicStateCount = 2;
        dyn.pDynamicStates = dynamic;
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO};
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachmentFormats = &format;
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &rendering;
        info.stageCount = 2;
        info.pStages = stages;
        info.pVertexInputState = &input;
        info.pInputAssemblyState = &assembly;
        info.pViewportState = &viewport;
        info.pRasterizationState = &raster;
        info.pMultisampleState = &msaa;
        info.pColorBlendState = &colour;
        info.pDynamicState = &dyn;
        info.layout = pipeline_layout ? pipeline_layout : blur_layout;
        VkPipeline pipeline = VK_NULL_HANDLE;
        const VkResult r = vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &info, nullptr, &pipeline);
        vkDestroyShaderModule(device, v, nullptr);
        vkDestroyShaderModule(device, f, nullptr);
        check(r, ("vkCreateGraphicsPipelines" + name).c_str());
        return pipeline;
    }

    // SKATE3_SHADER_STATS=1: "SHADER_STATS fs_words=<n> off=<s3_frame_off> <stage>: <statistic>=<value> ..." per executable of `pipeline`.
    void print_shader_stats(VkPipeline pipeline, std::size_t fs_words, std::uint32_t spec_off = 0) const {
        VkPipelineInfoKHR which{VK_STRUCTURE_TYPE_PIPELINE_INFO_KHR};
        which.pipeline = pipeline;
        std::uint32_t count = 0;
        if (get_pipeline_executables(device, &which, &count, nullptr) != VK_SUCCESS) return;
        std::vector<VkPipelineExecutablePropertiesKHR> executables(count, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_PROPERTIES_KHR});
        if (get_pipeline_executables(device, &which, &count, executables.data()) != VK_SUCCESS) return;
        std::ostringstream report; // one write: the map pipelines are compiled on several threads at once
        for (std::uint32_t e = 0; e < count; ++e) {
            VkPipelineExecutableInfoKHR exe{VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_INFO_KHR};
            exe.pipeline = pipeline;
            exe.executableIndex = e;
            std::uint32_t n = 0;
            if (get_pipeline_statistics(device, &exe, &n, nullptr) != VK_SUCCESS) continue;
            std::vector<VkPipelineExecutableStatisticKHR> values(n, {VK_STRUCTURE_TYPE_PIPELINE_EXECUTABLE_STATISTIC_KHR});
            if (get_pipeline_statistics(device, &exe, &n, values.data()) != VK_SUCCESS) continue;
            report << "SHADER_STATS fs_words=" << fs_words << " off=0x" << std::hex << spec_off << std::dec << ' ' << executables[e].name << ':';
            for (const auto& v : values) {
                report << ' ' << v.name << '=';
                switch (v.format) {
                case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_BOOL32_KHR: report << (v.value.b32 ? "true" : "false"); break;
                case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_INT64_KHR: report << v.value.i64; break;
                case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_UINT64_KHR: report << v.value.u64; break;
                case VK_PIPELINE_EXECUTABLE_STATISTIC_FORMAT_FLOAT64_KHR: report << v.value.f64; break;
                default: report << '?';
                }
            }
            report << '\n';
        }
        static std::mutex print_lock;
        std::lock_guard lock(print_lock);
        std::cout << report.str() << std::flush;
    }

    // One retail blur pass: `source` (shader-read) into `target` (colour attachment).
    void blur_pass(VkCommandBuffer cb, VkDescriptorSet source, VkImageView target, VkExtent2D size,
                   float step_u, float step_v, const float tint[4], bool masked = false, const ScreenBlur* noise = nullptr) {
        VkRenderingAttachmentInfo attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        attachment.imageView = target;
        attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, size};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &attachment;
        vkCmdBeginRendering(cb, &rendering);
        const VkViewport viewport{0.f, 0.f, static_cast<float>(size.width), static_cast<float>(size.height), 0.f, 1.f};
        const VkRect2D scissor{{0, 0}, size};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);
        const VkPipelineLayout pass_layout = masked ? masked_blur_layout : blur_layout;
        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, masked ? masked_blur_pipeline : blur_pipeline);
        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pass_layout, 0, 1, &source, 0, nullptr);
        float push[24] = {step_u, step_v, 0.f, 0.f, tint[0], tint[1], tint[2], tint[3]};
        if (noise && noise->noise && !masked) { // blur.frag noise_fade (z = on), noise_p1, noise_p2, noise_scroll
            push[8] = noise->noise_fade[0]; push[9] = noise->noise_fade[1]; push[10] = 1.f;
            for (int i = 0; i < 4; ++i) {
                push[12 + i] = noise->noise_p1[i]; push[16 + i] = noise->noise_p2[i]; push[20 + i] = noise->noise_scroll[i];
            }
        }
        // The masked layout keeps its 8-float range; blur_layout takes the full BlurPush.
        vkCmdPushConstants(cb, pass_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, masked ? sizeof(float) * 8 : sizeof push, push);
        vkCmdDraw(cb, 3, 1, 0, 0);
        vkCmdEndRendering(cb);
    }


    void destroy_ui() {
        destroy_ui_pipelines();
        for (Texture& t : ui_textures) destroy_image(t.image, t.memory, t.view);
        ui_textures.clear();
    }
    // ==== loading frames ==== everything of the UI but its images: the pipelines, layouts, descriptor sets and samplers
    void destroy_ui_pipelines() {
        ui_descriptor_count = 0;
        for (VkPipeline* p : {&ribbon_blend, &ribbon_add, &particle_pipeline, &gizmo_pipeline, &overlay_pipeline, &ribbon_mark_pipeline,
                              &ribbon_spline_pipelines[0][0],
                              &ribbon_spline_pipelines[0][1], &ribbon_spline_pipelines[1][0], &ribbon_spline_pipelines[1][1]}) {
            if (*p) vkDestroyPipeline(device, *p, nullptr);
            *p = VK_NULL_HANDLE;
        }
        if (ribbon_layout) vkDestroyPipelineLayout(device, ribbon_layout, nullptr);
        ribbon_layout = VK_NULL_HANDLE;
        if (ribbon_spline_layout) vkDestroyPipelineLayout(device, ribbon_spline_layout, nullptr);
        ribbon_spline_layout = VK_NULL_HANDLE;
        for (VkPipeline* p : {&ribbon_spline_vs_pipelines[0][0], &ribbon_spline_vs_pipelines[0][1], &ribbon_spline_vs_pipelines[1][0],
                              &ribbon_spline_vs_pipelines[1][1], &ribbon_spline_vs_mark_pipeline, &ribbon_tube_pipeline, &ribbon_tube_bloom_pipeline, &neon_path_pipeline,
                              &neon_path_bloom_pipeline, &label_pipeline}) {
            if (*p) vkDestroyPipeline(device, *p, nullptr);
            *p = VK_NULL_HANDLE;
        }
        if (ribbon_spline_vs_layout) vkDestroyPipelineLayout(device, ribbon_spline_vs_layout, nullptr);
        ribbon_spline_vs_layout = VK_NULL_HANDLE;
        if (neon_path_layout) vkDestroyPipelineLayout(device, neon_path_layout, nullptr);
        neon_path_layout = VK_NULL_HANDLE;
        if (spline_block_pool) vkDestroyDescriptorPool(device, spline_block_pool, nullptr); // frees spline_block_sets
        spline_block_pool = VK_NULL_HANDLE;
        spline_block_sets.fill(VK_NULL_HANDLE);
        if (spline_block_set_layout) vkDestroyDescriptorSetLayout(device, spline_block_set_layout, nullptr);
        spline_block_set_layout = VK_NULL_HANDLE;
        if (ui_pipeline) vkDestroyPipeline(device, ui_pipeline, nullptr);
        for (const auto& [format, pipeline] : ui_format_pipelines) if (pipeline) vkDestroyPipeline(device, pipeline, nullptr); // ==== TAS tools ====
        ui_format_pipelines.clear();
        if (ui_layout) vkDestroyPipelineLayout(device, ui_layout, nullptr);
        if (ui_pool) vkDestroyDescriptorPool(device, ui_pool, nullptr);
        if (ui_set_layout) vkDestroyDescriptorSetLayout(device, ui_set_layout, nullptr);
        ui_pipeline = VK_NULL_HANDLE;
        ui_layout = VK_NULL_HANDLE;
        ui_pool = VK_NULL_HANDLE;
        ui_set_layout = VK_NULL_HANDLE;
        ui_set = VK_NULL_HANDLE;
        for (VkSampler& sampler : ui_samplers) {
            if (sampler) vkDestroySampler(device, sampler, nullptr);
            sampler = VK_NULL_HANDLE;
        }
    }
    // Driver cache is optional and private. Only the joined map compiler uses it.
    // Validate the envelope and Vulkan device/driver UUID before giving data back
    // to the driver. Never make a cache read/write failure prevent loading.
    static std::uint64_t cache_hash(std::span<const char> data) {
        std::uint64_t h=14695981039346656037ull;
        for(unsigned char b:data){h^=b;h*=1099511628211ull;}return h;
    }
    static constexpr std::uint64_t map_cache_limit=512ull*1024*1024;
    std::filesystem::path map_cache_path() const {
        // Keep obsolete shader builds out of the current cache. A valid Vulkan
        // UUID alone does not stop unused older shader variants filling it.
        const auto hash_words=[](std::span<const std::uint32_t> words){return cache_hash(std::span<const char>(reinterpret_cast<const char*>(words.data()),words.size()*sizeof(std::uint32_t)));};
        // Keyed by every map shader variant: the world vertex / fragment pair and the character fragment shader (map.vert is the first key).
        std::uint64_t variants=14695981039346656037ull;
        for(const auto words:{std::span<const std::uint32_t>(map_world_vert_spv),map_world_frag(),map_character_frag()}){variants^=hash_words(words);variants*=1099511628211ull;}
        VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(physical,&props);
        // The enabled device features are part of the driver's pipeline key: a BC-enabled device (world textures) misses every entry a
        // device without it saved, and the driver did not add the new pipelines to the shared blob (2 s per load, 2026-11-10).
        return std::filesystem::path("local/cache")/("vulkan-map-"+std::to_string(hash_words(map_vert_spv))+"-"+std::to_string(variants)+"-"+std::to_string(props.vendorID)+"-"+std::to_string(props.deviceID)+"-"+std::to_string(props.driverVersion)+(bc_supported?"-bc":"")
                                                     +(map_fixed_slots?"-L"+std::to_string(map_fixed_slots)+"x"+std::to_string(map_fixed_cubes):std::string())
                                                     +(pipeline_libraries?"-lib":"")+".cache"); // ==== shader libraries ==== another feature set: its own file
    }
    // ==== shader caches ==== (shader_cache_files.hpp) the map caches of older builds / drivers and dead .tmp saves go, once a run
    // (the first load); the current file and the most recently used other one (within a week) stay. Never fails a load.
    static void remove_stale_map_caches(const std::filesystem::path& current) {
        try {
            const auto dir=current.parent_path();
            const auto now=std::filesystem::file_time_type::clock::now();
            std::vector<skate3::render::ShaderCacheFile> files;
            std::error_code walk;
            for(skate3::io::directory_iterator it(dir,walk),end;!walk&&it!=end;it.increment(walk))
                if(it->is_regular_file())files.push_back({it->path().filename().string(),std::chrono::duration_cast<std::chrono::seconds>(now-it->last_write_time()).count()});
            std::uintmax_t bytes=0;std::size_t removed=0;
            for(const auto& name:skate3::render::stale_shader_caches(std::move(files),current.filename().string())) {
                std::error_code size_error,remove_error;
                const auto size=skate3::io::file_size(dir/name,size_error);
                if(skate3::io::remove(dir/name,remove_error)){++removed;if(!size_error)bytes+=size;}
            }
            if(removed)std::cout<<"LOADING pipeline_cache removed "<<removed<<" old file(s), "<<bytes/(1024*1024)<<" MB\n";
        }catch(...){}
    }
    void load_map_pipeline_cache() {
        if(map_pipeline_cache)return;
        std::vector<char> data;
        constexpr std::uint64_t magic=0x3148434143333353ull;
        remove_stale_map_caches(map_cache_path());
        try {
            skate3::io::ifstream file(map_cache_path(),std::ios::binary|std::ios::ate);
            const auto size=file?static_cast<std::streamoff>(file.tellg()):0;
            if(size>=static_cast<std::streamoff>(24+sizeof(VkPipelineCacheHeaderVersionOne))&&static_cast<std::uint64_t>(size-24)<=map_cache_limit) {
                std::array<std::uint64_t,3> envelope{};file.seekg(0);
                file.read(reinterpret_cast<char*>(envelope.data()),24);
                if(envelope[0]==magic&&envelope[1]==static_cast<std::uint64_t>(size-24)) {
                    data.resize(static_cast<std::size_t>(size-24));file.read(data.data(),static_cast<std::streamsize>(data.size()));
                    VkPipelineCacheHeaderVersionOne header{};std::memcpy(&header,data.data(),sizeof(header));
                    VkPhysicalDeviceProperties props{};vkGetPhysicalDeviceProperties(physical,&props);
                    if(!file||cache_hash(data)!=envelope[2]||header.headerSize!=sizeof(header)||
                       header.headerVersion!=VK_PIPELINE_CACHE_HEADER_VERSION_ONE||header.vendorID!=props.vendorID||header.deviceID!=props.deviceID||
                       std::memcmp(header.pipelineCacheUUID,props.pipelineCacheUUID,VK_UUID_SIZE)!=0)data.clear();
                }
            }
        }catch(...){data.clear();}
        VkPipelineCacheCreateInfo info{VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO};
        info.initialDataSize=data.size();info.pInitialData=data.empty()?nullptr:data.data();
        auto result=vkCreatePipelineCache(device,&info,nullptr,&map_pipeline_cache);
        if(result!=VK_SUCCESS&&!data.empty()) {data.clear();info.initialDataSize=0;info.pInitialData=nullptr;result=vkCreatePipelineCache(device,&info,nullptr,&map_pipeline_cache);}
        if(result!=VK_SUCCESS)map_pipeline_cache=VK_NULL_HANDLE;
        if(!data.empty()&&map_pipeline_cache) { // ==== shader caches ==== its time is its last use (remove_stale_map_caches keeps the newest)
            std::error_code ec;skate3::io::last_write_time(map_cache_path(),std::filesystem::file_time_type::clock::now(),ec);
        }
        std::cout<<"LOADING pipeline_cache bytes="<<data.size()<<" enabled="<<(map_pipeline_cache!=VK_NULL_HANDLE)<<'\n';
    }
    // (==== compile slots ==== several compiles end on their own threads: one writer at a time. The driver's cache object is
    // internally synchronized, so its data is read while other compiles add to it.)
    std::mutex map_cache_save_lock;
    void save_map_pipeline_cache() {
        if(!map_pipeline_cache)return;
        const std::lock_guard save_lock(map_cache_save_lock);
        try {
            std::size_t size=0;
            if(vkGetPipelineCacheData(device,map_pipeline_cache,&size,nullptr)!=VK_SUCCESS)return;
            if(size>map_cache_limit){std::cout<<"LOADING pipeline_cache not saved: bytes="<<size<<" limit="<<map_cache_limit<<'\n';return;}
            std::vector<char> data(size);
            if(vkGetPipelineCacheData(device,map_pipeline_cache,&size,data.data())!=VK_SUCCESS)return;
            data.resize(size);
            const std::array<std::uint64_t,3> envelope{0x3148434143333353ull,size,cache_hash(data)};
            {std::error_code dir_error;skate3::io::create_directories("local/cache",dir_error);if(dir_error)return;} // ==== dev setup ==== your machine's caches: local/cache
            const auto destination=map_cache_path();
            auto temp=destination;temp+="."+std::to_string(GetCurrentProcessId())+".tmp";
            {skate3::io::ofstream file(temp,std::ios::binary|std::ios::trunc);file.write(reinterpret_cast<const char*>(envelope.data()),24);file.write(data.data(),static_cast<std::streamsize>(size));file.close();if(!file)return;}
            if(!MoveFileExW(skate3::io::long_path(temp).c_str(),skate3::io::long_path(destination).c_str(),MOVEFILE_REPLACE_EXISTING)) {std::error_code ec;skate3::io::remove(temp,ec);}
            else std::cout<<"LOADING pipeline_cache saved bytes="<<size<<'\n';
        }catch(...){ /* Optional optimization; no gameplay dependency. */ }
    }

    // A map texture leaves its slot: kept for the next upload that asks for the same pixels (retained_textures, upload_textures)
    // when `cache` and it carries them, destroyed otherwise. The device is idle.
    void retire_map_texture(Texture& t,bool cache) {
        if(cache&&t.original_pixels&&t.allocation_bytes<=retained_texture_limit){
            while(!retained_textures.empty()&&retained_texture_bytes+t.allocation_bytes>retained_texture_limit){
                auto old=retained_textures.begin();retained_texture_bytes-=old->second.allocation_bytes;
                destroy_map_image(old->second);retained_textures.erase(old);
            }
            const auto& pixels=*t.original_pixels;
            retained_texture_bytes+=t.allocation_bytes;
            t.live_serial=0;
            retained_textures.emplace(TextureCacheKey{pixels.name,pixels.width,pixels.height},std::move(t));t={};
        }else destroy_map_image(t);
    }
    void destroy_visual_map(const std::function<void()>& progress={},bool keep_pipelines=false,bool cache_textures=false) {
        for (auto& pipeline : paint_emission_pipelines) {
            if (pipeline) vkDestroyPipeline(device,pipeline,nullptr);
            pipeline = VK_NULL_HANDLE;
        }
        paint_emission_ranges.clear();
        if(!keep_pipelines){
        retire_map_variants(); // ==== frame feature variants ==== (the members are the base set again)
        destroy_map_pipeline(map_opaque_pipeline);
        destroy_map_pipeline(map_blend_pipeline);
        destroy_map_pipeline(map_blend_add_pipeline); // ==== glow cards ==== (the base set's)
        map_blend_add_pipeline = VK_NULL_HANDLE;
        destroy_map_pipeline(char_opaque_pipeline);
        destroy_map_pipeline(char_blend_pipeline);
        destroy_map_pipeline(char_blend_depth_pipeline);
        char_opaque_pipeline = char_blend_pipeline = char_blend_depth_pipeline = VK_NULL_HANDLE;
        destroy_map_pipeline(hair_back_faces);
        destroy_map_pipeline(hair_front_faces);
        destroy_map_pipeline(park_foreground_pipeline);
        destroy_map_pipeline(park_mask_pipeline);
        destroy_map_pipeline(park_char_mark_pipeline);
        park_char_mark_pipeline = VK_NULL_HANDLE;
        destroy_map_pipeline(dmo_ghost_depth_pipeline); // ==== DMO ghost ====
        destroy_map_pipeline(dmo_ghost_blend_pipeline);
        dmo_ghost_depth_pipeline = dmo_ghost_blend_pipeline = VK_NULL_HANDLE;
        destroy_map_pipeline(reflect_pipeline); // HOST mod Live Reflections
        reflect_pipeline = VK_NULL_HANDLE;
        destroy_map_pipeline(depth_prepass_pipeline); // ==== optimize ==== / ==== performance mode ====
        depth_prepass_pipeline = VK_NULL_HANDLE;
        forget_map_layout(map_layout);
        if (map_layout) vkDestroyPipelineLayout(device, map_layout, nullptr);
        if (map_set_layout) vkDestroyDescriptorSetLayout(device, map_set_layout, nullptr);
        map_opaque_pipeline = map_blend_pipeline = VK_NULL_HANDLE;
        hair_back_faces=hair_front_faces=VK_NULL_HANDLE;
        park_foreground_pipeline=park_mask_pipeline=VK_NULL_HANDLE;
        map_layout = VK_NULL_HANDLE;
        map_set_layout = VK_NULL_HANDLE;
        map_texture_capacity=map_cube_capacity=0;
        }
        if (map_pool) vkDestroyDescriptorPool(device, map_pool, nullptr);
        map_pool = VK_NULL_HANDLE;
        map_set = VK_NULL_HANDLE;
        map_sets.fill(VK_NULL_HANDLE);
        animated_decals.clear();
        video_screen = 0;
        for (auto& staging : animated_staging) destroy(staging);
        destroy_streamed_textures(); // callers waited for the device
        map_texture_bytes = 0;
        // Map descriptors/pipelines are detached above; the loader draws only its
        // separate UI atlas. Yield while retiring thousands of old allocations.
        auto last=std::chrono::steady_clock::now();
        live_model = {}; // ==== live looks ====
        for (Texture& t : textures) {
            retire_map_texture(t,cache_textures);
            if(progress&&std::chrono::steady_clock::now()-last>=std::chrono::milliseconds(8)) {
                progress();last=std::chrono::steady_clock::now();
            }
        }
        textures.clear();
        for (Texture& t : cube_textures) destroy_image(t.image, t.memory, t.view);
        cube_textures.clear();
        for (VkSampler& s : samplers) {
            if (s) vkDestroySampler(device, s, nullptr);
            s = VK_NULL_HANDLE;
        }
        blend_triangles.clear();
        for (Buffer& b : sorted_blend) destroy(b);
        for (Buffer& b : map_indirect) destroy(b);
        map_indirect_mapped = {};
        for (Buffer& b : reflect_indirect) destroy(b);
        reflect_indirect_mapped = {};
        map_opaque_clusters.clear(); map_blend_clusters.clear(); map_opaque_groups.clear(); map_blend_groups.clear();
        map_curtains.clear(); anti_frustums.clear();
        map_residency = {}; residency_frame = {}; map_residency_on = false; world_shadow_resident.clear();
        actor_instance_runs.clear(); player_shadow_runs.clear(); actor_excluded_scene.clear(); for (auto& t : actor_excluded_tile) t.clear();
        map_opaque_visible = {}; map_blend_visible = {};
        map_blend_drawn = 0; map_islands = false;
        destroy(map_vertices);
        ++map_geometry_generation; world_shadow_kept.valid = false; // ==== performance ==== the world shadow map's geometry
        destroy(prop_vertices); destroy(prop_indices);
        destroy(decor_vertices); destroy(decor_indices); // ==== christmas ====
        decor_parts.clear(); decor_scene_runs.clear(); decor_casters.clear(); for (auto& t : decor_tile_runs) t.clear();
        release_pending_uploads();
        for (auto& b : board_vertices) destroy(b);
        board_stale.fill(true);
        model_vertex_first = model_vertex_count = 0;
        destroy(map_indices);
        destroy(map_materials);
        destroy(map_world_bank);
        map_opaque_indices = map_blend_indices = map_total_opaque_indices = 0;
        actor_opaque_first = actor_opaque_indices = actor_blend_first = actor_blend_indices = actor_blend_depth_indices = 0;
        actor_opaque_casters = actor_blend_casters = 0;
        board_opaque_first = board_opaque_indices = board_blend_first = board_blend_indices = 0;
        map_opaque_runs.clear(); actor_opaque_runs.clear(); board_opaque_runs.clear();
        world_shadow_blocks.clear(); world_shadow_fits = 0; weather_occl_blocks.clear(); weather_occl = {};
        park_shadow_runs.clear(); park_shadow_top = -INFINITY; park_shadow_fits = 0;
        // ==== bug-scan ==== the dynamic-prop bookkeeping goes with its buffers (the far-shadow depth range read the old
        // map's highest prop until the next upload_dynamic_props)
        prop_shadow_runs.clear(); prop_top = -INFINITY; prop_caster_indices = 0; prop_ranges = {};
    }

    static std::uint32_t mip_count(std::uint32_t w, std::uint32_t h) {
        std::uint32_t levels = 1;
        while ((w | h) > 1) w = std::max(1u, w / 2), h = std::max(1u, h / 2), ++levels;
        return levels;
    }

    // ---- original world textures (assets::GpuTexture: the game's stored format and mips, world_texture_stream.hpp)
    static VkFormat vk_format_of(assets::GpuTextureFormat f) {
        switch (f) {
        case assets::GpuTextureFormat::bc1: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK; // DXT1's 3-colour mode is transparent black (D3D9)
        case assets::GpuTextureFormat::bc2: return VK_FORMAT_BC2_UNORM_BLOCK;
        case assets::GpuTextureFormat::bc3: return VK_FORMAT_BC3_UNORM_BLOCK;
        case assets::GpuTextureFormat::bc5: return VK_FORMAT_BC5_UNORM_BLOCK;
        case assets::GpuTextureFormat::b5g6r5: return VK_FORMAT_R5G6B5_UNORM_PACK16;
        case assets::GpuTextureFormat::b8g8r8a8: return VK_FORMAT_B8G8R8A8_UNORM;
        case assets::GpuTextureFormat::r8: return VK_FORMAT_R8_UNORM;
        case assets::GpuTextureFormat::bc4: return VK_FORMAT_BC4_UNORM_BLOCK;  // HOST: Skater XL maps (assets/skaterxl_map.hpp)
        case assets::GpuTextureFormat::bc6h: return VK_FORMAT_BC6H_UFLOAT_BLOCK;
        case assets::GpuTextureFormat::bc7: return VK_FORMAT_BC7_UNORM_BLOCK;
        }
        return VK_FORMAT_UNDEFINED;
    }
    bool format_usable(VkFormat f) {
        if (const auto it = format_usable_cache.find(f); it != format_usable_cache.end()) return it->second;
        const bool bc = f == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || f == VK_FORMAT_BC2_UNORM_BLOCK || f == VK_FORMAT_BC3_UNORM_BLOCK || f == VK_FORMAT_BC5_UNORM_BLOCK ||
                        f == VK_FORMAT_BC4_UNORM_BLOCK || f == VK_FORMAT_BC6H_UFLOAT_BLOCK || f == VK_FORMAT_BC7_UNORM_BLOCK;
        VkFormatProperties props{};
        vkGetPhysicalDeviceFormatProperties(physical, f, &props);
        const VkFormatFeatureFlags need = VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT | VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        const bool ok = (!bc || bc_supported) && (props.optimalTilingFeatures & need) == need;
        format_usable_cache.emplace(f, ok);
        return ok;
    }
    // The bytes and copy regions of one original texture: its own blocks when the device samples the format, else every stored
    // level decoded to RGBA8 on the CPU (same mips, more memory). `regions` offsets are relative to the texture's staging start.
    struct OriginalUpload {
        VkFormat format = VK_FORMAT_UNDEFINED;
        std::uint32_t width = 0, height = 0, levels = 0, layers = 1;
        bool r8 = false;
        const std::uint8_t* bytes = nullptr;
        VkDeviceSize size = 0;
        std::vector<std::uint8_t> decoded; // fallback storage
        std::vector<VkBufferImageCopy> regions;
    };
    OriginalUpload prepare_original(const assets::GpuTexture& g) {
        OriginalUpload u;
        u.width = g.width;
        u.height = g.height;
        u.levels = static_cast<std::uint32_t>(g.levels.size());
        u.layers = g.faces;
        u.format = vk_format_of(g.format);
        if (format_usable(u.format)) {
            u.r8 = g.format == assets::GpuTextureFormat::r8 || g.format == assets::GpuTextureFormat::bc4; // (BC4: one channel, as k_8)
            u.bytes = g.data.data();
            u.size = g.data.size();
            for (std::uint32_t l = 0; l < u.levels; ++l) {
                VkBufferImageCopy r{};
                r.bufferOffset = g.levels[l].offset;
                r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, l, 0, u.layers};
                r.imageExtent = {g.levels[l].width, g.levels[l].height, 1};
                u.regions.push_back(r);
            }
            return u;
        }
        u.format = VK_FORMAT_R8G8B8A8_UNORM;
        for (std::uint32_t l = 0; l < u.levels; ++l) {
            VkBufferImageCopy r{};
            r.bufferOffset = u.decoded.size();
            r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, l, 0, u.layers};
            r.imageExtent = {g.levels[l].width, g.levels[l].height, 1};
            for (std::uint32_t f = 0; f < g.faces; ++f) {
                const auto rgba = assets::decode_texture_level(g, l, f);
                u.decoded.insert(u.decoded.end(), rgba.begin(), rgba.end());
            }
            u.regions.push_back(r);
            u.decoded.resize((u.decoded.size() + 15) & ~std::size_t{15}, 0);
        }
        u.bytes = u.decoded.data();
        u.size = u.decoded.size();
        return u;
    }
    VkImageCreateInfo original_image_info(const OriginalUpload& u, bool cube) const {
        VkImageCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
        d.flags = cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u;
        d.imageType = VK_IMAGE_TYPE_2D;
        d.format = u.format;
        d.extent = {u.width, u.height, 1};
        d.mipLevels = u.levels;
        d.arrayLayers = u.layers;
        d.samples = VK_SAMPLE_COUNT_1_BIT;
        d.tiling = VK_IMAGE_TILING_OPTIMAL;
        d.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
        return d;
    }
    void create_original_view(Texture& t, const OriginalUpload& u, bool cube) {
        VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        v.image = t.image;
        v.viewType = cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
        v.format = u.format;
        // k_8: the converter replicated the byte into RGBA (park_models decode_unit); the view does the same
        if (u.r8) v.components = {VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R, VK_COMPONENT_SWIZZLE_R};
        v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, u.levels, 0, u.layers};
        check(vkCreateImageView(device, &v, nullptr, &t.view), "vkCreateImageView(original texture)");
    }
    // Records the copies of `u` (staged at `staging_offset`) and the transition to shader reads.
    void record_original_copy(VkCommandBuffer cb, VkBuffer staging, VkDeviceSize staging_offset, VkImage image, const OriginalUpload& u) {
        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        b.srcStageMask = VK_PIPELINE_STAGE_2_NONE;
        b.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        b.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image;
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, u.levels, 0, u.layers};
        VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dep.imageMemoryBarrierCount = 1;
        dep.pImageMemoryBarriers = &b;
        vkCmdPipelineBarrier2(cb, &dep);
        std::vector<VkBufferImageCopy> regions = u.regions;
        for (auto& r : regions) r.bufferOffset += staging_offset;
        vkCmdCopyBufferToImage(cb, staging, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<std::uint32_t>(regions.size()), regions.data());
        b.srcStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        b.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        b.dstStageMask = VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT;
        b.dstAccessMask = VK_ACCESS_2_SHADER_SAMPLED_READ_BIT;
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        vkCmdPipelineBarrier2(cb, &dep);
    }
    static bool same_original(const assets::GpuTexture* a, const assets::GpuTexture* b) {
        if (a == b) return true;
        if (!a || !b) return false;
        return a->format == b->format && a->width == b->width && a->height == b->height && a->faces == b->faces &&
               a->levels.size() == b->levels.size() && a->data == b->data;
    }

    // Uploads mip-0 RGBA8 images in staging batches and builds box-filtered mips with linear blits (the converted package keeps
    // no mips), or, for entries with an `original` (the game's texture: stored format and mip chain), uploads those levels as they
    // are. With `cube`, each RGBA source is a vertical strip of six faces uploaded unchanged as the six layers of a cube-compatible
    // image (each layer gets its own mip chain, so filtering never crosses face boundaries); a cube `original` holds its six faces.
    // append_at (==== live looks ==== update_visual_model): the sources go to the target's slots append_at, append_at + 1, ... and
    // the slots before them stay as they are (no white slot is made); 0: the whole target, slot 0 white.
    std::uint64_t upload_textures(std::span<const assets::SkateTexture> source, bool cube = false, bool ui = false,
                                  std::vector<Texture>* custom_target = nullptr, const std::function<void()>& progress = {}, std::span<const std::uint32_t> selection = {},
                                  std::size_t append_at = 0) {
        struct Pending { std::uint32_t slot, width, height, levels; VkDeviceSize offset; std::shared_ptr<OriginalUpload> original; };
        const VkDeviceSize batch_limit = progress ? 16ull << 20 : 256ull << 20;
        std::uint64_t gpu_bytes = 0;
        std::size_t reused_images=0, originals=0, original_fallbacks=0;
        auto cache_progress=std::chrono::steady_clock::now();
        const bool cacheable=!cube&&!ui&&!custom_target;
        const bool pooled=cacheable; // the map's own textures: freed only by destroy_map_image
        std::array<std::uint8_t, 24> white;
        white.fill(255);
        auto& target = custom_target ? *custom_target : cube ? cube_textures : (ui ? ui_textures : textures);
        const std::uint32_t layers = cube ? 6u : 1u;
        const std::size_t source_count=selection.empty()?source.size():selection.size();
        const auto texture=[&](std::size_t index)->const assets::SkateTexture&{return source[selection.empty()?index:selection[index]-1];};
        // the original is used when it has this pass's shape (2D: one face, cube pass: six)
        const auto original_of=[&](const assets::SkateTexture& t)->const assets::GpuTexture*{
            return !ui&&t.original&&t.original->faces==layers?t.original.get():nullptr;
        };
        // White in this pass: no size, or only an original of the other shape (the native district's cube maps have no RGBA strip:
        // their 2D slot is never sampled, the cube pass uploads them).
        const auto stand_in=[&](const assets::SkateTexture& t){return t.width==0||(t.rgba.empty()&&t.original&&t.original->faces!=layers);};
        const std::size_t shift = append_at ? append_at - 1 : 0; // target slot = index into [white, source...] + shift
        target.resize(source_count + 1 + shift);

        std::size_t next = append_at ? 1 : 0; // index into [white, source...]
        const std::size_t total = source_count + 1;
        while (next < total) {
            std::vector<Pending> batch;
            VkDeviceSize bytes = 0;
            const std::size_t first = next;
            for (; next < total; ++next) {
                const bool is_white = next == 0 || stand_in(texture(next - 1));
                const assets::GpuTexture* gpu = is_white ? nullptr : original_of(texture(next - 1));
                if(cacheable&&!is_white&&!assets::plays_as_cas_video(texture(next-1).name)){
                    const auto& src=texture(next-1);
                    const auto range=retained_textures.equal_range(TextureCacheKey{src.name,src.width,src.height});
                    auto found=range.first;
                    for(;found!=range.second;++found){
                        const auto& kept=*found->second.original_pixels;
                        if(gpu?same_original(kept.original.get(),gpu):(!kept.original&&kept.rgba==src.rgba))break;
                    }
                    if(found!=range.second){
                        retained_texture_bytes-=found->second.allocation_bytes;
                        gpu_bytes+=found->second.allocation_bytes;
                        target[next+shift]=std::move(found->second);retained_textures.erase(found);++reused_images;
                        if(progress&&next%32==0&&std::chrono::steady_clock::now()-cache_progress>=std::chrono::milliseconds(8)){
                            progress();cache_progress=std::chrono::steady_clock::now();
                        }
                        continue;
                    }
                }
                std::shared_ptr<OriginalUpload> original;
                if (gpu) original = std::make_shared<OriginalUpload>(prepare_original(*gpu));
                const std::uint32_t w = is_white ? 1 : texture(next - 1).width, h = is_white ? 1 : texture(next - 1).height / layers;
                const VkDeviceSize size = original ? original->size : VkDeviceSize{w} * h * layers * 4;
                if (!batch.empty() && bytes + size > batch_limit) break;
                batch.push_back({static_cast<std::uint32_t>(next), w, h, original ? original->levels : mip_count(w, h), bytes, original});
                bytes += (size + 15) & ~VkDeviceSize{15};
            }
            (void)first;
            if(batch.empty())continue;
            Buffer staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            void* mapped = nullptr;
            check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(texture staging)");
            for (const Pending& p : batch) {
                const bool is_white = p.slot == 0 || stand_in(texture(p.slot - 1));
                Texture& t = target[p.slot + shift];
                if (p.original) {
                    const OriginalUpload& u = *p.original;
                    std::memcpy(static_cast<std::uint8_t*>(mapped) + p.offset, u.bytes, static_cast<std::size_t>(u.size));
                    ++originals;
                    if (!u.decoded.empty()) ++original_fallbacks;
                    const VkImageCreateInfo d = original_image_info(u, cube);
                    check(vkCreateImage(device, &d, nullptr, &t.image), "vkCreateImage(original texture)");
                    VkMemoryRequirements req;
                    vkGetImageMemoryRequirements(device, t.image, &req);
                    VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                    alloc.allocationSize = req.size;
                    alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                    if (pooled) pool_allocate(map_texture_pool, req, t);
                    else check(vkAllocateMemory(device, &alloc, nullptr, &t.memory), "vkAllocateMemory(original texture)");
                    check(vkBindImageMemory(device, t.image, t.memory, t.pool_offset), "vkBindImageMemory(original texture)");
                    gpu_bytes += req.size;
                    t.allocation_bytes = req.size;
                    create_original_view(t, u, cube);
                    if(cacheable)t.original_pixels=std::make_shared<const assets::SkateTexture>(texture(p.slot-1));
                    continue;
                }
                const std::uint8_t* src = is_white ? white.data() : texture(p.slot - 1).rgba.data();
                const std::size_t texel_bytes = std::size_t{p.width} * p.height * layers * 4;
                if (!is_white && texture(p.slot - 1).rgba.size() != texel_bytes)
                    throw std::runtime_error("Vulkan: texture '" + texture(p.slot - 1).name + "' has no decoded pixels");
                std::memcpy(static_cast<std::uint8_t*>(mapped) + p.offset, src, texel_bytes);
                VkImageCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
                d.flags = cube ? VK_IMAGE_CREATE_CUBE_COMPATIBLE_BIT : 0u;
                d.imageType = VK_IMAGE_TYPE_2D;
                d.format = VK_FORMAT_R8G8B8A8_UNORM; // stored values sampled as-is (see map.frag)
                d.extent = {p.width, p.height, 1};
                d.mipLevels = p.levels;
                d.arrayLayers = layers;
                d.samples = VK_SAMPLE_COUNT_1_BIT;
                d.tiling = VK_IMAGE_TILING_OPTIMAL;
                d.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
                check(vkCreateImage(device, &d, nullptr, &t.image), "vkCreateImage(texture)");
                VkMemoryRequirements req;
                vkGetImageMemoryRequirements(device, t.image, &req);
                VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
                alloc.allocationSize = req.size;
                alloc.memoryTypeIndex = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
                if (pooled) pool_allocate(map_texture_pool, req, t);
                else check(vkAllocateMemory(device, &alloc, nullptr, &t.memory), "vkAllocateMemory(texture)");
                check(vkBindImageMemory(device, t.image, t.memory, t.pool_offset), "vkBindImageMemory(texture)");
                gpu_bytes += req.size;
                t.allocation_bytes=req.size;
                VkImageViewCreateInfo v{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
                v.image = t.image;
                v.viewType = cube ? VK_IMAGE_VIEW_TYPE_CUBE : VK_IMAGE_VIEW_TYPE_2D;
                v.format = d.format;
                v.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, p.levels, 0, layers};
                check(vkCreateImageView(device, &v, nullptr, &t.view), "vkCreateImageView(texture)");
                if(cacheable&&!is_white&&!assets::plays_as_cas_video(texture(p.slot-1).name))
                    t.original_pixels=std::make_shared<const assets::SkateTexture>(texture(p.slot-1));
            }
            vkUnmapMemory(device, staging.memory);

            one_time_submit([&](VkCommandBuffer cb) {
                for (const Pending& p : batch) {
                    const VkImage image = target[p.slot + shift].image;
                    if (p.original) { record_original_copy(cb, staging.buffer, p.offset, image, *p.original); continue; }
                    auto barrier = [&](std::uint32_t level, std::uint32_t count, VkPipelineStageFlags2 ss, VkAccessFlags2 sa,
                                       VkImageLayout ol, VkPipelineStageFlags2 ds, VkAccessFlags2 da, VkImageLayout nl) {
                        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
                        b.srcStageMask = ss, b.srcAccessMask = sa, b.dstStageMask = ds, b.dstAccessMask = da;
                        b.oldLayout = ol, b.newLayout = nl;
                        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                        b.image = image;
                        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, level, count, 0, layers};
                        VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
                        dep.imageMemoryBarrierCount = 1;
                        dep.pImageMemoryBarriers = &b;
                        vkCmdPipelineBarrier2(cb, &dep);
                    };
                    const auto T = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
                    barrier(0, p.levels, VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_UNDEFINED, T,
                            VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
                    VkBufferImageCopy region{};
                    region.bufferOffset = p.offset;
                    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, layers};
                    region.imageExtent = {p.width, p.height, 1};
                    vkCmdCopyBufferToImage(cb, staging.buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
                    std::int32_t w = static_cast<std::int32_t>(p.width), h = static_cast<std::int32_t>(p.height);
                    for (std::uint32_t level = 1; level < p.levels; ++level) {
                        barrier(level - 1, 1, T, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, T,
                                VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
                        VkImageBlit blit{};
                        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level - 1, 0, layers};
                        blit.srcOffsets[1] = {w, h, 1};
                        w = std::max(1, w / 2), h = std::max(1, h / 2);
                        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, level, 0, layers};
                        blit.dstOffsets[1] = {w, h, 1};
                        vkCmdBlitImage(cb, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, image,
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_LINEAR);
                    }
                    barrier(p.levels - 1, 1, T, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, T,
                            VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
                    barrier(0, p.levels, T, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                            VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_2_VERTEX_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                            VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                }
            });
            destroy(staging);
            if(progress)progress();
        }
        if(cacheable)std::cout<<"LOADING texture_cache reused="<<reused_images<<" total="<<source_count<<" retained_mb="<<(retained_texture_bytes>>20)<<'\n';
        if(originals)std::cout<<"LOADING original_textures "<<(cube?"cube":"2d")<<"="<<originals<<" cpu_decoded="<<original_fallbacks<<" bc="<<(bc_supported?1:0)<<'\n';
        return gpu_bytes;
    }

    // ---- world texture streaming: images sub-allocated from big device-local blocks (no vkAllocateMemory per streamed texture)
    bool pool_allocate(const VkMemoryRequirements& req, Texture& t) { return pool_allocate(stream_pool, req, t); }
    bool pool_allocate(std::vector<PoolBlock>& pool, const VkMemoryRequirements& req, Texture& t) {
        const std::uint32_t type = memory_type(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        const auto take = [&](std::int32_t b) {
            auto& block = pool[static_cast<std::size_t>(b)];
            for (auto it = block.free.begin(); it != block.free.end(); ++it) {
                const VkDeviceSize start = (it->first + req.alignment - 1) / req.alignment * req.alignment;
                if (start + req.size > it->first + it->second) continue;
                const VkDeviceSize off = it->first, len = it->second;
                block.free.erase(it);
                if (start > off) block.free.emplace(off, start - off);
                if (off + len > start + req.size) block.free.emplace(start + req.size, off + len - (start + req.size));
                t.memory = block.memory, t.pool_block = b, t.pool_offset = start, t.pool_size = req.size;
                return true;
            }
            return false;
        };
        for (std::size_t b = 0; b < pool.size(); ++b)
            if (pool[b].type == type && pool[b].memory && take(static_cast<std::int32_t>(b))) return true;
        PoolBlock block;
        block.size = std::max<VkDeviceSize>(64ull << 20, (req.size + 0xFFFF) & ~VkDeviceSize{0xFFFF});
        block.type = type;
        VkMemoryAllocateInfo alloc{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
        alloc.allocationSize = block.size;
        alloc.memoryTypeIndex = type;
        check(vkAllocateMemory(device, &alloc, nullptr, &block.memory), "vkAllocateMemory(stream pool)");
        block.free.emplace(0, block.size);
        pool.push_back(std::move(block));
        std::cout << (&pool == &map_texture_pool ? "MAP_TEX" : "STREAM_TEX") << " pool block " << pool.size() << " mb=" << (pool.back().size >> 20) << '\n';
        return take(static_cast<std::int32_t>(pool.size() - 1));
    }
    void destroy_stream_image(Texture& t) {
        if (t.view) vkDestroyImageView(device, t.view, nullptr);
        if (t.image) vkDestroyImage(device, t.image, nullptr);
        if (t.pool_block >= 0) {
            pool_release(stream_pool, t);
            stream_bytes -= t.pool_size;
        } else if (t.memory) vkFreeMemory(device, t.memory, nullptr);
        t = {};
    }
    void pool_release(std::vector<PoolBlock>& pool, const Texture& t) {
        auto& block = pool[static_cast<std::size_t>(t.pool_block)];
        auto& f = block.free;
        auto it = f.emplace(t.pool_offset, t.pool_size).first;
        if (it != f.begin()) { auto prev = std::prev(it); if (prev->first + prev->second == it->first) { prev->second += it->second; f.erase(it); it = prev; } }
        if (auto nx = std::next(it); nx != f.end() && it->first + it->second == nx->first) { it->second += nx->second; f.erase(nx); }
        if (&pool == &map_texture_pool && f.size() == 1 && f.begin()->first == 0 && f.begin()->second == block.size) { // emptied: back to the driver
            vkFreeMemory(device, block.memory, nullptr);
            block.memory = VK_NULL_HANDLE;
            f.clear();
        }
    }
    // A map texture (textures / retained_textures): its memory may be a map_texture_pool range. The device is idle.
    void destroy_map_image(Texture& t) {
        if (t.pool_block < 0) { destroy_image(t.image, t.memory, t.view); return; }
        if (t.view) vkDestroyImageView(device, t.view, nullptr);
        if (t.image) vkDestroyImage(device, t.image, nullptr);
        pool_release(map_texture_pool, t);
        t.view = VK_NULL_HANDLE, t.image = VK_NULL_HANDLE, t.memory = VK_NULL_HANDLE, t.pool_block = -1;
    }
    // Creates the image of one queued stream texture and stages it at `staging` + `used`, recording the copy into `cb`.
    void stage_stream_texture(std::uint32_t id, VkCommandBuffer cb, Buffer& staging, void* mapped, VkDeviceSize& used, const OriginalUpload& u) {
        StreamSlot& s = stream_slots[id];
        Texture t;
        const bool cube = stream_cube_of.count(id) != 0;
        const VkImageCreateInfo d = original_image_info(u, cube);
        check(vkCreateImage(device, &d, nullptr, &t.image), "vkCreateImage(stream texture)");
        VkMemoryRequirements req;
        vkGetImageMemoryRequirements(device, t.image, &req);
        pool_allocate(req, t);
        check(vkBindImageMemory(device, t.image, t.memory, t.pool_offset), "vkBindImageMemory(stream texture)");
        stream_bytes += t.pool_size;
        create_original_view(t, u, cube);
        std::memcpy(static_cast<std::uint8_t*>(mapped) + used, u.bytes, static_cast<std::size_t>(u.size));
        record_original_copy(cb, staging.buffer, used, t.image, u);
        used = (used + u.size + 15) & ~VkDeviceSize{15};
        if (s.image.image) stream_retired.push_back({s.image, stream_frame_counter + frames_in_flight});
        s.image = t;
        s.shown = s.wanted;
        for (auto& dirty : stream_dirty) dirty.push_back(id);
    }
    // Takes queued slots in order while `budget` lasts (at least one); returns the bytes staged.
    VkDeviceSize stream_uploads(VkCommandBuffer cb, Buffer& staging, void*& mapped, VkDeviceSize budget, bool grow) {
        VkDeviceSize used = 0;
        while (!stream_queue.empty()) {
            const std::uint32_t id = stream_queue.front();
            StreamSlot& s = stream_slots[id];
            if (s.wanted == s.shown) { stream_queue.pop_front(); s.queued = false; continue; }
            if (!s.wanted) { // back to the map's own copy
                if (s.image.image) stream_retired.push_back({s.image, stream_frame_counter + frames_in_flight});
                s.image = {};
                s.shown = nullptr;
                for (auto& dirty : stream_dirty) dirty.push_back(id);
                stream_queue.pop_front();
                s.queued = false;
                continue;
            }
            const OriginalUpload u = prepare_original(*s.wanted);
            const VkDeviceSize need = (u.size + 15) & ~VkDeviceSize{15};
            if (used && used + need > budget) break;
            if (used + need > staging.size) {
                if (used || !grow) break; // the buffer may only be replaced while nothing is staged in it
                if (mapped) vkUnmapMemory(device, staging.memory);
                mapped = nullptr;
                destroy(staging);
                staging = make_buffer(std::max<VkDeviceSize>(16ull << 20, need), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                check(vkMapMemory(device, staging.memory, 0, VK_WHOLE_SIZE, 0, &mapped), "vkMapMemory(stream staging)");
            }
            stage_stream_texture(id, cb, staging, mapped, used, u);
            stream_queue.pop_front();
            s.queued = false;
        }
        return used;
    }
    void write_stream_descriptors(std::uint32_t set) {
        auto& dirty = stream_dirty[set];
        if (dirty.empty() || !map_sets[set]) { dirty.clear(); return; }
        std::sort(dirty.begin(), dirty.end());
        dirty.erase(std::unique(dirty.begin(), dirty.end()), dirty.end());
        std::vector<VkDescriptorImageInfo> infos(dirty.size());
        std::vector<VkWriteDescriptorSet> writes(dirty.size());
        for (std::size_t i = 0; i < dirty.size(); ++i) {
            const std::uint32_t id = dirty[i];
            const auto cube = stream_cube_of.find(id); // an environment cube: its element of binding 3 (the 2D slot keeps its stand-in)
            const bool streamed = id < stream_slots.size() && stream_slots[id].image.view;
            const VkImageView view = streamed ? stream_slots[id].image.view : cube != stream_cube_of.end() ? cube_textures[cube->second].view : textures[id].view;
            infos[i] = {VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            writes[i] = cube != stream_cube_of.end()
                ? VkWriteDescriptorSet{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, map_sets[set], 3, cube->second, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &infos[i], nullptr, nullptr}
                : VkWriteDescriptorSet{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, map_sets[set], 0, id, 1, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, &infos[i], nullptr, nullptr};
        }
        vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
        dirty.clear();
    }
    // draw(): after this frame's fence: retire images no pending frame can use; then (inside the command buffer, before any bind)
    // upload within the budget and update this frame's set.
    void stream_frame_begin() {
        // stream_frame_counter counts submissions (incremented after vkQueueSubmit2 in draw): an image retired while recording
        // submission K is referenced by submissions <= K - 1 and set (K + 1) % 2 until submission K + 1 rewrites it, so it goes at K + 2.
        for (std::size_t i = 0; i < stream_retired.size();) {
            if (stream_retired[i].at <= stream_frame_counter) {
                destroy_stream_image(stream_retired[i].t);
                stream_retired[i] = stream_retired.back();
                stream_retired.pop_back();
            } else ++i;
        }
    }
    void stream_record(VkCommandBuffer cb) {
        stream_uploaded_last = 0;
        if (!map_set) return;
        if (!stream_queue.empty()) {
            // HOST: bytes copied per frame (TU3 activates one collection per update). ==== skate 2 world ==== 2 MB (was 8): San Vanelona's
            // 150 m Tex cells bring 3-8 MB each, and 8 MB in one frame measured up to ~10 ms against a 2.5 ms median (research/
            // SKATE2_WORLD.md "Streaming"); 2 MB a frame still takes a cell in a few frames (at least one texture per frame).
            constexpr VkDeviceSize budget = 2ull << 20;
            stream_uploaded_last = stream_uploads(cb, stream_staging[frame], stream_staging_mapped[frame], budget, true);
            stream_uploaded_total += stream_uploaded_last;
        }
        write_stream_descriptors(frame);
    }
    void flush_stream() {
        if (!map_set || stream_queue.empty()) return;
        vkDeviceWaitIdle(device);
        Buffer staging{};
        void* mapped = nullptr;
        while (!stream_queue.empty()) // rounds of up to 64 MB (one_time_submit waits, so the buffer is free again)
            one_time_submit([&](VkCommandBuffer cb) { stream_uploaded_total += stream_uploads(cb, staging, mapped, 64ull << 20, true); });
        if (mapped) vkUnmapMemory(device, staging.memory);
        destroy(staging);
        for (std::uint32_t f = 0; f < frames_in_flight; ++f) write_stream_descriptors(f); // the device is idle: every set
        for (auto& r : stream_retired) destroy_stream_image(r.t);
        stream_retired.clear();
    }
    void destroy_streamed_textures() {
        for (auto& s : stream_slots) if (s.image.image) destroy_stream_image(s.image);
        for (auto& r : stream_retired) destroy_stream_image(r.t);
        stream_slots.clear();
        stream_cube_of.clear();
        stream_retired.clear();
        stream_queue.clear();
        for (auto& d : stream_dirty) d.clear();
        stream_bytes = 0;
    }

    void collect_water_patches(const VisualMapData& data) {
        // Use only rendered water triangles. Group near-coplanar triangles by spatial
        // cell so one distant coast cannot activate a pass for the entire district.
        std::map<std::array<int, 3>, WaterPatch> by_cell;
        std::size_t water_triangles = 0;
        const auto position = [&](std::uint32_t index) {
            const auto& p = data.vertices[index].position;
            return Vec3{p[0], p[1], p[2]};
        };
        const auto collect = [&](std::span<const std::uint32_t> indices) {
            for (std::size_t i = 0; i + 2 < indices.size(); i += 3) {
                const auto material = data.vertices[indices[i]].material;
                if (material >= data.materials.size() || !(data.materials[material].flags & visual_material_flags::water_surface)) continue;
                ++water_triangles;
                if (data.materials[material].flags & visual_material_flags::water_horizon) continue;
                const Vec3 a = position(indices[i]), b = position(indices[i + 1]), c = position(indices[i + 2]);
                const Vec3 face = cross(b - a, c - a);
                const float area_sq = dot(face, face);
                if (area_sq <= 1e-8f || face.y * face.y < 0.99f * area_sq) continue;
                const Vec3 low{std::min({a.x,b.x,c.x}), std::min({a.y,b.y,c.y}), std::min({a.z,b.z,c.z})};
                const Vec3 high{std::max({a.x,b.x,c.x}), std::max({a.y,b.y,c.y}), std::max({a.z,b.z,c.z})};
                if (high.y - low.y > 0.16f) continue; // steep spillways use the live environment cube
                const Vec3 center = (a + b + c) * (1.f / 3.f);
                const auto tile = [](float v) { return static_cast<int>(std::floor(v / 48.f)); };
                const auto flags = data.materials[material].flags;
                const bool sea = (flags & visual_material_flags::water_ocean) && !(flags & visual_material_flags::water_horizon);
                auto [entry, inserted] = by_cell.try_emplace({tile(center.x), int(std::lround(center.y * 5.f)), tile(center.z)}, WaterPatch{low,high,sea});
                if (!inserted) {
                    auto& box = entry->second;
                    box.minimum = {std::min(box.minimum.x,low.x), std::min(box.minimum.y,low.y), std::min(box.minimum.z,low.z)};
                    box.maximum = {std::max(box.maximum.x,high.x), std::max(box.maximum.y,high.y), std::max(box.maximum.z,high.z)};
                }
            }
        };
        collect(std::span(data.opaque_indices).first(data.map_opaque_count));
        collect(std::span(data.blend_indices).first(data.map_blend_count));
        water_patches.clear();
        water_reflections_logged = 0;
        distant_water_logged = false;
        for (const auto& entry : by_cell) water_patches.push_back(entry.second);
        if (water_triangles)
            std::cout << "WATER_SURFACES " << water_patches.size() << " planar regions, " << water_triangles
                      << " water triangles\n";
    }

    VisualMapStats upload_visual_map(const VisualMapData& data, std::span<const assets::SkateTexture> source, const std::function<void()>& presentation) {
        auto last=std::chrono::steady_clock::now(), began=last;
        const char* phase="retire old district";
        // ==== loading times ==== the loading screen is drawn between upload steps at most every 33 ms (HOST speed, 2026-11-26: a
        // frame after every 16 MB of textures, a frame every few ms of work, was most of a Skater XL map's 1.8 s texture upload)
        const std::function<void()> progress=presentation?std::function<void()>([&]{
            const auto now=std::chrono::steady_clock::now();
            const auto gap=std::chrono::duration<double,std::milli>(now-last).count();
            if(gap<33.)return;
            if(gap>40.)std::cout<<"LOADING gpu gap_ms="<<gap<<" phase="<<phase<<'\n';
            presentation();last=std::chrono::steady_clock::now();
        }):std::function<void()>{};
        const auto stage=[&](const char* next){
            const auto now=std::chrono::steady_clock::now();
            if(presentation){PROCESS_MEMORY_COUNTERS_EX pm{};pm.cb=sizeof(pm);std::cout<<"LOADING gpu phase="<<phase<<" elapsed_ms="<<std::chrono::duration<double,std::milli>(now-began).count();if(K32GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pm),sizeof(pm)))std::cout<<" private_mb="<<(pm.PrivateUsage>>20)<<" peak_working_set_mb="<<(pm.PeakWorkingSetSize>>20);std::cout<<'\n';}
            if(progress)progress();phase=next;began=std::chrono::steady_clock::now();
        };
        const std::size_t actual_slots = source.size() + 1;
        const std::size_t actual_cubes = data.environment_textures.size() + 1;
        // ==== loading times ==== the fixed layout (prepared_map) for every map that fits it: one pipeline set for every scene
        const bool fixed_layout = map_fixed_slots && actual_slots <= map_fixed_slots && actual_cubes <= map_fixed_cubes;
        // Stable small-scene descriptor layout: different pro texture counts
        // must not force the driver to compile the same giant shader again.
        // Fill unused descriptors with white; retain live compatible pipelines.
        // District character replacements need stable layouts too: previously
        // each different pro texture count could trigger another full shader
        // compile. Bound a power-of-two capacity by the actual device limits.
        std::size_t capacity=128;
        while(capacity<actual_slots)capacity*=2;
        const bool supported_capacity=capacity+actual_cubes+map_extra_sampled_images<=texture_array_limit; // ==== texture limits ====
        const std::size_t slots=fixed_layout?map_fixed_slots:supported_capacity?capacity:actual_slots;
        const std::size_t cube_slots=fixed_layout?map_fixed_cubes:actual_cubes;
        if(!fixed_layout&&map_fixed_slots)std::cout<<"LOADING map layout: "<<actual_slots<<" textures / "<<actual_cubes<<" cubes do not fit the fixed "
                                                     <<map_fixed_slots<<" / "<<map_fixed_cubes<<": per-map layout (its pipelines compile here)\n";
        vkDeviceWaitIdle(device);
        // Career districts and the CAS room need different descriptor layouts.
        // Retain both sets of driver-compiled pipelines across round trips.
        if(map_layout&&(map_texture_capacity!=slots||map_cube_capacity!=cube_slots)){
            const auto key=std::pair{map_texture_capacity,map_cube_capacity};
            auto& saved=retained_map_pipelines[key];destroy_retained_map_pipelines(saved);
            // the park / ghost pipelines are built on this layout too: they go with it (bound with another map's set they would be
            // used with an incompatible descriptor set layout)
            saved={map_opaque_pipeline,map_blend_pipeline,hair_back_faces,hair_front_faces,map_layout,map_set_layout,char_opaque_pipeline,char_blend_pipeline,char_blend_depth_pipeline,
                   park_foreground_pipeline,park_mask_pipeline,park_char_mark_pipeline,dmo_ghost_depth_pipeline,dmo_ghost_blend_pipeline,reflect_pipeline,depth_prepass_pipeline};
            reflect_pipeline=VK_NULL_HANDLE;depth_prepass_pipeline=VK_NULL_HANDLE;
            map_opaque_pipeline=map_blend_pipeline=hair_back_faces=hair_front_faces=char_opaque_pipeline=char_blend_pipeline=char_blend_depth_pipeline=VK_NULL_HANDLE;
            park_foreground_pipeline=park_mask_pipeline=park_char_mark_pipeline=dmo_ghost_depth_pipeline=dmo_ghost_blend_pipeline=VK_NULL_HANDLE;
            map_layout=VK_NULL_HANDLE;map_set_layout=VK_NULL_HANDLE;
            map_texture_capacity=map_cube_capacity=0;
        }
        if(!map_layout){
            const auto cached=retained_map_pipelines.find({slots,cube_slots});
            if(cached!=retained_map_pipelines.end()){
                const auto p=cached->second;
                map_opaque_pipeline=p.opaque;map_blend_pipeline=p.blend;hair_back_faces=p.hair_back;hair_front_faces=p.hair_front;
                char_opaque_pipeline=p.char_opaque;char_blend_pipeline=p.char_blend;char_blend_depth_pipeline=p.char_blend_depth;
                park_foreground_pipeline=p.park_foreground;park_mask_pipeline=p.park_mask;park_char_mark_pipeline=p.park_char_mark;
                dmo_ghost_depth_pipeline=p.ghost_depth;dmo_ghost_blend_pipeline=p.ghost_blend;reflect_pipeline=p.reflect;depth_prepass_pipeline=p.depth_prepass;
                map_layout=p.layout;map_set_layout=p.descriptors;map_texture_capacity=slots;map_cube_capacity=cube_slots;
                retained_map_pipelines.erase(cached);
            }
        }
        // ==== loading times ==== the start-up compile's layouts now; its pipelines at the pipelines stage below (the textures and the
        // geometry upload while it may still compile)
        const bool adopt_prepared=!map_layout&&fixed_layout&&prepared_map.layout;
        if(adopt_prepared){
            map_layout=prepared_map.layout;map_set_layout=prepared_map.set_layout;prepared_map.layout=VK_NULL_HANDLE;prepared_map.set_layout=VK_NULL_HANDLE;
            map_texture_capacity=slots;map_cube_capacity=cube_slots;
        }
        while(retained_map_pipelines.size()>8){auto first=retained_map_pipelines.begin();destroy_retained_map_pipelines(first->second);retained_map_pipelines.erase(first);}
        const bool reuse_pipelines=map_layout&&map_opaque_pipeline&&map_blend_pipeline&&char_opaque_pipeline&&char_blend_pipeline&&char_blend_depth_pipeline&&hair_back_faces&&hair_front_faces&&
                                   map_texture_capacity==slots&&map_cube_capacity==cube_slots;
        destroy_visual_map(progress,reuse_pipelines||adopt_prepared,true);
        stage("textures");
        if (slots + cube_slots + map_extra_sampled_images > texture_array_limit) // ==== texture limits ====
            throw std::runtime_error(texture_limit_problem("this map needs", slots + cube_slots + map_extra_sampled_images));
        if (samplers.size() + 4 > texture_array_samplers)
            throw std::runtime_error("Vulkan: this graphics card allows " + std::to_string(texture_array_samplers) + " samplers in a set; the map needs " + std::to_string(samplers.size() + 4));
        for (const VisualMaterial& m : data.materials)
            if (m.albedo >= actual_slots || m.lightmap >= actual_slots || m.decal >= actual_slots || m.normal >= actual_slots || m.specular >= actual_slots ||
                m.environment >= cube_slots || ((m.flags & visual_material_flags::skate2_lightmap) ? (m.reserved[0] & 0x1FFFFFFFu)
                                                : (m.flags & visual_material_flags::host_detail) ? (m.reserved[0] & 0xFFFFu) : m.reserved[0])>=actual_slots || // ==== skate 2 world ==== chroma id (Skate 1: its lightmap ramp, bit 29) | channel << 30; surface detail: height id | depth << 16
                m.reserved[1]>=actual_slots)
                throw std::runtime_error("Vulkan: material references a missing texture");
        for (const std::uint32_t id : data.environment_textures) {
            if (!id || id >= actual_slots || !source[id - 1].width || source[id - 1].height != source[id - 1].width * 6)
                throw std::runtime_error("Vulkan: environment texture is not a complete six-face cube");
        }

        VisualMapStats stats;
        stats.textures = static_cast<std::uint32_t>(source.size());
        stats.materials = static_cast<std::uint32_t>(data.materials.size() - 1);
        stats.vertices = data.vertices.size();
        stats.opaque_triangles = data.opaque_indices.size() / 3;
        stats.blend_triangles = (data.blend_indices.size()+data.hair_indices.size()) / 3;
        stats.texture_bytes = upload_textures(source,false,false,nullptr,progress);
        video_screen = 0; // ==== video screen ====
        for (std::size_t i = 0; i < source.size(); ++i) {
            const auto& t = source[i];
            if (!t.original && t.width && t.height && assets::plays_as_cas_video(t.name))
                animated_decals[{t.name, t.width, t.height}].slots.push_back(static_cast<std::uint32_t>(i + 1));
            // ==== video screen ==== an RGBA entry: R8G8B8A8_UNORM with its mip chain and both transfer usages (upload_textures)
            if (t.name == "__video_screen" && !t.original && t.width && t.height && i + 1 < textures.size() && textures[i + 1].image) {
                video_screen = static_cast<std::uint32_t>(i + 1);
                video_screen_size = {t.width, t.height};
            }
        }
        map_texture_bytes = stats.texture_bytes;
        stage("environment cubes");
        stats.texture_bytes += data.environment_textures.empty()?upload_textures({},true):upload_textures(source,true,false,nullptr,progress,data.environment_textures);
        stats.environment_cubes = static_cast<std::uint32_t>(data.environment_textures.size());
        stage("geometry");
        blend_triangles = build_blend_triangles(data);
        if (!blend_triangles.empty())
            for (Buffer& b : sorted_blend)
                b = make_buffer(blend_triangles.size() * 3 * sizeof(std::uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);

        // ==== live looks ==== room for update_visual_model after each buffer's data (VisualMapData::reserve_model_*)
        const bool live_room = data.model_material_first && data.model_texture_first && data.reserve_model_indices;
        upload(map_vertices, data.vertices.data(), data.vertices.size() * sizeof(assets::SkateVertex),
               static_cast<std::uint32_t>(data.vertices.size()),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,progress,
               live_room ? VkDeviceSize{data.reserve_model_vertices} * sizeof(assets::SkateVertex) : 0);
        ++map_geometry_generation; world_shadow_kept.valid = false; // ==== performance ==== the world shadow map's geometry
        std::vector<std::uint32_t> indices(data.opaque_indices);
        indices.insert(indices.end(), data.blend_indices.begin(), data.blend_indices.end());
        indices.insert(indices.end(), data.hair_indices.begin(), data.hair_indices.end());
        upload(map_indices, indices.data(), indices.size() * 4, static_cast<std::uint32_t>(indices.size()), VK_BUFFER_USAGE_INDEX_BUFFER_BIT,progress,
               live_room ? VkDeviceSize{data.reserve_model_indices} * 4 : 0);
        live_model = {};
        if (live_room && !indices.empty() && data.model_material_first <= data.materials.size() && data.model_texture_first <= source.size() + 1) {
            live_model.valid = true;
            live_model.index_first = static_cast<std::uint32_t>(indices.size());
            live_model.index_capacity = data.reserve_model_indices;
            live_model.vertex_capacity = data.model_vertex_count + data.reserve_model_vertices;
            live_model.material_first = data.model_material_first;
            live_model.material_capacity = static_cast<std::uint32_t>(data.materials.size()) - data.model_material_first + data.reserve_model_materials;
            live_model.texture_first = data.model_texture_first;
            for (std::size_t id = data.model_texture_first; id < textures.size(); ++id) {
                const std::size_t i = id - data.model_texture_first;
                textures[id].live_serial = i < data.model_texture_serials.size() ? data.model_texture_serials[i] : 0;
                live_model.texture_bytes += textures[id].allocation_bytes;
            }
        }
        paint_emission_ranges.resize(std::min(actual_slots,static_cast<std::size_t>(glow_texture_slots)));
        const auto index_emission = [&](std::span<const std::uint32_t> world, std::uint32_t base, std::size_t kind) {
            using namespace visual_material_flags;
            for (std::uint32_t at = 0; at+2 < world.size(); at += 3) {
                const auto& m = data.materials[data.vertices[world[at]].material];
                const auto slot = (m.flags & decal_shader) && m.decal ? m.decal : m.albedo;
                if (!slot || slot >= paint_emission_ranges.size() || m.flags & (128u | skate2_sky)) continue;
                auto& runs = paint_emission_ranges[slot][kind];
                const auto first = base + at;
                if (!runs.empty() && runs.back().first + runs.back().count == first) runs.back().count += 3;
                else runs.push_back({first,3});
            }
        };
        index_emission(std::span(data.opaque_indices).first(data.map_opaque_count),0,0);
        index_emission(std::span(data.blend_indices).first(data.map_blend_count),
                       static_cast<std::uint32_t>(data.opaque_indices.size()),1);
        ++map_geometry_generation; world_shadow_kept.valid = false;
        map_total_opaque_indices = static_cast<std::uint32_t>(data.opaque_indices.size());
        map_opaque_indices = data.map_opaque_count;
        map_blend_indices = data.map_blend_count;
        actor_opaque_first = data.actor_opaque_first;
        actor_opaque_indices = data.actor_opaque_count;
        actor_opaque_casters = data.actor_opaque_caster_count;
        board_opaque_first = data.board_opaque_first;
        model_vertex_first = data.model_vertex_first;
        model_vertex_count = data.model_vertex_count;
        board_opaque_indices = data.board_opaque_count;
        actor_blend_first = data.actor_blend_first;
        actor_blend_indices = data.actor_blend_count;
        actor_blend_depth_indices = std::min(data.actor_blend_depth_count, data.actor_blend_count);
        actor_blend_casters = data.actor_blend_caster_count;
        actor_hair_first=data.actor_hair_first;
        actor_hair_indices=data.actor_hair_count;
        board_blend_first = data.board_blend_first;
        board_blend_indices = data.board_blend_count;
        std::vector<IndexRun> other_actors;
        for (const auto& actor : data.actor_instances)
            other_actors.insert(other_actors.end(), actor.begin(), actor.end());
        std::sort(other_actors.begin(), other_actors.end(), [](const IndexRun& a, const IndexRun& b) { return a.first < b.first; });
        for (const IndexRun range : {IndexRun{board_opaque_first, board_opaque_indices}, {board_blend_first, board_blend_indices},
                                     {actor_opaque_first, actor_opaque_indices}, {actor_blend_first, actor_blend_indices},
                                     {actor_hair_first, actor_hair_indices}})
            for_each_unexcluded(range.first, range.count, other_actors, [&](std::uint32_t first, std::uint32_t count) {
                player_shadow_runs.push_back({first, count});
            });
        collect_water_patches(data);
        map_opaque_runs = cull_runs(data, 0, data.map_opaque_count);
        {
            // View-frustum cull clusters (research/RENDER_CULL_LOD.md): TU3's Optimesh islands when the host attached them
            // (attach_island_clusters, from the map's island sidecar), else HOST blocks (consecutive triangles of one material and cull
            // mode, at most 256 triangles and 32 m on an axis). The sky (family 40) is never culled (map.vert moves it with the camera).
            // Opaque clusters address map_indices directly (the opaque list is uploaded first).
            if (!data.opaque_clusters.empty() || !data.blend_clusters.empty()) {
                map_opaque_clusters = data.opaque_clusters;
                map_blend_clusters = data.blend_clusters;
            } else make_host_clusters(data, map_opaque_clusters, map_blend_clusters);
            tag_cluster_residency(data, map_opaque_clusters, map_blend_clusters); // ==== proxy world ==== before the groups take theirs
            map_residency = data.residency;
            map_opaque_groups = group_clusters(map_opaque_clusters);
            map_blend_groups = group_clusters(map_blend_clusters);
            map_islands = data.island_clusters != 0;
            map_host_islands = data.host_islands;
            map_curtains = data.curtains;
            actor_instance_runs = data.actor_instances;
            map_blend_drawn = data.map_blend_count;
            map_blend_additive_first = map_blend_drawn;
            map_blend_depth_end = 0;
            water_indirect_stride = std::max<std::size_t>(map_opaque_clusters.size(), 1);
            const VkDeviceSize indirect_size = water_indirect_stride * sizeof(VkDrawIndexedIndirectCommand);
            const VkDeviceSize reflection_size = indirect_size * (water_patches.empty() ? 1 : 1 + max_water_reflections);
            for (std::uint32_t f = 0; f < frames_in_flight; ++f) {
                map_indirect[f] = make_buffer(indirect_size, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
                                              VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                void* mapped = nullptr;
                check(vkMapMemory(device, map_indirect[f].memory, 0, indirect_size, 0, &mapped), "vkMapMemory(map indirect)");
                map_indirect_mapped[f] = static_cast<VkDrawIndexedIndirectCommand*>(mapped);
                destroy(reflect_indirect[f]); // HOST mod Live Reflections: the cube face's culled draws
                reflect_indirect[f] = make_buffer(reflection_size, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT,
                                                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                check(vkMapMemory(device, reflect_indirect[f].memory, 0, reflection_size, 0, &mapped), "vkMapMemory(reflection indirect)");
                reflect_indirect_mapped[f] = static_cast<VkDrawIndexedIndirectCommand*>(mapped);
            }
            std::size_t sky = 0;
            for (const DrawCluster& c : map_opaque_clusters) sky += c.never_cull;
            std::cout << "MAP_CULL clusters opaque " << map_opaque_clusters.size() << " blend " << map_blend_clusters.size() << " (never culled "
                      << sky << ") TU3 islands " << data.island_clusters << " in " << map_opaque_groups.size() + map_blend_groups.size()
                      << " model groups, the rest HOST blocks of <= 256 triangles / 32 m; multi-draw indirect "
                      << (multi_draw_indirect ? "on" : "off") << '\n';
            if (map_residency.active()) {
                std::size_t full = 0, proxy = 0, proxy_clusters = 0;
                for (const auto& s : map_residency.sets) {
                    full += s.kind == ResidencySet::full || s.kind == ResidencySet::full_water;
                    proxy += s.kind == ResidencySet::proxy;
                }
                for (const DrawCluster& c : map_opaque_clusters)
                    proxy_clusters += c.residency && map_residency.sets[c.residency].kind == ResidencySet::proxy;
                std::cout << "MAP_RESIDENCY " << map_residency.cells.size() << " Pres cells, " << full << " full-detail cell sets, " << proxy
                          << " proxy cells (" << proxy_clusters << " opaque proxy clusters); reach " << map_residency.reach << " m\n";
            }
        }
        {
            // Static world-shadow casters (research/SHADOWS.md 8): every mesh of the WorldPresentation entities, opaque and blended
            // alike (WorldPresEntity GetShadowCulledMeshList / the Optimesh island lists hold the whole LOD), drawn depth-only
            // without alpha test (827FD170 sets a null pixel shader). Not the sky (family 40: a SkyPresEntity of its own, INFERRED
            // not in WorldPresentation's views). HOST: blocks of at most 256 consecutive triangles stand in for TU3's entity /
            // island AABBs; the map's opaque range, then its blended range (uploaded after every opaque index).
            static_assert(sizeof(assets::SkateVertex) % sizeof(float) == 0);
            constexpr std::size_t stride = sizeof(assets::SkateVertex) / sizeof(float);
            // (weather: the occlusion map's casters leave out every sky: Skate 3's family 40 / flag 128, Skate 1's and 2's skate2_sky;
            // the world-shadow pass's only family 40, and a Skate 2 dome, centred on the eye when drawn, roofed the whole map)
            const auto blocks_of = [&](const std::vector<std::uint32_t>& list, std::uint32_t count, std::uint32_t base, bool weather = false) {
                if (data.vertices.empty() || !count) return std::vector<WorldShadowBlock>{};
                const std::span<const float> positions(&data.vertices.front().position[0], data.vertices.size() * stride);
                // ==== proxy world ==== blocks never span two residency sets (each block casts only while its set is drawn).
                // HOST: a custom map's simplified levels never cast (their full-detail level does): set 0xFFFF, left out below
                const bool opaque_list = &list == &data.opaque_indices;
                const auto set_of = [&](std::uint32_t t) -> std::uint16_t {
                    if (opaque_list && t / 3 < data.lod_hidden.size() && data.lod_hidden[t / 3]) return 0xFFFFu;
                    const auto material = data.vertices[list[t]].material;
                    return material < data.residency.material_set.size() ? data.residency.material_set[material] : 0;
                };
                std::vector<WorldShadowBlock> blocks;
                for (std::uint32_t at = 0; at + 2 < count;) {
                    const std::uint16_t set = set_of(at);
                    std::uint32_t end = at + 3;
                    while (end + 2 < count && set_of(end) == set) end += 3;
                    if (set == 0xFFFFu) { at = end; continue; }
                    auto part = skate3::render::world_shadow_blocks(positions, stride, list, at, end - at, 256, [&](std::uint32_t t) {
                        const auto material = data.vertices[list[t]].material;
                        if (weather && material < data.materials.size() &&
                            (data.materials[material].flags & (128u | visual_material_flags::skate2_sky)) != 0u) return false;
                        return material < data.materials.size() && data.materials[material].family != 40u;
                    });
                    for (auto& b : part) { b.first += base; b.residency = set; }
                    blocks.insert(blocks.end(), part.begin(), part.end());
                    at = end;
                }
                return blocks;
            };
            world_shadow_blocks = blocks_of(data.opaque_indices, data.map_opaque_count, 0);
            const auto blended = blocks_of(data.blend_indices, data.map_blend_count, map_total_opaque_indices);
            world_shadow_blocks.insert(world_shadow_blocks.end(), blended.begin(), blended.end());
            weather_occl_blocks = blocks_of(data.opaque_indices, data.map_opaque_count, 0, true);
            const auto weather_blended = blocks_of(data.blend_indices, data.map_blend_count, map_total_opaque_indices, true);
            weather_occl_blocks.insert(weather_occl_blocks.end(), weather_blended.begin(), weather_blended.end());
            weather_occl = {};
        }
        {
            // Park far-set casters (research/SHADOWS.md 9): the shadow view holds every TerrianPresEntity (its render record byte
            // +0x60 is always 1, 82866980, so 82868C10 adds it to all of the skate.Park presentation's views: scene and shadow) and
            // every DMO; their type 0x42 has no character bit, so a park world draws them into the far set. HOST: the triangles of
            // the skate.Park objects merged after the district (VisualMapData::park_vertex_first), opaque then blended range, in
            // runs of one cull mode (the `shadow` technique: FRONT for the culling effects, none for the alpha-test ones).
            park_shadow_runs.clear();
            park_shadow_top = -INFINITY;
            material_culls_back.assign(data.materials.size(), 0);
            for (std::size_t m = 0; m < data.materials.size(); ++m)
                material_culls_back[m] = (data.materials[m].flags & visual_material_flags::culls_back) ? 1 : 0;
            const auto runs_of = [&](const std::vector<std::uint32_t>& list, std::uint32_t count, std::uint32_t base) {
                for (std::uint32_t t = 0; t + 2 < count; t += 3) {
                    const auto v = list[t];
                    if (v < data.park_vertex_first || v >= data.vertices.size()) continue;
                    const auto material = data.vertices[v].material;
                    const bool culls = material < data.materials.size() && (data.materials[material].flags & visual_material_flags::culls_back);
                    for (std::uint32_t k = 0; k < 3; ++k) park_shadow_top = std::max(park_shadow_top, data.vertices[list[t + k]].position[1]);
                    if (!park_shadow_runs.empty() && park_shadow_runs.back().first + park_shadow_runs.back().count == base + t &&
                        park_shadow_runs.back().cull_back == culls)
                        park_shadow_runs.back().count += 3;
                    else park_shadow_runs.push_back({base + t, 3, culls});
                }
            };
            runs_of(data.opaque_indices, data.map_opaque_count, 0);
            runs_of(data.blend_indices, data.map_blend_count, map_total_opaque_indices);
        }
        actor_opaque_runs = cull_runs(data, data.actor_opaque_first, data.actor_opaque_count);
        board_opaque_runs = cull_runs(data, data.board_opaque_first, data.board_opaque_count);
        {
            // Map shader variants (HOST check): the map ranges are drawn with the world variant, the actor / board / hair ranges (the
            // skater model's materials, appended by build_visual_map without a world bank) with the character variant. Counts the
            // triangles whose native program only the other variant holds (expected 0).
            const auto needs_other=[&](std::uint32_t vertex,bool drawn_by_character){
                const auto material=vertex<data.vertices.size()?data.vertices[vertex].material:0u;
                if(material>=data.materials.size()||!data.materials[material].reserved[1])return false;
                const bool world=(data.materials[material].flags&visual_material_flags::native_world)!=0;
                return drawn_by_character?world:!world&&(data.materials[material].flags&visual_material_flags::dynamic_lit)!=0;
            };
            std::size_t other=0;
            const auto scan=[&](const std::vector<std::uint32_t>& list,std::size_t first,std::size_t last,bool drawn_by_character){
                for(std::size_t t=first;t+2<last&&t+2<list.size();t+=3)other+=needs_other(list[t],drawn_by_character);
            };
            scan(data.opaque_indices,0,data.map_opaque_count,false);scan(data.blend_indices,0,data.map_blend_count,false);
            scan(data.opaque_indices,data.map_opaque_count,data.opaque_indices.size(),true);
            scan(data.blend_indices,data.map_blend_count,data.blend_indices.size(),true);scan(data.hair_indices,0,data.hair_indices.size(),true);
            std::cout<<"LOADING map shader variants: world "<<(data.map_opaque_count+data.map_blend_count)/3<<" triangles, character "
                     <<(data.opaque_indices.size()+data.blend_indices.size()+data.hair_indices.size()-data.map_opaque_count-data.map_blend_count)/3
                     <<", needing the other variant "<<other<<'\n';
        }
        map_sun_lit = std::any_of(data.materials.begin(), data.materials.end(), [](const VisualMaterial& m) { return (m.flags & visual_material_flags::host_sun_lit) != 0; });
        map_host_detail = std::any_of(data.materials.begin(), data.materials.end(), [](const VisualMaterial& m) { return (m.flags & visual_material_flags::host_detail) != 0; });
        map_skate1_programs = data.skate1_programs; map_skate2_programs = data.skate2_programs; // ==== per-game programs ====
        map_base_want_off = (map_skate1_programs ? 0u : 1u << 25) | (map_skate2_programs ? 0u : 1u << 26); // (this map's games)
        ensure_base_games(); // (at once: a loading-screen frame presented below already has this map's mask)
        { // ==== performance ==== SKATE3_ALPHA_CENSUS=1 (diagnostic): the map's triangles by alpha mode and retail family
            static const bool census = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_ALPHA_CENSUS") == 0 && v && *v == '1'; std::free(v); return on; }();
            if (census) {
                std::map<std::pair<std::uint32_t, std::uint32_t>, std::size_t> by; // (alpha mode, family) -> triangles
                const auto scan = [&](const std::vector<std::uint32_t>& list, std::size_t count) {
                    for (std::size_t t = 0; t + 2 < count && t + 2 < list.size(); t += 3) {
                        const auto m = data.vertices[list[t]].material;
                        if (m < data.materials.size()) ++by[{data.materials[m].alpha_mode, data.materials[m].family}];
                    }
                };
                scan(data.opaque_indices, data.map_opaque_count);
                scan(data.blend_indices, data.map_blend_count);
                std::cout << "ALPHA_CENSUS (alpha mode / family: triangles)";
                for (const auto& [k, n] : by) std::cout << ' ' << k.first << '/' << k.second << ':' << n;
                std::cout << '\n';
                // where the cut-out (and blended) foliage is densest: 50 m cells by summed triangle area, the lowest vertex as the ground
                struct Cell { double area = 0; std::size_t triangles = 0; float low = 1e30f; };
                for (const std::uint32_t mode : {1u, 2u}) {
                    std::map<std::pair<int, int>, Cell> cells;
                    const auto& list = mode == 1u ? data.opaque_indices : data.blend_indices;
                    const std::size_t count = mode == 1u ? data.map_opaque_count : data.map_blend_count;
                    for (std::size_t t = 0; t + 2 < count && t + 2 < list.size(); t += 3) {
                        const auto& a = data.vertices[list[t]], & b = data.vertices[list[t + 1]], & c = data.vertices[list[t + 2]];
                        if (a.material >= data.materials.size() || data.materials[a.material].alpha_mode != mode) continue;
                        const float ux = b.position[0] - a.position[0], uy = b.position[1] - a.position[1], uz = b.position[2] - a.position[2];
                        const float vx = c.position[0] - a.position[0], vy = c.position[1] - a.position[1], vz = c.position[2] - a.position[2];
                        const float cx = uy * vz - uz * vy, cy = uz * vx - ux * vz, cz = ux * vy - uy * vx;
                        Cell& cell = cells[{static_cast<int>(std::floor(a.position[0] / 50.f)), static_cast<int>(std::floor(a.position[2] / 50.f))}];
                        cell.area += 0.5 * std::sqrt(double(cx) * cx + double(cy) * cy + double(cz) * cz);
                        ++cell.triangles;
                        cell.low = std::min({cell.low, a.position[1], b.position[1], c.position[1]});
                    }
                    std::vector<std::pair<std::pair<int, int>, Cell>> top(cells.begin(), cells.end());
                    std::sort(top.begin(), top.end(), [](const auto& x, const auto& y) { return x.second.area > y.second.area; });
                    std::cout << "ALPHA_CENSUS densest " << (mode == 1u ? "alpha-tested" : "blended") << " cells (centre x,z low y: m2 triangles)";
                    for (std::size_t i = 0; i < top.size() && i < 8; ++i)
                        std::cout << ' ' << top[i].first.first * 50 + 25 << ',' << top[i].first.second * 50 + 25 << " y" << top[i].second.low << ':'
                                  << static_cast<long>(top[i].second.area) << "m2/" << top[i].second.triangles;
                    std::cout << '\n';
                }
            }
        }
        upload(map_materials, data.materials.data(), data.materials.size() * sizeof(VisualMaterial),
               static_cast<std::uint32_t>(data.materials.size()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,progress,
               live_model.valid ? VkDeviceSize{data.reserve_model_materials} * sizeof(VisualMaterial) : 0);
        { // ==== world bank ==== (map_world_bank) each material's row copied out of the bank texture it names
            constexpr std::size_t row = 96;
            std::vector<std::uint32_t> bank(row);
            for (std::size_t m = 1; m < data.materials.size(); ++m) {
                const std::uint32_t id = data.materials[m].reserved[1];
                if (!id || id > source.size() || source[id - 1].name != "__native_world_inputs") continue;
                const auto& rgba = source[id - 1].rgba;
                if (m * row * 4 > rgba.size()) throw std::runtime_error("Vulkan: the world input bank has no row for a material that names it");
                if (bank.size() < m * row) bank.resize(data.materials.size() * row);
                std::memcpy(bank.data() + (m - 1) * row, rgba.data() + (m - 1) * row * 4, row * 4);
            }
            upload(map_world_bank, bank.data(), bank.size() * sizeof(std::uint32_t), static_cast<std::uint32_t>(bank.size()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, progress);
            // ==== program census ==== ==== park census ==== the program each row runs, as map.frag picks it: outside a skate park
            // word 24 (`default`); in one a DMO (word 26 = 1) its word 27 (`skatepark`), a static material (word 26 = 2) word 27
            // where its effect has one, word 24 otherwise. Row r is material r + 1.
            const std::size_t bank_rows = bank.size() / row;
            const auto program_of = [&](std::size_t r, bool park) -> std::uint32_t {
                const std::uint32_t w24 = bank[r * row + 24], w26 = bank[r * row + 26], w27 = bank[r * row + 27];
                return !park ? w24 : w26 == 1u ? w27 : w26 == 2u && w27 ? w27 : w24;
            };
            // ==== quick set ==== each material's triangles in the static world's two lists
            std::vector<std::uint64_t> triangles(bank_rows + 1, 0);
            for (const auto list : {std::span(data.opaque_indices).first(data.map_opaque_count), std::span(data.blend_indices).first(data.map_blend_count)})
                for (std::size_t i = 0; i + 2 < list.size(); i += 3)
                    if (const std::uint32_t m = data.vertices[list[i]].material; m < triangles.size()) ++triangles[m];
            for (int park = 0; park < 2; ++park) {
                ProgramBits named{};
                std::map<std::uint32_t, std::uint64_t> weight; // a program -> the triangles its materials shade
                std::uint64_t total = 0;
                for (std::size_t r = 0; r < bank_rows; ++r)
                    if (const std::uint32_t id = program_of(r, park != 0)) {
                        named[(id >> 5) & 7u] |= 1u << (id & 31u);
                        weight[id] += triangles[r + 1];
                        total += triangles[r + 1];
                    }
                std::vector<std::pair<std::uint64_t, std::uint32_t>> heaviest;
                for (const auto& [id, w] : weight) heaviest.push_back({w, id});
                std::sort(heaviest.rbegin(), heaviest.rend());
                ProgramBits quick{};
                std::uint64_t held = 0;
                std::size_t taken = 0;
                // the plain path has no sky and no water (map.frag s3_performance_keeps): their programs are in every quick set,
                // or the sky is white until the whole set is in
                for (std::size_t r = 0; r < bank_rows && r + 1 < data.materials.size(); ++r) {
                    const VisualMaterial& v = data.materials[r + 1];
                    if ((v.flags & (visual_material_flags::water_surface | 128u | visual_material_flags::skate2_sky)) == 0u && v.family != 40u) continue;
                    if (const std::uint32_t id = program_of(r, park != 0)) quick[(id >> 5) & 7u] |= 1u << (id & 31u);
                }
                for (const auto& [w, id] : heaviest) {
                    if (taken >= 8 || held * 10 >= total * 9) break;
                    quick[(id >> 5) & 7u] |= 1u << (id & 31u);
                    held += w, ++taken;
                }
                map_programs[park] = program_census_on ? named : all_programs;
                const bool quick_here = program_census_on && quick_set_on && taken != 0 && programs_missing(quick, named) > 0;
                map_quick_programs[park] = quick_here ? quick : map_programs[park];
                std::cout << "PROGRAM_CENSUS " << (park ? "park" : "plain") << " frames: " << weight.size() << " programs on "
                          << programs_missing(ProgramBits{}, named) << " of 256 census bits" << (program_census_on ? "" : " (off: every set holds every program)")
                          << "; quick set: " << (quick_here ? std::to_string(taken) + " programs, " + std::to_string(total ? held * 100 / total : 0) + " % of " : std::string("none, "))
                          << total << " static triangles\n";
            }
        }

        stage("descriptors");
        // Basic sampling: repeat, trilinear, 8x anisotropic. Original sampler state is not recovered.
        VkSamplerCreateInfo s{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        s.magFilter = s.minFilter = VK_FILTER_LINEAR;
        s.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        s.addressModeU = s.addressModeV = s.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        s.anisotropyEnable = VK_TRUE;
        s.maxAnisotropy = std::min(options.max_anisotropy > 0.f ? options.max_anisotropy : 8.f, limits.maxSamplerAnisotropy);
        s.maxLod = VK_LOD_CLAMP_NONE;
        check(vkCreateSampler(device, &s, nullptr, &samplers[0]), "vkCreateSampler(base)");
        auto decal_sampler=s;decal_sampler.addressModeU=decal_sampler.addressModeV=decal_sampler.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        check(vkCreateSampler(device,&decal_sampler,nullptr,&samplers[3]),"vkCreateSampler(decal clamp)");
        // Lightmap atlas: clamped, bilinear, mip 0, no anisotropy (recomp scene.hlsl's recorded fetch).
        VkSamplerCreateInfo lm = s;
        lm.addressModeU = lm.addressModeV = lm.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        lm.anisotropyEnable = VK_FALSE;
        lm.maxAnisotropy = 1.f;
        lm.maxLod = 0.f;
        check(vkCreateSampler(device, &lm, nullptr, &samplers[1]), "vkCreateSampler(lightmap)");
        // Environment cube: trilinear over the generated per-face mips (diagnostic choice).
        VkSamplerCreateInfo env = s;
        env.addressModeU = env.addressModeV = env.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        env.anisotropyEnable = VK_FALSE;
        env.maxAnisotropy = 1.f;
        check(vkCreateSampler(device, &env, nullptr, &samplers[2]), "vkCreateSampler(environment)");

        if(!reuse_pipelines&&!adopt_prepared)map_set_layout=make_map_set_layout(slots,cube_slots);
        // one set per frame in flight (world texture streaming swaps a frame's set only after that frame's fence)
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, static_cast<std::uint32_t>((slots + cube_slots + map_extra_sampled_images) * frames_in_flight)},
                                              {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 3 * frames_in_flight},
                                              {VK_DESCRIPTOR_TYPE_SAMPLER, static_cast<std::uint32_t>((samplers.size() + 4) * frames_in_flight)}};
        VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        if (texture_arrays_uab) pi.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT; // ==== texture limits ====
        pi.maxSets = frames_in_flight;
        pi.poolSizeCount = static_cast<std::uint32_t>(std::size(sizes));
        pi.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pi, nullptr, &map_pool), "vkCreateDescriptorPool(map)");
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = map_pool;
        std::array<VkDescriptorSetLayout, frames_in_flight> set_layouts;
        set_layouts.fill(map_set_layout);
        ai.descriptorSetCount = frames_in_flight;
        ai.pSetLayouts = set_layouts.data();
        check(vkAllocateDescriptorSets(device, &ai, map_sets.data()), "vkAllocateDescriptorSets(map)");
        map_set = map_sets[frame];
        std::vector<VkDescriptorImageInfo> image_infos(slots);
        for (std::size_t i = 0; i < slots; ++i)
            image_infos[i] = {VK_NULL_HANDLE, i<textures.size()&&textures[i].view ? textures[i].view : textures[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        std::array<VkDescriptorImageInfo, std::tuple_size_v<decltype(samplers)>> sampler_infos{};
        for (std::size_t i = 0; i < samplers.size(); ++i) sampler_infos[i].sampler = samplers[i];
        std::vector<VkDescriptorImageInfo> cube_infos(cube_slots);
        for (std::size_t i = 0; i < cube_slots; ++i)
            cube_infos[i] = {VK_NULL_HANDLE, i<cube_textures.size()&&cube_textures[i].view ? cube_textures[i].view : cube_textures[0].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const VkDescriptorBufferInfo materials_info{map_materials.buffer, 0, VK_WHOLE_SIZE};
        const VkDescriptorBufferInfo world_bank_info{map_world_bank.buffer, 0, VK_WHOLE_SIZE};
        for (std::size_t i = 0; i < map_sets.size(); ++i) {
            const auto set = map_sets[i];
            const VkDescriptorBufferInfo glow_info{glow_buffers[i].buffer, 0, glow_buffers[i].size};
            VkWriteDescriptorSet writes[6]{};
            writes[5] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 25, 0, 1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &world_bank_info, nullptr};
            writes[0] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 0, 0, static_cast<std::uint32_t>(slots),
                         VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, image_infos.data(), nullptr, nullptr};
            writes[1] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 1, 0, 1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &materials_info, nullptr};
            writes[2] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 2, 0, static_cast<std::uint32_t>(samplers.size()),
                         VK_DESCRIPTOR_TYPE_SAMPLER, sampler_infos.data(), nullptr, nullptr};
            writes[3] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 3, 0, static_cast<std::uint32_t>(cube_slots),
                         VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, cube_infos.data(), nullptr, nullptr};
            writes[4] = {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 17, 0, 1,
                         VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &glow_info, nullptr};
            vkUpdateDescriptorSets(device, 6, writes, 0, nullptr);
        }
        glow_texture_keys.clear();
        glow_uploaded.fill(nullptr);
        for (std::size_t i = 0; i < source.size() && i + 1 < glow_texture_slots; ++i)
            if (!source[i].name.empty()) glow_texture_keys[source[i].name].push_back(static_cast<std::uint32_t>(i+1));
        stream_slots.assign(slots, {});
        stream_cube_of.clear(); // ==== world streaming ==== a cube map's stream copies go to its binding 3 element
        for (std::size_t k = 0; k < data.environment_textures.size(); ++k)
            stream_cube_of.emplace(data.environment_textures[k], static_cast<std::uint32_t>(k + 1));
        build_ocean_field(data); // ==== the ocean ====
        write_map_shadow_descriptors();

        if(!reuse_pipelines&&!adopt_prepared)map_layout=make_map_pipeline_layout(map_set_layout);
        if(reuse_pipelines){
            std::cout<<"LOADING pipelines reused capacity="<<slots<<" cubes="<<cube_slots<<'\n';
            ensure_base_games();
            stage("complete");return stats;
        }
        stage("pipelines");
        if(adopt_prepared){ // ==== loading times ==== the start-up compile (waiting for it if it still runs)
            start_map_pipelines(); // nobody asked for it earlier: it starts here
            const auto waited=std::chrono::steady_clock::now();
            const bool was_ready=!prepared_map.pending.valid()||prepared_map.pending.wait_for(std::chrono::seconds(0))==std::future_status::ready;
            if(prepared_map.pending.valid()){
                while(progress&&prepared_map.pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)progress();
                const auto ready=prepared_map.pending.get();
                adopt_map_pipelines(ready,prepared_map.stand_in);
                map_base_off=prepared_map.stand_in?0u:map_game_bits;
            }
            std::cout<<"LOADING map pipelines from the start-up compile"<<(map_base_stand_in?" (the stand-in set)":"")<<" ("<<(was_ready?"ready":"waited")<<" "
                     <<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-waited).count()<<" ms, started "
                     <<std::chrono::duration<double,std::milli>(waited-prepared_map.started).count()<<" ms before) capacity="<<slots<<" cubes="<<cube_slots<<'\n';
            ensure_base_games();
            stage("complete");
            return stats;
        }
        // ==== loading times ==== a per-map layout: the start-up compile finishes first (one compile at a time loads / saves the cache)
        while(prepared_map.pending.valid()&&prepared_map.pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)if(progress)progress();else prepared_map.pending.wait();
        const auto compile=[&]{return compile_map_pipelines(map_layout,map_base_want_off,0,false,false,true);};
        std::array<VkPipeline,mp_count> ready;
        if(progress){auto pending=std::async(std::launch::async,compile);
            try{while(pending.wait_for(std::chrono::milliseconds(0))!=std::future_status::ready)progress();}
            catch(...){load_compile_left=std::move(pending);throw;} // ==== closing ==== the load was given up: the compile is not waited for here
            ready=pending.get();
        }else ready=compile();
        adopt_map_pipelines(ready);
        map_base_off=map_base_want_off;
        map_texture_capacity=slots;map_cube_capacity=cube_slots;
        stage("complete");
        return stats;
    }

    // ==== live looks ==== (VulkanRenderer::update_visual_model; visual_map.hpp VisualModelUpdate) The skater model's part of the
    // uploaded map replaced in place. Every draw of the model takes its ranges by first / count, so the new lists go after the
    // uploaded ones (live_model.index_first) and the old model's indices stay where they are, undrawn.
    bool update_visual_model(VisualModelUpdate u, std::span<const assets::SkateTexture* const> source, std::span<const std::uint64_t> serials) {
        if (!map_set || !live_model.valid || !map_vertices.buffer || !map_indices.buffer || !map_materials.buffer || textures.empty()) return false;
        if (u.index_first != live_model.index_first || u.material_first != live_model.material_first || u.texture_first != live_model.texture_first ||
            u.vertex_first != model_vertex_first || u.texture_first > textures.size())
            return false;
        if (u.indices.size() > live_model.index_capacity || u.vertices.size() > live_model.vertex_capacity || u.materials.size() > live_model.material_capacity)
            return false;
        const std::size_t actual_slots = std::size_t{u.texture_first} + source.size(); // the white slot, the map's textures, the model's
        if (actual_slots > map_texture_capacity) return false;
        for (const VisualMaterial& m : u.materials)
            if (m.albedo >= actual_slots || m.lightmap >= actual_slots || m.decal >= actual_slots || m.normal >= actual_slots || m.specular >= actual_slots ||
                m.environment >= cube_textures.size() || ((m.flags & visual_material_flags::skate2_lightmap) ? (m.reserved[0] & 0x1FFFFFFFu)
                                                          : (m.flags & visual_material_flags::host_detail) ? (m.reserved[0] & 0xFFFFu) : m.reserved[0]) >= actual_slots ||
                m.reserved[1] >= actual_slots)
                return false;
        const std::uint32_t vertex_end = u.vertex_first + static_cast<std::uint32_t>(u.vertices.size());
        for (const std::uint32_t index : u.indices)
            if (index < u.vertex_first || index >= vertex_end) return false;
        for (const auto& v : u.vertices)
            if (v.material < u.material_first || v.material >= u.material_first + u.materials.size()) return false;

        auto lap_mark = std::chrono::steady_clock::now();
        std::ostringstream laps;
        const auto lap = [&](const char* what) {
            const auto now = std::chrono::steady_clock::now();
            laps << ' ' << what << ' ' << std::chrono::duration<double, std::milli>(now - lap_mark).count();
            lap_mark = now;
        };
        vkDeviceWaitIdle(device);
        lap("idle");
        // The textures. One the uploaded model holds under the same serial keeps its image, whatever its slot is now, and is
        // not read; the others are uploaded; what the new model no longer names is destroyed. A stream copy shown in a slot
        // (DebugViewer::patch_character_maps) stays only while its texture stays in that slot.
        const std::size_t first = u.texture_first, old_slots = textures.size();
        std::unordered_map<std::uint64_t, std::size_t> held;
        for (std::size_t id = first; id < old_slots; ++id)
            if (textures[id].live_serial && textures[id].image) held.emplace(textures[id].live_serial, id);
        std::vector<Texture> next(source.size());
        std::vector<std::uint8_t> in_place(source.size(), 0), is_fresh(source.size(), 0);
        std::vector<std::size_t> fresh;
        for (std::size_t i = 0; i < source.size(); ++i) {
            const std::uint64_t serial = i < serials.size() ? serials[i] : 0;
            const auto it = serial ? held.find(serial) : held.end();
            if (it == held.end()) { fresh.push_back(i); is_fresh[i] = 1; continue; }
            next[i] = std::move(textures[it->second]);
            textures[it->second] = {};
            in_place[i] = it->second == first + i;
            held.erase(it);
        }
        for (std::size_t id = first; id < stream_slots.size() && id < std::max(old_slots, actual_slots); ++id) {
            if (id - first < in_place.size() && in_place[id - first]) continue;
            StreamSlot& s = stream_slots[id];
            if (s.image.image) destroy_stream_image(s.image);
            s.wanted.reset();
            s.shown.reset(); // (still queued: stream_uploads drops it, wanted == shown)
        }
        for (auto& dirty : stream_dirty) std::erase_if(dirty, [&](std::uint32_t id) { return id >= first; }); // every set is written below
        for (std::size_t id = first; id < old_slots; ++id)
            if (textures[id].image) retire_map_texture(textures[id], false);
        textures.resize(first);
        if (!fresh.empty()) {
            std::vector<assets::SkateTexture> pixels;
            pixels.reserve(fresh.size());
            for (const std::size_t i : fresh) pixels.push_back(*source[i]);
            std::vector<Texture> uploaded;
            upload_textures(pixels, false, false, &uploaded, {}, {}, 1); // uploaded[k + 1] is pixels[k]
            for (std::size_t k = 0; k < fresh.size(); ++k) next[fresh[k]] = std::move(uploaded[k + 1]);
        }
        std::uint64_t texture_bytes = 0;
        for (std::size_t i = 0; i < next.size(); ++i) {
            next[i].live_serial = i < serials.size() ? serials[i] : 0;
            texture_bytes += next[i].allocation_bytes;
        }
        textures.insert(textures.end(), std::make_move_iterator(next.begin()), std::make_move_iterator(next.end()));
        // the playing Edit Skater graphics (animated_decals): the model's slots are these now; a video still shown keeps playing
        for (auto& entry : animated_decals) std::erase_if(entry.second.slots, [&](std::uint32_t slot) { return slot >= first; });
        for (std::size_t i = 0; i < source.size(); ++i) {
            const auto& t = *source[i];
            if (!t.original && t.width && t.height && assets::plays_as_cas_video(t.name)) {
                auto& decal = animated_decals[{t.name, t.width, t.height}];
                decal.slots.push_back(static_cast<std::uint32_t>(first + i));
                if (is_fresh[i]) decal.uploaded.reset(); // its picture goes to the new image on the next frame
            }
        }
        std::erase_if(animated_decals, [](const auto& entry) { return entry.second.slots.empty(); });
        map_texture_bytes = map_texture_bytes - std::min(map_texture_bytes, live_model.texture_bytes) + texture_bytes;
        live_model.texture_bytes = texture_bytes;
        // the Glow Painter's texture names (the first glow_texture_slots slots): the model's follow its slots
        for (auto it = glow_texture_keys.begin(); it != glow_texture_keys.end();) {
            std::erase_if(it->second, [&](std::uint32_t slot) { return slot >= first; });
            it = it->second.empty() ? glow_texture_keys.erase(it) : std::next(it);
        }
        for (std::size_t i = 0; i < source.size() && first + i < glow_texture_slots; ++i)
            if (!source[i]->name.empty()) glow_texture_keys[source[i]->name].push_back(static_cast<std::uint32_t>(first + i));
        paint_emission_ranges.resize(std::min(actual_slots, static_cast<std::size_t>(glow_texture_slots)));
        glow_uploaded.fill(nullptr);
        lap("textures");
        if (const std::size_t count = std::max(old_slots, actual_slots) - first) {
            std::vector<VkDescriptorImageInfo> infos(count);
            for (std::size_t k = 0; k < count; ++k) { // (a slot's stream copy while it has one, as write_stream_descriptors)
                const std::size_t id = first + k;
                const VkImageView view = id < stream_slots.size() && stream_slots[id].image.view ? stream_slots[id].image.view
                                         : id < textures.size() && textures[id].view ? textures[id].view : textures[0].view;
                infos[k] = {VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
            }
            for (const VkDescriptorSet set : map_sets) {
                if (!set) continue;
                const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, set, 0, static_cast<std::uint32_t>(first),
                                                 static_cast<std::uint32_t>(count), VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, infos.data(), nullptr, nullptr};
                vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            }
        }

        lap("descriptors");
        // The index lists and the materials: one staging buffer, two copies. The still vertices wait (flush_live_vertices).
        const VkDeviceSize index_bytes = u.indices.size() * sizeof(std::uint32_t), material_bytes = u.materials.size() * sizeof(VisualMaterial);
        if (const VkDeviceSize bytes = index_bytes + material_bytes) {
            Buffer staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            void* mapped = nullptr;
            check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(model update)");
            auto* at = static_cast<std::uint8_t*>(mapped);
            if (index_bytes) std::memcpy(at, u.indices.data(), static_cast<std::size_t>(index_bytes));
            if (material_bytes) std::memcpy(at + index_bytes, u.materials.data(), static_cast<std::size_t>(material_bytes));
            vkUnmapMemory(device, staging.memory);
            one_time_submit([&](VkCommandBuffer cb) {
                if (index_bytes) {
                    const VkBufferCopy region{0, VkDeviceSize{u.index_first} * sizeof(std::uint32_t), index_bytes};
                    vkCmdCopyBuffer(cb, staging.buffer, map_indices.buffer, 1, &region);
                }
                if (material_bytes) {
                    const VkBufferCopy region{index_bytes, VkDeviceSize{u.material_first} * sizeof(VisualMaterial), material_bytes};
                    vkCmdCopyBuffer(cb, staging.buffer, map_materials.buffer, 1, &region);
                }
            });
            destroy(staging);
        }

        lap("copies");
        // The model's ranges, as upload_visual_map takes them from VisualMapData.
        model_vertex_count = static_cast<std::uint32_t>(u.vertices.size());
        live_model.pending_vertices = std::move(u.vertices);
        board_stale.fill(true);
        actor_opaque_first = u.actor_opaque_first;
        actor_opaque_indices = u.actor_opaque_count;
        actor_opaque_casters = u.actor_opaque_caster_count;
        board_opaque_first = u.board_opaque_first;
        board_opaque_indices = u.board_opaque_count;
        actor_blend_first = u.actor_blend_first;
        actor_blend_indices = u.actor_blend_count;
        actor_blend_depth_indices = std::min(u.actor_blend_depth_count, u.actor_blend_count);
        actor_blend_casters = u.actor_blend_caster_count;
        actor_hair_first = u.actor_hair_first;
        actor_hair_indices = u.actor_hair_count;
        board_blend_first = u.board_blend_first;
        board_blend_indices = u.board_blend_count;
        actor_opaque_runs = u.actor_opaque_runs;
        board_opaque_runs = u.board_opaque_runs;
        actor_instance_runs = u.actor_instances;
        actor_excluded_scene.clear();
        for (auto& t : actor_excluded_tile) t.clear();
        std::vector<IndexRun> other_actors;
        for (const auto& actor : u.actor_instances) other_actors.insert(other_actors.end(), actor.begin(), actor.end());
        std::sort(other_actors.begin(), other_actors.end(), [](const IndexRun& a, const IndexRun& b) { return a.first < b.first; });
        player_shadow_runs.clear();
        for (const IndexRun range : {IndexRun{board_opaque_first, board_opaque_indices}, {board_blend_first, board_blend_indices},
                                     {actor_opaque_first, actor_opaque_indices}, {actor_blend_first, actor_blend_indices},
                                     {actor_hair_first, actor_hair_indices}})
            for_each_unexcluded(range.first, range.count, other_actors, [&](std::uint32_t run_first, std::uint32_t count) {
                player_shadow_runs.push_back({run_first, count});
            });
        material_culls_back.resize(std::size_t{u.material_first} + u.materials.size(), 0);
        for (std::size_t m = 0; m < u.materials.size(); ++m)
            material_culls_back[u.material_first + m] = (u.materials[m].flags & visual_material_flags::culls_back) ? 1 : 0;
        for (const VisualMaterial& m : u.materials) { // ==== performance ==== the census only ever widens (map_frame_off)
            if (m.flags & visual_material_flags::host_sun_lit) map_sun_lit = true;
            if (m.flags & visual_material_flags::host_detail) map_host_detail = true;
        }
        lap("ranges");
        std::ostringstream which; // the uploaded textures' places among the model's, as ranges
        for (std::size_t k = 0; k < fresh.size();) {
            std::size_t end = k + 1;
            while (end < fresh.size() && fresh[end] == fresh[end - 1] + 1) ++end;
            which << ' ' << fresh[k];
            if (end - k > 1) which << '-' << fresh[end - 1];
            k = end;
        }
        std::cout << "LIVE_UPLOAD renderer (ms):" << laps.str() << " (" << source.size() - fresh.size() << " textures kept, " << fresh.size()
                  << " uploaded:" << which.str() << ")\n"; // HOST diagnostic
        return true;
    }
    // ==== live looks ==== the still vertices update_visual_model took, into map_vertices: only when a frame draws the model from
    // them (draw()); the game draws it from the posed stream, so a swap mid-game never pays for this copy.
    void flush_live_vertices() {
        auto vertices = std::move(live_model.pending_vertices);
        live_model.pending_vertices = {};
        if (vertices.empty() || !map_vertices.buffer) return;
        vkDeviceWaitIdle(device);
        const VkDeviceSize bytes = vertices.size() * sizeof(assets::SkateVertex);
        Buffer staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(model vertices)");
        std::memcpy(mapped, vertices.data(), static_cast<std::size_t>(bytes));
        vkUnmapMemory(device, staging.memory);
        one_time_submit([&](VkCommandBuffer cb) {
            const VkBufferCopy region{0, VkDeviceSize{model_vertex_first} * sizeof(assets::SkateVertex), bytes};
            vkCmdCopyBuffer(cb, staging.buffer, map_vertices.buffer, 1, &region);
        });
        destroy(staging);
    }

    // ==== loading times ==== the map pipelines' layouts and compile, shared by the per-map path (upload_visual_map) and the fixed
    // layout's start-up compile (prepare_map_pipelines). Unchanged bindings, states and shaders.
    VkDescriptorSetLayout make_map_set_layout(std::size_t slots, std::size_t cube_slots) {
        const VkDescriptorSetLayoutBinding bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, static_cast<std::uint32_t>(slots), VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT, nullptr},
            {2, VK_DESCRIPTOR_TYPE_SAMPLER, static_cast<std::uint32_t>(samplers.size()), VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_VERTEX_BIT, nullptr},
            {3, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, static_cast<std::uint32_t>(cube_slots), VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            // Shadows and deck occlusion (map.frag, research/SHADOWS.md).
            {4, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {5, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {6, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {7, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {8, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {9, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            // 10, the frame block, is set 1 (map_frame_set_layout: ==== texture limits ====); map.vert reads its g_fAnimationTime
            // (water_time) for TU3's UV scroll (visual_material_flags::uv_scroll).
            {11, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // shadowWorld (research/SHADOWS.md 8)
            {12, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // shadowAtlasExponential (SHADOWS.md 9)
            {13, VK_DESCRIPTOR_TYPE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},       // its sampler state 8307E028 (SHADOWS.md 9)
            {14, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // HOST mod: the custom HDRI sky (host_sky.hpp)
            {15, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // HOST mod: the live reflection cube
            {16, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}, // HOST mod: lamp shadows
            {17, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}, // HOST mod: texture glow masks
            {18, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}, // HOST planar water reflection
            {19, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // HOST the ocean's shore field
            {20, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== weather ==== the occlusion map
            {21, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== weather ==== the previous picture
            {22, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== weather ==== the previous depth
            {23, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== weather ==== the wheels' tracks
            {24, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== weather ==== the shoe print
            {25, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},  // ==== world bank ==== map_world_bank
            {26, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}}; // ==== baked reflections ==== the probes
        VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        sl.bindingCount = static_cast<std::uint32_t>(std::size(bindings));
        sl.pBindings = bindings;
        VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info{};
        std::vector<VkDescriptorBindingFlags> flags;
        texture_array_flags(sl, flags_info, flags, bindings, {0, 3}); // ==== texture limits ==== the textures and the cubes
        VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
        check(vkCreateDescriptorSetLayout(device, &sl, nullptr, &set_layout), "vkCreateDescriptorSetLayout(map)");
        return set_layout;
    }
    VkPipelineLayout make_map_pipeline_layout(VkDescriptorSetLayout set_layout) {
        ensure_map_frame_set(); // ==== texture limits ==== set 1: the frame block
        VkPushConstantRange range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushConstants)};
        const VkDescriptorSetLayout sets[2] = {set_layout, map_frame_set_layout};
        VkPipelineLayoutCreateInfo l{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        l.setLayoutCount = 2;
        l.pSetLayouts = sets;
        l.pushConstantRangeCount = 1;
        l.pPushConstantRanges = &range;
        VkPipelineLayout pipeline_layout = VK_NULL_HANDLE;
        check(vkCreatePipelineLayout(device, &l, nullptr, &pipeline_layout), "vkCreatePipelineLayout(map)");
        return pipeline_layout;
    }
    // ==== per-game programs ==== (research/SHADER_LEAN.md 27) a map that needs a game's programs the base set was compiled
    // without (the first map of another game in this run): the wider set from the pipeline cache, else the stand-in set again
    // (the whole one follows behind it in select_map_variant, as at a first boot). Before the map's first frame.
    void ensure_base_games() {
        if (map_base_stand_in || !map_base[mp_world_opaque] || !(map_base_off & ~map_base_want_off)) return;
        std::array<VkPipeline,mp_count> wider{};
        if (pipeline_cache_control) wider = compile_map_pipelines(map_layout, map_base_want_off, 0, true, false, true);
        const bool stand_in = !wider[mp_world_opaque];
        auto old = map_base;
        if (stand_in) {
            wider = compile_map_pipelines(map_layout, 0, 0, false, true);
            // The skater keeps its own programs meanwhile (the stand-in's plain shading draws hair as thin see-through strands:
            // user 2026-12-15, "when in the skate 2 map the hair is wrong"): the present base set's character pipelines stay. The
            // character shader holds no world program, so no game bit touches it. The stand-in's own go with the old world ones.
            for (const std::size_t i : {std::size_t{mp_char_opaque}, std::size_t{mp_char_blend}, std::size_t{mp_hair_back}, std::size_t{mp_hair_front},
                                        std::size_t{mp_char_blend_depth}})
                if (old[i] && wider[i]) std::swap(wider[i], old[i]);
        }
        vkDeviceWaitIdle(device);
        map_base = wider; map_base_stand_in = stand_in; map_base_off = stand_in ? 0u : map_base_want_off;
        use_map_set(map_base);
        for (const auto pipeline : old) destroy_map_pipeline(pipeline);
        std::cout << "LOADING map pipelines: this map needs another game's programs: "
                  << (stand_in ? "the stand-in set until the wider base set is compiled" : "the wider base set from the pipeline cache") << '\n';
    }
    void adopt_map_pipelines(const std::array<VkPipeline,mp_count>& ready,bool stand_in=false) {
        if(map_base!=ready&&(!map_variants.empty()||!map_pending.empty())){vkDeviceWaitIdle(device);drop_map_variants();} // variants of another set
        map_base=ready;
        map_base_stand_in=stand_in;
        use_map_set(ready);
    }
    // The map pipelines draw_scene binds: the base set's or a frame feature variant's (select_map_variant).
    void use_map_set(const std::array<VkPipeline,mp_count>& ready) {
        map_opaque_pipeline=ready[mp_world_opaque];map_blend_pipeline=ready[mp_world_blend];
        map_lean_pipeline=map_lean_on?ready[mp_world_lean]:VkPipeline{VK_NULL_HANDLE}; // ==== performance ==== (none in the base set)
        char_opaque_pipeline=ready[mp_char_opaque];char_blend_pipeline=ready[mp_char_blend];char_blend_depth_pipeline=ready[mp_char_blend_depth];
        hair_back_faces=ready[mp_hair_back];hair_front_faces=ready[mp_hair_front];
        park_foreground_pipeline=ready[mp_foreground];park_mask_pipeline=ready[mp_park_mask];park_char_mark_pipeline=ready[mp_park_char_mark];
        dmo_ghost_depth_pipeline=ready[mp_ghost_depth];dmo_ghost_blend_pipeline=ready[mp_ghost_blend]; // ==== DMO ghost ====
        reflect_pipeline=ready[mp_reflect]; // HOST mod Live Reflections
        depth_prepass_pipeline=ready[mp_depth_prepass]; // ==== optimize ==== / ==== performance mode ====
        // ==== glow cards ==== a variant has none of its own (compile_map_pipelines): the base set's draws them
        map_blend_add_pipeline=ready[mp_world_blend_add]?ready[mp_world_blend_add]:map_base[mp_world_blend_add];
    }

    // ==== frame feature variants ==== (research/PERFORMANCE.md) map.frag s3_frame_off for this frame: each bit is set by the same
    // test as its block's condition in map.frag, so a block left out could not have run in this frame.
    std::uint32_t map_frame_off(const ShadowUniform& u, bool glass_response) const {
        enum : std::uint32_t {detail = 1, refinements = 2, skin = 4, lamps = 8, sky = 16, glow = 32, paint_glow = 64, atmosphere = 128,
                              dynamic = 256, water_planes = 512, live_reflect = 1024, ocean = 2048, ocean_foam = 4096, caustics = 8192,
                              glitter = 16384, whitecaps = 32768, fine_waves = 65536, crest = 131072, programs = 262144, weather = 524288,
                              weather_wet = 1048576, weather_snow = 2097152};
        std::uint32_t off = 0;
        if (u.host_glow_params[3] <= 0.5f || (map_census_on && !map_host_detail)) off |= detail; // host_detail: host_glow_params.w > 0.5 and a host_detail material
        if (u.host_atmos[3] <= 0.f && !glass_response) off |= refinements;   // host_scene_refinements(): host_atmos.w > 0; glass: pc.extra.w
        if (u.host_atmos[1] <= 0.f) off |= skin;                              // host_skin: host_atmos.y > 0
        // host_lamp_strength() is 0: mode (host_lamp_params.y) 0, no lights or heads, or not "on" (2) without a custom sky
        const float lamp_mode = u.host_lamp_params[1];
        const bool no_lamp_strength = lamp_mode == 0.f || (u.host_lamp_params[0] == 0.f && u.host_lamp_params[3] == 0.f) ||
                                      (lamp_mode != 2.f && u.host_sky[0] == 0.f);
        if (no_lamp_strength && u.host_lamp_params[0] <= 0.f && u.host_neon_params[0] <= 0.f) off |= lamps; // host_lamps_on / _lit, host_neon_on
        if (u.host_sky[0] == 0.f) off |= sky;                                 // the custom HDRI sky block: host_sky.x != 0
        if (u.host_glow_params[0] <= 0.f && u.host_glow_params[1] <= 0.f) off |= glow; // the two glow blocks: .x > 0, .y > 0
        if (u.flags[3] == 0u) off |= paint_glow;                              // flags.w != 0
        if (u.host_atmos[0] == 0.f && u.host_weather_haze[1] <= 0.f && (u.host_atmos[2] <= 0.f || no_lamp_strength)) off |= atmosphere; // fog (host_atmos.x, the weather's haze), the lamps' halo
        if (u.host_light[0] == 0.f && !map_sun_lit) off |= dynamic;           // host_dynamic: host_light.x != 0 or a FLAG_HOST_SUN_LIT material
        if (u.host_reflect[3] <= 0.f) off |= water_planes;                    // the planar water block: host_reflect.w > 0
        if (u.host_reflect[0] == 0.f) off |= live_reflect;                    // s3_host_live_reflect: host_reflect.x != 0
        // the Water section (host_water.x): without the ocean shader none of its parts can run
        const std::uint32_t water = u.host_water[0];
        if (!(water & 1u)) off |= ocean | ocean_foam | caustics | glitter | whitecaps | fine_waves | crest;
        if (!(water & 2u)) off |= ocean_foam;
        if (!(water & 4u)) off |= caustics;
        if (!(water & 8u)) off |= glitter;
        if (!(water & 16u)) off |= whitecaps;
        if (!(water & 32u)) off |= fine_waves;
        if (!(water & 64u)) off |= crest;
        if (u.host_water[3] & 1u) off |= programs; // ==== performance mode ==== no translated world program runs (host_water.w)
        if (u.host_weather[1] <= 0.f && u.host_weather_ground[0] <= 0.f && u.host_weather_ground[1] <= 0.f && u.host_weather_extra[3] <= 0.f) off |= weather; // ==== weather ==== host_weather.y
        if (u.host_weather_ground[1] <= 0.f && u.host_weather_extra[3] <= 0.f) off |= weather_wet; // no wet ground, no puddles (map.frag OFF_WEATHER_WET)
        if (u.host_weather_ground[0] <= 0.f) off |= weather_snow;                                   // no snow lying (OFF_WEATHER_SNOW)
        // ==== per-game programs ==== (research/SHADER_LEAN.md 27) map.frag S3_NO_SKATE1_PROGRAMS / S3_NO_SKATE2_PROGRAMS: a map
        // with no material on that game's own programs never runs them, so its variants do not compile them (a Skate 3 map's
        // world shader is Skate 3's programs alone, as before the other games' were added)
        if (!map_skate1_programs) off |= 1u << 25;
        if (!map_skate2_programs) off |= 1u << 26;
        // ==== character variants ==== ==== park census ==== (research/SHADER_LEAN.md 32) a park world's frames run the characters'
        // and the world's `skatepark` programs, every other frame their `default` ones (park_flags.x): the frame's set holds the
        // half that runs (map.frag S3_NO_PLAIN_CHARACTERS / S3_NO_PARK_CHARACTERS; programs_for).
        off |= u.park_flags[0] != 0u ? off_park_frame : off_plain_frame;
        return off;
    }
    // Before draw_scene records: this frame's variant when it is compiled, else the base set (and the variant's compile starts). A
    // finished compile joins the list here.
    void select_map_variant() {
        static const bool enabled = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_MAP_VARIANTS") == 0 && v && *v == '0'; std::free(v); return !off; }();
        if (!map_base[mp_world_opaque] || !map_layout || (!enabled && !map_base_stand_in && map_pending.empty())) {
            map_compile_notice.store(-1.f, std::memory_order_relaxed); // ==== shader notice ==== (no map, or nothing to wait for)
            return;
        }
        if (enabled && !map_variant_list_read) {
            map_variant_list_read = true;
            // the three most recent only: the rest of the slots stay free for what this run turns on
            for (const std::uint32_t off : read_map_variant_list())
                if (map_variant_queue.size() < 3) map_variant_queue.push_back(off);
        }
        for (std::size_t n = 0; n < map_pending.size();) { // ==== compile slots ==== every compile that has finished
            if (map_pending[n].result.wait_for(std::chrono::seconds(0)) != std::future_status::ready) { ++n; continue; }
            MapPending done = std::move(map_pending[n]);
            map_pending.erase(map_pending.begin() + static_cast<std::ptrdiff_t>(n));
            try {
                const auto pipelines = done.result.get();
                const double took = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - done.started).count();
                // ==== shader notice ==== (a real compile, not the cache's; not a quick set's: the whole set behind it takes longer,
                // and its bar stood at the end for half a minute)
                if (took > 5000.0 && (done.base || programs_cover(done.programs, programs_for(done.off)))) map_compile_estimate_ms[done.base ? 1 : 0] = took;
                if (done.base && (done.off & ~map_base_want_off)) {
                    // ==== per-game programs ==== a map loaded meanwhile needs a game this set lacks: the stand-in stays, again below
                    for (const auto pipeline : pipelines) destroy_map_pipeline(pipeline);
                    std::cout << "LOADING map pipelines: the base set finished without a game this map needs: compiled again\n";
                } else if (done.base) { // ==== first boot ==== the whole base set, compiled behind the stand-in
                    map_base_off = done.off;
                    vkDeviceWaitIdle(device);
                    const auto stand_in = map_base;
                    map_base = pipelines;
                    map_base_stand_in = false;
                    use_map_set(map_base);
                    for (const auto pipeline : stand_in) destroy_map_pipeline(pipeline);
                    std::cout << "LOADING map pipelines: the whole set ready after " << took << " ms, the stand-in set dropped\n";
                } else if (!pipelines[mp_world_opaque]) { // ==== memory ==== compiled ahead cache-only, and the cache did not have it
                    std::cout << "MAP_VARIANT off=0x" << std::hex << done.off << std::dec << " was not in the pipeline cache: not compiled ahead\n";
                    forget_map_variant(done.off);
                } else {
                    // ==== program census ==== ==== quick set ==== a kept set of this mask (an earlier map's programs, or the quick
                    // set): the one that holds more of this map's programs stays. The whole set replaces the quick one; a quick
                    // set that finishes after the whole one is dropped. ==== first visit ==== A set that holds the map's quick
                    // programs (it may draw in the base set's place: below) beats one that does not, and of two that miss the same
                    // programs (the player is in another scene when it finishes) the larger stays.
                    const ProgramBits& wanted = programs_for(done.off);
                    const auto rank = [&](const ProgramBits& p) { // (lower: the better set for this map)
                        return std::pair{(programs_missing(p, quick_programs_for(done.off)) ? 4096 : 0) + programs_missing(p, wanted), -programs_missing(ProgramBits{}, p)};
                    };
                    bool beaten = false;
                    for (auto it = map_variants.begin(); it != map_variants.end();)
                        if (it->off != done.off) ++it;
                        else if (rank(it->programs) < rank(done.programs)) beaten = true, ++it;
                        else {
                            vkDeviceWaitIdle(device);
                            for (const auto pipeline : it->pipelines) destroy_map_pipeline(pipeline);
                            it = map_variants.erase(it);
                        }
                    if (beaten) {
                        for (const auto pipeline : pipelines) destroy_map_pipeline(pipeline);
                        continue;
                    }
                    while (map_variants.size() >= map_variants_max) { // the slot of the set used longest ago (the GPU waits once)
                        const auto oldest = std::min_element(map_variants.begin(), map_variants.end(), [](const MapVariant& a, const MapVariant& b) { return a.used < b.used; });
                        vkDeviceWaitIdle(device);
                        for (const auto pipeline : oldest->pipelines) destroy_map_pipeline(pipeline);
                        std::cout << "MAP_VARIANT off=0x" << std::hex << oldest->off << std::dec << " dropped for 0x" << std::hex << done.off << std::dec << '\n';
                        map_variants.erase(oldest);
                    }
                    map_variants.push_back({done.off, pipelines, 0, done.programs});
                    std::cout << "MAP_VARIANT off=0x" << std::hex << done.off << std::dec << " ready after " << took
                              << " ms (" << map_variants.size() << " kept)" << (programs_cover(done.programs, wanted) ? "" : " [the quick set]") << '\n';
                }
                // A remembered mask compiled ahead should come from the pipeline cache in milliseconds; one that took a full compile
                // (the driver did not keep it, or the cache was dropped) leaves the list, so the next run does not spend half a
                // minute of two threads on it again. Used again, it is remembered again.
                if (pipelines[mp_world_opaque] && done.ahead && took > 5000.0) {
                    std::cout << "MAP_VARIANT off=0x" << std::hex << done.off << std::dec << " was not in the pipeline cache: not compiled ahead again\n";
                    forget_map_variant(done.off);
                }
            } catch (const std::exception& e) {
                std::cout << "MAP_VARIANT off=0x" << std::hex << done.off << std::dec << " failed: " << e.what() << " (the base pipelines stay)\n";
                map_variants_failed = true;
                if (done.base) map_base_stand_in = false; // the whole base set's compile: the stand-in stays the base
            }
        }
        // ==== first boot ==== the whole base set behind the stand-in, when nothing else compiles (below: after the frame's own set;
        // never for a Performance Mode frame, OFF_PROGRAMS, whose look the stand-in already draws)
        // HOST diagnostics for this path (research/SHADER_LEAN.md 30): SKATE3_HOLD_BASE_SET=1 never compiles the whole base set (the
        // stand-in stays the base, as on a PC where that compile takes minutes), SKATE3_NEAREST_SET=0 draws the stand-in where the
        // nearest kept set would (the picture before 2026-12-17).
        static const bool hold_base = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_HOLD_BASE_SET") == 0 && v && *v == '1'; std::free(v); return on; }();
        static const bool nearest_on = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_NEAREST_SET") == 0 && v && *v == '0'; std::free(v); return !off; }();
        const auto whole_base = [&] { // (once: not while one compiles)
            if (hold_base || std::any_of(map_pending.begin(), map_pending.end(), [](const MapPending& p) { return p.base; })) return;
            map_pending.push_back({std::async(std::launch::async, [this, layout = map_layout, off = map_base_want_off] {
                                       return compile_map_pipelines(layout, off, map_variant_workers(), false, false, true); }),
                                   map_base_want_off /* the games this run's maps have needed */, false, true, all_programs, std::chrono::steady_clock::now()});
        };
        // ==== shader notice ==== `simpler`: this frame draws with less than its own shaders until a set has compiled
        const auto publish_notice = [&](bool simpler) {
            float notice = -1.f;
            if (simpler && !map_variants_failed) { // (a failed compile: nothing more is coming, the base pipelines stay)
                notice = 0.f;
                // the compile whose end gives this frame its shaders: its own set's, else the whole base set's
                const MapPending* waited = nullptr;
                for (const auto& p : map_pending)
                    if (!p.ahead && (!waited || (!p.base && p.off == frame_off))) waited = &p;
                if (waited)
                    notice = static_cast<float>(std::min(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waited->started).count() /
                                                         map_compile_estimate_ms[waited->base ? 1 : 0], 0.95));
            }
            map_compile_notice.store(notice, std::memory_order_relaxed);
        };
        if (!enabled) {
            if (map_base_stand_in) whole_base();
            publish_notice(map_base_stand_in);
            return;
        }
        if (frame_off == frame_off_settled) ++frame_off_frames;
        else frame_off_settled = frame_off, frame_off_frames = 0;
        // ==== performance ==== (2026-12-11) a custom sky still decoding: its mask is the retail sky's (OFF_SKY) until it arrives, a
        // second or more after the map. That mask used to settle at 90 frames (0.3 s uncapped) and compile first: a whole cold set
        // (~70 s of every thread after an update) the run never used, the real set only after it. Not settled while it loads.
        if (render::host_sky_pending()) frame_off_frames = 0;
        ++map_variant_clock;
        const auto kept = [&](std::uint32_t off) {
            const auto it = std::find_if(map_variants.begin(), map_variants.end(), [&](const MapVariant& v) { return v.off == off && programs_cover(v.programs, programs_for(off)); });
            if (it == map_variants.end()) return static_cast<const std::array<VkPipeline, mp_count>*>(nullptr);
            if (off == frame_off) it->used = map_variant_clock;
            return static_cast<const std::array<VkPipeline, mp_count>*>(&it->pipelines);
        };
        const auto* found = frame_off != 0 ? kept(frame_off) : nullptr;
        if (found && std::find(remembered_variants.begin(), remembered_variants.end(), frame_off) == remembered_variants.end())
            remember_map_variant(frame_off); // used (not only compiled ahead): the next run compiles it first
        // ==== memory ==== no set for this mask: the kept set that leaves out the most blocks, every one of them off this frame too
        std::uint32_t using_off = found ? frame_off : 0u;
        const std::array<VkPipeline, mp_count>* covering = nullptr;
        if (!found && frame_off != 0) {
            MapVariant* best = nullptr;
            for (auto& v : map_variants)
                if ((v.off & ~frame_off) == 0 && programs_cover(v.programs, programs_for(frame_off)) && (!best || std::popcount(v.off) > std::popcount(best->off))) best = &v;
            if (best) best->used = map_variant_clock, covering = &best->pipelines, using_off = best->off;
        }
        // ==== first boot ==== nothing covers the mask and the base is still the stand-in: plain shading (flat hair and skin, plain
        // decals) for as long as this mask's own set compiles, after every load or setting that changes the mask (user 2026-12-17:
        // "when loading in after its like it defaults to performance mode looking hair ... after playing for a bit it fixed itself";
        // their run: 40 s to 4.5 minutes each time). The kept set nearest the mask draws meanwhile: the one with the fewest blocks
        // the frame wants and it leaves out (they are not drawn until the mask's own set is ready). A set without this map's game
        // programs (kept from another game's map) gives its skater alone, the world stays the stand-in's: the character shader
        // holds no world program, so no game bit touches it (ensure_base_games keeps the skater the same way). Not for a
        // Performance Mode frame (OFF_PROGRAMS: the stand-in is its look), nor with a Performance Mode set.
        const std::array<VkPipeline, mp_count>* nearest = nullptr;
        std::array<VkPipeline, mp_count> skater_only{};
        if (nearest_on && !found && !covering && frame_off != 0 && map_base_stand_in && (frame_off & 262144u) == 0u) {
            MapVariant* best = nullptr;
            int best_cost = 0;
            for (auto& v : map_variants) {
                if (v.off & 262144u) continue;
                const std::uint32_t missing = v.off & ~frame_off;
                // (==== program census ==== a set without some of this map's programs draws their materials on the plain path)
                const int cost = std::popcount(missing & map_game_bits) * 4096 + programs_missing(v.programs, programs_for(frame_off)) * 64 + std::popcount(missing & ~map_game_bits);
                if (!best || cost < best_cost) best = &v, best_cost = cost;
            }
            if (best) {
                best->used = map_variant_clock, using_off = best->off, nearest = &best->pipelines;
                if (best->off & ~frame_off & map_game_bits) {
                    skater_only = map_base;
                    for (const std::size_t i : {std::size_t{mp_char_opaque}, std::size_t{mp_char_blend}, std::size_t{mp_hair_back}, std::size_t{mp_hair_front},
                                                std::size_t{mp_char_blend_depth}})
                        if (best->pipelines[i]) skater_only[i] = best->pipelines[i];
                    nearest = &skater_only;
                }
            }
        }
        // ==== first visit ==== (user 2026-12-18: "loading into map, like skate 1 the fps is horrible, and then you reload the map in
        // some kinda way and it like almost doubles the frame rate"; their run: Skate 1's own set, 45 programs, compiled for 52 s and
        // the whole base set drew meanwhile, every block in, until they went through Edit Skater and came back to a finished set).
        // The base is the whole set: a kept set of this very mask that holds the map's quick programs (the quick set, started below
        // as behind the stand-in, or an earlier map's set) draws in its place until the map's own set is ready. The programs it
        // lacks draw on the plain path meanwhile (map.frag): a tenth or so of the static triangles on the maps measured.
        if (nearest_on && !found && !covering && frame_off != 0 && !map_base_stand_in && (frame_off & 262144u) == 0u) {
            MapVariant* best = nullptr;
            const ProgramBits& census_now = programs_for(frame_off);
            for (auto& v : map_variants)
                if (v.off == frame_off && programs_missing(v.programs, quick_programs_for(frame_off)) == 0 &&
                    (!best || programs_missing(v.programs, census_now) < programs_missing(best->programs, census_now))) best = &v;
            if (best) best->used = map_variant_clock, using_off = best->off, nearest = &best->pipelines;
        }
        use_map_set(found ? *found : covering ? *covering : nearest ? *nearest : map_base);
        if (using_off != map_variant_in_use || (using_off == frame_off) != map_variant_in_use_exact || (nearest != nullptr) != map_variant_in_use_nearest) {
            map_variant_in_use = using_off;
            map_variant_in_use_exact = using_off == frame_off;
            map_variant_in_use_nearest = nearest != nullptr;
            std::cout << "MAP_VARIANT using off=0x" << std::hex << using_off << std::dec
                      << (!using_off ? " (the base set)" : nearest ? (map_base_stand_in ? " (the nearest kept set: the base is the stand-in)"
                                                                                       : " (a kept set with the map's quick programs: its own set compiles)")
                                                         : using_off != frame_off ? " (a kept set within the mask)" : "")
                      << " frame mask 0x" << std::hex << frame_off << std::dec << '\n';
        }
        // (never a Performance Mode frame: the stand-in is its look) ==== first visit ==== also while the whole base set draws and
        // this mask's set compiles: the frame rate is lower until then, and the player is told why
        const bool own_compiling = !found && !covering && std::any_of(map_pending.begin(), map_pending.end(), [&](const MapPending& p) {
            return !p.base && !p.ahead && p.off == frame_off; });
        publish_notice((frame_off & 262144u) == 0u && (nearest || (!using_off && map_base_stand_in) || own_compiling));
        if (map_variants_failed) return;
        // ==== compile slots ==== (research/SHADER_LEAN.md 31; user 2026-12-18: "it should not take as long as it does, make it use
        // like as much cpu as you got") the sets compile side by side, map_compile_slots of them, not one after another: the whole
        // base set behind the stand-in beside the frame's own set, and the set of a mask that turns up meanwhile beside both. One
        // compile at a time (the queue before) made each wait for the ones ahead of it: in their run of 2026-12-17 sets of 40 to
        // 125 s each came in after 40, 80, 125 and 269 s, the whole base set after 370 s.
        const auto slot_free = [&] { return map_pending.size() < map_compile_slots(); };
        const auto start = [&](std::uint32_t next, bool ahead, const ProgramBits& with) {
            map_variant_queue.erase(std::remove(map_variant_queue.begin(), map_variant_queue.end(), next), map_variant_queue.end());
            // ==== memory ==== a remembered mask ahead of use: from the cache only. ==== performance ==== (user 2026-12-09: "something in
            // yesterdays playtest EATS performance") one compile thread made the first set of a new build (the pipeline cache missing:
            // ~33 s for each of its six heavy pipelines) ready after 211 s, the playtest's whole DownTown visit and most of University
            // drawn with the base set (every block in: the slowest). Now every hardware thread the free memory holds (~1 GB each, 4 GB
            // left over; map_variant_workers): the whole set at once, ready after its slowest pipeline (44 s cold here, 15 workers).
            // ==== program census ==== `with`: the mask's programs alone (all of them: none passed)
            map_pending.push_back({std::async(std::launch::async, [this, layout = map_layout, next, ahead, programs = with] {
                                       return compile_map_pipelines(layout, next, map_variant_workers(), ahead, false, false, programs == all_programs ? nullptr : &programs); }),
                                   next, ahead, false, with, std::chrono::steady_clock::now()});
        };
        // this frame's own set, once its mask has settled (a full list drops the set used longest ago when this one is ready)
        const ProgramBits& census = programs_for(frame_off);
        const bool own_wanted = frame_off != 0 && !found && std::none_of(map_pending.begin(), map_pending.end(), [&](const MapPending& p) {
            return !p.base && p.off == frame_off && programs_cover(p.programs, census); });
        const bool settled = frame_off_frames >= (covering ? map_variant_settle_covered : map_variant_settle);
        // (HOST diagnostic SKATE3_HOLD_WHOLE_SET=1: the frame's whole set is never compiled, so the quick set, or the stand-in, stays in
        // use: the pictures of research/SHADER_LEAN.md 32)
        static const bool hold_whole = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_HOLD_WHOLE_SET") == 0 && v && *v == '1'; std::free(v); return on; }();
        if (own_wanted && settled && !hold_whole && slot_free()) start(frame_off, false, census);
        // ==== quick set ==== behind the stand-in, beside the frame's whole set: the same mask with the few programs that shade
        // most of the world (map_quick_programs). It is the nearest kept set until the whole one is ready, which then replaces it.
        // ==== first visit ==== Behind the whole base set too (above): not when a kept set covers the frame, nor when a kept set of
        // this mask already holds those programs (an earlier map's).
        const ProgramBits& quick = quick_programs_for(frame_off);
        if ((frame_off & 262144u) == 0u && frame_off != 0 && !found && !covering && settled && quick != census &&
            std::none_of(map_variants.begin(), map_variants.end(), [&](const MapVariant& v) { return v.off == frame_off && programs_missing(v.programs, quick) == 0; }) &&
            std::none_of(map_pending.begin(), map_pending.end(), [&](const MapPending& p) { return !p.base && p.off == frame_off && p.programs == quick; }) &&
            slot_free())
            start(frame_off, false, quick);
        // ==== first boot ==== the whole base set behind the stand-in, beside it (with one slot: after it, the frame's own set is
        // the faster one). Never for a Performance Mode frame (map.frag OFF_PROGRAMS), whose look the stand-in already draws.
        // (a slot is left for the frame's own set while that still waits for its mask to settle)
        if (map_base_stand_in && (frame_off & 262144u) == 0u && frame_off_frames >= map_variant_settle &&
            map_pending.size() + (own_wanted ? 1 : 0) < map_compile_slots()) whole_base();
        // An earlier run's masks (from the pipeline cache: milliseconds) with nothing else compiling and this frame's own in use
        if (!map_pending.empty() || own_wanted || frame_off_frames < map_variant_settle || map_variants.size() >= map_variants_max) return;
        while (!map_variant_queue.empty()) {
            const std::uint32_t next = map_variant_queue.front();
            map_variant_queue.pop_front();
            if (!kept(next)) { start(next, true, programs_for(next)); return; }
        }
    }
    // ==== compile slots ==== the sets that compile at once (select_map_variant): one for every four hardware threads (a set is
    // three long driver jobs, its fragment libraries, each on one thread: compile_map_pipelines), four at most, as far as the free
    // memory holds them (~1 GB a job while the cache misses, 4 GB kept free). One in shader safe mode, as before.
    // SKATE3_COMPILE_SLOTS=N overrides (1: one after another, the queue before).
    std::size_t map_compile_slots() const {
        static const std::size_t forced = [] { char* v = nullptr; std::size_t n = 0; std::size_t slots = 0;
            if (_dupenv_s(&v, &n, "SKATE3_COMPILE_SLOTS") == 0 && v && std::atoi(v) > 0) slots = static_cast<std::size_t>(std::atoi(v)); std::free(v); return slots; }();
        if (forced) return forced;
        std::size_t slots = shader_safe_mode ? 1 : std::clamp<std::size_t>(std::thread::hardware_concurrency() / 4, 1, 4);
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        if (GlobalMemoryStatusEx(&memory)) {
            const std::uint64_t free_gb = memory.ullAvailPhys >> 30;
            slots = std::min<std::size_t>(slots, free_gb > 7 ? static_cast<std::size_t>((free_gb - 4) / 3) : 1);
        }
        return std::max<std::size_t>(1, slots);
    }
    // The variant compile's workers (user 2026-12-09: "make shader compilation use as much as the CPU threads as available on the
    // hardware"): every hardware thread, as far as the free memory holds them (~1 GB of driver memory each while the cache misses,
    // 4 GB kept free, so a PC short of memory does not page); compile_map_pipelines runs at most one a pipeline. The threads run below
    // the game's priority. SKATE3_MAP_VARIANT_WORKERS=N overrides.
    std::size_t map_variant_workers() const {
        std::size_t workers = shader_safe_mode ? 1 : std::max<std::size_t>(1, std::thread::hardware_concurrency()); // ==== shader safety ==== one, as before
        MEMORYSTATUSEX memory{};
        memory.dwLength = sizeof(memory);
        if (GlobalMemoryStatusEx(&memory)) {
            const std::uint64_t free_gb = memory.ullAvailPhys >> 30;
            workers = std::min<std::size_t>(workers, free_gb > 5 ? static_cast<std::size_t>(free_gb - 4) : 1);
        }
        { char* v = nullptr; std::size_t n = 0; if (_dupenv_s(&v, &n, "SKATE3_MAP_VARIANT_WORKERS") == 0 && v && std::atoi(v) > 0) workers = static_cast<std::size_t>(std::atoi(v)); std::free(v); }
        return std::max<std::size_t>(1, workers);
    }
    // local/cache/map-variants.txt: the masks this machine's runs used, most recent last (map_variants_max of them), one hex number a line.
    std::vector<std::uint32_t> remembered_variants;
    std::filesystem::path map_variant_list_path() const { return map_cache_path().parent_path() / "map-variants.txt"; }
    std::vector<std::uint32_t> read_map_variant_list() {
        remembered_variants.clear();
        try {
            skate3::io::ifstream file(map_variant_list_path());
            for (std::string line; std::getline(file, line);) {
                const std::uint32_t off = static_cast<std::uint32_t>(std::strtoul(line.c_str(), nullptr, 16));
                if (off && std::find(remembered_variants.begin(), remembered_variants.end(), off) == remembered_variants.end()) remembered_variants.push_back(off);
            }
        } catch (...) {}
        // the most recent first
        return std::vector<std::uint32_t>(remembered_variants.rbegin(), remembered_variants.rend());
    }
    void forget_map_variant(std::uint32_t off) {
        remembered_variants.erase(std::remove(remembered_variants.begin(), remembered_variants.end(), off), remembered_variants.end());
        write_map_variant_list();
    }
    void remember_map_variant(std::uint32_t off) {
        remembered_variants.erase(std::remove(remembered_variants.begin(), remembered_variants.end(), off), remembered_variants.end());
        remembered_variants.push_back(off);
        while (remembered_variants.size() > map_variants_max) remembered_variants.erase(remembered_variants.begin());
        write_map_variant_list();
    }
    void write_map_variant_list() const {
        try {
            skate3::io::ofstream file(map_variant_list_path(), std::ios::trunc);
            file << "# map pipeline variants this machine used (renderer: map.frag s3_frame_off); compiled ahead from the pipeline cache\n";
            for (const std::uint32_t v : remembered_variants) file << std::hex << v << std::dec << '\n';
        } catch (...) {}
    }
    // The variants go with their layout (destroy_visual_map without keep_pipelines; the device is idle there): a compile still
    // running is waited for, and the base set is put back in use so the caller destroys it as before.
    void retire_map_variants() {
        drop_map_variants();
        if (map_base[mp_world_opaque]) use_map_set(map_base);
        map_base = {};
        map_base_stand_in = false;
    }
    // A compile still running is waited for; every variant's pipelines are destroyed (the caller made sure the GPU is done with them).
    void drop_map_variants() {
        for (auto& p : map_pending) {
            try { for (const auto pipeline : p.result.get()) destroy_map_pipeline(pipeline); } catch (...) {}
        }
        map_pending.clear();
        for (const auto& v : map_variants)
            for (const auto pipeline : v.pipelines) destroy_map_pipeline(pipeline);
        map_variants.clear();
        map_variant_list_read = false; // the next set compiles the remembered masks again
        map_variant_queue.clear();
    }
    // `variant_off` != 0: a frame feature variant (map.frag s3_frame_off) of every map.frag pipeline; `workers_wanted` != 0: that many
    // compile threads (a variant compiles while the game runs: two, not half the CPU).
    // `cache_only`: every pipeline from the pipeline cache, or none (all VK_NULL_HANDLE, nothing compiled; pipeline_cache_control).
    // ==== shader libraries ==== a heavy map fragment shader as a fragment-shader library: its stage (with this thread's s3_frame_off),
    // the layout and a depth state whose write and compare are dynamic (bind_map_pipeline). No multisample state: the pipelines that
    // link it draw multisampled and single-sampled (the reflection cube); the shader reads no per-sample input.
    PipelineLibrary make_fragment_library(std::span<const std::uint32_t> fs, VkPipelineLayout pipeline_layout, VkPipelineCache cache) {
        const VkShaderModule f = module(fs);
        const VkPipelineShaderStageCreateInfo stage{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, f, "main",
                                                    map_fragment_specialization};
        VkPipelineDepthStencilStateCreateInfo depth{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
        depth.depthTestEnable = VK_TRUE;
        depth.depthWriteEnable = VK_TRUE;
        depth.depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
        const VkDynamicState dynamic[] = {VK_DYNAMIC_STATE_DEPTH_WRITE_ENABLE, VK_DYNAMIC_STATE_DEPTH_COMPARE_OP};
        const VkPipelineDynamicStateCreateInfo dyn{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, nullptr, 0, 2, dynamic};
        VkPipelineRenderingCreateInfo rendering{VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO}; // view mask 0, as every pipeline's
        const VkGraphicsPipelineLibraryCreateInfoEXT part{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_LIBRARY_CREATE_INFO_EXT, &rendering,
                                                          VK_GRAPHICS_PIPELINE_LIBRARY_FRAGMENT_SHADER_BIT_EXT};
        VkGraphicsPipelineCreateInfo info{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
        info.pNext = &part;
        info.flags = VK_PIPELINE_CREATE_LIBRARY_BIT_KHR;
        if (map_cache_only && pipeline_cache_control) info.flags |= VK_PIPELINE_CREATE_FAIL_ON_PIPELINE_COMPILE_REQUIRED_BIT;
        info.stageCount = 1;
        info.pStages = &stage;
        info.pDepthStencilState = &depth;
        info.pDynamicState = &dyn;
        info.layout = pipeline_layout;
        VkPipeline library = VK_NULL_HANDLE;
        const auto began = std::chrono::steady_clock::now();
        const VkResult r = vkCreateGraphicsPipelines(device, cache, 1, &info, nullptr, &library);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
        if (ms > 25.) std::cout << "LOADING pipeline_create ms=" << ms << " fs_words=" << fs.size() << " fragment library app_cache=" << (cache != VK_NULL_HANDLE) << '\n';
        vkDestroyShaderModule(device, f, nullptr);
        if (r == VK_PIPELINE_COMPILE_REQUIRED) return {}; // map_cache_only: not in the cache
        check(r, "vkCreateGraphicsPipelines(fragment library)");
        return own_library(library);
    }
    // `stand_in`: ==== first boot ==== the base set with no translated program (map.frag OFF_PROGRAMS: Performance Mode's shading)
    // but its vertex shaders, pre-pass and blocks, a few seconds cold against a minute (research/SHADER_LEAN.md 9).
    std::array<VkPipeline,mp_count> compile_map_pipelines(VkPipelineLayout pipeline_layout, std::uint32_t spec_off = 0, std::size_t workers_wanted = 0,
                                                         bool cache_only = false, bool stand_in = false, bool base_set = false,
                                                         const ProgramBits* programs = nullptr) { // (==== program census ==== nullptr: every program)
        // (`base_set`: the base set, whose mask holds only the game bits it leaves out, map_base_want_off. `variant_off` below is 0
        // for it, as before the base set had a mask: what a variant alone has or lacks goes by it.)
        const std::uint32_t variant_off = base_set ? 0u : spec_off;
        // ==== shader safety ==== while this compile runs its guard is down (shader_guard_enter): a fault inside the driver's compile
        // is found at the next start. (Taking pipelines from the cache only compiles nothing.)
        struct GuardScope { std::remove_pointer_t<decltype(this)>* self; bool on; ~GuardScope() { if (on) self->shader_guard_leave(); } };
        if (!cache_only) shader_guard_enter(variant_off ? "compiling a map shader variant" : "compiling the map shaders");
        const GuardScope guard_scope{this, !cache_only};
        const auto& mb = map_vertex_binding;
        const auto& ma = map_vertex_attributes;
        // Culling follows TU3's per-effect rasterizer state (research/CULLING.md). The opaque pipeline takes the cull mode per draw
        // (cull runs of VisualMaterial culls_back); the sorted blend draw stays unculled and map.frag drops the back faces of culled
        // materials, which gives the same image. Hair: TU3 pass 0 culls CCW (FRONT here), pass 1 culls CW (BACK); its pass 2 (same
        // cull as pass 1, own depth/blend states) is not drawn.
        // Pipeline compilation can take seconds in the driver. A dedicated pipeline
        // cache used only by this worker and unpublished output handles are independent of queue
        // submission/presentation, which remain on the constructing thread.
        // Map shader variants (docs/rendering/WORLD_MATERIALS.md): every pipeline compiles only the variant its draws need, the world
        // one (map_world.vert / .frag: the map and prop buffers) or the character one (map.vert + map_character.frag: the actor and board
        // ranges). HOST: the driver compiles them on parallel workers (the pipeline cache is internally synchronized and a compile
        // shares no state), the largest (character) shaders first; the pipelines and their states are unchanged.
        // ==== performance mode ==== its variant (OFF_PROGRAMS, map.frag) draws the world with the invariant position, as its depth
        // pre-pass does; every other set keeps map_world.vert and has no pre-pass
        constexpr std::uint32_t performance_variant=262144u; // map.frag OFF_PROGRAMS
        const bool performance_set=(variant_off&performance_variant)!=0u;
        const std::span<const std::uint32_t> wv=performance_set?std::span<const std::uint32_t>(map_worldinvariant_vert_spv):std::span<const std::uint32_t>(map_world_vert_spv),
                                             wf=map_world_frag(),cv=map_vert_spv,cf=map_character_frag();
        const VkSpecializationMapEntry off_entry{1, 0, sizeof(std::uint32_t)}; // map.frag constant_id 1
        // ==== per-program pipelines ==== HOST measurement (SKATE3_ONLY_PROGRAM=<program id>, research/SHADER_LEAN.md 7): every map
        // shader of the set specialised to that one world program (map.frag s3_only_program; the picture is wrong: every native
        // world material runs it). For timing the driver's compile of a one-program world shader.
        static const std::uint32_t only_program = [] { char* v = nullptr; std::size_t n = 0; std::uint32_t id = 0;
            if (_dupenv_s(&v, &n, "SKATE3_ONLY_PROGRAM") == 0 && v) id = static_cast<std::uint32_t>(std::strtoul(v, nullptr, 10)); std::free(v); return id; }();
        // HOST measurement (SKATE3_SHADER_SALT=1..7): bits no map shader reads in every fragment specialisation, so neither the
        // app's nor the driver's shader cache has them: a cold compile without touching the driver's cache (shared with other games)
        static const std::uint32_t salt = [] { char* v = nullptr; std::size_t n = 0; std::uint32_t s = 0;
            if (_dupenv_s(&v, &n, "SKATE3_SHADER_SALT") == 0 && v) s = (static_cast<std::uint32_t>(std::strtoul(v, nullptr, 10)) & 7u) << 27; std::free(v); return s; }();
        // ==== program census ==== constant ids 3..10 (map.frag s3_programs_0..7) after the two above, for the world shaders. The
        // character shader holds no world program: its library is compiled without them (character_fragment_spec, in the library
        // task below), so another map's census never compiles it again. (Its pipelines still find it by fragment_spec, the
        // thread's specialisation: make_pipeline.)
        std::array<std::uint32_t, 10> spec_words{spec_off | (stand_in ? performance_variant : 0u) | salt, only_program};
        std::array<VkSpecializationMapEntry, 10> spec_entries{off_entry};
        std::uint32_t spec_count = 1;
        if (only_program) spec_entries[spec_count++] = {2, sizeof(std::uint32_t), sizeof(std::uint32_t)}; // constant_id 2: s3_only_program
        const std::uint32_t character_count = spec_count;
        if (programs)
            for (std::uint32_t k = 0; k < 8; ++k) {
                spec_words[2 + k] = (*programs)[k];
                spec_entries[spec_count++] = {3 + k, static_cast<std::uint32_t>((2 + k) * sizeof(std::uint32_t)), sizeof(std::uint32_t)};
            }
        const VkSpecializationInfo off_spec{spec_count, spec_entries.data(), sizeof spec_words, spec_words.data()};
        // ==== first visit ==== nor a game's programs (map.frag S3_NO_SKATE1_PROGRAMS / S3_NO_SKATE2_PROGRAMS: the world shader
        // alone reads them): its mask always has both game bits, so the first map of another game links the character library the
        // cache already holds (their run: 14 s of a thread for Skate 1's first set, 13 s again for its next mask)
        std::array<std::uint32_t, 10> character_words = spec_words;
        if (!stand_in) character_words[0] |= map_game_bits;
        const VkSpecializationInfo character_spec{character_count, spec_entries.data(), sizeof character_words, character_words.data()};
        const VkSpecializationInfo* const fragment_spec = spec_words[0] || only_program || programs ? &off_spec : nullptr;
        const VkSpecializationInfo* const character_fragment_spec = character_words[0] || only_program ? &character_spec : nullptr;
        // ==== performance ==== (research/PERFORMANCE.md section 16) a variant's lean world opaque pipeline: map.frag with its mask and
        // S3_CLASS_NO_WATER | _NO_SKY | _NO_GLASS (the water, sky-pixel and glass code compiled out), for the clusters whose material
        // has none of those (DrawCluster::full_class). The base set (the start-up compile) has none: its first-boot compile is as before.
        const bool lean_set = variant_off != 0u && map_lean_on;
        const std::uint32_t lean_off = variant_off | 0x1C00000u | salt; // map.frag S3_CLASS_NO_WATER | S3_CLASS_NO_SKY | S3_CLASS_NO_GLASS
        std::array<std::uint32_t, 10> lean_words = spec_words; // (its mask, the same programs)
        lean_words[0] = lean_off;
        std::array<VkSpecializationMapEntry, 9> lean_entries{off_entry};
        std::uint32_t lean_count = 1;
        if (programs) for (std::uint32_t k = 0; k < 8; ++k) lean_entries[lean_count++] = {3 + k, static_cast<std::uint32_t>((2 + k) * sizeof(std::uint32_t)), sizeof(std::uint32_t)};
        const VkSpecializationInfo lean_spec{lean_count, lean_entries.data(), sizeof lean_words, lean_words.data()};
        {
            load_map_pipeline_cache();
            const std::array<std::function<VkPipeline()>,mp_count> jobs{
                [&]{return make_pipeline(cv,cf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,true);},
                [&]{return make_pipeline(cv,cf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,pipeline_layout,true,true,VK_CULL_MODE_NONE,false,map_pipeline_cache);},
                // ==== hair depth ==== (HOST) the two blended hair passes test depth strictly (GREATER, reverse-Z): they draw only in
                // front of the opaque core the char blend-depth pipeline laid first (map.frag pc.mode.w == 2), not over it again
                [&]{return make_pipeline(cv,cf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,pipeline_layout,true,true,VK_CULL_MODE_FRONT_BIT,true,map_pipeline_cache,false,false,VK_COMPARE_OP_GREATER);},
                [&]{return make_pipeline(cv,cf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,pipeline_layout,true,true,VK_CULL_MODE_BACK_BIT,true,map_pipeline_cache,false,false,VK_COMPARE_OP_GREATER);},
                [&]{ // (the world opaque pipeline: ==== performance ==== its depth states dynamic, map_dynamic_depth)
                    map_dynamic_depth=true;VkPipeline made=VK_NULL_HANDLE;
                    try{made=make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,true);}
                    catch(...){map_dynamic_depth=false;throw;}
                    map_dynamic_depth=false;return made;},
                [&]{return make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,pipeline_layout,true,true,VK_CULL_MODE_NONE,false,map_pipeline_cache);},
                // skate.Park `foreground` pass 0: depth-stencil state 8307DDB0 / 8307DDB8 (depth ALWAYS, write on), blend 8307DE80
                // (opaque); the rasterizer is the effect's (830782E0 BACK for the decal / diffuse / dynamicobject effects, 830782E8
                // two-sided for the alphatest ones): unculled here, map.frag drops the back faces of the materials TU3 culls.
                [&]{return make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,false,false,VK_COMPARE_OP_ALWAYS);},
                // ==== DMO ghost ==== dynamicobject `ghost` 0xEFCD14BE (cull/techs.json): pass 0 depth-stencil 8307DDA0 (LESSEQUAL, write)
                // with blend 8307DE88 (colour write off), pass 1 8307DDD0 (LESSEQUAL, write; its stencil REPLACE 255 has no reader in an
                // open world's set 21: not reproduced) with 8307DE9C (SRC_ALPHA / INV_SRC_ALPHA, RGB write, alpha test GREATEREQUAL 1:
                // map.frag's discard); rasterizer 830782E0 (BACK): unculled here, map.frag drops the culled materials' back faces.
                [&]{return make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,false,false,VK_COMPARE_OP_GREATER_OR_EQUAL,0);},
                [&]{return make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,true,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,false,false,VK_COMPARE_OP_GREATER_OR_EQUAL,
                                         VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT);},
                // the stencil-128 mark (0x14D5E4F4 / 0x1202B885 pass 0: depth ALWAYS, stencil REPLACE 128): single-sampled, no depth
                // attachment (the whole silhouette), unculled; park_mask.frag drops the back faces of the 0x1202B885 range's culled
                // materials (its passes use the effect's rasterizer; 0x14D5E4F4 is unculled, 830782DC)
                [&]{return make_pipeline(map_vert_spv,park_mask_frag_spv,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,pipeline_layout,false,false,VK_CULL_MODE_NONE,false,map_pipeline_cache);},
                // the characters' stencil-255 mark for the park post effects (set 286): depth-tested against the scene's depth
                [&]{return make_park_char_mark_pipeline(mb,ma,pipeline_layout);},
                // TU3 cac_alpha (Glasses): the char blend with depth WRITE (depth 8307DDAC, blend 8307DE98 SrcAlpha / InvSrcAlpha), unculled
                // like the char blend (map.frag drops its back faces: culls_back)
                [&]{return make_pipeline(cv,cf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,true,true,VK_CULL_MODE_NONE,false,map_pipeline_cache);},
                // HOST mod Live Reflections: the world opaque pipeline for the reflection cube (single-sampled; the faces are drawn
                // mirrored in x to match the cube's face layout, so the front faces are clockwise)
                [&]{return make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,true,
                                         false,VK_COMPARE_OP_GREATER_OR_EQUAL,VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT,
                                         nullptr,true,VK_FRONT_FACE_CLOCKWISE);},
                // ==== optimize ==== the world's depth pre-pass: the world opaque pipeline's vertex shader and states (dynamic cull,
                // GREATER_OR_EQUAL, depth write), map_depth.frag, no colour write. ==== performance mode ==== its set's pre-pass instead:
                // map_world.vert (invariant position) with an empty fragment stage (depth_only.frag), the same states; draw_scene gives
                // it only the never-discarded clusters
                [&]{return make_pipeline(wv,performance_set?std::span<const std::uint32_t>(depth_only_frag_spv):std::span<const std::uint32_t>(map_depth_frag_spv),
                                         mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,true,
                                         false,VK_COMPARE_OP_GREATER_OR_EQUAL,0);},
                // ==== glow cards ==== the sorted blend list's ONE / ONE tail (no depth write, unculled). draw_scene used to make it on
                // the first glow card it drew: the frame waited for the driver's compile of the whole world shader, ~45 s with an empty
                // cache, and the game stopped responding (user 2026-12-04, Skate 2's Funpark online Spot Battle: "crash everytime at
                // this point"; the freeze harness's stacks: DebugViewer::frame -> join_render, the render thread in draw_scene ->
                // make_pipeline -> nvgpucomp64). Compiled with the set now, on its workers, into the saved cache. A variant makes none:
                // its frames draw the glow cards with the base set's (use_map_set), as before.
                // ==== per-game programs ==== with shader libraries a variant makes its own too (a link of its world library): while the
                // base set is the stand-in one (a first visit to another game's map), its glare cards and lit signs are not the plain path's
                [&]{return variant_off&&!pipeline_libraries?VkPipeline{VK_NULL_HANDLE}:make_pipeline(map_world_vert_spv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,false,false,
                                         pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,false,true);},
                // ==== performance ==== the lean world opaque pipeline (the world opaque pipeline's states, lean_spec)
                [&]{
                    if(!lean_set)return VkPipeline{VK_NULL_HANDLE};
                    const VkSpecializationInfo* const set_spec=map_fragment_specialization;
                    map_fragment_specialization=&lean_spec;
                    VkPipeline made=VK_NULL_HANDLE;
                    map_dynamic_depth=true; // (as the world opaque pipeline's)
                    try{made=make_pipeline(wv,wf,mb,ma,VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,true,false,pipeline_layout,false,true,VK_CULL_MODE_NONE,false,map_pipeline_cache,true);}
                    catch(...){map_fragment_specialization=set_spec;map_dynamic_depth=false;throw;}
                    map_fragment_specialization=set_spec;map_dynamic_depth=false;
                    return made;}};
            std::array<VkPipeline,mp_count> result{};
            std::array<double,mp_count> took{};
            std::exception_ptr failure;
            std::mutex failure_lock;
            std::atomic<std::size_t> next{0};
            // ==== shader libraries ==== (pipeline_libraries) the first two tasks compile the character and world fragment shaders
            // as libraries; the pipelines that use them wait for theirs and link it (make_pipeline). The pipelines with no shared
            // shader go first so a worker is never held waiting while one of them is left. A task only waits for an earlier one.
            const bool libraries=pipeline_libraries&&!get_pipeline_executables; // SKATE3_SHADER_STATS reads whole pipelines
            const std::size_t library_tasks=libraries?(lean_set?3:2):0; // ==== performance ==== the lean world one third
            std::array<std::promise<PipelineLibrary>,3> library_made;
            if(!lean_set)library_made[2].set_value(PipelineLibrary{}); // (nothing waits for it)
            const std::array<MapFragmentLibrary,3> shared_fragments{{{cf.data(),library_made[0].get_future().share(),fragment_spec},
                                                                     {wf.data(),library_made[1].get_future().share(),fragment_spec},
                                                                     {lean_set?wf.data():nullptr,library_made[2].get_future().share(),lean_set?&lean_spec:nullptr}}};
            const std::array<std::span<const std::uint32_t>,3> library_words{cf,wf,wf};
            std::array<double,3> library_took{};
            std::array<std::size_t,mp_count> order{};
            {
                std::size_t n=0;
                if(libraries)for(const std::size_t own:{std::size_t{mp_park_mask},std::size_t{mp_park_char_mark},std::size_t{mp_depth_prepass}})order[n++]=own;
                for(std::size_t i=0;i<mp_count;++i)if(std::find(order.begin(),order.begin()+n,i)==order.begin()+n)order[n++]=i;
            }
            const auto worker=[&]{
                map_fragment_specialization=fragment_spec; // this thread's make_pipeline calls (cleared below)
                map_cache_only=cache_only;
                map_fragment_libraries=libraries?&shared_fragments:nullptr;
                // a variant (or the whole base set behind the stand-in: workers_wanted) compiles while the game runs: below the game's threads
                // (==== compile slots ==== with 16 hardware threads or more the compile keeps the game's priority: there is room for both)
                const int priority=GetThreadPriority(GetCurrentThread());
                const bool lower=(variant_off||workers_wanted)&&std::thread::hardware_concurrency()<16;
                if(lower)SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
                for(std::size_t t;(t=next.fetch_add(1))<library_tasks+jobs.size();){
                    const auto began=std::chrono::steady_clock::now();
                    if(t<library_tasks){
                        if(t==0)map_fragment_specialization=character_fragment_spec; // ==== program census ==== (none of the program words)
                        if(t==2)map_fragment_specialization=&lean_spec; // ==== performance ==== the lean world library
                        try{library_made[t].set_value(make_fragment_library(library_words[t],pipeline_layout,map_pipeline_cache));}
                        catch(...){library_made[t].set_exception(std::current_exception());}
                        map_fragment_specialization=fragment_spec;
                        library_took[t]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
                        // ==== shader cache ==== (user 2026-12-18: "shader compilation doesnt save so you have to redo sometimes")
                        // a library the driver compiled (not the cache's) is on disk at once: the cache was written at the set's
                        // end alone, so a game closed while a set compiled kept none of its finished shaders
                        if(library_took[t]>5000.0)save_map_pipeline_cache();
                        continue;
                    }
                    const std::size_t i=order[t-library_tasks];
                    try{result[i]=jobs[i]();}catch(...){std::lock_guard lock(failure_lock);if(!failure)failure=std::current_exception();}
                    took[i]=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-began).count();
                }
                map_fragment_specialization=nullptr;
                map_cache_only=false;
                map_fragment_libraries=nullptr;
                if(lower)SetThreadPriority(GetCurrentThread(),priority);
            };
            // SKATE3_MAP_PIPELINE_WORKERS=N (HOST) overrides the worker count (1 = one after another, as before the variants).
            // Every hardware thread (user 2026-12-09: "make shader compilation use as much as the CPU threads as available on the
            // hardware"; was half of them), at most one a pipeline, as far as the free memory holds them (below).
            std::size_t workers=workers_wanted?workers_wanted:std::max<std::size_t>(1,std::thread::hardware_concurrency());
            if(!workers_wanted&&shader_safe_mode)workers=std::max<std::size_t>(1,std::thread::hardware_concurrency()/2); // ==== shader safety ==== the build before: half of them
            // ==== memory ==== (research/PERFORMANCE.md "Memory") with the pipeline cache missing (the first start after map.frag
            // changed) each of these workers is a driver compile of the whole map shader, ~0.6-0.9 GB: 14 at once took the game to
            // 11.0 GB private (RTX 4070 Ti SUPER, 64 s; 5 workers 8.0 GB / 120 s, 3 workers 6.6 GB / 152 s). As many as the free
            // memory holds at ~1 GB each, 3 GB left over, so a PC with the memory free keeps the fast first load and one without
            // it does not page. From the cache every job is ~0.1 s either way.
            if(!workers_wanted){
                MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
                if(GlobalMemoryStatusEx(&memory)){
                    const std::uint64_t free_gb=memory.ullAvailPhys>>30;
                    workers=std::min<std::size_t>(workers,std::max<std::size_t>(2,static_cast<std::size_t>(free_gb>3?free_gb-3:0)));
                }
            }
            {char* v=nullptr;std::size_t n=0;if(_dupenv_s(&v,&n,"SKATE3_MAP_PIPELINE_WORKERS")==0&&v&&std::atoi(v)>0)workers=static_cast<std::size_t>(std::atoi(v));std::free(v);}
            // with the libraries two tasks are compiles of the map shader and the rest are small: 4 workers do the set as fast as more
            workers=std::clamp<std::size_t>(workers,1,libraries?std::size_t{4}:jobs.size());
            {
                std::vector<std::future<void>> running;
                for(std::size_t w=1;w<workers;++w)running.push_back(std::async(std::launch::async,worker));
                worker();
                for(auto& r:running)r.wait();
            }
            if(failure){for(auto pipeline:result)destroy_map_pipeline(pipeline);std::rethrow_exception(failure);}
            if(cache_only&&pipeline_cache_control){ // ==== memory ==== one missing (only a variant's glow cards are never made): none
                bool missing=false;
                for(std::size_t i=0;i<result.size();++i)if(!result[i]&&!(variant_off&&i==mp_world_blend_add)&&!(i==mp_world_lean&&!lean_set))missing=true;
                if(missing){for(auto& pipeline:result){destroy_map_pipeline(pipeline);pipeline=VK_NULL_HANDLE;}return result;}
            }
            std::cout<<(variant_off?"MAP_VARIANT":"LOADING map pipelines")<<(stand_in?" (stand-in: no translated program)":"");
            if(variant_off)std::cout<<" off=0x"<<std::hex<<variant_off<<std::dec;
            std::cout<<" workers="<<workers;
            if(libraries)std::cout<<" fragment libraries character/world"<<(lean_set?"/lean":"")<<" ms "<<library_took[0]<<'/'<<library_took[1]
                                 <<(lean_set?"/"+std::to_string(library_took[2]):std::string())<<" (each pipeline's time below waits for its library)";
            std::cout<<" ms: character opaque/blend/hair "<<took[mp_char_opaque]<<'/'<<took[mp_char_blend]<<'/'
                     <<took[mp_hair_back]<<'/'<<took[mp_hair_front]<<", world opaque/blend/foreground/ghost "<<took[mp_world_opaque]<<'/'<<took[mp_world_blend]
                     <<'/'<<took[mp_foreground]<<'/'<<took[mp_ghost_depth]<<'/'<<took[mp_ghost_blend]<<", marks "<<took[mp_park_mask]<<'/'<<took[mp_park_char_mark]
                     <<", glow cards "<<took[mp_world_blend_add]<<(lean_set?", lean world "+std::to_string(took[mp_world_lean]):std::string())<<'\n';
            save_map_pipeline_cache();
            return result;
        }
    }
    // ==== loading times ==== the fixed layout and its pipelines, compiled on worker threads from the renderer's start
    // (Options::prepare_map_pipelines). upload_visual_map takes them for the first map that fits the layout.
    // The fixed layout and its cache (VulkanRenderer construction); the compile itself starts in start_map_pipelines.
    void prepare_map_pipelines() {
        const std::uint64_t image_limit = texture_array_limit; // ==== texture limits ====
        if (map_fixed_slots_wanted + map_fixed_cubes_wanted + map_extra_sampled_images > image_limit) {
            std::cout << "LOADING map pipelines not prepared: the device allows " << image_limit << " sampled images (the fixed layout needs "
                      << map_fixed_slots_wanted + map_fixed_cubes_wanted + map_extra_sampled_images << "); per-map layouts\n";
            return;
        }
        map_fixed_slots = map_fixed_slots_wanted;
        map_fixed_cubes = map_fixed_cubes_wanted;
        load_map_pipeline_cache(); // here: the start-up compile is the only one running
        prepared_map.set_layout = make_map_set_layout(map_fixed_slots, map_fixed_cubes);
        prepared_map.layout = make_map_pipeline_layout(prepared_map.set_layout);
    }
    // The compile on worker threads: VulkanRenderer::prepare_map_pipelines (the loading screen is up), else the first map that uses
    // the fixed layout. Once only.
    void start_map_pipelines() {
        if (!prepared_map.layout || prepared_map.pending.valid()) return;
        prepared_map.started = std::chrono::steady_clock::now();
        prepared_map.pending = std::async(std::launch::async, [this, layout = prepared_map.layout] {
            const auto began = std::chrono::steady_clock::now();
            // ==== first boot ==== the whole set from the pipeline cache, else the stand-in set (the whole one follows in the game).
            // SKATE3_BOOT_STAND_IN=0: the whole set here, as before. (Without cache control a cache-only try would compile.)
            static const bool boot_stand_in = [] { char* v = nullptr; std::size_t n = 0; const bool off = _dupenv_s(&v, &n, "SKATE3_BOOT_STAND_IN") == 0 && v && *v == '0'; std::free(v); return !off; }();
            std::array<VkPipeline, mp_count> ready{};
            if (boot_stand_in && pipeline_cache_control) {
                ready = compile_map_pipelines(layout, map_game_bits, 0, true, false, true); // (Skate 3's programs: the map is not known yet)
                if (!ready[mp_world_opaque]) prepared_map.stand_in = true, ready = compile_map_pipelines(layout, 0, 0, false, true);
            } else ready = compile_map_pipelines(layout, map_game_bits, 0, false, false, true);
            std::cout << "LOADING map pipelines prepared (fixed layout " << map_fixed_slots << " / " << map_fixed_cubes << ") in "
                      << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << " ms\n";
            return ready;
        });
    }

    // (`from`: mip 0 is blitted from `from_image`, which is in TRANSFER_SRC_OPTIMAL, instead of copied from the staging buffer)
    static void record_rgba_update(VkCommandBuffer cb, VkBuffer staging, VkDeviceSize offset, VkImage image,
                                   std::uint32_t width, std::uint32_t height, const VkImageBlit* from = nullptr, VkImage from_image = VK_NULL_HANDLE) {
            const auto levels=mip_count(width,height);
            auto barrier=[&](std::uint32_t first,std::uint32_t count,VkImageLayout old,VkImageLayout next,VkPipelineStageFlags2 ss,VkAccessFlags2 sa,VkPipelineStageFlags2 ds,VkAccessFlags2 da){
                VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};b.srcStageMask=ss;b.srcAccessMask=sa;b.dstStageMask=ds;b.dstAccessMask=da;b.oldLayout=old;b.newLayout=next;
                b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.image=image;b.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,first,count,0,1};VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};dep.imageMemoryBarrierCount=1;dep.pImageMemoryBarriers=&b;vkCmdPipelineBarrier2(cb,&dep);
            };
            const auto t=VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
            barrier(0,levels,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,t,VK_ACCESS_2_TRANSFER_WRITE_BIT);
            if(from)vkCmdBlitImage(cb,from_image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,from,VK_FILTER_LINEAR);
            else{VkBufferImageCopy copy{};copy.bufferOffset=offset;copy.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1};copy.imageExtent={width,height,1};vkCmdCopyBufferToImage(cb,staging,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&copy);}
            std::int32_t w=static_cast<std::int32_t>(width),h=static_cast<std::int32_t>(height);
            for(std::uint32_t level=1;level<levels;++level){
                barrier(level-1,1,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t,VK_ACCESS_2_TRANSFER_WRITE_BIT,t,VK_ACCESS_2_TRANSFER_READ_BIT);
                VkImageBlit blit{};blit.srcSubresource={VK_IMAGE_ASPECT_COLOR_BIT,level-1,0,1};blit.srcOffsets[1]={w,h,1};w=std::max(1,w/2);h=std::max(1,h/2);blit.dstSubresource={VK_IMAGE_ASPECT_COLOR_BIT,level,0,1};blit.dstOffsets[1]={w,h,1};vkCmdBlitImage(cb,image,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,image,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,1,&blit,VK_FILTER_LINEAR);
            }
            barrier(levels-1,1,VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,t,VK_ACCESS_2_TRANSFER_WRITE_BIT,t,VK_ACCESS_2_TRANSFER_READ_BIT);
            barrier(0,levels,VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,t,VK_ACCESS_2_TRANSFER_READ_BIT,VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT,VK_ACCESS_2_SHADER_SAMPLED_READ_BIT);
    }

    // ==== skate 2 world ==== FrameParams::colour_lut_update: new texels for the colour LUT, copied in place in this frame's command
    // buffer (the frame slot's fence has completed, so its staging buffer is free; the image barriers order the copy behind the earlier
    // frames' grade passes on this queue). No device wait, so a six-second cube blend costs one 128 KB copy a frame.
    void record_colour_lut_update(VkCommandBuffer cb, const std::shared_ptr<const assets::SkateTexture>& texels) {
        if (!texels || texels == colour_lut_uploaded || colour_lut_textures.empty()) return;
        if (texels->width != 1024 || texels->height != 32 || texels->rgba.size() != 1024 * 32 * 4)
            throw std::invalid_argument("colour LUT update must contain original32^3 RGB");
        const auto bytes = static_cast<VkDeviceSize>(texels->rgba.size());
        auto& staging = colour_lut_staging[frame];
        if (staging.size < bytes) {
            destroy(staging);
            staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(colour LUT)");
        std::memcpy(mapped, texels->rgba.data(), texels->rgba.size());
        vkUnmapMemory(device, staging.memory);
        record_rgba_update(cb, staging.buffer, 0, colour_lut_textures.back().image, 1024, 32);
        colour_lut_uploaded = texels;
    }

    // ==== video screen ==== the finished game picture (colour_image after the post effects, before the UI) into the map's video
    // screen texture, mips rebuilt. The frame's central 16:9 view: the view the original draws into its 1152 x 640 main target
    // (HOST: other window shapes show more around it). Rows flipped: a map texture's rows are stored bottom-up.
    void record_video_screen(VkCommandBuffer cb) {
        if (!video_screen || video_screen >= textures.size() || !textures[video_screen].image) return;
        const auto w = static_cast<std::int32_t>(render_size.width), h = static_cast<std::int32_t>(render_size.height);
        const std::int32_t cw = std::min(w, h * 16 / 9), ch = std::min(h, w * 9 / 16), x = (w - cw) / 2, y = (h - ch) / 2;
        const auto colour = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, transfer = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, colour, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      transfer, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
        VkImageBlit blit{};
        blit.srcSubresource = blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        blit.srcOffsets[0] = {x, y + ch, 0};
        blit.srcOffsets[1] = {x + cw, y, 1};
        blit.dstOffsets[1] = {static_cast<std::int32_t>(video_screen_size.width), static_cast<std::int32_t>(video_screen_size.height), 1};
        record_rgba_update(cb, VK_NULL_HANDLE, 0, textures[video_screen].image, video_screen_size.width, video_screen_size.height, &blit, colour_image);
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, transfer, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      colour, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    }
    void record_animated_decals(VkCommandBuffer cb) {
        std::vector<AnimatedDecal*> updates;
        VkDeviceSize bytes = 0;
        for (auto& [key, decal] : animated_decals) {
            const auto& [reference, width, height] = key;
            if (!decal.video) {
                if (!assets::is_cas_painted_video(reference)) decal.video = std::make_unique<assets::LocalCasVideo>(reference, width, height);
                else if (auto painter = assets::cas_video_painter(reference)) decal.video = std::make_unique<assets::LocalCasVideo>(std::move(painter)); // ==== moving grip ====
                else continue; // (its painter not registered in this run: the texture stays as uploaded)
            }
            auto picture = decal.video->latest();
            if (!picture || picture == decal.uploaded) continue;
            if (picture->width != width || picture->height != height || picture->rgba.size() != std::size_t(width) * height * 4) continue; // (a frame of another size)
            if (!decal.uploaded) std::clog << "CAS_GRAPHIC video playing " << reference << '\n';
            decal.uploaded = std::move(picture);
            bytes += decal.uploaded->rgba.size();
            updates.push_back(&decal);
        }
        if (updates.empty()) return;

        // This frame's fence has completed. Use its own staging buffer and let
        // the image barriers order writes behind earlier draws on this queue.
        auto& staging = animated_staging[frame];
        if (staging.size < bytes) {
            destroy(staging);
            staging = make_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                  VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        }
        void* mapped = nullptr;
        check(vkMapMemory(device, staging.memory, 0, bytes, 0, &mapped), "vkMapMemory(animated decal)");
        VkDeviceSize offset = 0;
        for (const auto* decal : updates) {
            const auto& picture = *decal->uploaded;
            std::memcpy(static_cast<std::uint8_t*>(mapped) + offset, picture.rgba.data(), picture.rgba.size());
            for (const auto id : decal->slots)
                record_rgba_update(cb, staging.buffer, offset, textures[id].image, picture.width, picture.height);
            offset += picture.rgba.size();
        }
        vkUnmapMemory(device, staging.memory);
    }

    void update_ui_texture(std::uint32_t slot,const assets::SkateTexture& source) {
        if(slot>=ui_sizes.size()||ui_sizes[slot]!=std::pair{source.width,source.height}||
           source.rgba.size()!=std::size_t(source.width)*source.height*4)
            throw std::runtime_error("Vulkan: invalid UI texture update");
        vkDeviceWaitIdle(device);
        const auto bytes=static_cast<VkDeviceSize>(source.rgba.size());
        Buffer staging=make_buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        void* mapped=nullptr;check(vkMapMemory(device,staging.memory,0,bytes,0,&mapped),"vkMapMemory(movie)");
        std::memcpy(mapped,source.rgba.data(),source.rgba.size());vkUnmapMemory(device,staging.memory);
        one_time_submit([&](VkCommandBuffer cb){
            record_rgba_update(cb,staging.buffer,0,ui_textures[slot+1].image,source.width,source.height);
        });
        destroy(staging);
        if(slot<ui_hues.size())ui_hues[slot]=neon_hue_of(source);
        ui_textures[slot+1].ui_identity=0; // ==== loading frames ==== its texels changed in place: never kept by the next table upload
    }

    // ==== loading frames ==== A UI image's identity: its name, size and texels (64-bit word hash, ~7 ms for the whole ~47 MB APT table).
    static std::uint64_t ui_texture_identity(const assets::SkateTexture& t) {
        std::uint64_t h = 0x9E3779B97F4A7C15ull ^ ((std::uint64_t{t.width} << 32) | t.height);
        const auto mix = [&h](std::uint64_t v) { h ^= v; h *= 0xFF51AFD7ED558CCDull; h ^= h >> 33; };
        for (const char c : t.name) mix(static_cast<unsigned char>(c));
        mix(t.name.size());
        const std::uint8_t* p = t.rgba.data();
        const std::size_t n = t.rgba.size();
        std::size_t i = 0;
        for (; i + 8 <= n; i += 8) { std::uint64_t v; std::memcpy(&v, p + i, 8); mix(v); }
        std::uint64_t tail = 0;
        if (i < n) std::memcpy(&tail, p + i, n - i);
        mix(tail ^ n);
        return h ? h : 1;
    }

    void upload_ui_textures(std::span<const assets::SkateTexture> source) {
        const auto began = std::chrono::steady_clock::now();
        vkDeviceWaitIdle(device);
        // ==== loading frames ==== The images of the table this one replaces are kept when the new table repeats them (same name, size
        // and texels, ui_texture_identity), only the rest is freed / uploaded. A district or Create-A-Skater travel re-uploaded all
        // ~1250 APT images: ~185 ms of frees and ~170 ms of allocations on the main thread with no loading frame between (the short
        // black loads hitched ~0.4 s; 2026-11-25), while only a few dozen differ between two tables.
        std::vector<Texture> previous = std::move(ui_textures);
        ui_textures.clear();
        const std::uint64_t image_count = source.size() + 1ull;
        if (image_count > texture_array_limit) throw std::runtime_error(texture_limit_problem("the menus need", image_count)); // ==== texture limits ====
        for (const auto& texture : source) {
            const std::uint64_t expected = std::uint64_t{texture.width} * texture.height * 4;
            if (!texture.width || !texture.height || expected != texture.rgba.size())
                throw std::runtime_error("Vulkan: invalid decoded APT texture '" + texture.name + "'");
        }
        std::vector<std::uint64_t> identities(source.size());
        for (std::size_t i = 0; i < source.size(); ++i) identities[i] = ui_texture_identity(source[i]);
        // HOST A/B switch SKATE3_UI_FULL_UPLOAD=1: every image freed and uploaded again and the pipelines rebuilt (the old behaviour)
        static const bool full_upload = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_UI_FULL_UPLOAD") == 0 && v && *v == '1'; std::free(v); return on; }();
        std::unordered_multimap<std::uint64_t, std::size_t> kept;
        for (std::size_t k = 1; k < previous.size() && !full_upload; ++k)
            if (previous[k].image && previous[k].ui_identity) kept.emplace(previous[k].ui_identity, k);
        ui_textures.resize(source.size() + 1);
        std::vector<std::uint32_t> missing; // 1-based source indices (= slots) still to upload
        for (std::size_t i = 0; i < source.size(); ++i) {
            const auto it = kept.find(identities[i]);
            if (it == kept.end()) { missing.push_back(static_cast<std::uint32_t>(i + 1)); continue; }
            ui_textures[i + 1] = std::move(previous[it->second]);
            previous[it->second] = Texture{};
            kept.erase(it);
        }
        const bool white_kept = !full_upload && !previous.empty() && previous[0].image;
        if (white_kept) { ui_textures[0] = std::move(previous[0]); previous[0] = Texture{}; }
        std::size_t freed = 0;
        for (Texture& t : previous) if (t.image) { destroy_image(t.image, t.memory, t.view); ++freed; }
        if (!missing.empty() || !white_kept) {
            std::vector<Texture> fresh; // [0] = white, then the missing slots in order
            if (missing.empty()) upload_textures({}, false, true, &fresh);
            else upload_textures(source, false, true, &fresh, {}, missing);
            if (white_kept) destroy_image(fresh[0].image, fresh[0].memory, fresh[0].view);
            else ui_textures[0] = std::move(fresh[0]);
            for (std::size_t k = 0; k < missing.size(); ++k) ui_textures[missing[k]] = std::move(fresh[k + 1]);
        }
        ui_textures[0].ui_identity = 0;
        for (std::size_t i = 0; i < source.size(); ++i) ui_textures[i + 1].ui_identity = identities[i];
        ui_sizes.clear();for(const auto& t:source)ui_sizes.emplace_back(t.width,t.height);
        ui_hues.clear();for(const auto& t:source)ui_hues.push_back(neon_hue_of(t));

        // ==== loading frames ==== The descriptor array is sized in steps of 256 (the tail holds the white image; the shaders index an
        // unsized array). While that size is the current set's, the set layout, the pipeline layouts, the samplers and the UI / ribbon /
        // particle / label pipelines stay and only the image descriptors are written again: every table upload used to rebuild ~20
        // pipelines (~110 ms when entering Create-A-Skater, a few ms on a driver-cache hit).
        const std::uint64_t descriptor_limit = texture_array_limit; // ==== texture limits ====
        const std::uint32_t count = static_cast<std::uint32_t>(
            (std::max<std::uint64_t>)(ui_textures.size(), (std::min<std::uint64_t>)((ui_textures.size() + 255) / 256 * 256, descriptor_limit)));
        std::vector<VkDescriptorImageInfo> descriptor_images(count);
        for (std::uint32_t i = 0; i < count; ++i)
            descriptor_images[i] = {VK_NULL_HANDLE, (i < ui_textures.size() ? ui_textures[i] : ui_textures[0]).view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        const bool keep_pipelines = !full_upload && ui_set && ui_pipeline && count == ui_descriptor_count;
        std::printf("UI_TEXTURES %zu images: %zu kept, %zu uploaded, %zu freed, pipelines %s (%.1f ms)\n", source.size(),
                    source.size() - missing.size(), missing.size(), freed, keep_pipelines ? "kept" : "rebuilt",
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
        std::fflush(stdout);
        if (keep_pipelines) {
            const VkWriteDescriptorSet write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ui_set, 0, 0, count, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE,
                                             descriptor_images.data(), nullptr, nullptr};
            vkUpdateDescriptorSets(device, 1, &write, 0, nullptr);
            return;
        }
        destroy_ui_pipelines(); // the old pipelines, layouts, sets and samplers (the images are this table's now)
        ui_descriptor_count = count;

        VkSamplerCreateInfo sampler{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
        sampler.magFilter = sampler.minFilter = VK_FILTER_LINEAR;
        sampler.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        sampler.maxLod = VK_LOD_CLAMP_NONE;
        check(vkCreateSampler(device, &sampler, nullptr, &ui_samplers[0]), "vkCreateSampler(APT clamp)");
        sampler.addressModeU = sampler.addressModeV = sampler.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
        check(vkCreateSampler(device, &sampler, nullptr, &ui_samplers[1]), "vkCreateSampler(APT wrap)");

        const VkDescriptorSetLayoutBinding bindings[] = {
            {0, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, count, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
            {1, VK_DESCRIPTOR_TYPE_SAMPLER, static_cast<std::uint32_t>(ui_samplers.size()), VK_SHADER_STAGE_FRAGMENT_BIT, nullptr}};
        VkDescriptorSetLayoutCreateInfo set_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
        set_info.bindingCount = 2;
        set_info.pBindings = bindings;
        VkDescriptorSetLayoutBindingFlagsCreateInfo flags_info{};
        std::vector<VkDescriptorBindingFlags> binding_flags;
        texture_array_flags(set_info, flags_info, binding_flags, bindings, {0}); // ==== texture limits ==== the image table
        check(vkCreateDescriptorSetLayout(device, &set_info, nullptr, &ui_set_layout), "vkCreateDescriptorSetLayout(APT)");
        const VkDescriptorPoolSize sizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, count},
                                               {VK_DESCRIPTOR_TYPE_SAMPLER, static_cast<std::uint32_t>(ui_samplers.size())}};
        VkDescriptorPoolCreateInfo pool_info{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
        if (texture_arrays_uab) pool_info.flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT;
        pool_info.maxSets = 1;
        pool_info.poolSizeCount = 2;
        pool_info.pPoolSizes = sizes;
        check(vkCreateDescriptorPool(device, &pool_info, nullptr, &ui_pool), "vkCreateDescriptorPool(APT)");
        VkDescriptorSetAllocateInfo allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        allocate.descriptorPool = ui_pool;
        allocate.descriptorSetCount = 1;
        allocate.pSetLayouts = &ui_set_layout;
        check(vkAllocateDescriptorSets(device, &allocate, &ui_set), "vkAllocateDescriptorSets(APT)");
        std::array<VkDescriptorImageInfo, 2> descriptor_samplers{};
        for (std::size_t i = 0; i < descriptor_samplers.size(); ++i) descriptor_samplers[i].sampler = ui_samplers[i];
        const VkWriteDescriptorSet writes[] = {
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ui_set, 0, 0, count, VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, descriptor_images.data(), nullptr, nullptr},
            {VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, ui_set, 1, 0, static_cast<std::uint32_t>(descriptor_samplers.size()), VK_DESCRIPTOR_TYPE_SAMPLER, descriptor_samplers.data(), nullptr, nullptr}};
        vkUpdateDescriptorSets(device, 2, writes, 0, nullptr);

        VkPushConstantRange range{VK_SHADER_STAGE_FRAGMENT_BIT, 0, 12 * sizeof(float)} /* ui.frag UiPush: sampler id, padding, text and glow colours (HOST HUD colour picker) */;
        VkPipelineLayoutCreateInfo layout_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
        layout_info.setLayoutCount = 1;
        layout_info.pSetLayouts = &ui_set_layout;
        layout_info.pushConstantRangeCount = 1;
        layout_info.pPushConstantRanges = &range;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &ui_layout), "vkCreatePipelineLayout(APT)");
        const VkVertexInputBindingDescription binding{0, sizeof(UiVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription attributes[] = {
            {0, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, position)},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(UiVertex, uv)},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(UiVertex, colour)},
            {3, 0, VK_FORMAT_R32_UINT, offsetof(UiVertex, texture)}};
        ui_pipeline = make_pipeline(ui_vert_spv, ui_frag_spv, binding, attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                    false, true, ui_layout, true, false);
        // Ribbons: scene pass (multisampled, depth attachment), depth test without depth write, both sides.
        // + 16: the HUD Colours tint of the spline ribbons and tubes (RibbonPush::tint; ribbon_spline.frag, ribbon_tube.frag)
        VkPushConstantRange ribbon_range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 96};
        layout_info.pPushConstantRanges = &ribbon_range;
        check(vkCreatePipelineLayout(device, &layout_info, nullptr, &ribbon_layout), "vkCreatePipelineLayout(ribbons)");
        const VkVertexInputBindingDescription ribbon_binding{0, sizeof(RibbonVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        const VkVertexInputAttributeDescription ribbon_attributes[] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(RibbonVertex, position)},
            {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(RibbonVertex, uv)},
            {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(RibbonVertex, colour)},
            {3, 0, VK_FORMAT_R32_UINT, offsetof(RibbonVertex, texture)}};
        ribbon_blend = make_pipeline(ribbon_vert_spv, ribbon_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                     false, false, ribbon_layout, true, true);
        ribbon_add = make_pipeline(ribbon_vert_spv, ribbon_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                   false, false, ribbon_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, true);
        {
            // Retail particles (research/PARTICLES.md): lionREC `default` (82CDE0F8): depth-stencil 8307DDE4 (LESSEQUAL -> reverse-Z
            // GREATER_OR_EQUAL, no z write), rasterizer 830782DC (no culling), blend 8307DECC (82CF74F0: BLENDCONTROL colour
            // SRC_ALPHA / INV_SRC_ALPHA, alpha fields at the defaults ONE / ZERO, write mask RGBA; its alpha test is particle.frag's discard).
            VkPipelineColorBlendAttachmentState particle_blend{};
            particle_blend.blendEnable = VK_TRUE;
            particle_blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            particle_blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            particle_blend.colorBlendOp = VK_BLEND_OP_ADD;
            particle_blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            particle_blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO;
            particle_blend.alphaBlendOp = VK_BLEND_OP_ADD;
            particle_blend.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            particle_pipeline = make_pipeline(ribbon_vert_spv, particle_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                              false, false, ribbon_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false,
                                              VK_COMPARE_OP_GREATER_OR_EQUAL,
                                              VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                              &particle_blend);
        }
        // The skate.Park axis gizmo (0x8277F838, FrameParams::park_gizmo): a scene pipeline (TU3 draws it into the scene render target,
        // before the post effects: research/park_editor/remaining.md 6.4); depth state 0x83067B48 (z enable, LESSEQUAL -> reverse-Z
        // GREATER_OR_EQUAL, z write), blend 0x83068094 (the FE alpha blend: SRC_ALPHA / ONE_MINUS_SRC_ALPHA). The ribbon shaders with the
        // white texture are SimpleDraw's flat colour (rgb * 1, a). No culling: every technique of the `simpledraw` effect binds the
        // rasterizer state 830782DC (cullmode 4, cull/techs.json + the factory 82CF5A10: RECOVERED).
        gizmo_pipeline = make_pipeline(ribbon_vert_spv, ribbon_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                       true, false, ribbon_layout, true, true, VK_CULL_MODE_NONE);
        // ==== replay-camera-menu ==== FrameParams::scene_overlay (the Replay Editor tint quad 0x827FE770): the gizmo's blend, no depth
        // test (ALWAYS) and no depth write.
        overlay_pipeline = make_pipeline(ribbon_vert_spv, ribbon_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                         false, false, ribbon_layout, true, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false,
                                         VK_COMPARE_OP_ALWAYS);
        // skate.Park location ribbons: the `spline` effect's techniques, pass 0 only (0x827AFBE8: SetTechnique then SetPass(0); RECOVERED,
        // research/park_editor/remaining.md 6.3). Rasterizers 830782DC / 830782E8: no culling. Depth-stencil 8307DDE4 / 8307DDF0
        // (LESSEQUAL -> reverse-Z GREATER_OR_EQUAL, no write; 8307DDF0's NOTEQUAL 0x80 is the push constant mask) and 8307DDB8 (ALWAYS,
        // z write; its stencil REPLACE 0x80 goes to the colour mark through ribbon_mark_pipeline). Blend 8307DEE4 = ONE + ONE and
        // 8307DEE0 = SRC_ALPHA / INV_SRC_ALPHA, colour and alpha alike.
        if (blur_set_layout) {
            const VkDescriptorSetLayout spline_sets[2] = {ui_set_layout, blur_set_layout};
            VkPipelineLayoutCreateInfo spline_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
            spline_info.setLayoutCount = 2;
            spline_info.pSetLayouts = spline_sets;
            spline_info.pushConstantRangeCount = 1;
            spline_info.pPushConstantRanges = &ribbon_range;
            check(vkCreatePipelineLayout(device, &spline_info, nullptr, &ribbon_spline_layout), "vkCreatePipelineLayout(spline ribbons)");
            VkPipelineColorBlendAttachmentState blends[2]{};
            for (auto& b : blends) {
                b.blendEnable = VK_TRUE;
                b.colorBlendOp = b.alphaBlendOp = VK_BLEND_OP_ADD;
                b.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
            }
            blends[0].srcColorBlendFactor = blends[0].dstColorBlendFactor = blends[0].srcAlphaBlendFactor = blends[0].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            blends[1].srcColorBlendFactor = blends[1].srcAlphaBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
            blends[1].dstColorBlendFactor = blends[1].dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
            for (int program = 0; program < 2; ++program)
                for (int fg = 0; fg < 2; ++fg)
                    ribbon_spline_pipelines[program][fg] =
                        make_pipeline(ribbon_vert_spv, ribbon_spline_frag_spv, ribbon_binding, ribbon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                      fg != 0, false, ribbon_spline_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false,
                                      fg ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_GREATER_OR_EQUAL,
                                      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                      &blends[program]);
            ribbon_mark_pipeline = make_pipeline(ribbon_vert_spv, ribbon_mark_frag_spv, ribbon_binding, ribbon_attributes,
                                                 VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, false, false, ribbon_layout, false, false, VK_CULL_MODE_NONE);
            // TU3's spline_defaultVS (ribbon_spline.vert): SplineIndicator::Render 0x827B2200 draws the Spline's stream as one
            // D3DPT_TRIANGLESTRIP per strip with the constants of its SplineBlock (set 2, the frame's storage buffer).
            const VkDescriptorSetLayoutBinding block_binding{0, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr};
            VkDescriptorSetLayoutCreateInfo block_info{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
            block_info.bindingCount = 1;
            block_info.pBindings = &block_binding;
            check(vkCreateDescriptorSetLayout(device, &block_info, nullptr, &spline_block_set_layout), "vkCreateDescriptorSetLayout(spline blocks)");
            const VkDescriptorPoolSize block_size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, frames_in_flight};
            VkDescriptorPoolCreateInfo block_pool{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
            block_pool.maxSets = frames_in_flight;
            block_pool.poolSizeCount = 1;
            block_pool.pPoolSizes = &block_size;
            check(vkCreateDescriptorPool(device, &block_pool, nullptr, &spline_block_pool), "vkCreateDescriptorPool(spline blocks)");
            std::array<VkDescriptorSetLayout, frames_in_flight> block_layouts{};
            block_layouts.fill(spline_block_set_layout);
            VkDescriptorSetAllocateInfo block_allocate{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            block_allocate.descriptorPool = spline_block_pool;
            block_allocate.descriptorSetCount = frames_in_flight;
            block_allocate.pSetLayouts = block_layouts.data();
            check(vkAllocateDescriptorSets(device, &block_allocate, spline_block_sets.data()), "vkAllocateDescriptorSets(spline blocks)");
            const VkDescriptorSetLayout vs_sets[3] = {ui_set_layout, blur_set_layout, spline_block_set_layout};
            VkPipelineLayoutCreateInfo vs_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
            vs_info.setLayoutCount = 3;
            vs_info.pSetLayouts = vs_sets;
            vs_info.pushConstantRangeCount = 1;
            vs_info.pPushConstantRanges = &ribbon_range;
            check(vkCreatePipelineLayout(device, &vs_info, nullptr, &ribbon_spline_vs_layout), "vkCreatePipelineLayout(spline VS ribbons)");
            const VkVertexInputAttributeDescription spline_attributes[] = { // the Spline's (x, y, z) and the pass texture
                {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(RibbonVertex, position)},
                {3, 0, VK_FORMAT_R32_UINT, offsetof(RibbonVertex, texture)}};
            for (int program = 0; program < 2; ++program)
                for (int fg = 0; fg < 2; ++fg)
                    ribbon_spline_vs_pipelines[program][fg] =
                        make_pipeline(ribbon_spline_vert_spv, ribbon_spline_frag_spv, ribbon_binding, spline_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP,
                                      fg != 0, false, ribbon_spline_vs_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false,
                                      fg ? VK_COMPARE_OP_ALWAYS : VK_COMPARE_OP_GREATER_OR_EQUAL,
                                      VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                      &blends[program]);
            ribbon_spline_vs_mark_pipeline = make_pipeline(ribbon_spline_vert_spv, ribbon_mark_frag_spv, ribbon_binding, spline_attributes,
                                                           VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, false, false, ribbon_spline_vs_layout, false, false,
                                                           VK_CULL_MODE_NONE);
            // HOST Neon Indicators: no vertex input (ribbon_tube.vert builds the tube from gl_VertexIndex), depth test and write,
            // SRC_ALPHA / INV_SRC_ALPHA (alpha = sqrt of TU3's clip fade); the tube's far half is discarded, so no culling is needed.
            ribbon_tube_pipeline = make_pipeline(ribbon_tube_vert_spv, ribbon_tube_frag_spv, ribbon_binding, {}, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                                 true, false, ribbon_spline_vs_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE,
                                                 false, false, VK_COMPARE_OP_GREATER_OR_EQUAL,
                                                 VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                                 &blends[1]);
            ribbon_tube_bloom_pipeline = make_pipeline(ribbon_tube_vert_spv, ribbon_tube_frag_spv, ribbon_binding, {}, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                                       false, false, ribbon_spline_vs_layout, false, true, VK_CULL_MODE_NONE, false,
                                                       VK_NULL_HANDLE, false, false, VK_COMPARE_OP_GREATER_OR_EQUAL,
                                                       VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT,
                                                       &blends[0]);
            { // HOST neon paths: the same two states as the tubes (alpha + depth write, then the additive bloom), their own vertices
                const VkPushConstantRange neon_range{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, 112};
                VkPipelineLayoutCreateInfo neon_info{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
                neon_info.setLayoutCount = 1;
                neon_info.pSetLayouts = &ui_set_layout;
                neon_info.pushConstantRangeCount = 1;
                neon_info.pPushConstantRanges = &neon_range;
                check(vkCreatePipelineLayout(device, &neon_info, nullptr, &neon_path_layout), "vkCreatePipelineLayout(neon paths)");
                const VkVertexInputBindingDescription neon_binding{0, sizeof(NeonVertex), VK_VERTEX_INPUT_RATE_VERTEX};
                const VkVertexInputAttributeDescription neon_attributes[] = {
                    {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(NeonVertex, position)},
                    {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(NeonVertex, normal)},
                    {2, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(NeonVertex, params)},
                    {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(NeonVertex, colour)},
                    {4, 0, VK_FORMAT_R32_UINT, offsetof(NeonVertex, texture)}};
                neon_path_pipeline = make_pipeline(neon_path_vert_spv, ribbon_tube_frag_spv, neon_binding, neon_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                                   true, false, neon_path_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE,
                                                   false, false, VK_COMPARE_OP_GREATER_OR_EQUAL,
                                                   VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                                   &blends[1]);
                neon_path_bloom_pipeline = make_pipeline(neon_path_vert_spv, ribbon_tube_frag_spv, neon_binding, neon_attributes,
                                                         VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, false, false, neon_path_layout, false, true,
                                                         VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false, VK_COMPARE_OP_GREATER_OR_EQUAL,
                                                         VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT,
                                                         &blends[0]);
            }
            // The ribbon labels (0x82869488 -> cFont 0x82808388, RECOVERED, research/park_editor/remaining.md 6.3.2): the font effect's
            // technique 0x77D60133 (0x828093F0: test depth, write depth, font type 2; pass table 0x82CDB7E0): depth-stencil 8307DDA8
            // (82CF5A10: LESSEQUAL -> reverse-Z GREATER_OR_EQUAL, z write, no stencil), blend 8307DEBC (SRC_ALPHA / INV_SRC_ALPHA, colour
            // and alpha, ADD, RGBA), rasterizer 830782E4 (no culling); a scene pipeline: TU3 draws them into the scene target.
            const VkVertexInputBindingDescription label_binding{0, sizeof(LabelVertex), VK_VERTEX_INPUT_RATE_VERTEX};
            const VkVertexInputAttributeDescription label_attributes[] = {
                {0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(LabelVertex, anchor)},
                {1, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(LabelVertex, offset)},
                {2, 0, VK_FORMAT_R32G32_SFLOAT, offsetof(LabelVertex, uv)},
                {3, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(LabelVertex, colour)},
                {4, 0, VK_FORMAT_R32_UINT, offsetof(LabelVertex, texture)}};
            label_pipeline = make_pipeline(font_label_vert_spv, font_label_frag_spv, label_binding, label_attributes, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST,
                                           true, false, ribbon_layout, false, true, VK_CULL_MODE_NONE, false, VK_NULL_HANDLE, false, false,
                                           VK_COMPARE_OP_GREATER_OR_EQUAL,
                                           VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT,
                                           &blends[1]);
        }
    }
    static void image_barrier(VkCommandBuffer cb, VkImage image, VkImageAspectFlags aspect,
                              VkPipelineStageFlags2 src_stage, VkAccessFlags2 src_access, VkImageLayout old_layout,
                              VkPipelineStageFlags2 dst_stage, VkAccessFlags2 dst_access, VkImageLayout new_layout) {
        VkImageMemoryBarrier2 b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2};
        b.srcStageMask = src_stage;
        b.srcAccessMask = src_access;
        b.dstStageMask = dst_stage;
        b.dstAccessMask = dst_access;
        b.oldLayout = old_layout;
        b.newLayout = new_layout;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = image;
        b.subresourceRange = {aspect, 0, 1, 0, 1};
        VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
        dep.imageMemoryBarrierCount = 1;
        dep.pImageMemoryBarriers = &b;
        vkCmdPipelineBarrier2(cb, &dep);
    }

    // HOST diagnostic (SKATE3_GPU_CHECKPOINTS=1): after a device loss, the last checkpoint each pipeline stage reached
    // (marker = draw() frame * 64 + pass, see the `checkpoint` calls in draw()).
    void report_checkpoints(const char* where) {
        if (!get_checkpoint_data) return;
        static constexpr const char* names[] = {"frame begin", "shadow cascades", "world shadow", "ribbon pre-mark", "scene begin",
                                                "map opaque", "props", "map blend", "DMO ghost", "park foreground", "skater", "board",
                                                "collision / debug lines", "ribbons", "gizmo", "labels", "scene end (marks, edge)",
                                                "bloom / post effects", "UI", "present", "frame end", "paint bloom", "fisheye", "FE blur"};
        std::uint32_t count = 0;
        get_checkpoint_data(queue, &count, nullptr);
        std::vector<VkCheckpointDataNV> data(count, VkCheckpointDataNV{VK_STRUCTURE_TYPE_CHECKPOINT_DATA_NV});
        get_checkpoint_data(queue, &count, data.data());
        std::cout << "GPU_CHECKPOINT device lost at " << where << " (recording frame " << checkpoint_frame << "), " << count << " markers\n";
        for (std::uint32_t i = 0; i < count; ++i) {
            const auto marker = reinterpret_cast<std::uintptr_t>(data[i].pCheckpointMarker);
            const std::size_t pass = marker % 64;
            std::cout << "GPU_CHECKPOINT stage 0x" << std::hex << static_cast<std::uint32_t>(data[i].stage) << std::dec << " frame "
                      << marker / 64 << " pass " << pass << ' ' << (pass < sizeof names / sizeof *names ? names[pass] : "?") << '\n';
        }
        std::cout.flush();
    }

    // HOST mod (render/host_sky.hpp): Dynamic Shadows off draws the frame with every dynamic shadow input off (the atlases stay
    // cleared, so each receiver is lit and the world shows its baked lightmaps); the custom sky image is uploaded when it changed.
    // With the HDRI's sun (HostLighting::sun_from_sky) the baked shadows no longer match: the static world-shadow map is drawn every
    // frame for the static world's sun shadow (map.frag host_world_shadow).
    bool draw(const FrameParams& p, Capture* capture, const Extent* offscreen = nullptr) {
        // ==== live looks ==== this frame draws the model from its still vertices: the last update's go into the buffer first
        if (!live_model.pending_vertices.empty() && ((p.show_skater && !p.board_stream_includes_actor) || (p.show_board && p.board_vertices.empty())))
            flush_live_vertices();
        ensure_host_sky();
        const HostLighting l = host_lighting();
        if (l.dynamic_shadows && !(l.dynamic_lighting && l.sun_from_sky)) return draw_scene(p, capture, offscreen);
        FrameParams q = p;
        if (l.dynamic_shadows) { q.world_shadow.draw = true; return draw_scene(q, capture, offscreen); }
        q.shadows.enabled = false;
        q.world_shadow.pass = q.world_shadow.draw = false;
        q.park_shadow.draw = false;
        q.deck_occlusion.enabled = false;
        return draw_scene(q, capture, offscreen);
    }
    // `offscreen` (draw_offscreen): the frame is drawn into offscreen_targets at that size and read back into `capture`; the
    // swapchain is not acquired, written or presented, so the window keeps showing the last presented frame.
    bool draw_scene(const FrameParams& p, Capture* capture, const Extent* offscreen = nullptr) {
        note_board_changes(p); // first: the host counts these changes as taken by this call, whatever happens below
        ensure_water_reflection_extent(); // ==== the ocean ==== before anything this frame records
        if (offscreen) {
            if (!capture || !offscreen->width || !offscreen->height) return false;
        } else {
            if (swapchain_dirty && !recreate_swapchain()) return false;
            if (!swapchain) return false;
        }
        using timing_clock = std::chrono::steady_clock;
        const auto timing_now = [&] { return timing_pool ? timing_clock::now() : timing_clock::time_point{}; };
        const auto timing_ms = [](timing_clock::time_point start, timing_clock::time_point end) {
            return std::chrono::duration<double, std::milli>(end - start).count();
        };
        const auto draw_began = timing_now();
        const double interval_ms = timing_last_draw == timing_clock::time_point{} ? 0.0 : timing_ms(timing_last_draw, draw_began);
        if (interval_ms > 0.0) {
            timing_interval_ms += interval_ms;
            ++timing_intervals;
        }
        const auto budget_began = std::chrono::steady_clock::now(); // ==== gpu load ====
        const VkResult fence_waited = vkWaitForFences(device, 1, &in_flight[frame], VK_TRUE, UINT64_MAX);
        if (fence_waited == VK_ERROR_DEVICE_LOST) report_checkpoints("vkWaitForFences");
        check(fence_waited, "vkWaitForFences");
        { // ==== gpu load ==== a GPU-bound frame (draw waited on the GPU): sample budget_ratio
            const auto waited = std::chrono::steady_clock::now() - budget_began;
            const bool display_paced = present_mode == VK_PRESENT_MODE_FIFO_KHR || present_mode == VK_PRESENT_MODE_FIFO_RELAXED_KHR; // vsync waits are not GPU work
            if (!display_paced && budget_last_draw != std::chrono::steady_clock::time_point{} && budget_raw_ms > 0.0 && waited > std::chrono::microseconds(300)) {
                const double interval = std::chrono::duration<double, std::milli>(budget_began - budget_last_draw).count();
                const double sample = std::clamp(interval / budget_raw_ms, 1.0, 2.0);
                if (interval < 100.0) budget_ratio += (sample - budget_ratio) * 0.05;
            }
            budget_last_draw = budget_began;
        }
        const auto fence_complete = timing_now();
        for (auto& b : retired[frame]) destroy(b); // their last readers / copies were in this slot's previous frame or earlier
        retired[frame].clear();
        if (map_sets[frame]) map_set = map_sets[frame]; // this frame's set: its last use has completed
        stream_frame_begin();
        const auto stream_complete = timing_now();
        std::uint32_t index = 0;
        const VkResult acquired = offscreen ? VK_SUCCESS
                                            : vkAcquireNextImageKHR(device, swapchain, UINT64_MAX, image_available[frame], VK_NULL_HANDLE, &index);
        const auto acquired_at = timing_now();
        const double fence_ms = timing_ms(draw_began, fence_complete);
        const double acquire_ms = timing_ms(stream_complete, acquired_at);
        if (timing_pool && timing_intervals) {
            timing_fence_ms += fence_ms;
            timing_acquire_ms += acquire_ms;
        }
        if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
            recreate_swapchain();
            return false;
        }
        if (acquired != VK_SUBOPTIMAL_KHR) check(acquired, "vkAcquireNextImageKHR");
        const auto record_began = std::chrono::steady_clock::now(); // RENDER_STATS cpu_record_ms: this frame's CPU work up to the submit
        check(vkResetFences(device, 1, &in_flight[frame]), "vkResetFences");

        // ==== skater photo ==== off screen: the photo's own targets stand in for the internal ones until this draw returns
        struct SwapBack { Impl* r; ~SwapBack() { if (r) r->swap_offscreen_targets(); } } swap_back{nullptr};
        if (offscreen) {
            ensure_offscreen_targets(*offscreen);
            swap_offscreen_targets();
            swap_back.r = this;
        } else ensure_render_targets(p.replay_fx.enabled ? p.replay_fx.supersample : 1.f);
        const VkExtent2D internal{render_size.width, render_size.height};
        const bool capture_window = capture && capture->window && swapchain_readable && !offscreen;
        const VkExtent2D captured = capture_window ? extent : internal;
        const VkDeviceSize capture_bytes = VkDeviceSize{captured.width} * captured.height * 4;
        if (capture && readback.size != capture_bytes) {
            destroy(readback);
            // Read by the CPU (every frame in an offline render, ==== demo render ====): cached host memory when the device has it.
            // The first host-visible type is often write-combined, and a 2160x1440 frame took ~40 ms to copy out of it (measured).
            readback = make_buffer(capture_bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                   VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT | VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
        }

        if (!p.ui.vertices.empty()) {
            if (!ui_pipeline || !ui_set) throw std::runtime_error("Vulkan: APT UI textures are not uploaded");
            Buffer& b = ui_vertices[frame];
            const VkDeviceSize need = p.ui.vertices.size_bytes();
            if (b.size < need) {
                destroy(b);
                b = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, b.memory, 0, need, 0, &mapped), "vkMapMemory(APT vertices)");
            std::memcpy(mapped, p.ui.vertices.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, b.memory);
            b.count = static_cast<std::uint32_t>(p.ui.vertices.size());
            const std::size_t texture_count = ui_textures.size() - 1;
            for (const UiVertex& v : p.ui.vertices)
                if (v.texture != std::numeric_limits<std::uint32_t>::max() && (v.texture & ~ui_recolour_mask) >= texture_count) // HOST mod: ui.frag recolour bits (render/ui.hpp)
                    throw std::runtime_error("Vulkan: APT vertex texture index is out of range");
            for (const UiBatch& batch : p.ui.batches)
                if (batch.vertex_count % 3 || std::uint64_t{batch.first_vertex} + batch.vertex_count > p.ui.vertices.size())
                    throw std::runtime_error("Vulkan: invalid APT UI triangle batch");
        } else if (!p.ui.batches.empty()) {
            throw std::runtime_error("Vulkan: APT UI batches supplied without vertices");
        }
        // View-frustum cull of the map (research/RENDER_CULL_LOD.md): this frame's fence has completed, so its indirect buffer may be
        // rewritten. The opaque clusters that pass become indirect draws; only the blended triangles of visible clusters are sorted
        // (a stable sort of the survivors keeps the order the full sort gave them).
        const auto cull_start = std::chrono::steady_clock::now();
        // HOST diagnostic (SKATE3_CULL_PROFILE=1): where cull_ms goes, a line every 120 frames (research/PERFORMANCE.md 19)
        static const bool cull_profile = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_CULL_PROFILE") == 0 && v && *v == '1'; std::free(v); return on; }();
        static std::array<double, 6> cull_lap{};
        static unsigned cull_laps = 0;
        auto cull_mark = cull_start;
        const auto lap = [&](std::size_t k) {
            if (!cull_profile) return;
            const auto now = std::chrono::steady_clock::now();
            cull_lap[k] += std::chrono::duration<double, std::milli>(now - cull_mark).count();
            cull_mark = now;
        };
        const std::uint64_t recorded_calls = g_draw_calls, recorded_items = g_draw_items; // the previous frame's recording
        g_draw_calls = g_draw_items = 0;
        const ViewFrustum view = view_frustum(p.view_projection, p.camera_position);
        frame_cull = p.frustum_cull && !(cull_ab && ab_off);
        ClusterCullOptions cull_options;
        cull_options.frustum = frame_cull;
        cull_options.detail = p.detail_cull;
        // ==== proxy world ==== this frame's resident Pres cells around the stream focus, and which sets draw (research/RENDER_CULL_LOD.md
        // 1.6); the clusters, curtains and world-shadow blocks of the other sets are left out.
        map_residency_on = map_residency.active();
        const bool live_reflections = host_lighting().live_reflections || reflect_bake; // (==== baked reflections ==== the bake reads the cube)
        if (host_performance_mode()) { // ==== performance mode ==== the render distance (the sky is never cut)
            // HOST diagnostic: SKATE3_PERFORMANCE_DISTANCE=<metres> tries another distance (0: none)
            static const float distance = [] { char* v = nullptr; std::size_t n = 0; float d = performance_draw_distance;
                if (_dupenv_s(&v, &n, "SKATE3_PERFORMANCE_DISTANCE") == 0 && v) d = static_cast<float>(std::atof(v)); std::free(v); return d; }();
            cull_options.max_distance = distance;
            cull_options.eye = p.camera_position;
        }
        if (map_residency_on) {
            const Vec3 focus = p.has_stream_focus ? p.stream_focus : p.camera_position;
            const bool proxies = p.proxy_world && !(proxy_ab && ab_off);
            if (p.resident_cells.size() == map_residency.cells.size()) { // the host's pump (TU3's request timing)
                residency_frame.focus_cell = residency_focus_cell(map_residency, focus);
                select_residency_sets(map_residency, p.resident_cells, proxies, residency_frame);
            } else select_residency(map_residency, focus, proxies, residency_frame);
            if (p.show_map && live_reflections && host_lighting().water.shader) { // (Water Shader off: the retail water sets only)
                std::uint32_t retained = 0;
                for (std::size_t i = 1; i < map_residency.sets.size(); ++i) {
                    if (map_residency.sets[i].kind != ResidencySet::full_water || residency_frame.set_drawn[i]) continue;
                    residency_frame.set_drawn[i] = 1;
                    ++retained;
                }
                residency_frame.full_sets_drawn += retained;
                if (retained && !distant_water_logged) {
                    distant_water_logged = true;
                    std::cout << "WATER_LOD retained " << retained << " water sets beyond full-detail cells\n";
                }
            }
            cull_options.resident = residency_frame.set_drawn;
            world_shadow_resident.clear();
            for (const WorldShadowBlock& b : world_shadow_blocks)
                if (!b.residency || (b.residency < residency_frame.set_drawn.size() && residency_frame.set_drawn[b.residency]))
                    world_shadow_resident.push_back(b);
        }
        // Anti-frustums (TU3 viz curtains), selected each frame from the camera (Frustum::UpdateCullParams 82809E00).
        if (frame_cull && p.show_map) select_anti_frustums(map_curtains, view, p.curtain_radius, anti_frustums, cull_options.resident);
        else anti_frustums.clear();
        cull_options.anti_frustums = anti_frustums;
        lap(0);
        {
            // ==== living-world instances ==== TU3 culls every scene-view entity's AABB with the camera FrustumParams, anti-frustums
            // included (827FA630), and each CSM cascade's entities with the cascade frustum (827FC0E0); a hidden instance is not drawn at
            // all. Here: instances not posed this frame, and posed ones whose box is outside the scene frustum (HOST 1 cm guard) or
            // behind an anti-frustum, leave the scene pass; hidden ones and those outside a near tile's x / y planes (HOST: the tile's
            // depth range is TU3's +-1000 m along the light) leave that tile.
            actor_excluded_scene.clear();
            for (auto& t : actor_excluded_tile) t.clear();
            actor_drawn_scene = actor_hidden = actor_culled_scene = actor_culled_tiles = 0;
            if (frame_cull && !actor_instance_runs.empty() && p.actor_instances.size() == actor_instance_runs.size()) {
                std::array<ViewFrustum, 3> tiles{};
                for (std::size_t k = 0; k < 3; ++k) {
                    tiles[k] = view_frustum(p.shadows.caster_view_projection[k], {});
                    tiles[k].planes[4] = tiles[k].planes[5] = {0.f, 0.f, 0.f, 1.f};
                }
                const auto add = [](std::vector<IndexRun>& to, const std::vector<IndexRun>& runs) { to.insert(to.end(), runs.begin(), runs.end()); };
                for (std::size_t a = 0; a < actor_instance_runs.size(); ++a) {
                    const auto& runs = actor_instance_runs[a];
                    const auto& v = p.actor_instances[a];
                    if (!v.shown) {
                        ++actor_hidden;
                        add(actor_excluded_scene, runs);
                        for (auto& t : actor_excluded_tile) add(t, runs);
                        continue;
                    }
                    bool out = !box_in_frustum(view, v.minimum, v.maximum, cull_options.guard);
                    for (std::size_t q = 0; !out && q < anti_frustums.size(); ++q) out = box_behind_anti_frustum(anti_frustums[q], v.minimum, v.maximum);
                    if (!out && cull_options.max_distance > 0.f) { // ==== performance mode ==== people and cars: half the render distance
                        const auto gap = [&](float lo, float hi, float e) { return std::max({lo - e, e - hi, 0.f}); };
                        const float dx = gap(v.minimum.x, v.maximum.x, p.camera_position.x), dy = gap(v.minimum.y, v.maximum.y, p.camera_position.y),
                                    dz = gap(v.minimum.z, v.maximum.z, p.camera_position.z), reach = 0.5f * cull_options.max_distance;
                        out = dx * dx + dy * dy + dz * dz > reach * reach;
                    }
                    if (out) { ++actor_culled_scene; add(actor_excluded_scene, runs); }
                    else ++actor_drawn_scene;
                    if (p.shadows.enabled)
                        for (std::size_t k = 0; k < 3; ++k)
                            if (!box_in_frustum(tiles[k], v.minimum, v.maximum, cull_options.guard)) { ++actor_culled_tiles; add(actor_excluded_tile[k], runs); }
                }
                const auto by_first = [](const IndexRun& x, const IndexRun& y) { return x.first < y.first; };
                std::sort(actor_excluded_scene.begin(), actor_excluded_scene.end(), by_first);
                for (auto& t : actor_excluded_tile) std::sort(t.begin(), t.end(), by_first);
            }
        }
        { // ==== christmas ==== each decoration (a tree, a wire with its bulbs) outside the scene frustum (HOST 0.5 m guard) leaves the
          // scene pass, and a tree outside a near tile's x / y planes leaves that tile, as the living-world instances above
            const auto add_range = [](DecorRuns& to, std::uint32_t first, std::uint32_t count) {
                if (!to.empty() && to.back().first + to.back().second == first) to.back().second += count;
                else to.push_back({first, count});
            };
            const auto add = [&](DecorRuns& to, const DecorationPart& d) { add_range(to, d.first, d.count); };
            const auto add_caster = [&](DecorRuns& to, const DecorationPart& d) {
                if (d.shadow_count) add_range(to, d.shadow_first, d.shadow_count); else add(to, d);
            };
            decor_scene_runs.clear();
            for (auto& t : decor_tile_runs) t.clear();
            if (!decor_parts.empty()) {
                std::array<ViewFrustum, 3> tiles{};
                for (std::size_t k = 0; k < 3; ++k) {
                    tiles[k] = view_frustum(p.shadows.caster_view_projection[k], {});
                    tiles[k].planes[4] = tiles[k].planes[5] = {0.f, 0.f, 0.f, 1.f};
                }
                // HOST performance: the trees in view nearest first (distance to the box), so the depth test drops the alpha-tested
                // branch cards of a tree hidden behind a nearer one before they are shaded (64 trees filling a 1440p view, in-process
                // A/B 2026-12-06: 3.1 ms of decoration drawing in file order, 1.3 ms nearest first). The wires (opaque, never cut out)
                // keep their order after them, so neighbouring ones join into one draw (the pack's 700 wires a district).
                static thread_local std::vector<std::pair<float, const DecorationPart*>> in_view;
                static thread_local std::vector<const DecorationPart*> wires_in_view;
                in_view.clear();
                wires_in_view.clear();
                const Vec3 eye = p.camera_position;
                for (const auto& d : decor_parts) {
                    const Vec3 lo{d.minimum[0], d.minimum[1], d.minimum[2]}, hi{d.maximum[0], d.maximum[1], d.maximum[2]};
                    const bool seen = !frame_cull || box_in_frustum(view, lo, hi, .5f);
                    if (seen && !d.caster) wires_in_view.push_back(&d);
                    else if (seen) {
                        const float dx = std::max({lo.x - eye.x, 0.f, eye.x - hi.x}), dy = std::max({lo.y - eye.y, 0.f, eye.y - hi.y}),
                                    dz = std::max({lo.z - eye.z, 0.f, eye.z - hi.z});
                        in_view.push_back({dx * dx + dy * dy + dz * dz, &d});
                    }
                    if (d.caster)
                        for (std::size_t k = 0; k < 3; ++k)
                            if (!frame_cull || box_in_frustum(tiles[k], lo, hi, .5f)) add_caster(decor_tile_runs[k], d);
                }
                std::stable_sort(in_view.begin(), in_view.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
                for (const auto& [squared, d] : in_view) add(decor_scene_runs, *d);
                for (const auto* d : wires_in_view) add(decor_scene_runs, *d);
            }
            // HOST diagnostic (SKATE3_DECOR_TRACE=1): the indices drawn in the scene and in each near tile, whenever they change
            static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_DECOR_TRACE") == 0 && v && *v != '0'; std::free(v); return on; }();
            if (trace) {
                const auto total = [](const DecorRuns& runs) { std::uint32_t n = 0; for (const auto& r : runs) n += r.second; return n; };
                static std::array<std::uint32_t, 5> last{~0u, ~0u, ~0u, ~0u, ~0u};
                const std::array<std::uint32_t, 5> now{total(decor_scene_runs), total(decor_tile_runs[0]), total(decor_tile_runs[1]),
                                                       total(decor_tile_runs[2]), decor_indices.count};
                if (now != last) {
                    std::printf("DECOR_DRAW frame %llu: %u of %u indices in view, casters in tiles %u / %u / %u (%zu parts)\n",
                                static_cast<unsigned long long>(checkpoint_frame), now[0], now[4], now[1], now[2], now[3], decor_parts.size());
                    last = now;
                }
            }
        }
        lap(1);
        map_drawn_last = p.show_map && map_opaque_indices; // ==== blend export ====
        if (p.show_map && map_opaque_indices) {
            // HOST performance: a map of HOST blocks (a custom map: no TU3 islands) is drawn nearest first (ClusterCullOptions::
            // front_to_back): its export order put walls in front of ground drawn later, three fragments shaded per pixel
            // (snow sesh, 1440p; University 1.85). Retail islands keep TU3's order.
            ClusterCullOptions scene_options = cull_options;
            scene_options.front_to_back = (!map_islands || map_host_islands) && frame_cull && !map_residency_on && host_front_to_back;
            scene_options.eye = p.camera_position;
            scene_options.lod_select = map_host_islands; // (a map pack's levels of detail)
            scene_options.split_prepass = host_performance_mode(); // ==== performance mode ==== the depth pre-pass's ranges
            scene_options.split_class = map_opaque_split = map_lean_pipeline != VK_NULL_HANDLE; // ==== performance ==== the lean world pipeline's ranges
            scene_options.split_alpha = map_alpha_split = alpha_prepass_on && !host_performance_mode(); // ==== performance ==== the alpha pre-pass's
            cull_clusters(map_opaque_clusters, map_opaque_groups, view, scene_options, map_opaque_visible);
            lap(2);
            if (!scene_options.front_to_back) sort_world_nearest_first(map_opaque_visible, p.camera_position); // ==== gpu load ==== retail islands: nearest model first
            VkDrawIndexedIndirectCommand* commands_out = map_indirect_mapped[frame];
            for (std::size_t r = 0; r < map_opaque_visible.ranges.size(); ++r)
                commands_out[r] = {map_opaque_visible.ranges[r].count, 1, map_opaque_visible.ranges[r].first, 0, 0};
        } else map_opaque_visible = {};
        lap(3);
        { // HOST mod Live Reflections: this frame's cube face, culled like the scene (no anti-frustums: they are the camera's)
            const bool live = live_reflections && p.show_map && map_opaque_indices && reflect_pipeline && reflect_image &&
                              reflect_indirect_mapped[frame] && map_set;
            reflect_capture = live;
            water_reflection_count = 0;
            if (!live) reflect_faces_done = 0;
            else {
                reflect_face = (reflect_face + 1) % 6;
                reflect_view_projection = reflect_face_view_projection(reflect_face, p.camera_position);
                ClusterCullOptions face_options = cull_options;
                face_options.frustum = true;
                face_options.anti_frustums = {};
                cull_clusters(map_opaque_clusters, map_opaque_groups, view_frustum(reflect_view_projection, p.camera_position), face_options, reflect_visible);
                VkDrawIndexedIndirectCommand* out = reflect_indirect_mapped[frame];
                for (std::size_t k = 0; k < reflect_visible.ranges.size(); ++k) out[k] = {reflect_visible.ranges[k].count, 1, reflect_visible.ranges[k].first, 0, 0};
                reflect_faces_done = std::min<std::uint32_t>(reflect_faces_done + 1, 6);
                // Planes consume a scene render each. Pick distinct, nearby visible waterlines;
                // the reflected cube still covers every other water surface in the view.
                const Vec3 eye = p.camera_position;
                const std::uint32_t planes = host_lighting().water.shader ? max_water_reflections : 0u; // Water Shader off: no planar reflection
                for (std::uint32_t i = 0; i < planes; ++i) {
                    const WaterPatch* selected = nullptr;
                    float closest = 110.f * 110.f;
                    for (const auto& patch : water_patches) {
                        const float height = patch.elevation();
                        // Separate the shader's 0.32 m blend bands so a surface
                        // between planes cannot switch abruptly between atlas tiles.
                        if (i > 0 && std::abs(water_reflections[0].height - height) < 0.64f) continue;
                        if (eye.y < height + 0.08f || !box_in_frustum(view, patch.minimum, patch.maximum, 0.5f)) continue;
                        const Vec3 nearest{std::clamp(eye.x, patch.minimum.x, patch.maximum.x), height,
                                           std::clamp(eye.z, patch.minimum.z, patch.maximum.z)};
                        const Vec3 delta = eye - nearest;
                        const float distance = dot(delta, delta);
                        if (distance >= closest) continue;
                        closest = distance;
                        selected = &patch;
                    }
                    if (!selected) break;
                    auto& water = water_reflections[i];
                    water.height = selected->elevation() + (selected->ocean && host_lighting().live_reflections && host_lighting().water.shader &&
                                                            host_lighting().water.ocean ? ocean_lift : 0.f);
                    const Mat4 mirror{1,0,0,0, 0,-1,0,0, 0,0,1,0, 0,2.f*water.height,0,1};
                    water.matrix = multiply(p.view_projection, mirror);
                    water.eye = {eye.x, 2.f * water.height - eye.y, eye.z};
                    const auto reflected_view = view_frustum(water.matrix, water.eye);
                    cull_clusters(map_opaque_clusters, map_opaque_groups, reflected_view, face_options, water.visible);
                    const std::size_t indirect_first = water_indirect_stride * (i + 1);
                    for (std::size_t k = 0; k < water.visible.ranges.size(); ++k) {
                        const auto& range = water.visible.ranges[k];
                        out[indirect_first + k] = {range.count, 1, range.first, 0, 0};
                    }
                    ++water_reflection_count;
                }
            }
        }
        lap(4);
        if (!blend_triangles.empty() && p.show_map) {
            // This frame's fence has completed: its host-visible index buffer may be
            // rewritten without touching the other frame in flight.
            std::span<const BlendTriangle> candidates(blend_triangles);
            blend_unculled_last = !(frame_cull || map_residency_on); // ==== blend export ====
            if (frame_cull || map_residency_on) {
                cull_clusters(map_blend_clusters, map_blend_groups, view, cull_options, map_blend_visible);
                visible_blend_scratch.clear();
                for (const auto& r : map_blend_visible.ranges)
                    visible_blend_scratch.insert(visible_blend_scratch.end(), blend_triangles.begin() + r.first / 3,
                                                 blend_triangles.begin() + (r.first + r.count) / 3);
                candidates = visible_blend_scratch;
            }
            std::size_t additive_first = 0, depth_end = 0;
            const auto sorted = sort_blend_triangles(candidates, p.view_projection, &additive_first, &depth_end);
            map_blend_drawn = static_cast<std::uint32_t>(sorted.size());
            map_blend_additive_first = static_cast<std::uint32_t>(additive_first);
            map_blend_depth_end = static_cast<std::uint32_t>(depth_end);
            Buffer& b = sorted_blend[frame];
            void* mapped = nullptr;
            check(vkMapMemory(device, b.memory, 0, b.size, 0, &mapped), "vkMapMemory(blend indices)");
            std::memcpy(mapped, sorted.data(), sorted.size() * sizeof(std::uint32_t));
            vkUnmapMemory(device, b.memory);
        }
        lap(5);
        if (cull_profile && ++cull_laps == 120) {
            std::printf("CULL_PROFILE ms a frame: residency + curtains %.3f, actors + decorations %.3f, world cull %.3f (%zu groups, %zu clusters), order + commands %.3f, reflections %.3f, blend cull + sort %.3f (%u triangles)\n",
                        cull_lap[0] / 120, cull_lap[1] / 120, cull_lap[2] / 120, map_opaque_groups.size(), map_opaque_clusters.size(), cull_lap[3] / 120, cull_lap[4] / 120, cull_lap[5] / 120, map_blend_drawn / 3);
            cull_lap = {}; cull_laps = 0;
        }
        read_render_stats(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - cull_start).count(), recorded_calls,
                          recorded_items);
        read_scene_meter(); // ==== skate 2 exposure ====

        // Dynamic board/actor stream: this frame's fence has completed, so its
        // host-visible buffer may be rewritten. Both the shadow casters and the
        // scene's board pass read it.
        std::int32_t board_base = 0;
        const bool dynamic_board = p.show_board && !p.board_vertices.empty();
        if (dynamic_board) {
            if (p.board_vertices.size() != model_vertex_count || model_vertex_first > INT32_MAX)
                throw std::invalid_argument("Dynamic board vertex count/base differs from upload");
            Buffer& buffer = board_vertices[frame];
            const VkDeviceSize size = p.board_vertices.size_bytes();
            if (buffer.size < size) {
                destroy(buffer);
                buffer = make_buffer_device_mapped(size, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
                board_stale[frame] = true;
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, buffer.memory, 0, size, 0, &mapped), "vkMapMemory(board)");
            auto& pending = board_pending[frame];
            if (board_stale[frame] || board_filled_count[frame] != p.board_vertices.size()) {
                std::memcpy(mapped, p.board_vertices.data(), static_cast<std::size_t>(size));
            } else { // only the ranges written since this slot was filled (merged, in order)
                std::sort(pending.begin(), pending.end());
                const std::size_t n = p.board_vertices.size();
                std::size_t i = 0;
                while (i < pending.size()) {
                    std::size_t first = pending[i].first, end = std::size_t{pending[i].first} + pending[i].second;
                    for (++i; i < pending.size() && pending[i].first <= end; ++i) end = std::max(end, std::size_t{pending[i].first} + pending[i].second);
                    end = std::min(end, n);
                    if (first < end)
                        std::memcpy(static_cast<assets::SkateVertex*>(mapped) + first, p.board_vertices.data() + first, (end - first) * sizeof(assets::SkateVertex));
                }
            }
            static const bool verify_upload = [] { char* v = nullptr; std::size_t l = 0; const bool on = _dupenv_s(&v, &l, "SKATE3_VERIFY_BOARD_UPLOAD") == 0 && v && *v == '1'; std::free(v); return on; }();
            if (verify_upload && std::memcmp(mapped, p.board_vertices.data(), static_cast<std::size_t>(size)) != 0)
                std::cout << "BOARD_UPLOAD_MISMATCH slot " << frame << " vertices " << p.board_vertices.size() << '\n';
            vkUnmapMemory(device, buffer.memory);
            pending.clear();
            board_stale[frame] = false;
            board_filled_count[frame] = p.board_vertices.size();
            board_base = -static_cast<std::int32_t>(model_vertex_first);
        }
        fit_world_shadow_frame(p.world_shadow);
        fit_park_shadow_frame(p.park_shadow);
        const bool casters = p.shadows.enabled && dynamic_board && map_set;
        const bool lamp_casters = casters && p.host_skater_bounds[3] > 0.f && !player_shadow_runs.empty();
        fit_weather_frame(p, offscreen != nullptr); // ==== weather ====
        if (!offscreen) update_probes(p.camera_position); // ==== baked reflections ==== (a picture's own camera moves no probes)
        const auto lamp_shadows = write_shadow_uniform(p, lamp_casters);
        fit_god_ray_frame(p, offscreen != nullptr || offscreen_swapped); // ==== god rays ==== (after the frame's lamps are picked)
        select_map_variant(); // ==== frame feature variants ==== this frame's map pipelines
        const bool paint_bloom = !offscreen && p.show_map && p.map_view == MapView::lit && !paint_emission_slots[frame].empty();
        if (paint_bloom) ensure_paint_emission();

        VkCommandBuffer cb = commands[frame];
        check(vkResetCommandBuffer(cb, 0), "vkResetCommandBuffer");
        VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
        begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
        check(vkBeginCommandBuffer(cb, &begin), "vkBeginCommandBuffer");
        if (budget_pool) { // ==== gpu load ==== this slot's previous frame (its fence has signalled), then this frame's start
            if (budget_written[frame]) {
                std::array<std::uint64_t, 2> t{};
                if (vkGetQueryPoolResults(device, budget_pool, frame * 2, 2, sizeof t, t.data(), sizeof(std::uint64_t), VK_QUERY_RESULT_64_BIT) == VK_SUCCESS && t[1] > t[0]) {
                    budget_raw_ms = static_cast<double>(t[1] - t[0]) * static_cast<double>(limits.timestampPeriod) * 1e-6;
                    budget_gpu_ms.store(budget_raw_ms * budget_ratio, std::memory_order_relaxed);
                }
            }
            vkCmdResetQueryPool(cb, budget_pool, frame * 2, 2);
            vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, budget_pool, frame * 2);
            budget_written[frame] = true;
        }
        stream_record(cb); // world texture streaming: copies + this frame's descriptor writes, before any bind
        record_animated_decals(cb);
        record_colour_lut_update(cb, p.colour_lut_update);
        ++checkpoint_frame;
        const auto checkpoint = [&](std::uintptr_t pass) { // HOST diagnostic (report_checkpoints): marker = frame * 64 + pass
            if (cmd_set_checkpoint) cmd_set_checkpoint(cb, reinterpret_cast<const void*>(static_cast<std::uintptr_t>(checkpoint_frame * 64 + pass)));
            if (passes_pool && pass < pass_marks) { // SKATE3_GPU_PASSES
                vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, passes_pool, static_cast<std::uint32_t>(frame * pass_marks + pass));
                passes_written[frame][pass] = true;
            }
        };
        if (passes_pool) { read_passes(); vkCmdResetQueryPool(cb, passes_pool, frame * pass_marks, pass_marks); }
        ++performance_hair_frames; // ==== performance mode ==== hair by turns (hair_passes)
        checkpoint(0);
        if (!pending_copies.empty() || (!prop_vertex_updates.empty() && prop_vertices.buffer)) { // upload_deferred, then
            // update_dynamic_prop_vertices: in place, ahead of every pass. The barriers' first scopes hold the earlier frames' commands
            // on this queue (frames in flight still reading the buffers) and this frame's copies: no host wait.
            VkMemoryBarrier before{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            before.srcAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
            before.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &before, 0, nullptr, 0, nullptr);
            for (auto& c : pending_copies) { // a copy for a buffer replaced since (a later upload) is dropped
                if (c.target == prop_vertices.buffer || c.target == prop_indices.buffer ||
                    c.target == decor_vertices.buffer || c.target == decor_indices.buffer) { // (and the christmas decorations')
                    const VkBufferCopy region{0, 0, c.size};
                    vkCmdCopyBuffer(cb, c.staging.buffer, c.target, 1, &region);
                }
                retired[frame].push_back(c.staging);
            }
            pending_copies.clear();
            if (prop_vertices.buffer) for (const auto& [offset, bytes] : prop_vertex_updates)
                for (std::size_t at = 0; at < bytes.size(); at += 65536) {
                    const auto n = std::min<std::size_t>(65536, bytes.size() - at); // vkCmdUpdateBuffer: <= 65536 bytes, multiples of 4
                    vkCmdUpdateBuffer(cb, prop_vertices.buffer, offset + at, n, bytes.data() + at);
                }
            VkMemoryBarrier after{VK_STRUCTURE_TYPE_MEMORY_BARRIER};
            after.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            after.dstAccessMask = VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT | VK_ACCESS_INDEX_READ_BIT;
            vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT, 0, 1, &after, 0, nullptr, 0, nullptr);
            prop_vertex_updates.clear();
        }
        const double finished_gpu_ms = read_timing();
        if (timing_pool) {
            vkCmdResetQueryPool(cb, timing_pool, frame * 3, 3);
            vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_TOP_OF_PIPE_BIT, timing_pool, frame * 3);
            timing_written[frame] = true;
        }
        if (stats_pool) {
            vkCmdResetQueryPool(cb, stats_pool, frame, 1);
            vkCmdBeginQuery(cb, stats_pool, frame, 0);
            stats_written[frame] = true;
        }
        if (map_fragment_pool) vkCmdResetQueryPool(cb, map_fragment_pool, frame, 1); // (begun and ended round the opaque map draws)

        checkpoint(1);
        // ---- Skate 3 shadow passes (always recorded so the atlases hold valid layouts) ----
        // HOST: only the dynamic world-space board/actor stream casts. The hat casts none (it sits after the caster
        // counts of the actor ranges, VisualMapData::actor_*_caster_count): TU3 keeps the Create-A-Skater hat out of its
        // shadow passes.
        FrameParams caster_frame;
        const FrameParams& shadow_frame = casters ? p : caster_frame;
        // Park worlds (S+0 = 1, 827FC4D0 R): the near cascades 0 / 1 list only the shadow-view entities with a character type bit
        // (0x2F80: the skater with his board, pedestrians, vehicles, NIS / CAS characters), cascade 2 none; DMOs and terrain pieces
        // (eEntTypDynObj 0x42) go to the far set instead.
        const bool park_near = park_shadow.park;
        record_shadow_passes(cb, shadow_frame, [&](VkCommandBuffer c, std::uint32_t tile) {
            if (park_near && tile == 2) return;
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(c, 0, 1, &board_vertices[frame].buffer, &origin);
            vkCmdBindIndexBuffer(c, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            const std::span<const IndexRun> excluded = tile < 3 ? std::span<const IndexRun>(actor_excluded_tile[tile]) : std::span<const IndexRun>{};
            const auto stream = [&](std::uint32_t count, std::uint32_t first) {
                for_each_unexcluded(first, count, excluded, [&](std::uint32_t f, std::uint32_t n) { vkCmdDrawIndexed(c, n, 1, f, board_base, 0); });
            };
            if (board_opaque_indices) stream(board_opaque_indices, board_opaque_first);
            if (board_blend_indices) stream(board_blend_indices, board_blend_first);
            if (p.board_stream_includes_actor) {
                if (actor_opaque_casters) stream(actor_opaque_casters, actor_opaque_first);
                if (actor_blend_casters) stream(actor_blend_casters, actor_blend_first);
                if (actor_hair_indices) stream(actor_hair_indices, actor_hair_first);
            }
            if (!park_near && prop_indices.count && prop_vertices.count) { // object dropper props cast too (they are dynamic world geometry)
                vkCmdBindVertexBuffers(c, 0, 1, &prop_vertices.buffer, &origin);
                vkCmdBindIndexBuffer(c, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                // Each run with its effect's `shadow` technique (827FC8E8: FRONT culling, or the alpha-tested pass; research/SHADOWS.md
                // 10), over the leading caster indices; record_shadow_atlas rebinds the FRONT pipeline per tile.
                const VkPipeline alpha = shadow_alpha_solid() ? VK_NULL_HANDLE : shadow_alpha_caster_pipeline();
                const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
                for (CullRun run : prop_shadow_runs) {
                    if (run.first >= prop_caster_indices) break;
                    run.count = std::min(run.count, prop_caster_indices - run.first);
                    if (!run.cull_back && !alpha) run.cull_back = true; // as before without the alpha pass: one FRONT-culled draw
                    draw_caster_run(c, run, alpha, frame_offset);
                }
                vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_caster_pipeline);
            }
            const auto& decor_runs = tile < 3 ? decor_tile_runs[tile] : decor_casters; // ==== christmas ==== the trees in this tile cast
            if (!park_near && decor_indices.count && decor_vertices.count && !decor_runs.empty()) {
                vkCmdBindVertexBuffers(c, 0, 1, &decor_vertices.buffer, &origin);
                vkCmdBindIndexBuffer(c, decor_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                // two-sided, alpha-tested (the needle cards): the alphatest caster pass; without it one FRONT-culled draw
                const VkPipeline alpha = shadow_alpha_solid() ? VK_NULL_HANDLE : shadow_alpha_caster_pipeline();
                const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
                for (const auto& [first, count] : decor_runs) draw_caster_run(c, CullRun{first, count, !alpha}, alpha, frame_offset);
                vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, shadow_caster_pipeline);
            }
        }, [&](VkCommandBuffer c, std::uint32_t) {
            // The far set's casters (both tiles): the merged skate.Park objects' triangles, then the whole dynamic props buffer (the
            // dropper's DMOs and the live park's pieces / objects / held items), each run with its technique's cull mode.
            // HOST diagnostic: SKATE3_PARK_FAR_CASTERS=0 draws none (the atlas stays cleared: every far tap lit).
            static const bool no_far_casters = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_PARK_FAR_CASTERS") == 0 && v && *v == '0'; std::free(v); return on; }();
            if (no_far_casters) return;
            const VkDeviceSize origin = 0;
            // The alpha-tested runs (environmentparkalphatest / alphatestdynamicobject) with their `shadow` pixel program
            // (research/SHADOWS.md 10); HOST diagnostic SKATE3_SHADOW_ALPHA_SOLID=1 draws them solid as before (round 12).
            const VkPipeline alpha = shadow_alpha_solid() ? VK_NULL_HANDLE : shadow_alpha_caster_pipeline();
            const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
            vkCmdBindVertexBuffers(c, 0, 1, &map_vertices.buffer, &origin);
            vkCmdBindIndexBuffer(c, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            for (const CullRun& run : park_shadow_runs) draw_caster_run(c, run, alpha, frame_offset);
            if (prop_indices.count && prop_vertices.count && !prop_shadow_runs.empty()) {
                vkCmdBindVertexBuffers(c, 0, 1, &prop_vertices.buffer, &origin);
                vkCmdBindIndexBuffer(c, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                for (const CullRun& run : prop_shadow_runs) draw_caster_run(c, run, alpha, frame_offset);
            }
        });
        checkpoint(2);
        record_world_shadow_pass(cb); // after the cascades and their blur, as in 827F82F8
        record_lamp_shadow_pass(cb, lamp_shadows, board_base);
        record_weather_occlusion(cb); // ==== weather ==== (only when its square or casters changed)
        record_god_ray_shadow(cb); // ==== god rays ==== (likewise)
        record_weather_tracks(cb); // ==== weather ==== the wheels' tracks in snow (the rectangles that changed)
        record_probe_upload(cb);   // ==== baked reflections ==== this frame's probe
        checkpoint(3);

        // ---- skate.Park location ribbons: vertices, and the stencil-128 mark their `*_maskstencil` techniques test ----
        // TU3 (RECOVERED, research/park_editor/remaining.md 6.3): the VI render 0x827AFC80 runs after SceneRenderView::Render, so the
        // stencil it tests holds the items' 128 (0x14D5E4F4 / 0x1202B885, deferred multi-pass keys after every single-pass key) and
        // the 128 of the foreground ribbons (0xA885326F / 0x9802B3D5 pass 0, 8307DDB8) drawn before it. HOST: the port's stencil is a
        // colour mark made outside the scene pass, so the ribbons get it here, before the scene: the items' two ranges and every
        // foreground ribbon (INFERRED order: TU3 marks a foreground ribbon when its own darken / default pass draws; a maskstencil
        // ribbon earlier in the list draws its darken pass before a later foreground ribbon's mark). Nothing here needs the scene
        // depth (both states are depth ALWAYS); the full mark is redrawn after the scene pass for the post effects.
        // RibbonBatch::spline_block: TU3's spline_defaultVS on the GPU (ribbon_spline.vert) with the frame's SplineBlock buffer.
        const bool spline_vs_ready = ribbon_spline_vs_layout && ribbon_spline_vs_mark_pipeline && spline_block_sets[frame] &&
                                     !p.ribbon_splines.empty();
        const auto spline_vs = [&](const RibbonBatch& batch) { return batch.spline_block != 0xFFFFFFFFu; };
        const auto drawable = [&](const RibbonBatch& batch) {
            if (batch.first_vertex + batch.vertex_count > p.ribbons.size()) return false;
            return !spline_vs(batch) || (spline_vs_ready && batch.spline_block < p.ribbon_splines.size() && batch.strip < 3u);
        };
        bool spline_ribbons = false, foreground_ribbons = false;
        for (const RibbonBatch& batch : p.ribbon_batches) {
            if (batch.program == RibbonProgram::indicator || batch.program == RibbonProgram::particle || !drawable(batch)) continue;
            spline_ribbons = true;
            foreground_ribbons = foreground_ribbons || batch.depth_stencil == RibbonDepthStencil::foreground;
        }
        spline_ribbons = spline_ribbons && ribbon_spline_layout && ribbon_mark_pipeline && ui_set && blur_images[1];
        foreground_ribbons = foreground_ribbons && spline_ribbons;
        if (!p.ribbons.empty() && ui_set) { // the ribbon vertices, before any pass that draws them
            Buffer& rb = ribbon_vertices[frame];
            const VkDeviceSize need = p.ribbons.size_bytes();
            if (rb.size < need) {
                destroy(rb);
                rb = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, rb.memory, 0, need, 0, &mapped), "vkMapMemory(ribbons)");
            std::memcpy(mapped, p.ribbons.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, rb.memory);
        }
        // HOST neon paths: this frame's tubes round their centre lines (append_neon_path), drawn after the ribbons
        std::uint32_t neon_path_count = 0;
        if (!p.neon_paths.empty() && neon_path_pipeline && ui_set) {
            neon_mesh.clear();
            for (const NeonPath& path : p.neon_paths) append_neon_path(path, neon_mesh);
            if (!neon_mesh.empty()) {
                Buffer& nb = neon_path_vertices[frame];
                const VkDeviceSize need = neon_mesh.size() * sizeof(NeonVertex);
                if (nb.size < need) {
                    destroy(nb);
                    nb = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                }
                void* mapped = nullptr;
                check(vkMapMemory(device, nb.memory, 0, need, 0, &mapped), "vkMapMemory(neon paths)");
                std::memcpy(mapped, neon_mesh.data(), static_cast<std::size_t>(need));
                vkUnmapMemory(device, nb.memory);
                neon_path_count = static_cast<std::uint32_t>(neon_mesh.size());
            }
        }
        // HOST Neon Indicators (Graphics Overhaul, HostLighting::neon_indicators): the tubes to draw, (block, vertex count).
        std::vector<std::pair<std::uint32_t, std::uint32_t>> neon_tubes;
        if (spline_vs_ready && ui_set) { // the spline_defaultVS constants (one SplineBlock per location ribbon), set 2 of the frame
            Buffer& sb = spline_blocks[frame];
            const VkDeviceSize need = p.ribbon_splines.size_bytes();
            if (sb.size < need) {
                destroy(sb);
                sb = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            std::vector<SplineBlock> blocks(p.ribbon_splines.begin(), p.ribbon_splines.end());
            const HostLighting lighting = host_lighting();
            if (ribbon_tube_pipeline && lighting.neon_indicators) {
                for (const NeonTube& t : neon_tube_list(p, ui_textures.size() - 1)) {
                    SplineBlock& b = blocks[t.block];
                    for (int r = 0; r < 3; ++r) b.host_tube[0][r] = t.normal[r];
                    b.host_tube[0][3] = t.radius;
                    b.host_tube[1][0] = t.first;
                    b.host_tube[1][1] = t.last;
                    b.host_tube[1][2] = static_cast<float>(t.rings);
                    std::memcpy(&b.host_tube[1][3], &t.texture, sizeof(float));
                    b.host_tube[2][0] = p.camera_position.x;
                    b.host_tube[2][1] = p.camera_position.y;
                    b.host_tube[2][2] = p.camera_position.z;
                    b.host_tube[2][3] = b.intensity[0];
                    b.host_tube[3][0] = std::clamp(lighting.light_bloom, 0.f, 2.f);
                    neon_tubes.push_back({t.block, (static_cast<std::uint32_t>(t.rings) - 1u + 2u * neon_tube_cap_rings) * neon_tube_sides * 6u});
                }
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, sb.memory, 0, need, 0, &mapped), "vkMapMemory(spline blocks)");
            std::memcpy(mapped, blocks.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, sb.memory);
            const VkDescriptorBufferInfo block_info{sb.buffer, 0, VK_WHOLE_SIZE};
            const VkWriteDescriptorSet block_write{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, nullptr, spline_block_sets[frame], 0, 0, 1,
                                                   VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, nullptr, &block_info, nullptr};
            vkUpdateDescriptorSets(device, 1, &block_write, 0, nullptr);
        }
        // pad = the SplineBlock index * 4 + the i_spline_pos_offset pair (RibbonBatch::spline_block / strip) for ribbon_spline.vert
        // tint (HOST, the HUD Colours mod): the spline ribbons' and tubes' blues become the HUD glow colour (or its text colour when
        // only that is picked); w = 0 keeps the retail colours (render::ui_palette: [0..3] text, [4..7] glow, w = 1 when picked).
        struct RibbonPush { float view_projection[16]; std::uint32_t sampler_id, program, mask, pad; float tint[4]; };
        float ribbon_tint[4]{};
        if (const float* picked = neon_tint()) { ribbon_tint[0] = picked[0]; ribbon_tint[1] = picked[1]; ribbon_tint[2] = picked[2]; ribbon_tint[3] = 1.f; }
        const auto draw_ribbon_marks = [&](VkCommandBuffer c) { // the foreground ribbons' stencil 128 (8307DDB8) into the colour mark
            const VkDeviceSize origin = 0;
            vkCmdBindVertexBuffers(c, 0, 1, &ribbon_vertices[frame].buffer, &origin);
            RibbonPush rp{};
            std::memcpy(rp.view_projection, p.view_projection.data(), sizeof rp.view_projection);
            int bound = -1; // 0 ribbon_mark_pipeline, 1 the spline_defaultVS strip version
            for (const RibbonBatch& batch : p.ribbon_batches) {
                if (batch.program == RibbonProgram::indicator || batch.program == RibbonProgram::particle ||
                    batch.depth_stencil != RibbonDepthStencil::foreground ||
                    !drawable(batch) || !batch.vertex_count) continue;
                if (spline_vs(batch)) {
                    if (bound != 1) {
                        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_vs_mark_pipeline);
                        vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_vs_layout, 2, 1, &spline_block_sets[frame], 0, nullptr);
                        bound = 1;
                    }
                    rp.pad = batch.spline_block * 4u + batch.strip;
                    vkCmdPushConstants(c, ribbon_spline_vs_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                } else {
                    if (bound != 0) {
                        vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_mark_pipeline);
                        bound = 0;
                    }
                    rp.pad = 0;
                    vkCmdPushConstants(c, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                }
                vkCmdDraw(c, batch.vertex_count, 1, batch.first_vertex, 0);
            }
        };
        if (spline_ribbons) {
            image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
                          VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo pre_mark{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            pre_mark.imageView = blur_views[1];
            pre_mark.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            pre_mark.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // the stencil clear: 0
            pre_mark.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo pre_mark_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            pre_mark_rendering.renderArea = {{0, 0}, internal};
            pre_mark_rendering.layerCount = 1;
            pre_mark_rendering.colorAttachmentCount = 1;
            pre_mark_rendering.pColorAttachments = &pre_mark;
            vkCmdBeginRendering(cb, &pre_mark_rendering);
            const VkViewport mark_viewport{0.f, 0.f, static_cast<float>(internal.width), static_cast<float>(internal.height), 0.f, 1.f};
            const VkRect2D mark_scissor{{0, 0}, internal};
            vkCmdSetViewport(cb, 0, 1, &mark_viewport);
            vkCmdSetScissor(cb, 0, 1, &mark_scissor);
            if (p.show_map && prop_indices.count && prop_vertices.count && map_set && park_mask_pipeline) { // the items (as below)
                const VkDeviceSize origin = 0;
                const std::uint32_t mark_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_mask_pipeline);
                vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &mark_offset);
                vkCmdBindVertexBuffers(cb, 0, 1, &prop_vertices.buffer, &origin);
                vkCmdBindIndexBuffer(cb, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                PushConstants mark_push{};
                std::memcpy(mark_push.view_projection, p.view_projection.data(), sizeof mark_push.view_projection);
                mark_push.camera_position[0] = p.camera_position.x;
                mark_push.camera_position[1] = p.camera_position.y;
                mark_push.camera_position[2] = p.camera_position.z;
                mark_push.mode[0] = 0; // 0x14D5E4F4: unculled (830782DC)
                const VkShaderStageFlags mark_stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
                vkCmdPushConstants(cb, map_layout, mark_stages, 0, sizeof mark_push, &mark_push);
                if (prop_ranges.foreground_first > prop_ranges.outline_first)
                    vkCmdDrawIndexed(cb, prop_ranges.foreground_first - prop_ranges.outline_first, 1, prop_ranges.outline_first, 0, 0);
                if (prop_indices.count > prop_ranges.foreground_stencil_first) {
                    mark_push.mode[0] = 1; // 0x1202B885: the effect's rasterizer
                    vkCmdPushConstants(cb, map_layout, mark_stages, 0, sizeof mark_push, &mark_push);
                    vkCmdDrawIndexed(cb, prop_indices.count - prop_ranges.foreground_stencil_first, 1, prop_ranges.foreground_stencil_first, 0, 0);
                }
            }
            if (foreground_ribbons) draw_ribbon_marks(cb);
            vkCmdEndRendering(cb);
            image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }

        if (reflect_capture) record_reflection(cb, p);
        for (std::uint32_t i = 0; i < water_reflection_count; ++i) {
            const auto& water = water_reflections[i];
            record_reflection(cb, p, &water, i);
            if (i >= water_reflections_logged)
                std::cout << "WATER_REFLECTION y=" << water.height << ", " << water.visible.ranges.size()
                          << " reflected draw ranges\n";
        }
        water_reflections_logged = std::max(water_reflections_logged, water_reflection_count);
        // ---- Scene: every pass renders at the internal resolution ----
        // Internal targets are shared by frames in flight: order after the previous
        // frame's present blit or upscale pass / capture copy and depth tests.
        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT,
                      VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (msaa_image)
            image_barrier(cb, msaa_image, VK_IMAGE_ASPECT_COLOR_BIT,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        image_barrier(cb, depth_image, VK_IMAGE_ASPECT_DEPTH_BIT,
                      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED,
                      VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                      VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);

        VkRenderingAttachmentInfo colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        colour.imageView = colour_view;
        colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        colour.clearValue.color = {{p.clear_colour[0], p.clear_colour[1], p.clear_colour[2], 1.f}};
        if (msaa_image) {
            colour.imageView = msaa_view;
            colour.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE; // only the resolved image is used after the pass
            colour.resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
            colour.resolveImageView = colour_view;
            colour.resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
        VkRenderingAttachmentInfo depth{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
        depth.imageView = depth_view;
        depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
        depth.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
        depth.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        depth.clearValue.depthStencil = {0.f, 0}; // reverse-Z: 0 is infinitely far
        // Park worlds (post-effect set 286, record_park_postfx): the post effects read the scene depth (f_depth_texture): kept when
        // single-sampled, resolved into park_depth_image when multisampled.
        const bool park_post = park_post_on(p);
        const bool ambient_occlusion = ao_on(p, park_post); // HOST: the Skater XL maps' AO reads the depth after the pass
        const bool depth_of_field = dof_on(p, park_post);   // HOST: so does the Graphics Overhaul's depth of field
        HalfPostPush rays{};
        const bool sun_rays = sun_rays_for(p, park_post, internal, rays); // HOST: and its sun rays
        // ==== weather ==== the wet ground reflects the previous frame's picture: this pass's picture and depth go into this slot's pair
        // after it (record_weather_history). Multisampled with nothing else wanting the resolved depth (the playtest's case): the
        // pass resolves its depth straight into the pair (no copy).
        const bool weather_sized = weather_prev_size.width == internal.width && weather_prev_size.height == internal.height;
        const bool weather_direct = msaa_image && !park_post && !ambient_occlusion && !depth_of_field && !sun_rays && !god_rays_now && weather_sized && weather_prev_depth[frame];
        const bool weather_ssr = !offscreen && weather_now.watery() && weather_prev_colour[frame] && p.map_view == MapView::lit && !(weather_parts_off() & 8u) &&
                                 (!msaa_image || park_depth_image || weather_direct);
        weather_depth_direct = weather_ssr && weather_direct;
        if (!park_post) park_prev_valid = false; // the blur matrices restart from a still camera when set 286 resumes
        if (park_post || ambient_occlusion || depth_of_field || sun_rays || god_rays_now || weather_ssr) {
            if (!msaa_image) depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            else if (weather_depth_direct) {
                // (the pair's depth was last read by the previous frame's fragments; its old contents are not kept)
                image_barrier(cb, weather_prev_depth[frame], VK_IMAGE_ASPECT_DEPTH_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                              VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                              VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                              VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
                depth.resolveMode = park_depth_resolve; // (MIN, as before: SAMPLE_ZERO shows thin things, the string lights, in the reflections)
                depth.resolveImageView = weather_prev_depth_view[frame];
                depth.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
            } else if (park_depth_image) {
                image_barrier(cb, park_depth_image, VK_IMAGE_ASPECT_DEPTH_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT,
                              VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT,
                              VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT,
                              VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
                depth.resolveMode = park_depth_resolve;
                depth.resolveImageView = park_depth_view;
                depth.resolveImageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL;
            }
        }
        if (paint_bloom) depth.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        VkRenderingInfo rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
        rendering.renderArea = {{0, 0}, internal};
        rendering.layerCount = 1;
        rendering.colorAttachmentCount = 1;
        rendering.pColorAttachments = &colour;
        rendering.pDepthAttachment = &depth;
        checkpoint(4);
        vkCmdBeginRendering(cb, &rendering);

        const VkViewport viewport{0.f, 0.f, static_cast<float>(internal.width), static_cast<float>(internal.height), 0.f, 1.f};
        const VkRect2D scissor{{0, 0}, internal};
        vkCmdSetViewport(cb, 0, 1, &viewport);
        vkCmdSetScissor(cb, 0, 1, &scissor);

        PushConstants push{};
        std::memcpy(push.view_projection, p.view_projection.data(), sizeof push.view_projection);
        push.camera_position[0] = p.camera_position.x;
        push.camera_position[1] = p.camera_position.y;
        push.camera_position[2] = p.camera_position.z;
        push.mode[0] = static_cast<std::uint32_t>(p.colour);
        push.mode[1] = static_cast<std::uint32_t>(p.wire);
        push.mode[2] = p.picked_triangle;
        push.mode[3] = static_cast<std::uint32_t>(p.filter);
        push.extra[0] = p.filter_value;
        const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT;
        const VkDeviceSize zero = 0;
        if (!p.backdrop.empty() && gizmo_pipeline && ui_set) {
            // ==== skater photo ==== the photo's background (TU3 82790158: Clear, then the background texture drawn white into the
            // crop rect, before the skater; research/CAS_SKATER_PHOTO.md 3): first in the scene pass, with the scene-compatible
            // SimpleDraw pipeline (texel x vertex colour, z test + z write, FE alpha blend). The host places the quad far behind
            // the skater, so the skater (blended hair included) draws over it.
            Buffer& bb = backdrop_vertices[frame];
            const VkDeviceSize need = p.backdrop.size_bytes();
            if (bb.size < need) {
                destroy(bb);
                bb = make_buffer(std::max<VkDeviceSize>(need, 4 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, bb.memory, 0, need, 0, &mapped), "vkMapMemory(backdrop)");
            std::memcpy(mapped, p.backdrop.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, bb.memory);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, gizmo_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &bb.buffer, &zero);
            struct { float view_projection[16]; std::uint32_t sampler_id, pad[3]; } bp{};
            std::memcpy(bp.view_projection, push.view_projection, sizeof bp.view_projection);
            vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof bp, &bp);
            vkCmdDraw(cb, static_cast<std::uint32_t>(p.backdrop.size()), 1, 0, 0);
        }
        if ((p.show_map || p.show_skater || p.show_board) && map_set && map_vertices.count) {
            PushConstants map_push = push;
            map_push.mode[0] = static_cast<std::uint32_t>(p.map_view);
            // reference cube mip bias log2(width / 640), from the width of the 16:9 frame at this height (internal.width at 16:9)
            map_push.extra[0] = (internal.height * 16u + 4u) / 9u;
            map_push.extra[1] = std::bit_cast<std::uint32_t>(p.exposure);
            map_push.extra[2] = std::bit_cast<std::uint32_t>(p.world_exposure * p.user_exposure); // HOST user exposure (x1 = retail)
            map_push.extra[3] = p.glass_response ? 1u : 0u;
            vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
            vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
            const std::uint32_t frame_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &frame_offset);
            // Opaque ranges, after binding map_opaque_pipeline (dynamic cull mode): each run with TU3's cull state, in index order.
            const auto draw_opaque = [&](const std::vector<CullRun>& runs, std::int32_t vertex_offset) {
                for (const CullRun& run : runs) {
                    vkCmdSetCullMode(cb, run.cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
                    vkCmdDrawIndexed(cb, run.count, 1, run.first, vertex_offset, 0);
                }
            };
            if (p.show_map) {
                checkpoint(5);
                // ==== performance mode ==== the depth pre-pass: the opaque, never-discarded clusters' depth first (in the same order and
                // cull modes as below), so the full shading runs once per visible pixel instead of once per surface behind it. In
                // Performance Mode this is the only pre-pass (the ==== optimize ==== one below waits for it to be off).
                if (depth_prepass_pipeline && host_performance_mode() && map_opaque_indices && (frame_cull || map_residency_on)) {
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, depth_prepass_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    const auto& ranges = map_opaque_visible.ranges;
                    const VkDeviceSize stride = sizeof(VkDrawIndexedIndirectCommand);
                    for (std::size_t r = 0; r < ranges.size();) {
                        if (!ranges[r].prepass) { ++r; continue; }
                        std::size_t end = r + 1;
                        while (end < ranges.size() && ranges[end].prepass && ranges[end].cull_back == ranges[r].cull_back) ++end;
                        vkCmdSetCullMode(cb, ranges[r].cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
                        if (multi_draw_indirect)
                            vkCmdDrawIndexedIndirect(cb, map_indirect[frame].buffer, r * stride, static_cast<std::uint32_t>(end - r), static_cast<std::uint32_t>(stride));
                        else
                            for (std::size_t k = r; k < end; ++k) vkCmdDrawIndexedIndirect(cb, map_indirect[frame].buffer, k * stride, 1, static_cast<std::uint32_t>(stride));
                        r = end;
                    }
                }
                if (map_fragment_pool && !map_fragments_main_only) vkCmdBeginQuery(cb, map_fragment_pool, frame, 0);
                // by_class (the world pass, not the depth pre-pass): ==== performance ==== the ranges without DrawCluster::full_class draw
                // with the set's lean pipeline (map_lean_pipeline), the others with the whole one, in the same order (research/
                // PERFORMANCE.md section 16); the whole one stays bound after it.
                // ==== performance ==== (research/PERFORMANCE.md section 17) alpha_equal: the pre-pass below writes the alpha pre-pass's
                // clusters' depth this frame (map_depth.frag, their runs marked with push mode.y bit 31), so the world pass draws their ranges (Range::alpha) with
                // depth EQUAL, no depth write and map.frag's alpha test off (push mode.y bit 31): only the fragments the pre-pass kept, the
                // front one of each pixel, are shaded. Needs the dynamic depth states (linked or map_dynamic_depth pipelines).
                const bool depth_prepass_drawn = depth_prepass_on && depth_prepass_pipeline && !host_performance_mode() && (frame_off & 262144u) == 0u &&
                                                 map_opaque_indices && p.map_view == MapView::lit;
                const bool alpha_equal = depth_prepass_drawn && alpha_prepass_frame && map_alpha_split && (frame_cull || map_residency_on) &&
                                         map_dynamic_depth_pipeline(map_opaque_pipeline) && (!map_lean_pipeline || map_dynamic_depth_pipeline(map_lean_pipeline));
                const auto draw_world_opaque = [&](bool by_class) {
                    if (map_opaque_indices && !frame_cull && !map_residency_on) draw_opaque(map_opaque_runs, 0);
                    else if (map_opaque_indices) {
                        // The visible ranges, in index order, one indirect call per run of one cull mode (or per range without
                        // multi-draw indirect).
                        const auto& ranges = map_opaque_visible.ranges;
                        const bool classes = by_class && map_opaque_split && map_lean_pipeline;
                        const bool equal = by_class && alpha_equal;
                        // the pre-pass (not by_class): the alpha pre-pass's runs marked (push mode.y bit 31) for map_depth.frag's alpha test
                        const bool mark = !by_class && alpha_equal;
                        bool marked = false;
                        const auto set_mark = [&](bool on) {
                            if (on == marked) return;
                            const std::uint32_t mode_y = map_push.mode[1] | (on ? 0x80000000u : 0u);
                            vkCmdPushConstants(cb, map_layout, stages, offsetof(PushConstants, mode) + sizeof(std::uint32_t), sizeof mode_y, &mode_y);
                            marked = on;
                        };
                        int bound = 1; // 0 the lean pipeline, 1 the whole one (bound by the caller)
                        bool depth_equal = false; // this run's depth state: EQUAL, no write, map.frag's alpha test off
                        const auto set_equal = [&](bool on) {
                            if (on == depth_equal) return;
                            vkCmdSetDepthCompareOp(cb, on ? VK_COMPARE_OP_EQUAL : VK_COMPARE_OP_GREATER_OR_EQUAL);
                            vkCmdSetDepthWriteEnable(cb, on ? VK_FALSE : VK_TRUE);
                            const std::uint32_t mode_y = map_push.mode[1] | (on ? 0x80000000u : 0u);
                            vkCmdPushConstants(cb, map_layout, stages, offsetof(PushConstants, mode) + sizeof(std::uint32_t), sizeof mode_y, &mode_y);
                            depth_equal = on;
                        };
                        // with `equal` the alpha pre-pass's ranges go after all the others (the pre-pass already holds every opaque
                        // depth, so the order no longer decides what is shaded): the depth compare changes to EQUAL once, at the end. Changed
                        // back and forth through the front-to-back order it cost DownTown 11 % (the GPU's coarse depth cull, presumably).
                        for (int phase = 0; phase < (equal ? 2 : 1); ++phase)
                        for (std::size_t r = 0; r < ranges.size();) {
                            if (equal && ranges[r].alpha != (phase == 1)) { ++r; continue; }
                            std::size_t end = r + 1;
                            while (end < ranges.size() && ranges[end].cull_back == ranges[r].cull_back && (!classes || ranges[end].full == ranges[r].full) &&
                                   (!(equal || mark) || ranges[end].alpha == ranges[r].alpha)) ++end;
                            if (classes && (ranges[r].full ? 1 : 0) != bound) {
                                bound = ranges[r].full ? 1 : 0;
                                bind_map_pipeline(cb, bound ? map_opaque_pipeline : map_lean_pipeline); // (its own depth states)
                                if (depth_equal) { depth_equal = false; set_equal(true); }
                            }
                            if (equal) set_equal(phase == 1);
                            if (mark) set_mark(ranges[r].alpha);
                            vkCmdSetCullMode(cb, ranges[r].cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
                            const VkDeviceSize stride = sizeof(VkDrawIndexedIndirectCommand);
                            if (multi_draw_indirect)
                                vkCmdDrawIndexedIndirect(cb, map_indirect[frame].buffer, r * stride, static_cast<std::uint32_t>(end - r), static_cast<std::uint32_t>(stride));
                            else
                                for (std::size_t k = r; k < end; ++k) vkCmdDrawIndexedIndirect(cb, map_indirect[frame].buffer, k * stride, 1, static_cast<std::uint32_t>(stride));
                            r = end;
                        }
                        set_equal(false);
                        set_mark(false);
                        if (bound == 0) bind_map_pipeline(cb, map_opaque_pipeline);
                    }
                };
                // ==== optimize ==== HOST: the depth pre-pass (map_depth.frag): the nearest plain-opaque depth first, so the world
                // pass below shades each pixel once. Same vertex shader, ranges and cull modes as the world pass. Not in Performance
                // Mode: its set's pre-pass (depth_only.frag, above) is in this slot and must not see the clusters that discard (nor
                // while this frame's set is still that one: frame_off's OFF_PROGRAMS bit, 262144, picks it).
                if (depth_prepass_drawn) {
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, depth_prepass_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    draw_world_opaque(false);
                }
                bind_map_pipeline(cb, map_opaque_pipeline);
                vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                if (map_fragment_pool && map_fragments_main_only) vkCmdBeginQuery(cb, map_fragment_pool, frame, 0);
                draw_world_opaque(true);
                const DynamicPropRanges pr = prop_ranges; // clamped to the uploaded count
                { // HOST diagnostic (SKATE3_DMO_DRAW_TRACE=1): the props' draw counts whenever they differ from the frame before
                    static const bool trace = [] { char* v = nullptr; std::size_t n = 0; const bool on = _dupenv_s(&v, &n, "SKATE3_DMO_DRAW_TRACE") == 0 && v && *v != '0'; std::free(v); return on; }();
                    static std::array<std::uint32_t, 7> last{~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
                    const std::array<std::uint32_t, 7> now{prop_vertices.buffer ? prop_vertices.count : 0u, prop_indices.buffer ? prop_indices.count : 0u, pr.ghost_first,
                                                           pr.highlight_first, pr.outline_first, pr.foreground_first, pr.foreground_stencil_first};
                    if (trace && now != last) {
                        std::printf("PROP_DRAW renderer frame %llu: %u vertices, %u indices; default [0, %u), ghost [%u, %u), highlight / outline / foreground / stencil from %u / %u / %u / %u\n",
                                    static_cast<unsigned long long>(checkpoint_frame), now[0], now[1], now[2], now[2], now[3], now[3], now[4], now[5], now[6]);
                        last = now;
                    }
                }
                if (map_fragment_pool) {
                    vkCmdEndQuery(cb, map_fragment_pool, frame);
                    map_fragments_written[frame] = true;
                    stats_pixels += static_cast<double>(internal.width) * internal.height;
                }
                checkpoint(6);
                if (prop_indices.count && prop_vertices.count) { // object dropper props, then the map buffers again
                    vkCmdBindVertexBuffers(cb, 0, 1, &prop_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                    // the default ranges unculled: map.frag drops the back faces of the materials TU3 culls (as for the blend pass)
                    vkCmdSetCullMode(cb, VK_CULL_MODE_NONE);
                    if (pr.ghost_first) vkCmdDrawIndexed(cb, pr.ghost_first, 1, 0, 0, 0); // the default range ends where `ghost` starts
                    // skate.Park `highlight` (rasterizer 830782DC) and 0x14D5E4F4 pass 1 (8307DDC4: the usual depth test, rasterizer
                    // 830782DC): both unculled, default shading (map.frag adds i_params[1] for the highlight vertices).
                    if (pr.foreground_first > pr.highlight_first) {
                        vkCmdSetCullMode(cb, VK_CULL_MODE_NONE);
                        vkCmdDrawIndexed(cb, pr.foreground_first - pr.highlight_first, 1, pr.highlight_first, 0, 0);
                    }
                    vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                }
                if (decor_indices.count && decor_vertices.count && !decor_scene_runs.empty()) { // ==== christmas ==== the decorations in view, unculled faces (two-sided cards)
                    vkCmdBindVertexBuffers(cb, 0, 1, &decor_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, decor_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                    vkCmdSetCullMode(cb, VK_CULL_MODE_NONE);
                    for (const auto& [first, count] : decor_scene_runs) vkCmdDrawIndexed(cb, count, 1, first, 0, 0);
                    vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                }
                // Camera-dependent stable far-to-near blended triangles (presentation approximation).
                checkpoint(7);
                if (map_blend_indices) {
                    vkCmdBindIndexBuffer(cb, sorted_blend[frame].buffer, 0, VK_INDEX_TYPE_UINT32);
                    const std::uint32_t plain = std::min(map_blend_additive_first, map_blend_drawn);
                    // ==== skate 2 programs ==== the blends that write depth first, with the set's SRC_ALPHA / INV_SRC_ALPHA pipeline
                    // that does (the DMO ghosts' pass 1: depth test and write, RGB write, as those effects' COLORWRITE RGB); without
                    // one they draw with the rest, as before
                    const std::uint32_t writers = dmo_ghost_blend_pipeline ? std::min(map_blend_depth_end, plain) : 0u;
                    if (writers) { bind_map_pipeline(cb, dmo_ghost_blend_pipeline); vkCmdDrawIndexed(cb, writers, 1, 0, 0, 0); }
                    bind_map_pipeline(cb, map_blend_pipeline);
                    if (plain > writers) vkCmdDrawIndexed(cb, plain - writers, 1, writers, 0, 0);
                    if (map_blend_drawn > plain) { // ==== glow cards ==== ONE / ONE, no depth write, unculled
                        // the map pipeline set's (compile_map_pipelines): never compiled here, in a frame. Without one the cards draw
                        // with the plain blend (still bound) rather than not at all.
                        if (map_blend_add_pipeline) bind_map_pipeline(cb, map_blend_add_pipeline);
                        vkCmdDrawIndexed(cb, map_blend_drawn - plain, 1, plain, 0, 0);
                    }
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                }
                // ==== DMO ghost ==== open-world DMOs fading with distance (`ghost` 0xEFCD14BE, DynamicPropRanges [ghost_first,
                // highlight_first); 0x827C1188, research/park_editor/remaining.md 6.2.5): a two-pass technique, so 0x827FAF50 draws it
                // after every single-pass key (the world): pass 0 depth only, then pass 1 blended with the usual depth test (pc.mode.w = 1:
                // map.frag's alpha test of 8307DE9C). INFERRED: the order against the `foreground` items' passes (TU3 interleaves the
                // multi-pass keys' pass 0s, then their pass 1s, by sort key); the port draws the ghosts' two passes first.
                checkpoint(8);
                if (prop_indices.count && prop_vertices.count && pr.highlight_first > pr.ghost_first && dmo_ghost_depth_pipeline && dmo_ghost_blend_pipeline) {
                    const std::uint32_t n = pr.highlight_first - pr.ghost_first;
                    vkCmdBindVertexBuffers(cb, 0, 1, &prop_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                    PushConstants ghost_push = map_push;
                    ghost_push.mode[3] = 0u;
                    bind_map_pipeline(cb, dmo_ghost_depth_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof ghost_push, &ghost_push);
                    vkCmdDrawIndexed(cb, n, 1, pr.ghost_first, 0, 0);
                    ghost_push.mode[3] = 1u;
                    bind_map_pipeline(cb, dmo_ghost_blend_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof ghost_push, &ghost_push);
                    vkCmdDrawIndexed(cb, n, 1, pr.ghost_first, 0, 0);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                }
                // skate.Park `foreground` (item states 3 / 4, techniques 0xDE8E9032 / 0x1202B885; both ranges): pass 0 depth ALWAYS with
                // depth write (8307DDB0 / 8307DDB8), pass 1 the usual LESSEQUAL test with write (8307DDB4 / 8307DDBC), the effect's
                // rasterizer (map.frag drops the culled materials' back faces), opaque. INFERRED: the order relative to the world (TU3's
                // technique keeps the entity's sort layer, 827A5A78; research/park_editor/remaining.md 6.2.2); the port draws it after.
                checkpoint(9);
                if (prop_indices.count && prop_vertices.count && prop_indices.count > pr.foreground_first && park_foreground_pipeline) {
                    const std::uint32_t n = prop_indices.count - pr.foreground_first;
                    vkCmdBindVertexBuffers(cb, 0, 1, &prop_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                    bind_map_pipeline(cb, park_foreground_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    vkCmdDrawIndexed(cb, n, 1, pr.foreground_first, 0, 0);
                    bind_map_pipeline(cb, map_opaque_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    vkCmdSetCullMode(cb, VK_CULL_MODE_NONE);
                    vkCmdDrawIndexed(cb, n, 1, pr.foreground_first, 0, 0);
                    vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                }
            }
            // The actor / board ranges (the skater model's materials: character programs) use the character variant's pipelines.
            checkpoint(10);
            if (p.show_skater && !p.board_stream_includes_actor) {
                std::memcpy(map_push.view_projection, p.skater_view_projection.data(), sizeof map_push.view_projection);
                bind_map_pipeline(cb, char_opaque_pipeline);
                vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                if (actor_opaque_indices) draw_opaque(actor_opaque_runs, 0);
                if (actor_blend_indices) {
                    const std::uint32_t depth_n = char_blend_depth_pipeline ? actor_blend_depth_indices : 0u; // cac_alpha first, with depth write
                    if (depth_n) {
                        bind_map_pipeline(cb, char_blend_depth_pipeline);
                        vkCmdDrawIndexed(cb, depth_n, 1, actor_blend_first, 0, 0);
                    }
                    bind_map_pipeline(cb, char_blend_pipeline);
                    if (actor_blend_indices > depth_n) vkCmdDrawIndexed(cb, actor_blend_indices - depth_n, 1, actor_blend_first + depth_n, 0, 0);
                }
                if(actor_hair_indices) {
                    hair_passes(cb,map_push,stages,[&](){vkCmdDrawIndexed(cb,actor_hair_indices,1,actor_hair_first,0,0);});
                }
            }
            checkpoint(11);
            if (p.show_board) {
                if (dynamic_board) vkCmdBindVertexBuffers(cb, 0, 1, &board_vertices[frame].buffer, &zero);
                std::memcpy(map_push.view_projection, p.board_view_projection.data(), sizeof map_push.view_projection);
                bind_map_pipeline(cb, char_opaque_pipeline);
                vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                // The stream's ranges without the living-world instances left out this frame (actor_excluded_scene).
                const auto stream = [&](std::uint32_t count, std::uint32_t first) {
                    for_each_unexcluded(first, count, actor_excluded_scene, [&](std::uint32_t f, std::uint32_t n) { vkCmdDrawIndexed(cb, n, 1, f, board_base, 0); });
                };
                const auto stream_runs = [&](const std::vector<CullRun>& runs) {
                    for (const CullRun& run : runs) {
                        vkCmdSetCullMode(cb, run.cull_back ? VK_CULL_MODE_BACK_BIT : VK_CULL_MODE_NONE);
                        stream(run.count, run.first);
                    }
                };
                if (board_opaque_indices && p.board_ranges) stream_runs(board_opaque_runs);
                if (board_blend_indices && p.board_ranges) {
                    bind_map_pipeline(cb, char_blend_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    stream(board_blend_indices, board_blend_first);
                }
                if (p.board_stream_includes_actor && p.actor_ranges && !p.board_vertices.empty()) {
                    bind_map_pipeline(cb, char_opaque_pipeline);
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof map_push, &map_push);
                    if (actor_opaque_indices) stream_runs(actor_opaque_runs);
                    if (actor_blend_indices) {
                        const std::uint32_t depth_n = char_blend_depth_pipeline ? actor_blend_depth_indices : 0u; // cac_alpha first, with depth write
                        if (depth_n) {
                            bind_map_pipeline(cb, char_blend_depth_pipeline);
                            stream(depth_n, actor_blend_first);
                        }
                        bind_map_pipeline(cb, char_blend_pipeline);
                        if (actor_blend_indices > depth_n) stream(actor_blend_indices - depth_n, actor_blend_first + depth_n);
                    }
                    if(actor_hair_indices) {
                        hair_passes(cb,map_push,stages,[&](){stream(actor_hair_indices, actor_hair_first);});
                    }
                }
            }
        }
        record_weather_draws(cb); // ==== weather ==== the bolt and the falling rain / snow, over the world and the characters
        checkpoint(12);
        if (p.show_collision && collision.count) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, collision_pipeline);
            vkCmdPushConstants(cb, layout, stages, 0, sizeof push, &push);
            vkCmdBindVertexBuffers(cb, 0, 1, &collision.buffer, &zero);
            vkCmdDraw(cb, collision.count, 1, 0, 0);
        }
        // Debug lines for this frame: the frame's fence was waited above, so its buffer is free.
        const std::size_t debug_vertices = p.debug_tested.size() + p.debug_on_top.size();
        if (debug_vertices) {
            Buffer& db = debug_lines[frame];
            const VkDeviceSize need = debug_vertices * sizeof(LineVertex);
            if (db.size < need) {
                if (debug_mapped[frame]) vkUnmapMemory(device, db.memory);
                destroy(db);
                db = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
                check(vkMapMemory(device, db.memory, 0, VK_WHOLE_SIZE, 0, &debug_mapped[frame]), "vkMapMemory(debug lines)");
            }
            auto* out = static_cast<LineVertex*>(debug_mapped[frame]);
            std::copy(p.debug_tested.begin(), p.debug_tested.end(), out);
            std::copy(p.debug_on_top.begin(), p.debug_on_top.end(), out + p.debug_tested.size());
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, lines_pipeline);
            vkCmdPushConstants(cb, layout, stages, 0, sizeof push, &push);
            vkCmdBindVertexBuffers(cb, 0, 1, &db.buffer, &zero);
            if (!p.debug_tested.empty()) {
                vkCmdSetDepthTestEnable(cb, VK_TRUE);
                vkCmdDraw(cb, static_cast<std::uint32_t>(p.debug_tested.size()), 1, 0, 0);
            }
        }
        if (p.show_gizmos && lines.count) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, lines_pipeline);
            vkCmdPushConstants(cb, layout, stages, 0, sizeof push, &push);
            vkCmdSetDepthTestEnable(cb, p.gizmos_on_top ? VK_FALSE : VK_TRUE);
            vkCmdBindVertexBuffers(cb, 0, 1, &lines.buffer, &zero);
            vkCmdDraw(cb, lines.count, 1, 0, 0);
        }
        if (!p.debug_on_top.empty()) {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, lines_pipeline);
            vkCmdPushConstants(cb, layout, stages, 0, sizeof push, &push);
            vkCmdSetDepthTestEnable(cb, VK_FALSE);
            vkCmdBindVertexBuffers(cb, 0, 1, &debug_lines[frame].buffer, &zero);
            vkCmdDraw(cb, static_cast<std::uint32_t>(p.debug_on_top.size()), 1,
                      static_cast<std::uint32_t>(p.debug_tested.size()), 0);
        }
        checkpoint(13);
        if (!p.ribbons.empty() && ribbon_blend && ribbon_add && ui_set) { // visual-indicator ribbons after the world
            // (uploaded before the scene pass, with the skate.Park ribbons' stencil-128 mark)
            Buffer& rb = ribbon_vertices[frame];
            const std::size_t texture_count = ui_textures.size() - 1;
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &rb.buffer, &zero);
            bool spline_sets_bound = false;
            for (const RibbonBatch& batch : p.ribbon_batches) {
                if (!drawable(batch)) continue;
                // texture 0xFFFFFFFF = ui_textures[0] (white): the shader samples images[texture + 1] (the skate.Park axis gizmo)
                if (batch.vertex_count && p.ribbons[batch.first_vertex].texture >= texture_count && p.ribbons[batch.first_vertex].texture != 0xFFFFFFFFu) continue;
                RibbonPush rp{};
                std::memcpy(rp.view_projection, push.view_projection, sizeof rp.view_projection);
                std::memcpy(rp.tint, ribbon_tint, sizeof rp.tint);
                rp.sampler_id = batch.wrapped ? 1u : 0u;
                if (batch.program == RibbonProgram::particle) { // retail particles (TU3 0x82799418, before the VI ribbons)
                    if (!particle_pipeline) continue;
                    if (spline_sets_bound) {
                        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
                        spline_sets_bound = false;
                    }
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, particle_pipeline);
                    vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                    vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
                    continue;
                }
                if (batch.program != RibbonProgram::indicator) {
                    // skate.Park location ribbons (0x827AFBE8, pass 0 of the technique 0x827AEF08 chose): the batches arrive in TU3's
                    // order (every ribbon's darken-family pass, then every ribbon's default-family pass: 0x827AFC80's two loops).
                    if (!spline_ribbons) continue;
                    if (!spline_sets_bound) {
                        const VkDescriptorSet sets[2] = {ui_set, blur_sets[1]}; // the mark, SHADER_READ_ONLY since the pass above
                        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_layout, 0, 2, sets, 0, nullptr);
                        spline_sets_bound = true;
                    }
                    const bool fg = batch.depth_stencil == RibbonDepthStencil::foreground;
                    const int program = batch.program == RibbonProgram::spline_darken ? 1 : 0;
                    rp.program = static_cast<std::uint32_t>(batch.program);
                    rp.mask = batch.depth_stencil == RibbonDepthStencil::mask_stencil ? 1u : 0u;
                    if (spline_vs(batch)) { // spline_defaultVS: the Spline's stream as one triangle strip (0x827B2200)
                        vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_vs_pipelines[program][fg ? 1 : 0]);
                        // sets 0 / 1 as bound above (the same set layouts and push range: compatible); set 2 the frame's blocks
                        vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_vs_layout, 2, 1, &spline_block_sets[frame], 0, nullptr);
                        rp.pad = batch.spline_block * 4u + batch.strip;
                        vkCmdPushConstants(cb, ribbon_spline_vs_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                        vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
                        rp.pad = 0;
                        continue;
                    }
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_pipelines[program][fg ? 1 : 0]);
                    vkCmdPushConstants(cb, ribbon_spline_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                    vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
                    continue;
                }
                if (spline_sets_bound) { // back to the follow-trail layout
                    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
                    spline_sets_bound = false;
                }
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, batch.additive ? ribbon_add : ribbon_blend);
                vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof rp, &rp);
                vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
            }
            if (!neon_tubes.empty() && spline_ribbons) {
                // HOST Neon Indicators: the tubes after every ribbon pass (TU3's darken, then default glow strips), so each tube sits in
                // its own glow; depth tested and written (one arrow's crossing parts hide each other).
                if (!spline_sets_bound) {
                    const VkDescriptorSet sets[2] = {ui_set, blur_sets[1]};
                    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_layout, 0, 2, sets, 0, nullptr);
                    spline_sets_bound = true;
                }
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_tube_pipeline);
                vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_spline_vs_layout, 2, 1, &spline_block_sets[frame], 0, nullptr);
                RibbonPush tube{};
                std::memcpy(tube.view_projection, push.view_projection, sizeof tube.view_projection);
                std::memcpy(tube.tint, ribbon_tint, sizeof tube.tint);
                tube.sampler_id = 1u; // u runs along the ribbon (repeat), as its strips sample it
                tube.program = 0u; // the tubes (ribbon_tube.vert / .frag: 0 the tube, 1 its bloom)
                for (const auto& [block, vertices] : neon_tubes) {
                    tube.pad = block * 4u;
                    vkCmdPushConstants(cb, ribbon_spline_vs_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof tube, &tube);
                    vkCmdDraw(cb, vertices, 1, 0, 0);
                }
                // then their bloom (Light Bloom 0: none), added over the tubes and their glow strips
                if (ribbon_tube_bloom_pipeline && host_lighting().light_bloom > 0.f) {
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_tube_bloom_pipeline);
                    tube.program = 1u;
                    for (const auto& [block, vertices] : neon_tubes) {
                        tube.pad = block * 4u;
                        vkCmdPushConstants(cb, ribbon_spline_vs_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof tube, &tube);
                        vkCmdDraw(cb, vertices, 1, 0, 0);
                    }
                }
            }
            if (spline_sets_bound) vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
        }
        if (neon_path_count && neon_path_pipeline && neon_path_layout && ui_set) {
            // HOST neon paths (the follow trail, the follow endpoint arrow, objective splines, a skater's trail): after the ribbons (their
            // glow strips glow round them), then their bloom (Light Bloom 0: none)
            struct NeonPush { float view_projection[16]; std::uint32_t sampler_id, program, mask, pad; float tint[4]; float camera[4]; } np{};
            std::memcpy(np.view_projection, push.view_projection, sizeof np.view_projection);
            std::memcpy(np.tint, ribbon_tint, sizeof np.tint);
            np.sampler_id = 1u; // u runs along the path (repeat), as the trail's strip samples it
            np.camera[0] = p.camera_position.x; np.camera[1] = p.camera_position.y; np.camera[2] = p.camera_position.z;
            np.camera[3] = std::clamp(host_lighting().light_bloom, 0.f, 2.f);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, neon_path_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &neon_path_vertices[frame].buffer, &zero);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, neon_path_pipeline);
            vkCmdPushConstants(cb, neon_path_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof np, &np);
            vkCmdDraw(cb, neon_path_count, 1, 0, 0);
            if (neon_path_bloom_pipeline && np.camera[3] > 0.f) {
                np.program = 1u;
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, neon_path_bloom_pipeline);
                vkCmdPushConstants(cb, neon_path_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof np, &np);
                vkCmdDraw(cb, neon_path_count, 1, 0, 0);
            }
        }
        checkpoint(14);
        if (!p.park_gizmo.empty() && gizmo_pipeline && ui_set) {
            // The skate.Park axis gizmo (TU3 0x8277F838): RenderMan's frame 0x827FF7D0 draws it into the scene render target after
            // SceneRenderView::Render (the whole sorted list, VI splines included), before RenderTarget::End and the post effects
            // (827F53B0: bloom, edge pass, uber, FE blur): "PostFX::End" (827EDDB8) is the scene target's Begin + clear (RECOVERED,
            // research/park_editor/remaining.md 6.4). SimpleDraw quads, z test and z write, alpha blend, no culling.
            Buffer& gb = gizmo_vertices[frame];
            const VkDeviceSize need = p.park_gizmo.size_bytes();
            if (gb.size < need) {
                destroy(gb);
                gb = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, gb.memory, 0, need, 0, &mapped), "vkMapMemory(gizmo)");
            std::memcpy(mapped, p.park_gizmo.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, gb.memory);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, gizmo_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &gb.buffer, &zero);
            struct { float view_projection[16]; std::uint32_t sampler_id, pad[3]; } gp{};
            std::memcpy(gp.view_projection, push.view_projection, sizeof gp.view_projection);
            vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof gp, &gp);
            vkCmdDraw(cb, static_cast<std::uint32_t>(p.park_gizmo.size()), 1, 0, 0);
        }
        if (!p.scene_overlay.empty() && overlay_pipeline && ui_set) { // ==== replay-camera-menu ==== the tint quad 0x827FE770
            Buffer& ob = overlay_vertices[frame];
            const VkDeviceSize need = p.scene_overlay.size_bytes();
            if (ob.size < need) {
                destroy(ob);
                ob = make_buffer(std::max<VkDeviceSize>(need, 4 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, ob.memory, 0, need, 0, &mapped), "vkMapMemory(overlay)");
            std::memcpy(mapped, p.scene_overlay.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, ob.memory);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, overlay_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &ob.buffer, &zero);
            struct { float view_projection[16]; std::uint32_t sampler_id, pad[3]; } op{};
            for (int i = 0; i < 4; ++i) op.view_projection[i * 5] = 1.f; // identity: the vertices are clip-space
            vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof op, &op);
            vkCmdDraw(cb, static_cast<std::uint32_t>(p.scene_overlay.size()), 1, 0, 0);
        }
        checkpoint(15);
        if (!p.park_labels.empty() && label_pipeline && ui_set &&
            p.park_labels.front().texture < ui_textures.size() - 1) {
            // The skate.Park ribbon labels: 0x8277F838 draws them (0x82869488) after the gizmo, inside the same gate, into the scene
            // target (RECOVERED, research/park_editor/remaining.md 6.3.2): cFont glyph quads at the label's depth, z test + z write,
            // alpha blend, no culling (font technique 0x77D60133).
            Buffer& lb = label_vertices[frame];
            const VkDeviceSize need = p.park_labels.size_bytes();
            if (lb.size < need) {
                destroy(lb);
                lb = make_buffer(std::max<VkDeviceSize>(need * 2, 64 * 1024), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
            }
            void* mapped = nullptr;
            check(vkMapMemory(device, lb.memory, 0, need, 0, &mapped), "vkMapMemory(labels)");
            std::memcpy(mapped, p.park_labels.data(), static_cast<std::size_t>(need));
            vkUnmapMemory(device, lb.memory);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, label_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ribbon_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdBindVertexBuffers(cb, 0, 1, &lb.buffer, &zero);
            struct { float view_projection[16]; std::uint32_t sampler_id; float aspect; std::uint32_t pad[2]; } lp{};
            std::memcpy(lp.view_projection, push.view_projection, sizeof lp.view_projection);
            lp.sampler_id = 0; // clamp
            lp.aspect = static_cast<float>(internal.width) / static_cast<float>(internal.height);
            vkCmdPushConstants(cb, ribbon_layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof lp, &lp);
            vkCmdDraw(cb, static_cast<std::uint32_t>(p.park_labels.size()), 1, 0, 0);
        }
        vkCmdEndRendering(cb); // scene (resolved into colour_image when multisampled)
        if (weather_ssr) record_weather_history(cb, internal, p); // ==== weather ====
        else if (!offscreen) weather_history_valid[frame] = false; // (this slot's pair not written: the next frame reflects nothing)
        if (paint_bloom) record_paint_emission(cb,p,internal);
        checkpoint(16);
        if (ambient_occlusion) record_ambient_occlusion(cb, p, internal);
        if (god_rays_now)
            record_half_post(cb, p, internal, ambient_occlusion, lamp_rays_now ? lamp_ray_pipeline : god_ray_pipeline,
                             lamp_rays_now ? lamp_ray_composite_pipeline : god_ray_composite_pipeline, god_ray_push);
        if (sun_rays) record_half_post(cb, p, internal, ambient_occlusion, rays_pipeline, rays_composite_pipeline, rays);
        if (depth_of_field) record_depth_of_field(cb, p, internal, ambient_occlusion); // (SKATE3_GPU_PASSES 16-17 with the AO)
        // The stencil-128 silhouettes (HOST: a colour mark in blur_images[1], free until the FE blur; bloom does not touch it) of the
        // items in technique 0x14D5E4F4 `selectededges` (states 2 / 5) and 0x1202B885 (state 4), read by
        // postfx_edgedetectstencilPS (PostFX 0x827F7928, active effect 0x200 = RenderMan+0xDDF) and by the masked FE blur
        // (`hBlurMasked`, PostFX 0x827F7270 with +0xCDE = RenderMan+0xDDE). The edge pass adds its colour to the resolved scene; TU3
        // runs it before its uber pass (827F50B0), the port before bloom.
        const ScreenBlur& fe_blur = p.park_items.blur.enabled ? p.park_items.blur : p.screen_blur;
        const bool fe_blur_on = fe_blur.enabled && (fe_blur.radius[0] >= 0.01f || fe_blur.radius[1] >= 0.01f || fe_blur.noise);
        const bool masked_blur = fe_blur_on && fe_blur.masked && masked_blur_pipeline;
        const bool park_props = p.show_map && prop_indices.count && prop_vertices.count && map_set && park_mask_pipeline;
        // The foreground location ribbons' stencil 128 (8307DDB8) is in the mark too: TU3's edge pass outlines a held marker's ribbon in
        // RenderMan+0xE00, which 0x827AEF08 sets for `foreground_noblur` ribbons (selection[3] red, else selection[0]).
        const bool edge_pass = p.park_items.outline && park_edge_pipeline &&
                               ((park_props && prop_ranges.foreground_first > prop_ranges.outline_first) || foreground_ribbons);
        { // HOST diagnostic: the post effects this frame runs, logged when they change (POST_EFFECTS)
            const std::uint32_t post = (fe_blur_on ? 1u : 0u) | (masked_blur ? 2u : 0u) | (edge_pass ? 4u : 0u) | (park_post ? 8u : 0u) |
                                       (p.bloom.enabled ? 16u : 0u) | (p.bloom.native_output ? 32u : 0u) | (p.lens.enabled ? 64u : 0u) |
                                       (paint_bloom ? 128u : 0u) | (ambient_occlusion ? 256u : 0u) | (p.bloom.colour_grade ? 512u : 0u);
            if (post != post_effects_logged) {
                post_effects_logged = post;
                std::cout << "POST_EFFECTS fe_blur " << (post & 1u) << " masked " << ((post >> 1) & 1u) << " edge " << ((post >> 2) & 1u)
                          << " park " << ((post >> 3) & 1u) << " bloom " << ((post >> 4) & 1u) << " native " << ((post >> 5) & 1u)
                          << " lens " << ((post >> 6) & 1u) << " paint_bloom " << ((post >> 7) & 1u) << " ao " << ((post >> 8) & 1u)
                          << " grade " << ((post >> 9) & 1u) << " blur_radius " << fe_blur.radius[0] << ',' << fe_blur.radius[1] << '\n';
            }
        }
        if (edge_pass || masked_blur || park_post) {
            image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo mark{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            mark.imageView = blur_views[1];
            mark.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            mark.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR; // the stencil clear: 0
            mark.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            if (park_post) {
                // Set 286 reads the stencil (postfx_visualfxPS / postfx_uberPS): the scene depth goes read-only (sampled, and the
                // depth test of the characters' stencil-255 mark), then the characters (8307DDAC) before the items (whose
                // 0x14D5E4F4 / 0x1202B885 pass 0 TU3 draws after every single-pass key, depth ALWAYS: they win).
                const VkImage scene_depth = msaa_image ? park_depth_image : depth_image;
                image_barrier(cb, scene_depth, VK_IMAGE_ASPECT_DEPTH_BIT,
                              VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                              VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
                              VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT,
                              VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                              VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL);
                if (park_char_mark_pipeline && (p.show_skater || p.show_board) && map_set && map_vertices.count) {
                    VkRenderingAttachmentInfo scene_depth_ro{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
                    scene_depth_ro.imageView = msaa_image ? park_depth_view : depth_view;
                    scene_depth_ro.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;
                    scene_depth_ro.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                    scene_depth_ro.storeOp = VK_ATTACHMENT_STORE_OP_NONE;
                    VkRenderingInfo chars{VK_STRUCTURE_TYPE_RENDERING_INFO};
                    chars.renderArea = {{0, 0}, internal};
                    chars.layerCount = 1;
                    chars.colorAttachmentCount = 1;
                    chars.pColorAttachments = &mark;
                    chars.pDepthAttachment = &scene_depth_ro;
                    vkCmdBeginRendering(cb, &chars);
                    vkCmdSetViewport(cb, 0, 1, &viewport);
                    vkCmdSetScissor(cb, 0, 1, &scissor);
                    vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_char_mark_pipeline);
                    const std::uint32_t char_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
                    vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &char_offset);
                    vkCmdBindVertexBuffers(cb, 0, 1, &map_vertices.buffer, &zero);
                    vkCmdBindIndexBuffer(cb, map_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                    PushConstants char_push = push;
                    const auto ranges = [&](std::int32_t base, bool board) { // the scene pass's skater / board draws
                        // The stream (base != 0) without this frame's left-out living-world instances, as the scene pass.
                        const std::span<const IndexRun> excluded = base ? std::span<const IndexRun>(actor_excluded_scene) : std::span<const IndexRun>{};
                        const auto draw = [&](std::uint32_t count, std::uint32_t first) {
                            for_each_unexcluded(first, count, excluded, [&](std::uint32_t f, std::uint32_t n) { vkCmdDrawIndexed(cb, n, 1, f, base, 0); });
                        };
                        for (const CullRun& run : board ? board_opaque_runs : actor_opaque_runs) draw(run.count, run.first);
                        if (board ? board_blend_indices : actor_blend_indices)
                            draw(board ? board_blend_indices : actor_blend_indices, board ? board_blend_first : actor_blend_first);
                        if (!board && actor_hair_indices) draw(actor_hair_indices, actor_hair_first);
                    };
                    if (p.show_skater && !p.board_stream_includes_actor) {
                        std::memcpy(char_push.view_projection, p.skater_view_projection.data(), sizeof char_push.view_projection);
                        vkCmdPushConstants(cb, map_layout, stages, 0, sizeof char_push, &char_push);
                        ranges(0, false);
                    }
                    if (p.show_board) {
                        if (dynamic_board) vkCmdBindVertexBuffers(cb, 0, 1, &board_vertices[frame].buffer, &zero);
                        std::memcpy(char_push.view_projection, p.board_view_projection.data(), sizeof char_push.view_projection);
                        vkCmdPushConstants(cb, map_layout, stages, 0, sizeof char_push, &char_push);
                        if (p.board_ranges) ranges(board_base, true); // material_character `default_skateboard` (I: the character effects)
                        if (p.board_stream_includes_actor && p.actor_ranges && !p.board_vertices.empty()) ranges(board_base, false);
                    }
                    vkCmdEndRendering(cb);
                    mark.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
                }
            }
            VkRenderingInfo mark_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            mark_rendering.renderArea = {{0, 0}, internal};
            mark_rendering.layerCount = 1;
            mark_rendering.colorAttachmentCount = 1;
            mark_rendering.pColorAttachments = &mark;
            vkCmdBeginRendering(cb, &mark_rendering);
            if (park_props) {
                vkCmdSetViewport(cb, 0, 1, &viewport);
                vkCmdSetScissor(cb, 0, 1, &scissor);
                const std::uint32_t mark_offset = static_cast<std::uint32_t>(frame * shadow_uniform_stride);
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_mask_pipeline);
                vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, map_layout, 0, 2, map_bind_sets().data(), 1, &mark_offset);
                vkCmdBindVertexBuffers(cb, 0, 1, &prop_vertices.buffer, &zero);
                vkCmdBindIndexBuffer(cb, prop_indices.buffer, 0, VK_INDEX_TYPE_UINT32);
                PushConstants mark_push = push;
                mark_push.mode[0] = 0; // 0x14D5E4F4: unculled (830782DC)
                vkCmdPushConstants(cb, map_layout, stages, 0, sizeof mark_push, &mark_push);
                if (prop_ranges.foreground_first > prop_ranges.outline_first)
                    vkCmdDrawIndexed(cb, prop_ranges.foreground_first - prop_ranges.outline_first, 1, prop_ranges.outline_first, 0, 0);
                if (prop_indices.count > prop_ranges.foreground_stencil_first) {
                    mark_push.mode[0] = 1; // 0x1202B885: the effect's rasterizer
                    vkCmdPushConstants(cb, map_layout, stages, 0, sizeof mark_push, &mark_push);
                    vkCmdDrawIndexed(cb, prop_indices.count - prop_ranges.foreground_stencil_first, 1, prop_ranges.foreground_stencil_first, 0, 0);
                }
            }
            if (foreground_ribbons) { // the VI ribbons (0x827AFC80) come after the scene view: their 128 over the characters' 255
                vkCmdSetViewport(cb, 0, 1, &viewport);
                vkCmdSetScissor(cb, 0, 1, &scissor);
                draw_ribbon_marks(cb);
            }
            vkCmdEndRendering(cb);
            image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        }
        if (edge_pass && !park_post) { // set 286: record_park_postfx draws it on the offscreen target (827F7928's +0xEC)
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo scene{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            scene.imageView = colour_view;
            scene.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            scene.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            scene.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo edge_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            edge_rendering.renderArea = {{0, 0}, internal};
            edge_rendering.layerCount = 1;
            edge_rendering.colorAttachmentCount = 1;
            edge_rendering.pColorAttachments = &scene;
            vkCmdBeginRendering(cb, &edge_rendering);
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, park_edge_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, blur_layout, 0, 1, &blur_sets[1], 0, nullptr); // the mark
            // f_EdgeOffset = (w / width, w / height): w target pixels at 720 lines; HOST: scaled with the internal height so the
            // outline keeps its on-screen width at other resolutions (the console target is 1280 x 720).
            const float edge = std::max(1.f, std::round(p.park_items.edge_pixels * static_cast<float>(internal.height) / 720.f));
            const auto& oc = p.park_items.outline_colour;
            const float edge_push[8] = {edge, edge, 0.f, 0.f, oc[0], oc[1], oc[2], oc[3]};
            vkCmdPushConstants(cb, blur_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof edge_push, edge_push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        }
        checkpoint(17);
        if (p.scene_meter && !offscreen_swapped && p.map_view == MapView::lit) record_scene_meter(cb); // ==== skate 2 exposure ==== (not a photo's picture)
        if (park_post) { // set 286 (park worlds): bloom, effect 0x100, effect 8, the edge pass, the full uber
            record_bloom(cb, p, false);
            record_park_postfx(cb, p, edge_pass);
        } else if((p.bloom.enabled||p.bloom.native_output)&&p.map_view==MapView::lit)record_bloom(cb,p);
        checkpoint(21); // (the post effects' own marks, numbered after 20: GPU_PASSES orders the marks by time)
        if (paint_bloom) record_paint_bloom(cb);
        if (!offscreen) record_video_screen(cb); // ==== video screen ==== after the post effects, before the lens / replay looks and the UI
        checkpoint(22);
        if (p.lens.enabled && fisheye_pipeline && fisheye_scene_written && !vignette_textures.empty()) {
            // TU3's fisheye final pass (PostFX sub_827EE180, postfx_basictex_fisheyePS): the scene is copied and drawn back warped
            // with the lens vignette, after the post effects and before the FE blur / UI (research/PARTY_PLAY.md section 13).
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkImageCopy lens_copy{};
            lens_copy.srcSubresource = lens_copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            lens_copy.extent = {internal.width, internal.height, 1};
            vkCmdCopyImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, blur_images[0], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &lens_copy);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo lens_attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            lens_attachment.imageView = colour_view;
            lens_attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            lens_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            lens_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo lens_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            lens_rendering.renderArea = {{0, 0}, internal};
            lens_rendering.layerCount = 1;
            lens_rendering.colorAttachmentCount = 1;
            lens_rendering.pColorAttachments = &lens_attachment;
            vkCmdBeginRendering(cb, &lens_rendering);
            const VkViewport lens_viewport{0.f, 0.f, static_cast<float>(internal.width), static_cast<float>(internal.height), 0.f, 1.f};
            const VkRect2D lens_scissor{{0, 0}, internal};
            vkCmdSetViewport(cb, 0, 1, &lens_viewport);
            vkCmdSetScissor(cb, 0, 1, &lens_scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, fisheye_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, fisheye_layout, 0, 1, &fisheye_set, 0, nullptr);
            float lens_push[12];
            for (int i = 0; i < 4; ++i) { lens_push[i] = p.lens.vignette_uv_offset[i]; lens_push[4 + i] = p.lens.warp[i]; lens_push[8 + i] = p.lens.tint[i]; }
            vkCmdPushConstants(cb, fisheye_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof lens_push, lens_push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        }
        checkpoint(23);
        if (p.replay_fx.enabled && replay_fx_pipeline && replay_fx_scene_written) {
            // ==== replay studio ==== (HOST) the Replay Editor's look: the frame copied and drawn back through replay_fx.frag, after the
            // post effects and the lens, before the FE blur / UI (so the editor's panels are not touched by it)
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkImageCopy fx_copy{};
            fx_copy.srcSubresource = fx_copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            fx_copy.extent = {internal.width, internal.height, 1};
            vkCmdCopyImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, blur_images[0], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &fx_copy);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo fx_attachment{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            fx_attachment.imageView = colour_view;
            fx_attachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            fx_attachment.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            fx_attachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo fx_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            fx_rendering.renderArea = {{0, 0}, internal};
            fx_rendering.layerCount = 1;
            fx_rendering.colorAttachmentCount = 1;
            fx_rendering.pColorAttachments = &fx_attachment;
            vkCmdBeginRendering(cb, &fx_rendering);
            const VkViewport fx_viewport{0.f, 0.f, static_cast<float>(internal.width), static_cast<float>(internal.height), 0.f, 1.f};
            const VkRect2D fx_scissor{{0, 0}, internal};
            vkCmdSetViewport(cb, 0, 1, &fx_viewport);
            vkCmdSetScissor(cb, 0, 1, &fx_scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, replay_fx_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, replay_fx_layout, 0, 1, &replay_fx_set, 0, nullptr);
            const auto& fx = p.replay_fx;
            const float fx_push[20] = {
                fx.exposure, fx.contrast, fx.saturation, fx.sharpen,
                fx.temperature, fx.tint, static_cast<float>(internal.width) / static_cast<float>(std::max(1u, internal.height)), fx.frame_aspect,
                fx.fisheye, fx.chromatic, fx.vignette, fx.scanlines,
                fx.grain, fx.time, static_cast<float>(internal.height), fx.lens_tan,
                replay_fx_lut.empty() ? 0.f : fx.lut_strength, replay_fx_overlay.empty() ? 0.f : fx.overlay_opacity, fx.lens_half, 0.f};
            vkCmdPushConstants(cb, replay_fx_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof fx_push, fx_push);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        }
        if (fe_blur_on) {
            // Retail sub_827D3740: copy the scene, hBlur into [1], vBlur back into the scene target,
            // both passes multiplying by the tint. The UI then draws on top. Masked (PostFX 0x827F7270, +0xCDE): `hBlurMasked` from
            // the copy and the stencil-128 mark straight into the scene target (its `vBlurMasked` pass is a copy).
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_READ_BIT|VK_ACCESS_2_MEMORY_WRITE_BIT,
                          VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                          VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
            VkImageCopy copy{};
            copy.srcSubresource = copy.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            copy.extent = {internal.width, internal.height, 1};
            vkCmdCopyImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, blur_images[0],
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
            image_barrier(cb, blur_images[0], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            constexpr float tap = 0.0003125f; // blur_h/vBlurPS literal step per radius unit
            // The literal is a UV step of the 16:9 frame: the horizontal one keeps the 720-line scale off 16:9 (x1 at 16:9).
            const float blur_u = frame_x_scale({internal.width, internal.height});
            if (masked_blur) {
                image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                              VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                              VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                blur_pass(cb, masked_blur_set, colour_view, internal, fe_blur.radius[0] * tap * blur_u, 0.f, fe_blur.tint, true);
            } else {
                image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, 0,
                              VK_IMAGE_LAYOUT_UNDEFINED, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                              VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                blur_pass(cb, blur_sets[0], blur_views[1], internal, fe_blur.radius[0] * tap * blur_u, 0.f, fe_blur.tint);
                image_barrier(cb, blur_images[1], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                              VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                              VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                              VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
                image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                              VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                              VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                blur_pass(cb, blur_sets[1], colour_view, internal, 0.f, fe_blur.radius[1] * tap, fe_blur.tint, false, &fe_blur);
            }
        }
        // ==== resolution ==== (RenderResolution::ui_at_output) the scene at another size than the window's: the UI goes over the
        // presented picture at the window's size below, sharp at any scale. A frame read back from the internal image (a photo, a
        // screenshot) keeps its UI in it, as before.
        const bool ui_at_output = options.resolution.ui_at_output && !offscreen && !p.window.on && !image_views.empty() && !(capture && !capture_window) &&
                                  (internal.width != extent.width || internal.height != extent.height);
        if (!p.ui.vertices.empty() && !ui_at_output) {
            // UI pass: single-sampled over the resolved (and possibly blurred) scene, no depth.
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT,
                          VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            VkRenderingAttachmentInfo ui_colour{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            ui_colour.imageView = colour_view;
            ui_colour.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            ui_colour.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
            ui_colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            VkRenderingInfo ui_rendering{VK_STRUCTURE_TYPE_RENDERING_INFO};
            ui_rendering.renderArea = {{0, 0}, internal};
            ui_rendering.layerCount = 1;
            ui_rendering.colorAttachmentCount = 1;
            ui_rendering.pColorAttachments = &ui_colour;
            checkpoint(18);
            vkCmdBeginRendering(cb, &ui_rendering);
            vkCmdSetViewport(cb, 0, 1, &viewport);
            vkCmdSetScissor(cb, 0, 1, &scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, ui_layout, 0, 1, &ui_set, 0, nullptr);
            vkCmdSetDepthTestEnable(cb, VK_FALSE);
            vkCmdBindVertexBuffers(cb, 0, 1, &ui_vertices[frame].buffer, &zero);
            for (const UiBatch& batch : p.ui.batches) {
                struct { std::uint32_t sampler_id, pad[3]; float palette[8]; } ui_push{batch.wrapped ? 1u : 0u, {}, {}};
                for (std::size_t k = 0; k < 8; ++k) ui_push.palette[k] = ui_palette()[k];
                vkCmdPushConstants(cb, ui_layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof ui_push, &ui_push);
                vkCmdDraw(cb, batch.vertex_count, 1, batch.first_vertex, 0);
            }
            vkCmdEndRendering(cb);
        }

        image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT,
                      VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                      VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                      VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

        // Capture is the internal image itself (unscaled, independent of the window)
        // unless Capture::window asks for the presented image below.
        if (capture && !capture_window) {
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageExtent = {internal.width, internal.height, 1};
            vkCmdCopyImageToBuffer(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &region);
        }

        checkpoint(19);
        // ---- Presentation only: fit the internal image into the window ----
        // Identity copy when sizes match (match_output), linear when reducing
        // (supersampled fixed mode). Enlarging follows options.upscale: nearest (the
        // true internal pixels), a linear blit, or the bicubic pass (present.frag).
        if (timing_pool) vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timing_pool, frame * 3 + 1);
        VkPipelineStageFlags2 swapchain_wait_stage = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT; // the submit's wait on image_available
        if (!offscreen) { // ==== skater photo ==== an off-screen draw never touches the swapchain image
        // ==== TAS tools ==== (FrameParams::window, "Beside") the picture inside its part of the window, the rest cleared to the UI's
        // colour; the window's UI drawn over all of it below
        const bool window_on = p.window.on;
        Rect fit = fit_preserving_aspect(render_size, {extent.width, extent.height});
        if (window_on) {
            const auto& g = p.window.game;
            const auto px = [](float f, std::uint32_t n) { return static_cast<std::int32_t>(std::lround(std::clamp(f, 0.f, 1.f) * static_cast<float>(n))); };
            const std::int32_t x0 = px(g[0], extent.width), y0 = px(g[1], extent.height), x1 = px(g[2], extent.width), y1 = px(g[3], extent.height);
            fit = fit_preserving_aspect(render_size, {static_cast<std::uint32_t>(std::max(1, x1 - x0)), static_cast<std::uint32_t>(std::max(1, y1 - y0))});
            fit.x += x0;
            fit.y += y0;
        }
        const VkClearColorValue bar_colour = window_on ? VkClearColorValue{{p.window.clear[0], p.window.clear[1], p.window.clear[2], p.window.clear[3]}}
                                                       : VkClearColorValue{{0.f, 0.f, 0.f, 1.f}};
        const bool bars = window_on || fit.width != extent.width || fit.height != extent.height;
        const bool enlarge = fit.width > internal.width || fit.height > internal.height;
        const bool bicubic = enlarge && options.upscale == UpscaleFilter::bicubic && !image_views.empty();
        present_path = bicubic ? "bicubic" : enlarge ? (options.upscale == UpscaleFilter::nearest ? "nearest" : "linear")
                     : fit.width < internal.width ? "reduce" : "copy";
        // The swapchain image's first access, which waits for image_available.
        const VkPipelineStageFlags2 present_stage = bicubic ? VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT : VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
        VkAccessFlags2 present_access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        VkImageLayout present_layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        if (bicubic) {
            if (present_format != colour_format) {
                if (present_pipeline) { vkDeviceWaitIdle(device); vkDestroyPipeline(device, present_pipeline, nullptr); }
                present_pipeline = make_fullscreen_pipeline(present_frag_spv, colour_format, "present upscale");
                present_format = colour_format;
            }
            present_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            present_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            image_barrier(cb, colour_image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                          VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                          VK_PIPELINE_STAGE_2_FRAGMENT_SHADER_BIT, VK_ACCESS_2_SHADER_SAMPLED_READ_BIT,
                          VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, present_stage, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                          present_stage, present_access, present_layout);
            VkRenderingAttachmentInfo target{VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO};
            target.imageView = image_views[index];
            target.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
            target.loadOp = bars ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE;
            target.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
            target.clearValue.color = bar_colour;
            VkRenderingInfo upscale{VK_STRUCTURE_TYPE_RENDERING_INFO};
            upscale.renderArea = {{0, 0}, extent};
            upscale.layerCount = 1;
            upscale.colorAttachmentCount = 1;
            upscale.pColorAttachments = &target;
            vkCmdBeginRendering(cb, &upscale);
            const VkViewport window_viewport{static_cast<float>(fit.x), static_cast<float>(fit.y), static_cast<float>(fit.width),
                                             static_cast<float>(fit.height), 0.f, 1.f};
            const VkRect2D window_scissor{{fit.x, fit.y}, {fit.width, fit.height}};
            vkCmdSetViewport(cb, 0, 1, &window_viewport);
            vkCmdSetScissor(cb, 0, 1, &window_scissor);
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, present_pipeline);
            vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, blur_layout, 0, 1, &present_set, 0, nullptr);
            vkCmdDraw(cb, 3, 1, 0, 0);
            vkCmdEndRendering(cb);
        } else {
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, present_stage, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                          present_stage, present_access, present_layout);
            if (bars) {
                const VkImageSubresourceRange range{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
                vkCmdClearColorImage(cb, images[index], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &bar_colour, 1, &range);
                VkMemoryBarrier2 clear_then_blit{VK_STRUCTURE_TYPE_MEMORY_BARRIER_2};
                clear_then_blit.srcStageMask = clear_then_blit.dstStageMask = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
                clear_then_blit.srcAccessMask = clear_then_blit.dstAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
                VkDependencyInfo dep{VK_STRUCTURE_TYPE_DEPENDENCY_INFO};
                dep.memoryBarrierCount = 1;
                dep.pMemoryBarriers = &clear_then_blit;
                vkCmdPipelineBarrier2(cb, &dep);
            }
            VkImageBlit blit{};
            blit.srcSubresource = blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            blit.srcOffsets[1] = {static_cast<std::int32_t>(internal.width), static_cast<std::int32_t>(internal.height), 1};
            blit.dstOffsets[0] = {fit.x, fit.y, 0};
            blit.dstOffsets[1] = {fit.x + static_cast<std::int32_t>(fit.width), fit.y + static_cast<std::int32_t>(fit.height), 1};
            const VkFilter filter = enlarge ? (options.upscale == UpscaleFilter::nearest ? VK_FILTER_NEAREST : VK_FILTER_LINEAR)
                                            : (fit.width < internal.width ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
            vkCmdBlitImage(cb, colour_image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, images[index],
                           VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, filter);
        }
        // the swapchain image's state after the last write (the final barrier's source)
        VkPipelineStageFlags2 last_stage = present_stage;
        VkAccessFlags2 last_access = present_access;
        VkImageLayout last_layout = present_layout;
        if (ui_at_output && !p.ui.vertices.empty()) { // ==== resolution ==== the UI over the scaled picture, at the window's size
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, present_stage, present_access, present_layout,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            record_ui_pass(cb, image_views[index], extent, colour_format, p.ui, ui_vertices[frame], nullptr, &fit);
            last_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            last_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            last_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
        if (window_on && !image_views.empty() && upload_ui_frame(window_ui_vertices[frame], p.window.ui)) { // ==== TAS tools ==== the window's UI
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, present_stage, present_access, present_layout,
                          VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                          VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
            record_ui_pass(cb, image_views[index], extent, colour_format, p.window.ui, window_ui_vertices[frame], nullptr);
            last_stage = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            last_access = VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
            last_layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        }
        if (capture_window) {
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, last_stage, last_access, last_layout,
                          VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_READ_BIT, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
            VkBufferImageCopy region{};
            region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
            region.imageExtent = {extent.width, extent.height, 1};
            vkCmdCopyImageToBuffer(cb, images[index], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, readback.buffer, 1, &region);
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, 0,
                          VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        } else {
            image_barrier(cb, images[index], VK_IMAGE_ASPECT_COLOR_BIT, last_stage, last_access, last_layout,
                          VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        }
        swapchain_wait_stage = present_stage;
        } // !offscreen
        // ==== TAS tools ==== the second window (set_aux_window, "Pop out"): its UI over its colour, straight into its swapchain image.
        // Never waited for: no image free at once leaves it as it was this frame.
        std::optional<std::uint32_t> aux_index;
        if (aux.surface && !offscreen) {
            if (aux.dirty || !aux.swapchain) aux_recreate();
            else {
                VkSurfaceCapabilitiesKHR caps{};
                if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical, aux.surface, &caps) == VK_SUCCESS && caps.currentExtent.width != 0xffffffffu &&
                    (caps.currentExtent.width != aux.extent.width || caps.currentExtent.height != aux.extent.height))
                    aux_recreate(); // resized (or minimised: none until it has area again)
            }
            if (aux.swapchain) {
                std::uint32_t i = 0;
                const VkResult r = vkAcquireNextImageKHR(device, aux.swapchain, 0, aux.available[frame], VK_NULL_HANDLE, &i);
                if (r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR) aux_index = i;
                else if (r == VK_ERROR_OUT_OF_DATE_KHR) aux.dirty = true;
            }
            if (aux_index) {
                upload_ui_frame(aux_ui_vertices[frame], p.aux.ui);
                const VkImage image = aux.images[*aux_index];
                image_barrier(cb, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, 0, VK_IMAGE_LAYOUT_UNDEFINED,
                              VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
                record_ui_pass(cb, aux.views[*aux_index], aux.extent, aux.format, p.aux.ui, aux_ui_vertices[frame], p.aux.clear.data());
                image_barrier(cb, image, VK_IMAGE_ASPECT_COLOR_BIT, VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT,
                              VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL, VK_PIPELINE_STAGE_2_NONE, 0, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
            }
        }
        checkpoint(20);
        if (timing_pool) vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, timing_pool, frame * 3 + 2);
        if (budget_pool) vkCmdWriteTimestamp2(cb, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, budget_pool, frame * 2 + 1); // ==== gpu load ====
        if (stats_pool) vkCmdEndQuery(cb, stats_pool, frame);
        check(vkEndCommandBuffer(cb), "vkEndCommandBuffer");

        VkSemaphoreSubmitInfo waits[2]{{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}, {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}};
        waits[0].semaphore = image_available[frame];
        waits[0].stageMask = swapchain_wait_stage; // first swapchain access is the clear/blit or the upscale pass
        VkSemaphoreSubmitInfo signals[2]{{VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}, {VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO}};
        signals[0].semaphore = offscreen ? VK_NULL_HANDLE : render_finished[index];
        signals[0].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        if (aux_index) { // ==== TAS tools ==== the second window's image too
            waits[1].semaphore = aux.available[frame];
            waits[1].stageMask = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
            signals[1].semaphore = aux.finished[*aux_index];
            signals[1].stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        }
        const std::uint32_t semaphores = offscreen ? 0u : aux_index ? 2u : 1u; // off screen: no swapchain image was acquired, none is presented
        VkCommandBufferSubmitInfo cmd{VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO};
        cmd.commandBuffer = cb;
        VkSubmitInfo2 submit{VK_STRUCTURE_TYPE_SUBMIT_INFO_2};
        submit.waitSemaphoreInfoCount = semaphores;
        submit.pWaitSemaphoreInfos = semaphores ? waits : nullptr;
        submit.commandBufferInfoCount = 1;
        submit.pCommandBufferInfos = &cmd;
        submit.signalSemaphoreInfoCount = semaphores;
        submit.pSignalSemaphoreInfos = semaphores ? signals : nullptr;
        const auto recorded_at = timing_clock::now();
        last_record_ms = timing_ms(record_began, recorded_at);
        const VkResult submitted = vkQueueSubmit2(queue, 1, &submit, in_flight[frame]);
        if (submitted == VK_ERROR_DEVICE_LOST) report_checkpoints("vkQueueSubmit2");
        check(submitted, "vkQueueSubmit2");
        ++stream_frame_counter; // world texture streaming: the retire clock (stream_frame_begin)

        VkPresentInfoKHR present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
        present.waitSemaphoreCount = 1;
        present.pWaitSemaphores = &render_finished[index];
        present.swapchainCount = 1;
        present.pSwapchains = &swapchain;
        present.pImageIndices = &index;
        const auto presenting = timing_now();
        const VkResult presented = offscreen ? VK_SUCCESS : vkQueuePresentKHR(queue, &present);
        if (aux_index) { // ==== TAS tools ==== the second window
            VkPresentInfoKHR aux_present{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};
            aux_present.waitSemaphoreCount = 1;
            aux_present.pWaitSemaphores = &aux.finished[*aux_index];
            aux_present.swapchainCount = 1;
            aux_present.pSwapchains = &aux.swapchain;
            aux_present.pImageIndices = &*aux_index;
            const VkResult r = vkQueuePresentKHR(queue, &aux_present);
            if (r != VK_SUCCESS) aux.dirty = true; // out of date / suboptimal (resized), or the window went: made again next frame
        }
        if (timing_pool) {
            const auto presented_at = timing_now();
            const double present_ms = timing_ms(presenting, presented_at);
            const double draw_ms = timing_ms(draw_began, presented_at);
            if (timing_intervals) {
                timing_queue_present_ms += present_ms;
                timing_draw_ms += draw_ms;
            }
            // Log outliers alongside the 120-frame averages. The GPU sample belongs to the
            // previous submission in this slot, whose fence was just waited on.
            const auto& previous_view = timing_views[frame];
            const TimingView current_view{stream_frame_counter, map_opaque_visible.triangles, p.camera_position};
            const double host_ms = std::max(0.0, interval_ms - timing_previous_draw_ms);
            if (draw_ms >= 20.0 || finished_gpu_ms >= 20.0 || host_ms >= 80.0) {
                const auto& c = current_view.camera;
                const auto& g = previous_view.camera;
                std::cout << "FRAME_STALL frame " << current_view.frame << " interval_ms " << interval_ms
                          << " host_ms " << host_ms << " draw_ms " << draw_ms << " fence_ms " << fence_ms
                          << " stream_ms " << timing_ms(fence_complete, stream_complete) << " acquire_ms " << acquire_ms
                          << " record_ms " << last_record_ms << " submit_ms " << timing_ms(recorded_at, presenting)
                          << " present_ms " << present_ms << " triangles " << current_view.triangles
                          << " camera " << c.x << ',' << c.y << ',' << c.z
                          << " gpu_frame " << previous_view.frame << " gpu_ms " << finished_gpu_ms
                          << " gpu_triangles " << previous_view.triangles << " gpu_camera " << g.x << ',' << g.y << ',' << g.z << '\n';
            }
            timing_views[frame] = current_view;
            timing_previous_draw_ms = draw_ms;
            timing_last_draw = draw_began;
        }
        const std::uint32_t submitted_frame = frame;
        frame = (frame + 1) % frames_in_flight;
        if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR) swapchain_dirty = true;
        else check(presented, "vkQueuePresentKHR");

        if (capture) {
            check(vkWaitForFences(device, 1, &in_flight[submitted_frame], VK_TRUE, UINT64_MAX), "vkWaitForFences(capture)");
            void* mapped = nullptr;
            check(vkMapMemory(device, readback.memory, 0, capture_bytes, 0, &mapped), "vkMapMemory(readback)");
            capture->width = captured.width;
            capture->height = captured.height;
            capture->rgba.resize(static_cast<std::size_t>(capture_bytes));
            std::memcpy(capture->rgba.data(), mapped, capture->rgba.size());
            vkUnmapMemory(device, readback.memory);
            // render_format is RGBA; the swapchain may be BGRA.
            const bool bgra = capture_window && (colour_format == VK_FORMAT_B8G8R8A8_UNORM || colour_format == VK_FORMAT_B8G8R8A8_SRGB);
            std::uint8_t* const pixels = capture->rgba.data();
            const std::size_t pixel_bytes = capture->rgba.size();
            if (bgra) for (std::size_t i = 0; i < pixel_bytes; i += 4) std::swap(pixels[i], pixels[i + 2]);
            for (std::size_t i = 3; i < pixel_bytes; i += 4) pixels[i] = 255;
            if (capture->reflect_cube && reflect_image) read_reflect_cube(*capture); // ==== baked reflections ====
        }
        return presented == VK_SUCCESS || presented == VK_SUBOPTIMAL_KHR;
    }

    // ==== closing ==== (render/game_closing.hpp) a map pipeline compile still running on worker threads: the start-up compile, a
    // frame feature variant, a given-up load's
    bool compiling() {
        const auto running = [](std::future<std::array<VkPipeline, mp_count>>& f) {
            return f.valid() && f.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
        };
        return running(prepared_map.pending) || running(load_compile_left) ||
               std::any_of(map_pending.begin(), map_pending.end(), [&](MapPending& p) { return running(p.result); });
    }

    ~Impl() {
        if (device) {
            vkDeviceWaitIdle(device);
            aux_close(); // ==== TAS tools ==== the second window's surface (before the instance goes)
            destroy_ui();
            if(prepared_map.pending.valid()){ // ==== loading times ==== a start-up compile no map took
                try{for(const auto pipeline:prepared_map.pending.get())destroy_map_pipeline(pipeline);}catch(...){}
            }
            if(load_compile_left.valid()){ // ==== closing ==== a given-up load's compile (waited for: the device goes below)
                try{for(const auto pipeline:load_compile_left.get())destroy_map_pipeline(pipeline);}catch(...){}
            }
            if(prepared_map.layout)vkDestroyPipelineLayout(device,prepared_map.layout,nullptr);
            if(prepared_map.set_layout)vkDestroyDescriptorSetLayout(device,prepared_map.set_layout,nullptr);
            destroy_visual_map();
            for(auto& [key,texture]:retained_textures)destroy_map_image(texture);
            retained_textures.clear();retained_texture_bytes=0;
            for (std::uint32_t i = 0; i < frames_in_flight; ++i) {
                if (stream_staging_mapped[i]) vkUnmapMemory(device, stream_staging[i].memory);
                destroy(stream_staging[i]);
            }
            for (auto& b : stream_pool) if (b.memory) vkFreeMemory(device, b.memory, nullptr);
            stream_pool.clear();
            for (auto& b : map_texture_pool) if (b.memory) vkFreeMemory(device, b.memory, nullptr);
            map_texture_pool.clear();
            for(auto& [key,pipelines]:retained_map_pipelines)destroy_retained_map_pipelines(pipelines);
            retained_map_pipelines.clear();
            if(map_frame_pool)vkDestroyDescriptorPool(device,map_frame_pool,nullptr); // ==== texture limits ==== map_layout's set 1
            if(map_frame_set_layout)vkDestroyDescriptorSetLayout(device,map_frame_set_layout,nullptr);
            if(map_pipeline_cache)vkDestroyPipelineCache(device,map_pipeline_cache,nullptr);
            for (std::uint32_t i = 0; i < frames_in_flight; ++i) {
                if (debug_mapped[i]) vkUnmapMemory(device, debug_lines[i].memory);
                destroy(ui_vertices[i]);
                destroy(window_ui_vertices[i]); // ==== TAS tools ====
                destroy(aux_ui_vertices[i]);
                destroy(ribbon_vertices[i]);
                destroy(neon_path_vertices[i]);
                destroy(gizmo_vertices[i]);
                destroy(overlay_vertices[i]); // ==== replay-camera-menu ====
                destroy(backdrop_vertices[i]); // ==== skater photo ====
                destroy(spline_blocks[i]);
                destroy(label_vertices[i]);
                destroy(debug_lines[i]);
                destroy(board_vertices[i]);
                board_stale[i] = true;
            }
            destroy(collision);
            destroy(lines);
            destroy(prop_vertices); destroy(prop_indices);
            destroy(decor_vertices); destroy(decor_indices); // ==== christmas ====
            release_pending_uploads();
            destroy(readback);
            if (collision_pipeline) vkDestroyPipeline(device, collision_pipeline, nullptr);
            if(bloom_pipeline)vkDestroyPipeline(device,bloom_pipeline,nullptr);
            if(paint_bloom_pipeline)vkDestroyPipeline(device,paint_bloom_pipeline,nullptr);
            if(scale_in_place_pipeline)vkDestroyPipeline(device,scale_in_place_pipeline,nullptr);
            if(bloom_layout)vkDestroyPipelineLayout(device,bloom_layout,nullptr);
            if(bloom_pool)vkDestroyDescriptorPool(device,bloom_pool,nullptr);
            if(bloom_set_layout)vkDestroyDescriptorSetLayout(device,bloom_set_layout,nullptr);
            if (blur_pipeline) vkDestroyPipeline(device, blur_pipeline, nullptr);
            if (park_edge_pipeline) vkDestroyPipeline(device, park_edge_pipeline, nullptr);
            destroy_park_postfx();
            destroy_ambient_occlusion();
            destroy_depth_of_field();
            if (fisheye_pipeline) vkDestroyPipeline(device, fisheye_pipeline, nullptr);
            if (replay_fx_pipeline) vkDestroyPipeline(device, replay_fx_pipeline, nullptr); // ==== replay studio ====
            if (replay_fx_layout) vkDestroyPipelineLayout(device, replay_fx_layout, nullptr);
            if (replay_fx_pool) vkDestroyDescriptorPool(device, replay_fx_pool, nullptr);
            if (replay_fx_set_layout) vkDestroyDescriptorSetLayout(device, replay_fx_set_layout, nullptr);
            for (Texture& t : replay_fx_lut) destroy_image(t.image, t.memory, t.view);
            for (Texture& t : replay_fx_overlay) destroy_image(t.image, t.memory, t.view);
            if (fisheye_layout) vkDestroyPipelineLayout(device, fisheye_layout, nullptr);
            if (fisheye_pool) vkDestroyDescriptorPool(device, fisheye_pool, nullptr);
            if (fisheye_set_layout) vkDestroyDescriptorSetLayout(device, fisheye_set_layout, nullptr);
            for (Texture& t : vignette_textures) destroy_image(t.image, t.memory, t.view);
            if (masked_blur_pipeline) vkDestroyPipeline(device, masked_blur_pipeline, nullptr);
            if (masked_blur_layout) vkDestroyPipelineLayout(device, masked_blur_layout, nullptr);
            if (masked_blur_pool) vkDestroyDescriptorPool(device, masked_blur_pool, nullptr);
            if (masked_blur_set_layout) vkDestroyDescriptorSetLayout(device, masked_blur_set_layout, nullptr);
            if (present_pipeline) vkDestroyPipeline(device, present_pipeline, nullptr);
            if (timing_pool) vkDestroyQueryPool(device, timing_pool, nullptr);
            if (budget_pool) vkDestroyQueryPool(device, budget_pool, nullptr); // ==== gpu load ====
            if (passes_pool) vkDestroyQueryPool(device, passes_pool, nullptr);
            if (stats_pool) vkDestroyQueryPool(device, stats_pool, nullptr);
            if (map_fragment_pool) vkDestroyQueryPool(device, map_fragment_pool, nullptr);
            if (blur_layout) vkDestroyPipelineLayout(device, blur_layout, nullptr);
            if (blur_pool) vkDestroyDescriptorPool(device, blur_pool, nullptr);
            if (blur_set_layout) vkDestroyDescriptorSetLayout(device, blur_set_layout, nullptr);
            if (blur_sampler) vkDestroySampler(device, blur_sampler, nullptr);
            if (lines_pipeline) vkDestroyPipeline(device, lines_pipeline, nullptr);
            destroy_shadows();
            if (layout) vkDestroyPipelineLayout(device, layout, nullptr);
            for (std::uint32_t i = 0; i < frames_in_flight; ++i) {
                if (image_available[i]) vkDestroySemaphore(device, image_available[i], nullptr);
                if (in_flight[i]) vkDestroyFence(device, in_flight[i], nullptr);
            }
            if (command_pool) vkDestroyCommandPool(device, command_pool, nullptr);
            destroy_render_targets();
            release_offscreen_targets(); // ==== skater photo ====
            destroy_swapchain_resources();
            if (swapchain) vkDestroySwapchainKHR(device, swapchain, nullptr);
            { std::lock_guard lock(linked_lock); linked_pipelines.clear(); } // ==== shader libraries ==== any left
            vkDestroyDevice(device, nullptr);
        }
        if (surface) vkDestroySurfaceKHR(instance, surface, nullptr);
        if (messenger) {
            auto destroy_messenger = reinterpret_cast<PFN_vkDestroyDebugUtilsMessengerEXT>(
                vkGetInstanceProcAddr(instance, "vkDestroyDebugUtilsMessengerEXT"));
            if (destroy_messenger) destroy_messenger(instance, messenger, nullptr);
        }
        if (instance) vkDestroyInstance(instance, nullptr);
    }
};

VulkanRenderer::VulkanRenderer(NativeWindow window, std::uint32_t width, std::uint32_t height, Options options)
    : impl_(std::make_unique<Impl>(window, width, height, options)) {
    // ==== loading times ==== where a new renderer's start-up goes (LOADING renderer_init)
    auto step_began = std::chrono::steady_clock::now();
    const auto began = step_began;
    std::ostringstream steps;
    const auto step = [&](const char* name) {
        const auto now = std::chrono::steady_clock::now();
        steps << ' ' << name << '=' << std::chrono::duration<double, std::milli>(now - step_began).count();
        step_began = now;
    };
    impl_->create_instance(); step("instance");
    impl_->pick_device(); step("device");
    impl_->create_frames(); step("frames");
    if (!impl_->create_swapchain()) impl_->swapchain_dirty = true;
    step("swapchain");
    // Pipelines target the internal render format, independent of the swapchain.
    impl_->create_pipelines(); step("pipelines");
    // ==== loading times ==== the fixed map layout and the pipeline cache; the compile starts on prepare_map_pipelines() (the host
    // calls it once its loading screen shows: started before the swapchain it slowed the swapchain and the loading screen's
    // first frame), else at the first map that uses the layout.
    // SKATE3_LOADING_AB=old (HOST A/B): the per-map layouts compiled during each load, as before (research/LOADING_TIMES.md)
    bool loading_ab_old = false;
    { char* v = nullptr; std::size_t n = 0; loading_ab_old = _dupenv_s(&v, &n, "SKATE3_LOADING_AB") == 0 && v && std::strcmp(v, "old") == 0; std::free(v); }
    if (impl_->options.prepare_map_pipelines && !loading_ab_old) { impl_->prepare_map_pipelines(); step("map_layout"); }
    std::cout << "LOADING renderer_init ms=" << std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count() << steps.str() << '\n';
}

// ==== closing ==== (render/game_closing.hpp) While the game closes, a renderer with a map pipeline compile still running is kept
// for the process's end instead of waiting for the driver (27..46 s for a feature variant, ~70 s for a cold start-up compile: the
// "frozen" close): the compile's threads use it until the host ends the process (end_process_if_compiles_left).
VulkanRenderer::~VulkanRenderer() {
    if (impl_ && game_closing()) impl_->shader_guard_drop(); // ==== shader safety ==== a close is no fault in the driver
    if (impl_ && game_closing() && impl_->compiling()) {
        std::cout << "SHUTDOWN renderer kept for the process's end: a map pipeline compile is still running\n";
        impl_->save_map_pipeline_cache(); // ==== shader cache ==== what has compiled so far stays for the next start
        note_compiles_left_running();
        (void)impl_.release();
    }
}

void VulkanRenderer::prepare_map_pipelines() { impl_->start_map_pipelines(); }

void VulkanRenderer::upload_collision(std::span<const CollisionVertex> v, const std::function<void()>& progress) {
    impl_->upload(impl_->collision, v.data(), v.size_bytes(), static_cast<std::uint32_t>(v.size()),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,progress);
}
void VulkanRenderer::upload_dynamic_props(std::span<const assets::SkateVertex> v, std::span<const std::uint32_t> i, std::size_t casters,
                                          DynamicPropRanges ranges) {
    impl_->prop_caster_indices = static_cast<std::uint32_t>(std::min(casters, i.size()));
    // The park far set (research/SHADOWS.md 9): every prop / piece of the buffer casts there, in runs of its material's `shadow`
    // technique cull mode, and 827FC4D0's height scan covers them.
    impl_->prop_top = -INFINITY;
    impl_->prop_shadow_runs.clear();
    for (std::size_t k = 0; k + 2 < i.size(); k += 3) {
        if (i[k] >= v.size()) continue;
        const auto material = v[i[k]].material;
        const bool culls = material >= impl_->material_culls_back.size() || impl_->material_culls_back[material];
        for (std::size_t c = 0; c < 3; ++c) if (i[k + c] < v.size()) impl_->prop_top = std::max(impl_->prop_top, v[i[k + c]].position[1]);
        auto& runs = impl_->prop_shadow_runs;
        if (!runs.empty() && runs.back().first + runs.back().count == k && runs.back().cull_back == culls) runs.back().count += 3;
        else runs.push_back({static_cast<std::uint32_t>(k), 3, culls});
    }
    const auto count = static_cast<std::uint32_t>(i.size());
    ranges.foreground_stencil_first = std::min(ranges.foreground_stencil_first, count);
    ranges.foreground_first = std::min(ranges.foreground_first, ranges.foreground_stencil_first);
    ranges.outline_first = std::min(ranges.outline_first, ranges.foreground_first);
    ranges.highlight_first = std::min(ranges.highlight_first, ranges.outline_first);
    ranges.ghost_first = std::min(ranges.ghost_first, ranges.highlight_first); // ==== DMO ghost ====
    impl_->prop_ranges = ranges;
    impl_->prop_vertex_updates.clear(); // they were for the buffer this upload replaces
    impl_->prop_heights.resize(v.size());
    impl_->prop_referenced.assign(v.size(), 0);
    for (std::size_t k = 0; k < v.size(); ++k) impl_->prop_heights[k] = v[k].position[1];
    for (std::size_t k = 0; k + 2 < i.size(); k += 3)
        if (i[k] < v.size()) for (std::size_t c = 0; c < 3; ++c) if (i[k + c] < v.size()) impl_->prop_referenced[i[k + c]] = 1;
    impl_->upload_deferred(impl_->prop_vertices, v.data(), v.size_bytes(), static_cast<std::uint32_t>(v.size()), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    impl_->upload_deferred(impl_->prop_indices, i.data(), i.size_bytes(), static_cast<std::uint32_t>(i.size()), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
}
void VulkanRenderer::upload_decorations(std::span<const assets::SkateVertex> v, std::span<const std::uint32_t> i,
                                        std::span<const DecorationPart> parts) {
    auto& m = *impl_;
    m.decor_parts.clear();
    m.decor_casters.clear();
    m.decor_scene_runs.clear();
    for (auto& t : m.decor_tile_runs) t.clear();
    if (v.empty() || i.empty()) { // none: the buffers go at the next frame boundary (as an empty prop upload)
        m.upload_deferred(m.decor_vertices, nullptr, 0, 0, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
        m.upload_deferred(m.decor_indices, nullptr, 0, 0, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
        return;
    }
    for (auto d : parts) { // (a part past the indices is left out; a shadow range past them casts with the part)
        if (!d.count || std::size_t{d.first} + d.count > i.size()) continue;
        if (std::size_t{d.shadow_first} + d.shadow_count > i.size()) d.shadow_count = 0;
        m.decor_parts.push_back(d);
        if (!d.caster) continue;
        const std::uint32_t first = d.shadow_count ? d.shadow_first : d.first, count = d.shadow_count ? d.shadow_count : d.count;
        auto& runs = m.decor_casters;
        if (!runs.empty() && runs.back().first + runs.back().second == first) runs.back().second += count;
        else runs.push_back({first, count});
    }
    m.upload_deferred(m.decor_vertices, v.data(), v.size_bytes(), static_cast<std::uint32_t>(v.size()), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT);
    m.upload_deferred(m.decor_indices, i.data(), i.size_bytes(), static_cast<std::uint32_t>(i.size()), VK_BUFFER_USAGE_INDEX_BUFFER_BIT);
}
bool VulkanRenderer::update_dynamic_prop_vertices(std::uint32_t first, std::span<const assets::SkateVertex> v) {
    auto& m = *impl_;
    if (v.empty()) return true;
    if (!m.prop_vertices.buffer || std::size_t{first} + v.size() > m.prop_vertices.count || std::size_t{first} + v.size() > m.prop_heights.size()) return false;
    std::size_t queued = v.size_bytes();
    for (const auto& u : m.prop_vertex_updates) queued += u.second.size();
    if (queued > (8u << 20)) return false; // a large rewrite: the caller re-uploads instead
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(v.data());
    m.prop_vertex_updates.emplace_back(VkDeviceSize{first} * sizeof(assets::SkateVertex), std::vector<std::uint8_t>(bytes, bytes + v.size_bytes()));
    for (std::size_t k = 0; k < v.size(); ++k) m.prop_heights[first + k] = v[k].position[1];
    m.prop_top = -INFINITY;
    for (std::size_t k = 0; k < m.prop_heights.size(); ++k) if (m.prop_referenced[k]) m.prop_top = std::max(m.prop_top, m.prop_heights[k]);
    return true;
}
void VulkanRenderer::upload_lines(std::span<const LineVertex> v) {
    impl_->upload(impl_->lines, v.data(), v.size_bytes(), static_cast<std::uint32_t>(v.size()));
}
void VulkanRenderer::resize(std::uint32_t width, std::uint32_t height) {
    impl_->requested_width = width;
    impl_->requested_height = height;
    impl_->swapchain_dirty = true;
}
void VulkanRenderer::set_vsync(bool on) { // ==== vsync switch ==== create_swapchain picks the present mode from options.vsync
    if (impl_->options.vsync == on) return;
    impl_->options.vsync = on;
    impl_->swapchain_dirty = true;
}
bool VulkanRenderer::vsync() const { return impl_->options.vsync; }
bool VulkanRenderer::draw_frame(const FrameParams& p, Capture* capture) { return impl_->draw(p, capture); }
std::uint64_t VulkanRenderer::scene_meter(std::array<std::uint8_t, 2048>& texels) { // ==== skate 2 exposure ====
    std::lock_guard lock(impl_->meter_lock);
    texels = impl_->meter_latest;
    return impl_->meter_serial;
}
bool VulkanRenderer::draw_offscreen(const FrameParams& p, Extent size, Capture& capture) { // ==== skater photo ====
    // The scene pass only: the passes that read or write other internal-size images (bloom / native output, the FE blurs, the
    // park post effects and edge pass, the UI) are left out, as is anything that would need the swapchain.
    FrameParams q = p;
    q.bloom.enabled = q.bloom.native_output = false;
    q.screen_blur.enabled = false;
    q.park_items.blur.enabled = false;
    q.park_items.outline = false;
    q.ice_postfx = false;
    q.scene_overlay = {};
    q.ui = {};
    capture.window = false;
    const bool drawn = impl_->draw(q, &capture, &size);
    impl_->release_offscreen_targets(); // the read back waited for this draw's fence: the GPU is done with them
    return drawn;
}
VisualMapStats VulkanRenderer::upload_visual_map(const VisualMapData& data, std::span<const assets::SkateTexture> textures, const std::function<void()>& progress) {
    return impl_->upload_visual_map(data, textures, progress);
}
bool VulkanRenderer::update_visual_model(VisualModelUpdate update, std::span<const assets::SkateTexture* const> textures, std::span<const std::uint64_t> serials) {
    return impl_->update_visual_model(std::move(update), textures, serials);
}
void VulkanRenderer::set_colour_lut_texture(const assets::SkateTexture& t){impl_->set_colour_lut(t);}
void VulkanRenderer::update_colour_lut_texture(const assets::SkateTexture& t){impl_->update_colour_lut(t);}
void VulkanRenderer::set_colour_grade_enabled(bool on){impl_->colour_grade_enabled=on;}
void VulkanRenderer::set_board_occlusion_texture(const assets::SkateTexture& t) { impl_->set_board_occlusion(t); }
void VulkanRenderer::set_vignette_texture(const assets::SkateTexture& t) { impl_->set_vignette(t); }
void VulkanRenderer::set_replay_fx_textures(const assets::SkateTexture* lut, const assets::SkateTexture* overlay) { impl_->set_replay_fx_textures(lut, overlay); }
void VulkanRenderer::upload_ui_textures(std::span<const assets::SkateTexture> textures) { impl_->upload_ui_textures(textures); }
void VulkanRenderer::update_ui_texture(std::uint32_t slot,const assets::SkateTexture& texture) { impl_->update_ui_texture(slot,texture); }
bool VulkanRenderer::has_visual_map() const { return impl_->map_set != VK_NULL_HANDLE; }
void VulkanRenderer::set_automatic_glow_paint(GlowPaintLayers layers, std::vector<SignGlowLight> lights) {
    impl_->automatic_glow = layers.empty() ? nullptr : std::make_shared<const GlowPaintLayers>(std::move(layers));
    impl_->automatic_sign_lights = std::move(lights);
    impl_->merged_manual_glow.reset();
    impl_->merged_glow.reset();
}
void VulkanRenderer::stream_map_texture(std::uint32_t id, std::shared_ptr<const assets::GpuTexture> texture) {
    auto& m = *impl_;
    if (!m.map_set || id == 0 || id >= m.textures.size() || id >= m.stream_slots.size()) return;
    if (texture && (texture->faces == 6) != (m.stream_cube_of.count(id) != 0)) return; // a cube copy only into an environment cube's slot
    auto& s = m.stream_slots[id];
    s.wanted = std::move(texture);
    if (!s.queued) { s.queued = true; m.stream_queue.push_back(id); }
}
void VulkanRenderer::flush_streamed_textures() { impl_->flush_stream(); }
void VulkanRenderer::set_reflection_probes(const std::string& file) { impl_->set_probe_pack(file); } // ==== baked reflections ====
bool VulkanRenderer::map_shaders_final() const { return !impl_->map_variant_in_use_nearest && (!impl_->map_base_stand_in || (impl_->map_variant_in_use != 0u && impl_->map_variant_in_use_exact)); } // (not the quick set, behind either base)
float VulkanRenderer::shader_compile_progress() const { return impl_->map_compile_notice.load(std::memory_order_relaxed); } // ==== shader notice ====
void VulkanRenderer::mark_drawn_world(std::vector<std::uint8_t>& opaque, std::vector<std::uint8_t>& blend) const { // ==== blend export ====
    const auto& I = *impl_;
    if (!I.map_drawn_last) return;
    const auto mark = [](std::vector<std::uint8_t>& drawn, std::uint32_t first, std::uint32_t count) { // index positions
        const std::size_t end = (std::size_t{first} + count) / 3;
        if (drawn.size() < end) drawn.resize(end);
        std::fill(drawn.begin() + first / 3, drawn.begin() + static_cast<std::ptrdiff_t>(end), std::uint8_t{1});
    };
    for (const auto& r : I.map_opaque_visible.ranges) mark(opaque, r.first, r.count);
    if (I.blend_unculled_last) mark(blend, 0, static_cast<std::uint32_t>(I.blend_triangles.size() * 3));
    else for (const auto& r : I.map_blend_visible.ranges) mark(blend, r.first, r.count);
}
VulkanRenderer::StreamedTextureStats VulkanRenderer::streamed_texture_stats() const {
    const auto& m = *impl_;
    StreamedTextureStats s;
    s.map_texture_bytes = m.map_texture_bytes;
    s.streamed_bytes = m.stream_bytes;
    for (const auto& slot : m.stream_slots) s.streamed += slot.image.image != VK_NULL_HANDLE;
    s.queued = m.stream_queue.size();
    s.uploaded_last_frame = m.stream_uploaded_last;
    s.uploaded_total = m.stream_uploaded_total;
    return s;
}
void VulkanRenderer::wait_idle() { vkDeviceWaitIdle(impl_->device); }
const std::string& VulkanRenderer::device_name() const { return impl_->device_name; }
std::uint32_t VulkanRenderer::width() const { return impl_->extent.width; }
std::uint32_t VulkanRenderer::height() const { return impl_->extent.height; }
void VulkanRenderer::set_resolution(const RenderResolution& r) { impl_->options.resolution = r; }
UpscaleFilter VulkanRenderer::upscale() const { return impl_->options.upscale; }
const RenderResolution& VulkanRenderer::resolution() const { return impl_->options.resolution; }
double VulkanRenderer::last_frame_gpu_ms() const { return impl_->budget_gpu_ms.load(std::memory_order_relaxed); } // ==== gpu load ====
Extent VulkanRenderer::render_extent() const {
    if (impl_->render_size.width) return impl_->render_size;
    const Extent output = impl_->extent.width ? Extent{impl_->extent.width, impl_->extent.height}
                                              : Extent{impl_->requested_width, impl_->requested_height};
    return internal_extent(impl_->options.resolution, output);
}
Rect VulkanRenderer::presented_rect() const {
    const auto& a = impl_->present_area; // ==== TAS tools ==== the part of the window the picture is shown in
    const std::uint32_t w = impl_->extent.width, h = impl_->extent.height;
    const auto px = [](float f, std::uint32_t n) { return static_cast<std::int32_t>(std::lround(std::clamp(f, 0.f, 1.f) * static_cast<float>(n))); };
    const std::int32_t x0 = px(a[0], w), y0 = px(a[1], h), x1 = px(a[2], w), y1 = px(a[3], h);
    Rect r = fit_preserving_aspect(render_extent(), {static_cast<std::uint32_t>(std::max(1, x1 - x0)), static_cast<std::uint32_t>(std::max(1, y1 - y0))});
    r.x += x0;
    r.y += y0;
    return r;
}
void VulkanRenderer::set_present_area(const std::array<float, 4>& area) { impl_->present_area = area; }
bool VulkanRenderer::set_aux_window(NativeWindow window) { return impl_->aux_open(window); }
void VulkanRenderer::clear_aux_window() { impl_->aux_close(); }
std::uint64_t VulkanRenderer::validation_messages() const { return impl_->validation_count; }
std::uint64_t VulkanRenderer::swapchain_recreations() const { return impl_->recreations; }
std::uint32_t VulkanRenderer::msaa_samples() const { return static_cast<std::uint32_t>(impl_->samples); }
std::uint32_t VulkanRenderer::effective_msaa(std::uint32_t requested) const {
    return static_cast<std::uint32_t>(Impl::pick_samples(requested, impl_->supported_samples_mask));
}
std::uint32_t VulkanRenderer::max_msaa_samples() const {
    return static_cast<std::uint32_t>(Impl::pick_samples(64u, impl_->supported_samples_mask));
}

} // namespace skate3::render
