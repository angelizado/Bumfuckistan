// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== weather ==== (the Weather mod, Game Settings > Mods > Weather; research/modding/WEATHER.md). HOST presentation only, not retail:
// nothing here is read by the simulation, scoring, replays or online play, and its randomness is its own (std::mt19937), never the
// game's.
//  - WeatherSystem::update (main thread, once a frame): how much falls (ramps on a change), the snow lying and the wet ground (build up
//    slower, go slower), the overcast and a sunny day's light, and the clouds' look moving to the new weather's; the lightning (a
//    thunderstorm only): strikes at random-looking times of the clock on screen (clock(), so replays show them), each a few return strokes, its flash on
//    the scene and the clouds, the bolt drawn while it is lit; and the thunder each strike makes, due distance / 343 m/s later.
//    It publishes render::HostWeatherFrame for the renderer and returns the thunder due this frame for the sound.
//  - weather_bolt: the bolt's shape (a jagged channel with branches, the same for one seed) as line segments.
#include "skate3/render/host_sky.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <deque>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace skate3::render {

inline constexpr float weather_speed_of_sound = 343.f; // m/s: the thunder's delay, about 2.9 s a kilometre

// One thunder to start now: how far the strike was (m), where (unit vector from the listener, world), how loud (0..1 before the SFX
// slider) and which kind of recording suits it (true: a near, sharp crack; false: a far rumble).
struct WeatherThunder {
    float distance = 0.f;
    std::array<float, 3> direction{0.f, 0.f, 1.f};
    float loudness = 0.f;
    bool nearby = false;
    std::uint32_t pick = 0; // a random number for choosing among the recordings
};

class WeatherSystem {
public:
    explicit WeatherSystem(std::uint32_t seed = std::random_device{}()) : rng_(seed) {}

    // A new scene (a map loaded, a travel): what falls, lies and is wet starts at the weather's full amount, with no build-up to wait for.
    void scene_start() { settle_ = true; }

    // The next strike now (a test: --weather-strike), at `distance` metres in direction `azimuth` (radians about +y from +z).
    void force_strike(float distance, float azimuth) { forced_ = {distance, azimuth}; }

    // The player's board this frame (main.cpp: the physics lab's wheels, read only; valid false: none), before update: the renderer marks
    // their tracks in lying snow, and update throws spray off them on wet ground.
    void board(const HostWeatherWheels& wheels) { frame_.wheels = wheels; }
    // The player's feet this frame (main.cpp: off the board, read only), before update: update sees each foot plant and leaves a
    // footprint (frame().footprints) for the renderer to press into lying snow.
    void feet(const HostWeatherFeet& feet) { frame_.feet = feet; }

