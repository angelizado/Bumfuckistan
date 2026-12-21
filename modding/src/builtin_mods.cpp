// SPDX-License-Identifier: GPL-3.0-only
// The Community Edition mods, built into the game (docs/MODDING.md, research/modding/MOD_SYSTEM.md): HUD Colours, Graphics
// Overhaul and Custom Logos, the manager that runs them, their saved settings and Game Settings > Mods.
// They were Lua scripts under mods/ until 2026-11-23; the ids, names, menus, saved keys and log lines are the same, so a
// player's settings carry over.
#include "skate3/modding/mod_manager.hpp"
#include "skate3/modding/windows_media.hpp"
#include "skate3/modding/realistic_mod.hpp"
#include "skate3/modding/pb_leaderboard.hpp"
#include "lamp_lists.hpp"
#include "glow_painter.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/host_graphics.hpp"
#include "skate3/assets/memcard_save.hpp"
#include "skate3/assets/host_settings.hpp"
#include "skate3/assets/custom_fonts.hpp"
#include "skate3/assets/font_raster.hpp"
#include "skate3/assets/hud_layout.hpp"
#include "skate3/assets/hud_style.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/io/long_path.hpp"
#include "skate3/render/host_sky.hpp"
#include "skate3/render/camera.hpp"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace fs = std::filesystem;

