// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== replay studio ==== An Advanced Editor edit drawn in a running game (HOST, research/REPLAY_STUDIO.md): its camera as the renderer's
// (kept out of walls), its look (the replay_fx pass, the FX packs' LUT / overlay pictures), the skater's path from recorded frames.
// The editor (editor_host.hpp) and a demo render's headless copy (main.cpp --render-edit, EditRender) both draw through these, so a
// render looks as the editor showed it.
#include "skate3/replay/capture.hpp"
#include "skate3/replay/studio/fx.hpp"
#include "skate3/replay/studio/pictures.hpp"
#include "skate3/replay/studio/project.hpp"
#include "skate3/replay/studio/subject_track.hpp"

#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/host_graphics.hpp"
#include "skate3/camera_sweep.hpp"
#include "skate3/viewer/debug_viewer.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace skate3::replay::studio_play {

// ---- the edit's Graphics Overhaul (studio::Graphics) as the engine's settings. `base`: the game's own (what the edit does not set,
// the debug camera and the mouse lock, stays). Off is the retail look (as the mod switched off: modding/src/builtin_mods.cpp).
inline assets::HostGraphics host_graphics_for(const studio::Graphics& g, assets::HostGraphics base) {
    if (g.overhaul == studio::OverhaulMode::game) return base;
    const assets::HostGraphics retail;
    auto& h = base;
    if (g.overhaul == studio::OverhaulMode::off) {
        h.dynamic_lighting = retail.dynamic_lighting; h.dynamic_shadows = retail.dynamic_shadows; h.sky.clear();
        h.sky_lighting = retail.sky_lighting; h.sky_rotation = retail.sky_rotation; h.sky_brightness = retail.sky_brightness;
        h.street_lamps = retail.street_lamps; h.lamp_brightness = retail.lamp_brightness;
        h.sun_temperature_kelvin = retail.sun_temperature_kelvin; h.lamp_temperature_kelvin = retail.lamp_temperature_kelvin;
        h.live_reflections = retail.live_reflections; h.subsurface_skin = retail.subsurface_skin; h.neon_indicators = retail.neon_indicators;
        h.baked_reflections = retail.baked_reflections;
        h.surface_detail = retail.surface_detail; h.ambient_occlusion = retail.ambient_occlusion;
        h.fog = retail.fog; h.light_bloom = retail.light_bloom; h.fog_look = retail.fog_look; h.dof = retail.dof; h.sun_rays = retail.sun_rays; h.god_rays = retail.god_rays;
        h.scene_refinements = retail.scene_refinements; h.foliage_season = retail.foliage_season;
        h.weather = retail.weather; h.weather_intensity = retail.weather_intensity; h.weather_wetness = retail.weather_wetness; // ==== weather ==== (research/modding/WEATHER.md)
        h.weather_off = true;
        return h;
    }
    const auto& s = g.settings;
    h.dynamic_lighting = s.dynamic_lighting; h.dynamic_shadows = s.dynamic_shadows; h.sky_lighting = s.sky_lighting;
    h.live_reflections = s.live_reflections; h.subsurface_skin = s.subsurface_skin; h.surface_detail = s.surface_detail;
    h.ambient_occlusion = s.ambient_occlusion; h.neon_indicators = s.neon_indicators; h.scene_refinements = s.scene_refinements;
    h.foliage_season = std::clamp(s.foliage_season, 0, 5);
    h.light_bloom = std::clamp(s.light_bloom, 0.f, 2.f);
    h.fog = std::clamp(s.fog, 0, 3);
    h.street_lamps = std::clamp(s.street_lamps, 0, 2);
    h.lamp_brightness = std::clamp(s.lamp_brightness, 0.f, 4.f);
    h.sun_temperature_kelvin = s.sun_kelvin;
    h.lamp_temperature_kelvin = s.lamp_kelvin;
    h.sky.clear();
    if (!s.sky.empty()) {
        const std::filesystem::path sky(std::u8string(s.sky.begin(), s.sky.end()));
        std::error_code ec;
        if (assets::is_custom_sky_file(sky) && std::filesystem::is_regular_file(sky, ec)) h.sky = s.sky;
    }
    h.sky_rotation = s.sky_rotation;
    h.sky_brightness = std::clamp(s.sky_brightness, -10, 4);
    return h;
}
// The game's settings as an edit's (the Graphics tab's "On" starts from them).
inline studio::OverhaulSettings overhaul_settings_of(const assets::HostGraphics& h) {
    studio::OverhaulSettings s;
    if (h == assets::HostGraphics{}) return s; // the retail look: the mod's own defaults
    s.dynamic_lighting = h.dynamic_lighting; s.dynamic_shadows = h.dynamic_shadows; s.sky_lighting = h.sky_lighting;
    s.live_reflections = h.live_reflections; s.subsurface_skin = h.subsurface_skin; s.surface_detail = h.surface_detail;
    s.ambient_occlusion = h.ambient_occlusion; s.neon_indicators = h.neon_indicators; s.scene_refinements = h.scene_refinements;
    s.sky = h.sky; s.sky_rotation = h.sky_rotation; s.sky_brightness = h.sky_brightness;
    s.street_lamps = h.street_lamps; s.lamp_brightness = h.lamp_brightness;
    s.sun_kelvin = h.sun_temperature_kelvin; s.lamp_kelvin = h.lamp_temperature_kelvin;
    s.fog = h.fog; s.light_bloom = h.light_bloom; s.foliage_season = h.foliage_season;
    return s;
}
// Holds an edit's Graphics Overhaul over the game's while it shows (the editor's picture, a render's frames) and gives the game its
// own back afterwards.
class GraphicsOverride {
public:
    // Each frame: `g` shown (OverhaulMode::game: the game's own). True when the engine's settings changed this frame.
    bool show(const studio::Graphics& g) {
        if (g.overhaul == studio::OverhaulMode::game) return restore();
        if (!game_) game_ = assets::host_graphics();
        const auto want = host_graphics_for(g, *game_);
        if (assets::host_graphics() == want) return false;
        assets::set_host_graphics(want);
        return true;
    }
    bool restore() {
        if (!game_) return false;
        assets::set_host_graphics(*std::exchange(game_, std::nullopt));
        return true;
    }
    // The game's own settings (while an edit's show).
    assets::HostGraphics game() const { return game_ ? *game_ : assets::host_graphics(); }

private:
    std::optional<assets::HostGraphics> game_;
};