    // dt: the frame's presentation seconds; weather: the setting (HostLighting::weather); camera: the listener / viewer (world).
    // Returns the thunder due this frame.
    std::vector<WeatherThunder> update(double dt, const HostLighting::Weather& weather, const std::array<float, 3>& camera) {
        std::vector<WeatherThunder> due;
        if (weather.off) { // the Weather mod or the Graphics Overhaul is off: nothing falls, lies, is wet or flashes, from this frame on (no frame cost)
            frame_ = HostWeatherFrame{};
            wet_ = 0.f;
            puddles_ = 0.f;
            forced_strike_.reset();
            drops_.clear();
            spray_.fill(0.f);
            foot_ = {};
            ground_.reset();
            walk_from_.reset();
            walk_speed_ = 0.f;
            foot_events_.clear();
            forced_.reset();
            settle_ = true; // (switched on again: the setting's full amount at once)
            return due;
        }
        const float step = static_cast<float>(std::clamp(dt, 0.0, 0.25));
        const int setting = std::clamp(weather.kind, 0, weather_kinds - 1);
        // what falls: snow, rain or a storm's rain; clear, cloudy, sunny and after-rain skies drop nothing
        const int wanted = setting >= weather_kind_snow && setting <= weather_kind_storm ? setting : weather_kind_clear;
        const float intensity = std::clamp(weather.intensity, 0.1f, 1.f);
        frame_.intensity = intensity;
        // ==== weather fade ==== off: a changed setting is there at once (what falls, lies and is wet, and the sky), as at a new scene
        if (!weather.fade && (setting != last_setting_ || intensity != last_intensity_ || weather.wetness != last_wetness_)) settle_ = true;
        last_setting_ = setting, last_intensity_ = intensity, last_wetness_ = weather.wetness;
        // What falls: a change of kind fades the old one out first (8 s), then the new one in (8 s).
        if (wanted != frame_.kind && frame_.amount > 0.f) {
            frame_.amount = std::max(0.f, frame_.amount - step / 8.f);
            if (frame_.amount == 0.f) frame_.kind = wanted;
        } else {
            if (frame_.amount == 0.f) frame_.kind = wanted;
            const float target = wanted ? 1.f : 0.f;
            frame_.amount = approach(frame_.amount, target, step / 8.f);
        }
        // Lying snow: a minute to cover at the heaviest, longer when light; melts in about 40 s. Wet ground: soaked in 20 s, dries in 90 s.
        const bool snowing = frame_.kind == 1, raining = frame_.kind >= 2;
        const float snow_target = snowing ? frame_.amount * (0.6f + 0.4f * intensity) : 0.f;
        // After Rain (user, 2026-12-06: "after rain where theres like some puddles on the ground n shi but its not actually raining";
        // 2026-12-08: "the after rain is too much rain, have no clouds with the after rain and have intermittant puddles ... it should
        // basically be fully dried up, actually add a slider of 'wetness' when after rain is selected"): the ground's film of water dries
        // (wet goes to 0) and only puddles stay, as many as its Wetness: they come in over 20 s and, once it is over, dry in 2 minutes.
        const bool after_rain = setting == weather_kind_after_rain;
        const float wetness = std::clamp(weather.wetness, 0.1f, 1.f);
        const float wet_target = raining ? frame_.amount * (0.7f + 0.3f * intensity) : 0.f;
        frame_.snow = approach(frame_.snow, snow_target, frame_.snow < snow_target ? step * (0.4f + 0.6f * intensity) / 60.f : step / 40.f);
        wet_ = approach(wet_, wet_target, wet_ < wet_target ? step / 20.f : step / 90.f);
        const float puddles_target = after_rain ? wetness : 0.f;
        puddles_ = approach(puddles_, puddles_target, puddles_ < puddles_target ? step / 20.f : step / 120.f);
        // The sky: the overcast comes and goes in 8 s (as the fall does), a sunny day's light too; the clouds' look moves to the new
        // weather's (a few seconds), taken at once while no cloud shows. After Rain is a clear sky (its clouds gone, 2026-12-08).
        const bool covered = setting != weather_kind_clear && setting != weather_kind_sunny && !after_rain;
        if (covered) blend_look(sky_look(setting, intensity), frame_.overcast <= 0.f ? 1.f : 1.f - std::exp(-step / 4.f));
        frame_.overcast = approach(frame_.overcast, covered ? 1.f : 0.f, step / 8.f);
        frame_.sunshine = approach(frame_.sunshine, setting == weather_kind_sunny ? 1.f : 0.f, step / 8.f);
        if (settle_) { // a new scene: everything at its target at once
            settle_ = false;
            frame_.kind = wanted;
            frame_.amount = wanted ? 1.f : 0.f;
            frame_.snow = wanted == 1 ? 0.6f + 0.4f * intensity : 0.f;
            wet_ = wanted >= 2 ? 0.7f + 0.3f * intensity : 0.f;
            puddles_ = puddles_target;
            frame_.overcast = covered ? 1.f : 0.f;
            frame_.sunshine = setting == weather_kind_sunny ? 1.f : 0.f;
            if (covered) blend_look(sky_look(setting, intensity), 1.f);
            frame_.ground = {}; // (the last scene's ground)
        }
        steps(step); // (the drops' clock, frame().time, is the game's: the tick on screen, main.cpp set_host_weather_time)
        find_ground();
        splash(step, intensity);
        // ---- lightning (user, 2026-12-13: "the random like thunderbolts in the sky dont show up in replays"): the strikes are the
        // clock's (clock(): the tick on screen), not the frames'. Each of its strike_slot-second slots holds one strike or none, and
        // when, where, how bright, its strokes, its bolt and its thunder all come from the slot's number, so a replay (or the editor
        // paused on a flash) shows the same lightning at the same tick with nothing saved. Thunder sounds only while the clock runs
        // on (live or a replay playing), not paused, scrubbed or rewound.
        float moved = clock_ - last_clock_;
        if (moved < -600.f) moved += 1200.f; // (the clock wrapped at 20 minutes)
        last_clock_ = clock_;
        const bool running = moved > 0.f && moved <= 0.5f;
        flash_now_ = 0.f;
        frame_.bolt = false;
        const auto show = [&](const Strike& s) {
            const float age = clock_ - s.at;
            if (age < 0.f) return;
            float light = 0.f;
            for (const auto& stroke : s.strokes) { // each return stroke: a sharp rise, a 0.07..0.12 s fall, a faint afterglow
                const float t = age - stroke.at;
                if (t < 0.f) continue;
                light += stroke.strength * (t < 0.012f ? t / 0.012f : std::exp(-(t - 0.012f) / stroke.decay));
            }
            const float flash = light * s.brightness;
            if (flash > flash_now_) {
                flash_now_ = flash;
                frame_.flash_dir = s.direction;
            }
            if (s.visible && light > 0.04f && (!frame_.bolt || light * s.brightness > frame_.bolt_light)) {
                frame_.bolt = true;
                frame_.bolt_foot = s.foot;
                frame_.bolt_top = s.top;
                frame_.bolt_seed = s.seed;
                frame_.bolt_light = std::min(1.f, light);
            }
            const float heard = s.at + s.thunder_at;
            if (running && clock_ - moved < heard && heard <= clock_) due.push_back(s.thunder);
        };
        if (frame_.kind == 3 && frame_.amount > 0.5f) { // a thunderstorm
            const float chance = strike_slot / (22.f - 15.f * intensity); // a strike every 21 s on average when light .. 7 s heavy
            const long now = static_cast<long>(std::floor(clock_ / strike_slot));
            const long back = static_cast<long>(std::ceil((6000.f / weather_speed_of_sound + 1.f) / strike_slot)); // the farthest one's thunder
            for (long k = now - back; k <= now; ++k)
                if (const auto s = slot_strike(k, chance, camera, intensity)) show(*s);
        }
        if (forced_) { // a test's strike (--weather-strike): now on the clock, its numbers from the system's seed
            Mix r{rng_()};
            forced_strike_ = make_strike(r, forced_->first, forced_->second, camera, intensity);
            forced_strike_->at = clock_;
            forced_.reset();
        }
        if (forced_strike_) {
            show(*forced_strike_);
            const float age = clock_ - forced_strike_->at;
            if (age < 0.f || age > std::max(2.f, forced_strike_->thunder_at + 1.f)) forced_strike_.reset();
        }
        frame_.flash = std::min(flash_now_, 1.6f);
        return due;
    }

    // The clock on screen (s: main.cpp's set_host_weather_time, the tick on screen / 60 wrapped at 20 minutes), before update: the
    // lightning's.
    void clock(float seconds) { clock_ = seconds; }
    static constexpr float strike_slot = 3.f; // s (1200 / strike_slot slots in the clock's 20 minutes)

    // What the renderer draws.
    HostWeatherFrame frame() const {
        HostWeatherFrame f = frame_;
        f.wet = wet_;
        f.puddles = puddles_;
        f.splashes.reserve(drops_.size());
        for (const auto& d : drops_) f.splashes.push_back({d.position, d.velocity, d.age / d.life, d.size});
        return f;
    }
    std::size_t splash_count() const { return drops_.size(); }

    // The spray's numbers (WEATHER.md "Splashes"): drops a second off each wheel on the ground per m/s of the board's speed on fully wet
    // ground, at most this many alive.
    static constexpr float splash_rate = 30.f;
    static constexpr std::size_t splash_most = 2400;

