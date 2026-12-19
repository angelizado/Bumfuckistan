// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== the reworked Replay Editor's model (replay/studio): keys and eases, the cameras (every mode placed and
// written back, blends between modes, cuts), shake, the look and FX packs, FX clips, speed ramps, undo, the project file.
#include "skate3/replay/studio/bundle.hpp"
#include "skate3/replay/studio/camera_rig.hpp"
#include "skate3/replay/studio/subject_track.hpp"
#include "skate3/replay/studio/fx.hpp"
#include "skate3/replay/studio/graphics.hpp"
#include "skate3/replay/studio/json.hpp"
#include "skate3/replay/studio/keys.hpp"
#include "skate3/replay/studio/project.hpp"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using namespace skate3::replay::studio;

namespace {

int failures = 0;
void check(bool ok, const char* what, int line) {
    if (!ok) { std::cerr << "FAILED line " << line << ": " << what << '\n'; ++failures; }
}
#define CHECK(x) check((x), #x, __LINE__)
bool close(float a, float b, float eps = 1e-3f) { return std::abs(a - b) <= eps; }
bool close(V3 a, V3 b, float eps = 1e-3f) { return length(a - b) <= eps; }

// A skater riding along +x at 4 m/s from (0, 0, 0), hips 0.9 m up; the game camera 3 m behind them.
Subject riding(double t, float smoothing) {
    Subject s;
    const auto x = static_cast<float>(4.0 * (t - smoothing * .5));
    s.hips = {x, .9f, 0.f};
    s.head = {x, 1.6f, 0.f};
    s.heading = kPi * .5f; // +x
    s.game_eye = {x - 3.f, 1.8f, 0.f};
    s.game_forward = normalized({1.f, -.2f, 0.f});
    s.game_fov = 62.f;
    return s;
}
const SubjectSource kRide = [](double t, float smoothing) { return riding(t, smoothing); };

void keys_and_eases() {
    FloatTrack t;
    std::uint32_t id = 0;
    CHECK(close(evaluate(t, 1.0, 7.f), 7.f));
    t.set(1.0, 10.f, id);
    t.set(3.0, 30.f, id);
    t.set(2.0, 15.f, id);
    CHECK(t.size() == 3 && t.keys[1].time == 2.0);
    CHECK(close(evaluate(t, 0.0, 0.f), 10.f) && close(evaluate(t, 9.0, 0.f), 30.f)); // held past the ends
    CHECK(close(evaluate(t, 2.0, 0.f), 15.f));                                       // passes through every key
    const auto same = t.set(2.004, 16.f, id);                                         // within half a frame: the same key
    CHECK(t.size() == 3 && t.find(same)->value == 16.f);
    t.keys[0].ease = Ease::hold;
    CHECK(close(evaluate(t, 1.9, 0.f), 10.f));
    t.keys[0].ease = Ease::linear;
    CHECK(close(evaluate(t, 1.5, 0.f), 13.f));
    t.keys[0].ease = Ease::ease_in;
    CHECK(evaluate(t, 1.5, 0.f) < 13.f);
    t.keys[0].ease = Ease::ease_out;
    CHECK(evaluate(t, 1.5, 0.f) > 13.f);
    // smooth: flat at the first key, no overshoot past a key that is a peak
    FloatTrack peak;
    peak.set(0.0, 0.f, id);
    peak.set(1.0, 10.f, id);
    peak.set(2.0, 0.f, id);
    float top = 0.f;
    for (int i = 0; i <= 200; ++i) top = std::max(top, evaluate(peak, i / 100.0, 0.f));
    CHECK(close(top, 10.f));
    CHECK(close(evaluate(peak, .01, 0.f), 0.f, .01f));
    CHECK(peak.remove(peak.keys[1].id) && peak.size() == 2);
    for (int i = 0; i <= 100; ++i) { // every ease goes from 0 to 1
        const float u = i / 100.f;
        for (int e = 0; e < 5; ++e) { const float w = ease_weight(static_cast<Ease>(e), u); CHECK(w >= -1e-6f && w <= 1.f + 1e-6f); }
    }
    CHECK(close(ease_weight(Ease::ease_in_out, .5f), .5f));
}

void every_mode_round_trips() {
    // A camera on screen written as a key of each mode comes back as the same camera (same eye, same direction).
    const Subject s = riding(2.0, 0.f);
    CameraPose pose;
    pose.eye = {6.f, 2.2f, -3.f};
    pose.forward = normalized(s.hips - pose.eye);
    pose.fov = 48.f;
    pose.roll = .1f;
    for (const CamMode mode : {CamMode::free, CamMode::orbit, CamMode::follow, CamMode::tripod, CamMode::head}) {
        CameraValue like;
        like.aim = {};
        const auto key = key_from_pose(pose, mode, s, like);
        const auto back = pose_of(place(key, s));
        CHECK(close(back.eye, pose.eye));
        CHECK(close(back.forward, pose.forward, 2e-3f));
        CHECK(close(back.fov, 48.f) && close(back.roll, .1f));
    }
    // follow turns with the skater: the same key a quarter turn later is a quarter turn round
    CameraValue follow;
    follow.mode = CamMode::follow;
    follow.offset = {0.f, 1.f, -3.f};
    Subject turned = s;
    turned.heading = 0.f; // now along +z
    const auto a = place(follow, s), b = place(follow, turned);
    CHECK(close(a.eye, s.hips + follow.aim + V3{-3.f, 1.f, 0.f}));
    CHECK(close(b.eye, s.hips + follow.aim + V3{0.f, 1.f, -3.f}));
    // game: the recorded camera
    CameraValue game;
    game.mode = CamMode::game;
    const auto g = pose_of(place(game, s));
    CHECK(close(g.eye, s.game_eye) && close(g.forward, s.game_forward) && close(g.fov, 62.f));
    // pitch (user, 2026-11-30: "pitch and roll"): orbit / tripod / game tilt by the key's pitch, and a tilted camera on screen keys back
    // as the same tilt
    CameraValue orbit;
    orbit.mode = CamMode::orbit;
    orbit.aim = {};
    const auto level = pose_of(place(orbit, s));
    orbit.pitch = .3f;
    const auto tilted = pose_of(place(orbit, s));
    CHECK(close(tilted.eye, level.eye) && close(pitch_of(tilted.forward), pitch_of(level.forward) + .3f, 1e-3f));
    for (const CamMode mode : {CamMode::orbit, CamMode::tripod}) {
        CameraValue like;
        like.aim = {};
        const auto key = key_from_pose(tilted, mode, s, like);
        CHECK(close(key.pitch, .3f, 1e-3f));
        CHECK(close(pose_of(place(key, s)).forward, tilted.forward, 2e-3f));
    }
    game.pitch = -.2f;
    CHECK(close(pitch_of(pose_of(place(game, s)).forward), pitch_of(s.game_forward) - .2f, 1e-3f));
    CHECK(key_from_pose(tilted, CamMode::game, s, orbit).pitch == 0.f); // (a game key starts on the game's own aim)
    // the field of view: 10 .. 170 degrees
    CameraValue wide;
    wide.fov = 175.f;
    CHECK(close(pose_of(place(wide, s)).fov, kFovMax));
    wide.fov = 4.f;
    CHECK(close(pose_of(place(wide, s)).fov, kFovMin));
    // the fisheye renders wider than the picture's field (its corners see further), never past 170; none: the field itself
    CHECK(close(lens_render_fov(90.f, 0.f, 16.f / 9.f, 0.f), 90.f));
    CHECK(lens_render_fov(90.f, .5f, 16.f / 9.f, 0.f) > 100.f);
    CHECK(lens_render_fov(90.f, 1.f, 16.f / 9.f, 0.f) >= lens_render_fov(90.f, .5f, 16.f / 9.f, 0.f));
    CHECK(lens_render_fov(170.f, 1.f, 16.f / 9.f, 0.f) <= kFovMax);
    CHECK(lens_render_fov(90.f, 1.f, 16.f / 9.f, 4.f / 3.f) <= lens_render_fov(90.f, 1.f, 16.f / 9.f, 0.f)); // a 4:3 frame's corners are nearer
    // a full-frame fisheye (Fisheye Border off): the Replay Editor's 10 mm narrowed until its corner is at the edge (a whole fisheye:
    // the angle grows with the radius), less so for half a fisheye; a field already inside kept
    const float ten = std::atan(15.96f / 10.f), wide_aspect = 16.f / 9.f, diagonal = std::sqrt(wide_aspect * wide_aspect + 1.f);
    const float full = full_frame_half(ten, 1.f, wide_aspect);
    CHECK(full < ten && std::abs(diagonal * full - kFullFrameEdge) < 1e-3f);
    CHECK(full_frame_half(ten, .5f, wide_aspect) > full && full_frame_half(ten, .5f, wide_aspect) < ten);
    CHECK(close(full_frame_half(.3f, 1.f, wide_aspect), .3f));
}

void camera_track() {
    CameraTrack track;
    std::uint32_t id = 0;
    // no keys: the game camera
    CHECK(close(evaluate_camera(track, 1.0, kRide).eye, riding(1.0, 0.f).game_eye));
    CameraValue orbit;
    orbit.mode = CamMode::orbit;
    orbit.offset = {0.f, 1.f, -4.f};
    CameraValue free_key;
    free_key.mode = CamMode::free;
    free_key.offset = {10.f, 3.f, 6.f};
    free_key.yaw = kPi;
    free_key.fov = 30.f;
    track.set(1.0, orbit, id);
    track.set(3.0, free_key, id);
    track.set(5.0, orbit, id);
    // through each key exactly, the orbit key moving with the skater
    CHECK(close(evaluate_camera(track, 1.0, kRide).eye, riding(1.0, 0.f).hips + orbit.aim + orbit.offset));
    CHECK(close(evaluate_camera(track, 3.0, kRide).eye, free_key.offset));
    CHECK(close(evaluate_camera(track, 5.0, kRide).eye, riding(5.0, 0.f).hips + orbit.aim + orbit.offset));
    CHECK(close(evaluate_camera(track, 3.0, kRide).fov, 30.f));
    // continuous: no jump anywhere between the keys (at most what the skater and path move in 1 ms)
    float worst = 0.f;
    for (int i = 1000; i < 5000; ++i) {
        const auto p0 = evaluate_camera(track, i / 1000.0, kRide), p1 = evaluate_camera(track, (i + 1) / 1000.0, kRide);
        worst = std::max(worst, length(p1.eye - p0.eye));
    }
    CHECK(worst < .05f);
    // a cut: the shot before holds the key before right up to it, then jumps
    track.keys[1].value.cut = true;
    const auto before = evaluate_camera(track, 2.999, kRide);
    CHECK(close(before.eye, riding(2.999, 0.f).hips + orbit.aim + orbit.offset, 1e-2f));
    CHECK(close(evaluate_camera(track, 3.0, kRide).eye, free_key.offset));
    // hold: the same
    track.keys[1].value.cut = false;
    track.keys[0].ease = Ease::hold;
    CHECK(close(evaluate_camera(track, 2.5, kRide).eye, riding(2.5, 0.f).hips + orbit.aim + orbit.offset));
}

void shake() {
    ShakeTrack t;
    std::uint32_t id = 0;
    CameraPose c;
    c.eye = {1.f, 2.f, 3.f};
    CHECK(close(apply_shake(c, evaluate_shake(t, 1.0), 1.0).eye, c.eye)); // no keys: none
    t.set(0.0, ShakeValue{1.f, 1.f}, id);
    const auto a = apply_shake(c, evaluate_shake(t, 1.0), 1.0), b = apply_shake(c, evaluate_shake(t, 1.0), 1.0);
    CHECK(close(a.eye, b.eye) && close(a.forward, b.forward)); // the same time shakes the same way (renders match the preview)
    CHECK(!close(a.forward, c.forward, 1e-5f));
    CHECK(length(a.eye - c.eye) < .1f);
}

void write(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

void packs(const std::filesystem::path& root) {
    std::filesystem::remove_all(root);
    write(root / "vx-pack" / "info.json", R"({
  // a comment line
  "type": "replay_fx", "id": "vx-pack", "name": "VX Pack", "author": "me",
  "presets": [
    {"id": "mk1", "name": "MK1", "category": "Lens", "look": {"fisheye": 0.9, "grain": 2.0}, "lut": "luts/vx.png", "overlay": "rec.png"}
  ],
  "cameras": [
    {"id": "low", "name": "Low Follow", "mode": "follow", "offset": [0.3, -0.1, -1.4], "fov": 105, "shake": {"amount": 0.3}, "fx": "mk1"}
  ]
})");
    write(root / "vx-pack" / "mod" / "luts" / "vx.png", "png");
    write(root / "vx-pack" / "rec.png", "png");
    write(root / "broken" / "info.json", R"({"type": "replay_fx", "presets": [{"id": "x", "look": {"wobble": 1}}]})");
    write(root / "escape" / "info.json", R"({"type": "replay_fx", "presets": [{"id": "x", "lut": "../../secret.png"}]})");
    write(root / "cosmetics" / "info.json", R"({"type": "cosmetics_texture"})");
    std::vector<std::string> problems;
    const auto loaded = load_fx_packs({root}, &problems);
    CHECK(loaded.size() == 1 && loaded[0].id == "vx-pack");
    CHECK(problems.size() == 3);
    for (const auto& p : problems) std::cout << "  pack refused (expected): " << p << '\n';
    if (loaded.empty()) return;
    const auto& pack = loaded[0];
    CHECK(pack.presets.size() == 1 && pack.presets[0].id == "vx-pack/mk1" && pack.presets[0].lut == "vx-pack/luts/vx.png");
    CHECK(pack.cameras.size() == 1 && pack.cameras[0].camera.mode == CamMode::follow && close(pack.cameras[0].camera.fov, 105.f));
    CHECK(pack.cameras[0].fx == "vx-pack/mk1" && pack.cameras[0].shake && close(pack.cameras[0].shake->amount, .3f));
    CHECK(pack_file(loaded, "vx-pack/luts/vx.png").has_value() && pack_file(loaded, "vx-pack/rec.png").has_value());
    CHECK(!pack_file(loaded, "vx-pack/../escape/info.json") && !pack_file(loaded, "nope/rec.png"));
    // the preset over a look: the values it names at its strength (grain clamped to 1), the rest left alone
    Look base;
    base.contrast = 1.3f;
    const auto half = apply_preset(base, pack.presets[0], .5f);
    CHECK(close(half.fisheye, .45f) && close(half.grain, .5f) && close(half.contrast, 1.3f) && half.lut == "vx-pack/luts/vx.png" && close(half.lut_strength, .5f));
    const auto builtin = builtin_fx_pack();
    CHECK(builtin.presets.size() >= 8 && builtin.cameras.size() >= 6);
    for (const auto& p : builtin.presets) for (const auto& [f, v] : p.values) { CHECK(f != nullptr); if (f) CHECK(v >= f->min && v <= f->max); }
    std::filesystem::remove_all(root);
}

void clips_and_project() {
    FxClip c;
    c.start = 1.0; c.end = 3.0; c.fade_in = .5f; c.fade_out = 1.f; c.intensity = .8f;
    CHECK(clip_weight(c, .9) == 0.f && clip_weight(c, 3.1) == 0.f);
    CHECK(close(clip_weight(c, 1.25), .4f) && close(clip_weight(c, 2.0), .8f) && close(clip_weight(c, 2.5), .4f));
    c.enabled = false; // switched off: nothing
    CHECK(clip_weight(c, 2.0) == 0.f);

    Project p;
    p.length = 10.0;
    CHECK(close(static_cast<float>(play_length(p)), 10.f));
    std::uint32_t& id = p.next_id;
    p.speed.set(0.0, 50.f, id, Ease::hold);
    CHECK(close(static_cast<float>(advance(p, 2.0, 1.0)), 2.5f));      // half speed: one second of playback is half a second of the ride
    CHECK(close(static_cast<float>(play_length(p)), 20.f, .05f));
    p.in = 2.0; p.out = 6.0;
    CHECK(close(static_cast<float>(play_length(p)), 8.f, .05f));
    CameraValue v;
    v.mode = CamMode::tripod;
    v.offset = {1.f, 2.f, 3.f};
    v.cut = true;
    p.camera.set(4.0, v, id, Ease::ease_out);
    p.shake.set(1.0, ShakeValue{.4f, 2.f}, id);
    Look l;
    l.grain = .3f;
    l.lut = "vx-pack/luts/vx.png";
    p.look.set(5.0, l, id);
    FxClip clip;
    clip.id = p.new_id();
    clip.preset = "builtin/vx";
    clip.start = 2.0; clip.end = 4.0; clip.lane = 1;
    p.fx.push_back(clip);
    clip.id = p.new_id(); // the same preset switched off over it: adds nothing, and stays off in the file
    clip.enabled = false;
    clip.lane = 0;
    p.fx.push_back(clip);
    // the file and back: every value
    const auto text = json::write(project_json(p));
    const auto q = project_from_json(json::parse(text));
    CHECK(json::write(project_json(q)) == text);
    CHECK(q.camera.size() == 1 && q.camera.keys[0].value.cut && q.camera.keys[0].ease == Ease::ease_out && close(q.camera.keys[0].value.offset, v.offset));
    CHECK(q.look.keys[0].value.lut == l.lut && close(q.look.keys[0].value.grain, .3f));
    CHECK(q.fx.size() == 2 && q.fx[0].lane == 1 && q.fx[0].enabled && !q.fx[1].enabled && q.next_id == p.next_id);
    bool refused = false;
    try { project_from_json(json::parse(R"({"format": "something else"})")); } catch (const std::exception&) { refused = true; }
    CHECK(refused);
    // the frame: the clip's preset over the look
    const auto builtin = builtin_fx_pack();
    const PresetLookup lookup = [&](std::string_view id_) -> const FxPreset* {
        for (const auto& pr : builtin.presets) if (pr.id == id_) return &pr;
        return nullptr;
    };
    const auto f = evaluate(p, 3.0, kRide, lookup);
    CHECK(close(f.look.letterbox, 1.3333f) && f.look.fisheye > .8f && close(f.speed, 50.f));
    CHECK(close(evaluate(p, 4.5, kRide, lookup).look.fisheye, 0.f));

    // undo / redo
    History h;
    Project before = p;
    h.push(p);
    p.camera.keys.clear();
    CHECK(h.undo(p) && p.camera.size() == 1);
    CHECK(h.redo(p) && p.camera.empty());
    CHECK(!h.redo(p) && h.can_undo());
}

void bundles(const std::filesystem::path& root) {
    // a project: the manifest and its files come back byte for byte; damage, unknown lines and escaping names are refused
    std::filesystem::create_directories(root);
    Bundle b;
    b.manifest = json::Value::object();
    b.manifest.set("format", "skate3-replay-project");
    b.manifest.set("edit", project_json(Project{}));
    std::vector<std::uint8_t> demo(5000);
    for (std::size_t i = 0; i < demo.size(); ++i) demo[i] = static_cast<std::uint8_t>(i * 7 + (i >> 3)); // binary, newlines included
    b.files.emplace_back("clip.s3demo", demo);
    b.files.emplace_back("fx/vx-pack/mod/luts/vx.cube", std::vector<std::uint8_t>{'L', 'U', 'T', '\n'});
    const auto file = root / "p.s3replay";
    write_bundle(file, b);
    const auto back = read_bundle(file);
    CHECK(back.manifest.string("format") == "skate3-replay-project" && back.files.size() == 2);
    CHECK(back.file("clip.s3demo") && *back.file("clip.s3demo") == demo);
    CHECK(back.file("fx/vx-pack/mod/luts/vx.cube") && back.file("fx/vx-pack/mod/luts/vx.cube")->size() == 4);
    auto bytes = bundle_bytes(b);
    for (const auto cut : {bytes.size() - 1, bytes.size() / 2, std::size_t{20}}) {
        bool refused = false;
        try { bundle_from_bytes(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(cut))); } catch (const std::exception&) { refused = true; }
        CHECK(refused);
    }
    for (const char* bad : {"../x", "/x", "a/../b", "c:/x", "a\\b", "", "a//b"}) CHECK(!safe_bundle_name(bad));
    CHECK(safe_bundle_name("fx/pack/mod/luts/a.cube"));
    Bundle evil = b;
    evil.files.emplace_back("../escape.txt", std::vector<std::uint8_t>{1});
    bool refused = false;
    try { bundle_bytes(evil); } catch (const std::exception&) { refused = true; }
    CHECK(refused);
}

