// SPDX-License-Identifier: GPL-3.0-only
// ==== replay studio ==== The edit's graphics: the Graphics Overhaul's settings for the edit and Render Video's quality. HOST.
#include "skate3/replay/studio/graphics.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace skate3::replay::studio {

namespace {

constexpr std::array<const char*, 3> kModeIds{"game", "off", "on"};

int clamp_kelvin(double k) {
    const int v = static_cast<int>(std::lround(k));
    return v <= 0 ? 0 : std::clamp(v, 2000, 12000);
}

// sRGB <-> linear for 8-bit values (the video's frames are sRGB)
const std::array<float, 256>& to_linear() {
    static const auto table = [] {
        std::array<float, 256> t{};
        for (int i = 0; i < 256; ++i) {
            const float c = static_cast<float>(i) / 255.f;
            t[static_cast<std::size_t>(i)] = c <= .04045f ? c / 12.92f : std::pow((c + .055f) / 1.055f, 2.4f);
        }
        return t;
    }();
    return table;
}
constexpr int kEncodeSteps = 8192;
const std::vector<std::uint8_t>& to_srgb() {
    static const auto table = [] {
        std::vector<std::uint8_t> t(kEncodeSteps + 1);
        for (int i = 0; i <= kEncodeSteps; ++i) {
            const float l = static_cast<float>(i) / kEncodeSteps;
            const float c = l <= .0031308f ? l * 12.92f : 1.055f * std::pow(l, 1.f / 2.4f) - .055f;
            t[static_cast<std::size_t>(i)] = static_cast<std::uint8_t>(std::clamp(std::lround(c * 255.f), 0L, 255L));
        }
        return t;
    }();
    return table;
}

} // namespace

const char* overhaul_mode_name(OverhaulMode m) {
    switch (m) {
    case OverhaulMode::off: return "Off";
    case OverhaulMode::on: return "On";
    default: return "Game's";
    }
}

json::Value graphics_json(const Graphics& g) {
    auto root = json::Value::object();
    root.set("overhaul", kModeIds[static_cast<std::size_t>(g.overhaul)]);
    const auto& s = g.settings;
    auto& o = root.set("settings", json::Value::object());
    o.set("dynamic_lighting", s.dynamic_lighting);
    o.set("dynamic_shadows", s.dynamic_shadows);
    o.set("sky_lighting", s.sky_lighting);
    o.set("live_reflections", s.live_reflections);
    o.set("subsurface_skin", s.subsurface_skin);
    o.set("surface_detail", s.surface_detail);
    o.set("ambient_occlusion", s.ambient_occlusion);
    o.set("neon_indicators", s.neon_indicators);
    o.set("scene_refinements", s.scene_refinements);
    o.set("sky", s.sky);
    o.set("sky_rotation", s.sky_rotation);
    o.set("sky_brightness", s.sky_brightness);
    o.set("street_lamps", s.street_lamps);
    o.set("lamp_brightness", s.lamp_brightness);
    o.set("sun_kelvin", s.sun_kelvin);
    o.set("lamp_kelvin", s.lamp_kelvin);
    o.set("fog", s.fog);
    o.set("light_bloom", s.light_bloom);
    o.set("foliage_season", s.foliage_season);
    const auto& q = g.quality;
    auto& r = root.set("render", json::Value::object());
    r.set("supersample", q.supersample);
    r.set("msaa", q.msaa);
    r.set("anisotropy", q.anisotropy);
    r.set("blur_samples", q.blur_samples);
    r.set("shutter", q.shutter);
    return root;
}

Graphics graphics_from_json(const json::Value& root) {
    Graphics g;
    if (!root.is_object()) return g;
    const auto mode = root.string("overhaul", "game");
    for (std::size_t i = 0; i < kModeIds.size(); ++i)
        if (mode == kModeIds[i]) g.overhaul = static_cast<OverhaulMode>(i);
    if (const auto* o = root.get("settings"); o && o->is_object()) {
        auto& s = g.settings;
        const OverhaulSettings d;
        s.dynamic_lighting = o->boolean("dynamic_lighting", d.dynamic_lighting);
        s.dynamic_shadows = o->boolean("dynamic_shadows", d.dynamic_shadows);
        s.sky_lighting = o->boolean("sky_lighting", d.sky_lighting);
        s.live_reflections = o->boolean("live_reflections", d.live_reflections);
        s.subsurface_skin = o->boolean("subsurface_skin", d.subsurface_skin);
        s.surface_detail = o->boolean("surface_detail", d.surface_detail);
        s.ambient_occlusion = o->boolean("ambient_occlusion", d.ambient_occlusion);
        s.neon_indicators = o->boolean("neon_indicators", d.neon_indicators);
        s.scene_refinements = o->boolean("scene_refinements", d.scene_refinements);
        s.sky = o->string("sky");
        s.sky_rotation = ((static_cast<int>(std::lround(o->number("sky_rotation", 0.0))) % 360) + 360) % 360;
        s.sky_brightness = std::clamp(static_cast<int>(std::lround(o->number("sky_brightness", 0.0))), -10, 4);
        s.street_lamps = std::clamp(static_cast<int>(std::lround(o->number("street_lamps", d.street_lamps))), 0, 2);
        s.lamp_brightness = std::clamp(static_cast<float>(o->number("lamp_brightness", d.lamp_brightness)), 0.f, 4.f);
        s.sun_kelvin = clamp_kelvin(o->number("sun_kelvin", 0.0));
        s.lamp_kelvin = clamp_kelvin(o->number("lamp_kelvin", 0.0));
        s.fog = std::clamp(static_cast<int>(std::lround(o->number("fog", d.fog))), 0, 3);
        s.light_bloom = std::clamp(static_cast<float>(o->number("light_bloom", d.light_bloom)), 0.f, 2.f);
        s.foliage_season = std::clamp(static_cast<int>(std::lround(o->number("foliage_season", 0.0))), 0, 5);
    }
    if (const auto* r = root.get("render"); r && r->is_object()) {
        auto& q = g.quality;
        q.supersample = std::clamp(static_cast<int>(std::lround(r->number("supersample", 1.0))), 1, 4);
        const int msaa = static_cast<int>(std::lround(r->number("msaa", 0.0)));
        q.msaa = msaa == 1 || msaa == 2 || msaa == 4 || msaa == 8 ? msaa : 0;
        q.anisotropy = static_cast<int>(std::lround(r->number("anisotropy", 0.0))) >= 16 ? 16 : 0;
        const int blur = static_cast<int>(std::lround(r->number("blur_samples", 0.0)));
        q.blur_samples = blur < 2 ? 0 : std::min(blur, 64);
        q.shutter = std::clamp(static_cast<float>(r->number("shutter", 180.0)), 10.f, 360.f);
    }
    return g;
}