    // After Rain's puddles. map.frag's weather block (the puddles) has the same numbers: keep the two in step. A noise
    // field over the ground in world metres (wx_fbm at 0.16 per metre plus a finer wx_noise: patches about 6 m across); water stands
    // where it is highest. The amount (the Wetness, 0.1..1) sets how high it must be: about 2 % of flat open ground at Wetness 1, 5 % at
    // 3, 9 % at 5 and 20 % at 10 (the field's quantiles, measured over a square kilometre); below 0.1 they fade out as they dry.
    static float puddle_field(float x, float z) { return fbm(x * 0.16f, z * 0.16f) + 0.25f * noise(x * 1.3f, z * 1.3f); }
    static float puddle_threshold(float amount) { return 0.75f + 0.2f * std::pow(1.f - std::clamp(amount, 0.f, 1.f), 1.5f); }
    static float puddle_at(float amount, float field) {
        if (amount <= 0.f) return 0.f;
        const float t = puddle_threshold(amount);
        return smoothstep(t - 0.015f, t + 0.015f, field) * std::min(1.f, amount / 0.1f);
    }

private:
    struct Stroke { float at, strength, decay; };
    struct Strike {
        float at = 0.f; // on the clock (s; before 0 for a slot before the clock wrapped)
        std::vector<Stroke> strokes;
        float brightness = 0.f;
        std::array<float, 3> direction{}, foot{};
        float top = 0.f;
        std::uint32_t seed = 0;
        bool visible = true;
        float thunder_at = 0.f; // after `at`
        WeatherThunder thunder;
    };
    // splitmix64: a strike's numbers from one number (its slot's), the same every time
    struct Mix {
        std::uint64_t state;
        std::uint64_t next() {
            std::uint64_t z = (state += 0x9E3779B97F4A7C15ull);
            z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
            z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
            return z ^ (z >> 31);
        }
        float uniform() { return static_cast<float>(next() >> 40) / 16777216.f; }
    };
    static float approach(float value, float target, float rate) {
        return value < target ? std::min(target, value + rate) : std::max(target, value - rate);
    }
    // The clouds of each covered sky (HOST display choices): snow's pale and bright, rain's grey, a storm's dark; cloudy's whiter the
    // lighter it is, scattered clouds with blue between at its lightest and one grey deck at its heaviest, the sun mostly out when light.
    struct Look {
        std::array<float, 3> cloud;
        float sun_loss, sky_lift, cover, broken;
    };
    static Look sky_look(int setting, float i) {
        const auto tint = [](std::array<float, 3> c, float scale) { for (auto& v : c) v *= scale; return c; };
        switch (setting) {
        case weather_kind_snow: return {tint({0.80f, 0.82f, 0.86f}, 1.f - 0.12f * i), 0.55f + 0.3f * i, 0.45f, 0.8f + 0.2f * i, 0.f};
        case weather_kind_storm: return {tint({0.38f, 0.40f, 0.45f}, 1.f - 0.25f * i), 0.95f, 0.25f, 0.8f + 0.2f * i, 0.f};
        case weather_kind_cloudy:
            return {tint({0.84f, 0.86f, 0.90f}, 1.f - 0.32f * i), 0.1f + 0.75f * i, 0.1f + 0.1f * i, 0.75f + 0.25f * i,
                    std::clamp(1.1f - 1.1f * i, 0.f, 1.f)};
        default: return {tint({0.58f, 0.60f, 0.64f}, 1.f - 0.25f * i), 0.75f + 0.2f * i, 0.25f, 0.8f + 0.2f * i, 0.f}; // rain
        }
    }
    void blend_look(const Look& to, float k) {
        const auto mix = [k](float& v, float t) { v += (t - v) * k; };
        for (std::size_t c = 0; c < 3; ++c) mix(frame_.cloud[c], to.cloud[c]);
        mix(frame_.sun_loss, to.sun_loss);
        mix(frame_.sky_lift, to.sky_lift);
        mix(frame_.cover, to.cover);
        mix(frame_.broken, to.broken);
    }
    float uniform() { return std::uniform_real_distribution<float>(0.f, 1.f)(rng_); }
    // map.frag's wx_hash / wx_noise / wx_fbm (hashes without sine, D. Hoskins), for After Rain's puddles on this side
    static float fract(float v) { return v - std::floor(v); }
    static float smoothstep(float a, float b, float v) {
        const float t = std::clamp((v - a) / (b - a), 0.f, 1.f);
        return t * t * (3.f - 2.f * t);
    }
    static float hash(float x, float y) {
        float a = fract(x * 0.1031f), b = fract(y * 0.1031f), c = a;
        const float d = a * (b + 33.33f) + b * (c + 33.33f) + c * (a + 33.33f);
        a += d; b += d; c += d;
        return fract((a + b) * c);
    }
    static float noise(float x, float y) {
        const float ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
        const float ux = fx * fx * (3.f - 2.f * fx), uy = fy * fy * (3.f - 2.f * fy);
        const float low = hash(ix, iy) + (hash(ix + 1.f, iy) - hash(ix, iy)) * ux;
        const float high = hash(ix, iy + 1.f) + (hash(ix + 1.f, iy + 1.f) - hash(ix, iy + 1.f)) * ux;
        return low + (high - low) * uy;
    }
    static float fbm(float x, float y) {
        float sum = 0.f, amplitude = 0.5f;
        for (int i = 0; i < 4; ++i) {
            sum += amplitude * noise(x, y);
            const float nx = 1.6f * x - 1.2f * y + 17.3f, ny = 1.2f * x + 1.6f * y - 9.1f;
            x = nx;
            y = ny;
            amplitude *= 0.5f;
        }
        return sum / 0.9375f;
    }
    // the water under a point (x, z) of ground that is flat to `flat` (0..1): the film of water (the rain's), else After Rain's puddle there
    float water_at(float film, float x, float z, float flat) const {
        return puddles_ > 0.f && flat > 0.f ? std::max(film, flat * puddle_at(puddles_, puddle_field(x, z))) : film;
    }

