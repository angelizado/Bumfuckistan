// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// HOST (the built-in mods, research/modding/MOD_SYSTEM.md): the engine side of lighting, custom HDRI skies, the debug camera and the
// mouse lock. Retail until a mod changes it (Graphics Overhaul, Custom Logos' Mouse Lock); mods keep their own settings and menus.
//  - dynamic_lighting: the baked lightmap is switched off and the world is lit live by the sun and the sky (render/host_sky.hpp).
//  - dynamic_shadows: the cascade, world and park shadow passes and the board's deck shadow.
//  - sky: an equirectangular HDRI file (.hdr Radiance RGBE, or .exr: scanline, NONE / RLE / ZIPS / ZIP / PIZ, HALF / FLOAT), decoded on a
//    worker; empty = the retail sky. sky_lighting: its light tints / lights the scene. sky_rotation degrees, sky_brightness in stops (-10..4,
//    0 = automatic, 1 EV a step).
//  - street_lamps / lamp_brightness: the world's street lamps (found by shape at map load, include/skate3/host_lamps.hpp) light up.
// host_graphics_tick (once a frame, main thread) finishes decodes and publishes to the renderer.
#include "skate3/render/host_sky.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace skate3::assets {

inline constexpr int kMinLightTemperature = 2000;
inline constexpr int kMaxLightTemperature = 12000;

struct HostGraphics {
    bool dynamic_lighting = false;
    bool dynamic_shadows = true;
    std::string sky;        // "" = retail, else an .hdr / .exr path (UTF-8)
    bool sky_lighting = true;
    int sky_rotation = 0;   // degrees
    int sky_brightness = 0; // stops, -10..4; 0 = automatic
    bool debug_camera = false; // a mod's editor (the Lamp Editor, the Glow Painter) flies the debug camera: F2 works for it (main.cpp)
    bool mouse_lock = false;   // click-to-lock mouse (main.cpp)
    int street_lamps = 0;      // Street Lamps: 0 off, 1 auto (lit below dusk with a custom sky), 2 always on (render/host_sky.hpp)
    float lamp_brightness = 1.f; // their light, x (0..4)
    int sun_temperature_kelvin = 0, lamp_temperature_kelvin = 0; // 0 = the light's original colour
    float lamp_hue = -1.f, lamp_saturation = 1.f, lamp_value = 1.f; // the lamps' picked colour (lamp_editor_rgb) over the Kelvin; hue < 0 = none
    bool live_reflections = false; // reflections rendered live around the camera instead of the baked cube maps
    // ==== reflection source ==== with live_reflections off: the baked probes where the map has a pack, over the game's cube maps
    // (false: the game's cube maps alone, and wet ground reflects the sky without the screen trace)
    bool baked_reflections = false;
    int fog = 0;                   // 0 off, 1 light, 2 medium, 3 heavy
    float light_bloom = 0.f;       // halos around lit lights: 0 off, 1 default, up to 2
    // Fog's look and depth of field (render/host_sky.hpp HostLighting::FogLook / DepthOfField; the defaults = the fog as before, no DOF)
    render::HostLighting::FogLook fog_look;
    render::HostLighting::DepthOfField dof;
    float sun_rays = 0.f;          // light shafts from the sun: 0 off, 1 default, up to 2 (render/host_sky.hpp HostLighting::sun_rays)
    float god_rays = 0.f;          // shafts of sunlight in the air (trees, buildings): 0 off, 1 default, up to 2 (HostLighting::god_rays)
    bool subsurface_skin = false;  // the skater's skin scatters light (render/host_sky.hpp HostLighting::skin_scatter)
    bool surface_detail = false;   // custom maps' normal, mask and height maps (render/host_sky.hpp HostLighting::surface_detail)
    bool ambient_occlusion = false; // the Skater XL maps' screen-space ambient occlusion (render/host_sky.hpp HostLighting::ambient_occlusion)
    bool neon_indicators = false;  // location ribbons as glowing tubes (render/host_sky.hpp HostLighting::neon_indicators)
    bool scene_refinements = false;
    int foliage_season = 0; // original, spring, summer, autumn, winter, cherry blossom
    // Water (render/host_sky.hpp HostLighting::water): the overhaul's water at all (off: the game's own water), the sea's own shader,
    // the planar reflection's size (0 low .. 3 ultra), its parts
    bool water_shader = true;
    bool water_ocean = true;
    int water_reflection_detail = 2;
    bool water_fine_waves = true, water_shore_foam = true, water_caustics = true, water_glitter = true, water_whitecaps = true, water_crest_light = true;
    // Weather (the Weather mod; render/host_sky.hpp HostLighting::weather): 0 clear, 1 snow, 2 rain, 3 thunderstorm, 4 cloudy, 5 sunny, 6 after rain
    // (render::weather_kind_*); intensity 0.1..1; wetness 0.1..1: After Rain's Wetness (its puddles; the Intensity row is Wetness there)
    int weather = 0;
    float weather_intensity = 0.5f;
    float weather_wetness = 0.3f;
    bool weather_fade = true; // the Weather mod's Weather Fade (render/host_sky.hpp HostLighting::Weather::fade)
    // true: the Graphics Overhaul is off (its stop, the replay studio without it): no weather at all, gone at once, nothing left drying or
    // melting (Clear lets it go slowly). User, 2026-12-05: "when the graphics overhaul is off the game still renders all the puddles so
    // people dont get the frame benifit of turning it off".
    bool weather_off = false;
    // true: the Weather mod is off (its stop): the same, whatever the overhaul is. User, 2026-12-05: "make the weather mod a separate mod
    // ... you can have graphics overhaul but no weather".
    bool weather_mod_off = false;
    bool operator==(const HostGraphics&) const = default;
};
HostGraphics host_graphics();
void set_host_graphics(const HostGraphics&);
// ==== weather ==== a test run's weather (main.cpp --weather KIND[,LEVEL]): {kind 0..6, intensity 0.1..1} over the mod's setting, mods
// on or off; nullopt = the mod's.
void set_weather_override(std::optional<std::pair<int, float>> weather);
struct LampEditorRect {
    float x = 0.f, y = 0.f, width = 0.f, height = 0.f;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + width && py < y + height; }
};
enum class LampEditorWidgetKind { row, slider, swatch, wheel, button };
struct LampEditorWidget {
    LampEditorRect rect;
    LampEditorWidgetKind kind = LampEditorWidgetKind::row;
    std::string label, value, glyph;
    std::array<float, 3> colour{};
    float fraction = 0.f;
    bool highlighted = false, enabled = true;
};
struct LampEditorPanel {
    std::string title, detail;
    std::vector<LampEditorWidget> widgets;
    std::optional<std::array<float, 2>> marker, aim_marker;
    bool modal = false, grabbing = false, pointer = false, colour_wheel = false, paint_mode = false;
    float brush_radius = 0.f;
    float hue = 0.f, saturation = 0.f, value = 1.f;
    // a list on the left that stays up while the camera flies (the Challenge Maker's Place in World), `side_selected` lit
    std::string side_title;
    std::vector<std::string> side_items;
    int side_selected = -1;
    // ==== challenge editor ==== (modding/src/challenge_editor.hpp) free_layout: only `shapes` are drawn (no title card, crosshair or side
    // list), in order: a shape with text is that text (white, colour[3] its opacity; align 0 left, 1 centred, 2 right in rect), else a box
    // of colour. hide_player: the skater is not drawn. camera: the debug camera's position and forward this frame (the editor flies it; main.cpp
    // applies it while the camera is open). lock_cursor: the cursor hidden and held in place (a mouse drag that looks or orbits).
    // lines: drawn in the world (x0, y0, z0, x1, y1, z1, rgba; on_top: over the scene)
    struct Shape { LampEditorRect rect; std::array<float, 4> colour{}; std::string text; float size = 0.f; int align = 0; };
    struct Line { std::array<float, 3> from{}, to{}; std::uint32_t rgba = 0xffffffffu; bool on_top = false; };
    bool free_layout = false, hide_player = false, lock_cursor = false;
    std::vector<Shape> shapes;
    std::vector<Line> lines;
    std::optional<std::array<float, 6>> camera;
};
std::array<float, 3> lamp_editor_rgb(float hue, float saturation, float value);
const LampEditorPanel& lamp_editor_panel();
void set_lamp_editor_panel(LampEditorPanel);
void request_debug_camera_state(bool open);
std::optional<bool> take_debug_camera_state();
void set_debug_camera_active(bool);  // main.cpp, every frame: the debug camera is flying (the Lamp Editor works only then)
bool debug_camera_active();
bool take_debug_camera_toggle();
// Control Settings > Debug Camera was the Graphics Overhaul's until 2026-12-03 and is the game's own now (main.cpp, config.ini [dev]
// debug_camera): the mod, finding an On it saved, hands it over once; main.cpp takes it and switches the game's own on.
void carry_debug_camera_setting();
bool take_carried_debug_camera_setting();
std::string host_sky_status();      // "retail", "loading", "ready" or "error: ..."
bool is_custom_sky_file(const std::filesystem::path&); // .hdr / .exr

