// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== The edit's graphics (HOST, Community Edition; user, 2026-11-30: "allow toggle of graphics overhaul in this
// and have all the graphics overhaul settings even add stuff in that realistically tanks frame rate but is fine for rendering if we
// want it to look better"). Two parts:
//  * the Graphics Overhaul for this edit: the game's own settings, off (the retail look), or on with settings of its own (every
//    setting the mod has, in assets::HostGraphics' units: assets/host_graphics.hpp). Shown in the editor while it is open and used by
//    Render Video; the game's own settings come back when the editor closes.
//  * render quality: what only Render Video does (a frame may take seconds): supersampling (the frame rendered at 2 to 4 times the
//    video's size and averaged down), MSAA up to 8x, 16x texture filtering, motion blur (several exposures a frame inside a shutter).
#pragma once

#include "skate3/replay/studio/json.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace skate3::replay::studio {

// The Graphics Overhaul's settings (assets::HostGraphics without the debug camera and the mouse lock). Defaults: the mod's own.
struct OverhaulSettings {
    bool dynamic_lighting = false;   // the world lit live by the sun and the sky (no baked lightmap)
    bool dynamic_shadows = true;
    bool sky_lighting = true;        // a custom sky lights the scene
    bool live_reflections = true;
    bool subsurface_skin = true;
    bool surface_detail = true;
    bool ambient_occlusion = true;
    bool neon_indicators = true;
    bool scene_refinements = true;
    std::string sky;                 // "" = the game's sky, else an .hdr / .exr file (UTF-8 path)
    int sky_rotation = 0;            // degrees 0..359
    int sky_brightness = 0;          // stops -10..4, 0 = automatic
    int street_lamps = 1;            // 0 off, 1 auto, 2 always on
    float lamp_brightness = 1.f;     // 0..4
    int sun_kelvin = 0, lamp_kelvin = 0; // 0 = the light's own colour, else 2000..12000
    int fog = 1;                     // 0 off, 1 light, 2 medium, 3 heavy
    float light_bloom = 1.f;         // 0..2
    int foliage_season = 0;          // 0 original, 1 spring, 2 summer, 3 autumn, 4 winter, 5 cherry blossom
    bool operator==(const OverhaulSettings&) const = default;
};

enum class OverhaulMode : std::uint8_t { game, off, on }; // the game's settings / the retail look / this edit's settings
const char* overhaul_mode_name(OverhaulMode);

// Render Video only (the editor's picture is the game's).
struct RenderQuality {
    int supersample = 1;    // 1 (off), 2, 3, 4: each frame rendered this many times wider and taller, averaged down
    int msaa = 0;           // 0 = the game's (4x), else 1 (off), 2, 4, 8 (the graphics card may allow fewer)
    int anisotropy = 0;     // 0 = the game's (8x), 16
    int blur_samples = 0;   // motion blur: exposures inside the shutter (0 = off, 2..64)
    float shutter = 180.f;  // degrees of the frame the shutter is open (10..360; 180 = a film camera)
    bool operator==(const RenderQuality&) const = default;
};

struct Graphics {
    OverhaulMode overhaul = OverhaulMode::game;
    OverhaulSettings settings;
    RenderQuality quality;
    bool operator==(const Graphics&) const = default;
};

json::Value graphics_json(const Graphics&);
Graphics graphics_from_json(const json::Value&); // missing / wrong values: the defaults (clamped to their ranges)

// Motion blur: images rendered for one video frame (evenly over the frame) and how many of the first are inside the shutter.
struct BlurPlan {
    int renders = 1;
    int exposures = 1;
};
BlurPlan blur_plan(const RenderQuality&);
// How the render's internal size and MSAA come out for a video of width x height: the supersampling factor and samples lowered
// until the frame fits (each side at most 16384, at most 64 M pixels, at most 134 M samples).
struct RenderPlan {
    int supersample = 1;
    int msaa = 0; // as RenderQuality::msaa (0 = the game's)
};
RenderPlan render_plan(const RenderQuality&, std::uint32_t width, std::uint32_t height, int game_msaa = 4);

// Turns the rendered images into video frames: each image (RGBA8) averaged down by `factor` (a box of factor x factor pixels), the
// first `exposures` of every `renders` images averaged together, in linear light. factor 1 and one render: the image as it is.
class FrameBlender {
public:
    FrameBlender(int factor = 1, BlurPlan plan = {});
    // One rendered image: true when it completes a video frame (frame(), width(), height()).
    bool add(const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height);
    const std::vector<std::uint8_t>& frame() const { return out_; }
    std::uint32_t width() const { return ow_; }
    std::uint32_t height() const { return oh_; }
    int factor() const { return factor_; }
    BlurPlan plan() const { return plan_; }
    void reset() { count_ = 0; }

private:
    int factor_ = 1;
    BlurPlan plan_;
    std::uint64_t count_ = 0;
    std::uint32_t ow_ = 0, oh_ = 0;
    std::vector<float> sum_;
    std::vector<std::uint8_t> out_;
};

} // namespace skate3::replay::studio