    // The spray off the wheels on wet ground (not on snow): drops leave each wheel that is down, more and faster the faster the board
    // goes (none below 0.8 m/s), thrown up and out to the sides and lagging behind the board, falling under gravity until they reach
    // the ground they left (or their life, 0.3..0.65 s, ends).
    struct Drop {
        std::array<float, 3> position{}, velocity{};
        float age = 0.f, life = 0.5f, size = 0.01f, floor = 0.f;
    };
    void splash(float step, float intensity) {
        for (auto& d : drops_) {
            d.age += step;
            d.velocity[1] -= 9.81f * step;
            for (std::size_t c = 0; c < 3; ++c) d.position[c] += d.velocity[c] * step;
        }
        std::erase_if(drops_, [](const Drop& d) { return d.age >= d.life || d.position[1] < d.floor; });
        // (After Rain: the ground has dried, so only a wheel or a foot in one of its puddles throws water)
        const float wet = frame_.kind == 1 ? 0.f : wet_;
        if (wet > 0.05f || puddles_ > 0.f) foot_splash(wet, intensity);
        const auto& w = frame_.wheels;
        if (!w.valid || (wet <= 0.05f && puddles_ <= 0.f) || step <= 0.f) { spray_.fill(0.f); return; }
        const float vx = w.velocity[0], vz = w.velocity[2];
        const float speed = std::sqrt(vx * vx + vz * vz);
        if (speed < 0.8f) { spray_.fill(0.f); return; }
        const float ax = vx / speed, az = vz / speed; // along the board's travel; (az, -ax) across it
        // how level the ground under the wheels is (the plane through three of them; puddles stand only on flat ground, as map.frag's)
        float flat = 0.f;
        {
            const auto& p = w.position;
            const float e1[3] = {p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2]};
            const float e2[3] = {p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2]};
            const float n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length > 1e-6f) flat = smoothstep(0.975f, 0.995f, std::abs(n[1]) / length);
        }
        for (std::size_t i = 0; i < 4; ++i) {
            if (!w.down[i]) { spray_[i] = 0.f; continue; }
            const float here = water_at(wet, w.position[i][0], w.position[i][2], flat);
            if (here <= 0.05f) { spray_[i] = 0.f; continue; }
            const float rate = splash_rate * std::min(speed, 14.f) * here * (0.7f + 0.3f * intensity);
            spray_[i] += rate * step;
            while (spray_[i] >= 1.f) {
                spray_[i] -= 1.f;
                if (drops_.size() >= splash_most) continue;
                Drop d;
                const float side = uniform() * 2.f - 1.f;
                d.position = {w.position[i][0] + side * 0.02f * az, w.position[i][1] - 0.02f, w.position[i][2] - side * 0.02f * ax};
                d.floor = w.position[i][1] - 0.06f;
                const float carry = 0.25f + 0.35f * uniform(); // of the board's speed: the drops lag behind it
                const float lift = (0.45f + 0.12f * speed) * (0.4f + 0.8f * uniform());
                const float out = (0.2f + 0.08f * speed) * (uniform() * 2.f - 1.f);
                d.velocity = {vx * carry + out * az, lift, vz * carry - out * ax};
                d.life = 0.3f + 0.35f * uniform();
                d.size = 0.006f + 0.009f * uniform();
                drops_.push_back(d);
            }
        }
    }
    // The feet on wet ground (user, 2026-12-06: "can we have it so that walking has a splashing effect"): a foot landing throws a ring
    // of drops out and up round the sole, a foot pushing off kicks a few back behind it; more and higher the faster the walk (a jog,
    // a run) and the wetter the ground. Under cover the drops' shader hides them, as it does the wheels' spray.
    void foot_splash(float film, float intensity) {
        const float pace = std::clamp(walk_speed_ / 3.f, 0.f, 1.f); // 0 standing .. 1 a run (3 m/s)
        for (const auto& e : foot_events_) {
            const float wet = water_at(film, e.centre[0], e.centre[1], 1.f); // (a foot gives no slope: taken as flat)
            if (wet <= 0.05f) continue;
            const float count = (e.landing ? 10.f + 16.f * pace : 3.f + 8.f * pace) * wet * (0.7f + 0.3f * intensity);
            for (int n = 0; n < static_cast<int>(count + uniform()); ++n) {
                if (drops_.size() >= splash_most) return;
                Drop d;
                const float a = 6.2831853f * uniform();
                const float ca = std::cos(a), sa = std::sin(a);
                // along the sole (heading) and across it: a landing round the whole sole, a push-off from the toe
                const float along = e.landing ? (uniform() - 0.5f) * 0.24f : 0.08f + 0.04f * uniform();
                const float across = (uniform() - 0.5f) * 0.09f;
                d.position = {e.centre[0] + e.heading[0] * along + e.heading[1] * across, e.ground + 0.01f,
                              e.centre[1] + e.heading[1] * along - e.heading[0] * across};
                d.floor = e.ground - 0.03f;
                if (e.landing) {
                    const float out = (0.35f + 0.9f * uniform()) * (0.6f + 0.6f * pace);
                    d.velocity = {ca * out, (0.5f + 0.9f * uniform()) * (0.7f + 0.6f * pace), sa * out};
                } else { // back behind the foot, a little to the sides
                    const float back = (0.4f + 0.8f * uniform()) * (0.5f + 0.8f * pace), side = (uniform() - 0.5f) * 0.6f;
                    d.velocity = {-e.heading[0] * back + e.heading[1] * side, (0.6f + 0.9f * uniform()) * (0.6f + 0.6f * pace),
                                  -e.heading[1] * back - e.heading[0] * side};
                }
                d.life = 0.25f + 0.3f * uniform();
                d.size = 0.006f + 0.010f * uniform();
                drops_.push_back(d);
            }
        }
    }

    // The strike in the clock's slot k, if it has one (k any whole number: the clock wraps at 20 minutes, so k is taken mod its slots).
    // Where it is follows the camera (a bolt km away barely moves in the second it shows).
    static std::optional<Strike> slot_strike(long k, float chance, const std::array<float, 3>& camera, float intensity) {
        const long slots = static_cast<long>(1200.f / strike_slot);
        Mix r{static_cast<std::uint64_t>((k % slots + slots) % slots)};
        if (r.uniform() >= chance) return std::nullopt;
        const float at = static_cast<float>(k) * strike_slot + r.uniform(); // (at least 2 s after the slot before's)
        // mostly far (0.8..6 km); one in ten close (250..800 m)
        const float distance = r.uniform() < 0.1f ? 250.f + 550.f * r.uniform() : 800.f + 5200.f * std::pow(r.uniform(), 1.4f);
        const float azimuth = 6.2831853f * r.uniform();
        auto s = make_strike(r, distance, azimuth, camera, intensity);
        s.at = at;
        return s;
    }
    static Strike make_strike(Mix& r, float distance, float azimuth, const std::array<float, 3>& camera, float intensity) {
        Strike s;
        s.direction = {std::sin(azimuth), 0.f, std::cos(azimuth)};
        s.foot = {camera[0] + s.direction[0] * distance, camera[1] - 30.f, camera[2] + s.direction[2] * distance};
        s.top = 600.f + 500.f * r.uniform(); // the cloud base over the foot
        // the direction to the flash, a little up (the cloud lights over the bolt)
        const float up = std::atan2(0.6f * s.top, distance);
        s.direction = {std::sin(azimuth) * std::cos(up), std::sin(up), std::cos(azimuth) * std::cos(up)};
        s.seed = static_cast<std::uint32_t>(r.next());
        // a third of the strikes stay in the cloud (sheet lightning: the clouds light up, no bolt shows); near ones always show
        s.visible = distance < 1500.f || r.uniform() > 0.33f;
        const int strokes = 1 + static_cast<int>(r.uniform() * 3.99f);
        float at = 0.f;
        for (int i = 0; i < strokes; ++i) {
            s.strokes.push_back({at, i == 0 ? 1.f : 0.45f + 0.5f * r.uniform(), 0.07f + 0.05f * r.uniform()});
            at += 0.05f + 0.13f * r.uniform();
        }
        // the light on the scene: strong when near, a glow when far (at 1 km about half a near strike's)
        s.brightness = (0.5f + 0.3f * intensity) * std::clamp(2.2f / (1.f + std::pow(distance / 900.f, 1.3f)), 0.08f, 1.4f);
        s.thunder_at = distance / weather_speed_of_sound;
        s.thunder.distance = distance;
        s.thunder.direction = {std::sin(azimuth), 0.f, std::cos(azimuth)};
        s.thunder.loudness = std::clamp(1.25f / (1.f + distance / 900.f), 0.08f, 1.f);
        s.thunder.nearby = distance < 1500.f;
        s.thunder.pick = static_cast<std::uint32_t>(r.next());
        return s;
    }

    std::mt19937 rng_;
    HostWeatherFrame frame_;
    float wet_ = 0.f;
    float puddles_ = 0.f; // After Rain's puddles (its Wetness, ramped)
    float clock_ = 0.f, last_clock_ = 0.f; // the clock on screen (clock()) this frame and the last
    float flash_now_ = 0.f;
    bool settle_ = true;
    int last_setting_ = -1; // ==== weather fade ==== the setting of the last update
    float last_intensity_ = 0.f, last_wetness_ = 0.f;
    std::optional<std::pair<float, float>> forced_;
    std::optional<Strike> forced_strike_;
    std::vector<Drop> drops_;
    std::array<float, 4> spray_{}; // each wheel's drops owed (fractions carried from frame to frame)

