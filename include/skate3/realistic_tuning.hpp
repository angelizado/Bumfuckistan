#pragma once
// ==== Realistic Mod ==== HOST (Community Edition, docs/MODDING.md "Realistic Mod", research/modding/REALISTIC_MOD.md).
// Skater XL-style physics sliders and toggles over the TU3 port, for the PLAYER's skater only. Flick-It stays: one stick
// does the tricks (never a two-stick scheme).
//
// Every field's default is the stock game: a RealisticTuning{} (or one with `on` false) changes nothing, bit for bit. The
// physics reads the tuning the game made active for this tick (main.cpp: the mod's settings in free play; a demo's / TAS
// run's own header in a playback; always stock online and in Party Play's other skaters). A multiplier of exactly 1 and a
// switch at its stock position must leave the stock arithmetic untouched: the hooks test `active()` / the field before they
// touch a number, so a run with the mod off is the same run.
//
// The text form (to_text / from_text) is what a demo header (`set realistic <text>`) and a settings event carry: the fields
// that differ from stock as `key=<8 hex digits of the float's bits>` separated by commas, or "off". Unknown keys are kept out
// (a newer build's field) and reported by from_text so a playback can say it cannot repeat them.
#include <array>
#include "skate3/bit_cast.hpp"
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

namespace skate3 {

// ---- Krinsher's tunables (user, 2026-12-03: "this was a realistic mod a dude names krinsher make sure you credit him ... add all his
// sliders and toggles in tunables"): every slider and switch of the Tunables group of his Cheat Engine table "Reflipped" (made by
// Krinsher & matt for the PS3 game under RPCS3). Only his NAMES (and the stock numbers in them) come from the table: what each one is
// in this port, and where it acts, is research/modding/REALISTIC_MOD.md "Krinsher's tunables". The values are in the game's own units
// (his table edits the game's numbers), the stock value the TU3 data's; a toggle is 0 / 1 (1 = his script switched on).
// X(id, tab, section, his name, toggle, stock, min, max, step, physics, hint). `physics` = it changes the simulation (a demo / online
// compare looks at it); false = a look (camera, picture, HUD).
#include "skate3/realistic_tunables.inc" // defines SKATE3_REALISTIC_TUNABLES(X)

enum class Tune : std::uint16_t {
#define SKATE3_TUNE_ENUM(id, ...) id,
    SKATE3_REALISTIC_TUNABLES(SKATE3_TUNE_ENUM)
#undef SKATE3_TUNE_ENUM
    count
};
inline constexpr std::size_t kTuneCount = static_cast<std::size_t>(Tune::count);

struct TuneInfo {
    const char* key;     // the text form's / preset file's key
    const char* tab;     // the window's group (a chip under Tunables)
    const char* section; // his sub-group's name ("" = none)
    const char* name;    // his name for it
    bool toggle;         // a switch (0 / 1)
    float stock, min, max, step;
    bool physics;
    const char* hint;
};
inline const std::array<TuneInfo, kTuneCount>& tune_info() {
    static constexpr std::array<TuneInfo, kTuneCount> info{{
#define SKATE3_TUNE_INFO(id, tab, section, name, toggle, stock, min, max, step, physics, hint) \
    {#id, tab, section, name, toggle, stock, min, max, step, physics, hint},
        SKATE3_REALISTIC_TUNABLES(SKATE3_TUNE_INFO)
#undef SKATE3_TUNE_INFO
    }};
    return info;
}
inline constexpr std::array<float, kTuneCount> stock_tunes() {
    return {{
#define SKATE3_TUNE_STOCK(id, tab, section, name, toggle, stock, ...) stock,
        SKATE3_REALISTIC_TUNABLES(SKATE3_TUNE_STOCK)
#undef SKATE3_TUNE_STOCK
    }};
}

struct RealisticTuning {
    bool on = false; // the mod runs (false: stock, whatever the fields say)

    // ---- Physics
    float gravity = 1.f;            // x the world gravity on the player's skater and board
    float pop = 1.f;                // x the ollie / nollie pop impulse
    float push = 1.f;               // x a push's speed gain
    float top_speed = 1.f;          // x the push speed limits (the speed a push stops adding to)
    float rolling_friction = 1.f;   // x the rolling drag (0 = no drag: keeps rolling)
    float carve = 1.f;              // x the steering / carve response
    float air_spin = 1.f;           // x the body spin speed in the air
    float board_weight = 1.f;       // x the board's flip inertia: heavier = slower, lazier flips (1 / x on the flip speed)
    float landing_tolerance = 1.f;  // x the angles a landing may be off by before it bails (more = more forgiving)
    float powerslide_friction = 1.f; // x the wheels' grip in a powerslide (SlideGround's wheel friction)
    float manual_wobble = 1.f;      // x the manual's own wobble (its procedural and animation noise): more = correct it with the stick

    // ---- Tricks
    float trick_speed = 1.f;        // x the flip / trick animation speed
    bool flick_speed = false;       // the speed of the flick sets the trick's speed (a fast flick spins the board fast)
    float flick_sensitivity = 1.f;  // with flick_speed: how much the flick's speed changes the trick's
    bool manual_catch = false;      // the flipping board is not caught by itself: let the stick go back to the middle to catch

    // ---- Grinds
    float grind_magnet = 1.f;       // x how far a grind reaches for the board in the air (lock distance, air assist); 0 = land it exactly

    // ---- Assists (true = the stock assist)
    bool auto_revert = true;        // a landing turned more than the stock limit is turned back to the travel direction
    bool air_align = true;          // the body / board line up for the landing by themselves in the air
    bool grind_assist = true;       // the in-air steering onto a grind the trajectory found (GrindAirAdjust)
    bool auto_push = true;          // Easy's automatic push to keep rolling (the other modes have none)

    // ---- Camera (HOST look, no physics)
    float camera_height = 1.f;      // x the follow camera's height over the skater
    float camera_distance = 1.f;    // x the follow camera's distance behind
    float camera_fov = 1.f;         // x the follow camera's field of view

    // ---- Krinsher's tunables (above: SKATE3_REALISTIC_TUNABLES), the game's own numbers
    std::array<float, kTuneCount> tunes = stock_tunes();

    bool active() const { return on; }
    // One of Krinsher's tunables: its value now (the stock value while the mod is off), whether it differs from stock, and (a value whose
    // stock is not 0) its ratio to stock, for a hook that scales the port's own number.
    float tune(Tune id) const { return on ? tunes[static_cast<std::size_t>(id)] : stock_tunes()[static_cast<std::size_t>(id)]; }
    bool tuned(Tune id) const {
        const auto i = static_cast<std::size_t>(id);
        return on && skate3::bit_cast<std::uint32_t>(tunes[i]) != skate3::bit_cast<std::uint32_t>(stock_tunes()[i]);
    }
    bool tune_on(Tune id) const { return tune(id) != 0.f; }
    float tune_ratio(Tune id) const {
        const float s = stock_tunes()[static_cast<std::size_t>(id)];
        return tuned(id) && s != 0.f ? tunes[static_cast<std::size_t>(id)] / s : 1.f;
    }
    // The fields that change the simulation (not the camera / picture): a playback / online check compares these.
    bool changes_physics() const {
        if (!on) return false;
        RealisticTuning stock;
        stock.on = true;
        stock.camera_height = camera_height;
        stock.camera_distance = camera_distance;
        stock.camera_fov = camera_fov;
        for (std::size_t i = 0; i < kTuneCount; ++i)
            if (!tune_info()[i].physics) stock.tunes[i] = tunes[i];
        return !(*this == stock);
    }
    bool operator==(const RealisticTuning&) const = default;

    // The one list of fields: key, pointer. Order = the text's order.
    struct FloatField { const char* key; float RealisticTuning::*field; };
    struct FlagField { const char* key; bool RealisticTuning::*field; };
    static constexpr std::array<FloatField, 17> float_fields() {
        return {{{"gravity", &RealisticTuning::gravity},
                 {"pop", &RealisticTuning::pop},
                 {"push", &RealisticTuning::push},
                 {"top_speed", &RealisticTuning::top_speed},
                 {"rolling_friction", &RealisticTuning::rolling_friction},
                 {"carve", &RealisticTuning::carve},
                 {"air_spin", &RealisticTuning::air_spin},
                 {"board_weight", &RealisticTuning::board_weight},
                 {"landing_tolerance", &RealisticTuning::landing_tolerance},
                 {"powerslide_friction", &RealisticTuning::powerslide_friction},
                 {"manual_wobble", &RealisticTuning::manual_wobble},
                 {"trick_speed", &RealisticTuning::trick_speed},
                 {"flick_sensitivity", &RealisticTuning::flick_sensitivity},
                 {"grind_magnet", &RealisticTuning::grind_magnet},
                 {"camera_height", &RealisticTuning::camera_height},
                 {"camera_distance", &RealisticTuning::camera_distance},
                 {"camera_fov", &RealisticTuning::camera_fov}}};
    }
    static constexpr std::array<FlagField, 6> flag_fields() {
        return {{{"flick_speed", &RealisticTuning::flick_speed},
                 {"manual_catch", &RealisticTuning::manual_catch},
                 {"auto_revert", &RealisticTuning::auto_revert},
                 {"air_align", &RealisticTuning::air_align},
                 {"grind_assist", &RealisticTuning::grind_assist},
                 {"auto_push", &RealisticTuning::auto_push}}};
    }

    // "off", "on" (all stock) or "on,gravity=3f400000,manual_catch=1,...": the fields that differ from stock.
    std::string to_text() const {
        if (!on) return "off";
        std::string out = "on";
        const RealisticTuning stock;
        for (const auto& f : float_fields()) {
            if (skate3::bit_cast<std::uint32_t>(this->*f.field) == skate3::bit_cast<std::uint32_t>(stock.*f.field)) continue;
            char hex[16];
            std::snprintf(hex, sizeof hex, "%08x", skate3::bit_cast<std::uint32_t>(this->*f.field));
            out += std::string(",") + f.key + "=" + hex;
        }
        for (const auto& f : flag_fields())
            if (this->*f.field != stock.*f.field) out += std::string(",") + f.key + "=" + (this->*f.field ? "1" : "0");
        for (std::size_t i = 0; i < kTuneCount; ++i) {
            if (skate3::bit_cast<std::uint32_t>(tunes[i]) == skate3::bit_cast<std::uint32_t>(stock.tunes[i])) continue;
            char hex[16];
            std::snprintf(hex, sizeof hex, "%08x", skate3::bit_cast<std::uint32_t>(tunes[i]));
            out += std::string(",k.") + tune_info()[i].key + "=" + hex;
        }
        return out;
    }
    // Reads to_text's form. `unknown` (optional) gets the keys this build does not know (a newer build's fields).
    static RealisticTuning from_text(std::string_view text, std::vector<std::string>* unknown = nullptr) {
        RealisticTuning t;
        std::size_t at = 0;
        bool first = true;
        while (at <= text.size()) {
            const std::size_t comma = text.find(',', at);
            const std::string_view item = text.substr(at, comma == std::string_view::npos ? std::string_view::npos : comma - at);
            at = comma == std::string_view::npos ? text.size() + 1 : comma + 1;
            if (first) {
                first = false;
                t.on = item == "on";
                if (!t.on) return RealisticTuning{};
                continue;
            }
            const std::size_t eq = item.find('=');
            if (eq == std::string_view::npos) continue;
            const std::string key(item.substr(0, eq));
            const std::string value(item.substr(eq + 1));
            bool known = false;
            for (const auto& f : float_fields())
                if (key == f.key) {
                    t.*f.field = skate3::bit_cast<float>(static_cast<std::uint32_t>(std::strtoul(value.c_str(), nullptr, 16)));
                    known = true;
                }
            for (const auto& f : flag_fields())
                if (key == f.key) {
                    t.*f.field = value == "1";
                    known = true;
                }
            if (key.starts_with("k."))
                for (std::size_t i = 0; i < kTuneCount; ++i)
                    if (key.compare(2, std::string::npos, tune_info()[i].key) == 0) {
                        t.tunes[i] = skate3::bit_cast<float>(static_cast<std::uint32_t>(std::strtoul(value.c_str(), nullptr, 16)));
                        known = true;
                    }
            if (!known && unknown) unknown->push_back(key);
        }
        return t;
    }
};

} // namespace skate3