// A decoded HDRI: linear RGB floats, row 0 at the top.
struct HdrImage {
    std::uint32_t width = 0, height = 0;
    std::vector<float> rgb;
};
HdrImage load_hdr_image(const std::filesystem::path&); // .hdr or .exr by extension; throws std::runtime_error

// What the renderer needs from one image (see render/host_sky.hpp).
struct PreparedSky {
    std::string name;
    std::shared_ptr<const render::HostSkyImage> image; // at most 4096 wide
    std::array<std::array<float, 4>, 9> sh{};        // irradiance SH (A_l L_lm, rgb)
    float sh_norm = 1.f;                              // 1 / luminance of the mean irradiance
    float auto_scale = 1.f;                           // brings a brighter-than-retail sky down to the retail level (<= 1)
    float median = 0.f;                               // the upper hemisphere's median luminance (file units)
    std::array<float, 3> sun{};                       // the sun's irradiance at normal incidence (file units; 0 = no sun)
    std::array<float, 3> sun_dir{};                   // toward it (image space, before the rotation)
    // Where the sky's light comes from: the compact sun's direction, else the brightest region above the horizon (a soft or clipped
    // sun, a sunset glow) when it stands out (>= 3 x the sky median); image space. has_light_dir false: no clear sun (overcast, night).
    bool has_light_dir = false;
    std::array<float, 3> light_dir{};
    float sun_ratio = 0.f, region_ratio = 0.f;        // the candidates' strength (prepare_sky)
    std::array<float, 3> region_dir{};
};
PreparedSky prepare_sky(const HdrImage&, std::string name);

// Once a frame on the main thread: finishes the selected sky's decode and publishes render::host_lighting /
// render::host_sky_image. Returns what happened (for the log).
std::vector<std::string> host_graphics_tick();
// For checks: waits until no decode is pending, ticking; returns every message.
std::vector<std::string> host_graphics_settle();

} // namespace skate3::assets