public:
    // Where the sole lies against the solved pose's parts (HOST, measured on the player's skater: research/modding/WEATHER.md
    // "Footprints"): its centre `sole_ahead` metres ahead of the midpoint between the foot part (the ankle) and the toe part, along
    // the line from the one to the other.
    static constexpr float sole_ahead = -0.06f;
    // A down foot counts as settled (heel strike over, the sole flat) after this long: its print is made then.
    static constexpr float settle_seconds = 0.08f;

private:
    // The feet's plants (user, 2026-12-05: "footsteps for snow"; 2026-12-06: "get the footsteps accurate to the walking"). When each foot
    // is down comes from the game's own feet bytes (OffBoard 306 / 307: TU3's feet manager, the support test that starts the footstep
    // sounds); without them (a test) a foot is down while its toe is within 3 cm of the ground under the walker, followed as the lowest
    // toe (down at once, up at most 0.6 m/s: a step up). A print is made where the foot lies once it has been down settle_seconds, or
    // as it lifts when it was down for less; a down foot that slid 30 cm leaves another. Each landing and push-off is also a splash
    // event (foot_splash). The frame keeps the last 16 prints.
    struct FootState {
        std::array<float, 3> print{}, toe{}, ankle{};
        float down_for = 0.f;
        bool down = false, printed = false;
    };
    struct FootEvent {
        std::array<float, 2> centre{}, heading{0.f, 1.f};
        float ground = 0.f;
        bool landing = true; // false: a push-off
    };
    static std::array<float, 2> heading_of(const std::array<float, 3>& toe, const std::array<float, 3>& ankle) {
        float hx = toe[0] - ankle[0], hz = toe[2] - ankle[2];
        const float len = std::sqrt(hx * hx + hz * hz);
        if (len > 1e-3f) return {hx / len, hz / len};
        return {0.f, 1.f};
    }
    static std::array<float, 2> sole_centre(const std::array<float, 3>& toe, const std::array<float, 3>& ankle) {
        const auto h = heading_of(toe, ankle);
        return {0.5f * (toe[0] + ankle[0]) + h[0] * sole_ahead, 0.5f * (toe[2] + ankle[2]) + h[1] * sole_ahead};
    }
    void footprint(std::size_t i, const std::array<float, 3>& toe, const std::array<float, 3>& ankle) {
        HostWeatherFootprint p;
        p.centre = sole_centre(toe, ankle);
        p.heading = heading_of(toe, ankle);
        p.id = ++footprint_id_;
        p.left = i == 0;
        frame_.footprints.push_back(p);
        if (frame_.footprints.size() > 16) frame_.footprints.erase(frame_.footprints.begin());
        foot_[i].print = toe;
        foot_[i].printed = true;
    }
    // The ground under the player (HostWeatherGround: map.frag buries what stands in the snow's layer there), only while snow lies. The
    // board's wheels on the ground give it: three or four, the plane through their centres (its normal up: a wall's wheels give none) a
    // wheel's radius below them; one or two (a manual), its height again from them; none (in the air, a grind), the last one kept. While
    // walking (the board carried or left) the last one is kept as long as the lower toe is near it (the toe a little above the sole:
    // -5 .. +12 cm), else it is dropped until the wheels are down again. It goes round the board, or round the walker's feet.
    void find_ground() {
        auto& g = frame_.ground;
        if (frame_.snow <= 0.f) { g = {}; return; }
        const auto& w = frame_.wheels;
        const auto& f = frame_.feet;
        const auto height = [&](const std::array<float, 3>& p) { return g.normal[0] * p[0] + g.normal[1] * p[1] + g.normal[2] * p[2] - g.d; };
        if (f.walking) {
            g.centre = {0.25f * (f.toe[0][0] + f.toe[1][0] + f.heel[0][0] + f.heel[1][0]), 0.25f * (f.toe[0][2] + f.toe[1][2] + f.heel[0][2] + f.heel[1][2])};
            if (g.valid) {
                const float low = std::min(height(f.toe[0]), height(f.toe[1]));
                if (low < -0.05f || low > 0.12f) g.valid = false;
            }
            return;
        }
        if (!w.valid) { g.valid = false; return; }
        g.centre = {0.25f * (w.position[0][0] + w.position[1][0] + w.position[2][0] + w.position[3][0]),
                    0.25f * (w.position[0][2] + w.position[1][2] + w.position[2][2] + w.position[3][2])};
        std::array<std::size_t, 4> on{};
        std::size_t count = 0;
        for (std::size_t i = 0; i < 4; ++i) if (w.down[i]) on[count++] = i;
        if (count >= 3) { // every three of them a triangle; their normals (turned up) summed: whatever order the wheels come in
            std::array<float, 3> n{};
            for (std::size_t a = 0; a < count; ++a)
                for (std::size_t b = a + 1; b < count; ++b)
                    for (std::size_t c = b + 1; c < count; ++c) {
                        const auto& pa = w.position[on[a]];
                        const auto& pb = w.position[on[b]];
                        const auto& pc = w.position[on[c]];
                        const std::array<float, 3> u{pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2]}, v{pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2]};
                        std::array<float, 3> x{u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]};
                        const float s = x[1] < 0.f ? -1.f : 1.f;
                        for (std::size_t k = 0; k < 3; ++k) n[k] += s * x[k];
                    }
            const float length = std::sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
            if (length > 1e-8f && n[1] / length > 0.5f) {
                g.normal = {n[0] / length, n[1] / length, n[2] / length};
                g.valid = true;
            } else g.valid = false;
        }
        if (count > 0 && g.valid) {
            float d = 0.f;
            for (std::size_t i = 0; i < count; ++i) {
                const auto& p = w.position[on[i]];
                d += g.normal[0] * p[0] + g.normal[1] * p[1] + g.normal[2] * p[2];
            }
            g.d = d / static_cast<float>(count) - w.radius;
        }
    }
    void steps(float step) {
        foot_events_.clear();
        const auto& f = frame_.feet;
        if (!f.walking || step <= 0.f) { foot_ = {}; ground_.reset(); walk_from_.reset(); walk_speed_ = 0.f; return; }
        const float low = std::min(f.toe[0][1], f.toe[1][1]);
        ground_ = ground_ ? std::min(low, *ground_ + 0.6f * step) : low;
        { // the walk's pace (for the splashes): the feet's midpoint, smoothed over about a stride
            const std::array<float, 2> mid{0.25f * (f.toe[0][0] + f.toe[1][0] + f.heel[0][0] + f.heel[1][0]),
                                           0.25f * (f.toe[0][2] + f.toe[1][2] + f.heel[0][2] + f.heel[1][2])};
            if (walk_from_) {
                const float dx = mid[0] - (*walk_from_)[0], dz = mid[1] - (*walk_from_)[1];
                const float now = std::min(std::sqrt(dx * dx + dz * dz) / step, 12.f);
                walk_speed_ += (now - walk_speed_) * std::min(1.f, step / 0.5f);
            }
            walk_from_ = mid;
        }
        for (std::size_t i = 0; i < 2; ++i) {
            auto& s = foot_[i];
            const auto& toe = f.toe[i];
            const auto& ankle = f.heel[i];
            const bool down = f.has_down ? f.down[i] : toe[1] - *ground_ < 0.03f;
            if (down) {
                s.down_for = s.down ? s.down_for + step : 0.f;
                if (!s.down) foot_events_.push_back({sole_centre(toe, ankle), heading_of(toe, ankle), toe[1], true});
                s.toe = toe;
                s.ankle = ankle;
                const float px = toe[0] - s.print[0], pz = toe[2] - s.print[2];
                if ((!s.printed && s.down_for >= settle_seconds) || (s.printed && px * px + pz * pz > 0.3f * 0.3f)) footprint(i, toe, ankle);
            } else if (s.down) { // lifting: a short touch is printed where it was; the push-off splashes
                if (!s.printed) footprint(i, s.toe, s.ankle);
                foot_events_.push_back({sole_centre(s.toe, s.ankle), heading_of(s.toe, s.ankle), s.toe[1], false});
                s.printed = false;
                s.down_for = 0.f;
            }
            s.down = down;
        }
    }
    std::array<FootState, 2> foot_{};
    std::vector<FootEvent> foot_events_;          // this frame's landings and push-offs (foot_splash)
    std::optional<float> ground_;                 // the ground under the walker (the lowest toe, followed; without the feet bytes)
    std::optional<std::array<float, 2>> walk_from_;
    float walk_speed_ = 0.f;                       // m/s, smoothed
    std::uint32_t footprint_id_ = 0;
};

