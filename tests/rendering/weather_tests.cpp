// SPDX-License-Identifier: GPL-3.0-only
// ==== weather ==== render/weather.hpp (research/modding/WEATHER.md): the weather system's ramps, its lightning and the thunder's delay,
// with no window, GPU or game files. ctest weather_system.
#include "skate3/render/weather.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace {
int failures = 0;
void check(bool ok, const char* what) {
    if (!ok) { std::printf("FAIL %s\n", what); ++failures; }
}
using skate3::render::HostLighting;
using skate3::render::WeatherSystem;
HostLighting::Weather weather(int kind, float intensity = 0.5f) { return {kind, intensity}; }
constexpr double step = 1.0 / 60.0;
const std::array<float, 3> camera{100.f, 5.f, -40.f};
} // namespace

int main() {
    { // a new scene starts at the setting's full amount; snow lies at once, nothing is wet
        WeatherSystem w(7);
        w.update(step, weather(1, 1.f), camera);
        const auto f = w.frame();
        check(f.kind == 1 && f.amount == 1.f && f.snow == 1.f && f.wet == 0.f, "scene start: full snow at once");
    }
    { // a change in the game ramps: rain comes in over 8 s, the ground soaks in ~20 s; then Clear: the rain stops over 8 s and the ground dries
        WeatherSystem w(7);
        w.update(step, weather(0), camera);
        check(w.frame().amount == 0.f, "clear: nothing falls");
        for (int i = 0; i < 4 * 60; ++i) w.update(step, weather(2, 1.f), camera);
        check(w.frame().kind == 2 && w.frame().amount > 0.45f && w.frame().amount < 0.55f, "rain half in after 4 s");
        for (int i = 0; i < 30 * 60; ++i) w.update(step, weather(2, 1.f), camera);
        check(w.frame().amount == 1.f && w.frame().wet == 1.f, "rain in and the ground soaked after 34 s");
        for (int i = 0; i < 9 * 60; ++i) w.update(step, weather(0), camera);
        check(w.frame().amount == 0.f && w.frame().wet > 0.5f, "clear: the rain stopped in 8 s, the ground still wet");
        for (int i = 0; i < 120 * 60; ++i) w.update(step, weather(0), camera);
        check(w.frame().wet == 0.f, "the ground dry after two minutes");
    }
    { // snow -> rain: the snow stops before the rain starts
        WeatherSystem w(7);
        w.update(step, weather(1), camera);
        for (int i = 0; i < 4 * 60; ++i) w.update(step, weather(2), camera);
        check(w.frame().kind == 1 && w.frame().amount < 0.6f, "snow fading out first");
        for (int i = 0; i < 10 * 60; ++i) w.update(step, weather(2), camera);
        check(w.frame().kind == 2, "then rain");
    }
    { // ==== weather fade ==== off: a change of the weather is there at once, the ground with it
        WeatherSystem w(7);
        auto rain = weather(2, 1.f), clear = weather(0);
        rain.fade = clear.fade = false;
        w.update(step, clear, camera);
        w.update(step, rain, camera);
        check(w.frame().kind == 2 && w.frame().amount == 1.f && w.frame().wet == 1.f, "fade off: rain and a soaked ground at once");
        w.update(step, clear, camera);
        check(w.frame().amount == 0.f && w.frame().wet == 0.f, "fade off: clear and dry at once");
    }
    { // only a thunderstorm makes lightning
        for (const int kind : {0, 1, 2, 4, 5}) {
            WeatherSystem w(11);
            int thunder = 0, bolts = 0;
            for (int i = 0; i < 10 * 60 * 60; ++i) {
                w.clock(static_cast<float>(std::fmod(i * step, 1200.0)));
                thunder += static_cast<int>(w.update(step, weather(kind, 1.f), camera).size());
                bolts += w.frame().bolt || w.frame().flash > 0.f;
            }
            check(thunder == 0 && bolts == 0, "no lightning without a thunderstorm");
        }
    }
    { // a forced strike: its thunder comes distance / 343 m/s after the flash
        for (const float distance : {300.f, 1715.f, 4000.f}) {
            WeatherSystem w(3);
            w.update(step, weather(2), camera);
            w.force_strike(distance, 0.4f);
            double t = 0.0, flash_at = -1.0, thunder_at = -1.0;
            float thunder_distance = 0.f;
            for (int i = 0; i < 20 * 60 && thunder_at < 0.0; ++i) {
                t += step;
                w.clock(static_cast<float>(t));
                const auto due = w.update(step, weather(2), camera);
                if (flash_at < 0.0 && w.frame().flash > 0.f) flash_at = t;
                if (!due.empty()) { thunder_at = t; thunder_distance = due.front().distance; }
            }
            const double expected = distance / skate3::render::weather_speed_of_sound;
            char what[96];
            std::snprintf(what, sizeof what, "thunder of a %.0f m strike %.2f s after its flash", distance, expected);
            check(flash_at > 0.0 && thunder_at > 0.0 && std::abs((thunder_at - flash_at) - expected) <= 2.5 * step && thunder_distance == distance, what);
        }
    }
    { // a thunderstorm: strikes at random-looking times, each thunder after its own flash, nearer = louder; the clock's, not the seed's
        const auto run = [](std::uint32_t seed) {
            WeatherSystem w(seed);
            std::vector<float> heard;
            for (int i = 0; i < 5 * 60 * 60; ++i) {
                w.clock(static_cast<float>(i * step));
                for (const auto& t : w.update(step, weather(3, 1.f), camera)) {
                    heard.push_back(t.distance);
                    check(t.distance >= 250.f && t.distance <= 6000.f, "strikes within 0.25 .. 6 km");
                    check(t.loudness > 0.f && t.loudness <= 1.f, "thunder loudness 0..1");
                }
            }
            return heard;
        };
        const auto a = run(5), b = run(9);
        check(a.size() >= 15 && a.size() <= 80, "a heavy storm: about one strike every 7 s");
        check(a == b, "one clock gives one storm, whatever the seed");
    }
    { // a replay (user, 2026-12-13: "the random like thunderbolts in the sky dont show up in replays"): the same lightning at the same
      // tick, played back to front by another system; paused on a flash it stays lit; no thunder unless the clock runs on
        struct Lit { float flash; bool bolt; std::uint32_t seed; };
        std::vector<Lit> live;
        int flashes = 0;
        {
            WeatherSystem w(5);
            for (int i = 0; i < 2 * 60 * 60; ++i) {
                w.clock(static_cast<float>(i) / 60.f);
                w.update(step, weather(3, 1.f), camera);
                const auto f = w.frame();
                live.push_back({f.flash, f.bolt, f.bolt ? f.bolt_seed : 0u});
                flashes += f.flash > 0.f;
            }
        }
        WeatherSystem r(77);
        int same = 0, thunder = 0, lit = -1;
        for (int i = static_cast<int>(live.size()) - 1; i >= 0; --i) {
            r.clock(static_cast<float>(i) / 60.f);
            thunder += static_cast<int>(r.update(step, weather(3, 1.f), camera).size());
            const auto f = r.frame();
            same += f.flash == live[i].flash && f.bolt == live[i].bolt && (f.bolt ? f.bolt_seed : 0u) == live[i].seed;
            if (lit < 0 && f.bolt) lit = i;
        }
        check(flashes > 60 && same == static_cast<int>(live.size()), "replay: the same flashes and bolts at the same ticks, back to front");
        check(thunder == 0, "replay: no thunder played backwards");
        bool held = lit >= 0;
        for (int n = 0; n < 30 && held; ++n) {
            r.clock(static_cast<float>(lit) / 60.f);
            thunder += static_cast<int>(r.update(step, weather(3, 1.f), camera).size());
            held = r.frame().bolt && r.frame().flash == live[lit].flash;
        }
        check(held && thunder == 0, "replay: paused on a bolt, it stays lit (and nothing is heard)");
        WeatherSystem wrap(1);
        int across = 0;
        for (int i = 0; i < 60 * 60; ++i) { // the clock wraps at 20 minutes: the slots before it are the same strikes
            wrap.clock(static_cast<float>(std::fmod(1170.0 + i * step, 1200.0)));
            across += static_cast<int>(wrap.update(step, weather(3, 1.f), camera).size());
        }
        check(across >= 3, "the clock wrapping at 20 minutes keeps the storm going");
    }
    { // the bolt: one seed one shape, from the cloud base down to its foot
        const std::array<float, 3> foot{1000.f, -20.f, 300.f};
        const auto a = skate3::render::weather_bolt(42, foot, 800.f), b = skate3::render::weather_bolt(42, foot, 800.f);
        check(!a.empty() && a.size() == b.size(), "bolt: same seed, same segments");
        bool reaches = false;
        float top = -1e9f;
        for (const auto& s : a) {
            if (s.b == foot) reaches = true;
            top = std::max(top, std::max(s.a[1], s.b[1]));
        }
        check(reaches, "bolt: the main channel ends at its foot");
        check(top > foot[1] + 600.f, "bolt: it starts up at the cloud base");
    }
    { // the wheels' tracks in snow: a wheel on the ground draws its line, one in the air draws none, and the square follows the board
        using skate3::render::WeatherTracks;
        WeatherTracks t;
        t.follow(100.f, -50.f);
        check(t.placed() && !t.take_dirty().empty(), "tracks: placed round the board, everything to upload");
        for (int i = 0; i <= 30; ++i) t.wheel(0, {100.f + 0.1f * static_cast<float>(i), 0.f, -50.f}, true); // 3 m in 10 cm frames
        check(t.at(101.5f, -50.f) > 150 && t.at(101.5f, -49.8f) == 0, "tracks: a line along the wheel's path, about as wide as the wheel");
        const auto dirty = t.take_dirty();
        check(!dirty.empty() && dirty.size() <= 31 && std::all_of(dirty.begin(), dirty.end(), [](const auto& r) { return r.w < 10 && r.h < 10; }),
              "tracks: only the line's rectangles to upload (one small one a stamp)");
        t.wheel(1, {100.f, 0.f, -48.f}, false);
        t.wheel(1, {103.f, 0.f, -48.f}, false);
        check(t.at(101.5f, -48.f) == 0, "tracks: none from a wheel off the ground");
        t.wheel(2, {100.f, 0.f, -46.f}, true);
        t.wheel(2, {104.f, 0.f, -46.f}, true); // jumped 4 m: a new line, not one across the gap
        check(t.at(102.f, -46.f) == 0 && t.at(104.f, -46.f) > 100, "tracks: a jump starts a new line");
        // ride 15 m on: the square stays (a quarter of it is 20.5 m); 60 m: it re-centres and the old track has left it
        t.follow(115.f, -50.f);
        check(t.at(101.5f, -50.f) > 150, "tracks: kept while the board is within a quarter of the square");
        t.follow(160.f, -50.f);
        check(t.origin_x() > 100.f && t.at(101.5f, -50.f) == 0, "tracks: the square moved on, the old track left it");
        for (int i = 0; i <= 10; ++i) t.wheel(3, {160.f + 0.1f * static_cast<float>(i), 0.f, -50.f}, true);
        check(t.at(160.5f, -50.f) > 150, "tracks: the new square takes new tracks");
        // the cells that came in where the old track was (wrapped texels) are clear
        const float span = WeatherTracks::size * WeatherTracks::cell;
        check(101.5f + span > t.origin_x() && 101.5f + span < t.origin_x() + span && t.at(101.5f + span, -50.f) == 0,
              "tracks: wrapped cells cleared (the old track's texels, now a cell of the new square)");
        t.clear();
        check(!t.placed() && t.at(160.5f, -50.f) == 0, "tracks: cleared when the snow melts");
    }
    { // the Graphics Overhaul switched off: everything gone at once (Clear inside it dries slowly), back at full when switched on
        WeatherSystem w(11);
        for (int i = 0; i < 120; ++i) w.update(step, weather(2, 0.8f), camera);
        check(w.frame().wet > 0.5f && w.frame().amount == 1.f, "off: raining and wet before");
        HostLighting::Weather off = weather(0, 0.5f);
        off.off = true;
        w.update(step, off, camera);
        const auto f = w.frame();
        check(f.amount == 0.f && f.wet == 0.f && f.snow == 0.f && f.flash == 0.f && !f.bolt && f.splashes.empty(), "off: no weather at once");
        w.update(step, weather(2, 0.8f), camera);
        check(w.frame().amount == 1.f && w.frame().wet > 0.5f, "off: switched on again, the rain at full at once");
        WeatherSystem c(11);
        for (int i = 0; i < 120; ++i) c.update(step, weather(2, 0.8f), camera);
        for (int i = 0; i < 60; ++i) c.update(step, weather(0, 0.8f), camera);
        check(c.frame().wet > 0.4f, "Clear (the overhaul on): the ground still drying a second later");
        HostLighting::Weather cloudy_off = weather(4, 0.8f);
        cloudy_off.off = true;
        WeatherSystem s(11);
        s.update(step, weather(4, 0.8f), camera);
        check(s.frame().overcast == 1.f, "off: cloudy before");
        s.update(step, cloudy_off, camera);
        check(s.frame().overcast == 0.f && s.frame().sunshine == 0.f, "off: the clouds gone at once too");
    }
    { // Cloudy (4) and Sunny (5): only the sky; nothing falls, lies or gets wet
        WeatherSystem w(3);
        w.update(step, weather(4, 1.f), camera);
        auto f = w.frame();
        check(f.kind == 0 && f.amount == 0.f && f.snow == 0.f && f.wet == 0.f && f.overcast == 1.f && f.sunshine == 0.f,
              "cloudy: a full cover at a scene's start, nothing falling");
        check(f.broken < 0.05f && f.sun_loss > 0.8f, "heavy cloudy: one deck, the sun mostly gone");
        WeatherSystem light(3);
        light.update(step, weather(4, 0.1f), camera);
        check(light.frame().broken > 0.9f && light.frame().sun_loss < 0.25f, "light cloudy: scattered clouds, the sun mostly out");
        WeatherSystem sunny(3);
        sunny.update(step, weather(5, 0.5f), camera);
        f = sunny.frame();
        check(f.kind == 0 && f.amount == 0.f && f.overcast == 0.f && f.sunshine == 1.f, "sunny: a sunny day's light, no cloud");
        for (int i = 0; i < 4 * 60; ++i) sunny.update(step, weather(4, 1.f), camera);
        check(sunny.frame().sunshine > 0.45f && sunny.frame().sunshine < 0.55f && sunny.frame().overcast > 0.45f && sunny.frame().overcast < 0.55f,
              "sunny -> cloudy: the sun gives way as the clouds come over 8 s");
        WeatherSystem none(3);
        for (int i = 0; i < 600; ++i) none.update(step, weather(0), camera);
        check(none.frame().overcast == 0.f && none.frame().sunshine == 0.f, "clear: neither");
        for (int i = 0; i < 600; ++i) none.update(step, weather(5), camera);
        none.update(step, weather(4), camera);
        check(none.frame().overcast > 0.f && std::abs(none.frame().cover - (0.75f + 0.25f * 0.5f)) < 1e-4f,
              "clouds coming into a clear sky take their own look at once (no blend from an old one)");
    }
    { // rain -> cloudy: the cover stays (no clear sky between), the rain stops, the clouds' look moves over to cloudy's without a jump
        WeatherSystem w(3);
        w.update(step, weather(2, 1.f), camera);
        const auto rain = w.frame();
        float least = 1.f, jump = 0.f;
        auto before = rain;
        for (int i = 0; i < 30 * 60; ++i) {
            w.update(step, weather(4, 1.f), camera);
            const auto f = w.frame();
            least = std::min(least, f.overcast);
            for (std::size_t c = 0; c < 3; ++c) jump = std::max(jump, std::abs(f.cloud[c] - before.cloud[c]));
            jump = std::max(jump, std::abs(f.sun_loss - before.sun_loss));
            before = f;
        }
        const auto f = w.frame();
        check(least == 1.f && f.amount == 0.f && f.kind == 0, "rain -> cloudy: the rain stops under a cover that stays");
        check(f.cloud[0] > rain.cloud[0] + 0.05f && jump < 0.01f, "rain -> cloudy: the clouds lighten smoothly");
    }
    { // footprints: a planted foot leaves one, a lifted (swinging) foot none, a step a new one; the print lies along the foot
        skate3::render::WeatherSystem w(5);
        w.scene_start();
        skate3::render::HostWeatherFeet feet;
        feet.walking = true;
        const auto put = [&](int i, float x, float y, float z) { feet.toe[i] = {x, y, z + 0.07f}; feet.heel[i] = {x, y + 0.08f, z - 0.07f}; };
        put(0, 0.f, 0.02f, 0.f);
        put(1, 0.25f, 0.02f, 0.f);
        for (int i = 0; i < 10; ++i) { w.feet(feet); w.update(1.0 / 60.0, {1, 0.8f}, {0.f, 2.f, -3.f}); }
        auto prints = w.frame().footprints;
        check(prints.size() == 2, "footprints: standing leaves one under each foot");
        check(prints.size() == 2 && std::abs(prints[0].heading[1] - 1.f) < 1e-3f, "footprints: the print points along the foot");
        // the right foot swings forward (lifted 10 cm, moving), then plants 0.7 m on
        for (int i = 1; i <= 20; ++i) { put(1, 0.25f, 0.12f, 0.035f * static_cast<float>(i)); w.feet(feet); w.update(1.0 / 60.0, {1, 0.8f}, {0.f, 2.f, -3.f}); }
        check(w.frame().footprints.size() == 2, "footprints: none from a swinging foot");
        for (int i = 0; i < 10; ++i) { put(1, 0.25f, 0.02f, 0.7f); w.feet(feet); w.update(1.0 / 60.0, {1, 0.8f}, {0.f, 2.f, -3.f}); }
        prints = w.frame().footprints;
        check(prints.size() == 3 && std::abs(prints.back().centre[1] - (0.7f + WeatherSystem::sole_ahead)) < 0.01f && prints.back().id == 3,
              "footprints: a step leaves a new one (the sole's centre sole_ahead along the foot from the parts' midpoint)");
        feet.walking = false;
        w.feet(feet);
        w.update(1.0 / 60.0, {1, 0.8f}, {0.f, 2.f, -3.f});
        check(w.frame().footprints.size() == 3, "footprints: kept for the renderer after the skater steps on the board");
        // into the track map: the print's id over the sole (29 x 11 cm along its heading) and a cell round it, nothing beyond; a reused
        // id lets go of the old print's cells
        skate3::render::WeatherTracks t;
        t.follow(10.f, 10.f);
        t.footprint({10.f, 10.f}, {0.f, 1.f}, 7);
        check(t.print_at(10.f, 10.f) == 7 && t.print_at(10.f, 10.14f) == 7 && t.print_at(10.06f, 10.f) == 7 && t.print_at(10.2f, 10.f) == 0 &&
              t.print_at(10.f, 10.3f) == 0 && t.at(10.f, 10.f) == 0, "footprints: the print's id over the sole, not the wheels' cut");
        t.forget_print(7, {10.f, 10.f});
        check(t.print_at(10.f, 10.f) == 0, "footprints: a reused id lets go of the old print");
    }
    { // footprints from the game's own feet bytes (OffBoard 306 / 307): down is the game's word whatever the heights; a print once the
      // foot has settled (0.08 s), a short touch printed as it lifts where it was down
        skate3::render::WeatherSystem w(5);
        w.scene_start();
        skate3::render::HostWeatherFeet feet;
        feet.walking = feet.has_down = true;
        const auto put = [&](int i, float x, float y, float z) { feet.toe[i] = {x, y, z + 0.07f}; feet.heel[i] = {x, y + 0.08f, z - 0.07f}; };
        put(0, 0.f, 0.3f, 0.f); // both well above the "ground": only the bytes say down
        put(1, 0.25f, 0.3f, 0.f);
        const auto tick = [&] { w.feet(feet); w.update(1.0 / 60.0, {1, 0.8f}, {0.f, 2.f, -3.f}); };
        feet.down = {true, false};
        for (int i = 0; i < 3; ++i) tick();
        check(w.frame().footprints.empty(), "feet bytes: no print before the foot has settled");
        for (int i = 0; i < 4; ++i) tick();
        auto prints = w.frame().footprints;
        check(prints.size() == 1 && prints[0].left, "feet bytes: the left foot (306 down) printed once settled; the right (307 up) not");
        feet.down = {true, true}; // the right foot touches down for 2 frames, then lifts somewhere else
        put(1, 0.25f, 0.3f, 0.6f);
        tick(); tick();
        feet.down = {true, false};
        put(1, 0.25f, 0.4f, 0.9f);
        tick();
        prints = w.frame().footprints;
        check(prints.size() == 2 && !prints.back().left && std::abs(prints.back().centre[1] - (0.6f + WeatherSystem::sole_ahead)) < 0.01f,
              "feet bytes: a short touch is printed as it lifts, where it was down");
        for (int i = 0; i < 30; ++i) tick();
        check(w.frame().footprints.size() == 2, "feet bytes: a foot that stays down prints once");
    }
    // After Rain's puddle field: a stretch along x (at z) that is all puddle (wet) or all dry for that amount, from `from` on; -1: none
    const auto stretch = [](bool wet, float amount, float length, float z, float from = 0.f) {
        for (float x = from; x < from + 2000.f; x += 0.25f) {
            bool all = true;
            for (float d = 0.f; d <= length && all; d += 0.05f)
                all = (WeatherSystem::puddle_at(amount, WeatherSystem::puddle_field(x + d, z)) >= 1.f) == wet &&
                      (wet || WeatherSystem::puddle_at(amount, WeatherSystem::puddle_field(x + d, z)) == 0.f);
            if (all) return x;
        }
        return -1.f;
    };
    { // splashes from the feet on wet ground (rain; after rain only in its puddles), none in snow or on dry ground; more on a run
        const auto drops = [](int kind, float pace, float x0 = 0.f, float wetness = 0.3f) {
            skate3::render::WeatherSystem w(9);
            w.scene_start();
            skate3::render::HostWeatherFeet feet;
            feet.walking = feet.has_down = true;
            std::size_t most = 0;
            for (int i = 0; i < 120; ++i) { // a step every 20 frames, the walker moving `pace` m/s back and forth along 1.5 m of x
                const float s = std::fmod(pace * static_cast<float>(i + 1) / 60.f, 3.f);
                const float x = x0 + 0.07f + (s < 1.5f ? s : 3.f - s);
                const bool left = (i / 20) % 2 == 0;
                for (int f = 0; f < 2; ++f) { feet.toe[f] = {x + 0.07f, 0.02f, f * 0.2f}; feet.heel[f] = {x - 0.07f, 0.1f, f * 0.2f}; }
                feet.down = {left, !left};
                w.feet(feet);
                w.update(1.0 / 60.0, {kind, 0.8f, wetness}, {0.f, 2.f, -3.f});
                most = std::max(most, w.splash_count());
            }
            return most;
        };
        // a walk whose feet (z 0 and 0.2, x over 1.7 m) are in one of After Rain's puddles at Wetness 10 all the way, or on dry ground
        float in_puddle = -1.f;
        for (float from = 0.f; from < 2000.f && in_puddle < 0.f;) {
            const float x = stretch(true, 1.f, 1.8f, 0.f, from);
            if (x < 0.f) break;
            if (stretch(true, 1.f, 1.8f, 0.2f, x) == x) in_puddle = x;
            else from = x + 0.25f;
        }
        const float dry = stretch(false, 1.f, 1.8f, 0.f);
        check(in_puddle >= 0.f && dry >= 0.f && stretch(false, 1.f, 1.8f, 0.2f, dry) == dry, "after rain: the field has puddles and dry stretches");
        check(drops(2, 1.4f) > 3 && drops(6, 1.4f, in_puddle, 1.f) > 3, "foot splashes: walking in the rain and in an after-rain puddle throws drops");
        check(drops(0, 1.4f) == 0 && drops(1, 1.4f) == 0, "foot splashes: none on dry ground or in snow");
        check(drops(6, 1.4f, dry, 1.f) == 0, "foot splashes: none on after rain's dried ground");
        check(drops(6, 3.5f, in_puddle, 1.f) > drops(6, 1.0f, in_puddle, 1.f), "foot splashes: more on a run than a walk");
    }
    { // after rain (6, 2026-12-08): a clear sky, nothing falling, the ground dried, its puddles at the Wetness; rain -> after rain dries
        WeatherSystem w(4);
        w.update(step, {6, 0.5f, 0.3f}, camera);
        auto f = w.frame();
        check(f.kind == 0 && f.amount == 0.f && f.wet == 0.f && std::abs(f.puddles - 0.3f) < 1e-4f && f.snow == 0.f && f.overcast == 0.f &&
                  f.sunshine == 0.f,
              "after rain: at a scene's start no clouds, nothing falls, the ground dry but for its puddles (Wetness 3)");
        WeatherSystem r(4);
        r.update(step, weather(2, 0.8f), camera);
        for (int i = 0; i < 30 * 60; ++i) r.update(step, {6, 0.8f, 0.5f}, camera);
        f = r.frame();
        check(f.amount == 0.f && f.kind == 0 && f.wet > 0.5f && f.wet < 0.9f && std::abs(f.puddles - 0.5f) < 1e-4f && f.overcast == 0.f,
              "rain -> after rain: in 30 s the rain stopped, the clouds gone, the puddles at the Wetness, the ground drying");
        for (int i = 0; i < 80 * 60; ++i) r.update(step, {6, 0.8f, 0.5f}, camera);
        check(r.frame().wet == 0.f && std::abs(r.frame().puddles - 0.5f) < 1e-4f, "and dry after 110 s but for the puddles");
        for (int i = 0; i < 60 * 60; ++i) r.update(step, {6, 0.8f, 0.2f}, camera);
        check(std::abs(r.frame().puddles - 0.2f) < 1e-4f, "a lower Wetness: the puddles shrink to it");
        int thunder = 0;
        for (int i = 0; i < 10 * 60 * 60; ++i) {
            r.clock(static_cast<float>(std::fmod(i * step, 1200.0)));
            thunder += static_cast<int>(r.update(step, {6, 1.f, 0.5f}, camera).size());
        }
        check(thunder == 0, "after rain: no lightning");
        for (int i = 0; i < 130 * 60; ++i) r.update(step, weather(0), camera);
        check(r.frame().puddles == 0.f && r.frame().wet == 0.f, "after rain -> clear: the puddles dried in about two minutes");
        // how much of the ground is puddle at each Wetness (the field over a square kilometre, every 2 m)
        double share[4]{};
        const float amounts[4] = {0.1f, 0.3f, 0.5f, 1.f};
        int samples = 0;
        for (float x = -500.f; x < 500.f; x += 2.f)
            for (float z = -500.f; z < 500.f; z += 2.f) {
                const float field = WeatherSystem::puddle_field(x, z);
                for (int k = 0; k < 4; ++k) share[k] += WeatherSystem::puddle_at(amounts[k], field);
                ++samples;
            }
        for (auto& s : share) s /= samples;
        std::printf("    after rain puddles: Wetness 1 %.1f %%, 3 %.1f %%, 5 %.1f %%, 10 %.1f %% of flat open ground\n", 100 * share[0], 100 * share[1],
                    100 * share[2], 100 * share[3]);
        check(share[0] > 0.008 && share[0] < 0.03 && share[1] > 0.035 && share[1] < 0.075 && share[2] > 0.07 && share[2] < 0.12 &&
                  share[3] > 0.16 && share[3] < 0.25,
              "after rain: puddles cover about 2 / 5 / 9 / 20 % of flat ground at Wetness 1 / 3 / 5 / 10");
    }
    { // the spray off the wheels: only on wet ground (after rain: only in its puddles, on flat ground), only moving, more the faster
        const auto count = [](int kind, float speed, bool down, float x0 = 0.f, float tilt = 0.f) {
            skate3::render::WeatherSystem w(3);
            w.scene_start();
            skate3::render::HostWeatherWheels wheels;
            wheels.valid = true;
            // a board's four wheels (two trucks 0.6 m apart, 0.15 m wide), the ground under them rising `tilt` m a metre across
            for (std::size_t i = 0; i < 4; ++i) {
                const float along = (i / 2) * 0.6f, across = (i % 2) * 0.15f;
                wheels.position[i] = {x0 + along, 0.05f + tilt * across, across};
                wheels.down[i] = down;
            }
            wheels.velocity = {speed, 0.f, 0.f};
            std::size_t most = 0;
            for (int i = 0; i < 60; ++i) {
                w.board(wheels); // (held in place: the puddle under it stays)
                w.update(1.0 / 60.0, {kind, 0.6f, 1.f}, {0.f, 2.f, 5.f});
                most = std::max(most, w.splash_count());
            }
            return most;
        };
        {
            float in_puddle = -1.f;
            for (float from = 0.f; from < 2000.f && in_puddle < 0.f;) {
                const float x = stretch(true, 1.f, 0.6f, 0.f, from);
                if (x < 0.f) break;
                if (stretch(true, 1.f, 0.6f, 0.15f, x) == x) in_puddle = x;
                else from = x + 0.25f;
            }
            const float dry = stretch(false, 1.f, 0.6f, 0.f);
            check(in_puddle >= 0.f && dry >= 0.f && stretch(false, 1.f, 0.6f, 0.15f, dry) == dry, "after rain: the field has board-sized puddles");
            check(count(6, 6.f, true, in_puddle) > 50, "spray: rolling through an after-rain puddle throws drops");
            check(count(6, 6.f, true, dry) == 0, "spray: none on after rain's dried ground");
            check(count(6, 6.f, true, in_puddle, 0.4f) == 0, "spray: none from the puddle field on a slope (no puddle stands there)");
        }
        check(count(2, 6.f, true) > 50, "spray: rolling on wet ground throws drops");
        check(count(2, 10.f, true) > count(2, 3.f, true), "spray: more the faster");
        check(count(2, 0.3f, true) == 0, "spray: none standing still");
        check(count(2, 6.f, false) == 0, "spray: none with the wheels off the ground");
        check(count(1, 6.f, true) == 0, "spray: none on snow");
        check(count(0, 6.f, true) == 0, "spray: none on dry ground");
        skate3::render::WeatherSystem w(3);
        w.scene_start();
        skate3::render::HostWeatherWheels wheels;
        wheels.valid = true;
        wheels.down = {true, true, true, true};
        wheels.velocity = {8.f, 0.f, 0.f};
        bool above = true;
        for (int i = 0; i < 30; ++i) {
            w.board(wheels);
            w.update(1.0 / 60.0, {2, 1.f}, {0.f, 2.f, 5.f});
            for (const auto& s : w.frame().splashes) above = above && s.position[1] >= -0.07f && s.age >= 0.f && s.age <= 1.f;
        }
        check(above, "spray: drops stay over the ground they left, their age 0..1");
    }
    { // the ground under the player for burying what stands in the snow's layer (map.frag host_snow_buries)
        // a board on ground rising 0.1 m a metre along x (y = 0.1 x + 0.2), wheels a radius above it, in `order`, `lift` m higher
        const auto board = [](std::array<std::size_t, 4> order, std::array<bool, 4> down, float lift = 0.f, float x0 = 3.f) {
            skate3::render::HostWeatherWheels wheels;
            wheels.valid = true;
            wheels.radius = 0.028f;
            const float rise = std::sqrt(1.f + 0.1f * 0.1f); // (a radius along the slope's normal, ~ straight up)
            for (std::size_t i = 0; i < 4; ++i) {
                const float x = x0 + (order[i] / 2) * 0.5f, z = (order[i] % 2) * 0.16f;
                wheels.position[i] = {x - 0.1f * 0.028f / rise, 0.1f * x + 0.2f + 0.028f / rise * 1.f + lift, z};
                wheels.down[i] = down[i];
            }
            return wheels;
        };
        const auto height = [](const skate3::render::HostWeatherGround& g, std::array<float, 3> p) {
            return g.normal[0] * p[0] + g.normal[1] * p[1] + g.normal[2] * p[2] - g.d;
        };
        const std::array<bool, 4> all{true, true, true, true}, none{false, false, false, false}, back{false, false, true, true};
        skate3::render::WeatherSystem w(5);
        w.scene_start();
        w.board(board({0, 1, 2, 3}, all));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        auto g = w.frame().ground;
        const float slope_n = 1.f / std::sqrt(1.01f);
        check(g.valid && std::abs(g.normal[0] + 0.1f * slope_n) < 1e-3f && std::abs(g.normal[1] - slope_n) < 1e-3f && std::abs(g.normal[2]) < 1e-3f,
              "snow ground: the plane through the board's four wheels, its normal up the slope's");
        check(std::abs(height(g, {5.f, 0.7f, 0.f})) < 2e-3f && std::abs(height(g, {3.f, 0.5f, 2.f})) < 2e-3f,
              "snow ground: a wheel's radius below the centres (on the slope's surface)");
        check(std::abs(g.centre[0] - 3.25f) < 5e-3f && std::abs(g.centre[1] - 0.08f) < 1e-3f && g.reach > 1.f, "snow ground: round the board");
        w.board(board({2, 0, 3, 1}, all));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        check(std::abs(w.frame().ground.normal[1] - slope_n) < 1e-3f && std::abs(height(w.frame().ground, {5.f, 0.7f, 0.f})) < 2e-3f,
              "snow ground: whatever order the wheels come in");
        w.board(board({0, 1, 2, 3}, {true, false, true, true}));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        check(w.frame().ground.valid && std::abs(w.frame().ground.normal[1] - slope_n) < 1e-3f, "snow ground: three wheels down give it too");
        w.board(board({0, 1, 2, 3}, back, 0.01f));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        g = w.frame().ground;
        check(g.valid && std::abs(height(g, {5.f, 0.7f, 0.f}) + 0.01f) < 2e-3f, "snow ground: a manual's two wheels set its height, the normal kept");
        w.board(board({0, 1, 2, 3}, none, 0.5f, 6.f));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        g = w.frame().ground;
        check(g.valid && std::abs(height(g, {5.f, 0.71f, 0.f})) < 2e-3f && std::abs(g.centre[0] - 6.25f) < 5e-3f,
              "snow ground: in the air the last one is kept, round the board");
        { // a wall ride's wheels (on a wall facing +x): no ground
            skate3::render::WeatherSystem v(5);
            v.scene_start();
            skate3::render::HostWeatherWheels wall;
            wall.valid = true;
            wall.down = all;
            for (std::size_t i = 0; i < 4; ++i) wall.position[i] = {0.03f, 1.f + (i / 2) * 0.5f, (i % 2) * 0.16f};
            v.board(wall);
            v.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
            check(!v.frame().ground.valid, "snow ground: none from wheels on a wall");
        }
        // walking off the board on the same ground: kept, round the feet; up a step 30 cm higher: dropped
        skate3::render::HostWeatherFeet feet;
        feet.walking = true;
        const auto stand = [&](float x, float y) {
            feet.toe = {{{x, y, 0.f}, {x + 0.1f, y, 0.3f}}};
            feet.heel = {{{x - 0.2f, y + 0.05f, 0.f}, {x - 0.1f, y + 0.05f, 0.3f}}};
        };
        stand(4.f, 0.1f * 4.f + 0.2f + 0.03f);
        w.board({});
        w.feet(feet);
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        g = w.frame().ground;
        check(g.valid && std::abs(g.centre[0] - 3.95f) < 1e-3f && std::abs(g.centre[1] - 0.15f) < 1e-3f, "snow ground: kept while walking on it, round the feet");
        stand(4.f, 0.1f * 4.f + 0.2f + 0.33f);
        w.feet(feet);
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        check(!w.frame().ground.valid, "snow ground: dropped walking up off it");
        w.feet({});
        w.board(board({0, 1, 2, 3}, all));
        w.update(1.0 / 60.0, {1, 1.f}, {0.f, 2.f, 5.f});
        check(w.frame().ground.valid, "snow ground: back with the wheels down");
        // rain lies no snow: no ground (once the snow has melted)
        for (int i = 0; i < 60 * 60; ++i) {
            w.board(board({0, 1, 2, 3}, all));
            w.update(1.0 / 60.0, {2, 1.f}, {0.f, 2.f, 5.f});
        }
        check(w.frame().snow == 0.f && !w.frame().ground.valid, "snow ground: none once the snow has gone");
    }
    { // the board and feet of each tick for the Replay Editor (2026-12-14): blended between ticks in a row, the nearer one's flags,
      // none outside them; a re-run from an earlier tick drops the later ones; a paused replay (no time) makes no spray
        using skate3::render::WeatherReplayInputs;
        const auto board = [](float x, bool down, bool walking) {
            WeatherReplayInputs::Inputs in;
            for (std::size_t i = 0; i < 4; ++i) in.wheels.position[i] = {x, 0.03f, static_cast<float>(i)};
            in.wheels.down.fill(down);
            in.wheels.velocity = {6.f, 0.f, 0.f};
            in.wheels.valid = true;
            in.feet.walking = walking;
            in.feet.toe[0] = {x, 0.f, 0.f};
            return in;
        };
        WeatherReplayInputs r;
        for (int t = 10; t <= 12; ++t) r.keep(static_cast<std::uint64_t>(t), board(static_cast<float>(t), t != 11, false), 100);
        auto a = r.at(10.25);
        check(a.wheels.valid && std::abs(a.wheels.position[2][0] - 10.25f) < 1e-5f && a.wheels.down[0], "replay inputs: blended, the nearer tick's contacts");
        check(!r.at(10.75).wheels.down[0] && r.at(11.75).wheels.down[0], "replay inputs: on the ground as the nearer tick");
        check(!r.at(9.5).wheels.valid && !r.at(12.5).wheels.valid, "replay inputs: none outside the kept ticks");
        r.keep(11, board(50.f, true, true), 100); // a re-run from tick 11
        check(!r.at(12.0).wheels.valid && r.at(11.0).feet.walking && r.at(11.0).wheels.position[0][0] == 50.f, "replay inputs: a re-run drops the later ticks");
        WeatherReplayInputs gaps; // a frame that ran two ticks keeps only its last: blended across; a long gap (a jump): the nearer
        gaps.keep(20, board(20.f, true, false), 100);
        gaps.keep(22, board(22.f, true, false), 100);
        gaps.keep(40, board(40.f, true, false), 100);
        check(std::abs(gaps.at(21.0).wheels.position[0][0] - 21.f) < 1e-5f && gaps.at(30.0).wheels.position[0][0] == 22.f &&
                  gaps.at(32.0).wheels.position[0][0] == 40.f,
              "replay inputs: blended across a two-tick gap, the nearer across a long one");
        WeatherReplayInputs most;
        for (int t = 0; t < 10; ++t) most.keep(static_cast<std::uint64_t>(t), board(0.f, true, false), 4);
        check(!most.at(5.0).wheels.valid && most.at(6.0).wheels.valid, "replay inputs: at most `most` ticks");
        // the editor paused: the wet board's spray hangs still (step 0), then plays on
        WeatherSystem w(3);
        for (int i = 0; i < 120; ++i) { w.board(board(static_cast<float>(i) * 0.1f, true, false).wheels); w.update(step, weather(2, 1.f), camera); }
        const auto before = w.frame().splashes;
        for (int i = 0; i < 30; ++i) w.update(0.0, weather(2, 1.f), camera);
        const auto held = w.frame().splashes;
        check(!before.empty() && held.size() == before.size() && held.front().position == before.front().position, "replay: paused, the spray hangs still");
    }
    std::printf(failures ? "weather tests: %d failed\n" : "weather tests: all passed\n", failures);
    return failures ? 1 : 0;
}