void subject_track() {
    // the skater's path: positions between frames, lag averages the past, the direction of travel from the movement
    SubjectTrack track;
    for (int i = 0; i <= 120; ++i) {
        SubjectFrame f;
        f.t = i / 60.0;
        f.hips = {static_cast<float>(i) / 60.f * 6.f, .9f, 0.f}; // 6 m/s along +x
        f.eye = f.hips + V3{-3.f, 1.f, 0.f};
        f.forward = {1.f, 0.f, 0.f};
        f.fov = 70.f;
        track.add(f);
    }
    CHECK(close(track.at(.5).hips.x, 3.f) && close(track.at(-1.0).hips.x, 0.f) && close(track.at(9.0).hips.x, 12.f));
    const auto s = track.subject(1.0, 0.f);
    CHECK(close(s.hips.x, 6.f) && close(s.heading, kPi * .5f, 1e-3f) && close(s.game_fov, 70.f) && close(s.head.y, .9f + .72f));
    CHECK(track.subject(1.0, .5f).hips.x < 6.f - 1.f); // half a second of lag: well behind
}

void json_text() {
    const auto v = json::parse(R"({"a": [1, 2.5, -3e2], "b": "x\"yé", "c": {"d": true, "e": null}})");
    CHECK(v.get("a")->a.size() == 3 && v.get("a")->a[2].n == -300.0);
    CHECK(v.string("b") == "x\"y\xC3\xA9");
    CHECK(v.get("c")->boolean("d", false));
    CHECK(json::parse(json::write(v)).string("b") == v.string("b"));
    for (const char* bad : {"{", "[1,]", "{\"a\" 1}", "tru", "\"open", "{} x"}) {
        bool threw = false;
        try { json::parse(bad); } catch (const std::exception&) { threw = true; }
        CHECK(threw);
    }
}