// The skater's path from recorded frames (a Recorder's, or a demo's decoded track), times from the first frame.
template <class Frames>
studio::SubjectTrack subject_track(const Frames& frames) {
    studio::SubjectTrack track;
    if (frames.empty()) return track;
    const double first = frames.front().time;
    for (const auto& f : frames) {
        studio::SubjectFrame s;
        s.t = f.time - first;
        s.hips = {f.hips.x, f.hips.y, f.hips.z};
        if (f.camera) {
            const auto fw = f.camera->forward();
            s.eye = {f.camera->position.x, f.camera->position.y, f.camera->position.z};
            s.forward = {fw.x, fw.y, fw.z};
            s.fov = f.camera->fov_y * 57.29578f;
            s.roll = f.camera->roll;
        } else s.eye = {f.hips.x, f.hips.y + 1.5f, f.hips.z - 3.f};
        track.add(s);
    }
    return track;
}

// The rendered image's width / height (the fisheye's lens works on it).
inline float image_aspect() {
    const auto e = assets::apt_screen();
    return e.width && e.height ? static_cast<float>(e.width) / static_cast<float>(e.height) : 16.f / 9.f;
}

// An edit's camera as the renderer's camera: with avoid_walls, a fat line from the hips up to the eye stops it short of the world.
// The look's fisheye renders a wider picture (studio::lens_render_fov), bent back to the camera's field by apply_look's pass.
inline render::FreeFlyCamera camera(viewer::DebugViewer& viewer, const studio::CameraPose& pose, Vec3 hips, bool avoid_walls, const studio::Look& look) {
    Vec3 eye{pose.eye.x, pose.eye.y, pose.eye.z};
    if (avoid_walls) {
        const Vec3 from{hips.x, hips.y + .25f, hips.z};
        if (const auto hit = research::fat_line_query(viewer.collision(), from, eye, .15f)) {
            const float k = std::max(hit->fraction - .02f, 0.f);
            eye = {from.x + (eye.x - from.x) * k, from.y + (eye.y - from.y) * k, from.z + (eye.z - from.z) * k};
        }
    }
    render::FreeFlyCamera c;
    c.position = eye;
    c.yaw = std::atan2(pose.forward.x, pose.forward.z);
    c.pitch = std::asin(std::clamp(pose.forward.y, -1.f, 1.f));
    c.roll = pose.roll;
    c.fov_y = studio::lens_render_fov(pose.fov, look.fisheye, image_aspect(), look.letterbox) * 0.017453292f;
    c.near_plane = 0.1f;
    return c;
}