// ---- the board and feet of each tick, for replays (user, 2026-12-14: "The water/snow effects off the wheels and feet don't show up in
// replay editor"). main.cpp keeps the player's (what it gives WeatherSystem::board / feet) under the history tick they show, as the
// replay recording keeps its frames; in the Replay Editor it gives the weather the ones of the tick on screen instead of the held
// game's, so the spray, the splashes, the tracks and the prints follow the replayed skater. Positions and the board's velocity are
// blended between the two kept ticks around (up to 8 apart: a frame that ran several ticks keeps only its last, as the recording
// does); on the ground, walking and valid are the nearer tick's.
class WeatherReplayInputs {
public:
    struct Inputs {
        HostWeatherWheels wheels;
        HostWeatherFeet feet;
    };
    // A tick's inputs, at most `most` ticks kept. A tick kept already or later ones (the same tick again, a re-run from an earlier
    // one: a TAS rewind, a new history) are dropped first.
    void keep(std::uint64_t tick, const Inputs& inputs, std::size_t most) {
        while (!ticks_.empty() && ticks_.back().tick >= tick) ticks_.pop_back();
        ticks_.push_back({tick, inputs});
        while (ticks_.size() > std::max<std::size_t>(most, 2)) ticks_.pop_front();
    }
    // At a fractional history tick; none (no board, not walking) outside the kept ticks.
    Inputs at(double tick) const {
        if (ticks_.empty() || !(tick >= static_cast<double>(ticks_.front().tick)) || tick > static_cast<double>(ticks_.back().tick)) return {};
        const auto b = std::lower_bound(ticks_.begin(), ticks_.end(), tick, [](const Tick& k, double t) { return static_cast<double>(k.tick) < t; });
        if (b == ticks_.begin()) return b->inputs;
        const auto a = b - 1;
        const double from_a = tick - static_cast<double>(a->tick), to_b = static_cast<double>(b->tick) - tick;
        Inputs out = from_a < to_b ? a->inputs : b->inputs;
        const double gap = static_cast<double>(b->tick - a->tick);
        if (gap > 8.0) return out; // (a long gap, a jump: the nearer, no sweep across it)
        const float f = static_cast<float>(from_a / gap);
        const auto mix = [f](std::array<float, 3>& o, const std::array<float, 3>& x, const std::array<float, 3>& y) {
            for (std::size_t k = 0; k < 3; ++k) o[k] = x[k] + (y[k] - x[k]) * f;
        };
        const auto &wa = a->inputs.wheels, &wb = b->inputs.wheels;
        if (wa.valid && wb.valid) {
            for (std::size_t i = 0; i < 4; ++i) mix(out.wheels.position[i], wa.position[i], wb.position[i]);
            mix(out.wheels.velocity, wa.velocity, wb.velocity);
        }
        const auto &fa = a->inputs.feet, &fb = b->inputs.feet;
        if (fa.walking && fb.walking)
            for (std::size_t i = 0; i < 2; ++i) {
                mix(out.feet.toe[i], fa.toe[i], fb.toe[i]);
                mix(out.feet.heel[i], fa.heel[i], fb.heel[i]);
            }
        return out;
    }

private:
    struct Tick {
        std::uint64_t tick;
        Inputs inputs;
    };
    std::deque<Tick> ticks_;
};

// ---- the wheels' tracks and the footprints in lying snow (the renderer: map binding 23, map.frag's snow). A square of `size` x `size`
// cells of `cell` metres (82 m) round the player, world-anchored and wrapped (cell (x, z) is texel (x mod size, z mod size)), so
// following the player moves no data: when they are more than a quarter of the square from the middle it re-centres and the cells that
// leave are cleared (they are the ones that come in). Two bytes a cell: R how deep the wheels cut the snow (0 untouched .. 255 to the
// ground): each wheel on the ground marks the line from where it was to where it is, 6 cm wide (the snow it pushes aside: wider than
// the wheel); a wheel off the ground, or one that jumped more than 1.5 m, starts a new line. G which footprint lies here (0 none, 1..255
// an entry of the renderer's print table: where, which way, which foot; map.frag draws the shoe print from its texture in the print's
// own frame), over the sole and one cell round it. The renderer uploads the changed rectangles (take_dirty).
class WeatherTracks {
public:
    static constexpr int size = 2048;
    static constexpr float cell = 0.04f;
    static constexpr int texel_bytes = 2;
    struct Rect { int x = 0, z = 0, w = 0, h = 0; }; // texels, inside the image