// The edit's graphics: the overhaul's settings and the render quality survive the project file; the blur and size plans; the
// frame blender's averages (supersampling boxes, motion blur exposures) in linear light.
void graphics() {
    Project p;
    p.length = 10.0;
    CHECK(json::write(project_json(p)).find("graphics") == std::string::npos); // the defaults are not written
    p.graphics.overhaul = OverhaulMode::on;
    p.graphics.settings.dynamic_lighting = true;
    p.graphics.settings.sky = "C:/skies/dusk.hdr";
    p.graphics.settings.sky_rotation = 135;
    p.graphics.settings.sky_brightness = -3;
    p.graphics.settings.street_lamps = 2;
    p.graphics.settings.lamp_brightness = 2.5f;
    p.graphics.settings.sun_kelvin = 3500;
    p.graphics.settings.fog = 3;
    p.graphics.settings.light_bloom = 1.6f;
    p.graphics.settings.foliage_season = 4;
    p.graphics.settings.ambient_occlusion = false;
    p.graphics.quality = {3, 8, 16, 12, 270.f};
    const auto back = project_from_json(json::parse(json::write(project_json(p))));
    CHECK(back.graphics == p.graphics);
    // out of range values come back clamped
    auto g = graphics_from_json(json::parse(R"({"overhaul": "off", "settings": {"sky_rotation": -90, "sky_brightness": 9, "fog": 7,
        "sun_kelvin": 900, "lamp_kelvin": 50000, "light_bloom": 5}, "render": {"supersample": 9, "msaa": 3, "anisotropy": 4,
        "blur_samples": 1, "shutter": 1000}})"));
    CHECK(g.overhaul == OverhaulMode::off);
    CHECK(g.settings.sky_rotation == 270 && g.settings.sky_brightness == 4 && g.settings.fog == 3);
    CHECK(g.settings.sun_kelvin == 2000 && g.settings.lamp_kelvin == 12000 && close(g.settings.light_bloom, 2.f));
    CHECK(g.quality.supersample == 4 && g.quality.msaa == 0 && g.quality.anisotropy == 0 && g.quality.blur_samples == 0 && close(g.quality.shutter, 360.f));
    // blur: 8 exposures in a 180 degree shutter = 16 renders a frame; a full shutter renders only the exposures
    RenderQuality q;
    CHECK(blur_plan(q).renders == 1 && blur_plan(q).exposures == 1);
    q.blur_samples = 8;
    q.shutter = 180.f;
    CHECK(blur_plan(q).renders == 16 && blur_plan(q).exposures == 8);
    q.shutter = 360.f;
    CHECK(blur_plan(q).renders == 8);
    q.shutter = 90.f;
    CHECK(blur_plan(q).renders == 32);
    // sizes: 4x of 1080p is 7680 x 4320 (33 M pixels: fits), 4x of 4K does not (down to 2x); MSAA 8 at 2x 4K is lowered to 4
    RenderQuality big;
    big.supersample = 4;
    CHECK(render_plan(big, 1920, 1080).supersample == 4);
    CHECK(render_plan(big, 3840, 2160).supersample == 2);
    big.msaa = 8;
    CHECK(render_plan(big, 3840, 2160).msaa == 4);
    big.supersample = 1;
    CHECK(render_plan(big, 1920, 1080).msaa == 8);
    // the blender: 2x2 boxes of black and white average to the linear middle grey (sRGB 188), not 128
    FrameBlender box(2);
    std::vector<std::uint8_t> img(4 * 4 * 4, 0);
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 4; ++x) {
            const std::uint8_t v = ((x + y) & 1) ? 255 : 0;
            auto* px = &img[static_cast<std::size_t>((y * 4 + x) * 4)];
            px[0] = px[1] = px[2] = v;
            px[3] = 255;
        }
    CHECK(box.add(img.data(), 4, 4));
    CHECK(box.width() == 2 && box.height() == 2 && box.frame().size() == 16);
    CHECK(box.frame()[0] >= 186 && box.frame()[0] <= 190 && box.frame()[3] == 255);
    // motion blur: 4 renders a frame, the first 2 exposed: white then black = the middle grey; the last two are not in the frame
    FrameBlender blur(1, BlurPlan{4, 2});
    std::vector<std::uint8_t> white(4, 255), black{0, 0, 0, 255};
    CHECK(!blur.add(white.data(), 1, 1));
    CHECK(!blur.add(black.data(), 1, 1));
    CHECK(!blur.add(white.data(), 1, 1));
    CHECK(blur.add(white.data(), 1, 1));
    CHECK(blur.frame()[0] >= 186 && blur.frame()[0] <= 190);
    CHECK(!blur.add(black.data(), 1, 1)); // the next frame starts afresh
    CHECK(!blur.add(black.data(), 1, 1));
    CHECK(!blur.add(white.data(), 1, 1));
    CHECK(blur.add(white.data(), 1, 1) && blur.frame()[0] == 0);
    // factor 1 and one render: the image as it is
    FrameBlender same;
    CHECK(same.add(img.data(), 4, 4) && same.frame() == img);
}

} // namespace

int main(int argc, char** argv) {
    const std::filesystem::path scratch = argc > 1 ? std::filesystem::path(argv[1]) : std::filesystem::temp_directory_path() / "skate3_studio_tests";
    keys_and_eases();
    every_mode_round_trips();
    camera_track();
    shake();
    packs(scratch / "packs");
    clips_and_project();
    json_text();
    bundles(scratch / "bundles");
    subject_track();
    graphics();
    if (failures) { std::cerr << failures << " check(s) failed\n"; return 1; }
    std::cout << "replay studio tests passed\n";
    return 0;
}