namespace skate3::modding {
namespace {

using render::operator+;
using render::operator-;
using render::operator*;

// UTF-8 strings <-> paths (std::filesystem::u8path is deprecated in C++20 and u8string() returns std::u8string).
fs::path from_utf8(const std::string& s) { return fs::path(std::u8string(s.begin(), s.end())); }
std::string to_utf8(const fs::path& p) { const auto u = p.u8string(); return std::string(u.begin(), u.end()); }
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string read_text(const fs::path& p) {
    io::ifstream f(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
}
// "hdr" for "C:/skies/Dusk.HDR" (the characters after the last dot, when they are all letters or digits).
std::string extension_of(const fs::path& p) {
    const std::string name = lower(to_utf8(p));
    const auto dot = name.find_last_of('.');
    if (dot == std::string::npos || dot + 1 == name.size()) return {};
    const std::string ext = name.substr(dot + 1);
    for (const char c : ext) if (!std::isalnum(static_cast<unsigned char>(c))) return {};
    return ext;
}
std::string number_text(double v) { // a number as the saved lists write it ("%.14g": 0.5, 2)
    char text[40];
    std::snprintf(text, sizeof text, "%.14g", v);
    return text;
}

// XInput buttons (ModPad::buttons).
constexpr std::uint16_t kBack = 0x0020, kLeftStick = 0x0040, kRightStick = 0x0080, kLeftBumper = 0x0100, kA = 0x1000,
                        kX = 0x4000, kY = 0x8000;
constexpr std::uint16_t kUp = 0x0001, kDown = 0x0002, kLeft = 0x0004, kRight = 0x0008, kRightBumper = 0x0200, kB = 0x2000;

// ---- a mod's saved values: local/mod-data/<id>/storage.txt, one "key<TAB>s:text" / "n:number" / "b:0|1" per line
struct Storage {
    fs::path file;
    std::map<std::string, std::string> values;
    void load() {
        values.clear();
        io::ifstream f(file);
        for (std::string line; std::getline(f, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto tab = line.find('\t');
            if (tab == std::string::npos || line.size() < tab + 3) continue;
            values[line.substr(0, tab)] = line.substr(tab + 1);
        }
    }
    void save() const {
        std::error_code ec;
        io::create_directories(file.parent_path(), ec);
        io::ofstream f(file);
        for (const auto& [k, v] : values) f << k << '\t' << v << '\n';
    }
    void save_atomic() const {
        std::ostringstream out;
        for (const auto& [key, value] : values) out << key << '\t' << value << '\n';
        const auto text = out.str();
        assets::write_file_atomic(file, {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    }
    const std::string* find(const std::string& key, char type) const {
        const auto it = values.find(key);
        return it != values.end() && it->second.size() >= 2 && it->second[0] == type && it->second[1] == ':' ? &it->second : nullptr;
    }
    bool flag(const std::string& key, bool fallback) const { const auto* v = find(key, 'b'); return v ? v->size() > 2 && (*v)[2] == '1' : fallback; }
    double number(const std::string& key, double fallback) const { const auto* v = find(key, 'n'); return v ? std::strtod(v->c_str() + 2, nullptr) : fallback; }
    std::string text(const std::string& key, const std::string& fallback) const { const auto* v = find(key, 's'); return v ? v->substr(2) : fallback; }
    void set(const std::string& key, bool v) { values[key] = std::string("b:") + (v ? "1" : "0"); }
    void set(const std::string& key, double v) { std::ostringstream o; o.precision(17); o << v; values[key] = "n:" + o.str(); }
    void set(const std::string& key, const std::string& v) { values[key] = "s:" + v; }
};

// What a running mod sees of the game.
struct Context {
    ModHost host;
    ModPad pad, previous_pad;
    std::vector<std::string> log;
    bool settings_changed = false;
    bool down(std::uint16_t bit) const { return (pad.buttons & bit) != 0; }
    bool pressed(std::uint16_t bit) const { return (pad.buttons & bit) != 0 && (previous_pad.buttons & bit) == 0; }
};

// Graphics Overhaul's shipped Glow Painter paint (Drifty 3dfb9fc8, modding/data/glow-paint), read for a map the player has not
// painted (empty path when there is none): modding/data/glow-paint under the working folder (a playtest / player folder: skate
// 3.exe carries it packed, tools/playtest_files.txt, unpacked into gamedata\cache\files, the working folder; a dev run from the
// checkout reads the repository's own), else <exe folder>/mods/graphics-overhaul/glow-paint (the dev build's post-build copy).
// User 2026-12-02: the lights must come with the two exes ("driftys street lights still dont work" after copying only those).
// Graphics Overhaul's shipped presets and their skies (modding/data/graphics-overhaul/presets, skies) are found the same way.
inline fs::path shipped_mod_data(const fs::path& packed_name, const fs::path& exe_name) {
    std::error_code ec;
    const fs::path packed = fs::path("modding") / "data" / packed_name;
    if (io::is_directory(packed,ec)) {
        auto full = fs::absolute(packed,ec);
        return ec ? packed : full;
    }
#ifdef _WIN32
    wchar_t exe[32768];
    const DWORD n = GetModuleFileNameW(nullptr,exe,static_cast<DWORD>(std::size(exe)));
    if (n == 0 || n >= std::size(exe)) return {};
    return fs::path(std::wstring(exe,n)).parent_path() / "mods" / "graphics-overhaul" / exe_name;
#else
    return {};
#endif
}
inline fs::path shipped_glow_paint() { return shipped_mod_data("glow-paint", "glow-paint"); }
inline fs::path shipped_looks() { return shipped_mod_data("graphics-overhaul", "looks"); } // presets/ and skies/

// One built-in mod: what it is, and what it does while it is switched on.
class Mod {
public:
    virtual ~Mod() = default;
    Context* game = nullptr;
    std::string id;
    fs::path data_dir; // local/mod-data/<id>
    Storage storage;
    std::vector<assets::HostSettingsScreen> screens;  // shown under Game Settings > Mods > this mod
    std::vector<assets::HostSettingRow> control_rows; // appended to Control Settings
    virtual void start() = 0;                          // reads the saved settings, applies them and builds the rows
    virtual void stop() = 0;                           // undoes what it changed in the engine: back to retail
    virtual void frame(double) {}
    virtual bool file_drop(const fs::path&) { return false; } // true when the mod took the file

protected:
    void say(const std::string& text) { game->log.push_back("MOD " + id + ": " + text); }
    // The game's own widgets: an On / Off selector, a selector over names (1-based index), a 0..100 % slider, a row that opens a page.
    static assets::HostSettingRow toggle_row(std::string title, std::function<bool()> get, std::function<void(bool)> set) {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.text = [get] { return std::string(get() ? "On" : "Off"); };
        row.number = [] { return 0; };
        row.change = [get, set](int) { set(!get()); };
        return row;
    }
    static assets::HostSettingRow selector_row(std::string title, std::function<std::vector<std::string>()> values, std::function<int()> get,
                                               std::function<void(int)> set) {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.text = [values, get]() -> std::string {
            const auto v = values();
            const int i = get();
            return i >= 1 && i <= static_cast<int>(v.size()) ? v[static_cast<std::size_t>(i - 1)] : std::string();
        };
        row.number = [] { return 0; };
        row.change = [values, get, set](int direction) {
            const int n = static_cast<int>(values().size());
            if (n > 0) set(((get() - 1 + direction) % n + n) % n + 1);
        };
        return row;
    }
    static assets::HostSettingRow slider_row(std::string title, double min, double max, double step, std::function<double()> get,
                                             std::function<void(double)> set) {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.slider = true;
        row.text = [] { return std::string(); };
        row.number = [min, max, get] { return static_cast<int>(std::lround((get() - min) / (max - min) * 10.0)); };
        row.change = [min, max, step, get, set](int direction) { set(std::clamp(get() + step * direction, min, max)); };
        return row;
    }
    assets::HostSettingRow submenu_row(std::string title, const std::string& screen) const {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.opens = "core:mods/" + id + "." + screen;
        return row;
    }
    static assets::HostSettingsScreen screen(std::string screen_id, std::string title, std::vector<assets::HostSettingRow> rows) {
        assets::HostSettingsScreen s;
        s.id = std::move(screen_id);
        s.title = std::move(title);
        s.rows = std::move(rows);
        return s;
    }
};

// ==== HUD Colours ==== text and authored glow effects in the HUD and menus (assets::set_apt_hud_palette).
// A swatch of -1 uses the game's own colour.
// Hex colours (user, 2026-12-06: "allow the user to pick the hex code if they click it instead of picking presets"): A on a colour row
// opens the text entry popup with the colour's code (#RRGGBB; RGB, with or without '#', is taken too); left / right still step the
// swatches (from a typed colour: from its nearest swatch). Storage: "text" / "glow" = the swatch number, 0 = a typed colour, kept in
// "text_hex" / "glow_hex" ("#RRGGBB"). An older build reads 0 as Retail.
class HudColours final : public Mod {
    struct Swatch { const char* name; std::int64_t colour; };
    static constexpr Swatch kSwatches[] = {
        {"Retail", -1},        {"White", 0xFFFFFF},  {"Silver", 0xB8C0CC}, {"Red", 0xFF2D2D},      {"Crimson", 0xC8102E},
        {"Orange", 0xFF8A1F},  {"Gold", 0xFFC425},   {"Yellow", 0xFFF03A}, {"Lime", 0xA8FF2E},     {"Green", 0x2EE85A},
        {"Mint", 0x4DFFC3},    {"Teal", 0x16C2B0},   {"Cyan", 0x2EF2FF},   {"Sky Blue", 0x4AB2FF}, {"Blue", 0x2E5BFF},
        {"Indigo", 0x5B3DF5},  {"Purple", 0x9B3DFF}, {"Violet", 0xD24DFF}, {"Magenta", 0xFF2EE6},  {"Pink", 0xFF7AC2},
        {"Black", 0x000000},
    };
    // ==== online name colour boxes ==== the colour box beside each name on the online leaderboard: Retail, Transparent (user,
    // 2026-12-07: "allow a transparent color btw") and the same colours
    static constexpr Swatch kBoxSwatches[] = {
        {"Retail", -1},        {"Transparent", assets::AptHudPalette::box_transparent}, {"White", 0xFFFFFF}, {"Silver", 0xB8C0CC},
        {"Red", 0xFF2D2D},     {"Crimson", 0xC8102E},  {"Orange", 0xFF8A1F},  {"Gold", 0xFFC425},   {"Yellow", 0xFFF03A},
        {"Lime", 0xA8FF2E},    {"Green", 0x2EE85A},    {"Mint", 0x4DFFC3},    {"Teal", 0x16C2B0},   {"Cyan", 0x2EF2FF},
        {"Sky Blue", 0x4AB2FF}, {"Blue", 0x2E5BFF},    {"Indigo", 0x5B3DF5},  {"Purple", 0x9B3DFF}, {"Violet", 0xD24DFF},
        {"Magenta", 0xFF2EE6}, {"Pink", 0xFF7AC2},     {"Black", 0x000000},
    };
    using Swatches = std::span<const Swatch>;
    struct Pick {
        int swatch = 1;          // 1-based swatch number, 0 = the typed colour
        std::int64_t hex = -1;   // the typed colour (0xRRGGBB) when swatch is 0
        Swatches list = kSwatches;
        std::int64_t colour() const { return swatch ? list[static_cast<std::size_t>(swatch - 1)].colour : hex; }
        int count() const { return static_cast<int>(list.size()); }
    };
    Pick text_, glow_;
    std::array<Pick, 8> boxes_{}; // Player 1-8's colour box (storage "box1".."box8")
    double strength_ = 10;    // 0..10, 10 = the game's own glow

    void apply() const {
        assets::AptHudPalette p;
        p.text = text_.colour();
        p.glow = glow_.colour();
        p.glow_strength = static_cast<int>(strength_);
        for (std::size_t i = 0; i < boxes_.size(); ++i) p.name_boxes[i] = boxes_[i].colour();
        assets::set_apt_hud_palette(p);
    }
    static std::string hex_text(std::int64_t colour) {
        char out[8];
        std::snprintf(out, sizeof out, "#%06X", static_cast<unsigned>(colour & 0xFFFFFF));
        return out;
    }
    // "#RRGGBB", "RRGGBB", "#RGB" or "RGB" (any case, spaces around ignored) -> 0xRRGGBB; nullopt otherwise
    static std::optional<std::int64_t> parse_hex(std::string text) {
        while (!text.empty() && text.front() == ' ') text.erase(text.begin());
        while (!text.empty() && text.back() == ' ') text.pop_back();
        if (!text.empty() && text.front() == '#') text.erase(text.begin());
        if (text.size() == 3) text = {text[0], text[0], text[1], text[1], text[2], text[2]};
        if (text.size() != 6 || !std::all_of(text.begin(), text.end(), [](char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }))
            return std::nullopt;
        return static_cast<std::int64_t>(std::stoul(text, nullptr, 16));
    }
    static int nearest_swatch(Swatches list, std::int64_t colour) { // the closest colour swatch (never Retail or Transparent)
        int best = 2;
        long best_distance = -1;
        for (int i = 1; i <= static_cast<int>(list.size()); ++i) {
            const auto c = list[static_cast<std::size_t>(i - 1)].colour;
            if (c < 0) continue;
            long d = 0;
            for (int shift : {16, 8, 0}) {
                const long delta = static_cast<long>((c >> shift) & 0xFF) - static_cast<long>((colour >> shift) & 0xFF);
                d += delta * delta;
            }
            if (best_distance < 0 || d < best_distance) { best = i; best_distance = d; }
        }
        return best;
    }
    void store(Pick& pick, const std::string& key, Pick next) {
        next.list = pick.list;
        pick = next;
        storage.set(key, static_cast<double>(pick.swatch));
        if (pick.swatch) storage.values.erase(key + "_hex");
        else storage.set(key + "_hex", hex_text(pick.hex));
        storage.save();
        apply();
    }
    assets::HostSettingRow colour_row(std::string title, Pick& pick, std::string key) {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.text = [&pick] { return pick.swatch ? std::string(pick.list[static_cast<std::size_t>(pick.swatch - 1)].name) : hex_text(pick.hex); };
        row.number = [] { return 0; };
        row.change = [this, &pick, key](int direction) {
            const int n = pick.count();
            const int from = pick.swatch ? pick.swatch : nearest_swatch(pick.list, pick.hex);
            store(pick, key, {((from - 1 + direction) % n + n) % n + 1, -1});
        };
        row.typed_initial = [&pick] { const auto c = pick.colour(); return c < 0 ? std::string("#") : hex_text(c); };
        row.typed = [this, &pick, key](const std::string& typed) {
            std::string bare = typed;
            std::erase(bare, ' ');
            if (bare.empty() || bare == "#") { store(pick, key, {1, -1}); return; } // nothing typed: Retail
            const auto colour = parse_hex(typed);
            if (!colour) { say(key + ": \"" + typed + "\" is not a hex colour (#RRGGBB)"); return; }
            for (int i = 1; i <= pick.count(); ++i)
                if (pick.list[static_cast<std::size_t>(i - 1)].colour == *colour) { store(pick, key, {i, -1}); return; } // a swatch's own colour: that swatch
            store(pick, key, {0, *colour});
            say(key + " = " + hex_text(*colour));
        };
        row.max_length = 7;
        row.valid_characters = "#0123456789ABCDEFabcdef";
        return row;
    }
    Pick load(const std::string& key, Swatches list = kSwatches) const {
        const double v = storage.number(key, 1);
        const int i = static_cast<int>(v);
        if (i == 0 && v == 0.0)
            if (const auto colour = parse_hex(storage.text(key + "_hex", {}))) return {0, *colour, list};
        return {i >= 1 && i <= static_cast<int>(list.size()) && static_cast<double>(i) == v ? i : 1, -1, list};
    }

public:
    void start() override {
        text_ = load("text");
        glow_ = load("glow");
        for (std::size_t i = 0; i < boxes_.size(); ++i) boxes_[i] = load("box" + std::to_string(i + 1), kBoxSwatches);
        strength_ = storage.number("glow_strength", 10);
        apply();
        screens.push_back(screen("hud", "HUD Settings", {
            colour_row("HUD Text Colour", text_, "text"),
            colour_row("HUD Glow Colour", glow_, "glow"),
            slider_row("HUD Glow Strength", 0, 10, 1, [this] { return strength_; },
                       [this](double n) { strength_ = n; storage.set("glow_strength", n); storage.save(); apply(); }),
            // ==== online name colour boxes ==== its own page; while it is open the game shows the online leaderboard with Player 1-8
            // over the menu (PauseMenuHost::render_name_box_preview), each row's box in its colour as you change it
            submenu_row("Online Name Colour Boxes", "name_boxes"),
        }));
        std::vector<assets::HostSettingRow> players;
        for (std::size_t i = 0; i < boxes_.size(); ++i)
            players.push_back(colour_row("Player " + std::to_string(i + 1), boxes_[i], "box" + std::to_string(i + 1)));
        screens.push_back(screen("name_boxes", "Online Name Colour Boxes", std::move(players)));
    }
    void stop() override { assets::set_apt_hud_palette({}); }
};

// ==== Custom Logos ==== your own graphics in Edit Skater.
//  * Turns on the Custom Logos picker (Edit Skater > Merchandise > Add Team Logo > Custom Logos). X deletes a graphic, Y toggles
//    Unlimited scaling.
//  * PNG, JPEG, GIF or MP4 files dropped on the game window while Edit Skater is open are added to Custom Logos (a GIF or an MP4
//    plays: on a logo, a deck, a hat, a tattoo; the grip shows its first frame).
//  * Control Settings > Mouse Lock: click in the game to keep the cursor inside it (Alt+Tab releases it).
class CustomLogos final : public Mod {
    bool mouse_lock_ = true;
    static void set_mouse_lock(bool on) {
        auto g = assets::host_graphics();
        g.mouse_lock = on;
        assets::set_host_graphics(g);
    }

public:
    void start() override {
        assets::set_local_cas_graphics_enabled(true);
        mouse_lock_ = storage.flag("mouse_lock", true);
        set_mouse_lock(mouse_lock_);
        control_rows.push_back(toggle_row("Mouse Lock", [this] { return mouse_lock_; }, [this](bool on) {
            mouse_lock_ = on;
            storage.set("mouse_lock", on);
            storage.save();
            set_mouse_lock(on);
        }));
    }
    void stop() override {
        assets::set_local_cas_graphics_enabled(false);
        set_mouse_lock(false);
    }
    bool file_drop(const fs::path& path) override {
        const std::string ext = extension_of(path);
        if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "mp4" && ext != "gif") return false;
        if (!(game->host.cas_open && game->host.cas_open())) {
            say("open Edit Skater to add " + to_utf8(path) + " to Custom Logos");
            return true;
        }
        if (!(game->host.cas_import_logo && game->host.cas_import_logo(path))) {
            // an AV1 / HEVC / VP9 video Windows has no decoder for says so (AV1 plays with the free AV1 Video Extension)
            const auto problem = assets::local_cas_graphic_problem(path);
            say("could not add " + to_utf8(path) + (problem.empty() ? " (a PNG / JPEG up to 4096 x 4096 and 32 MiB, a GIF or MP4 up to 128 MiB, at most 128 graphics)"
                                                                     : ": " + problem));
        }
        return true;
    }
};

// ==== Graphics Overhaul ==== dynamic lighting, dynamic shadows, custom HDRI skies, street lamps and water.
//  * Game Settings > Mods > Graphics Overhaul: Presets, Sun & Shadows, Light Rays, Street Lamps, Sky, Fog, Water, Depth of Field,
//    Enhancements, Editing Tools (that order since 2026-12-21).
//  * Control Settings > Debug Camera is the game's own since 1.12.0 (main.cpp); the editors below still fly that camera.
//  * An .hdr or .exr panorama dropped on the game window is copied into local/mod-data/graphics-overhaul/skies and shown at once.
//  * Street lamp lists per district: the game finds street lamps by shape when a map loads; a list replaces them. The player's own
//    (local/mod-data/graphics-overhaul/lamps/<District>.txt, written by the Lamp Editor) wins over the one built into the game
//    (modding/data/lamps/<District>.txt). A list is one light per line: "x y z" a lamp (world metres, the light just under the
//    lamp's head, shining all round), or "x y z dx dy dz" a spotlight shining along (dx, dy, dz) (a 35 degree cone, about 70 m);
//    either may end with a size (0.5 Small, 1 Medium (the default), 2 Large: the reach x size, the strength x size^2); "#"
//    starts a comment; a file whose only content is "auto" means "use the detected lamps".
//  * Lamp Editor: enters Manual Cam and keeps lamps lit for live previews. The cursor places lights and sets spotlight aim.
//    RB opens the selected light's properties or the preset list. District files can append "| hue saturation value intensity cone"
//    to a light; this also keeps authored point lights independent of grouped legacy street-lamp heads.
class GraphicsOverhaul final : public Mod {
    // One light of a list: 3 numbers a lamp, 4 a lamp and its size, 6 a spotlight, 7 a spotlight and its size.
    struct Light {
        std::array<double, 7> v{};
        int n = 3;
        bool authored = false;
        float hue = -1.f, saturation = 0.f, value = 1.f, intensity = 1.f, cone = 35.f, range = 0.f;
        render::HostLampForm form = render::HostLampForm::radial;
        bool cone_adjustable() const { return spot() && (form == render::HostLampForm::radial || form == render::HostLampForm::flood); }
        bool spot() const { return n >= 6; }
        double size() const { return n == 4 ? v[3] : n == 7 ? v[6] : 1.0; }
        void set_size(double size) {
            v[spot() ? 6 : 3] = size;
            n = spot() ? 7 : 4;
        }
        bool styled() const { return authored || hue >= 0.f || intensity != 1.f || (spot() && cone != 35.f); }
        render::HostLampStyle style() const {
            render::HostLampStyle out;
            out.intensity = intensity;
            out.form = form;
            out.range = range;
            out.cone = cone == 35.f ? 0.82f : std::cos(cone * 0.017453292519943295f);
            out.custom_colour = hue >= 0.f;
            if (out.custom_colour) {
                out.colour = assets::lamp_editor_rgb(hue, saturation, value);
                for (auto& channel : out.colour) channel *= channel;
            }
            return out;
        }
    };
    using Lights = std::vector<Light>;

    struct Settings {
        bool lighting = false, shadows = true, sky_lighting = true, reflections = true;
        bool skin = true;            // Subsurface Skin: the skater's skin scatters light (map.frag host_skin_scatter)
        bool detail = true;          // Surface Detail: custom maps' normal, mask and height maps (parallax occlusion; map.frag host_detail)
        bool occlusion = true;       // Ambient Occlusion: the Skater XL maps' own (their post-processing profile; ambient_occlusion.frag)
        bool scene_refinements = true;
        std::string foliage_season = "original";
        bool neon = true;            // Neon Indicators: the location ribbons (challenge arrows) as glowing tubes (ribbon_tube.vert)
        std::string sky;             // a file in skies/, "" = the game's sky
        double rotation = 0;         // degrees
        double brightness = 0;       // -8..2 stops, 0 = automatic
        std::string lamps = "auto";  // "auto", "on" or "off"
        double lamp_level = 5;       // 0..10, 5 = the default light (0 = dark lamps that still glow)
        int sun_kelvin = 0, lamp_kelvin = 0; // 0 selects Default
        double lamp_hue = -1, lamp_saturation = 1, lamp_value = 1; // the lamps' picked colour (hold A on Lamp Temperature); hue < 0 = the Kelvin
        bool lamp_editor = false;    // not saved: off at every start
        std::string fog = "light";   // "off", "light", "medium" or "heavy"
        double bloom = 5;            // the halo around lit lamps at night: 0 (off) .. 10, 5 = the default
        // Fog's look (render/host_sky.hpp HostLighting::FogLook; user 2026-12-11: "make more fog settings for like darker fog"): density and
        // brightness in percent of the fog's own, its start in metres, a tint (host_fog_tints, 0 = the fog's own colour). Fog Style sets
        // them all (kFogStyles); each can be changed after (the style reads Custom). Default = the fog exactly as before.
        double fog_density = 100, fog_start = 60, fog_brightness = 100;
        int fog_tint = 0;
        // Depth of Field (HostLighting::DepthOfField): off by default; focus 0 the skater, 1 a distance; strength 1..10 (x 0.15 of 1 % of
        // the picture's height); sharp range in metres; near: things in front of the focus blur too.
        // Sun Rays (HostLighting::sun_rays): off by default; strength 1..10, 5 = the default
        bool sun_rays = false;
        double sun_ray_strength = 5;
        // God Rays (HostLighting::god_rays): the same scale
        bool god_rays = false;
        double god_ray_strength = 5;
        bool dof = false, dof_near = false;
        int dof_focus = 0;
        double dof_distance = 10, dof_strength = 4, dof_range = 4;
        // Water (render/host_sky.hpp HostLighting::water): the overhaul's water at all (Water Shader; off: the game's own water),
        // the sea's own shader, the planar reflection's size (0 low .. 3 ultra) and the sea's parts; Water Quality sets them all
        // (kWaterPresets; its Off is Water Shader off, the parts kept), each can be changed after (the quality reads Custom).
        bool water_shader = true;
        bool water_ocean = true;
        int water_reflections = 2;
        bool water_fine = true, water_foam = true, water_caustics = true, water_glitter = true, water_whitecaps = true, water_crest = true;
    } cfg_;
    struct WaterPreset { const char* name; bool ocean; int reflections; bool fine, foam, caustics, glitter, whitecaps, crest; };
    static constexpr WaterPreset kWaterPresets[] = {
        {"Off", true, 2, true, true, true, true, true, true}, // Water Shader off: the game's own water (the parts are left as they are)
        {"Low", true, 0, false, false, false, false, false, false},
        {"Medium", true, 1, false, true, false, true, false, true},
        {"High", true, 2, true, true, true, true, true, true}, // the default
        {"Ultra", true, 3, true, true, true, true, true, true},
    };
    int water_preset() const { // the preset the water settings match, -1 = Custom
        if (!cfg_.water_shader) return 0;
        for (int i = 1; i < static_cast<int>(std::size(kWaterPresets)); ++i) {
            const auto& w = kWaterPresets[i];
            if (cfg_.water_ocean == w.ocean && cfg_.water_reflections == w.reflections && cfg_.water_fine == w.fine && cfg_.water_foam == w.foam &&
                cfg_.water_caustics == w.caustics && cfg_.water_glitter == w.glitter && cfg_.water_whitecaps == w.whitecaps && cfg_.water_crest == w.crest)
                return i;
        }
        return -1;
    }
    void set_water_preset(int i) {
        i = std::clamp(i, 0, static_cast<int>(std::size(kWaterPresets)) - 1);
        cfg_.water_shader = i != 0;
        if (i == 0) return;
        const auto& w = kWaterPresets[i];
        cfg_.water_ocean = w.ocean; cfg_.water_reflections = w.reflections; cfg_.water_fine = w.fine; cfg_.water_foam = w.foam;
        cfg_.water_caustics = w.caustics; cfg_.water_glitter = w.glitter; cfg_.water_whitecaps = w.whitecaps; cfg_.water_crest = w.crest;
    }
    assets::HostSettingRow water_quality_row() {
        assets::HostSettingRow row;
        row.title = "Water Quality";
        row.text = [this] { const int p = water_preset(); return std::string(p < 0 ? "Custom" : kWaterPresets[p].name); };
        row.number = [] { return 0; };
        row.change = [this](int direction) {
            const int n = static_cast<int>(std::size(kWaterPresets)), p = water_preset();
            set_water_preset(p < 0 ? (direction > 0 ? 1 : n - 1) : ((p + direction) % n + n) % n); // Custom: Low or Ultra next
            save();
            apply();
        };
        return row;
    }
    struct FogStyle { const char* name; double density, start, brightness; int tint; };
    static constexpr FogStyle kFogStyles[] = { // Fog Style: the fog look's values together (Custom when they match none)
        {"Default", 100, 60, 100, 0},   // the fog as before
        {"Dark", 125, 40, 40, 1},       // a dark grey veil
        {"Night Mist", 150, 20, 30, 3}, // a low, dark blue mist close in
        {"Smog", 150, 30, 70, 5},       // brown city haze
        {"Thick", 250, 10, 90, 0},      // dense fog in the sky's colour
    };
    int fog_style() const {
        for (int i = 0; i < static_cast<int>(std::size(kFogStyles)); ++i) {
            const auto& f = kFogStyles[i];
            if (cfg_.fog_density == f.density && cfg_.fog_start == f.start && cfg_.fog_brightness == f.brightness && cfg_.fog_tint == f.tint) return i;
        }
        return -1;
    }
    assets::HostSettingRow fog_style_row() {
        assets::HostSettingRow row;
        row.title = "Fog Style";
        row.text = [this] { const int f = fog_style(); return std::string(f < 0 ? "Custom" : kFogStyles[f].name); };
        row.number = [] { return 0; };
        row.change = [this](int direction) {
            const int n = static_cast<int>(std::size(kFogStyles)), f = fog_style();
            const int next = f < 0 ? (direction > 0 ? 0 : n - 1) : ((f + direction) % n + n) % n;
            const auto& s = kFogStyles[next];
            cfg_.fog_density = s.density; cfg_.fog_start = s.start; cfg_.fog_brightness = s.brightness; cfg_.fog_tint = s.tint;
            if (cfg_.fog == "off" && next != 0) cfg_.fog = "medium"; // a style shows nothing with the fog off
            save();
            apply();
        };
        return row;
    }
    static constexpr int kFogStarts[] = {0, 10, 20, 30, 40, 60, 80, 100, 150, 200};
    static constexpr int kDofDistances[] = {2, 3, 5, 7, 10, 15, 20, 30, 50, 100};
    static constexpr int kDofRanges[] = {0, 1, 2, 4, 8, 16, 32};
    static constexpr int kTemperatureStep = 500;
    static constexpr const char* kLampModes[] = {"auto", "on", "off"};
    static constexpr const char* kSeasons[] = {"original", "spring", "summer", "autumn", "winter", "cherry_blossom"};
    static constexpr const char* kFogModes[] = {"off", "light", "medium", "heavy"};
    struct SavedPreset { std::string name; fs::path file; };
    static constexpr std::size_t kPresetNameLength = 24;
    std::vector<SavedPreset> presets_;
    std::size_t selected_preset_ = 0;
    std::string preset_status_;

    std::optional<std::string> district_; // the map the lamps below belong to (nullopt: not looked at yet)
    std::optional<Lights> lamps_;         // this district's list, nullopt = the detected lamps
    std::map<std::string, std::string> pending_lamp_saves_;
    GlowPainter glow_painter_;
    bool painting_glow_ = false;
    enum class EditorPage { world, library, light, colour };
    enum class Operation { add, move, duplicate, aim };
    enum class Action { inspect, library, grab, duplicate, remove_nearest, cancel, place, apply_colour, inherit };
    enum class Property { light, colour, intensity, range, size, spread, move, aim, duplicate, remove, count };
    enum class ColourInput { none, wheel, hue, saturation, value };
    using Form = render::HostLampForm;
    using Widget = assets::LampEditorWidget;
    using Kind = assets::LampEditorWidgetKind;

    struct Fixture {
        const char* name;
        const char* description;
        bool directional;
        Form form;
        float size, intensity, range, cone;
    };
    static constexpr Fixture kFixtures[] = {
        {"Point", "An even pool of light in every direction", false, Form::radial, .55f, 1.f, 12.f, 35.f},
        {"Spot", "A focused circular beam for a subject", true, Form::radial, 1.2f, 2.f, 28.f, 18.f},
        {"Flood", "A wide horizontal wash for walls or a plaza", true, Form::flood, 1.8f, 2.4f, 55.f, 33.f},
        {"Softbox", "A soft directional fill with quick falloff", true, Form::softbox, 1.25f, 1.3f, 9.f, 35.f},
        {"Tube", "A linear strip for edges and rim lighting", true, Form::tube, 1.5f, 1.6f, 12.f, 35.f},
    };
    static constexpr std::array<std::array<float, 2>, 7> kSwatches{{
        {0.f, 0.f}, {.10f, .54f}, {.60f, .44f}, {0.f, .87f}, {.35f, .82f}, {.54f, .9f}, {.80f, .84f}
    }};
    struct View {
        Vec3 origin, forward, right, up;
        float units_per_pixel;
    };
    struct PlacementTarget {
        Vec3 point;
        std::optional<Vec3> normal;
        Vec3 placement() const { return normal ? point + *normal * .25f : point; }
    };
    struct Grab {
        Operation op;
        Light light;
        Vec3 start;
        std::optional<std::array<float, 2>> pointer;
        bool direct_drag = false;
        bool previewed = false;
        bool release_ends_copy = false;
        std::optional<Vec3> aim_target;
    };

    EditorPage editor_page_ = EditorPage::world;
    std::size_t fixture_ = 0, colour_row_ = 0;
    Property property_ = Property::light;
    ColourInput colour_input_ = ColourInput::none;
    std::optional<Property> slider_input_;
    std::optional<std::size_t> selected_;
    std::optional<Light> colour_before_;
    bool lamp_colour_a_held_ = false; // the A held to open it: not an Apply until let go (Enter only reaches the mod with the panel up)
    bool lamp_colour_ = false; // the colour page edits every lamp's colour (lamp_swatch_ -> cfg_.lamp_*), opened by holding A on Lamp Temperature
    Light lamp_swatch_;
    std::optional<Grab> grab_;
    bool editor_was_on_ = false, owns_camera_ = false, pointer_ui_ = false, pointer_mode_ = false;
    double check_clock_ = 0;

    void write_appearance(Storage& file) const {
        file.set("dynamic_lighting", cfg_.lighting); file.set("dynamic_shadows", cfg_.shadows); file.set("sky", cfg_.sky);
        file.set("sky_lighting", cfg_.sky_lighting); file.set("sky_rotation", cfg_.rotation); file.set("sky_brightness", cfg_.brightness);
        file.set("street_lamps", cfg_.lamps); file.set("lamp_brightness", cfg_.lamp_level); file.set("live_reflections", cfg_.reflections);
        file.set("sun_temperature_kelvin", static_cast<double>(cfg_.sun_kelvin));
        file.set("lamp_temperature_kelvin", static_cast<double>(cfg_.lamp_kelvin));
        file.set("lamp_colour_hue", cfg_.lamp_hue); file.set("lamp_colour_saturation", cfg_.lamp_saturation); // (optional: none = the Kelvin)
        file.set("lamp_colour_value", cfg_.lamp_value);
        file.set("fog", cfg_.fog); file.set("bloom_level", cfg_.bloom);
        // (optional in a preset, as water_shader: one saved before them loads with the fog's own look)
        file.set("fog_density", cfg_.fog_density); file.set("fog_start", cfg_.fog_start); file.set("fog_brightness", cfg_.fog_brightness);
        file.set("fog_tint", static_cast<double>(cfg_.fog_tint));
        file.set("sun_rays", cfg_.sun_rays); file.set("sun_ray_strength", cfg_.sun_ray_strength); // (optional too)
        file.set("god_rays", cfg_.god_rays); file.set("god_ray_strength", cfg_.god_ray_strength); // (optional too)
        file.set("subsurface_skin", cfg_.skin);
        file.set("neon_indicators", cfg_.neon);
        file.set("scene_refinements", cfg_.scene_refinements);
        file.set("foliage_season", cfg_.foliage_season);
        file.set("water_shader", cfg_.water_shader); // (optional in a preset: one saved before it had it loads with the water on)
        file.set("water_ocean", cfg_.water_ocean); file.set("water_reflection_detail", static_cast<double>(cfg_.water_reflections));
        file.set("water_fine_waves", cfg_.water_fine); file.set("water_shore_foam", cfg_.water_foam); file.set("water_caustics", cfg_.water_caustics);
        file.set("water_glitter", cfg_.water_glitter); file.set("water_whitecaps", cfg_.water_whitecaps); file.set("water_crest_light", cfg_.water_crest);
    }
    void read_appearance(const Storage& file) {
        const auto number = [&](const char* key, double fallback) {
            const double value = file.number(key, fallback);
            return std::isfinite(value) ? value : fallback;
        };
        cfg_.lighting = file.flag("dynamic_lighting", false);
        cfg_.shadows = file.flag("dynamic_shadows", true);
        cfg_.sky = file.text("sky", "");
        cfg_.sky_lighting = file.flag("sky_lighting", true);
        cfg_.rotation = std::clamp(number("sky_rotation", 0), 0.0, 345.0);
        cfg_.brightness = std::clamp(number("sky_brightness", 0), -10.0, 4.0);
        cfg_.lamps = file.text("street_lamps", "auto");
        cfg_.reflections = file.flag("live_reflections", true);
        cfg_.lamp_level = number("lamp_brightness", 5);
        cfg_.sun_kelvin = load_temperature(file.number("sun_temperature_kelvin", 0));
        cfg_.lamp_kelvin = load_temperature(file.number("lamp_temperature_kelvin", 0));
        cfg_.lamp_hue = std::min(number("lamp_colour_hue", -1), .9999); // < 0: the Kelvin
        cfg_.lamp_saturation = std::clamp(number("lamp_colour_saturation", 1), 0.0, 1.0);
        cfg_.lamp_value = std::clamp(number("lamp_colour_value", 1), 0.0, 1.0);
        cfg_.fog = file.text("fog", "light");
        cfg_.bloom = number("bloom_level", 5);
        cfg_.fog_density = std::clamp(number("fog_density", 100), 10.0, 500.0);
        cfg_.fog_start = std::clamp(number("fog_start", 60), 0.0, 500.0);
        cfg_.fog_brightness = std::clamp(number("fog_brightness", 100), 0.0, 200.0);
        cfg_.fog_tint = std::clamp(static_cast<int>(std::lround(number("fog_tint", 0))), 0, render::host_fog_tint_count - 1);
        cfg_.sun_rays = file.flag("sun_rays", false);
        cfg_.sun_ray_strength = std::clamp(number("sun_ray_strength", 5), 1.0, 10.0);
        cfg_.god_rays = file.flag("god_rays", false);
        cfg_.god_ray_strength = std::clamp(number("god_ray_strength", 5), 1.0, 10.0);
        cfg_.skin = file.flag("subsurface_skin", true);
        cfg_.neon = file.flag("neon_indicators", true);
        cfg_.scene_refinements = file.flag("scene_refinements", true);
        cfg_.foliage_season = file.text("foliage_season", "original");
        cfg_.water_shader = file.flag("water_shader", true);
        cfg_.water_ocean = file.flag("water_ocean", true);
        cfg_.water_reflections = std::clamp(static_cast<int>(std::lround(number("water_reflection_detail", 2))), 0, 3);
        cfg_.water_fine = file.flag("water_fine_waves", true);
        cfg_.water_foam = file.flag("water_shore_foam", true);
        cfg_.water_caustics = file.flag("water_caustics", true);
        cfg_.water_glitter = file.flag("water_glitter", true);
        cfg_.water_whitecaps = file.flag("water_whitecaps", true);
        cfg_.water_crest = file.flag("water_crest_light", true);
    }
    void save() {
        write_appearance(storage);
        storage.set("surface_detail", cfg_.detail); storage.set("ambient_occlusion", cfg_.occlusion); // not in presets
        storage.set("dof", cfg_.dof); storage.set("dof_focus", static_cast<double>(cfg_.dof_focus)); // not in presets either
        storage.set("dof_distance", cfg_.dof_distance); storage.set("dof_strength", cfg_.dof_strength);
        storage.set("dof_range", cfg_.dof_range); storage.set("dof_near", cfg_.dof_near);
        storage.save();
    }

    static bool valid_preset_name(const std::string& name) {
        return !name.empty() && name.size() <= kPresetNameLength &&
               std::all_of(name.begin(), name.end(), [](unsigned char c) {
                   return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
               }) && name.find_first_not_of(' ') != std::string::npos;
    }

    assets::HostSettingsScreen preset_screen() {
        assets::HostSettingRow save_preset_row;
        save_preset_row.title = "Save New Preset";
        save_preset_row.text = [this] { return preset_status_; };
        save_preset_row.typed_initial = [] { return std::string(); };
        save_preset_row.typed = [this](const std::string& name) { save_preset(name); };
        save_preset_row.max_length = kPresetNameLength;
        auto page = screen("presets", "Presets", {std::move(save_preset_row)});
        if (!presets_.empty()) {
            page.rows.push_back(selector_row("Saved Preset", [this] {
                std::vector<std::string> labels;
                for (const auto& preset : presets_) labels.push_back(preset.name);
                return labels;
            }, [this] { return static_cast<int>(selected_preset_) + 1; },
            [this](int selected) {
                selected_preset_ = static_cast<std::size_t>(selected - 1);
                preset_status_.clear();
            }));
            assets::HostSettingRow load_preset_row;
            load_preset_row.title = "Load Preset";
            load_preset_row.activate = [this] { load_preset(); };
            page.rows.push_back(std::move(load_preset_row));
        }
        return page;
    }

    void read_presets(const fs::path& select = {}) {
        presets_.clear();
        // the player's own, then the shipped ones (Sunny Day, Golden Hour, ...: modding/data/graphics-overhaul) not shadowed by a name
        const fs::path shipped = shipped_looks();
        for (const fs::path& dir : {data_dir / "presets", shipped.empty() ? fs::path{} : shipped / "presets"}) {
        std::error_code ec;
        for (io::directory_iterator it(dir, ec), end; !dir.empty() && !ec && it != end; it.increment(ec)) {
            std::error_code item_error;
            if (it->path().extension() != ".txt" || !it->is_regular_file(item_error)) continue;
            Storage preset;
            preset.file = it->path();
            preset.load();
            if (preset.number("format", 0.0) != 1.0) continue;
            auto name = preset.text("name", "");
            if (name.empty()) {
                const auto stem = to_utf8(preset.file.stem());
                if (stem == "day-1") name = "Day 1";
                else if (stem == "day-2") name = "Day 2";
                else if (stem == "night-1") name = "Night 1";
                else if (stem == "night-2") name = "Night 2";
            }
            if (valid_preset_name(name) && std::none_of(presets_.begin(), presets_.end(), [&](const SavedPreset& p) { return lower(p.name) == lower(name); }))
                presets_.push_back({std::move(name), preset.file});
        }
        }
        std::sort(presets_.begin(), presets_.end(), [](const SavedPreset& a, const SavedPreset& b) {
            return lower(a.name) < lower(b.name);
        });
        const auto chosen = std::find_if(presets_.begin(), presets_.end(), [&](const SavedPreset& p) { return p.file.filename() == select.filename(); });
        selected_preset_ = chosen == presets_.end() ? 0 : static_cast<std::size_t>(chosen - presets_.begin());
    }

    void refresh_preset_menu() {
        const auto page = std::find_if(screens.begin(), screens.end(), [](const auto& item) { return item.id == "presets"; });
        page->rows = preset_screen().rows;
        game->settings_changed = true;
    }

    void save_preset(const std::string& entered) {
        const auto first = entered.find_first_not_of(' ');
        if (first == std::string::npos) return;
        const auto name = entered.substr(first, entered.find_last_not_of(' ') - first + 1);
        if (!valid_preset_name(name)) { preset_status_ = "Invalid name"; return; }
        const auto key = lower(name);
        const auto path = data_dir / "presets" / ("look-" + key + ".txt");
        std::error_code ec;
        if (io::exists(path, ec) || std::any_of(presets_.begin(), presets_.end(), [&](const auto& entry) { return lower(entry.name) == key; })) {
            preset_status_ = "Name already used";
            return;
        }
        if (ec) { preset_status_ = "Save failed"; return; }
        try {
            Storage preset;
            preset.file = path;
            write_appearance(preset);
            preset.set("format", 1.0);
            preset.set("name", name);
            preset.save_atomic();
            read_presets(path);
            preset_status_ = "Saved";
            refresh_preset_menu();
        } catch (const std::exception& e) {
            preset_status_ = "Save failed";
            say("could not save graphics preset: " + std::string(e.what()));
        }
    }

    void load_preset() {
        if (selected_preset_ >= presets_.size()) return;
        Storage preset;
        preset.file = presets_[selected_preset_].file;
        preset.load();
        if (preset.values.empty()) {
            read_presets(preset.file);
            preset_status_ = "Read failed";
            refresh_preset_menu();
            return;
        }
        Storage expected;
        write_appearance(expected);
        if (preset.number("format", 0.0) != 1.0 ||
            !std::all_of(expected.values.begin(), expected.values.end(), [&](const auto& entry) {
                return entry.first == "water_shader" || entry.first.rfind("fog_", 0) == 0 || entry.first.rfind("sun_ray", 0) == 0 || entry.first.rfind("god_ray", 0) == 0 || preset.find(entry.first, entry.second.front()) != nullptr;
            })) {
            preset_status_ = "Invalid preset";
            return;
        }
        auto sky = from_utf8(preset.text("sky", ""));
        std::error_code ec;
        if (!sky.empty() && !io::is_regular_file(data_dir / "skies" / sky, ec) && sky == sky.filename() && !shipped_looks().empty()) {
            // a shipped preset's sky is copied into skies/ (then the Sky row has it too); a player's own file of that name is used as it is
            std::string error;
            const fs::path packed = shipped_looks() / "skies" / sky;
            if (io::is_regular_file(packed, ec) && assets::is_custom_sky_file(packed))
                if (const auto copied = import_sky(packed, error)) sky = from_utf8(*copied);
        }
        if (!sky.empty() && (sky != sky.filename() || !assets::is_custom_sky_file(sky) ||
                             !io::is_regular_file(data_dir / "skies" / sky, ec))) {
            preset_status_ = "Sky missing";
            return;
        }
        const auto previous = cfg_;
        read_appearance(preset);
        if (!sky.empty()) cfg_.sky = to_utf8(sky);
        auto updated = storage;
        write_appearance(updated);
        try {
            updated.save_atomic();
        } catch (const std::exception& e) {
            cfg_ = previous;
            preset_status_ = "Load failed";
            say("could not apply graphics preset: " + std::string(e.what()));
            return;
        }
        storage = std::move(updated);
        apply();
        preset_status_ = "Loaded";
    }

    template <std::size_t N> static int index_of(const char* const (&names)[N], const std::string& value, int fallback) {
        for (std::size_t i = 0; i < N; ++i) if (value == names[i]) return static_cast<int>(i);
        return fallback;
    }
    void apply() const {
        auto g = assets::host_graphics();
        g.dynamic_lighting = cfg_.lighting;
        g.dynamic_shadows = cfg_.shadows;
        g.sky_lighting = cfg_.sky_lighting;
        g.live_reflections = cfg_.reflections;
        g.subsurface_skin = cfg_.skin;
        g.surface_detail = cfg_.detail;
        g.ambient_occlusion = cfg_.occlusion;
        g.neon_indicators = cfg_.neon;
        g.scene_refinements = cfg_.scene_refinements;
        g.foliage_season = index_of(kSeasons, cfg_.foliage_season, 0);
        g.water_shader = cfg_.water_shader;
        g.water_ocean = cfg_.water_ocean;
        g.water_reflection_detail = cfg_.water_reflections;
        g.water_fine_waves = cfg_.water_fine;
        g.water_shore_foam = cfg_.water_foam;
        g.water_caustics = cfg_.water_caustics;
        g.water_glitter = cfg_.water_glitter;
        g.water_whitecaps = cfg_.water_whitecaps;
        g.water_crest_light = cfg_.water_crest;
        g.light_bloom = static_cast<float>(std::clamp(cfg_.bloom / 5.0, 0.0, 2.0));
        g.fog = index_of(kFogModes, cfg_.fog, g.fog);
        g.fog_look.density = static_cast<float>(cfg_.fog_density / 100.0);
        g.fog_look.start = static_cast<float>(cfg_.fog_start);
        g.fog_look.brightness = static_cast<float>(cfg_.fog_brightness / 100.0);
        g.fog_look.tint = cfg_.fog_tint;
        g.sun_rays = cfg_.sun_rays ? static_cast<float>(cfg_.sun_ray_strength / 5.0) : 0.f;
        g.god_rays = cfg_.god_rays ? static_cast<float>(cfg_.god_ray_strength / 5.0) : 0.f;
        g.dof.on = cfg_.dof;
        g.dof.focus = cfg_.dof_focus;
        g.dof.distance = static_cast<float>(cfg_.dof_distance);
        g.dof.strength = static_cast<float>(cfg_.dof_strength * 0.15);
        g.dof.range = static_cast<float>(cfg_.dof_range);
        g.dof.in_front = cfg_.dof_near;
        g.weather_off = false; // ==== weather ==== the Weather mod draws (its own setting) while the overhaul is on
        const int mode = cfg_.lamp_editor ? 1 : index_of(kLampModes, cfg_.lamps, 0); // both editors light the lamps (painted bulbs too) // kLampModes order -> street_lamps 1 auto, 2 on, 0 off
        g.street_lamps = mode == 0 ? 1 : mode == 1 ? 2 : 0;
        g.lamp_brightness = static_cast<float>(std::clamp(cfg_.lamp_level / 5.0, 0.0, 4.0));
        g.sun_temperature_kelvin = cfg_.sun_kelvin;
        g.lamp_temperature_kelvin = cfg_.lamp_kelvin;
        g.lamp_hue = static_cast<float>(cfg_.lamp_hue);
        g.lamp_saturation = static_cast<float>(cfg_.lamp_saturation);
        g.lamp_value = static_cast<float>(cfg_.lamp_value);
        const fs::path sky = cfg_.sky.empty() ? fs::path{} : data_dir / "skies" / from_utf8(cfg_.sky);
        if (!sky.empty() && assets::is_custom_sky_file(sky)) g.sky = to_utf8(sky);
        else g.sky.clear();
        g.sky_rotation = static_cast<int>(std::lround(cfg_.rotation));
        g.sky_brightness = std::clamp(static_cast<int>(std::lround(cfg_.brightness)), -10, 4);
        g.debug_camera = cfg_.lamp_editor; // the Lamp Editor / Glow Painter fly the debug camera (Debug Camera itself is the game's: main.cpp)
        assets::set_host_graphics(g);
    }

    // ---- skies: the .hdr / .exr files in the mod's data folder
    std::vector<std::string> sky_files() const {
        std::vector<std::string> names;
        std::error_code ec;
        for (io::directory_iterator it(data_dir / "skies", ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const auto ext = lower(it->path().extension().string());
            if (ext == ".hdr" || ext == ".exr") names.push_back(to_utf8(it->path().filename()));
        }
        std::sort(names.begin(), names.end(), [](const std::string& a, const std::string& b) { return lower(a) < lower(b); });
        return names;
    }
    // What the Sky row shows for a file: its name without the extension, underscores as spaces, shortened.
    static std::string label(std::string name) {
        if (const auto dot = name.find_last_of('.'); dot != std::string::npos && dot + 1 < name.size()) name.erase(dot);
        std::replace(name.begin(), name.end(), '_', ' ');
        if (name.size() > 18) name = name.substr(0, 16) + "...";
        return name;
    }
    // Keeps a copy of a dropped sky in skies/ (a file that is already there, byte for byte, is reused). Its name there, or why not.
    std::optional<std::string> import_sky(const fs::path& src, std::string& error) const {
        const fs::path dir = data_dir / "skies";
        std::error_code ec;
        if (!io::is_regular_file(src, ec) || io::file_size(src, ec) > (1ull << 30)) { error = "not a file (or over 1 GiB)"; return std::nullopt; }
        io::create_directories(dir, ec);
        std::string stem;
        for (const char c : to_utf8(src.stem()))
            stem += (std::isalnum(static_cast<unsigned char>(c)) || c == ' ' || c == '-' || c == '_' || c == '.' || c == '(' || c == ')' ||
                     static_cast<unsigned char>(c) >= 0x80) ? c : '_';
        if (stem.empty()) stem = "file";
        const std::string ext = lower(to_utf8(src.extension()));
        std::string name = stem + ext;
        for (int k = 2; io::exists(dir / from_utf8(name), ec); ++k) {
            if (io::file_size(dir / from_utf8(name), ec) == io::file_size(src, ec) && read_text(dir / from_utf8(name)) == read_text(src)) break; // already there
            name = stem + " (" + std::to_string(k) + ")" + ext;
            if (k > 999) { error = "no free name"; return std::nullopt; }
        }
        ec.clear();
        if (!io::exists(dir / from_utf8(name), ec)) { ec.clear(); io::copy_file(src, dir / from_utf8(name), ec); }
        if (ec) { error = ec.message(); return std::nullopt; }
        return name;
    }

    // ---- street lamp lists
    static std::optional<Lights> parse_lamps(const std::string& text) {
        Lights list;
        bool automatic = false;
        std::istringstream in(text);
        for (std::string line; std::getline(in, line);) {
            if (const auto hash = line.find('#'); hash != std::string::npos) line.erase(hash);
            std::string attributes;
            if (const auto separator = line.find('|'); separator != std::string::npos) {
                attributes = line.substr(separator + 1);
                line.erase(separator);
            }
            std::istringstream words(line);
            std::vector<double> n;
            std::string word, only;
            int count = 0;
            while (words >> word) {
                if (++count == 1) only = word;
                char* end = nullptr;
                const double value = std::strtod(word.c_str(), &end);
                if (end != word.c_str() && *end == '\0') n.push_back(value);
            }
            if (count == 1 && only == "auto") { automatic = true; continue; }
            if (n.size() == 3 || n.size() == 4 || n.size() == 6 || n.size() == 7) {
                Light light;
                light.n = static_cast<int>(n.size());
                if (!std::all_of(n.begin(), n.end(), [](double value) { return std::isfinite(value); })) continue;
                std::copy(n.begin(), n.end(), light.v.begin());
                float h, s, v, intensity, cone;
                std::istringstream style(attributes);
                if (style >> h >> s >> v >> intensity >> cone &&
                    std::isfinite(h) && std::isfinite(s) && std::isfinite(v) && std::isfinite(intensity) && std::isfinite(cone)) {
                    light.authored = true;
                    light.hue = h < 0.f ? -1.f : h - std::floor(h);
                    light.saturation = std::clamp(s, 0.f, 1.f);
                    light.value = std::clamp(v, 0.f, 1.f);
                    light.intensity = std::clamp(intensity, 0.f, 8.f);
                    light.cone = std::clamp(cone, 5.f, 85.f);
                }
                int form;
                float range;
                if (style >> form >> range && form >= 0 && form <= 3 && std::isfinite(range)) {
                    if (light.spot()) light.form = static_cast<render::HostLampForm>(form);
                    light.range = std::clamp(range, 0.f, 120.f);
                }
                list.push_back(light);
            }
        }
        if (automatic) return std::nullopt;
        return list;
    }
    fs::path lamp_file(const std::string& district) const { return data_dir / "lamps" / from_utf8(district + ".txt"); }
    fs::path lamp_recovery_file(const std::string& district) const {
        return data_dir / "lamps" / from_utf8(district + ".txt.recovery");
    }
    // The list for a district: the player's own file, else the one built into the game.
    static std::optional<std::string> builtin_lamps(const std::string& district) {
        for (unsigned i = 0; i < data::lamp_list_count; ++i) {
            const auto& list = data::lamp_lists[i];
            if (lower(list.district) != lower(district)) continue;
            std::string text;
            for (unsigned k = 0; k < list.count; ++k) { text += list.lines[k]; text += '\n'; }
            return text;
        }
        return std::nullopt;
    }
    // Glow Painter lamp textures -> lights (render::GlowPaintPicker::painted_lamps): rebuilt when the paint, its lights or the map
    // change; each is a lamp with the Street Lamps settings (Brightness, Temperature unless the bulb is painted in a colour, the
    // shadows, Auto / On / Off) and the Light size picked in the painter.
    std::vector<render::PaintedLamp> painted_lamps_;
    std::uint64_t painted_revision_ = ~0ull;
    std::shared_ptr<const render::GlowPaintPicker> painted_picker_;
    void refresh_painted_lamps() {
        const auto picker = render::glow_paint_picker();
        if (glow_painter_.revision() == painted_revision_ && picker == painted_picker_) return;
        painted_revision_ = glow_painter_.revision();
        painted_picker_ = picker;
        auto next = picker ? picker->painted_lamps(glow_painter_.layers(), glow_painter_.lamps()) : std::vector<render::PaintedLamp>{};
        if (next.empty() && painted_lamps_.empty()) return;
        painted_lamps_ = std::move(next);
        if (district_ && !district_->empty()) say("painted lamps for " + *district_ + ": " + std::to_string(painted_lamps_.size()));
        show_lamps(lamps_);
    }
    // Hands a list to the renderer (nullopt: back to the detected lamps), with the painted lamps.
    void show_lamps(const std::optional<Lights>& list) const {
        const auto detected = render::host_detected_lamps();
        if (!list && painted_lamps_.empty()) { render::set_host_lamp_override(nullptr); return; }
        auto lamps = std::make_shared<render::HostLamps>();
        if (!list) { // the detected lamps and the painted ones
            if (detected) *lamps = *detected;
            add_painted(*lamps);
            render::set_host_lamp_override(std::move(lamps));
            return;
        }
        lamps->district = detected ? detected->district : std::string();
        std::vector<std::array<float, 3>> plain_heads;
        std::vector<float> plain_sizes;
        for (const auto& light : *list) {
            std::array<float, 7> p{};
            for (int k = 0; k < light.n; ++k) p[static_cast<std::size_t>(k)] = static_cast<float>(light.v[static_cast<std::size_t>(k)]);
            const float size = std::clamp(static_cast<float>(light.size()), 0.1f, 4.f);
            if (light.n >= 6) {
                const float len = std::sqrt(p[3] * p[3] + p[4] * p[4] + p[5] * p[5]);
                if (len < 1e-6f) continue; // a spotlight with no direction
                for (std::size_t k = 3; k < 6; ++k) p[k] /= len;
                p[6] = size;
                lamps->spots.push_back(p);
                lamps->spot_styles.push_back(light.style());
            } else {
                lamps->heads.push_back({p[0], p[1], p[2]});
                lamps->head_sizes.push_back(size);
                lamps->head_styles.push_back(light.style());
                if (light.styled()) {
                    lamps->lights.push_back({p[0], p[1], p[2], 1.f});
                    lamps->light_sizes.push_back(size);
                    lamps->light_styles.push_back(light.style());
                } else {
                    plain_heads.push_back({p[0], p[1], p[2]});
                    plain_sizes.push_back(size);
                }
            }
        }
        std::vector<float> grouped_sizes;
        const auto grouped = render::group_lamp_heads(plain_heads, plain_sizes, &grouped_sizes);
        lamps->lights.insert(lamps->lights.end(), grouped.begin(), grouped.end());
        lamps->light_sizes.insert(lamps->light_sizes.end(), grouped_sizes.begin(), grouped_sizes.end());
        lamps->light_styles.resize(lamps->lights.size());
        add_painted(*lamps);
        render::set_host_lamp_override(std::move(lamps));
    }
    void add_painted(render::HostLamps& lamps) const {
        lamps.light_sizes.resize(lamps.lights.size(), 1.f);
        lamps.light_styles.resize(lamps.lights.size());
        for (const auto& painted : painted_lamps_) {
            lamps.lights.push_back({painted.position.x, painted.position.y, painted.position.z, painted.weight});
            lamps.light_sizes.push_back(std::clamp(painted.size, .1f, 4.f));
            render::HostLampStyle style;
            style.custom_colour = painted.coloured; // white / warm paint: Lamp Temperature, as the street lamps
            if (style.custom_colour)
                for (std::size_t k = 0; k < 3; ++k) style.colour[k] = painted.colour[k] * painted.colour[k];
            lamps.light_styles.push_back(style);
        }
    }
    // The lights in use (the list, else the detected lamps): the lamps, then the spotlights.
    static Lights active_lamps(bool detected_only = false) {
        Lights out;
        const auto lamps = detected_only ? render::host_detected_lamps() : render::host_lamps();
        if (!lamps) return out;
        for (std::size_t i = 0; i < lamps->heads.size(); ++i) {
            Light light;
            for (std::size_t k = 0; k < 3; ++k) light.v[k] = lamps->heads[i][k];
            const float size = i < lamps->head_sizes.size() ? lamps->head_sizes[i] : 1.f;
            if (size != 1.f) { light.v[3] = size; light.n = 4; }
            out.push_back(light);
        }
        for (const auto& spot : lamps->spots) {
            Light light;
            for (std::size_t k = 0; k < 6; ++k) light.v[k] = spot[k];
            light.n = 6;
            if (spot[6] != 1.f) { light.v[6] = spot[6]; light.n = 7; }
            out.push_back(light);
        }
        return out;
    }
    void load_lamps(const std::string& district) {
        const auto primary = lamp_file(district);
        const auto recovery = lamp_recovery_file(district);
        const auto read_saved = [](const fs::path& path) -> std::optional<std::string> {
            std::error_code ec;
            if (!io::is_regular_file(path, ec) || io::file_size(path, ec) > (4u << 20)) return std::nullopt;
            io::ifstream file(path, std::ios::binary);
            if (!file) return std::nullopt;
            return std::string(std::istreambuf_iterator<char>(file), {});
        };
        std::optional<std::string> text;
        if (const auto queued = pending_lamp_saves_.find(district); queued != pending_lamp_saves_.end()) {
            text = queued->second;
        } else {
            std::error_code primary_error, recovery_error;
            const auto primary_time = io::last_write_time(primary, primary_error);
            const auto recovery_time = io::last_write_time(recovery, recovery_error);
            const bool recovery_is_newer = !recovery_error && (primary_error || recovery_time > primary_time);
            if (recovery_is_newer) text = read_saved(recovery);
            if (text) {
                pending_lamp_saves_.emplace(district, *text);
                say("loaded recovered lights for " + district);
            } else {
                text = read_saved(primary);
                if (!text) text = builtin_lamps(district);
            }
        }
        lamps_ = text ? parse_lamps(*text) : std::nullopt;
        show_lamps(lamps_);
        if (lamps_) say("street lamps for " + district + ": " + std::to_string(lamps_->size()) + " from the lamp list");
    }
    static void write_lamp_file(const fs::path& path, const std::string& text) {
        assets::write_file_atomic(path, {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
    }

    void flush_lamp_saves() {
        for (auto it = pending_lamp_saves_.begin(); it != pending_lamp_saves_.end();) {
            try {
                write_lamp_file(lamp_file(it->first), it->second);
            } catch (const std::exception&) {
                ++it;
                continue;
            }
            const auto recovery = lamp_recovery_file(it->first);
            std::error_code ec;
            if (io::is_regular_file(recovery, ec)) io::remove(recovery, ec);
            it = pending_lamp_saves_.erase(it);
        }
    }

    void save_lamps() {
        if (!district_ || district_->empty()) return;
        const std::string& district = *district_;
        std::string out;
        if (lamps_) {
            out = "# Street lamp lights for " + district + " (Graphics Overhaul Lamp Editor): x y z per line\n";
            for (const auto& p : *lamps_) {
                const int fields = p.spot() ? 6 : 3;
                for (int i = 0; i < fields; ++i) {
                    if (i) out += ' ';
                    out += number_text(p.v[static_cast<std::size_t>(i)]);
                }
                if (p.size() != 1.0) out += " " + number_text(p.size());
                if (p.styled()) {
                    out += " | " + number_text(p.hue) + " " + number_text(p.saturation) + " " + number_text(p.value) +
                           " " + number_text(p.intensity) + " " + number_text(p.cone) + " " +
                           std::to_string(static_cast<int>(p.form)) + " " + number_text(p.range);
                }
                out += '\n';
            }
        } else out = "auto\n";
        pending_lamp_saves_.insert_or_assign(district, std::move(out));
        flush_lamp_saves();
        if (const auto queued = pending_lamp_saves_.find(district); queued != pending_lamp_saves_.end()) {
            try {
                write_lamp_file(lamp_recovery_file(district), queued->second);
                say("district lights saved to the recovery file for " + district);
            } catch (const std::exception& error) {
                say(std::string("district lights are waiting for a disk write: ") + error.what());
            }
        }
        show_lamps(lamps_);
    }
    Lights& edit_lights() {
        if (!lamps_) lamps_ = active_lamps(true);
        return *lamps_;
    }

    Light* selected_light() {
        return selected_ && lamps_ && *selected_ < lamps_->size() ? &(*lamps_)[*selected_] : nullptr;
    }


    static Vec3 position(const Light& light) {
        return {static_cast<float>(light.v[0]), static_cast<float>(light.v[1]), static_cast<float>(light.v[2])};
    }

    static void set_position(Light& light, Vec3 pos) {
        light.v[0] = pos.x; light.v[1] = pos.y; light.v[2] = pos.z;
    }

    static Vec3 direction(const Light& light) {
        return {static_cast<float>(light.v[3]), static_cast<float>(light.v[4]), static_cast<float>(light.v[5])};
    }

    static void set_direction(Light& light, Vec3 dir) {
        const float length = render::length(dir);
        if (length < 1e-4f) return;
        dir = dir * (1.f / length);
        light.v[3] = dir.x; light.v[4] = dir.y; light.v[5] = dir.z;
    }

    static std::size_t fixture_index(const Light& light) {
        if (!light.spot()) return 0;
        return static_cast<std::size_t>(light.form) + 1;
    }

    std::optional<View> editor_view() const {
        const auto ray = game->host.camera_view ? game->host.camera_view() : std::nullopt;
        if (!ray) return std::nullopt;
        const auto [x, y, z, dx, dy, dz] = *ray;
        const auto forward = render::normalize({dx, dy, dz});
        if (const auto lens = game->host.camera_lens ? game->host.camera_lens() : std::nullopt; lens) {
            const auto [rx, ry, rz, ux, uy, uz, tan_half_fov] = *lens;
            return View{{x, y, z}, forward, {rx, ry, rz}, {ux, uy, uz}, tan_half_fov / 360.f};
        }
        const auto basis = std::abs(forward.y) < .98f ? Vec3{0, 1, 0} : Vec3{0, 0, 1};
        const auto right = render::normalize(render::cross(forward, basis));
        return View{{x, y, z}, forward, right, render::cross(right, forward), .57735f / 360.f};
    }

    Vec3 pointer_ray(const View& view, bool use_pointer) const {
        const auto& pointer = game->pad.pointer;
        if (!use_pointer || !pointer) return view.forward;
        return render::normalize(view.forward + view.right * (((*pointer)[0] - game->pad.view_width / 2) * view.units_per_pixel)
                                 + view.up * ((360.f - (*pointer)[1]) * view.units_per_pixel));
    }

    PlacementTarget placement_target(const View& view, Vec3 dir) const {
        if (game->host.raycast) {
            const auto ray = game->host.raycast({view.origin.x, view.origin.y, view.origin.z}, {dir.x, dir.y, dir.z}, 150.f);
            if (ray) {
                const Vec3 at{(*ray)[0], (*ray)[1], (*ray)[2]};
                const auto normal = render::normalize({(*ray)[3], (*ray)[4], (*ray)[5]});
                if (render::length(normal) > .5f)
                    return {at, render::dot(dir, normal) > 0.f ? normal * -1.f : normal};
                return {at - dir * .25f, std::nullopt};
            }
        }
        return {view.origin + dir * 6.f, std::nullopt};
    }

    static Vec3 initial_aim(const View& view, const PlacementTarget& target, Form form) {
        if (form != Form::tube) return target.normal.value_or(view.forward);
        if (!target.normal) return view.right;
        const auto normal = *target.normal;
        const auto along = view.right - normal * render::dot(view.right, normal);
        return render::length(along) > .01f ? along : render::cross(normal, view.up);
    }

    std::optional<std::array<float, 2>> project(const View& view, Vec3 at) const {
        const auto offset = at - view.origin;
        const float depth = render::dot(view.forward, offset);
        if (depth < .15f) return std::nullopt;
        const float px = depth * view.units_per_pixel;
        return std::array<float, 2>{game->pad.view_width / 2 + render::dot(view.right, offset) / px,
                                    360.f - render::dot(view.up, offset) / px};
    }

    std::optional<std::size_t> pick_light(const View& view, bool use_pointer) {
        const auto dir = pointer_ray(view, use_pointer);
        const auto& lights = lamps_ ? *lamps_ : edit_lights();
        float best = .028f * .028f;
        std::optional<std::size_t> index;
        for (std::size_t i = 0; i < lights.size(); ++i) {
            const auto offset = position(lights[i]) - view.origin;
            const float depth = render::dot(dir, offset);
            if (depth < .3f || depth > 150.f) continue;
            const float angle = render::dot(offset, offset) / (depth * depth) - 1.f;
            if (angle < best) { best = angle; index = i; }
        }
        return index;
    }

    void select_aimed(const View& view, bool use_pointer) {
        if (const auto picked = pick_light(view, use_pointer)) selected_ = picked;
    }

    void set_editor(bool enabled, bool glow = false) {
        if (enabled == cfg_.lamp_editor && (!enabled || glow == painting_glow_)) return;
        const bool switching = enabled && cfg_.lamp_editor;
        if (painting_glow_) glow_painter_.close_session();
        if (switching) {
            if (colour_before_) {
                if (auto* light = selected_light()) *light = *colour_before_;
                colour_before_.reset();
            }
            grab_.reset();
            show_lamps(lamps_);
        }
        painting_glow_ = enabled && glow;
        cfg_.lamp_editor = enabled;
        editor_was_on_ = false;
        editor_page_ = EditorPage::world;
        pointer_ui_ = false;
        if (enabled) {
            if (!switching) owns_camera_ = !assets::debug_camera_active();
            assets::request_debug_camera_state(true);
        } else {
            if (colour_before_) {
                if (auto* light = selected_light()) *light = *colour_before_;
                colour_before_.reset();
            }
            grab_.reset();
            lamp_colour_ = false;
            if (owns_camera_) assets::request_debug_camera_state(false);
            owns_camera_ = false;
            selected_.reset();
            render::set_host_lamp_cursor(std::nullopt);
            show_lamps(lamps_);
            assets::set_lamp_editor_panel({});
        }
        apply();
    }

    static Light make_fixture(const Fixture& fixture, Vec3 at, Vec3 forward) {
        Light light;
        light.authored = true;
        light.n = fixture.directional ? 6 : 3;
        set_position(light, at);
        if (fixture.directional) set_direction(light, forward);
        light.form = fixture.form;
        light.range = fixture.range;
        light.intensity = fixture.intensity;
        light.cone = fixture.cone;
        light.set_size(fixture.size);
        return light;
    }

    void start_grab(Operation op, const View& view, bool direct_drag = false) {
        const auto* selected = selected_light();
        if (op != Operation::add && (!selected || (op == Operation::aim && !selected->spot()))) return;
        Light light;
        if (op == Operation::add) {
            const auto target = placement_target(view, view.forward);
            const auto& fixture = kFixtures[fixture_];
            light = make_fixture(fixture, target.placement(), initial_aim(view, target, fixture.form));
        } else {
            light = *selected;
        }
        light.authored = true;
        grab_ = Grab{op, light, position(light), direct_drag ? game->pad.pointer : std::nullopt, direct_drag};
        editor_page_ = EditorPage::world;
    }

    void preview_grab() {
        if (!grab_) return;
        const auto& held = *grab_;
        if (held.op == Operation::duplicate && render::length(position(held.light) - held.start) < .015f) {
            show_lamps(lamps_);
            return;
        }
        Lights lights = edit_lights();
        if (held.op == Operation::add || held.op == Operation::duplicate) lights.push_back(held.light);
        else lights[*selected_] = held.light;
        show_lamps(lights);
    }

    void cancel_grab() {
        grab_.reset();
        show_lamps(lamps_);
    }

    void confirm_grab() {
        if (!grab_) return;
        if (grab_->op == Operation::duplicate) {
            auto& held = *grab_;
            edit_lights().push_back(held.light);
            held.start = position(held.light); // the saved copy lights this spot until the preview moves
            held.direct_drag = false;
            held.pointer.reset();
            held.previewed = true;
            say("light duplicated and placed");
            save_lamps();
            return;
        }
        const auto held = *grab_;
        const bool moved = render::length(position(held.light) - held.start) >= .015f;
        grab_.reset();
        if (!moved && held.op == Operation::move) {
            show_lamps(lamps_);
            if (held.direct_drag) editor_page_ = EditorPage::light;
            return;
        }
        auto& lights = edit_lights();
        if (held.op == Operation::add) {
            lights.push_back(held.light);
            selected_ = lights.size() - 1;
        } else {
            lights[*selected_] = held.light;
        }
        save_lamps();
    }

    void update_grab(const View& view) {
        auto& grab = *grab_;
        const auto& pad = game->pad;
        const auto current = position(grab.light);
        const auto old_direction = direction(grab.light);
        const bool use_pointer = pad.pointer && pad.pointer_down && !pointer_ui_;
        if (grab.op == Operation::aim) {
            const auto target = placement_target(view, pointer_ray(view, use_pointer));
            grab.aim_target = target.point;
            set_direction(grab.light, target.point - current);
        } else if (grab.direct_drag) {
            if (use_pointer && grab.pointer) {
                const float scale = std::max(.5f, render::dot(view.forward, current - view.origin)) * view.units_per_pixel;
                set_position(grab.light, current + view.right * (((*pad.pointer)[0] - (*grab.pointer)[0]) * scale)
                                                 + view.up * (((*grab.pointer)[1] - (*pad.pointer)[1]) * scale));
            }
        } else {
            const auto target = placement_target(view, view.forward);
            set_position(grab.light, target.placement());
            if (grab.op == Operation::add && grab.light.spot())
                set_direction(grab.light, initial_aim(view, target, grab.light.form));
        }
        grab.pointer = use_pointer ? pad.pointer : std::nullopt;
        const bool changed = render::length(position(grab.light) - current) > 1e-5f ||
                             render::length(direction(grab.light) - old_direction) > 1e-5f;
        if (!grab.previewed || changed) { preview_grab(); grab.previewed = true; }
    }

    Light* colour_light() { return lamp_colour_ ? &lamp_swatch_ : selected_light(); }
    void colour_changed() {
        if (!lamp_colour_) { show_lamps(lamps_); return; }
        cfg_.lamp_hue = lamp_swatch_.hue; cfg_.lamp_saturation = lamp_swatch_.saturation; cfg_.lamp_value = lamp_swatch_.value;
        apply();
    }
    void open_lamp_colour() { // hold A on Lamp Temperature: the colour page for every lamp (the menu closes with the editor's camera)
        set_editor(true);
        lamp_colour_ = true;
        lamp_colour_a_held_ = true;
        lamp_swatch_.hue = static_cast<float>(cfg_.lamp_hue);
        lamp_swatch_.saturation = static_cast<float>(cfg_.lamp_hue < 0 ? .6 : cfg_.lamp_saturation);
        lamp_swatch_.value = static_cast<float>(cfg_.lamp_value);
        colour_before_ = lamp_swatch_;
        colour_row_ = 1;
        editor_page_ = EditorPage::colour;
    }

    void finish_colour(bool apply_changes) {
        auto* light = colour_light();
        if (light && colour_before_ && !apply_changes) *light = *colour_before_;
        colour_before_.reset();
        colour_input_ = ColourInput::none;
        if (lamp_colour_) {
            colour_changed();
            if (apply_changes) save();
            say(cfg_.lamp_hue < 0 ? "lamp colour: Kelvin" : "lamp colour: hue " + number_text(cfg_.lamp_hue) + " saturation " +
                number_text(cfg_.lamp_saturation) + " brightness " + number_text(cfg_.lamp_value));
            set_editor(false);
            return;
        }
        editor_page_ = EditorPage::light;
        if (apply_changes) save_lamps();
        else show_lamps(lamps_);
    }

    static constexpr assets::LampEditorRect kWheel{87.f, 136.f, 244.f, 244.f};
    static constexpr float kInspectorX = 40.f, kInspectorWidth = 340.f, kRowTop = 128.f, kRowStep = 39.f;
    static constexpr float kSlidersY = 400.f, kSliderStep = 40.f;
    static constexpr float kToolbarY = 651.f;
    static constexpr float kButtonWidth = 139.f, kButtonStep = 147.f;
    static assets::LampEditorRect row_rect(std::size_t row) {
        return {kInspectorX, kRowTop + kRowStep * static_cast<float>(row), kInspectorWidth, kRowStep - 4.f};
    }

    static assets::LampEditorRect slider_rect(std::size_t row) {
        return {kInspectorX, kSlidersY + kSliderStep * static_cast<float>(row), kInspectorWidth, kSliderStep - 5.f};
    }

    assets::LampEditorRect toolbar_rect(std::size_t slot) const {
        const float step = std::min(kButtonStep, (game->pad.view_width - 44.f) / static_cast<float>(toolbar_size()));
        return {26.f + step * static_cast<float>(slot), kToolbarY, step - (kButtonStep - kButtonWidth), 42.f};
    }

    bool over(assets::LampEditorRect rect) const {
        const auto& pointer = game->pad.pointer;
        return pointer && rect.contains((*pointer)[0], (*pointer)[1]);
    }

    static float slider_value(float x, assets::LampEditorRect rect) {
        return std::clamp((x - rect.x - 12.f) / (rect.width - 24.f), 0.f, 1.f);
    }

    void colour_controls(bool clicked, int horizontal, int vertical, float dt) {
        auto& light = *colour_light();
        const auto& pad = game->pad;
        const std::array<float, 3> before{light.hue, light.saturation, light.value};
        colour_row_ = static_cast<std::size_t>((static_cast<int>(colour_row_) + vertical + 3) % 3);
        if (!pad.pointer_down) colour_input_ = ColourInput::none;
        if (clicked) {
            if (over(kWheel)) colour_input_ = ColourInput::wheel;
            for (std::size_t i = 0; i < 3; ++i) if (over(slider_rect(i))) {
                colour_row_ = i;
                colour_input_ = static_cast<ColourInput>(static_cast<int>(ColourInput::hue) + static_cast<int>(i));
            }
            for (std::size_t i = 0; i < kSwatches.size(); ++i) if (over({40.f + static_cast<float>(i) * 49.f, 535.f, 41.f, 33.f})) {
                light.hue = kSwatches[i][0];
                light.saturation = kSwatches[i][1];
                light.value = 1.f;
            }
        }
        if (pad.pointer && colour_input_ != ColourInput::none) {
            const auto [px, py] = *pad.pointer;
            light.hue = std::max(light.hue, 0.f);
            if (colour_input_ == ColourInput::wheel) {
                const float x = (px - kWheel.x - kWheel.width / 2) / (kWheel.width / 2);
                const float y = (kWheel.y + kWheel.height / 2 - py) / (kWheel.height / 2);
                light.saturation = std::min(1.f, std::hypot(x, y));
                if (light.saturation > .02f) {
                    const float angle = std::atan2(y, x) / 6.2831853f;
                    light.hue = angle - std::floor(angle);
                }
            } else {
                const float amount = slider_value(px, slider_rect(colour_row_));
                if (colour_row_ == 0) light.hue = std::min(.9999f, amount);
                if (colour_row_ == 1) light.saturation = amount;
                if (colour_row_ == 2) light.value = amount;
            }
        }
        const auto fine = [](float v) { return std::copysign(std::max(0.f, std::abs(v) - .24f) / .76f, v); };
        const float step = static_cast<float>(horizontal) / (colour_row_ == 0 ? 72.f : 40.f) + fine(pad.look_x) * dt * .42f;
        if (step != 0.f) {
            light.hue = std::max(0.f, light.hue);
            if (colour_row_ == 0) { light.hue += step; light.hue -= std::floor(light.hue); }
            if (colour_row_ == 1) light.saturation = std::clamp(light.saturation + step, 0.f, 1.f);
            if (colour_row_ == 2) light.value = std::clamp(light.value + step, 0.f, 1.f);
        }
        if (before != std::array{light.hue, light.saturation, light.value}) colour_changed();
    }


    void remove_light(std::size_t index) {
        auto& lights = edit_lights();
        if (index >= lights.size()) return;
        lights.erase(lights.begin() + static_cast<std::ptrdiff_t>(index));
        selected_.reset();
        editor_page_ = EditorPage::world;
        save_lamps();
    }

    std::array<Action, 7> toolbar_actions() const {
        if (grab_) return {Action::place, Action::cancel, Action::cancel, Action::cancel, Action::cancel};
        if (editor_page_ == EditorPage::library) return {Action::place, Action::cancel, Action::cancel, Action::cancel, Action::cancel};
        if (editor_page_ == EditorPage::colour) return {Action::apply_colour, Action::inherit, Action::cancel, Action::cancel, Action::cancel};
        if (editor_page_ == EditorPage::light) return {Action::library, Action::cancel, Action::cancel, Action::cancel, Action::cancel};
        return {Action::place, Action::library, Action::inspect, Action::grab, Action::duplicate, Action::remove_nearest, Action::cancel};
    }

    std::size_t toolbar_size() const {
        if (grab_ || editor_page_ == EditorPage::library || editor_page_ == EditorPage::light) return 2;
        if (editor_page_ == EditorPage::colour) return 3;
        return 7;
    }

    void action(Action input, const View& view) {
        switch (input) {
        case Action::inspect:
            select_aimed(view, false);
            editor_page_ = selected_light() ? EditorPage::light : EditorPage::library;
            property_ = Property::colour;
            break;
        case Action::library: editor_page_ = EditorPage::library; break;
        case Action::grab:
        case Action::duplicate:
            if (editor_page_ == EditorPage::world) select_aimed(view, false);
            start_grab(input == Action::grab ? Operation::move : Operation::duplicate, view);
            break;
        case Action::cancel:
            if (grab_) cancel_grab();
            else if (editor_page_ == EditorPage::colour) finish_colour(false);
            else if (editor_page_ != EditorPage::world) editor_page_ = EditorPage::world;
            else set_editor(false);
            break;
        case Action::place:
            if (grab_) {
                if (!grab_->direct_drag) update_grab(view);
                confirm_grab();
            } else {
                const bool quick_place = editor_page_ == EditorPage::world;
                start_grab(Operation::add, view);
                if (quick_place) confirm_grab();
            }
            break;
        case Action::remove_nearest: {
            const auto& lights = edit_lights();
            const auto distance_sq = [&](const Light& light) {
                const auto offset = position(light) - view.origin;
                return render::dot(offset, offset);
            };
            const auto nearest = std::min_element(lights.begin(), lights.end(), [&](const Light& a, const Light& b) {
                return distance_sq(a) < distance_sq(b);
            });
            if (nearest != lights.end()) remove_light(static_cast<std::size_t>(nearest - lights.begin()));
            break;
        }
        case Action::apply_colour: finish_colour(true); break;
        case Action::inherit:
            if (auto* light = colour_light()) { light->hue = -1.f; colour_changed(); }
            break;
        }
    }

    static bool property_available(const Light& light, Property property) {
        if (property == Property::spread) return light.cone_adjustable();
        return property != Property::aim || light.spot();
    }

    void pick_property(Property field, const View& view) {
        auto* light = selected_light();
        if (!light || !property_available(*light, field)) return;
        switch (field) {
        case Property::colour:
            colour_before_ = *light;
            colour_row_ = 1;
            editor_page_ = EditorPage::colour;
            break;
        case Property::move: start_grab(Operation::move, view); break;
        case Property::aim: start_grab(Operation::aim, view); break;
        case Property::duplicate: start_grab(Operation::duplicate, view); break;
        case Property::remove: remove_light(*selected_); break;
        default: break;
        }
    }

    static float fixture_range(const Light& light) {
        return light.range > 0.f ? light.range : (light.spot() ? 70.f : 30.f) * static_cast<float>(light.size());
    }

    static constexpr std::array<float, 3> limits(Property property) {
        switch (property) {
        case Property::intensity: return {0.f, 8.f, .125f};
        case Property::range: return {1.f, 120.f, 1.f};
        case Property::size: return {.25f, 4.f, .125f};
        case Property::spread: return {5.f, 85.f, 2.f};
        default: return {0.f, 1.f, 1.f};
        }
    }

    static bool is_slider(Property field) { return field >= Property::intensity && field <= Property::spread; }

    static float property_value(const Light& light, Property property) {
        switch (property) {
        case Property::intensity: return light.intensity;
        case Property::range: return fixture_range(light);
        case Property::size: return static_cast<float>(light.size());
        case Property::spread: return light.cone;
        default: return 0.f;
        }
    }

    static void set_property(Light& light, Property property, float value) {
        const auto [low, high, step] = limits(property);
        value = std::clamp(value, low, high);
        light.authored = true;
        switch (property) {
        case Property::intensity: light.intensity = value; break;
        case Property::range: light.range = std::round(2.f * value) / 2.f; break;
        case Property::size: light.set_size(value); break;
        case Property::spread: light.cone = value; break;
        default: break;
        }
    }

    void light_controls(const View& view, bool clicked, int horizontal, int vertical) {
        auto* light = selected_light();
        if (!light) { editor_page_ = EditorPage::world; return; }
        constexpr int count = static_cast<int>(Property::count);
        if (vertical) do {
            property_ = static_cast<Property>((static_cast<int>(property_) + vertical + count) % count);
        } while (!property_available(*light, property_));
        if (clicked) for (int i = 0; i < count; ++i) {
            const auto field = static_cast<Property>(i);
            if (!over(row_rect(i)) || !property_available(*light, field)) continue;
            property_ = field;
            if (is_slider(field)) slider_input_ = field;
            else if (field == Property::light) horizontal = (*game->pad.pointer)[0] > kInspectorX + kInspectorWidth / 2 ? 1 : -1;
            else { pointer_ui_ = true; pick_property(field, view); return; }
            break;
        }
        if (horizontal && property_ == Property::light) {
            const auto total = static_cast<std::ptrdiff_t>(lamps_->size());
            selected_ = static_cast<std::size_t>((static_cast<std::ptrdiff_t>(*selected_) + horizontal + total) % total);
        } else if (horizontal && is_slider(property_) && property_available(*light, property_)) {
            set_property(*light, property_, property_value(*light, property_) + horizontal * limits(property_)[2]);
            save_lamps();
        }
        if (slider_input_ && game->pad.pointer && game->pad.pointer_down) {
            const auto [low, high, step] = limits(*slider_input_);
            const float value = low + (high - low) * slider_value((*game->pad.pointer)[0], row_rect(static_cast<std::size_t>(*slider_input_)));
            const float quantized = std::round(value / step) * step;
            if (property_value(*light, *slider_input_) != quantized) {
                set_property(*light, *slider_input_, quantized);
                show_lamps(lamps_);
            }
        }
        if (game->pressed(kA)) pick_property(property_, view);
    }

    void update_editor_panel(const View& view) {
        assets::LampEditorPanel panel;
        panel.pointer = game->pad.pointer.has_value() && pointer_mode_;
        panel.modal = editor_page_ != EditorPage::world;
        panel.grabbing = grab_.has_value();
        const auto push = [&](assets::LampEditorRect rect, Kind kind, std::string label, std::string value = {},
                              bool highlighted = false, bool enabled = true, float fraction = 0.f, std::string glyph = {}) {
            const bool hover = panel.pointer && enabled && over(rect);
            panel.widgets.push_back({rect, kind, std::move(label), std::move(value), std::move(glyph), {},
                                     fraction, highlighted || hover, enabled});
        };
        const auto button = [&](std::size_t slot, const char* label, const char* glyph) {
            push(toolbar_rect(slot), Kind::button, label, {}, false, true, 0.f, glyph);
        };
        auto* light = selected_light();
        if (grab_) {
            constexpr const char* titles[] = {"Place light", "Move light", "Paste light", "Aim light"};
            panel.title = titles[static_cast<std::size_t>(grab_->op)];
            if (grab_->op == Operation::duplicate) {
                panel.detail = grab_->release_ends_copy ? "Aim and press A to paste   /   Release LB to finish" :
                                                         "Aim and press A to paste again";
                button(0, "Paste", "A"); button(1, "Done", "B");
            } else {
                panel.detail = grab_->op == Operation::aim ? "Aim the camera at the beam target" :
                               grab_->direct_drag ? "Drag to move the light" : "Aim the camera where the light should go";
                button(0, grab_->op == Operation::aim ? "Set aim" : "Place", "A"); button(1, "Cancel", "B");
            }
            panel.marker = project(view, position(grab_->light));
            if (grab_->aim_target) panel.aim_marker = project(view, *grab_->aim_target);
        } else if (editor_page_ == EditorPage::library) {
            panel.title = "Add light";
            panel.detail = "Choose a fixture";
            for (std::size_t i = 0; i < std::size(kFixtures); ++i)
                push({40.f, 132.f + static_cast<float>(i) * 62.f, 340.f, 54.f}, Kind::row, kFixtures[i].name, kFixtures[i].description, i == fixture_);
            button(0, "Pick up", "A"); button(1, "Back", "B");
        } else if (editor_page_ == EditorPage::light && light) {
            panel.title = kFixtures[fixture_index(*light)].name;
            panel.detail = "Fixture " + std::to_string(*selected_ + 1) + " of " + std::to_string(lamps_->size());
            constexpr const char* labels[] = {"Browse lights", "Colour", "Intensity", "Reach", "Size", "Spread", "Move", "Aim", "Duplicate", "Delete"};
            for (std::size_t i = 0; i < std::size(labels); ++i) {
                const auto field = static_cast<Property>(i);
                std::string value;
                float fraction = 0.f;
                if (is_slider(field)) {
                    const auto [low, high, step] = limits(field);
                    const float actual = property_value(*light, field);
                    value = field == Property::spread ? number_text(std::round(actual)) + " deg" :
                            field == Property::range ? number_text(actual) + " m" : number_text(std::round(actual*100.f)/100.f);
                    fraction = std::clamp((actual - low) / (high - low), 0.f, 1.f);
                }
                if (field == Property::light) value = "<    >";
                if (field == Property::colour) value = light->hue < 0.f ? "Lamp temperature" : "Custom";
                push(row_rect(i), is_slider(field) ? Kind::slider : Kind::row, labels[i], std::move(value),
                     field == property_, property_available(*light, field), fraction);
            }
            button(0, "Add light", "RB"); button(1, "Back", "B");
        } else if (editor_page_ == EditorPage::colour && colour_light()) {
            light = colour_light();
            panel.title = lamp_colour_ ? "Lamp colour" : "Light colour";
            panel.detail = light->hue < 0.f ? (lamp_colour_ ? "Using Kelvin" : "Using lamp temperature") : "Live preview";
            panel.colour_wheel = true;
            panel.hue = std::max(light->hue, 0.f);
            panel.saturation = light->saturation;
            panel.value = light->value;
            push(kWheel, Kind::wheel, {});
            const std::array values{panel.hue, panel.saturation, panel.value};
            constexpr const char* labels[] = {"Hue", "Saturation", "Brightness"};
            for (std::size_t i = 0; i < 3; ++i)
                push(slider_rect(i), Kind::slider, labels[i], std::to_string(static_cast<int>(std::round(values[i] * (i == 0 ? 360.f : 100.f))))
                    + (i == 0 ? " deg" : "%"), i == colour_row_, true, values[i]);
            for (std::size_t i = 0; i < kSwatches.size(); ++i) {
                push({40.f + static_cast<float>(i) * 49.f, 535.f, 41.f, 33.f}, Kind::swatch, {});
                panel.widgets.back().colour = assets::lamp_editor_rgb(kSwatches[i][0], kSwatches[i][1], 1.f);
            }
            button(0, "Apply", "A"); button(1, "Use Kelvin", "X"); button(2, "Cancel", "B");
        } else {
            panel.title = "Lamp Editor";
            panel.detail = std::string("Placing: ") + kFixtures[fixture_].name;
            if (light) panel.marker = project(view, position(*light));
            button(0, "Place light", "A"); button(1, "Fixtures", "RB");
            button(2, "Edit light", "Y"); button(3, "Move", "X");
            button(4, "Hold to copy", "L_Bumper");
            button(5, "Delete nearest", "R3_Click");
            button(6, "Exit", "B");
        }
        if (district_ && pending_lamp_saves_.contains(*district_)) panel.detail += "  /  Retrying light save";
        assets::set_lamp_editor_panel(std::move(panel));
    }

    void editor_frame(float dt) {
        if (!assets::debug_camera_active()) {
            if (editor_was_on_) set_editor(false);
            return;
        }
        editor_was_on_ = true;
        if (painting_glow_) {
            GlowPainterInput in;
            in.repick = game->pressed(kY); in.erase = game->pressed(kX); in.close = game->pressed(kB);
            in.paint = game->down(kA); in.paint_pressed = game->pressed(kA);
            in.undo = game->pressed(kBack); in.smaller = game->pressed(kLeftBumper); in.bigger = game->pressed(kRightBumper);
            in.light = game->pressed(kLeftStick); in.clear = game->pressed(kRightStick);
            const auto& p = game->pad;
            in.sticks = std::abs(p.look_x) > .24f || std::abs(p.look_y) > .24f || std::abs(p.move_x) > .24f || std::abs(p.move_y) > .24f ||
                        p.right_trigger > 40;
            in.dt = dt;
            if (!glow_painter_.tick(game->pad,game->host,in)) set_editor(false);
            refresh_painted_lamps();
            return;
        }
        const auto view = editor_view();
        if (!view) return;
        const auto& pad = game->pad;
        const bool clicked = pad.pointer && pad.pointer_down && !game->previous_pad.pointer_down;
        const bool released = !pad.pointer_down && game->previous_pad.pointer_down;
        if (pad.pointer != game->previous_pad.pointer || clicked) pointer_mode_ = pad.pointer.has_value();
        if (pad.buttons || std::abs(pad.look_x) > .24f || std::abs(pad.move_x) > .24f) pointer_mode_ = false;
        if (released) {
            pointer_ui_ = false;
            if (slider_input_) { slider_input_.reset(); save_lamps(); }
        }
        const int horizontal = static_cast<int>(game->pressed(kRight)) - static_cast<int>(game->pressed(kLeft));
        const int vertical = static_cast<int>(game->pressed(kDown)) - static_cast<int>(game->pressed(kUp));
        const auto dispatch = [&](Action input) { action(input, *view); };
        bool handled = grab_ && grab_->release_ends_copy && !game->down(kLeftBumper);
        if (handled) cancel_grab();
        if (!handled && clicked) for (std::size_t i = 0; i < toolbar_size(); ++i) if (over(toolbar_rect(i))) {
            pointer_ui_ = true;
            dispatch(toolbar_actions()[i]);
            handled = true;
            break;
        }
        if (!handled && game->pressed(kB)) { dispatch(Action::cancel); handled = true; }
        if (!cfg_.lamp_editor) return;
        if (!handled && !grab_ && (editor_page_ == EditorPage::world || editor_page_ == EditorPage::light) &&
            game->pressed(kLeftBumper)) {
            dispatch(Action::duplicate);
            if (grab_) grab_->release_ends_copy = true;
            else handled = true;
        }
        if (!handled && grab_) {
            if (clicked && grab_->op != Operation::aim) grab_->direct_drag = true;
            if (game->pressed(kA) || (released && grab_->direct_drag)) dispatch(Action::place);
            else update_grab(*view);
            handled = true;
        }
        if (!handled && (editor_page_ == EditorPage::world || editor_page_ == EditorPage::light) &&
            game->pressed(kRightBumper)) {
            dispatch(Action::library);
            handled = true;
        }
        if (!handled) {
            switch (editor_page_) {
            case EditorPage::world:
                if (game->pressed(kA) && !game->down(kLeftBumper)) dispatch(Action::place);
                else if (game->pressed(kX)) dispatch(Action::grab);
                else if (game->pressed(kY)) dispatch(Action::inspect);
                else if (game->pressed(kRightStick)) dispatch(Action::remove_nearest);
                else if (clicked) {
                    if (const auto picked = pick_light(*view, true)) {
                        selected_ = picked;
                        start_grab(Operation::move, *view, true);
                    }
                }
                break;
            case EditorPage::library: {
                constexpr int count = static_cast<int>(std::size(kFixtures));
                fixture_ = static_cast<std::size_t>((static_cast<int>(fixture_) + vertical + count) % count);
                if (game->pressed(kA)) dispatch(Action::place);
                else if (clicked) for (std::size_t i = 0; i < std::size(kFixtures); ++i)
                    if (over({40.f, 132.f + static_cast<float>(i) * 62.f, 340.f, 54.f})) {
                        fixture_ = i;
                        pointer_ui_ = true;
                        dispatch(Action::place);
                        break;
                    }
                break;
            }
            case EditorPage::light:
                light_controls(*view, clicked, horizontal, vertical);
                break;
            case EditorPage::colour:
                if (lamp_colour_a_held_ && !game->down(kA) && (game->previous_pad.buttons & kA)) lamp_colour_a_held_ = false; // let go
                if (game->pressed(kA) && !lamp_colour_a_held_) dispatch(Action::apply_colour);
                else if (game->pressed(kX)) dispatch(Action::inherit);
                else colour_controls(clicked, horizontal, vertical, dt);
                break;
            }
        }
        if (cfg_.lamp_editor) update_editor_panel(*view); // (the lamp colour's Apply closes the editor)
    }


    assets::HostSettingRow toggle(std::string title, bool Settings::*field) {
        return toggle_row(std::move(title), [this, field] { return cfg_.*field; }, [this, field](bool on) { cfg_.*field = on; save(); apply(); });
    }
    template <std::size_t N>
    assets::HostSettingRow mode_row(std::string title, std::string Settings::*field, const char* const (&modes)[N], std::vector<std::string> names) {
        const char* const* list = modes;
        return selector_row(std::move(title), [names] { return names; },
                            [this, field, list] { for (std::size_t i = 0; i < N; ++i) if (cfg_.*field == list[i]) return static_cast<int>(i) + 1; return 1; },
                            [this, field, list](int i) { if (i >= 1 && i <= static_cast<int>(N)) { cfg_.*field = list[i - 1]; save(); apply(); } });
    }

    static int load_temperature(double value) {
        if (!std::isfinite(value) || value <= 0.0) return 0;
        const int kelvin = static_cast<int>(std::lround(std::clamp(
            value, static_cast<double>(assets::kMinLightTemperature), static_cast<double>(assets::kMaxLightTemperature))));
        return ((kelvin + kTemperatureStep / 2) / kTemperatureStep) * kTemperatureStep;
    }

    assets::HostSettingRow temperature_row(std::string title, int Settings::*field) {
        std::vector<std::string> values{"Default"};
        for (int kelvin = assets::kMinLightTemperature; kelvin <= assets::kMaxLightTemperature; kelvin += kTemperatureStep)
            values.push_back(std::to_string(kelvin) + " K");
        return selector_row(std::move(title), [values = std::move(values)] { return values; },
            [this, field] {
                const int kelvin = cfg_.*field;
                return kelvin == 0 ? 1 : 2 + (kelvin - assets::kMinLightTemperature) / kTemperatureStep;
            },
            [this, field](int i) {
                cfg_.*field = i == 1 ? 0 : assets::kMinLightTemperature + (i - 2) * kTemperatureStep;
                save();
                apply();
            });
    }

    // Lamp Temperature: the Kelvin steps as Sun Temperature's; holding A opens the colour picker (open_lamp_colour), its colour shown
    // as "Custom Colour" until a left / right step goes back to the Kelvin.
    assets::HostSettingRow lamp_temperature_row() {
        auto row = temperature_row("Lamp Temperature", &Settings::lamp_kelvin);
        row.text = [this, text = row.text] { return cfg_.lamp_hue >= 0 ? std::string("Custom Colour") : text(); };
        row.change = [this, change = row.change](int direction) { cfg_.lamp_hue = -1; change(direction); };
        row.held = [this] { open_lamp_colour(); };
        return row;
    }

public:
    void start() override {
        cfg_ = {};
        read_appearance(storage);
        // Control Settings > Debug Camera was this mod's until 2026-12-03 (user: "make it so you don't need the graphics mod on when
        // you want to debug cam"); it is the game's own now (main.cpp, config.ini [dev] debug_camera). An On saved here goes over once.
        if (const bool was_on = storage.flag("debug_camera", false); storage.values.erase("debug_camera")) {
            if (was_on) assets::carry_debug_camera_setting();
            storage.save();
        }
        cfg_.detail = storage.flag("surface_detail", true);
        cfg_.occlusion = storage.flag("ambient_occlusion", true);
        cfg_.dof = storage.flag("dof", false);
        cfg_.dof_focus = std::clamp(static_cast<int>(std::lround(storage.number("dof_focus", 0))), 0, 1);
        cfg_.dof_distance = std::clamp(storage.number("dof_distance", 10), 1.0, 200.0);
        cfg_.dof_strength = std::clamp(storage.number("dof_strength", 4), 1.0, 10.0);
        cfg_.dof_range = std::clamp(storage.number("dof_range", 4), 0.0, 50.0);
        cfg_.dof_near = storage.flag("dof_near", false);
        read_presets();
        render::set_automatic_sign_glow_enabled(true);
        apply();

        std::vector<std::string> rotations;
        for (int i = 0; i < 24; ++i) rotations.push_back(std::to_string(i * 15) + "\xC2\xB0"); // "0°", "15°", ...
        screens.push_back(screen("renderer", "Graphics Overhaul", {
            // user 2026-12-21: "put presets at the top", "clean up the menus a little re arrange things and make sure the tabs dont get
            // too bloated": Presets first, the old Lighting & Shadows split into Sun & Shadows and Street Lamps, Sky & Fog into Sky and
            // Fog, the rays page (its own since 2026-12-14) renamed Light Rays, Live Reflections only under Enhancements.
            submenu_row("Presets", "presets"),
            submenu_row("Sun & Shadows", "lighting"),
            submenu_row("Light Rays", "rays"),
            submenu_row("Street Lamps", "lamps"),
            submenu_row("Sky", "sky"),
            submenu_row("Fog", "fog"),
            submenu_row("Water", "water"),
            submenu_row("Depth of Field", "dof"),
            submenu_row("Enhancements", "enhancements"),
            submenu_row("Editing Tools", "tools"),
        }));
        screens.push_back(screen("lighting", "Sun & Shadows", {
            toggle("Dynamic Lighting", &Settings::lighting),
            toggle("Dynamic Shadows", &Settings::shadows),
            temperature_row("Sun Temperature", &Settings::sun_kelvin),
        }));
        screens.push_back(screen("lamps", "Street Lamps", {
            mode_row("Street Lamps", &Settings::lamps, kLampModes, {"Auto", "On", "Off"}),
            slider_row("Lamp Brightness", 0, 10, 1, [this] { return cfg_.lamp_level; }, [this](double n) { cfg_.lamp_level = n; save(); apply(); }),
            lamp_temperature_row(),
            slider_row("Light Bloom", 0, 10, 1, [this] { return cfg_.bloom; }, [this](double n) { cfg_.bloom = n; save(); apply(); }),
        }));
        screens.push_back(screen("sky", "Sky", {
            selector_row("Sky", // "Retail" then each installed sky
                         [this] { std::vector<std::string> values{"Retail"}; for (const auto& file : sky_files()) values.push_back(label(file)); return values; },
                         [this] { const auto files = sky_files(); for (std::size_t i = 0; i < files.size(); ++i) if (files[i] == cfg_.sky) return static_cast<int>(i) + 2; return 1; },
                         [this](int i) { const auto files = sky_files(); cfg_.sky = i >= 2 && i - 2 < static_cast<int>(files.size()) ? files[static_cast<std::size_t>(i - 2)] : std::string(); save(); apply(); }),
            toggle("Sky Lighting", &Settings::sky_lighting),
            selector_row("Sky Rotation", [rotations] { return rotations; },
                         [this] { return static_cast<int>(std::floor(cfg_.rotation / 15.0)) % 24 + 1; },
                         [this](int i) { cfg_.rotation = (i - 1) * 15; save(); apply(); }),
            slider_row("Sky Brightness", -8, 2, 1, [this] { return cfg_.brightness; }, // 0 (automatic) at 80 %: above it was blinding
                       [this](double n) { cfg_.brightness = n; save(); apply(); }),
        }));
        screens.push_back(screen("fog", "Fog", {
            mode_row("Fog", &Settings::fog, kFogModes, {"Off", "Light", "Medium", "Heavy"}),
            fog_style_row(),
            slider_row("Fog Density", 25, 300, 25, [this] { return cfg_.fog_density; }, [this](double n) { cfg_.fog_density = n; save(); apply(); }),
            selector_row("Fog Start", [] { std::vector<std::string> v; for (int m : kFogStarts) v.push_back(std::to_string(m) + " m"); return v; },
                         [this] { int best = 0; for (int i = 0; i < static_cast<int>(std::size(kFogStarts)); ++i)
                                      if (std::abs(kFogStarts[i] - cfg_.fog_start) < std::abs(kFogStarts[best] - cfg_.fog_start)) best = i;
                                  return best + 1; },
                         [this](int i) { cfg_.fog_start = kFogStarts[std::clamp(i - 1, 0, static_cast<int>(std::size(kFogStarts)) - 1)]; save(); apply(); }),
            slider_row("Fog Brightness", 0, 200, 10, [this] { return cfg_.fog_brightness; }, [this](double n) { cfg_.fog_brightness = n; save(); apply(); }),
            selector_row("Fog Colour", [] { std::vector<std::string> v; for (const auto& t : render::host_fog_tints) v.push_back(t.name); return v; },
                         [this] { return cfg_.fog_tint + 1; },
                         [this](int i) { cfg_.fog_tint = std::clamp(i - 1, 0, render::host_fog_tint_count - 1); save(); apply(); }),
        }));
        // the light shafts (user 2026-12-14: "put them both into there own submenu called lighting"; Light Rays since 2026-12-21)
        screens.push_back(screen("rays", "Light Rays", {
            toggle("Sun Rays", &Settings::sun_rays),
            slider_row("Ray Strength", 1, 10, 1, [this] { return cfg_.sun_ray_strength; }, [this](double n) { cfg_.sun_ray_strength = n; save(); apply(); }),
            toggle("God Rays", &Settings::god_rays),
            slider_row("God Ray Strength", 1, 10, 1, [this] { return cfg_.god_ray_strength; }, [this](double n) { cfg_.god_ray_strength = n; save(); apply(); }),
        }));
        // Depth of Field (user 2026-12-11: "could u add dof settings"): off by default. Focus Skater follows the player (the replay camera
        // too); Focus Distance is used with Focus Distance chosen.
        screens.push_back(screen("dof", "Depth of Field", {
            toggle("Depth of Field", &Settings::dof),
            selector_row("Focus", [] { return std::vector<std::string>{"Skater", "Distance"}; }, [this] { return cfg_.dof_focus + 1; },
                         [this](int i) { cfg_.dof_focus = std::clamp(i - 1, 0, 1); save(); apply(); }),
            selector_row("Focus Distance", [] { std::vector<std::string> v; for (int m : kDofDistances) v.push_back(std::to_string(m) + " m"); return v; },
                         [this] { int best = 0; for (int i = 0; i < static_cast<int>(std::size(kDofDistances)); ++i)
                                      if (std::abs(kDofDistances[i] - cfg_.dof_distance) < std::abs(kDofDistances[best] - cfg_.dof_distance)) best = i;
                                  return best + 1; },
                         [this](int i) { cfg_.dof_distance = kDofDistances[std::clamp(i - 1, 0, static_cast<int>(std::size(kDofDistances)) - 1)]; save(); apply(); }),
            slider_row("Blur Strength", 1, 10, 1, [this] { return cfg_.dof_strength; }, [this](double n) { cfg_.dof_strength = n; save(); apply(); }),
            selector_row("Sharp Range", [] { std::vector<std::string> v; for (int m : kDofRanges) v.push_back(std::to_string(m) + " m"); return v; },
                         [this] { int best = 0; for (int i = 0; i < static_cast<int>(std::size(kDofRanges)); ++i)
                                      if (std::abs(kDofRanges[i] - cfg_.dof_range) < std::abs(kDofRanges[best] - cfg_.dof_range)) best = i;
                                  return best + 1; },
                         [this](int i) { cfg_.dof_range = kDofRanges[std::clamp(i - 1, 0, static_cast<int>(std::size(kDofRanges)) - 1)]; save(); apply(); }),
            toggle("Blur In Front", &Settings::dof_near),
        }));
        // Water (the sea's shader, research/WATER.md 7c): it draws with Live Reflections on (the same switch as in Enhancements).
        // Water Shader off (Water Quality Off): the game's own water, whatever the rest of the page and Live Reflections say.
        screens.push_back(screen("water", "Water", {
            toggle("Water Shader", &Settings::water_shader),
            water_quality_row(),
            toggle("Ocean", &Settings::water_ocean),
            selector_row("Reflection Detail", [] { return std::vector<std::string>{"Low", "Medium", "High", "Ultra"}; },
                         [this] { return cfg_.water_reflections + 1; },
                         [this](int i) { cfg_.water_reflections = std::clamp(i - 1, 0, 3); save(); apply(); }),
            toggle("Fine Waves", &Settings::water_fine),
            toggle("Shore Foam", &Settings::water_foam),
            toggle("Caustics", &Settings::water_caustics),
            toggle("Sun Glitter", &Settings::water_glitter),
            toggle("Whitecaps", &Settings::water_whitecaps),
            toggle("Crest Light", &Settings::water_crest),
        }));
        screens.push_back(screen("enhancements", "Enhancements", {
            toggle("Scene Refinements", &Settings::scene_refinements),
            toggle("Live Reflections", &Settings::reflections),
            mode_row("Foliage Season", &Settings::foliage_season, kSeasons,
                     {"Original", "Spring", "Summer", "Autumn", "Winter", "Cherry Blossom"}),
            toggle("Subsurface Skin", &Settings::skin),
            toggle("Neon Indicators", &Settings::neon),
            toggle("Surface Detail", &Settings::detail),       // custom maps (Skater XL): normal, mask and height maps
            toggle("Ambient Occlusion", &Settings::occlusion), // the Skater XL maps' own
        }));
        screens.push_back(screen("tools", "Editing Tools", {
            toggle_row("Lamp Editor", [this] { return cfg_.lamp_editor && !painting_glow_; }, [this](bool enabled) { set_editor(enabled); }),
            toggle_row("Glow Painter", [this] { return painting_glow_; }, [this](bool enabled) { set_editor(enabled,true); }),
        }));
        screens.push_back(preset_screen());
    }
    void stop() override {
        set_editor(false);
        flush_lamp_saves();
        glow_painter_.district({},{});
        render::set_automatic_sign_glow_enabled(false);
        render::set_host_lamp_override(nullptr);
        render::set_host_lamp_cursor(std::nullopt);
        render::set_host_studio_light(false);
        auto g = assets::host_graphics();
        const assets::HostGraphics retail;
        g.dynamic_lighting = retail.dynamic_lighting; g.dynamic_shadows = retail.dynamic_shadows; g.sky.clear();
        g.sky_lighting = retail.sky_lighting; g.sky_rotation = retail.sky_rotation; g.sky_brightness = retail.sky_brightness;
        g.street_lamps = retail.street_lamps; g.lamp_brightness = retail.lamp_brightness;
        g.sun_temperature_kelvin = retail.sun_temperature_kelvin; g.lamp_temperature_kelvin = retail.lamp_temperature_kelvin;
        g.lamp_hue = retail.lamp_hue;
        g.live_reflections = retail.live_reflections; g.subsurface_skin = retail.subsurface_skin; g.neon_indicators = retail.neon_indicators;
        g.surface_detail = retail.surface_detail; g.ambient_occlusion = retail.ambient_occlusion;
        g.fog = retail.fog; g.light_bloom = retail.light_bloom; g.fog_look = retail.fog_look; g.dof = retail.dof; g.sun_rays = retail.sun_rays; g.god_rays = retail.god_rays;
        g.weather_off = true; // ==== weather ==== the Weather mod draws nothing without the overhaul (none left drying or melting either)
        g.scene_refinements = retail.scene_refinements; g.foliage_season = retail.foliage_season;
        g.debug_camera = false;
        assets::set_host_graphics(g);
    }
    bool file_drop(const fs::path& path) override { // an .hdr / .exr: keep a copy in skies/ and show it
        const std::string ext = extension_of(path);
        if (ext != "hdr" && ext != "exr") return false;
        std::string error;
        const auto name = import_sky(path, error);
        if (!name) { say("could not add the sky: " + error); return true; }
        cfg_.sky = *name;
        save();
        apply();
        say("sky " + *name + " added and shown");
        return true;
    }
    void frame(double dt) override {
        // ---- Edit Skater light: a spotlight over the skater while Edit Skater is open (render/host_sky.hpp host_studio_light)
        render::set_host_studio_light(game->host.cas_open && game->host.cas_open());
        // ---- street lamp lists and the Lamp Editor
        const auto detected = render::host_detected_lamps();
        const std::string district = detected ? detected->district : std::string();
        if (!district_ || *district_ != district) {
            district_ = district;
            selected_.reset();
            colour_before_.reset();
            editor_page_ = EditorPage::world;
            grab_.reset();
            if (!district.empty()) load_lamps(district);
            else lamps_.reset();
            glow_painter_.district(data_dir / "glow-paint",district,shipped_glow_paint());
            if (!district.empty())
                say("glow paint " + district + ": " + std::to_string(glow_painter_.layers().size()) + " painted light(s)");
        }
        refresh_painted_lamps();
        // About once a second: the list really is the one in use (a map reload must never bring the detected lamps back over it).
        check_clock_ += dt;
        if (check_clock_ > 1) {
            check_clock_ = 0;
            flush_lamp_saves();
            if (lamps_ && !grab_ && active_lamps().size() != lamps_->size()) show_lamps(lamps_);
        }
        if (cfg_.lamp_editor && (!district.empty() || lamp_colour_)) {
            editor_frame(std::clamp(static_cast<float>(dt), 0.f, .08f));
        } else if (editor_was_on_) {
            render::set_host_lamp_cursor(std::nullopt);
            assets::set_lamp_editor_panel({});
            editor_was_on_ = false;
        }
    }
};

// ==== Media Controls ==== (user 2026-11-26: "the windows playing protocol that lets you have multimedia keys, have it pull from that
// and let skate 3s music controls control windows multi media add LB + A to to pause"). The game's music controls drive the media
// session Windows shows (Spotify, a browser, any app the keyboard's media keys reach): the LB quick menu's Restart Song (D-pad Left)
// goes back a track, Next Track (D-pad Right) skips, LB + A plays / pauses, and the now-playing popup shows the Windows track.
// main.cpp does that through windows_media.hpp while media_controls().on; this mod owns the switch and its rows. Off by default.
class MediaControls final : public Mod {
    static constexpr const char* kGameMusic[] = {"Muted", "When Paused", "On"};
    int game_music_ = 1; // 1-based: Muted
    bool popup_ = true;

    void apply() const {
        MediaControlsSettings s;
        s.on = true;
        s.game_music = game_music_ - 1;
        s.popup = popup_;
        set_media_controls(s);
    }
    void save() {
        storage.set("game_music", static_cast<double>(game_music_));
        storage.set("popup", popup_);
        storage.save();
    }
    // The Now Playing row: what Windows plays now, cut to fit the value column (whole UTF-8 characters).
    static std::string status() {
        if (!windows_media::is_open()) return "Starting";
        const auto now = windows_media::now();
        if (!now.connected) return "Not Available";
        if (!now.session || now.title.empty()) return "Nothing Playing";
        std::string s = windows_media::utf8(now.title);
        if (!now.artist.empty()) s += " - " + windows_media::utf8(now.artist);
        if (!now.playing) s = "Paused: " + s;
        constexpr std::size_t kMax = 34;
        std::size_t chars = 0, cut = 0;
        for (std::size_t i = 0; i < s.size(); ++i)
            if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80 && ++chars > kMax) { cut = i; break; }
        if (cut) s = s.substr(0, cut) + "...";
        return s;
    }

public:
    void start() override {
        const double v = storage.number("game_music", 1);
        const int i = static_cast<int>(v);
        game_music_ = i >= 1 && i <= 3 && static_cast<double>(i) == v ? i : 1;
        popup_ = storage.flag("popup", true);
        apply();
        assets::HostSettingRow playing;
        playing.title = "Now Playing";
        playing.text = [] { return status(); };
        screens.push_back(screen("media", "Media Controls", {
            playing,
            selector_row("Game Music", [] { return std::vector<std::string>(std::begin(kGameMusic), std::end(kGameMusic)); },
                         [this] { return game_music_; }, [this](int n) { game_music_ = n; save(); apply(); }),
            toggle_row("Now Playing Popup", [this] { return popup_; }, [this](bool on) { popup_ = on; save(); apply(); }),
        }));
    }
    void stop() override { set_media_controls({}); }
};

// ==== Better Party Play ==== (formerly Party Play+; user 2026-11-24: Drifty's party mod, PP.CT / the launcher's "extended pp" patch for the recomp exe,
// brought into the game: "Yes, build it"). The game reads the switch itself (main.cpp party_play_plus_on,
// PartyPlaySetupScreen::party_plus, party_play::Host::min_players): nothing to start or stop here.
// Every setting is on the Party Play setup page itself (==== Party Play setup ====, user 2026-12-04: "all the settings all in 1 page
// instead of a bunch of little ones"); this page (Game Settings > Mods > Better Party Play) holds the saved ones too, all on one page:
// Cutscenes On / Off (the Party Play intro scenes, "cutscenes"), 3-2-1 Countdown Off / On ("countdown": the run's 3-2-1, removed unless
// switched on), Press A to Start On / Off ("press_a": the ready screen between turns, every player count), Difficulty (the party's physics, "difficulty": 0 Easy, 1 Normal, 2
// Hardcore) and the players' Names (user 2026-12-03: "in the mod setting theres a section called name that lets you set the 4 names
// you can have thats show up instead of being player X"; once a page of its own): Player 1..4, typed rows (the text entry popup)
// saved as "name1".."name4". An empty entry clears a name (back to "Player N"). The game reads them when a party starts
// (pause_menu_host.hpp party_cutscenes_on / party_saved / party_names); the setup page writes the same keys, so the storage is
// read again before every save.
class PartyPlayPlus final : public Mod {
public:
    static constexpr std::size_t kNameLength = 16;
    void start() override {
        std::vector<assets::HostSettingRow> rows;
        rows.push_back(toggle_row("Cutscenes", [this] { storage.load(); return storage.flag("cutscenes", true); },
                                  [this](bool on) { storage.load(); storage.set("cutscenes", on); storage.save(); }));
        // the 3-2-1 before a run (off: removed, as the mod always did) and the ready screen between turns (on); user 2026-12-05
        rows.push_back(toggle_row("3-2-1 Countdown", [this] { storage.load(); return storage.flag("countdown", false); },
                                  [this](bool on) { storage.load(); storage.set("countdown", on); storage.save(); }));
        rows.push_back(toggle_row("Press A to Start", [this] { storage.load(); return storage.flag("press_a", true); },
                                  [this](bool on) { storage.load(); storage.set("press_a", on); storage.save(); }));
        // a Spot Battle's own scoring boxes drawn in the world, Party Play and online rounds (scoring_boxes.hpp; display only, at once).
        // User 2026-12-07; online too 2026-12-10
        rows.push_back(toggle_row("Scoring Boxes", [this] { storage.load(); return storage.flag("show_boxes", false); },
                                  [this](bool on) { storage.load(); storage.set("show_boxes", on); storage.save(); }));
        // the boxes' faces as see-through walls in the outline's colour, and how see-through (scoring_boxes.hpp); user 2026-12-20
        rows.push_back(toggle_row("Bounding Box Walls", [this] { storage.load(); return storage.flag("box_walls", false); },
                                  [this](bool on) { storage.load(); storage.set("box_walls", on); storage.save(); }));
        {
            assets::HostSettingRow row;
            row.title = "Wall Opacity";
            const auto value = [this] { storage.load(); return std::clamp(static_cast<int>(storage.number("box_wall_opacity", 30)), 10, 90); };
            row.text = [value] { return std::to_string(value()) + "%"; };
            row.change = [this, value](int direction) {
                storage.load();
                storage.set("box_wall_opacity", static_cast<double>(std::clamp(value() + 10 * direction, 10, 90)));
                storage.save();
            };
            rows.push_back(std::move(row));
        }
        { // the same three values as the setup page's Difficulty row (Play Mode's Easy / Normal / Hardcore)
            assets::HostSettingRow row;
            row.title = "Difficulty";
            static constexpr std::array<const char*, 3> names{"Easy", "Normal", "Hardcore"};
            const auto value = [this] { storage.load(); return std::clamp(static_cast<int>(storage.number("difficulty", 0)), 0, 2); };
            row.text = [value] { return std::string(names[static_cast<std::size_t>(value())]); };
            row.change = [this, value](int direction) {
                const int next = ((value() + direction) % 3 + 3) % 3;
                storage.load();
                storage.set("difficulty", static_cast<double>(next));
                storage.save();
            };
            row.select_toggles = true;
            rows.push_back(std::move(row));
        }
        for (int player = 1; player <= 4; ++player) {
            const std::string key = "name" + std::to_string(player);
            assets::HostSettingRow row;
            row.title = "Player " + std::to_string(player) + " Name";
            row.text = [this, key] { storage.load(); const auto name = storage.text(key, {}); return name.empty() ? std::string("Not set") : name; };
            row.typed_initial = [this, key] { storage.load(); return storage.text(key, {}); };
            row.typed = [this, key](const std::string& typed) {
                auto name = typed;
                while (!name.empty() && name.front() == ' ') name.erase(name.begin());
                while (!name.empty() && name.back() == ' ') name.pop_back();
                storage.load();
                if (name.empty()) storage.values.erase(key);
                else storage.set(key, name);
                storage.save();
                say(key + (name.empty() ? std::string(" cleared") : " = " + name));
            };
            row.max_length = kNameLength;
            for (char c = 'a'; c <= 'z'; ++c) row.valid_characters += c;
            for (char c = 'A'; c <= 'Z'; ++c) row.valid_characters += c;
            for (char c = '0'; c <= '9'; ++c) row.valid_characters += c;
            row.valid_characters += " -_.!";
            rows.push_back(std::move(row));
        }
        screens.push_back(screen("party", "Better Party Play", std::move(rows)));
    }
    void stop() override {}
};

// ==== Realistic Mod ==== (user 2026-12-03: "make a full skatexl mod style physics sliders including manual catch, grind maginitisation
// animation speed controller with the ability to set it so that the speed of the flick effects ... add anything else as a toggle or
// slider you think could make the game more realistic towards a sxl style game but keep the flickit system no 2 analog stick bullshit").
// Skater XL-style sliders and switches over the TU3 physics for the player's own skater; Flick-It stays (one stick does the tricks).
// The mod only keeps the settings and the page: main.cpp makes them the simulation's (skate3/realistic_tuning.hpp; a demo's own
// header wins in a playback, stock online). Every value at 100 % / every assist On = the stock game. Off by default.
class RealisticMod final : public Mod {
    RealisticTuning t_;

    void apply() const { set_realistic_request(t_); }
    void save() {
        // rounded to 1/10000 so the file reads "1.3", not the float's "1.2999999523162842" (it loads back to the same float)
        for (const auto& f : RealisticTuning::float_fields()) storage.set(f.key, std::round(static_cast<double>(t_.*f.field) * 10000.0) / 10000.0);
        for (const auto& f : RealisticTuning::flag_fields()) storage.set(f.key, t_.*f.field);
        // Krinsher's tunables: only the ones changed from the game's value ("k.<key>", the game's own number)
        const auto stock = stock_tunes();
        for (std::size_t i = 0; i < kTuneCount; ++i) {
            const std::string key = std::string("k.") + tune_info()[i].key;
            if (std::bit_cast<std::uint32_t>(t_.tunes[i]) == std::bit_cast<std::uint32_t>(stock[i])) storage.values.erase(key);
            else storage.set(key, static_cast<double>(t_.tunes[i]));
        }
        storage.save();
    }
    void changed() { save(); apply(); }
    // A percentage row: the value as "85 %", left / right step it (the game's selector look, so the number shows).
    assets::HostSettingRow percent_row(std::string title, float RealisticTuning::*field, double min, double max, double step) {
        assets::HostSettingRow row;
        row.title = std::move(title);
        row.text = [this, field] { return std::to_string(static_cast<int>(std::lround(t_.*field * 100.0))) + " %"; };
        row.number = [] { return 0; };
        row.change = [this, field, min, max, step](int direction) {
            const double now = std::round(static_cast<double>(t_.*field) / step) * step; // on the step grid
            t_.*field = static_cast<float>(std::clamp(now + step * direction, min, max));
            if (std::fabs(t_.*field - 1.f) < 1e-6f) t_.*field = 1.f; // 100 % is exactly the stock value
            changed();
        };
        return row;
    }
    assets::HostSettingRow switch_row(std::string title, bool RealisticTuning::*field) {
        auto row = toggle_row(std::move(title), [this, field] { return t_.*field; }, [this, field](bool on) { t_.*field = on; changed(); });
        row.select_toggles = true;
        return row;
    }
    // One of Krinsher's tunables: a switch, or the value in the game's numbers (left / right a step; the step nearest the game's own value
    // is exactly it).
    assets::HostSettingRow tune_row(std::size_t i) {
        const auto& info = tune_info()[i];
        if (info.toggle) {
            auto row = toggle_row(info.name, [this, i] { return t_.tunes[i] != 0.f; }, [this, i](bool on) { t_.tunes[i] = on ? 1.f : 0.f; changed(); });
            row.select_toggles = true;
            return row;
        }
        assets::HostSettingRow row;
        row.title = info.name;
        row.text = [this, i] {
            const auto& info = tune_info()[i];
            int decimals = 0;
            for (double s = info.step; decimals < 4 && std::fabs(s - std::round(s)) > 1e-6; s *= 10.0) ++decimals;
            char text[32];
            std::snprintf(text, sizeof text, "%.*f", decimals, static_cast<double>(t_.tunes[i]));
            return std::string(text);
        };
        row.number = [] { return 0; };
        row.change = [this, i](int direction) {
            const auto& info = tune_info()[i];
            const double step = info.step;
            const double now = std::round(static_cast<double>(t_.tunes[i]) / step) * step;
            double v = std::clamp(now + step * direction, static_cast<double>(info.min), static_cast<double>(info.max));
            if (std::fabs(v - info.stock) < step * 0.5) v = info.stock;
            t_.tunes[i] = static_cast<float>(v);
            changed();
        };
        return row;
    }
    static assets::HostSettingRow note_row(std::string text) { // plain text (greyed out, not selectable)
        assets::HostSettingRow row;
        row.title = std::move(text);
        row.label = true;
        return row;
    }
    assets::HostSettingRow preset_row(const RealisticPreset& p) { // a built-in preset: A uses it
        assets::HostSettingRow row;
        row.title = p.name;
        row.text = [this, tuning = p.tuning] { return t_ == tuning ? std::string("Current") : std::string(); };
        row.activate = [this, tuning = p.tuning, name = std::string(p.name)] { t_ = tuning; changed(); preset_status_.clear(); say("preset " + name); };
        return row;
    }

    // ---- preset files (user, 2026-12-03: "Does the mod support preset files, if not it should add that"): presets\<name>.txt in the
    // mod's data folder, the text of realistic_preset_text (percentages, on / off: written to be shared and edited by hand). Save New
    // Preset names the current settings (the game's text entry popup); Saved Preset picks a file, Load Preset uses it. The folder is
    // read when the mod starts and after a save.
    struct SavedPreset { std::string name; fs::path file; RealisticTuning tuning; };
    static constexpr std::size_t kPresetNameLength = 24;
    std::vector<SavedPreset> saved_;
    std::size_t selected_ = 0;
    std::string preset_status_;

    static bool valid_preset_name(const std::string& name) {
        return !name.empty() && name.size() <= kPresetNameLength &&
               std::all_of(name.begin(), name.end(), [](unsigned char c) {
                   return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ';
               }) && name.find_first_not_of(' ') != std::string::npos;
    }
    void read_preset_files(const fs::path& select = {}) {
        saved_.clear();
        std::error_code ec;
        for (io::directory_iterator it(data_dir / "presets", ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code item_error;
            if (lower(to_utf8(it->path().extension())) != ".txt" || !it->is_regular_file(item_error)) continue;
            const auto parsed = realistic_preset_parse(read_text(it->path()));
            if (!parsed) continue;
            auto name = parsed->name.empty() ? to_utf8(it->path().stem()) : parsed->name;
            if (name.size() > kPresetNameLength) name.resize(kPresetNameLength);
            saved_.push_back({std::move(name), it->path(), parsed->tuning});
        }
        std::sort(saved_.begin(), saved_.end(), [](const SavedPreset& a, const SavedPreset& b) { return lower(a.name) < lower(b.name); });
        const auto chosen = std::find_if(saved_.begin(), saved_.end(), [&](const SavedPreset& p) { return p.file.filename() == select.filename(); });
        selected_ = chosen == saved_.end() ? 0 : static_cast<std::size_t>(chosen - saved_.begin());
    }
    std::vector<assets::HostSettingRow> preset_rows() {
        std::vector<assets::HostSettingRow> rows;
        for (const auto& p : realistic_presets()) rows.push_back(preset_row(p));
        assets::HostSettingRow save;
        save.title = "Save New Preset";
        save.text = [this] { return preset_status_; };
        save.typed_initial = [] { return std::string(); };
        save.typed = [this](const std::string& name) { save_preset(name); };
        save.max_length = kPresetNameLength;
        rows.push_back(std::move(save));
        if (!saved_.empty()) {
            rows.push_back(selector_row("Saved Preset", [this] {
                std::vector<std::string> names;
                for (const auto& p : saved_) names.push_back(p.name);
                return names;
            }, [this] { return static_cast<int>(selected_) + 1; }, [this](int i) { selected_ = static_cast<std::size_t>(i - 1); preset_status_.clear(); }));
            assets::HostSettingRow load;
            load.title = "Load Preset";
            load.activate = [this] { load_preset(); };
            rows.push_back(std::move(load));
        }
        return rows;
    }
    void refresh_preset_page() {
        const auto page = std::find_if(screens.begin(), screens.end(), [](const auto& s) { return s.id == "presets"; });
        if (page != screens.end()) page->rows = preset_rows();
        game->settings_changed = true;
    }
    static std::string trimmed(const std::string& s) {
        const auto first = s.find_first_not_of(' ');
        return first == std::string::npos ? std::string() : s.substr(first, s.find_last_not_of(' ') - first + 1);
    }
    std::vector<SavedPreset>::iterator saved_named(const std::string& name) {
        const auto key = lower(name);
        return std::find_if(saved_.begin(), saved_.end(), [&](const SavedPreset& p) { return lower(p.name) == key; });
    }
    // The settings as a preset file: "" = saved, "exists" = a preset of that name is there (and `replace` is false), else why not. A
    // replaced preset keeps its own file (a hand-made one may have another file name); a new one is presets\<name in lower case>.txt.
    std::string write_preset(const std::string& entered, bool replace) {
        const auto name = trimmed(entered);
        if (!valid_preset_name(name)) return "Names are letters, digits and spaces (24 at most)";
        const auto existing = saved_named(name);
        auto path = existing != saved_.end() ? existing->file : data_dir / "presets" / (lower(name) + ".txt");
        std::error_code ec;
        if (!replace && (existing != saved_.end() || io::exists(path, ec))) return "exists";
        try {
            io::create_directories(path.parent_path(), ec);
            const auto text = realistic_preset_text(name, t_);
            assets::write_file_atomic(path, {reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
        } catch (const std::exception& e) {
            say("could not save the preset: " + std::string(e.what()));
            return "Could not save the preset";
        }
        read_preset_files(path);
        say("preset saved: " + to_utf8(path));
        refresh_preset_page();
        return "";
    }
    void save_preset(const std::string& entered) { // the page's Save New Preset (never replaces)
        if (trimmed(entered).empty()) return;
        const auto why = write_preset(entered, false);
        preset_status_ = why.empty() ? "Saved" : why == "exists" ? "Name already used" : "Invalid name";
    }
    // A built-in or saved preset by name: "" = loaded, else why not.
    std::string load_named(const std::string& name) {
        for (const auto& p : realistic_presets())
            if (lower(p.name) == lower(name)) {
                t_ = p.tuning;
                changed();
                say("preset " + std::string(p.name));
                return "";
            }
        const auto saved = saved_named(name);
        if (saved == saved_.end()) return "No preset named " + name;
        std::vector<std::string> unknown;
        const auto parsed = realistic_preset_parse(read_text(saved->file), &unknown);
        if (!parsed) return "That preset file cannot be read";
        t_ = parsed->tuning;
        changed();
        say("preset loaded: " + saved->name + (unknown.empty() ? std::string() : " (" + std::to_string(unknown.size()) + " setting(s) this build does not know)"));
        return "";
    }
    void load_preset() { // the page's Load Preset (the Saved Preset row's choice)
        if (selected_ >= saved_.size()) return;
        preset_status_ = load_named(saved_[selected_].name).empty() ? "Loaded" : "Invalid preset";
    }
    std::string delete_named(const std::string& name) {
        const auto saved = saved_named(name);
        if (saved == saved_.end()) return "Only saved presets can be deleted";
        std::error_code ec;
        io::remove(saved->file, ec);
        if (ec) return "Could not delete " + saved->name;
        say("preset deleted: " + to_utf8(saved->file));
        read_preset_files();
        refresh_preset_page();
        return "";
    }
    // ---- the window (realistic_control(): tools/deck_viewer/realistic_screen.hpp) reaches the mod through these while it runs
    void offer_control() {
        auto& c = realistic_control();
        c.settings = [this] { return t_; };
        c.set = [this](const RealisticTuning& t, bool persist) {
            t_ = t;
            t_.on = true;
            apply();
            if (persist) save();
        };
        c.saved_presets = [this] {
            std::vector<RealisticPresetFile> out;
            for (const auto& p : saved_) out.push_back({p.name, p.tuning});
            return out;
        };
        c.save_preset = [this](const std::string& name, bool replace) { return write_preset(name, replace); };
        c.load_preset = [this](const std::string& name) { return load_named(name); };
        c.delete_preset = [this](const std::string& name) { return delete_named(name); };
        c.presets_folder = data_dir / "presets";
    }
    assets::HostSettingRow open_window_row() { // the mod page's first row: the window (closes the pause menu)
        assets::HostSettingRow row;
        row.title = "Open Settings Window";
        row.activate = [this] {
            realistic_control().open_requested = true;
            say("settings window asked for");
        };
        return row;
    }

public:
    void start() override {
        // Nothing saved yet: the Realistic preset (the mod's base). Saved values (the page's rows) win.
        const RealisticTuning base = realistic_presets().front().tuning;
        t_ = base;
        t_.on = true;
        for (const auto& f : RealisticTuning::float_fields()) {
            const double v = storage.number(f.key, base.*f.field);
            t_.*f.field = std::isfinite(v) ? static_cast<float>(std::clamp(v, 0.0, 4.0)) : base.*f.field;
        }
        for (const auto& f : RealisticTuning::flag_fields()) t_.*f.field = storage.flag(f.key, base.*f.field);
        for (std::size_t i = 0; i < kTuneCount; ++i) { // Krinsher's tunables (saved only when changed)
            const auto& info = tune_info()[i];
            const double v = storage.number(std::string("k.") + info.key, base.tunes[i]);
            if (std::isfinite(v) && static_cast<float>(v) != base.tunes[i])
                t_.tunes[i] = info.toggle ? (v != 0.0 ? 1.f : 0.f) : static_cast<float>(std::clamp(v, static_cast<double>(info.min), static_cast<double>(info.max)));
        }
        apply();
        read_preset_files();
        offer_control();
        // The page (user, 2026-12-03: "a custom UI popup would be better like the advanced replay editor or tas tool, rework it"): the
        // settings window first; the list pages stay under Pad Settings for a pad without a mouse.
        screens.push_back(screen("realistic", "Realistic Mod", {
            open_window_row(),
            submenu_row("Pad Settings", "pad"),
            note_row("F12 opens and closes the window while you skate"),
            note_row("Online play is always stock Skate 3"),
            note_row("Demos and TAS runs keep their own settings"),
        }));
        screens.push_back(screen("pad", "Pad Settings", {
            submenu_row("Physics", "physics"),
            submenu_row("Tricks & Catch", "tricks"),
            submenu_row("Grinds", "grinds"),
            submenu_row("Assists", "assists"),
            submenu_row("Camera", "camera"),
            submenu_row("Krinsher's Tunables", "tunables"),
            submenu_row("Presets", "presets"),
        }));
        screens.push_back(screen("physics", "Physics", {
            percent_row("Gravity", &RealisticTuning::gravity, 0.5, 2.0, 0.05),
            percent_row("Pop Height", &RealisticTuning::pop, 0.5, 2.0, 0.05),
            percent_row("Push Strength", &RealisticTuning::push, 0.25, 3.0, 0.05),
            percent_row("Top Speed", &RealisticTuning::top_speed, 0.5, 2.0, 0.05),
            percent_row("Rolling Friction", &RealisticTuning::rolling_friction, 0.0, 3.0, 0.1),
            percent_row("Carve Response", &RealisticTuning::carve, 0.25, 2.0, 0.05),
            percent_row("Air Spin Speed", &RealisticTuning::air_spin, 0.25, 2.0, 0.05),
            percent_row("Board Weight", &RealisticTuning::board_weight, 0.5, 2.0, 0.05),
            percent_row("Landing Tolerance", &RealisticTuning::landing_tolerance, 0.25, 2.0, 0.05),
            percent_row("Powerslide Friction", &RealisticTuning::powerslide_friction, 0.25, 3.0, 0.05),
            percent_row("Manual Wobble", &RealisticTuning::manual_wobble, 0.0, 3.0, 0.1),
        }));
        screens.push_back(screen("tricks", "Tricks & Catch", {
            percent_row("Trick Speed", &RealisticTuning::trick_speed, 0.25, 2.0, 0.05),
            switch_row("Flick Sets Trick Speed", &RealisticTuning::flick_speed),
            percent_row("Flick Sensitivity", &RealisticTuning::flick_sensitivity, 0.25, 2.0, 0.05),
            switch_row("Manual Catch", &RealisticTuning::manual_catch),
        }));
        screens.push_back(screen("grinds", "Grinds", {
            percent_row("Grind Magnetism", &RealisticTuning::grind_magnet, 0.0, 2.0, 0.05),
        }));
        screens.push_back(screen("assists", "Assists", {
            switch_row("Auto Revert", &RealisticTuning::auto_revert),
            switch_row("Air Auto-Align", &RealisticTuning::air_align),
            switch_row("Grind Air Assist", &RealisticTuning::grind_assist),
            switch_row("Auto Push", &RealisticTuning::auto_push),
        }));
        screens.push_back(screen("camera", "Camera", {
            percent_row("Camera Height", &RealisticTuning::camera_height, 0.25, 2.0, 0.05),
            percent_row("Camera Distance", &RealisticTuning::camera_distance, 0.5, 2.0, 0.05),
            percent_row("Field of View", &RealisticTuning::camera_fov, 0.6, 1.5, 0.05),
        }));
        // Krinsher's tunables (his Reflipped table's Tunables group): a page a group, his sub-groups as titles
        {
            std::vector<assets::HostSettingRow> groups{note_row("By Krinsher (his Reflipped table)")};
            std::vector<std::pair<std::string, std::vector<assets::HostSettingRow>>> pages;
            std::string section;
            for (std::size_t i = 0; i < kTuneCount; ++i) {
                const auto& info = tune_info()[i];
                if (pages.empty() || pages.back().first != info.tab) {
                    pages.push_back({info.tab, {}});
                    section.clear();
                }
                if (info.section[0] && section != info.section) {
                    section = info.section;
                    pages.back().second.push_back(note_row(section));
                }
                pages.back().second.push_back(tune_row(i));
            }
            for (std::size_t g = 0; g < pages.size(); ++g) {
                const std::string page_id = "tunables" + std::to_string(g);
                groups.push_back(submenu_row(pages[g].first, page_id));
                screens.push_back(screen(page_id, pages[g].first, std::move(pages[g].second)));
            }
            screens.push_back(screen("tunables", "Krinsher's Tunables", std::move(groups)));
        }
        screens.push_back(screen("presets", "Presets", preset_rows()));
    }
    void stop() override {
        set_realistic_request({});
        realistic_control() = {}; // the window sees the mod off
    }
};

class CleanReplays final : public Mod {
public:
    void start() override { if (game->host.hide_replay_show_prompt) game->host.hide_replay_show_prompt(true); }
    void stop() override { if (game->host.hide_replay_show_prompt) game->host.hide_replay_show_prompt(false); }
};

// ==== Weather ==== (research/modding/WEATHER.md) snow, rain, thunderstorms, cloudy and sunny skies, or Random Weather: another weather
// every few minutes, snow only now and then. HOST presentation only (render/weather.hpp WeatherSystem: nothing the simulation, scoring,
// replays or online play read), its random numbers its own. It draws while the Graphics Overhaul is on (without it its Mods entry is
// greyed out: ModManager::Impl::register_mods_screen), from the Weather pack's shaders and recordings. User, 2026-12-05: "make the
// weather mod a separate mod not the graphics overhaul section ... if someone doesnt have the graphics overhaul on tho just make the mod
// greyed out, and you can have graphics overhaul but no weather" / "have a toggle that just every so often selects a random weather
// like clear and add cloudy/sunny" / "only do snow rarely". After Rain (2026-12-08): a clear sky over dried ground with puddles left, its own
// Wetness slider in the Weather Intensity row's place (user: "actually add a slider of 'wetness' when after rain is selected").
class Weather final : public Mod {
public:
    // the saved names in render::weather_kind_* order; the menu's order and names
    static constexpr const char* kKinds[] = {"clear", "snow", "rain", "storm", "cloudy", "sunny", "after_rain"};
    static constexpr int kMenuOrder[] = {render::weather_kind_clear, render::weather_kind_sunny, render::weather_kind_cloudy,
                                         render::weather_kind_after_rain, render::weather_kind_rain, render::weather_kind_storm,
                                         render::weather_kind_snow};
    static constexpr const char* kMenuNames[] = {"Clear", "Sunny", "Cloudy", "After Rain", "Rain", "Thunderstorm", "Snow"};
    // Random Weather's odds (out of 100, render::weather_kind_* order: clear, snow, rain, storm, cloudy, sunny, after rain): snow rarely
    static constexpr int kOdds[] = {21, 5, 15, 8, 21, 20, 10};
    static constexpr int kEveryMinutes[] = {2, 5, 10, 20};
    static_assert(std::size(kKinds) == render::weather_kinds && std::size(kOdds) == render::weather_kinds &&
                  std::size(kMenuOrder) == render::weather_kinds);

    // Random Weather now: the process's (it carries on over a new scene's mods and a map load), its clock in the mods' frames.
    struct Roll {
        bool started = false;
        int kind = 0;
        double level = 5, left = 0;
        std::mt19937 rng{std::random_device{}()};
    };
    static Roll& roll() { static Roll r; return r; }

    void start() override {
        kind_ = 0;
        for (int k = 0; k < render::weather_kinds; ++k) if (storage.text("weather", "clear") == kKinds[k]) kind_ = k;
        level_ = std::clamp(number("weather_intensity", 5), 1.0, 10.0);
        wetness_ = std::clamp(number("wetness", 3), 1.0, 10.0);
        random_ = storage.flag("random", false);
        every_ = 5;
        for (const int m : kEveryMinutes) if (number("random_minutes", 5) == m) every_ = m;
        if (random_ && !roll().started) pick(); // Random Weather's first of this run
        apply();
        std::vector<std::string> names(std::begin(kMenuNames), std::end(kMenuNames));
        std::vector<std::string> every;
        for (const int m : kEveryMinutes) every.push_back(std::to_string(m) + " Minutes");
        screens.push_back(screen("weather", "Weather", {
            // with Random Weather on, the weather now: another one picked here stays until the next change
            selector_row("Weather", [names] { return names; },
                         [this] {
                             const int now = shown_kind();
                             for (int i = 0; i < render::weather_kinds; ++i) if (kMenuOrder[i] == now) return i + 1;
                             return 1;
                         },
                         [this](int i) {
                             const int k = kMenuOrder[std::clamp(i, 1, render::weather_kinds) - 1];
                             if (random_) { roll().kind = k; roll().left = period(); }
                             else kind_ = k;
                             save(); apply();
                         }),
            intensity_row(),
            toggle_row("Random Weather", [this] { return random_; },
                       [this](bool on) {
                           if (!on && random_ && roll().started) { kind_ = roll().kind; level_ = roll().level; } // the weather now stays
                           random_ = on;
                           roll().started = false;
                           if (on) pick();
                           save(); apply();
                       }),
            selector_row("Random Every", [every] { return every; },
                         [this] { for (std::size_t i = 0; i < std::size(kEveryMinutes); ++i) if (kEveryMinutes[i] == every_) return static_cast<int>(i) + 1; return 2; },
                         [this](int i) {
                             every_ = kEveryMinutes[static_cast<std::size_t>(std::clamp(i, 1, static_cast<int>(std::size(kEveryMinutes))) - 1)];
                             roll().left = std::min(roll().left, period());
                             save();
                         }),
        }));
    }
    void stop() override {
        auto g = assets::host_graphics();
        const assets::HostGraphics retail;
        g.weather = retail.weather;
        g.weather_intensity = retail.weather_intensity;
        g.weather_wetness = retail.weather_wetness;
        g.weather_mod_off = true; // none left drying or melting: the frame cost goes with the mod
        assets::set_host_graphics(g);
    }
    void frame(double dt) override {
        if (!random_) return;
        auto& r = roll();
        r.left -= std::clamp(dt, 0.0, 1.0);
        if (r.left > 0) return;
        pick();
        apply();
        ++assets::host_settings().values_revision; // an open menu shows the new weather (its cursor kept)
    }

private:
    int kind_ = 0;         // the weather (render::weather_kind_*) with Random Weather off
    double level_ = 5;     // its intensity 1..10; with Random Weather on, the middle of the random ones
    double wetness_ = 3;   // After Rain's Wetness 1..10 (how many puddles are left; Random Weather's After Rain takes it too)
    bool random_ = false;
    int every_ = 5;        // Random Weather's minutes between changes (each 0.6 to 1.4 times it)

    double number(const char* key, double fallback) const {
        const double v = storage.number(key, fallback);
        return std::isfinite(v) ? v : fallback;
    }
    double period() const { return every_ * 60.0; }
    int shown_kind() const { return random_ && roll().started ? roll().kind : kind_; }
    // Weather Intensity, or under After Rain (nothing falls, no clouds) its Wetness: one row whose title follows the Weather row, so the
    // page keeps its rows and the cursor stays where it is
    assets::HostSettingRow intensity_row() {
        const auto wet = [this] { return shown_kind() == render::weather_kind_after_rain; };
        auto row = slider_row("Weather Intensity", 1, 10, 1,
                              [this, wet] { return wet() ? wetness_ : random_ && roll().started ? roll().level : level_; },
                              [this, wet](double n) {
                                  if (wet()) wetness_ = n;
                                  else { level_ = n; if (random_) roll().level = n; }
                                  save(); apply();
                              });
        row.title_now = [wet] { return std::string(wet() ? "Wetness" : "Weather Intensity"); };
        return row;
    }
    // Random Weather's next: another kind than now by the odds, its intensity within 3 of the slider's, for 0.6..1.4 x Random Every
    void pick() {
        auto& r = roll();
        const int now = r.started ? r.kind : -1;
        int total = 0;
        for (int k = 0; k < render::weather_kinds; ++k) if (k != now) total += kOdds[k];
        int n = std::uniform_int_distribution<int>(0, total - 1)(r.rng);
        int kind = 0;
        for (int k = 0; k < render::weather_kinds; ++k) {
            if (k == now) continue;
            if (n < kOdds[k]) { kind = k; break; }
            n -= kOdds[k];
        }
        r.kind = kind;
        r.level = std::clamp(level_ + std::uniform_int_distribution<int>(-3, 3)(r.rng), 1.0, 10.0);
        r.left = period() * std::uniform_real_distribution<double>(0.6, 1.4)(r.rng);
        r.started = true;
        say(std::string("random weather: ") + kKinds[kind] + " at " + std::to_string(static_cast<int>(r.level)) + " for " +
            std::to_string(static_cast<int>(std::lround(r.left))) + " s");
    }
    void apply() const {
        auto g = assets::host_graphics();
        const bool rolled = random_ && roll().started;
        g.weather = rolled ? roll().kind : kind_;
        g.weather_intensity = static_cast<float>(std::clamp(rolled ? roll().level : level_, 1.0, 10.0) / 10.0);
        g.weather_wetness = static_cast<float>(std::clamp(wetness_, 1.0, 10.0) / 10.0);
        g.weather_mod_off = false;
        assets::set_host_graphics(g);
    }
    void save() {
        storage.set("weather", std::string(kKinds[std::clamp(kind_, 0, render::weather_kinds - 1)]));
        storage.set("weather_intensity", level_);
        storage.set("wetness", wetness_);
        storage.set("random", random_);
        storage.set("random_minutes", static_cast<double>(every_));
        storage.save();
    }
};

// ==== christmas ==== Christmas trees and strings of hanging lights in the world (docs/MODDING.md "Christmas",
// research/modding/CHRISTMAS.md): the Christmas pack's, where its mod/placements.txt stands them (skate3/modding/christmas.hpp), its
// models and bulb card (tools/deck_viewer/christmas_pack.hpp). On or off, nothing else (user, 2026-12-07: "pack ts into the mod remove
// the editor and this just be a toggle for on and off"); without the pack nothing is drawn.
class Christmas final : public Mod {
    christmas::Placements placements_;
    std::string district_ = "\x01"; // the world shown (a name no world has: published on the first frame)

    void publish() {
        if (!game->host.show_decorations) return;
        const auto* world = placements_.find(district_);
        game->host.show_decorations(world && !world->empty() ? std::make_shared<const christmas::World>(*world) : nullptr);
    }

public:
    void start() override {
        std::vector<std::string> problems;
        const auto pack = game->host.pack_placements ? game->host.pack_placements() : std::string();
        placements_ = christmas::parse(pack, &problems).value_or(christmas::Placements{});
        for (const auto& p : problems) say("placements " + p);
        std::size_t trees = 0, strings = 0;
        for (const auto& [name, world] : placements_.worlds) { trees += world.trees.size(); strings += world.strings.size(); }
        say("the Christmas pack's placements: " + std::to_string(trees) + " trees, " + std::to_string(strings) + " strings of lights in " +
            std::to_string(placements_.worlds.size()) + " worlds");
    }
    void stop() override {
        if (game->host.show_decorations) game->host.show_decorations(nullptr);
        district_ = "\x01";
    }
    void frame(double) override {
        const auto detected = render::host_detected_lamps();
        const std::string district = detected ? detected->district : std::string();
        if (district == district_) return;
        district_ = district;
        publish();
    }
};

// ==== Movable HUD ==== (assets/hud_layout.hpp; research/modding/MOVABLE_HUD.md) every gameplay HUD element moved and sized where the
// player wants it. User, 2026-12-07: "movable ui elements / you should have a everthing that shows up when a normal gameplay so score could
// display trick anylyser basically anything thats on screen when in normal gameplay in any gamemode"; from the photo board: the trick
// display as one block, controller + mouse, resize, snap to edges and presets (no hiding). Layouts: Retail, Minimal and Streamer built in,
// Custom 1 to 3 the player's. Edit Layout holds the game and draws a box round every element (assets::HudEditorView): LB / RB pick, the
// left stick, the D-pad or the mouse move, LT / RT (or - / +) size, Y puts the element back, X snaps, A saves, B cancels.
// ==== 16:9 HUD Area ==== (user, 2026-12-09: "can we make it so the area for rendering UI elements can be forced to 16:9 in the hud
// location UI") the page's 16:9 HUD Area, on by default: assets::set_apt_hud_16_9 (the HUD in the centred 16:9 frame of a wider screen,
// as the menus), the editor's edges and snap lines in that frame.
class MovableHud final : public Mod {
public:
    static constexpr const char* kLayouts[] = {"Retail", "Minimal", "Streamer", "Custom 1", "Custom 2", "Custom 3"};
    static constexpr int kBuiltIn = 3, kCustom = 3, kLayoutCount = kBuiltIn + kCustom;
    static constexpr int kElements = static_cast<int>(assets::kHudElements);

    // A built-in layout. Minimal: everything at 80 %. Streamer: the bottom-right corner kept free (a facecam's usual place): the
    // leaderboard and the score to beat go up to the top right.
    static assets::HudLayout preset(int layout) {
        assets::HudLayout l;
        if (layout == 1) for (auto& p : l.at) p.scale = .8f;
        if (layout == 2) {
            l[assets::HudElement::leaderboard].y = -532.f;   // 572 -> 40
            l[assets::HudElement::score_to_beat].y = -270.f; // 428 -> 158, under it
        }
        return l;
    }
    // A custom layout as saved: "key=x,y,scale;..." for each element off its retail place.
    static std::string encode(const assets::HudLayout& l) {
        std::string out;
        for (const auto& info : assets::hud_elements()) {
            const auto& p = l[info.id];
            if (p == assets::HudPlacement{}) continue;
            if (!out.empty()) out += ';';
            out += std::string(info.key) + '=' + number_text(p.x) + ',' + number_text(p.y) + ',' + number_text(p.scale);
        }
        return out;
    }
    static assets::HudLayout decode(const std::string& text) {
        assets::HudLayout l;
        std::istringstream in(text);
        for (std::string item; std::getline(in, item, ';');) {
            const auto eq = item.find('=');
            if (eq == std::string::npos) continue;
            const auto element = assets::hud_element_by_key(item.substr(0, eq));
            if (!element) continue;
            float v[3]{0.f, 0.f, 1.f};
            std::istringstream values(item.substr(eq + 1));
            std::string part;
            for (int i = 0; i < 3 && std::getline(values, part, ','); ++i) {
                const float f = std::strtof(part.c_str(), nullptr);
                if (std::isfinite(f)) v[i] = f;
            }
            l[*element] = {v[0], v[1], std::clamp(v[2], assets::kHudMinScale, assets::kHudMaxScale)};
        }
        return l;
    }

    void start() override {
        layout_ = std::clamp(static_cast<int>(std::lround(storage.number("layout", 0))), 0, kLayoutCount - 1);
        snap_ = storage.flag("snap", true);
        area_16_9_ = storage.flag("area_16_9", true);
        for (int c = 0; c < kCustom; ++c) custom_[c] = decode(storage.text("custom" + std::to_string(c + 1), ""));
        apply();
        assets::HostSettingRow edit;
        edit.title = "Edit Layout";
        edit.activate = [this] { open_editor(); };
        assets::HostSettingRow reset;
        reset.title = "Reset Layout";
        reset.activate = [this] {
            if (layout_ >= kBuiltIn) { custom_[layout_ - kBuiltIn] = {}; say(std::string(kLayouts[layout_]) + " reset"); }
            else layout_ = 0; // a built-in one cannot change: back to Retail
            save(); apply();
            ++assets::host_settings().values_revision;
        };
        screens.push_back(screen("movable-hud", "Movable HUD", {
            selector_row("Layout", [] { return std::vector<std::string>(std::begin(kLayouts), std::end(kLayouts)); },
                         [this] { return layout_ + 1; },
                         [this](int i) { layout_ = std::clamp(i - 1, 0, kLayoutCount - 1); save(); apply(); }),
            std::move(edit),
            toggle_row("Snap to Edges", [this] { return snap_; }, [this](bool on) { snap_ = on; save(); }),
            // ==== 16:9 HUD Area ==== (assets::set_apt_hud_16_9) the HUD in the centred 16:9 frame on a wider screen; the HUD screens
            // are built again with it (PauseMenuHost::update_hud_edge)
            toggle_row("16:9 HUD Area", [this] { return area_16_9_; }, [this](bool on) { area_16_9_ = on; save(); apply(); }),
            std::move(reset),
        }));
    }
    void stop() override {
        if (editing_) close_editor();
        assets::set_hud_layout({});
        assets::set_apt_hud_16_9(false);
    }
    void frame(double dt) override {
        if (editing_) edit(std::clamp(dt, 0.0, 0.1));
    }

private:
    int layout_ = 0;
    bool snap_ = true;
    bool area_16_9_ = true; // ==== 16:9 HUD Area ====
    std::array<assets::HudLayout, kCustom> custom_{};
    // the editor
    bool editing_ = false;
    int selected_ = 0, target_ = 0; // the element picked; the custom layout being edited
    std::string from_;              // the built-in layout it started from ("" = itself)
    assets::HudLayout work_;
    std::array<assets::HudPlacement, assets::kHudElements> raw_{}; // where the stick / mouse put each one (before snapping)
    bool dragging_ = false, mouse_was_down_ = false, was_moving_ = false;
    std::array<float, 2> drag_from_{}, drag_start_{};
    double dpad_held_ = 0;
    std::optional<float> guide_x_, guide_y_;

    assets::HudLayout chosen() const { return layout_ < kBuiltIn ? preset(layout_) : custom_[static_cast<std::size_t>(layout_ - kBuiltIn)]; }
    void apply() const {
        assets::set_hud_layout(chosen());
        assets::set_apt_hud_16_9(area_16_9_);
    }
    void save() {
        storage.set("layout", static_cast<double>(layout_));
        storage.set("snap", snap_);
        storage.set("area_16_9", area_16_9_);
        for (int c = 0; c < kCustom; ++c) storage.set("custom" + std::to_string(c + 1), encode(custom_[c]));
        storage.save();
    }
    static assets::HudElement element(int i) { return static_cast<assets::HudElement>(std::clamp(i, 0, kElements - 1)); }
    // an element's box as the editor shows it, where the work layout puts it: its retail box and what it drew (a measured element: the
    // two together, so a trick display showing only its stance tag keeps its whole box; the others: what it drew, else the retail box)
    std::array<float, 4> box(int i, const assets::HudPlacement& p) const {
        const auto e = element(i);
        auto b = assets::hud_retail_box(e);
        if (const auto drawn = assets::hud_drawn(e)) {
            const auto& d = drawn->box;
            if (!assets::hud_element_info(e).measured) b = d;
            else {
                const float x1 = std::max(b[0] + b[2], d[0] + d[2]), y1 = std::max(b[1] + b[3], d[1] + d[3]);
                b[0] = std::min(b[0], d[0]);
                b[1] = std::min(b[1], d[1]);
                b[2] = x1 - b[0];
                b[3] = y1 - b[1];
            }
        }
        return assets::hud_place_box(e, b, p);
    }

    void open_editor() {
        if (layout_ < kBuiltIn) { target_ = 0; from_ = kLayouts[layout_]; work_ = preset(layout_); }
        else { target_ = layout_ - kBuiltIn; from_.clear(); work_ = custom_[static_cast<std::size_t>(target_)]; }
        raw_ = work_.at;
        editing_ = true;
        dragging_ = was_moving_ = false;
        mouse_was_down_ = true; // a click already down (the menu's) does not grab
        selected_ = 0;
        for (int i = 0; i < kElements; ++i)
            if (const auto d = assets::hud_drawn(element(i)); d && d->now) { selected_ = i; break; } // the first one on screen
        say("Edit Layout: " + std::string(kLayouts[kBuiltIn + target_]) + (from_.empty() ? "" : " from " + from_));
        assets::set_hud_layout(work_);
        publish();
    }
    void close_editor() {
        editing_ = false;
        dragging_ = false;
        assets::set_hud_editor_view({});
        apply();
    }

    // Keeps 24 units of the box on screen; while it is being moved (or sized) snaps its left edge, centre or right edge (top, middle,
    // bottom) to the screen edges, the safe frame (7.5 %, the retail HUD's margin: main.apt k_SafeFrameLeft 96 of 1280) or the middle,
    // within 10 units. The stick / mouse position is kept apart from the snapped one, so a move goes on past a line.
    void place(int i, bool moving) {
        auto& raw = raw_[static_cast<std::size_t>(i)];
        // ==== 16:9 HUD Area ==== the screen's left edge and width here are the HUD's area (the centred 16:9 frame with it on)
        const auto area = assets::hud_area();
        const float left = area[0], w = area[1];
        guide_x_.reset(); guide_y_.reset();
        const auto keep_on_screen = [&](assets::HudPlacement& q) {
            constexpr float keep = 24.f;
            const auto b = box(i, q);
            if (b[0] + b[2] < left + keep) q.x += left + keep - (b[0] + b[2]);
            if (b[0] > left + w - keep) q.x -= b[0] - (left + w - keep);
            if (b[1] + b[3] < keep) q.y += keep - (b[1] + b[3]);
            if (b[1] > 720.f - keep) q.y -= b[1] - (720.f - keep);
        };
        keep_on_screen(raw);
        auto p = raw;
        const auto b = box(i, p);
        if (snap_ && moving) {
            const auto snap_axis = [](float start, float size, std::initializer_list<float> lines, std::optional<float>& guide) {
                float best = 10.f, move = 0.f;
                for (const float line : lines)
                    for (const float at : {start, start + size * .5f, start + size}) {
                        const float d = line - at;
                        if (std::abs(d) < best) { best = std::abs(d); move = d; guide = line; }
                    }
                return move;
            };
            p.x += snap_axis(b[0], b[2], {left, left + .075f * w, left + w * .5f, left + w - .075f * w, left + w}, guide_x_);
            p.y += snap_axis(b[1], b[3], {0.f, 54.f, 360.f, 666.f, 720.f}, guide_y_);
            keep_on_screen(p);
        }
        work_.at[static_cast<std::size_t>(i)] = p;
    }

    void edit(double dt) {
        const auto& pad = game->pad;
        if (game->pressed(kB)) { say("Edit Layout cancelled"); close_editor(); return; }
        if (game->pressed(kA)) {
            custom_[static_cast<std::size_t>(target_)] = work_;
            layout_ = kBuiltIn + target_;
            save();
            say("Edit Layout saved to " + std::string(kLayouts[layout_]));
            close_editor();
            return;
        }
        // another element picked: the last one keeps where it snapped to
        const auto pick = [&](int i) {
            if (i == selected_) return;
            raw_[static_cast<std::size_t>(selected_)] = work_.at[static_cast<std::size_t>(selected_)];
            selected_ = i;
        };
        if (game->pressed(kRightBumper)) { pick((selected_ + 1) % kElements); dragging_ = false; }
        if (game->pressed(kLeftBumper)) { pick((selected_ + kElements - 1) % kElements); dragging_ = false; }
        auto& raw = raw_[static_cast<std::size_t>(selected_)];
        if (game->pressed(kY)) {
            raw = {};
            was_moving_ = false; // (a move that ends here does not keep its old place over the reset)
            say(std::string(assets::hud_element_info(element(selected_)).name) + " back to its retail place");
        }
        if (game->pressed(kX)) { snap_ = !snap_; save(); }
        // the left stick: up to 480 units a second, squared for fine moves near the middle
        const auto stick = [](float v) { const float a = std::abs(v); return a < .24f ? 0.f : std::copysign((a - .24f) / .76f, v); };
        const float sx = stick(pad.move_x), sy = stick(pad.move_y);
        raw.x += static_cast<float>(480.0 * dt) * sx * std::abs(sx);
        raw.y -= static_cast<float>(480.0 * dt) * sy * std::abs(sy);
        // the D-pad: one unit a press, held: 60 a second after 0.3 s
        const int dx = (game->down(kRight) ? 1 : 0) - (game->down(kLeft) ? 1 : 0), dy = (game->down(kDown) ? 1 : 0) - (game->down(kUp) ? 1 : 0);
        if (dx || dy) {
            if (game->pressed(kRight) || game->pressed(kLeft) || game->pressed(kDown) || game->pressed(kUp)) { raw.x += dx; raw.y += dy; dpad_held_ = 0; }
            else if ((dpad_held_ += dt) > .3) { raw.x += static_cast<float>(60.0 * dt) * dx; raw.y += static_cast<float>(60.0 * dt) * dy; }
        } else dpad_held_ = 0;
        // size: RT bigger, LT smaller (x2.5 a second at full pull)
        const float grow = (static_cast<float>(pad.right_trigger) - static_cast<float>(pad.left_trigger)) / 255.f;
        if (std::abs(grow) > .1f) raw.scale = std::clamp(raw.scale * std::exp(grow * .9163f * static_cast<float>(dt)), assets::kHudMinScale, assets::kHudMaxScale);
        // the mouse: a click picks the smallest box under it (the picked one first) and drags it
        if (pad.pointer) {
            const auto [px, py] = *pad.pointer;
            if (pad.pointer_down && !mouse_was_down_) {
                int hit = -1;
                float area = 1e12f;
                for (int i = 0; i < kElements; ++i) {
                    const auto b = box(i, work_.at[static_cast<std::size_t>(i)]);
                    if (px < b[0] || py < b[1] || px > b[0] + b[2] || py > b[1] + b[3]) continue;
                    const float a = i == selected_ ? 0.f : b[2] * b[3];
                    if (a < area) { area = a; hit = i; }
                }
                if (hit >= 0) {
                    pick(hit);
                    dragging_ = true;
                    drag_from_ = {px, py};
                    drag_start_ = {raw_[static_cast<std::size_t>(hit)].x, raw_[static_cast<std::size_t>(hit)].y};
                }
            } else if (pad.pointer_down && dragging_) {
                auto& r = raw_[static_cast<std::size_t>(selected_)];
                r.x = drag_start_[0] + px - drag_from_[0];
                r.y = drag_start_[1] + py - drag_from_[1];
            }
        }
        if (!pad.pointer_down) dragging_ = false;
        mouse_was_down_ = pad.pointer_down;
        // snapping works while the element moves; where it snapped to is kept when the move ends
        const bool moving = sx != 0.f || sy != 0.f || dx || dy || dragging_ || std::abs(grow) > .1f;
        if (was_moving_ && !moving) raw_[static_cast<std::size_t>(selected_)] = work_.at[static_cast<std::size_t>(selected_)];
        was_moving_ = moving;
        for (int i = 0; i < kElements; ++i) {
            if (i == selected_) place(i, moving);
            else work_.at[static_cast<std::size_t>(i)] = raw_[static_cast<std::size_t>(i)];
        }
        assets::set_hud_layout(work_);
        publish();
    }

    void publish() {
        assets::HudEditorView v;
        v.open = true;
        for (int i = 0; i < kElements; ++i) {
            const auto e = element(i);
            const auto drawn = assets::hud_drawn(e);
            v.boxes.push_back({box(i, work_.at[static_cast<std::size_t>(i)]), std::string(assets::hud_element_info(e).name), i == selected_,
                               drawn && drawn->now});
        }
        const auto& p = work_.at[static_cast<std::size_t>(selected_)];
        const auto& name = assets::hud_element_info(element(selected_)).name;
        v.title = std::string(name) + " (" + std::to_string(selected_ + 1) + " of " + std::to_string(kElements) + ")";
        char detail[160];
        std::snprintf(detail, sizeof detail, "%s%s%s   Moved %+d, %+d   Size %d %%   Snap to Edges %s", kLayouts[kBuiltIn + target_],
                      from_.empty() ? "" : ", from ", from_.c_str(), static_cast<int>(std::lround(p.x)), static_cast<int>(std::lround(p.y)),
                      static_cast<int>(std::lround(p.scale * 100.f)), snap_ ? "On" : "Off");
        v.detail = detail;
        v.help = "LB / RB  Pick     Left Stick, D-pad or Mouse  Move     LT / RT (- / +)  Size     Y  Reset     X  Snap     A  Save     B  Cancel";
        v.guide_x = guide_x_;
        v.guide_y = guide_y_;
        // ==== 16:9 HUD Area ==== its edges, when it is not the whole screen
        if (const auto area = assets::hud_area(); area[0] > 0.f) v.area = std::array<float, 2>{area[0], area[0] + area[1]};
        assets::set_hud_editor_view(std::move(v));
    }
};

// ==== Custom Font ==== (assets/custom_fonts.hpp, font_raster.hpp; research/modding/CUSTOM_FONT.md) any font for the game's text.
// User, 2026-12-08: "new mod allow the user to swap in any font and font size they want, the font should bable to load from any font
// type eh ttf otf or any other common standards"; from the questions: every text, a fonts folder and a font dropped on the game, a
// body font and a title font, a HUD size and a menu size. The fonts folder (assets::fonts_dir: the playtest's gamedata\fonts) is
// listed by family name; a font file dropped on the game is copied there and becomes the body font. Storage: body / title (file
// names; title "" = same as the body, "game" = the game's), hud_size / menu_size (percent).
class CustomFont final : public Mod {
public:
    static constexpr int kMinSize = 50, kMaxSize = 150, kSizeStep = 5;

    void start() override {
        body_ = storage.text("body", "");
        title_ = storage.text("title", "");
        hud_ = size_of(storage.number("hud_size", 100));
        menu_ = size_of(storage.number("menu_size", 100));
        std::error_code ec;
        io::create_directories(assets::fonts_dir(), ec); // the folder players put fonts in
        scan(true);
        publish();
        std::vector<std::string> sizes;
        for (int s = kMinSize; s <= kMaxSize; s += kSizeStep) sizes.push_back(std::to_string(s) + "%");
        const auto size_row = [&](std::string title, int& value, const char* key) {
            return selector_row(std::move(title), [sizes] { return sizes; }, [&value] { return (value - kMinSize) / kSizeStep + 1; },
                                [this, &value, key](int i) {
                                    value = std::clamp(kMinSize + (i - 1) * kSizeStep, kMinSize, kMaxSize);
                                    storage.set(key, static_cast<double>(value));
                                    storage.save();
                                    publish();
                                });
        };
        std::vector<assets::HostSettingRow> rows;
        rows.push_back(selector_row("Body Font", [this] { scan(false); return names({"Game Font"}); },
                                    [this] { return index_of(body_, 2); },
                                    [this](int i) { body_ = i <= 1 ? std::string() : fonts_[static_cast<std::size_t>(i - 2)].file; save(); publish(); }));
        rows.push_back(selector_row("Title Font", [this] { scan(false); return names({"Same as Body", "Game Font"}); },
                                    [this] { return title_.empty() ? 1 : title_ == "game" ? 2 : index_of(title_, 3); },
                                    [this](int i) {
                                        title_ = i <= 1 ? std::string() : i == 2 ? std::string("game") : fonts_[static_cast<std::size_t>(i - 3)].file;
                                        save(); publish();
                                    }));
        rows.push_back(size_row("HUD Text Size", hud_, "hud_size"));
        rows.push_back(size_row("Menu Text Size", menu_, "menu_size"));
        assets::HostSettingRow drop;
        drop.title = "Add a font: drop a .ttf, .otf or .woff file on the game";
        drop.label = true;
        rows.push_back(std::move(drop));
        assets::HostSettingRow folder;
        folder.title = "or put it in " + folder_text();
        folder.label = true;
        rows.push_back(std::move(folder));
        screens.push_back(screen("custom-font", "Custom Font", std::move(rows)));
    }
    void stop() override { assets::set_custom_font_request({}); }
    bool file_drop(const fs::path& file) override {
        if (!assets::is_font_file(file)) return false;
        std::error_code ec;
        io::create_directories(assets::fonts_dir(), ec);
        const auto to = assets::fonts_dir() / file.filename();
        if (!io::equivalent(file, to, ec)) io::copy_file(file, to, fs::copy_options::overwrite_existing, ec);
        if (ec) { say("font " + file.filename().string() + " not copied to " + assets::fonts_dir().string() + ": " + ec.message()); return true; }
        body_ = to.filename().string();
        save();
        scan(true);
        publish();
        ++assets::host_settings().values_revision; // an open Custom Font page shows it
        say("font " + body_ + " added and picked as the body font");
        return true;
    }

private:
    struct Font { std::string file, name; };
    std::vector<Font> fonts_;
    std::map<std::string, std::string> family_; // file -> family name, read once
    fs::file_time_type scanned_{};
    std::string body_, title_;
    int hud_ = 100, menu_ = 100;

    static int size_of(double v) {
        const int s = std::isfinite(v) ? static_cast<int>(std::lround(v / kSizeStep)) * kSizeStep : 100;
        return std::clamp(s, kMinSize, kMaxSize);
    }
    std::string folder_text() const {
        const auto text = assets::fonts_dir().string();
        const auto at = lower(text).find("gamedata");
        return at == std::string::npos ? text : text.substr(at);
    }
    // the fonts folder's font files by family name (a family twice: "Name (file)"); again when the folder changed
    void scan(bool force) {
        std::error_code ec;
        const auto dir = assets::fonts_dir();
        const auto time = io::last_write_time(dir, ec);
        if (!force && !ec && time == scanned_) return;
        scanned_ = ec ? fs::file_time_type{} : time;
        fonts_.clear();
        for (io::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_regular_file(ec) || !assets::is_font_file(it->path())) continue;
            const auto file = it->path().filename().string();
            auto found = family_.find(file);
            if (found == family_.end()) found = family_.emplace(file, assets::font_family_name(it->path())).first;
            fonts_.push_back({file, found->second.empty() ? it->path().stem().string() : found->second});
        }
        std::sort(fonts_.begin(), fonts_.end(), [](const Font& a, const Font& b) { return lower(a.name) == lower(b.name) ? a.file < b.file : lower(a.name) < lower(b.name); });
        for (std::size_t i = 0; i < fonts_.size(); ++i)
            for (std::size_t j = 0; j < fonts_.size(); ++j)
                if (i != j && lower(fonts_[i].name) == lower(fonts_[j].name)) { fonts_[i].name += " (" + fonts_[i].file + ")"; break; }
    }
    std::vector<std::string> names(std::initializer_list<const char*> first) const {
        std::vector<std::string> out(first.begin(), first.end());
        for (const auto& f : fonts_) out.push_back(f.name);
        return out;
    }
    // the row's index (1-based) of a font file, the fonts starting at `base`; 1 when it is not in the folder (any more)
    int index_of(const std::string& file, int base) const {
        for (std::size_t i = 0; i < fonts_.size(); ++i) if (fonts_[i].file == file) return base + static_cast<int>(i);
        return 1;
    }
    fs::path path_of(const std::string& file) const {
        if (file.empty() || file == "game") return {};
        for (const auto& f : fonts_) if (f.file == file) return assets::fonts_dir() / f.file;
        return {};
    }
    void save() {
        storage.set("body", body_);
        storage.set("title", title_);
        storage.set("hud_size", static_cast<double>(hud_));
        storage.set("menu_size", static_cast<double>(menu_));
        storage.save();
    }
    void publish() const {
        assets::CustomFontRequest r;
        r.body = path_of(body_);
        r.title = path_of(title_);
        r.title_game = title_ == "game";
        r.hud_size = static_cast<float>(hud_) / 100.f;
        r.menu_size = static_cast<float>(menu_) / 100.f;
        assets::set_custom_font_request(std::move(r));
    }
};

// ==== HUD Style ==== (assets/hud_style.hpp; research/modding/HUD_STYLE.md) Skate 3's, Skate 2's or Skate 1's HUD. User, 2026-12-09:
// "insode hud mods add a section to switch between skate 3/2/1 uis, keep the pause menu skate 3 just the HUD". One of HUD Options'
// mods (beside HUD Colours and Movable HUD). Storage: game ("skate3" / "skate2" / "skate1"). The other games' HUDs are read from the
// player's own Skate 2 / Skate 1 game files (the launcher's settings: config.ini skate2_data / skate1_data); without them the row
// still picks the game, the HUD stays Skate 3's and the page says what is missing.
class HudStyle final : public Mod {
public:
    void start() override {
        game_ = game_of(storage.text("game", "skate3"));
        publish();
        std::vector<assets::HostSettingRow> rows;
        rows.push_back(selector_row("HUD", [] { return std::vector<std::string>{"Skate 3", "Skate 2", "Skate 1"}; },
                                    [this] { return 4 - static_cast<int>(game_); },
                                    [this](int i) {
                                        game_ = static_cast<assets::HudGame>(std::clamp(4 - i, 1, 3));
                                        storage.set("game", key_of(game_));
                                        storage.save();
                                        publish();
                                    }));
        assets::HostSettingRow status;
        status.label = true;
        status.title_now = [this]() -> std::string {
            if (game_ == assets::HudGame::skate3) return "The pause menu and the other menus stay Skate 3's";
            if (!assets::hud_game_available(game_))
                return std::string("Needs your ") + assets::hud_game_name(game_) + " game files (the launcher's settings)";
            if (game_ == assets::HudGame::skate1) return "Skate 1's trick display and timer; the rest stays Skate 3's";
            return "Skate 2's HUD; parts it did not have stay Skate 3's";
        };
        status.title = status.title_now();
        rows.push_back(std::move(status));
        screens.push_back(screen("hud-style", "HUD Style", std::move(rows)));
    }
    void stop() override { assets::set_hud_style(assets::HudGame::skate3); }

private:
    assets::HudGame game_ = assets::HudGame::skate3;
    static assets::HudGame game_of(const std::string& text) {
        if (text == "skate2") return assets::HudGame::skate2;
        if (text == "skate1") return assets::HudGame::skate1;
        return assets::HudGame::skate3;
    }
    static std::string key_of(assets::HudGame game) {
        return game == assets::HudGame::skate2 ? "skate2" : game == assets::HudGame::skate1 ? "skate1" : "skate3";
    }
    void publish() const { assets::set_hud_style(game_); }
};

// ==== Custom Challenges ==== (docs/MODDING.md "Custom Challenges"; the game: tools/deck_viewer/challenge_packs.hpp) the challenges of
// the installed challenge packs (Smokey's Challenges: Smokey's comp menu sessions) in Party Play. User, 2026-12-09: "add them as a optional mod
// thats packed a sce file, build the logic for custom challenges into the game". On: each pack's games are in Party Play's lists under
// the pack's name; off: they are not. The page says which packs are installed.
class CustomChallenges final : public Mod {
public:
    void start() override {
        std::vector<assets::HostSettingRow> rows;
        const auto label = [&](std::function<std::string()> text) {
            assets::HostSettingRow row;
            row.label = true;
            row.title_now = std::move(text);
            row.title = row.title_now();
            rows.push_back(std::move(row));
        };
        label([this]() -> std::string {
            const auto packs = game && game->host.challenge_packs ? game->host.challenge_packs() : std::vector<std::string>{};
            if (packs.empty()) return "No challenge packs installed";
            std::string out = "Packs: ";
            for (std::size_t i = 0; i < packs.size(); ++i) out += (i ? "; " : "") + packs[i];
            return out;
        });
        label([] { return std::string("Their games are in SinglePlayer > Party Play, under each pack's name"); });
        label([] { return std::string("Add a pack: a challenges .sce in the launcher (Import SCE)"); });
        rows.push_back(submenu_row("Challenge Maker", "maker"));
        screens.push_back(screen("custom-challenges", "Custom Challenges", std::move(rows)));
        screens.push_back(maker_screen());
    }
    void stop() override { if (placing_) stop_placing({}); }
    void frame(double dt) override { if (placing_) place_frame(static_cast<float>(dt)); }

private:
    // ==== challenge maker ==== (user, 2026-12-17: "a in game challenge maker that i can make my own session spots 1ups and many and
    // revert maps if i want in game") make, save, play, edit and delete the player's own challenges (tools/deck_viewer/challenge_maker.hpp
    // saves them as the "My Challenges" pack). The spots are where the skater stands when A is pressed. HOST: nothing runs until used.
    struct Kind { const char* type; const char* name; };
    static constexpr std::array<Kind, 4> kKinds{{{"1up", "1 Up"}, {"session_spot", "Session Spot"}, {"manual_spot", "Many (Manual Map)"},
                                                 {"spot_battle", "Revert Map"}}};
    struct Size { const char* name; std::array<float, 3> half; };
    static constexpr std::array<Size, 4> kSizes{{{"Small (8 x 4 x 8 m)", {4.f, 2.f, 4.f}}, {"Medium (16 x 12 x 16 m)", {8.f, 6.f, 8.f}},
                                                 {"Large (32 x 16 x 32 m)", {16.f, 8.f, 16.f}}, {"Huge (64 x 24 x 64 m)", {32.f, 12.f, 32.f}}}};
    modding::ModChallenge draft_;
    std::vector<modding::ModChallenge> saved_;
    int picked_ = 0; // 0: a new challenge, else saved_[picked_ - 1]
    bool delete_armed_ = false;
    std::string status_;

    // ---- Place in World (user, 2026-12-17: "more like the glow painter tho where i can move the camera arround placing things"): the
    // debug camera flies (as the Lamp Editor / Glow Painter), A drops the selected marker where the crosshair hits, its heading the
    // camera's; LB / RB size the spot box along the axis X picks. The markers are drawn in the world (main.cpp maker_show).
    static constexpr std::array<const char*, 3> kMarkers{"Start", "Waiting Spot", "Spot Box"};
    bool placing_ = false, flying_ = false, owns_camera_ = false, placed_ = false, listing_ = false;
    int marker_ = 0; // the side list's row
    float size_held_ = 0.f; // seconds D-pad left / right held (repeats after 0.4 s)

    void start_placing(int marker) {
        placing_ = true;
        flying_ = placed_ = listing_ = false;
        marker_ = marker;
        owns_camera_ = !assets::debug_camera_active();
        assets::request_debug_camera_state(true); // the pause menu closes with it (main.cpp)
        say("place in world");
    }
    void stop_placing(const std::string& to_menu) { // to_menu: the page to open after ("": none)
        placing_ = flying_ = false;
        assets::set_lamp_editor_panel({});
        if (host().maker_show) host().maker_show(nullptr, -1, std::nullopt);
        if (owns_camera_) assets::request_debug_camera_state(false);
        owns_camera_ = false;
        if (!to_menu.empty() && host().maker_menu) host().maker_menu(to_menu);
        shown();
    }
    // The selected marker where the crosshair hits (x, y, z, heading in degrees); nullopt without a camera.
    std::optional<std::array<float, 4>> aimed(int marker) const {
        const auto view = host().camera_view ? host().camera_view() : std::nullopt;
        if (!view) return std::nullopt;
        const auto [x, y, z, fx, fy, fz] = *view;
        std::array<float, 3> at{x + fx * 10.f, y + fy * 10.f, z + fz * 10.f};
        if (const auto hit = host().raycast ? host().raycast({x, y, z}, {fx, fy, fz}, 300.f) : std::nullopt) at = {(*hit)[0], (*hit)[1], (*hit)[2]};
        const float heading = std::abs(fx) + std::abs(fz) > 1e-4f ? std::atan2(fx, fz) * 57.29578f : 0.f;
        if (marker == 2) at[1] += draft_.area_half[1] - 1.f; // the box stands on the ground (1 m below it, so a skater on it is inside)
        return std::array<float, 4>{at[0], at[1], at[2], heading};
    }
    // The side list's rows: the markers, then (not for a 1 Up) the box's three sizes.
    std::vector<std::string> side_rows() const {
        std::vector<std::string> rows{kMarkers[0], kMarkers[1]};
        if (one_up()) return rows;
        rows.push_back(kMarkers[2]);
        const auto& h = draft_.area_half;
        char t[48];
        for (const auto& [name, i] : {std::pair{"Width", 0}, std::pair{"Length", 2}, std::pair{"Height", 1}}) {
            std::snprintf(t, sizeof t, "Box %s   <  %.0f m  >", name, h[static_cast<std::size_t>(i)] * 2.f);
            rows.push_back(t);
        }
        return rows;
    }
    void resize(std::size_t axis, float step) { // axis 0 width, 1 height, 2 length; the box's bottom stays where it was
        auto& h = draft_.area_half;
        const float bottom = draft_.spot ? (*draft_.spot)[1] - h[1] : 0.f;
        h[axis] = std::clamp(h[axis] + step, 1.f, 100.f);
        if (draft_.spot) (*draft_.spot)[1] = bottom + h[1];
        draft_.anywhere = false;
    }
    // Flying: the camera's own controls, A drops the picked row's marker, Y opens the list, B the Challenge Maker page. The list
    // (Y): the camera holds still (a modal panel), D-pad up / down picks, left / right sizes the box, A or Y goes back to flying.
    void place_frame(float dt) {
        if (!assets::debug_camera_active()) { if (flying_) stop_placing({}); return; } // (the camera opens a frame late)
        flying_ = true;
        const auto rows = side_rows();
        const int count = static_cast<int>(rows.size());
        if (marker_ >= count) marker_ = 0;
        const bool was_listing = listing_; // (the A that closes the list drops nothing)
        if (listing_) {
            if (game->pressed(kA) || game->pressed(kY) || game->pressed(kB)) { listing_ = false; placed_ = false; }
            if (game->pressed(kUp) || game->pressed(kDown)) marker_ = (marker_ + (game->pressed(kDown) ? 1 : -1) + count) % count;
            const int size = static_cast<int>(game->down(kRight)) - static_cast<int>(game->down(kLeft));
            if (size && marker_ >= 3) { // repeats after 0.4 s
                const float before = size_held_;
                size_held_ += dt;
                if (before == 0.f || (size_held_ > .4f && std::floor((size_held_ - .4f) / .08f) != std::floor((std::max(before, .4f) - .4f) / .08f)))
                    resize(std::array<std::size_t, 3>{0, 2, 1}[static_cast<std::size_t>(marker_ - 3)], static_cast<float>(size));
            } else size_held_ = 0.f;
        } else {
            if (game->pressed(kB)) { stop_placing("maker"); return; }
            if (game->pressed(kY)) listing_ = true;
        }
        const int drawn = std::min(marker_, 2); // the size rows show the box
        const auto ghost = aimed(drawn);
        if (!was_listing && game->pressed(kA) && ghost) {
            if (drawn == 0) { draft_.start = ghost; draft_.world = host().maker_world ? host().maker_world() : std::string(); }
            else if (drawn == 1) draft_.wait = ghost;
            else { draft_.spot = ghost; draft_.anywhere = false; }
            status_ = std::string(kMarkers[static_cast<std::size_t>(drawn)]) + " placed";
            placed_ = true;
            say(status_ + " at " + at_text(ghost));
        }
        if (host().maker_show) host().maker_show(&draft_, drawn, ghost);

        assets::LampEditorPanel panel;
        panel.title = "Challenge Maker";
        const auto button = [&](int slot, const char* label, const char* glyph) {
            panel.widgets.push_back({{26.f + 147.f * static_cast<float>(slot), 651.f, 139.f, 42.f}, assets::LampEditorWidgetKind::button,
                                     label, {}, glyph, {}, 0.f, false, true});
        };
        if (listing_) {
            panel.modal = true; // the camera holds still (main.cpp)
            panel.side_title = "Place";
            panel.side_items = rows;
            for (std::size_t k = 0; k < 3 && k < panel.side_items.size(); ++k)
                if ((k == 0 ? draft_.start : k == 1 ? draft_.wait : draft_.spot)) panel.side_items[k] += "  (placed)";
            panel.side_selected = marker_;
            panel.detail = marker_ >= 3 ? "D-pad left / right: size" : "D-pad up / down: pick";
            button(0, "Choose", "A");
            button(1, "Back", "B");
        } else {
            panel.detail = "Placing: " + std::string(kMarkers[static_cast<std::size_t>(drawn)]) + (placed_ ? "  /  Placed" : "");
            button(0, "Drop", "A");
            button(1, "Place menu", "Y");
            button(2, "Done", "B");
        }
        assets::set_lamp_editor_panel(std::move(panel));
    }

    const ModHost& host() const { return game->host; }
    void shown() { ++assets::host_settings().values_revision; }
    void reload() {
        saved_ = host().maker_list ? host().maker_list() : std::vector<modding::ModChallenge>{};
        if (picked_ > static_cast<int>(saved_.size())) picked_ = 0;
    }
    bool one_up() const { return draft_.type == "1up"; }
    static std::string at_text(const std::optional<std::array<float, 4>>& s) {
        if (!s) return {};
        char t[64];
        std::snprintf(t, sizeof t, "%.0f, %.0f, %.0f", (*s)[0], (*s)[1], (*s)[2]);
        return t;
    }
    bool save_draft() {
        if (!host().maker_save) { status_ = "Not available here"; return false; }
        const auto saved = host().maker_save(draft_);
        if (saved.empty()) { status_ = "Not saved: " + (draft_.title.empty() ? std::string("give it a name first") : !draft_.start ? std::string("set its start first") : std::string("see the log")); return false; }
        draft_.id = saved;
        reload();
        for (std::size_t i = 0; i < saved_.size(); ++i) if (saved_[i].id == saved) picked_ = static_cast<int>(i) + 1;
        status_ = "Saved \"" + draft_.title + "\": in Party Play under My Challenges";
        say("saved " + saved);
        return true;
    }
    assets::HostSettingRow action(std::function<std::string()> title, std::function<void()> act) {
        assets::HostSettingRow row;
        row.title_now = std::move(title);
        row.title = row.title_now();
        row.activate = [this, act] { act(); shown(); };
        return row;
    }
    assets::HostSettingsScreen maker_screen() {
        std::vector<assets::HostSettingRow> rows;
        reload();
        auto pick = selector_row("Challenge", [this] {
            std::vector<std::string> v{"New Challenge"};
            for (const auto& c : saved_) v.push_back(c.title);
            return v;
        }, [this] { return picked_ + 1; }, [this](int i) {
            picked_ = i - 1;
            draft_ = picked_ > 0 && picked_ <= static_cast<int>(saved_.size()) ? saved_[static_cast<std::size_t>(picked_ - 1)] : modding::ModChallenge{};
            delete_armed_ = false;
            status_.clear();
            shown();
        });
        rows.push_back(std::move(pick));
        assets::HostSettingRow name;
        name.title = "Name";
        name.text = [this] { return draft_.title.empty() ? std::string("(none)") : draft_.title; };
        name.typed_initial = [this] { return draft_.title; };
        name.typed = [this](const std::string& t) { draft_.title = t; status_.clear(); shown(); };
        name.max_length = 40;
        rows.push_back(std::move(name));
        rows.push_back(selector_row("Type", [] {
            std::vector<std::string> v;
            for (const auto& k : kKinds) v.push_back(k.name);
            return v;
        }, [this] {
            for (std::size_t i = 0; i < kKinds.size(); ++i) if (draft_.type == kKinds[i].type) return static_cast<int>(i) + 1;
            return 1;
        }, [this](int i) { draft_.type = kKinds[static_cast<std::size_t>(i - 1)].type; shown(); }));
        rows.push_back(action([this] { return draft_.start ? "Start: " + at_text(draft_.start) + " (A: move it here)" : std::string("Set Start Here"); }, [this] {
            const auto here = host().maker_here ? host().maker_here() : std::nullopt;
            if (!here) { status_ = "No skater to take the spot from"; return; }
            draft_.start = here;
            draft_.world = host().maker_world ? host().maker_world() : std::string();
            status_ = "Start set in " + draft_.world;
        }));
        rows.push_back(action([this] { return draft_.wait ? "Waiting Spot: " + at_text(draft_.wait) + " (A: move it here)" : std::string("Set Waiting Spot Here (now: the start)"); }, [this] {
            if (const auto here = host().maker_here ? host().maker_here() : std::nullopt) { draft_.wait = here; status_ = "Waiting spot set"; }
        }));
        rows.push_back(action([this] {
            if (one_up()) return std::string("Spot: a 1 Up scores anywhere");
            return draft_.spot ? "Spot Centre: " + at_text(draft_.spot) + " (A: move it here)" : std::string("Set Spot Centre Here (now: the start)");
        }, [this] {
            if (one_up()) return;
            if (const auto here = host().maker_here ? host().maker_here() : std::nullopt) { draft_.spot = here; status_ = "Spot centre set"; }
        }));
        rows.push_back(action([] { return std::string("Place in World (fly the camera, Y: what to place, A drops)"); }, [this] { start_placing(0); }));
        rows.push_back(selector_row("Spot Size", [this] {
            std::vector<std::string> v{"Anywhere"};
            for (const auto& z : kSizes) v.push_back(z.name);
            const auto& h = draft_.area_half;
            char custom[64]; // a size made with Place in World's LB / RB
            std::snprintf(custom, sizeof custom, "Custom (%.0f x %.0f x %.0f m)", h[0] * 2.f, h[1] * 2.f, h[2] * 2.f);
            v.push_back(custom);
            return v;
        }, [this] {
            if (draft_.anywhere) return 1;
            for (std::size_t i = 0; i < kSizes.size(); ++i) if (draft_.area_half == kSizes[i].half) return static_cast<int>(i) + 2;
            return static_cast<int>(kSizes.size()) + 2;
        }, [this](int i) {
            draft_.anywhere = i == 1;
            if (i >= 2 && i < static_cast<int>(kSizes.size()) + 2) draft_.area_half = kSizes[static_cast<std::size_t>(i - 2)].half;
            shown();
        }));
        static constexpr std::array<int, 16> kTimes{0, 10, 15, 20, 25, 30, 40, 45, 60, 75, 90, 120, 180, 240, 300, 600}; // seconds, 0: the game's own
        rows.push_back(selector_row("Time Limit", [] {
            std::vector<std::string> v;
            for (const int t : kTimes) v.push_back(t ? std::to_string(t) + " s" : std::string("The game's own"));
            return v;
        }, [this] {
            for (std::size_t i = 0; i < kTimes.size(); ++i) if (static_cast<int>(draft_.time_limit) == kTimes[i]) return static_cast<int>(i) + 1;
            return 1;
        }, [this](int i) { draft_.time_limit = kTimes[static_cast<std::size_t>(i - 1)]; shown(); }));
        rows.push_back(action([] { return std::string("Save"); }, [this] { save_draft(); }));
        rows.push_back(action([] { return std::string("Save and Play"); }, [this] {
            if (!save_draft()) return;
            if (!host().maker_play || !host().maker_play(draft_.id)) status_ = "Saved, but it cannot be played here (its world's map is missing?)";
        }));
        rows.push_back(action([this] { return delete_armed_ ? std::string("Delete: press A again to delete it") : std::string("Delete"); }, [this] {
            if (draft_.id.empty()) { status_ = "Not saved yet"; return; }
            if (!delete_armed_) { delete_armed_ = true; return; }
            delete_armed_ = false;
            if (host().maker_delete && host().maker_delete(draft_.id)) { status_ = "Deleted \"" + draft_.title + "\""; say("deleted " + draft_.id); draft_ = {}; picked_ = 0; reload(); }
            else status_ = "Could not delete it";
        }));
        assets::HostSettingRow note;
        note.label = true;
        note.title_now = [this] { return status_.empty() ? std::string("Set ... Here: where your skater stands. Place in World: fly and drop them") : status_; };
        note.title = note.title_now();
        rows.push_back(std::move(note));
        return screen("maker", "Challenge Maker", std::move(rows));
    }
};

// ==== trick packs ==== (docs/MODDING.md "Trick packs") the tricks of the trick packs installed (a tricks .sce): the game reads the packs at launch (main.cpp
// trick_pack.hpp) and plays their tricks while this mod runs. Off: every flick is the game's own.
class TrickPacks final : public Mod {
public:
    void start() override {
        std::vector<assets::HostSettingRow> rows;
        const auto label = [&](std::function<std::string()> text) {
            assets::HostSettingRow row;
            row.label = true;
            row.title_now = std::move(text);
            row.title = row.title_now();
            rows.push_back(std::move(row));
        };
        label([this]() -> std::string {
            const auto packs = game && game->host.trick_packs ? game->host.trick_packs() : std::vector<std::string>{};
            if (packs.empty()) return "No trick packs installed (or the mod was off at launch)";
            std::string out = "Packs: ";
            for (std::size_t i = 0; i < packs.size(); ++i) out += (i ? "; " : "") + packs[i];
            return out;
        });
        label([this] { return game && game->host.trick_packs_how ? game->host.trick_packs_how() : std::string(); });
        label([] { return std::string("Add a pack: a tricks .sce in the launcher (Import SCE)"); });
        screens.push_back(screen("trick-packs", "Trick Packs", std::move(rows)));
    }
    void stop() override {}
};

// ==== PB Leaderboard ==== (user, 2026-12-11: "want a PB leaderboard, so basically it shows a list of all the scores youve got on that
// session") every score a run of yours gets in Party Play and online, kept in data_dir/pbs.txt (main.cpp writes it), the best first, with
// the demos saved of the runs; the overlay (viewer/examples/pb_overlay.hpp) opens with Tab while you skate, the PBs row of the Party Play
// and online pause menus, the Party Play map's PBs list, or this page's first row.
class PbLeaderboard final : public Mod {
public:
    void start() override {
        std::vector<assets::HostSettingRow> rows;
        assets::HostSettingRow open;
        open.title = "Open PB Leaderboard";
        open.activate = [this] {
            pb_leaderboard_control().open_requested = true;
            say("leaderboard asked for");
        };
        rows.push_back(std::move(open));
        // (user, 2026-12-11: "a compare against ghost would be sick, and maybe a setting to auto demo a pb would be cool") the game reads
        // these from the storage at each run (main.cpp, pb::setting): "ghost" and "auto_demo", both on unless switched off
        const auto flag_row = [&](std::string title, std::string key) {
            rows.push_back(toggle_row(std::move(title), [this, key] { storage.load(); return storage.flag(key, true); },
                                      [this, key](bool on) { storage.load(); storage.set(key, on); storage.save(); say(key + (on ? " on" : " off")); }));
        };
        flag_row("PB Ghost", "ghost");
        flag_row("Auto Save PB Demos", "auto_demo");
        const auto label = [&](std::string text) {
            assets::HostSettingRow row;
            row.label = true;
            row.title = std::move(text);
            rows.push_back(std::move(row));
        };
        // (user, 2026-12-11: "you made it so you literally cant see it on the screen": the panel is as wide as its widest row, so the
        // notes stay as short as the other mods' pages')
        label("Tab while you skate opens it, or PBs in the pause menu");
        label("PB Ghost: your best run skates beside you, see-through");
        label("in Party Play and on your online turns (only you see it)");
        label("Auto Save PB Demos: a new PB saves its run as a demo");
        label("in Load Demo > PBs, named after the game and the score");
        label("F10 right after a run saves its demo beside its score");
        screens.push_back(screen("pb-leaderboard", "PB Leaderboard", std::move(rows)));
    }
    void stop() override {}
};

// ==== plugins ==== a mod from an installed pack (PackMod): its page is its own rows, each a choice between named values, the pick kept
// in its storage (`<key>` = the 0-based index) and handed to the pack's code (PackMod::changed) at the start and on every change.
class PackModRunner final : public Mod {
public:
    explicit PackModRunner(PackMod spec) : spec_(std::move(spec)) {}
    void start() override {
        std::vector<assets::HostSettingRow> rows;
        for (const auto& s : spec_.settings) {
            if (s.values.empty()) continue;
            const std::string key = s.key;
            const int count = static_cast<int>(s.values.size()), fallback = std::clamp(s.default_index, 0, count - 1);
            const auto get = [this, key, count, fallback] {
                return std::clamp(static_cast<int>(std::lround(storage.number(key, fallback))), 0, count - 1);
            };
            if (spec_.changed) spec_.changed(key, get());
            rows.push_back(selector_row(s.title, [values = s.values] { return values; }, [get] { return get() + 1; }, [this, key](int index) {
                storage.set(key, static_cast<double>(index - 1));
                storage.save();
                if (spec_.changed) spec_.changed(key, index - 1);
            }));
        }
        if (!rows.empty()) screens.push_back(screen("main", spec_.info.name, std::move(rows)));
    }
    void stop() override {}

private:
    PackMod spec_;
};

struct Entry {
    ModInfo info;
    std::unique_ptr<Mod> (*make)();
};
template <class T> std::unique_ptr<Mod> make_mod() { return std::make_unique<T>(); }
// In menu order (by id, as the installed folders were listed).
const std::vector<Entry>& entries() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> out;
        const auto add = [&](const char* id, const char* key, const char* name, const char* version, const char* description, std::unique_ptr<Mod> (*make)(),
                             bool default_on = true) {
            ModInfo info;
            info.default_on = info.enabled = default_on;
            info.id = id;
            info.config_key = key;
            info.name = name;
            info.version = version;
            info.author = "Skate 3 Community Edition";
            info.description = description;
            out.push_back({std::move(info), make});
        };
        add("christmas", "christmas", "Christmas", "1.1.0",
            "Christmas trees and strings of hanging lights around Port Carverton, from the Christmas pack (Christmas.sce): its trees, "
            "bulbs and where each one stands.",
            make_mod<Christmas>);
        add("clean-replays", "clean_replays", "Clean Replays", "1.0.0",
            "Hides the Show LS prompt when the replay interface is hidden. Click the left stick to bring the controls back.",
            make_mod<CleanReplays>);
        add("custom-challenges", "custom_challenges", "Custom Challenges", "1.0.0",
            "The challenges of the challenge packs you install (a challenges .sce in the launcher, e.g. Smokey's Challenges: the comp menu's "
            "sessions by Smokey and Wispp): in SinglePlayer > Party Play, each pack's games under its name, played on the game's own "
            "rules at their spots with their turn times. Off: Party Play lists only the game's own challenges.",
            make_mod<CustomChallenges>);
        add("custom-font", "custom_font", "Custom Font", "1.0.0",
            "Any font for the game's text: menus, the HUD, popups and the online name tags. Drop a .ttf, .otf, .ttc, .woff or .woff2 file "
            "on the game (it is copied into the fonts folder) or put it in gamedata\\fonts, then pick a Body Font and a Title Font (the big "
            "headings) and the HUD and menu text sizes (50% to 150%) in Game Settings > Mods > Custom Font.",
            make_mod<CustomFont>);
        add("custom-logos", "custom_logos", "Custom Logos", "1.1.0",
            "Your own PNG, JPEG, GIF and MP4 graphics on shirts, decks, hats and the grip: drop them on the game while Edit Skater is open, "
            "then pick them under Custom Logos. GIFs and MP4s (H.264, or AV1 with Windows' AV1 Video Extension) play. The pictures are "
            "tattoos too (Custom Tattoos), and other players online see them. Also adds Control Settings > Mouse Lock.",
            make_mod<CustomLogos>);
        add("graphics-overhaul", "graphics_overhaul", "Graphics Overhaul", "1.13.0",
            "Dynamic lighting and shadows, custom HDRI skies (drop an .hdr or .exr on the game), street lamps that light up at night, live "
            "reflections, a sea shader for the harbours, skin that scatters light, challenge arrows as glowing neon tubes, a street lamp "
            "and spotlight editor, and fog and light bloom. Game Settings > Mods > Graphics Overhaul. The Weather mod needs it on.",
            make_mod<GraphicsOverhaul>);
        add("hud-colours", "hud_colours", "HUD Colours", "1.0.0",
            "Recolour the HUD and every menu: text colour, glow colour (a preset, or A to type a hex code) and glow strength (Game Settings > Mods > HUD Colours).", make_mod<HudColours>);
        add("hud-style", "hud_style", "HUD Style", "1.0.0",
            "Skate 3's, Skate 2's or Skate 1's HUD while you skate: Skate 2's whole HUD (trick display, timers, messages, leaderboard and "
            "challenge HUD) or Skate 1's trick display and timer, read from your own Skate 2 / Skate 1 game files (set up in the "
            "launcher). The pause menu and the other menus stay Skate 3's (Game Settings > Mods > HUD Options > HUD Style).",
            make_mod<HudStyle>);
        add("media-controls", "media_controls", "Media Controls", "1.0.0",
            "The game's music controls play your own music: whatever plays in Windows (Spotify, a browser, any app your keyboard's media "
            "keys reach). In the LB quick menu D-pad Left goes back a track and D-pad Right skips to the next one, LB + A plays or "
            "pauses, and the now-playing popup shows the Windows track. The game's own soundtrack is muted while it runs (Game "
            "Settings > Mods > Media Controls). Starts off.",
            make_mod<MediaControls>, false);
        add("movable-hud", "movable_hud", "Movable HUD", "1.0.0",
            "Move and size every part of the gameplay HUD: the trick display, trick analyser, manual meter, timer, score to beat, "
            "leaderboard, 3-2-1, centre messages, S.K.A.T.E. trick column, Hall of Meat score, online event log and voting, FPS counter, "
            "save icon and controller cam. Game Settings > Mods > Movable HUD > Edit Layout: LB / RB pick an element, the left stick, "
            "D-pad or mouse move it, LT / RT size it, Y puts it back, X snaps to the screen edges, A saves. Layouts: Retail, Minimal "
            "and Streamer, and three of your own. 16:9 HUD Area (on) keeps the HUD in the middle 16:9 of a wider screen or window.",
            make_mod<MovableHud>);
        add("party-play-plus", "party_play_plus", "Better Party Play", "2.0.0", // id / config key kept: saved choices and configs stay valid
            "Party Play for 1 to 4 players (1 to start with), with The Legend (your own skater: your look, gestures, stance and style) as every player's first skater. The Party Play setup page also sets the difficulty (Easy, Normal or Hardcore physics), for a 1-Up the round (All Rounds or one round), whether to play the cutscenes, and each player's name (A on a player): the game says the names instead of Player 1 to 4. 1-Up works with one player, there is no 3-2-1 before a run (3-2-1 Countdown brings it back), LB + D-pad Up resets the round, and Press A to Start (on) keeps the ready screen between turns. The cutscenes, the 3-2-1, the ready screen, difficulty and names are kept, and are on Game Settings > Mods > Better Party Play too.", make_mod<PartyPlayPlus>);
        add("pb-leaderboard", "pb_leaderboard", "PB Leaderboard", "1.0.0",
            "Every score you get in Party Play and online, kept for each session (a challenge on a map), the best first, with the demos "
            "of your runs: F10 right after a run saves its demo beside its score, and A on it plays the run. Tab opens it while you skate "
            "(B or Esc closes it; the pad is the list's while it is up), as the pause menu's PBs row (in free skate under Party Play) and the "
            "Party Play map's PBs list do. PB Ghost: your best run skates beside you, see-through, in Party Play and on your online turns "
            "(only you see it). Auto Save PB Demos: a new PB saves its own demo (Load Demo > PBs folder). Both switch on the mod's page.",
            make_mod<PbLeaderboard>);
        add("realistic-mod", "realistic_mod", "Realistic Mod", "1.0.0",
            "Skater XL-style physics for your skater, with the Flick-It controls kept (one stick does the tricks): gravity, pop, push and "
            "top speed, rolling friction, carve, air spin, board weight, landing tolerance, powerslide and manual wobble sliders; trick speed, or the "
            "speed of your flick setting the trick's speed; Manual Catch (let the stick go back to the middle to catch the board); grind "
            "magnetism; the auto revert, air auto-align, grind air assist and auto push assists; the follow camera's height, distance and field of view; "
            "presets: Realistic (where it starts) and Skate 3 Default built in, and your own saved as files (Game Settings > Mods > Realistic "
            "Mod). Demos and TAS runs keep their own settings; online play is always stock. "
            "Starts off.",
            make_mod<RealisticMod>, false);
        add("trick-packs", "trick_packs", "Trick Packs", "1.0.0",
            "New flick tricks from the trick packs you install (a tricks .sce in the launcher). Flick a trick's pattern with the right "
            "stick; with no pack installed every flick is the game's own. Offline only. Off: the game's tricks only.",
            make_mod<TrickPacks>);
        add("weather", "weather", "Weather", "1.1.0",
            "Snow, rain and thunderstorms (lightning, and thunder that comes later the further the strike), cloudy and sunny days, or "
            "Random Weather: another weather every few minutes, snow only now and then. Snow lies and takes your board's tracks and "
            "your footprints, rain soaks the ground into shining puddles and sprays off your wheels, After Rain leaves puddles on dried ground (its own Wetness slider). Needs the Graphics Overhaul on "
            "(greyed out in Game Settings > Mods without it) and the Weather pack. Game Settings > Mods > Weather.",
            make_mod<Weather>);
        // ==== mods list ==== the line under each name in Game Settings > Mods: what its config.ini [mods] comment says (playtest_config.hpp,
        // the launcher's mod card), short enough for two lines of the card
        static const std::map<std::string_view, std::string_view> summaries{
            {"christmas", "Christmas trees and strings of hanging lights around the world, from the Christmas pack."},
            {"clean-replays", "Hides the Show LS prompt while the replay controls are hidden."},
            {"custom-challenges", "The challenge packs' games in Party Play (Smokey's Challenges: the comp menu's sessions as Spot Battles)."},
            {"custom-font", "Any font for the game's text, a title font, and the HUD and menu text sizes."},
            {"custom-logos", "Your own pictures and videos on shirts, decks and hats in Edit Skater."},
            {"graphics-overhaul", "Dynamic lighting and shadows, your own HDRI skies, street lamps at night, fog and bloom."},
            {"hud-colours", "Recolour the HUD and the menus."},
            {"hud-style", "Skate 3's, Skate 2's or Skate 1's HUD while you skate; the menus stay Skate 3's."},
            {"media-controls", "The game's music controls play your own music, whatever plays in Windows."},
            {"movable-hud", "Move and size every part of the gameplay HUD, with layouts of your own."},
            {"party-play-plus", "Party Play for 1 to 4 players with your own skater: solo 1-Up, no 3-2-1, round reset."},
            {"pb-leaderboard", "Every score of each session, the best first, your PB as a ghost and its demo saved: Tab while you skate."},
            {"realistic-mod", "Skater XL-style physics sliders with the Flick-It controls kept."},
            {"trick-packs", "New flick tricks from the trick packs you install (a tricks .sce in the launcher)."},
            {"weather", "Snow, rain and thunderstorms, cloudy and sunny days, or Random Weather."},
        };
        for (auto& e : out)
            if (const auto it = summaries.find(e.info.id); it != summaries.end()) e.info.summary = it->second;
        return out;
    }();
    return list;
}

} // namespace

PbLeaderboardControl& pb_leaderboard_control() { // ==== PB Leaderboard ====
    static PbLeaderboardControl control;
    return control;
}

std::vector<ModInfo> builtin_mods() {
    std::vector<ModInfo> out;
    for (const auto& e : entries()) out.push_back(e.info);
    return out;
}
std::optional<std::string> mod_id(const std::string& name) {
    std::string wanted = lower(name);
    std::replace(wanted.begin(), wanted.end(), '_', '-');
    for (const auto& e : entries()) if (e.info.id == wanted) return e.info.id;
    return std::nullopt;
}

struct ModManager::Impl {
    fs::path data_dir;
    Context game;
    std::vector<ModInfo> mods;
    std::vector<std::unique_ptr<Mod>> running; // in the order of `mods`
    std::map<std::string, bool> launcher;      // the launcher's word per mod id
    std::function<void(const ModInfo&)> on_choice;
    std::vector<std::pair<std::string, bool>> pending; // switches made in the menu, applied at the next frame
    std::vector<assets::HostSettingRow> other_rows;    // ==== Game Settings > Mods > Other ==== the game's own settings (set_other_rows)
    std::vector<assets::HostSettingRow> control_rows;  // the game's own Control Settings rows, before the mods' (set_control_rows)
    std::vector<PackMod> packs;                        // ==== plugins ==== mods from installed packs (add_pack_mod)

    ModInfo* info(const std::string& id) {
        for (auto& m : mods) if (m.id == id) return &m;
        return nullptr;
    }
    Mod* mod(const std::string& id) {
        for (auto& m : running) if (m->id == id) return m.get();
        return nullptr;
    }
    void say(const std::string& s) { game.log.push_back(s); }

    // ---- the player's choices: local/mods.txt lists the mods switched off; the launcher's word (config.ini / --mod) wins over it
    fs::path choices_file() const { return data_dir / "mods.txt"; }
    std::map<std::string, bool> saved_choices() const { // `off <id>` / `on <id>` (a mod that is off by default, switched on)
        std::map<std::string, bool> choices;
        io::ifstream f(choices_file());
        for (std::string line; std::getline(f, line);) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.rfind("off ", 0) == 0) choices[line.substr(4)] = false;
            else if (line.rfind("on ", 0) == 0) choices[line.substr(3)] = true;
        }
        return choices;
    }
    void save_choices() {
        std::error_code ec;
        io::create_directories(data_dir, ec);
        io::ofstream f(choices_file());
        f << "# Mods switched off in Game Settings > Mods (one per line), and mods that are off by default switched on. Every other mod\n"
             "# is as it comes.\n";
        for (const auto& m : mods)
            if (m.enabled != m.default_on) f << (m.enabled ? "on " : "off ") << m.id << '\n';
    }

    void start(ModInfo& info) {
        if (mod(info.id) || (game.host.pack_missing && game.host.pack_missing(info.id))) return;
        std::unique_ptr<Mod> m;
        for (const auto& e : entries())
            if (e.info.id == info.id) { m = e.make(); break; }
        if (!m) // ==== plugins ==== a mod from an installed pack
            for (const auto& p : packs)
                if (p.info.id == info.id) { m = std::make_unique<PackModRunner>(p); break; }
        if (!m) return;
        m->game = &game;
        m->id = info.id;
        m->data_dir = data_dir / "mod-data" / info.id;
        m->storage.file = m->data_dir / "storage.txt";
        m->storage.load();
        m->start();
        for (auto& s : m->screens) s.owner = info.id;
        // kept in the order of `mods`
        const auto at = std::find_if(running.begin(), running.end(), [&](const auto& r) { return r->id > info.id; });
        running.insert(at, std::move(m));
        info.loaded = true;
        say("MOD " + info.id + " " + info.version + " loaded");
    }
    void stop(std::string id, bool reset_engine = true) { // by value: the caller may pass the id of the mod being destroyed
        const auto it = std::find_if(running.begin(), running.end(), [&](const auto& m) { return m->id == id; });
        if (it == running.end()) return;
        if (reset_engine) (*it)->stop();
        running.erase(it);
        if (auto* i = info(id)) i->loaded = false;
    }
    std::string state(const ModInfo& m) const {
        bool on = m.enabled && m.loaded;
        bool switched = false;
        for (auto it = pending.rbegin(); it != pending.rend() && !switched; ++it) if (it->first == m.id) { on = it->second; switched = true; } // this frame
        // ==== performance mode ==== the Graphics Overhaul's look waits while Video Settings > Performance Mode is on (render/host_sky.hpp)
        if (on && m.id == "graphics-overhaul" && render::host_performance_mode()) return "Paused";
        return on ? "On" : "Off";
    }

    // Options > Mods: one `option` row per mod, opening that mod's page (not listed): Enabled
    // (On / Off), the rows of the mod's own screens, Version, and "By <author>" as plain text at the bottom. A screen of the mod that
    // one of its rows opens is a page of its own. Control Settings gets the running mods' control rows. Rebuilt whenever a mod
    // starts or stops, between frames (never from inside a row's callback: the menu is running it).
    void register_mods_screen() {
        game.settings_changed = false;
        auto& reg = assets::host_settings();
        reg.screens.clear();
        reg.control_rows.clear();
        for (const auto& row : control_rows) reg.control_rows.push_back({"core:controls", row}); // the game's own, mods or not
        assets::HostSettingsScreen list;
        list.owner = "core:mods";
        list.id = "mods";
        list.title = "Mods";
        list.listed = false;
        list.mod_list = true; // ==== mods list ==== drawn by the host: cards / icons (host_settings.hpp)
        std::vector<assets::HostSettingsScreen> screens;
        // ==== mods list ==== HUD Options: one entry for HUD Colours and Movable HUD, its page a row opening each one's own page
        assets::HostSettingsScreen hud_options;
        hud_options.owner = "core:mods";
        hud_options.id = "hud-options";
        hud_options.title = "HUD Options";
        hud_options.listed = false;
        std::optional<std::size_t> hud_options_at;
        int hud_options_on = 0;
        for (const auto& m : mods) {
            const std::string id = m.id;
            assets::HostSettingRow entry;
            const std::string shown_state = state(m);
            entry.title = shown_state == "On" ? m.name : m.name + " (Off)";
            entry.opens = "core:mods/" + id;
            entry.card.name = m.name;
            entry.card.description = m.summary.empty() ? m.description : m.summary;
            if (shown_state != "On") entry.card.status = shown_state; // "Off" / "Paused"
            entry.card.game_mod = !m.from_pack; // the game's own mods: the launcher's orange initials tile; a pack's: its picture or grey
            entry.card.icon_file = m.icon_file;
            // ==== weather ==== the Weather mod draws only with the Graphics Overhaul on: without it its entry is greyed out (user,
            // 2026-12-05: "if someone doesnt have the graphics overhaul on tho just make the mod greyed out")
            const auto grey = [&](const std::string& why) {
                entry.title = m.name + " (" + why + ")";
                entry.label = true;
                entry.opens.clear();
                entry.card.status = why;
            };
            if (game.host.pack_missing && game.host.pack_missing(id)) grey(id == "weather" ? "Needs Weather Pack" : "Needs Christmas Pack");
            else if (id == "weather") {
                const auto* overhaul = info("graphics-overhaul");
                if (!overhaul || state(*overhaul) != "On") grey("Needs Graphics Overhaul");
            }
            if (id == "clean-replays") {
                // ==== mods list ==== (user, 2026-12-08: "remove clean replays - remove doesnt need to exist, dont change any code just stop
                // showing it") it runs as before (on unless config.ini says off), only not listed
            } else if (id == "hud-colours" || id == "hud-style" || id == "movable-hud") {
                // ==== mods list ==== (user, 2026-12-08: "merge hud color and movable hud into 1 with a submenu to go between the mod called
                // HUD options") one entry, HUD Options, where HUD Colours is in the list; its page has a row for each mod, opening that mod's
                // own page as before (B from there comes back to HUD Options). ==== HUD Style ==== (user, 2026-12-09: "insode hud mods add
                // a section to switch between skate 3/2/1 uis") the third.
                assets::HostSettingRow row;
                row.title = entry.title; // "HUD Colours", "Movable HUD (Off)"
                row.opens = entry.opens;
                hud_options.rows.push_back(std::move(row));
                if (shown_state == "On") ++hud_options_on;
                if (!hud_options_at) {
                    hud_options_at = list.rows.size();
                    assets::HostSettingRow group;
                    group.title = "HUD Options";
                    group.opens = "core:mods/" + hud_options.id;
                    group.card.name = "HUD Options";
                    group.card.description = "HUD Colours, HUD Style and Movable HUD: recolour the HUD and the menus, Skate 3's, 2's or 1's HUD, move and size every part of the HUD.";
                    list.rows.push_back(std::move(group));
                }
            } else list.rows.push_back(std::move(entry));
            assets::HostSettingsScreen page;
            page.owner = "core:mods";
            page.id = id;
            page.title = m.name;
            page.listed = false;
            assets::HostSettingRow enabled;
            enabled.title = "Enabled";
            enabled.text = [this, id]() -> std::string { const auto* i = info(id); return i ? state(*i) : "Off"; };
            enabled.change = [this, id](int) {
                const auto* i = info(id);
                if (!i) return;
                bool on = i->enabled;
                for (const auto& [pid, pon] : pending) if (pid == id) on = pon;
                pending.emplace_back(id, !on); // applied at the next frame, outside the menu's callback
            };
            page.rows.push_back(std::move(enabled));
            std::vector<assets::HostSettingsScreen> subs;
            if (const auto* r = mod(id)) {
                const std::string prefix = "core:mods/" + id + ".";
                std::set<std::string> targets;
                for (const auto& own : r->screens)
                    for (const auto& row : own.rows)
                        if (row.opens.rfind(prefix, 0) == 0) targets.insert(row.opens.substr(prefix.size()));
                for (const auto& own : r->screens) {
                    if (targets.contains(own.id)) {
                        assets::HostSettingsScreen sub;
                        sub.owner = "core:mods";
                        sub.id = id + "." + own.id;
                        sub.title = own.title;
                        sub.listed = false;
                        sub.rows = own.rows;
                        subs.push_back(std::move(sub));
                    } else for (const auto& row : own.rows) page.rows.push_back(row); // the others: on the mod's own page
                }
                for (const auto& row : r->control_rows) reg.control_rows.push_back({id, row});
            }
            assets::HostSettingRow version;
            version.title = "Version";
            version.text = [v = m.version] { return v; };
            page.rows.push_back(std::move(version));
            assets::HostSettingRow by; // a label row: greyed out, not selectable
            by.title = "By " + m.author;
            by.label = true;
            page.rows.push_back(std::move(by));
            screens.push_back(std::move(page));
            for (auto& sub : subs) screens.push_back(std::move(sub));
        }
        if (hud_options_at) {
            if (hud_options_on == 0) list.rows[*hud_options_at].card.status = "Off"; // both mods off
            screens.push_back(std::move(hud_options));
        }
        if (!other_rows.empty()) { // the game's own settings: one more entry after the mods, a page of its own rows
            assets::HostSettingRow entry;
            entry.title = "Other";
            entry.opens = "core:mods/other";
            entry.card.name = "Other";
            entry.card.description = "The game's own settings: frame rate cap, VSync, input delay, online speed, online physics and more.";
            list.rows.push_back(std::move(entry));
            assets::HostSettingsScreen page;
            page.owner = "core:mods";
            page.id = "other";
            page.title = "Other";
            page.listed = false;
            page.columns = 2; // two settings to a line, drawn by the host (OptionsScreen::grid)
            page.rows = other_rows;
            screens.push_back(std::move(page));
        }
        { // test aid (HOST): SKATE3_TEST_BLANK_MODS=<rows> makes the Mods list N rows with no text and no title: the retail panel's art, for a picture of it
            char* env = nullptr;
            std::size_t env_size = 0;
            const int blank = _dupenv_s(&env, &env_size, "SKATE3_TEST_BLANK_MODS") == 0 && env ? std::atoi(env) : 0;
            std::free(env);
            if (blank > 0) {
                list.title = " ";
                list.mod_list = false; // the retail list movie, not the host's cards
                list.rows.clear();
                for (int i = 0; i < blank; ++i) {
                    assets::HostSettingRow row;
                    row.title = " ";
                    row.opens = "core:mods/other"; // an `option` row (all-label rows make the movie's cursor search recurse)
                    list.rows.push_back(std::move(row));
                }
            }
        }
        reg.screens.push_back(std::move(list));
        for (auto& s : screens) reg.screens.push_back(std::move(s));
        ++reg.revision;
    }
};

ModManager::ModManager(fs::path data_dir) : impl_(std::make_unique<Impl>()) {
    impl_->data_dir = std::move(data_dir);
    impl_->mods = builtin_mods();
    // The player's mod files moved from private/ to local/ (the profile and caches' folder): copy an old copy over once.
    if (impl_->data_dir == fs::path("local")) {
        std::error_code ec;
        const fs::path old = "private";
        for (const char* name : {"mods.txt", "mod-data"})
            if (fs::exists(old / name, ec) && !fs::exists(impl_->data_dir / name, ec)) {
                fs::create_directories(impl_->data_dir, ec);
                fs::copy(old / name, impl_->data_dir / name, fs::copy_options::recursive, ec);
                impl_->say(std::string("MODS copied ") + (old / name).generic_string() + " to " + (impl_->data_dir / name).generic_string() +
                           (ec ? " (failed: " + ec.message() + ")" : ""));
            }
    }
}
ModManager::~ModManager() {
    // The engine keeps what the mods set: the next scene's manager applies the same settings again (no flash of the retail look).
    while (!impl_->running.empty()) impl_->stop(impl_->running.back()->id, false);
    auto& reg = assets::host_settings();
    reg.screens.clear();
    reg.control_rows.clear();
    ++reg.revision;
}
void ModManager::set_host(ModHost host) { impl_->game.host = std::move(host); }
void ModManager::set_launcher_choice(const std::string& id, bool enabled) { impl_->launcher[id] = enabled; }
void ModManager::set_other_rows(std::vector<assets::HostSettingRow> rows) { impl_->other_rows = std::move(rows); }
void ModManager::set_control_rows(std::vector<assets::HostSettingRow> rows) { impl_->control_rows = std::move(rows); }
void ModManager::on_choice(std::function<void(const ModInfo&)> saved) { impl_->on_choice = std::move(saved); }
void ModManager::add_pack_mod(PackMod pack) {
    if (pack.info.id.empty() || impl_->info(pack.info.id)) return;
    pack.info.enabled = pack.info.default_on;
    pack.info.loaded = false;
    pack.info.from_pack = true; // ==== mods list ==== an installed mod's card
    const auto at = std::find_if(impl_->mods.begin(), impl_->mods.end(), [&](const ModInfo& m) { return m.id > pack.info.id; });
    impl_->mods.insert(at, pack.info); // in menu order (by id), as the built-in mods
    impl_->packs.push_back(std::move(pack));
}
const std::vector<ModInfo>& ModManager::mods() const { return impl_->mods; }
bool ModManager::is_running(const std::string& id) const {
    return std::any_of(impl_->running.begin(), impl_->running.end(), [&](const auto& m) { return m->id == id; });
}
std::vector<std::string> ModManager::take_log() { return std::exchange(impl_->game.log, {}); }

void ModManager::load_all() {
    const auto saved = impl_->saved_choices();
    for (auto& m : impl_->mods) {
        const auto word = impl_->launcher.find(m.id);
        const auto choice = saved.find(m.id);
        m.enabled = word != impl_->launcher.end() ? word->second : choice != saved.end() ? choice->second : m.default_on;
        if (m.enabled) impl_->start(m);
        else {
            impl_->stop(m.id);
            // Off at start: the engine is at retail for what the mod owns (nothing is left over from a scene where it was on).
            for (const auto& e : entries())
                if (e.info.id == m.id) { auto idle = e.make(); idle->game = &impl_->game; idle->id = m.id; idle->stop(); }
            impl_->say("MOD " + m.id + " is switched off" + (word != impl_->launcher.end() ? " (the launcher's setting)" : ""));
        }
    }
    impl_->register_mods_screen();
}

void ModManager::set_enabled(const std::string& id, bool enabled) {
    auto* m = impl_->info(id);
    if (!m) return;
    m->enabled = enabled;
    impl_->launcher.erase(id); // the player's own switch replaces the launcher's word from here on
    impl_->save_choices();
    if (enabled) impl_->start(*m);
    else impl_->stop(id);
    impl_->say(std::string("MOD ") + id + (enabled ? " switched on" : " switched off"));
    if (impl_->on_choice) impl_->on_choice(*m);
    impl_->register_mods_screen();
}

void ModManager::frame(double dt, const ModPad& pad) {
    // switches made in the menu (applied here, outside its callbacks; the last one for a mod wins)
    for (const auto pending = std::exchange(impl_->pending, {}); const auto& [id, on] : pending)
        if (const auto* i = impl_->info(id); i && i->enabled != on) set_enabled(id, on);
    impl_->game.pad = pad;
    for (const auto& m : impl_->running) m->frame(dt);
    if (impl_->game.settings_changed) impl_->register_mods_screen();
    impl_->game.previous_pad = pad;
}

bool ModManager::file_drop(const fs::path& path) {
    for (const auto& m : impl_->running)
        if (m->file_drop(path)) return true;
    return false;
}

} // namespace skate3::modding
