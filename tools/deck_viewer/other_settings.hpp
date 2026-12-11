#pragma once
// ==== Game Settings > Mods > Other ==== (user, 2026-11-30: "can we make the toggles like online speed, fps cap, v10 bounce and any
// other game altering shi togglable in game instead of having to leave game put in the mods section under other"; "add a setting
// for levels of msaa so it can be turned off"). The rows of that page: what config.ini holds for the game itself, changed while
// playing. main.cpp builds the rows over its own settings (the lambdas read and write the running game, write the key back to
// config.ini and keep the choice for the maps that follow); this header has the widgets, the value lists and their labels.
//
// Most rows act at once. A row for something the game reads when a map loads (world objects, the living world, the speed wobble,
// the camera shake) says "(next map)" until the map that follows has it. The anti-aliasing levels below are Video Settings >
// Anti-Aliasing's since 2026-12-11 (user: "move anti aliasing into video settings"; the renderer is built with it: next map).
#include "playtest_config.hpp"
#include "skate3/assets/host_settings.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace other_settings {

using Row = skate3::assets::HostSettingRow;

// "" while the row's value is what the game runs now, else the note after it ("next map").
using Note = std::function<std::string()>;
inline std::string with_note(std::string text, const Note& note) {
    if (note) if (const auto n = note(); !n.empty()) text += " (" + n + ")";
    return text;
}

// An On / Off row (A or left / right flips it).
inline Row toggle_row(std::string title, std::function<bool()> get, std::function<void(bool)> set, Note note = {}) {
    Row row;
    row.title = std::move(title);
    row.text = [get, note] { return with_note(get() ? "On" : "Off", note); };
    row.number = [] { return 0; };
    row.change = [get, set](int) { set(!get()); };
    return row;
}

// A row that steps through named values with left / right, wrapping round (0-based index).
inline Row choice_row(std::string title, std::function<std::vector<std::string>()> labels, std::function<int()> get,
                      std::function<void(int)> set, Note note = {}) {
    Row row;
    row.title = std::move(title);
    row.text = [labels, get, note]() -> std::string {
        const auto names = labels();
        const int i = get();
        return with_note(i >= 0 && i < static_cast<int>(names.size()) ? names[static_cast<std::size_t>(i)] : std::string(), note);
    };
    row.number = [] { return 0; };
    row.change = [labels, get, set](int direction) {
        const int n = static_cast<int>(labels().size());
        if (n > 0) set(((get() + direction) % n + n) % n);
    };
    return row;
}

// ---- value lists. `with_value` keeps a value the file has that the list does not (a hand-edited max_fps = 75): it joins the list in
// its place, so the row shows what the game runs and left / right go on from there.
inline std::vector<float> with_value(std::vector<float> values, float current, float tolerance) {
    const bool known = std::any_of(values.begin(), values.end(), [&](float v) { return std::fabs(v - current) <= tolerance; });
    if (!known && std::isfinite(current)) {
        values.push_back(current);
        std::sort(values.begin(), values.end());
    }
    return values;
}
inline int index_of(const std::vector<float>& values, float current) { // the nearest entry
    int best = 0;
    for (std::size_t i = 0; i < values.size(); ++i)
        if (std::fabs(values[i] - current) < std::fabs(values[static_cast<std::size_t>(best)] - current)) best = static_cast<int>(i);
    return best;
}

// Frame-rate cap: 0 = no cap.
inline std::vector<float> fps_caps(float current) { return with_value({0.f, 30.f, 60.f, 90.f, 120.f, 144.f, 165.f, 240.f, 300.f, 500.f}, current, .5f); }
inline std::string fps_label(float fps) { return fps <= 0.f ? "Off" : std::to_string(static_cast<int>(std::lround(fps))) + " FPS"; }

// Anti-aliasing: the samples a pixel. The levels the menu offers are the ones up to 8 the GPU takes (1 = off, always there).
inline std::vector<std::uint32_t> msaa_levels(std::uint32_t gpu_max) {
    std::vector<std::uint32_t> levels{1};
    for (std::uint32_t level = 2; level <= 8; level <<= 1)
        if (level <= gpu_max) levels.push_back(level);
    return levels;
}
inline std::string msaa_label(std::uint32_t samples) { return samples <= 1 ? "Off" : std::to_string(samples) + "x"; }
// The level a request for `requested` samples is (a power of two, capped by the GPU and by the menu's 8).
inline std::uint32_t msaa_level(std::uint32_t requested, std::uint32_t gpu_max) {
    return std::min({std::bit_floor(std::max(requested, 1u)), std::max(gpu_max, 1u), 8u});
}

// Brightness: the exposure in EV stops, in the steps the Up / Down keys take.
inline std::vector<float> exposure_steps() {
    std::vector<float> steps;
    const int count = static_cast<int>(std::lround((playtest_config::exposure_ev_max - playtest_config::exposure_ev_min) / playtest_config::exposure_ev_step));
    for (int i = 0; i <= count; ++i) steps.push_back(playtest_config::exposure_ev_min + static_cast<float>(i) * playtest_config::exposure_ev_step);
    return steps;
}
inline std::string exposure_label(float ev) {
    return std::fabs(ev) < .005f ? "Default" : playtest_config::format_exposure_ev(ev) + " EV";
}

// Speed wobble and the camera's speed shake: x the real game's amount (1 = the real game).
inline std::vector<float> wobble_strengths(float current) { return with_value({0.f, .25f, .5f, 1.f, 1.5f, 2.f, 3.f, 5.f}, current, .005f); }
inline std::vector<float> shake_levels(float current) { return with_value({0.f, .5f, 1.f, 2.f, 3.f, 5.f}, current, .005f); }
inline std::string amount_label(float scale) {
    if (scale <= 0.f) return "Off";
    if (std::fabs(scale - 1.f) < .005f) return "Normal";
    return std::to_string(static_cast<int>(std::lround(scale * 100.f))) + "%";
}

// "0.5", "2", "1.5": a number as config.ini holds it.
inline std::string number_text(float value) {
    char text[32];
    std::snprintf(text, sizeof text, "%g", static_cast<double>(value));
    return text;
}

// ==== input delay ==== (user, 2026-12-05: "in the other section in the game allow the user to increase the MS of input delay")
// config.ini [dev] input_delay_ms: the game reads every controller this many ms late, 0 = none (main.cpp's delay line), up to
// playtest_config::input_delay_ms_max. The game takes the pad once a game tick (pad_poll_hz 60, as TU3: 1/60 s), so a delay is
// whole ticks: the delay line rounds it to the nearest read. The row steps 1 ms at a time, 0 to 500 (user 2026-12-07: "go up in 1ms
// increments as atm it goes up at 17ms sections"; it was whole ticks, 17 / 33 / 50 ...); a hand-edited fraction joins the list.
inline std::vector<float> input_delays(float current) {
    std::vector<float> ms;
    for (int i = 0; i <= static_cast<int>(playtest_config::input_delay_ms_max); ++i) ms.push_back(static_cast<float>(i));
    return with_value(std::move(ms), current, .05f);
}
inline std::string input_delay_label(float ms) { return ms <= 0.f ? "Off" : number_text(ms) + " ms"; }

// Button prompts: config.ini's three values, in the order the row shows them.
inline const std::vector<std::string>& prompt_labels() {
    static const std::vector<std::string> labels{"Automatic", "Xbox", "PlayStation"};
    return labels;
}
inline const char* prompt_key(int index) { return index == 1 ? "xbox" : index == 2 ? "playstation" : "auto"; }

} // namespace other_settings
