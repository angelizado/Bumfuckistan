#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace skate3::render {

// HOST mod (local drop-in build, not retail): Game Settings > Video's Dynamic Shadows, Sky, Sky Lighting, Sky Rotation and Sky
// Brightness rows. assets/host_graphics.hpp publishes these and the renderer reads them every frame (as ui_palette for the HUD
// colours), so no host has to plumb them through FrameParams.
//  - dynamic_lighting: the world's baked lightmap is off (the native world programs read the white slot for their lightmap, word 33,
//    map.frag s3_world_word) and map.frag lights each world receiver live: the sun (FrameParams::world_shadow.sun) x N.L x its
//    shadow, plus a sky ambient (the custom sky's irradiance while Sky Lighting is on, else a fixed sky / ground hemisphere) x the
//    occlusion. The static world's sun shadow and occlusion are read from the baked lightmap (same sun direction), only as masks;
//    the cascades' character shadows stay as the programs draw them.
//  - dynamic_shadows false: draw_frame runs with the cascade, static world-shadow and park shadow passes and the deck shadow off
//    (FrameParams::shadows / world_shadow / park_shadow.draw / deck_occlusion), so every receiver reads a cleared, lit atlas and
//    the world shows its baked lightmaps alone.
//  - sky: the retail sky material (the family-40 dome, visual_material_flags bit 128) shows the equirectangular custom sky instead:
//    tone_out(radiance x sky_scale x the user exposure) along the view direction rotated by sky_rotation about +y.
//  - sky_light > 0: every other lit map.frag pixel is tinted by the sky's irradiance at its normal (sh, 9 rgb terms A_l L_lm,
//    sh_norm = 1 / luminance of the mean irradiance), mostly its colour with a little of its direction (map.frag host_sky_tint).
struct HostSkyImage {
    std::uint32_t width = 0, height = 0;
    std::vector<std::uint32_t> texels; // VK_FORMAT_E5B9G9R9_UFLOAT_PACK32, equirectangular, row 0 = straight up
    std::uint64_t id = 0;              // unique per decoded image (the renderer re-uploads when it changes)
};
struct HostLighting {
    bool dynamic_lighting = false;
    bool dynamic_shadows = true;
    bool sky = false;
    float sky_rotation = 0.f; // radians about +y
    float sky_scale = 1.f;    // linear radiance scale: automatic normalisation x 2^(brightness EV)
    float sky_light = 0.f;    // 0 off, 1 on
    std::array<std::array<float, 4>, 9> sh{};
    float sh_norm = 1.f;
    std::array<float, 3> sky_sun{}; // the sky's sun irradiance (file units, x sky_scale for the scene); 0 = none (a night sky)
    float sky_median = 0.f;         // the upper hemisphere's median luminance (file units): x sky_scale / 0.35 = the light level
    // The custom sky's sun direction (world space, toward it, after Sky Rotation) drives the light and every shadow fit
    // (viewer/src/debug_viewer.cpp host_shadow_sun) while Dynamic Lighting and Sky Lighting are on and the HDRI has a clear sun.
    bool sun_from_sky = false;
    std::array<float, 3> sky_sun_dir{};
    // Where the custom sky's picture shows its sun (toward it; sky_sun_dir without its raised elevation, whatever the lighting settings);
    // zero: no clear sun (a night sky).
    std::array<float, 3> sky_sun_seen{};
    // Street Lamps (include/skate3/host_lamps.hpp finds them; map.frag host_lamp_light): 0 off, 1 automatic (lit while a custom
    // sky's light level is below dusk), 2 always on. lamp_brightness scales their light (1 = the default).
    int street_lamps = 0;
    float lamp_brightness = 1.f;
    std::array<float, 4> sun_temperature{}, lamp_temperature{}; // linear RGB at unit luminance, w = override enabled
    // Live Reflections: every reflective material (glass, water, shiny props) reflects a 256 x 256 cube rendered around the camera
    // (one face a frame, the world's opaque geometry) instead of the retail baked cube maps (vk_renderer.cpp record_reflect_face).
    bool live_reflections = false;
    // ==== reflection source ==== (user 2026-12-20: "pick between our new cubemaps the games old ass cubemaps and live reflections")
    // Without the live cube: true = Baked Cube Maps, the baked probes (reflection_probes.hpp) over the game's cube maps where the
    // map has a pack, and the wet ground's screen trace as before; false = Game Cube Maps, the game's cube maps alone, no probes,
    // and wet ground reflects the sky without the screen trace (the cheap one). Never true beside live_reflections.
    bool baked_reflections = false;
    // Atmosphere: fog 0 off, 1 light, 2 medium, 3 heavy (a haze with distance, in the horizon's colour, that hides the world's edge
    // and the horizon line); light_bloom: the strength of a soft halo in the air around lit lamps and spotlights (map.frag
    // host_light_halo), 0 off, 1 the default, up to 2.
    int fog = 0;
    float light_bloom = 0.f;
    // Fog's look (the Graphics Overhaul's Sky & Fog page, 2026-12-11, user: "make more fog settings for like darker fog"): density x the
    // fog's own (1 = as the Fog setting draws it), the distance it starts at (60 m = as it draws it), brightness x its colour (1 = its
    // own: the sky's, or the plain grey without a custom sky) and a tint (0 none = its own colour; else the tint's colour at the fog's
    // own brightness). All at their defaults = the fog exactly as before (map.frag skips the block: host_fog_look.w 0).
    struct FogLook {
        float density = 1.f, start = 60.f, brightness = 1.f;
        int tint = 0; // host_fog_tints below
        bool custom() const { return density != 1.f || start != 60.f || brightness != 1.f || tint != 0; }
        bool operator==(const FogLook&) const = default;
    } fog_look;
    // Depth of field (the Graphics Overhaul's Depth of Field page; vk_renderer.cpp record_depth_of_field, depth_of_field.frag): what is
    // nearer or farther than the focus goes soft, the blur growing with the distance from it up to `strength` x 1 % of the picture's
    // height. focus 0: on the player's skater (the distance to him each frame; the replay camera too), 1: at `distance` metres from
    // the camera. near: things in front of the focus blur too (off: only what is behind it). Off = no pass at all.
    struct DepthOfField {
        bool on = false;
        int focus = 0;
        float distance = 10.f; // m (focus 1)
        float strength = 0.5f; // 0.1..1.5
        float range = 4.f;     // m: how far from the focus things stay sharp
        bool in_front = false;
        bool operator==(const DepthOfField&) const = default;
    } dof;
    // Sun Rays (the Graphics Overhaul's Lighting page; vk_renderer.cpp sun_rays_for, sun_rays.frag): light shafts from the sun past
    // whatever stands in front of it. 0 off (no pass at all), 1 the default strength, up to 2.
    float sun_rays = 0.f;
    // God Rays (the same page; vk_renderer.cpp fit_god_ray_frame, god_rays.frag): shafts of sunlight in the air where light gets through
    // gaps in trees and past buildings; at night under the street lamps instead (lamp_rays.frag). 0 off (no pass, no shadow map), 1 the
    // default strength, up to 2.
    float god_rays = 0.f;
    // Subsurface Skin: the skater's skin (the character_skin / cac_face / cacstamp_skin programs) takes a cheap stand-in for
    // subsurface scattering on top of the game's own skin shading: light carried a little way round the terminator, red furthest,
    // and a red glow through thin edges lit from behind, from the sun and the street lamps (map.frag host_skin_scatter). 0 off,
    // 1 the default strength.
    float skin_scatter = 0.f;
    // Surface Detail (custom maps that carry them: Skater XL maps): their materials' normal maps, mask maps (occlusion, a sun
    // highlight by smoothness) and parallax occlusion from their height maps (map.frag host_detail; visual_material_flags::host_detail).
    bool surface_detail = false;
    // Ambient Occlusion (the Skater XL maps whose post-processing has it): darkening in corners, under ledges and round objects,
    // from the depth of the drawn image (ambient_occlusion.frag; FrameParams::ambient_occlusion has the map's strength).
    bool ambient_occlusion = false;
    // Neon Indicators: every location ribbon (challenge sign-up arrows, race chevrons and gates, Party Play / online indicators) gets a
    // round glowing tube along its curve under its retail glow strips (vk_renderer.cpp neon_tubes, ribbon_tube.vert / .frag), and the
    // arrows nearest the camera light their surroundings in their colour (map.frag host_neon_light).
    bool neon_indicators = false;
    bool scene_refinements = false;
    int foliage_season = 0;
    // Water (the Graphics Overhaul's Water section; map.frag host_ocean_colour, research/WATER.md 7c), with Live Reflections:
    // ocean, the sea's own shader (off: the pools' ripples on the sea too, and the retail sea's fake reflections); the planar
    // reflection's size (reflection_detail 0 640 x 360, 1 960 x 540, 2 1280 x 720, 3 1920 x 1080); and the sea's parts.
    // shader (Water Shader, user 2026-12-03: "make it so the water shader can be completely turned off and it used retail while in
    // graphics overhaul"): off, every water is the game's own whatever Live Reflections says: no planar reflections or ripples
    // (map.frag host_water_colour), no ocean (and the retail sea's ocean.reflection meshes stay), the water programs read their
    // own cube maps, not the live cube (host_water.x bit 128), and the distant water sets are not kept drawn.
    struct Water {
        bool shader = true;
        bool ocean = true;
        int reflection_detail = 2;
        bool fine_waves = true, shore_foam = true, caustics = true, glitter = true, whitecaps = true, crest_light = true;
    } water;
    // ==== weather ==== (the Weather mod, Game Settings > Mods > Weather; research/modding/WEATHER.md). Presentation only: nothing the
    // simulation reads. kind: 0 clear, 1 snow, 2 rain, 3 thunderstorm, 4 cloudy, 5 sunny, 6 after rain (weather_kind_*); intensity 0.1..1 (the
    // slider's 1..10). What the renderer draws each frame (how much has built up, the lightning) is HostWeatherFrame below, from
    // WeatherSystem.
    struct Weather {
        int kind = 0;
        float intensity = 0.5f;
        // After Rain's own slider (Wetness 1..10 as 0.1..1, 2026-12-08): how many puddles are left on ground that has otherwise dried
        float wetness = 0.3f;
        bool off = false; // the Weather mod or the Graphics Overhaul is off: no weather, at once (WeatherSystem drops everything built up)
        // ==== weather fade ==== (user 2026-12-20: "allow the user to toggle fade between weathers in the weather settings") false: a
        // change of the weather, its intensity or its wetness is there at once (WeatherSystem::update), as at a new scene
        bool fade = true;
    } weather;
};
// ==== weather ==== the setting's kinds (HostLighting::weather.kind): what falls (snow, rain, a thunderstorm) or only the sky (cloudy,
// sunny). HostWeatherFrame::kind is what falls: 0 for clear, cloudy and sunny.
// The Fog Colour choices (HostLighting::FogLook::tint): 0 the fog's own colour, then each a hue in display values (its brightness is
// replaced by the fog's own, so a tint changes the colour, Fog Brightness the darkness). HOST display choices.
struct HostFogTint { const char* name; std::array<float, 3> rgb; };
inline constexpr HostFogTint host_fog_tints[] = {
    {"Sky", {0.f, 0.f, 0.f}},           {"Grey", {0.60f, 0.60f, 0.60f}},   {"Blue", {0.50f, 0.62f, 0.82f}},
    {"Night Blue", {0.36f, 0.45f, 0.70f}}, {"Purple", {0.62f, 0.52f, 0.78f}}, {"Smog", {0.74f, 0.64f, 0.48f}},
    {"Green", {0.52f, 0.68f, 0.54f}},   {"Red", {0.78f, 0.50f, 0.46f}},
};
inline constexpr int host_fog_tint_count = static_cast<int>(sizeof(host_fog_tints) / sizeof(host_fog_tints[0]));
inline constexpr int weather_kind_clear = 0, weather_kind_snow = 1, weather_kind_rain = 2, weather_kind_storm = 3, weather_kind_cloudy = 4,
                     weather_kind_sunny = 5, weather_kind_after_rain = 6, weather_kinds = 7; // after rain: a clear sky, dried ground, puddles left