// The look's LUT / overlay pictures, read from their packs when they change (a bad file: a log line and none shown).
struct LookPictures {
    std::string lut_ref, overlay_ref;
    bool lut_loaded = false, overlay_loaded = false;
    bool first = true;
};

// This frame's look: the replay_fx pass (skipped while neutral) and the game's bloom.
// `fov` the camera's vertical field of view (degrees): the fisheye bends the picture as a lens of that field would.
inline void apply_look(viewer::DebugViewer& viewer, const studio::Look& look, double t, const std::vector<studio::FxPack>& packs, LookPictures& pictures,
                       float fov) {
    if (pictures.first || look.lut != pictures.lut_ref || look.overlay != pictures.overlay_ref) {
        pictures.first = false;
        pictures.lut_ref = look.lut;
        pictures.overlay_ref = look.overlay;
        const auto read = [&](const std::string& ref, bool is_lut) -> std::optional<assets::SkateTexture> {
            if (ref.empty()) return std::nullopt;
            const auto file = studio::pack_file(packs, ref);
            if (!file) { std::cout << "REPLAY_FX " << ref << ": not in its pack\n"; return std::nullopt; }
            try { return is_lut ? studio::load_lut(*file) : studio::load_picture(*file); }
            catch (const std::exception& e) { std::cout << "REPLAY_FX " << ref << ": " << e.what() << '\n'; return std::nullopt; }
        };
        const auto lut = read(pictures.lut_ref, true), overlay = read(pictures.overlay_ref, false);
        pictures.lut_loaded = lut.has_value();
        pictures.overlay_loaded = overlay.has_value();
        viewer.set_replay_fx_textures(lut ? &*lut : nullptr, overlay ? &*overlay : nullptr);
        if (lut || overlay) std::cout << "REPLAY_FX pictures: lut " << (lut ? pictures.lut_ref : "none") << ", overlay " << (overlay ? pictures.overlay_ref : "none") << '\n';
    }
    render::FrameParams::ReplayFx fx;
    fx.exposure = look.exposure;
    fx.contrast = look.contrast;
    fx.saturation = look.saturation;
    fx.sharpen = look.sharpen;
    fx.temperature = look.temperature;
    fx.tint = look.tint;
    fx.frame_aspect = look.letterbox;
    fx.fisheye = look.fisheye;
    fx.lens_tan = std::tan(studio::lens_render_fov(fov, look.fisheye, image_aspect(), look.letterbox) * 0.008726646f);
    fx.lens_half = std::clamp(fov, studio::kFovMin, studio::kFovMax) * 0.008726646f;
    fx.chromatic = look.chromatic;
    fx.vignette = look.vignette;
    fx.scanlines = look.scanlines;
    fx.grain = look.grain;
    fx.time = static_cast<float>(t);
    fx.lut_strength = pictures.lut_loaded ? look.lut_strength : 0.f;
    fx.overlay_opacity = pictures.overlay_loaded ? look.overlay_opacity : 0.f;
    bool neutral = fx.lut_strength <= 0.f && fx.overlay_opacity <= 0.f;
    for (const auto& f : studio::kLookFields)
        if (f.member != &studio::Look::lut_strength && f.member != &studio::Look::overlay_opacity && f.member != &studio::Look::bloom &&
            std::abs(look.*f.member - f.neutral) > 1e-4f)
            neutral = false;
    viewer.set_replay_fx(neutral ? std::nullopt : std::optional<render::FrameParams::ReplayFx>(fx));
    if (std::abs(look.bloom - 1.f) > 1e-3f) { // the game's bloom, stronger / weaker (ICEUserChannelBloom's live intensity)
        viewer::DebugViewer::ReplayLook bloom;
        bloom.bloom_intensity = .5f * look.bloom;
        viewer.set_replay_look(bloom);
    }
}