    WeatherTracks() : texels_(static_cast<std::size_t>(size) * size * texel_bytes, 0) {}

    bool placed() const { return placed_; }
    // The square's lower corner (world x / z, m); 1 / its size (m).
    float origin_x() const { return static_cast<float>(ox_) * cell; }
    float origin_z() const { return static_cast<float>(oz_) * cell; }
    static constexpr float inverse_span() { return 1.f / (static_cast<float>(size) * cell); }
    const std::uint8_t* data() const { return texels_.data(); } // RG rows of `size` texels
    // The wheels' cut at world (x, z): 0..255, 0 outside the square.
    std::uint8_t at(float x, float z) const {
        const int cx = cell_of(x), cz = cell_of(z);
        return inside(cx, cz) ? texels_[index(cx, cz)] : std::uint8_t{0};
    }
    // The footprint at world (x, z): its print-table id, 0 none.
    std::uint8_t print_at(float x, float z) const {
        const int cx = cell_of(x), cz = cell_of(z);
        return inside(cx, cz) ? texels_[index(cx, cz) + 1] : std::uint8_t{0};
    }

    // No tracks (the snow melted, a new scene).
    void clear() {
        std::fill(texels_.begin(), texels_.end(), std::uint8_t{0});
        placed_ = false;
        last_ = {};
        all_dirty_ = true;
    }

    // Keep the square round (x, z).
    void follow(float x, float z) {
        const int cx = cell_of(x), cz = cell_of(z);
        if (!placed_) {
            std::fill(texels_.begin(), texels_.end(), std::uint8_t{0});
            ox_ = cx - size / 2;
            oz_ = cz - size / 2;
            placed_ = true;
            all_dirty_ = true;
            return;
        }
        const int nx = std::abs(cx - (ox_ + size / 2)) > size / 4 ? cx - size / 2 : ox_;
        const int nz = std::abs(cz - (oz_ + size / 2)) > size / 4 ? cz - size / 2 : oz_;
        if (nx == ox_ && nz == oz_) return;
        if (std::abs(nx - ox_) >= size || std::abs(nz - oz_) >= size) {
            std::fill(texels_.begin(), texels_.end(), std::uint8_t{0});
            all_dirty_ = true;
        } else {
            // the cells that leave along x: their texel columns (all rows); then along z: texel rows (all columns)
            const auto columns = [&](int from, int to) { // cells [from, to)
                for (int c = from; c < to; ++c) {
                    const std::size_t t = static_cast<std::size_t>(wrap(c)) * texel_bytes;
                    for (int r = 0; r < size; ++r)
                        for (int b = 0; b < texel_bytes; ++b) texels_[static_cast<std::size_t>(r) * size * texel_bytes + t + b] = 0;
                }
                mark(from, oz_, to - from, size);
            };
            const auto rows = [&](int from, int to) {
                for (int c = from; c < to; ++c)
                    std::fill_n(texels_.begin() + static_cast<std::ptrdiff_t>(wrap(c)) * size * texel_bytes, size * texel_bytes, std::uint8_t{0});
                mark(ox_, from, size, to - from);
            };
            if (nx > ox_) columns(ox_, nx);
            else if (nx < ox_) columns(nx + size, ox_ + size);
            if (nz > oz_) rows(oz_, nz);
            else if (nz < oz_) rows(nz + size, oz_ + size);
        }
        ox_ = nx;
        oz_ = nz;
    }

    // Wheel `wheel` (0..3) is at `p` (world); down: on the ground (marks the line from its last place), else the line breaks.
    void wheel(std::size_t wheel, const std::array<float, 3>& p, bool down, float width = 0.06f) {
        if (wheel >= last_.size()) return;
        auto& last = last_[wheel];
        if (!down || !placed_) { last.reset(); return; }
        std::array<float, 2> from{p[0], p[2]};
        if (last) {
            const float dx = p[0] - (*last)[0], dz = p[2] - (*last)[1];
            if (dx * dx + dz * dz <= 1.5f * 1.5f) from = *last;
        }
        stamp(from, {p[0], p[2]}, 0.5f * width);
        last = std::array<float, 2>{p[0], p[2]};
    }

    // A footprint `id` (1..255): the cells within a sole `length` x `width` (m) round `centre` (world xz), its toe along `heading` (unit
    // xz), and one cell round it, take the id (the print itself is drawn from its texture).
    void footprint(std::array<float, 2> centre, std::array<float, 2> heading, std::uint8_t id, float length = 0.29f, float width = 0.11f) {
        if (!placed_ || id == 0) return;
        const float reach = 0.5f * length + 2.f * cell;
        const int x0 = std::max(cell_of(centre[0] - reach), ox_), x1 = std::min(cell_of(centre[0] + reach), ox_ + size - 1);
        const int z0 = std::max(cell_of(centre[1] - reach), oz_), z1 = std::min(cell_of(centre[1] + reach), oz_ + size - 1);
        if (x0 > x1 || z0 > z1) return;
        bool changed = false;
        for (int cz = z0; cz <= z1; ++cz)
            for (int cx = x0; cx <= x1; ++cx) {
                const float px = (static_cast<float>(cx) + 0.5f) * cell - centre[0], pz = (static_cast<float>(cz) + 0.5f) * cell - centre[1];
                const float along = px * heading[0] + pz * heading[1], across = -px * heading[1] + pz * heading[0];
                // inside the sole's box grown by a cell and a half (a cell's centre can lie outside a sole that covers part of it)
                if (std::abs(along) > 0.5f * length + 1.5f * cell || std::abs(across) > 0.5f * width + 1.5f * cell) continue;
                auto& texel = texels_[index(cx, cz) + 1];
                if (texel != id) { texel = id; changed = true; }
            }
        if (changed) mark(x0, z0, x1 - x0 + 1, z1 - z0 + 1);
    }
    // Footprint `id` is to be reused: its cells round `centre` let go of it.
    void forget_print(std::uint8_t id, std::array<float, 2> centre, float reach = 0.3f) {
        if (!placed_ || id == 0) return;
        const int x0 = std::max(cell_of(centre[0] - reach), ox_), x1 = std::min(cell_of(centre[0] + reach), ox_ + size - 1);
        const int z0 = std::max(cell_of(centre[1] - reach), oz_), z1 = std::min(cell_of(centre[1] + reach), oz_ + size - 1);
        bool changed = false;
        for (int cz = z0; cz <= z1; ++cz)
            for (int cx = x0; cx <= x1; ++cx) {
                auto& texel = texels_[index(cx, cz) + 1];
                if (texel == id) { texel = 0; changed = true; }
            }
        if (changed) mark(x0, z0, x1 - x0 + 1, z1 - z0 + 1);
    }