// ==== weather ==== the weather this frame (render/weather.hpp WeatherSystem::update, main thread, once a frame; the renderer reads it).
// kind: what falls (kept while it fades out after a change); amount 0..1: how much falls; snow / wet 0..1: snow lying
// and the wet ground (build up slower than the fall, also go slower); time: the weather's own clock (seconds); flash: the lightning's
// light on the scene and the clouds now (0 none, about 1 a near strike); flash_dir: toward it (unit, world); bolt: a bolt is visible:
// its foot (world, on the ground far away), the cloud base height above it, its seed (shape) and how bright (0..1).
// wheels: the player's board this frame (main.cpp reads the physics lab, never writes it): its four wheels' centres (world), which are on
// the ground, the deck's velocity (world, m/s); valid false: no board to follow. The renderer marks their tracks in lying snow
// (render/weather.hpp WeatherTracks). splashes: the spray thrown off the wheels on wet ground (WeatherSystem, its own random numbers):
// where each drop is, how it moves, how far through its life (0..1) and its size (m).
struct HostWeatherWheels {
    std::array<std::array<float, 3>, 4> position{};
    std::array<bool, 4> down{};
    std::array<float, 3> velocity{};
    float radius = 0.03f; // the wheels' (the board's physicswheels.WheelRadius): a wheel on the ground has its centre this far above it
    bool valid = false;
};
// ground: the ground under the player while snow lies (WeatherSystem: the plane through the board's wheels on the ground, a radius
// below their centres, kept while they are off it; while walking, kept while the feet stand on it): normal . x = d, round `centre`
// (world X / Z) within `reach` m. map.frag buries what stands in the snow's layer there (the wheels, the shoes: host_snow_buries).
struct HostWeatherGround {
    std::array<float, 3> normal{0.f, 1.f, 0.f};
    float d = 0.f;
    std::array<float, 2> centre{};
    float reach = 2.f;
    bool valid = false;
};
// feet: the player's feet while off the board on them (main.cpp: the solved pose's toe and foot parts, world; walking false otherwise)
// and, when the game has them (has_down), its own feet bytes (OffBoard 306 left / 307 right: TU3's feet manager, the support test that
// also starts the footstep sounds); footprints: where WeatherSystem saw a foot plant (the sole's centre, its heading, an id that only
// grows), the renderer presses each one into the snow once.
struct HostWeatherFeet {
    std::array<std::array<float, 3>, 2> toe{}, heel{}; // [0] left, [1] right
    std::array<bool, 2> down{};
    bool walking = false, has_down = false;
};
struct HostWeatherFootprint {
    std::array<float, 2> centre{}, heading{0.f, 1.f};
    std::uint32_t id = 0;
    bool left = false;
};
struct HostWeatherSplash {
    std::array<float, 3> position{}, velocity{};
    float age = 0.f, size = 0.01f;
};
struct HostWeatherFrame {
    int kind = 0;
    float intensity = 0.5f;
    float amount = 0.f, snow = 0.f, wet = 0.f;
    // The clock every weather shader moves by (the drops, the ripples, the clouds), seconds: the history tick on screen / 60, wrapped
    // at 20 minutes (main.cpp, set_host_weather_time). A replay shows the same ticks, so they are drawn where they were.
    float time = 0.f;
    // After Rain's puddles 0..1 (its Wetness, ramped): water left standing in the low spots of ground whose film of water (wet) has
    // dried, each with a damp edge (map.frag). 0 under every other weather.
    float puddles = 0.f;
    bool watery() const { return wet > 0.f || puddles > 0.f; } // anything wet to draw (the reflections' picture copies, the spray)
    float flash = 0.f;
    std::array<float, 3> flash_dir{0.f, 1.f, 0.f};
    bool bolt = false;
    std::array<float, 3> bolt_foot{};
    float bolt_top = 0.f, bolt_light = 0.f;
    std::uint32_t bolt_seed = 0;
    // the sky: overcast 0..1 how much cloud covers it (snow, rain, a storm, cloudy), sunshine 0..1 how much of a sunny day's light
    // (sunny); both ramp. The clouds' look, moving to the weather's own as it changes (never a jump): their colour (display, before the
    // scene's light level), the share of the sun they take away and how much the sky's light rises under a full cover, their cover 0..1
    // and how broken the deck is (0 one deck, 1 scattered clouds with blue between).
    float overcast = 0.f, sunshine = 0.f;
    std::array<float, 3> cloud{0.58f, 0.60f, 0.64f};
    float sun_loss = 0.f, sky_lift = 0.f, cover = 0.f, broken = 0.f;
    HostWeatherWheels wheels;
    HostWeatherGround ground;
    std::vector<HostWeatherSplash> splashes;
    HostWeatherFeet feet;
    std::vector<HostWeatherFootprint> footprints; // the last few (a missed frame loses none)
};
// ==== weather ==== the falling drops' and the bolt's shaders (SPIR-V), from the Weather pack (a `weather` .sce mod: the game reads it
// from gamedata\weather, tools/deck_viewer/weather_pack.hpp), not built into the exe. Without them the renderer draws no drops or bolt
// (the clouds, snow lying, the wet ground and the flash are map.frag's and stay).
struct HostWeatherShaders {
    std::vector<std::uint32_t> fall_vert, fall_frag, bolt_vert, bolt_frag;
    std::vector<std::uint32_t> splash_vert, splash_frag; // the spray off the wheels (a pack before 1.1.0 has none: no spray)
    // the shoe print (mod/textures/footprint.png, 1.2.0 on): RG8, R the print with its tread, G without (far off); the left foot seen
    // from above, heel in row 0, its inside on the right; 11 x 29 cm. Empty: an oval sole.
    std::vector<std::uint8_t> print;
    std::uint32_t print_width = 0, print_height = 0;
    bool complete() const { return !fall_vert.empty() && !fall_frag.empty() && !bolt_vert.empty() && !bolt_frag.empty(); }
    bool splash() const { return !splash_vert.empty() && !splash_frag.empty(); }
};
inline std::shared_ptr<const HostWeatherShaders>& host_weather_shaders_storage() { static std::shared_ptr<const HostWeatherShaders> s; return s; }
inline std::mutex& host_weather_mutex() { static std::mutex m; return m; }
inline std::shared_ptr<const HostWeatherShaders> host_weather_shaders() { std::scoped_lock lock(host_weather_mutex()); return host_weather_shaders_storage(); }
inline void set_host_weather_shaders(std::shared_ptr<const HostWeatherShaders> s) { std::scoped_lock lock(host_weather_mutex()); host_weather_shaders_storage() = std::move(s); }
inline HostWeatherFrame& host_weather_storage() { static HostWeatherFrame w; return w; }
inline HostWeatherFrame host_weather_frame() { std::scoped_lock lock(host_weather_mutex()); return host_weather_storage(); }
inline void set_host_weather_frame(const HostWeatherFrame& w) { std::scoped_lock lock(host_weather_mutex()); host_weather_storage() = w; }
inline void set_host_weather_time(float seconds) { std::scoped_lock lock(host_weather_mutex()); host_weather_storage().time = seconds; }
inline std::mutex& host_sky_mutex() { static std::mutex m; return m; }
inline HostLighting& host_lighting_storage() { static HostLighting l; return l; }
inline std::shared_ptr<const HostSkyImage>& host_sky_image_storage() { static std::shared_ptr<const HostSkyImage> i; return i; }
// The loaded world's street lamps: `heads` the lit heads (xyz, for their glow) and `lights` one per lamp (its heads grouped by
// group_lamp_heads: xyz the heads' centre, w how many heads, the light's weight). The viewer sets the detected ones when a map loads
// (debug_viewer.cpp, include/skate3/host_lamps.hpp); a mod may replace them for this district (set_host_lamp_override: a curated
// list), and an editor may show a cursor light (set_host_lamp_cursor). district: the map's name ("University").
// spots: spotlights from a mod's list (entries with a direction): x, y, z, the direction it shines and its
// size. Sizes (a mod's list; detected lamps are 1): the light's reach x size and its strength x size^2 (Lamp Size: Small 0.5,
// Medium 1, Large 2). head_sizes runs beside heads, light_sizes beside lights (empty: all 1).
enum class HostLampForm : std::uint8_t { radial, flood, softbox, tube };