// The FX pack folders a game reads: the ones it was given (--replay-fx-dir; the playtest layout passes gamedata\replay_fx), else
// `replay_fx` beside the exe and local\replay-fx.
inline std::vector<std::filesystem::path> fx_roots(const std::vector<std::filesystem::path>& given, const std::filesystem::path& exe_dir) {
    if (!given.empty()) return given;
    std::vector<std::filesystem::path> roots;
    if (!exe_dir.empty()) roots.push_back(exe_dir / "replay_fx");
    roots.push_back(std::filesystem::path("local") / "replay-fx");
    return roots;
}

// The FX packs a game reads: the built-in pack, then every pack in `roots` (a pack id already loaded is skipped).
inline std::vector<studio::FxPack> load_packs(const std::vector<std::filesystem::path>& roots, std::vector<std::string>* problems = nullptr) {
    std::vector<studio::FxPack> packs{studio::builtin_fx_pack()};
    for (auto& p : studio::load_fx_packs(roots, problems)) packs.push_back(std::move(p));
    return packs;
}

// ==== demo render ==== an edit played over a demo's re-run (main.cpp --render-edit): each rendered frame's camera and look at the clip's
// time, from the demo's own recorded frames (its track: the same path the editor showed), and the speed track for the game clock.
class EditRender {
public:
    studio::Project project;
    studio::SubjectTrack subjects;
    std::vector<studio::FxPack> packs;
    LookPictures pictures;
    GraphicsOverride graphics_;
    bool graphics_settled_ = false;

    // `edit_json`: the Advanced Editor's edit (project_json); `track`: the demo's decoded recorded frames. Throws on a bad edit.
    void load(const std::string& edit_json, const std::vector<Sample>& track, const std::vector<std::filesystem::path>& roots) {
        project = studio::project_from_json(studio::json::parse(edit_json));
        subjects = subject_track(track);
        std::vector<std::string> problems;
        packs = load_packs(roots, &problems);
        for (const auto& p : problems) std::cout << "REPLAY_FX pack not loaded: " << p << '\n';
        std::cout << "DEMO render edit: " << project.camera.size() << " camera key(s), " << project.fx.size() << " FX clip(s), " << packs.size() - 1
                  << " FX pack(s), " << subjects.size() << " recorded frames\n";
    }
    float speed(double t) const { return studio::speed_at(project, t); }
    // Each frame: the edit's Graphics Overhaul (the first time, until its sky is decoded, so the first frame has it).
    void graphics() {
        if (!graphics_.show(project.graphics) || std::exchange(graphics_settled_, true)) return;
        for (const auto& line : assets::host_graphics_settle()) std::cout << "DEMO render graphics: " << line << '\n';
        const auto h = assets::host_graphics();
        std::cout << "DEMO render graphics: the edit's Graphics Overhaul " << studio::overhaul_mode_name(project.graphics.overhaul)
                  << ", dynamic lighting " << h.dynamic_lighting << ", sky " << (h.sky.empty() ? std::string("the game's") : h.sky) << " ("
                  << assets::host_sky_status() << ")\n";
    }
    // The frame at clip time t: the camera (the renderer's) and the look.
    render::FreeFlyCamera frame(viewer::DebugViewer& viewer, double t) {
        const studio::SubjectSource source = [this](double at, float smoothing) { return subjects.subject(at, smoothing); };
        const studio::PresetLookup lookup = [this](std::string_view id) -> const studio::FxPreset* {
            for (const auto& pack : packs) for (const auto& p : pack.presets) if (p.id == id) return &p;
            return nullptr;
        };
        const auto f = studio::evaluate(project, t, source, lookup);
        const int i = project.camera.segment(t);
        const bool avoid = !project.camera.empty() && project.camera.keys[static_cast<std::size_t>(std::max(i, 0))].value.avoid_walls;
        const auto hips = subjects.subject(t, 0.f).hips;
        apply_look(viewer, f.look, t, packs, pictures, f.camera.fov);
        return camera(viewer, f.camera, Vec3{hips.x, hips.y, hips.z}, avoid, f.look);
    }
};

} // namespace skate3::replay::studio_play