BlurPlan blur_plan(const RenderQuality& q) {
    if (q.blur_samples < 2) return {};
    const int exposures = std::clamp(q.blur_samples, 2, 64);
    const float shutter = std::clamp(q.shutter, 10.f, 360.f);
    // renders evenly over the frame, `exposures` of them inside the shutter
    const int renders = std::clamp(static_cast<int>(std::ceil(static_cast<float>(exposures) * 360.f / shutter - 1e-3f)), exposures, 64 * 36);
    return {renders, exposures};
}

RenderPlan render_plan(const RenderQuality& q, std::uint32_t width, std::uint32_t height, int game_msaa) {
    RenderPlan plan{std::clamp(q.supersample, 1, 4), q.msaa};
    const auto pixels = [&](int f) { return static_cast<std::uint64_t>(width) * static_cast<std::uint64_t>(f) * static_cast<std::uint64_t>(height) * static_cast<std::uint64_t>(f); };
    while (plan.supersample > 1 && (width * static_cast<std::uint32_t>(plan.supersample) > 16384u || height * static_cast<std::uint32_t>(plan.supersample) > 16384u ||
                                    pixels(plan.supersample) > 64ull * 1024 * 1024))
        --plan.supersample;
    int samples = plan.msaa == 0 ? std::max(game_msaa, 1) : plan.msaa;
    while (samples > 1 && pixels(plan.supersample) * static_cast<std::uint64_t>(samples) > 134ull * 1024 * 1024) samples /= 2;
    if (samples != (plan.msaa == 0 ? std::max(game_msaa, 1) : plan.msaa)) plan.msaa = samples;
    return plan;
}

FrameBlender::FrameBlender(int factor, BlurPlan plan) : factor_(std::clamp(factor, 1, 8)), plan_(plan) {
    plan_.renders = std::max(plan_.renders, 1);
    plan_.exposures = std::clamp(plan_.exposures, 1, plan_.renders);
}

bool FrameBlender::add(const std::uint8_t* rgba, std::uint32_t width, std::uint32_t height) {
    const auto f = static_cast<std::uint32_t>(factor_);
    const std::uint32_t ow = width / f, oh = height / f;
    if (ow == 0 || oh == 0) return false;
    const std::uint64_t index = count_++ % static_cast<std::uint64_t>(plan_.renders);
    if (factor_ == 1 && plan_.renders == 1) { // the image as it is
        ow_ = ow;
        oh_ = oh;
        out_.assign(rgba, rgba + static_cast<std::size_t>(width) * height * 4);
        return true;
    }
    if (index == 0 || ow != ow_ || oh != oh_) {
        ow_ = ow;
        oh_ = oh;
        sum_.assign(static_cast<std::size_t>(ow) * oh * 3, 0.f);
    }
    if (index < static_cast<std::uint64_t>(plan_.exposures)) {
        const auto& lin = to_linear();
        for (std::uint32_t y = 0; y < oh; ++y) {
            float* row = sum_.data() + static_cast<std::size_t>(y) * ow * 3;
            for (std::uint32_t sy = 0; sy < f; ++sy) {
                const std::uint8_t* src = rgba + (static_cast<std::size_t>(y) * f + sy) * width * 4;
                for (std::uint32_t x = 0; x < ow; ++x) {
                    float r = 0.f, g = 0.f, b = 0.f;
                    const std::uint8_t* p = src + static_cast<std::size_t>(x) * f * 4;
                    for (std::uint32_t sx = 0; sx < f; ++sx, p += 4) { r += lin[p[0]]; g += lin[p[1]]; b += lin[p[2]]; }
                    row[x * 3] += r;
                    row[x * 3 + 1] += g;
                    row[x * 3 + 2] += b;
                }
            }
        }
    }
    if (index + 1 != static_cast<std::uint64_t>(plan_.renders)) return false;
    const auto& enc = to_srgb();
    const float scale = static_cast<float>(kEncodeSteps) / (static_cast<float>(plan_.exposures) * static_cast<float>(f * f));
    out_.resize(static_cast<std::size_t>(ow) * oh * 4);
    for (std::size_t i = 0, n = static_cast<std::size_t>(ow) * oh; i < n; ++i) {
        for (int c = 0; c < 3; ++c) {
            const float v = sum_[i * 3 + static_cast<std::size_t>(c)] * scale;
            out_[i * 4 + static_cast<std::size_t>(c)] = enc[static_cast<std::size_t>(std::clamp(static_cast<int>(v + .5f), 0, kEncodeSteps))];
        }
        out_[i * 4 + 3] = 255;
    }
    return true;
}

} // namespace skate3::replay::studio