struct HostLampStyle {
    std::array<float, 3> colour{1.f, 1.f, 1.f}; // linear RGB
    float intensity = 1.f, cone = 0.82f;
    bool custom_colour = false;
    HostLampForm form = HostLampForm::radial;
    float range = 0.f; // metres; zero derives the original radius from size
    // A custom map's Blender light (debug_viewer.cpp from LITE + LITX; map.frag host_lamp_reach):
    //  - day: lit day and night, whatever the Street Lamps setting (its s3_night_only off); otherwise it is lit as the street lamps;
    //  - physical: lit as Blender lights it: an inverse square softened only by the light's own size (`size`: a point / spot light's
    //    Radius, an area light's disk-equivalent radius sqrt(area / pi)), intensity from its Power (debug_viewer.cpp custom_map_lamp), a spot's
    //    cone edge softened by its Spot Blend (shape w), an area light (form softbox) from the nearest point of its rectangle
    //    (shape xyz its half width, w its half height, about the light's direction), one-sided;
    //  - shape: as above (zero for a point light).
    bool day = false, physical = false;
    std::array<float, 4> shape{};
};

struct HostLamps {
    std::string district;
    std::vector<std::array<float, 4>> lights;
    std::vector<std::array<float, 3>> heads;
    std::vector<std::array<float, 7>> spots;
    std::vector<float> head_sizes, light_sizes;
    std::vector<HostLampStyle> head_styles, light_styles, spot_styles;
    // A custom map's emissive objects (GLOW): centre xyz, radius, colour rgb (brightest channel 1), Emission Strength: map.frag draws
    // a halo in that colour around each (host_emissive_halo), soft by day, strong when the street lamps are lit.
    std::vector<std::array<float, 8>> glows;
};
// Heads within 2.2 m across and 1 m in height of a group's first head are one lamp (a four-headed lamp is one light at its heads'
// centre, weighted by its head count), so fewer lights cover more lamps.
// Heads of one size only group together; `sizes` (beside heads, empty: all 1) gives each light's size in `light_sizes`.
inline std::vector<std::array<float, 4>> group_lamp_heads(const std::vector<std::array<float, 3>>& heads, const std::vector<float>& sizes = {},
                                                          std::vector<float>* light_sizes = nullptr) {
    std::vector<std::array<float, 4>> lights;
    std::vector<std::array<float, 3>> first;
    std::vector<float> group_size;
    for (std::size_t i = 0; i < heads.size(); ++i) {
        const auto& h = heads[i];
        const float size = i < sizes.size() ? sizes[i] : 1.f;
        std::size_t g = 0;
        for (; g < first.size(); ++g) {
            const float dx = first[g][0] - h[0], dz = first[g][2] - h[2];
            if (group_size[g] == size && dx * dx + dz * dz < 2.2f * 2.2f && std::fabs(first[g][1] - h[1]) < 1.f) break;
        }
        if (g == first.size()) { first.push_back(h); group_size.push_back(size); lights.push_back({0.f, 0.f, 0.f, 0.f}); }
        lights[g][0] += h[0]; lights[g][1] += h[1]; lights[g][2] += h[2]; lights[g][3] += 1.f;
    }
    for (auto& l : lights) { l[0] /= l[3]; l[1] /= l[3]; l[2] /= l[3]; }
    if (light_sizes) *light_sizes = group_size;
    return lights;
}
inline std::shared_ptr<const HostLamps>& host_lamps_storage() { static std::shared_ptr<const HostLamps> l; return l; }
inline std::shared_ptr<const HostLamps>& host_lamps_override_storage() { static std::shared_ptr<const HostLamps> l; return l; }
inline std::optional<std::array<float, 4>>& host_lamp_cursor_storage() { static std::optional<std::array<float, 4>> c; return c; } // xyz, size
// ==== performance mode ==== Game Settings > Video Settings > Performance Mode (config.ini performance_mode, research/PERFORMANCE.md 9):
// the most frames a second, whatever it costs the picture (user, 2026-11-30: "like no shadows low render distance anything to make it
// run better"). While it is on the renderer draws the game's own lighting whatever the mods published (their settings are kept and
// come back when it is off): no Graphics Overhaul lighting, sky, lamps, fog, reflections, ocean or glow paint, so every map.frag
// feature block is out of the frame's pipeline variant, and no dynamic shadows (the baked lightmaps' stay). The other cuts read it
// too: the simple shader (map.frag OFF_PROGRAMS: the world and characters on the plain path, the sky and water on their programs)
// with its depth pre-pass (vk_renderer.cpp mp_depth_prepass), the render distance (performance_draw_distance), no bloom
// (record_bloom), the shadow atlases kept (record_shadow_passes), no MSAA from the next start (main.cpp), the shadow fits
// (debug_viewer.cpp shadows_wanted). The game keeps its full resolution (user: "its gotta be at 1440p").
inline std::atomic<bool>& host_performance_mode_storage() { static std::atomic<bool> on{false}; return on; }
// ==== skater photo ==== the game's own renderer for a picture (user, 2026-12-01: "rendering a preview should turn off the custom
// renderer same with the edit skater photo"): while a GameRendererScope lives, host_lighting() is the defaults (no Graphics Overhaul
// lighting, sky, street lamps, skin scatter, fog, reflections ...), host_lamps() is none and Performance Mode is off, whatever the
// mods and the settings published (they are kept). The Edit Skater photo and the Cosmetic Builder's Edit Skater pictures hold one
// over their off-screen draws (viewer/src/debug_viewer.cpp PhotoFrame), which run on the viewer's thread with the render thread
// joined, so no frame on screen is drawn while it lives.
inline std::atomic<int>& host_game_renderer_storage() { static std::atomic<int> scopes{0}; return scopes; }
inline bool host_game_renderer() { return host_game_renderer_storage().load(std::memory_order_relaxed) > 0; }
struct GameRendererScope {
    GameRendererScope() { host_game_renderer_storage().fetch_add(1, std::memory_order_relaxed); }
    ~GameRendererScope() { host_game_renderer_storage().fetch_sub(1, std::memory_order_relaxed); }
    GameRendererScope(const GameRendererScope&) = delete;
    GameRendererScope& operator=(const GameRendererScope&) = delete;
};
inline bool host_performance_mode() { return !host_game_renderer() && host_performance_mode_storage().load(std::memory_order_relaxed); }
inline void set_host_performance_mode(bool on) { host_performance_mode_storage().store(on, std::memory_order_relaxed); }
// Performance Mode's render distance: world clusters whose box is farther from the camera than this are not drawn (the sky, water and
// boxes over 250 m across are: visibility.hpp DrawCluster::keep_far).
inline constexpr float performance_draw_distance = 300.f;
inline HostLighting performance_host_lighting() {
    HostLighting l; // the defaults are the game's own renderer
    l.dynamic_shadows = false;
    l.water.ocean = false;
    return l;
}
// What the renderer draws: the mods' lighting, or Performance Mode's. published_host_lighting: what the mods set.
inline HostLighting published_host_lighting() { std::scoped_lock lock(host_sky_mutex()); return host_lighting_storage(); }
inline HostLighting host_lighting() {
    if (host_game_renderer()) { // the defaults; the water reflection's size stays (its target is not resized for one picture)
        HostLighting game;
        game.water.reflection_detail = published_host_lighting().water.reflection_detail;
        return game;
    }
    return host_performance_mode() ? performance_host_lighting() : published_host_lighting();
}
inline void set_host_lighting(const HostLighting& l) { std::scoped_lock lock(host_sky_mutex()); host_lighting_storage() = l; }
// ==== weather ==== what the renderer draws: none for a picture (GameRendererScope) or in Performance Mode, else the weather system's.
inline HostWeatherFrame host_weather() {
    if (host_game_renderer() || host_performance_mode()) return {};
    return host_weather_frame();
}
// The lamps in use: a mod's list for this district when it set one, else the detected ones.
inline std::shared_ptr<const HostLamps> host_lamps() {
    if (host_game_renderer()) return nullptr; // ==== skater photo ==== GameRendererScope
    std::scoped_lock lock(host_sky_mutex());
    return host_lamps_override_storage() ? host_lamps_override_storage() : host_lamps_storage();
}
inline std::shared_ptr<const HostLamps> host_detected_lamps() { std::scoped_lock lock(host_sky_mutex()); return host_lamps_storage(); }
// ==== Edit Skater light ==== (user, 2026-12-02: "when the graphics mod when on there should be a light in edit skater"): while the
// Graphics Overhaul runs and Edit Skater is open (modding/src/builtin_mods.cpp GraphicsOverhaul::frame) the renderer adds one
// spotlight over the skater (vk_renderer.cpp with_studio_light; user, same day: "it doesnt need to look like skate 3 edit skater aim
// for like a cool looking spotlight that just shows the player, make it follow the lighting temp of the lamps"): lit day and night
// whatever the Street Lamps setting (a day light, HostLampStyle::day), in the street lamps' colour. The Overhaul's sky light (a dusk
// or night HDRI, Sky Brightness turned down) left the skater a dark figure in the set. A picture (GameRendererScope) has none: the Edit Skater photo
// stays the game's own renderer ("rendering of the skater when you exit edit skater should be rendered withe graphics mod off").
inline std::atomic<bool>& host_studio_light_storage() { static std::atomic<bool> on{false}; return on; }
inline bool host_studio_light() { return !host_game_renderer() && host_studio_light_storage().load(std::memory_order_relaxed); }
inline void set_host_studio_light(bool on) { host_studio_light_storage().store(on, std::memory_order_relaxed); }
// A newly loaded map: its detected lamps. A mod's list stays when it is for this same district (a reload of the map: a new scene, a
// visit to Edit Skater, or the mod having set it a moment before the map finished loading); a list for another district and the
// cursor are dropped. (It used to be dropped always, while the mod only sends its list again when the district name changes: the
// player's lamp list vanished on a reload and the detected lamps came back; user report.)
inline void set_host_lamps(std::shared_ptr<const HostLamps> lamps) {
    std::scoped_lock lock(host_sky_mutex());
    const auto& keep = host_lamps_override_storage();
    if (keep && !(lamps && keep->district == lamps->district)) host_lamps_override_storage().reset();
    host_lamps_storage() = std::move(lamps);
    host_lamp_cursor_storage().reset();
}
// A mod's list of lamp heads for the loaded district (nullptr: back to the detected lamps).
inline void set_host_lamp_override(std::shared_ptr<const HostLamps> lamps) { std::scoped_lock lock(host_sky_mutex()); host_lamps_override_storage() = std::move(lamps); }
inline bool host_lamps_overridden() { std::scoped_lock lock(host_sky_mutex()); return host_lamps_override_storage() != nullptr; }
inline std::optional<std::array<float, 4>> host_lamp_cursor() { std::scoped_lock lock(host_sky_mutex()); return host_lamp_cursor_storage(); }
inline void set_host_lamp_cursor(std::optional<std::array<float, 4>> c) { std::scoped_lock lock(host_sky_mutex()); host_lamp_cursor_storage() = c; }
inline std::shared_ptr<const HostSkyImage> host_sky_image() { std::scoped_lock lock(host_sky_mutex()); return host_sky_image_storage(); }
inline void set_host_sky_image(std::shared_ptr<const HostSkyImage> image) {
    std::scoped_lock lock(host_sky_mutex());
    host_sky_image_storage() = std::move(image);
}
// ==== performance ==== a custom sky's decode in flight (assets::host_graphics_tick): the frame's look is not final yet, so the
// renderer starts no frame feature variant compile for its mask (research/PERFORMANCE.md section 16).
inline std::atomic<bool>& host_sky_pending_storage() { static std::atomic<bool> on{false}; return on; }
inline bool host_sky_pending() { return host_sky_pending_storage().load(std::memory_order_relaxed); }
inline void set_host_sky_pending(bool on) { host_sky_pending_storage().store(on, std::memory_order_relaxed); }
// ==== verbose log ==== (user 2026-12-20: "add verbose logging option in the settings and it adds like alot of debug shi we might
// need but also add in there shader compilation messages so i know what causes it") config.ini verbose_log (the launcher's
// Settings > Game switch), --verbose-log: more in the log (each shader's compile step by step, VERBOSE lines, the frame
// statistics). Set by the game at its start, read anywhere.
inline std::atomic<bool>& verbose_log_storage() { static std::atomic<bool> on{false}; return on; }
inline bool verbose_log() { return verbose_log_storage().load(std::memory_order_relaxed); }
inline void set_verbose_log(bool on) { verbose_log_storage().store(on, std::memory_order_relaxed); }