    // The rectangles changed since the last call (texels, inside the image); everything when a whole-square change happened.
    std::vector<Rect> take_dirty() {
        std::vector<Rect> out;
        if (all_dirty_) out.push_back({0, 0, size, size});
        else out = std::move(dirty_);
        dirty_.clear();
        all_dirty_ = false;
        return out;
    }

private:
    static int cell_of(float v) { return static_cast<int>(std::floor(v / cell)); }
    static int wrap(int c) { const int m = c % size; return m < 0 ? m + size : m; }
    bool inside(int cx, int cz) const { return placed_ && cx >= ox_ && cx < ox_ + size && cz >= oz_ && cz < oz_ + size; }
    std::size_t index(int cx, int cz) const {
        return (static_cast<std::size_t>(wrap(cz)) * size + static_cast<std::size_t>(wrap(cx))) * texel_bytes;
    }
    // cells [x, x + w) x [z, z + h) changed: their texel rectangles (split where they wrap)
    void mark(int x, int z, int w, int h) {
        if (all_dirty_ || w <= 0 || h <= 0) return;
        for (int xs = x; xs < x + w;) {
            const int tx = wrap(xs), wx = std::min(x + w - xs, size - tx);
            for (int zs = z; zs < z + h;) {
                const int tz = wrap(zs), wz = std::min(z + h - zs, size - tz);
                dirty_.push_back({tx, tz, wx, wz});
                zs += wz;
            }
            xs += wx;
        }
        if (dirty_.size() > 256) { dirty_.clear(); all_dirty_ = true; }
    }
    // A capsule of `radius` round the segment a..b (world xz), soft over one cell at its edge; kept at the larger value.
    void stamp(std::array<float, 2> a, std::array<float, 2> b, float radius) {
        const float reach = radius + cell;
        const int x0 = std::max(cell_of(std::min(a[0], b[0]) - reach), ox_), x1 = std::min(cell_of(std::max(a[0], b[0]) + reach), ox_ + size - 1);
        const int z0 = std::max(cell_of(std::min(a[1], b[1]) - reach), oz_), z1 = std::min(cell_of(std::max(a[1], b[1]) + reach), oz_ + size - 1);
        if (x0 > x1 || z0 > z1) return;
        const float ex = b[0] - a[0], ez = b[1] - a[1], len2 = ex * ex + ez * ez;
        bool changed = false;
        for (int cz = z0; cz <= z1; ++cz)
            for (int cx = x0; cx <= x1; ++cx) {
                const float px = (static_cast<float>(cx) + 0.5f) * cell - a[0], pz = (static_cast<float>(cz) + 0.5f) * cell - a[1];
                const float t = len2 > 0.f ? std::clamp((px * ex + pz * ez) / len2, 0.f, 1.f) : 0.f;
                const float dx = px - ex * t, dz = pz - ez * t;
                const float d = std::sqrt(dx * dx + dz * dz);
                const float v = std::clamp((radius + 0.5f * cell - d) / cell, 0.f, 1.f);
                if (v <= 0.f) continue;
                auto& texel = texels_[index(cx, cz)];
                const auto value = static_cast<std::uint8_t>(std::lround(v * 255.f));
                if (value > texel) { texel = value; changed = true; }
            }
        if (changed) mark(x0, z0, x1 - x0 + 1, z1 - z0 + 1);
    }

    std::vector<std::uint8_t> texels_;
    int ox_ = 0, oz_ = 0;
    bool placed_ = false, all_dirty_ = true;
    std::array<std::optional<std::array<float, 2>>, 4> last_{};
    std::vector<Rect> dirty_;
};

// ---- the bolt's shape: segments (a, b) with a width scale and a brightness, from the cloud base (top) down to the foot. One seed is one
// shape. The main channel is midpoint-displaced 7 times (128 segments), each displacement 0.45 of the last; 3..6 branches leave the upper
// two thirds and fork away downward, dimmer and thinner.
struct WeatherBoltSegment {
    std::array<float, 3> a{}, b{};
    float width = 1.f, light = 1.f;
};
inline std::vector<WeatherBoltSegment> weather_bolt(std::uint32_t seed, const std::array<float, 3>& foot, float top) {
    std::mt19937 rng(seed);
    const auto u = [&] { return std::uniform_real_distribution<float>(0.f, 1.f)(rng); };
    const auto s = [&] { return u() * 2.f - 1.f; };
    using P = std::array<float, 3>;
    std::vector<WeatherBoltSegment> out;
    const auto channel = [&](P from, P to, int levels, float roughness, float width, float light) {
        std::vector<P> points{from, to};
        float scale = roughness;
        for (int level = 0; level < levels; ++level) {
            std::vector<P> next;
            next.reserve(points.size() * 2);
            for (std::size_t i = 0; i + 1 < points.size(); ++i) {
                const P& a = points[i];
                const P& b = points[i + 1];
                const float len = std::sqrt((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]) + (b[2] - a[2]) * (b[2] - a[2]));
                next.push_back(a);
                next.push_back({(a[0] + b[0]) * 0.5f + s() * len * scale, (a[1] + b[1]) * 0.5f + s() * len * scale * 0.35f,
                                (a[2] + b[2]) * 0.5f + s() * len * scale});
            }
            next.push_back(points.back());
            points = std::move(next);
            scale *= 0.9f;
        }
        for (std::size_t i = 0; i + 1 < points.size(); ++i) out.push_back({points[i], points[i + 1], width, light});
        return points;
    };
    const P start{foot[0] + s() * 0.25f * top, foot[1] + top, foot[2] + s() * 0.25f * top};
    const auto main_points = channel(start, foot, 7, 0.32f, 1.f, 1.f);
    const int branches = 3 + static_cast<int>(u() * 3.99f);
    for (int i = 0; i < branches; ++i) {
        const std::size_t at = static_cast<std::size_t>((0.08f + 0.6f * u()) * static_cast<float>(main_points.size() - 1));
        const P& from = main_points[at];
        const float remaining = from[1] - foot[1];
        const float length = remaining * (0.25f + 0.35f * u());
        const P to{from[0] + s() * length * 0.8f, from[1] - length * (0.6f + 0.3f * u()), from[2] + s() * length * 0.8f};
        const auto branch = channel(from, to, 5, 0.3f, 0.55f, 0.45f + 0.25f * u());
        if (u() < 0.5f) { // a fork off the branch
            const P& f = branch[branch.size() / 2];
            const float l2 = length * 0.4f;
            channel(f, {f[0] + s() * l2, f[1] - l2 * 0.8f, f[2] + s() * l2}, 4, 0.3f, 0.35f, 0.3f);
        }
    }
    return out;
}

} // namespace skate3::render