// RGB9E5 packing (EXT_texture_shared_exponent), the format of HostSkyImage::texels.
inline std::uint32_t pack_rgb9e5(float r, float g, float b) {
    constexpr float max_value = 65408.f; // (2^9 - 1) / 2^9 x 2^15
    const auto clampf = [](float v) { return v > 0.f ? (v < max_value ? v : max_value) : 0.f; }; // also drops NaN
    r = clampf(r); g = clampf(g); b = clampf(b);
    const float m = std::max(r, std::max(g, b));
    if (m <= 0.f) return 0u;
    int e = 0;
    std::frexp(m, &e); // m = f x 2^e, f in [0.5, 1): floor(log2(m)) = e - 1
    int shared = std::max(-16, e - 1) + 1 + 15;
    float denom = std::ldexp(1.f, shared - 15 - 9);
    if (static_cast<int>(std::floor(m / denom + .5f)) == 512) { denom *= 2.f; ++shared; }
    const auto q = [&](float v) { const auto x = static_cast<std::uint32_t>(std::floor(v / denom + .5f)); return x > 511u ? 511u : x; };
    return q(r) | (q(g) << 9) | (q(b) << 18) | (static_cast<std::uint32_t>(shared) << 27);
}
// The inverse (checks).
inline void unpack_rgb9e5(std::uint32_t v, float out[3]) {
    const float scale = std::ldexp(1.f, static_cast<int>(v >> 27) - 15 - 9);
    out[0] = static_cast<float>(v & 511u) * scale;
    out[1] = static_cast<float>((v >> 9) & 511u) * scale;
    out[2] = static_cast<float>((v >> 18) & 511u) * scale;
}

} // namespace skate3::render
