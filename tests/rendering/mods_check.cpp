// HOST check: the built-in Community Edition mods (docs/MODDING.md) against the real front end, with no window or GPU:
//  - the built-in mods start with nothing on disk and their defaults reach the engine;
//  - Options > Mods: direct access to mod pages, and mod control rows under Control Settings;
//  - HUD Colours (rows -> the HUD palette, saved values), Graphics Overhaul (rows -> the renderer, the .hdr drop import, the debug
//    camera combo, the street lamp lists built into the game and the player's own), Custom Logos (the picker switch, the mouse
//    lock, PNG drops outside Edit Skater);
//  - Options > Mods > Enabled: switching a mod off undoes what it set, on restores it from its saved values;
//  - the launcher's word (config.ini [mods] / --mod) wins over the saved choice at start.
// Run with the working directory set to a folder with the front end's game data; it writes only to its temporary folder.
#include "../../viewer/examples/pause_menu_host.hpp"
#include "skate3/assets/cas_sources.hpp"
#include "skate3/assets/apt_renderer.hpp"
#include "skate3/assets/custom_fonts.hpp"
#include "skate3/assets/fe_format.hpp"
#include "skate3/assets/host_graphics.hpp"
#include "skate3/assets/host_settings.hpp"
#include "skate3/assets/local_cas_graphics.hpp"
#include "skate3/assets/mod_icons.hpp"
#include "skate3/modding/mod_manager.hpp"
#include "skate3/modding/realistic_mod.hpp"
#include "skate3/modding/windows_media.hpp"
#include "skate3/render/host_sky.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>
using namespace skate3;
namespace fs = std::filesystem;
static void check(bool value, const std::string& message) { if (!value) throw std::runtime_error(message); std::cout << "ok  " << message << std::endl; }
static std::string narrow(const std::u16string& s) { std::string o; for (auto c : s) o += c < 128 ? static_cast<char>(c) : '?'; return o; }
static void texts(const assets::AptInstance& at, std::vector<std::u16string>& out) {
    if (!at.visible()) return;
    if (at.is_text() && !at.text().empty()) out.push_back(at.text());
    at.for_each_child([&](const assets::AptInstance& c) { texts(c, out); });
}
static void write(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream(p, std::ios::binary) << text;
}
static std::string read(const fs::path& p) { std::ifstream f(p, std::ios::binary); return std::string(std::istreambuf_iterator<char>(f), {}); }
// A flat 8 x 4 Radiance .hdr: blue above, grey below.
static std::string make_hdr() {
    std::string s = "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 4 +X 8\n";
    for (int y = 0; y < 4; ++y)
        for (int x = 0; x < 8; ++x) { const char px[4] = {y < 2 ? '\x40' : '\x60', y < 2 ? '\x60' : '\x60', y < 2 ? '\x7f' : '\x60', '\x81'}; s.append(px, 4); }
    return s;
}
// A loaded map called `district` with `heads` detected lamp heads (what debug_viewer.cpp publishes when a map loads).
static void load_district(const std::string& district, std::size_t heads) {
    auto lamps = std::make_shared<render::HostLamps>();
    lamps->district = district;
    for (std::size_t i = 0; i < heads; ++i) lamps->heads.push_back({static_cast<float>(i) * 10.f, 5.f, 0.f});
    lamps->lights = render::group_lamp_heads(lamps->heads);
    render::set_host_lamps(std::move(lamps));
}

int main() {
    const fs::path root = fs::temp_directory_path() / "skate3_mods_check";
    std::error_code ec;
    fs::remove_all(root, ec);
    const fs::path priv = root / "local";
    const auto cleanup = [&] {
        assets::set_apt_hud_palette({});
        assets::set_host_graphics({});
        assets::set_local_cas_graphics_enabled(false);
        render::set_host_lamps(nullptr);
        render::set_host_lamp_override(nullptr);
        assets::host_graphics_tick();
        fs::remove_all(root, ec);
    };
    try {
        fs::create_directories(root);
        {
            const auto all = modding::builtin_mods();
            // (id, config key, on by default) in the menu's order (by id)
            struct Expected { const char* id; const char* key; bool on; };
            constexpr Expected expected[] = {
                {"christmas", "christmas", true}, {"clean-replays", "clean_replays", true}, {"custom-challenges", "custom_challenges", true},
                {"custom-font", "custom_font", true}, {"custom-logos", "custom_logos", true}, {"graphics-overhaul", "graphics_overhaul", true},
                {"hud-colours", "hud_colours", true}, {"hud-style", "hud_style", true}, {"media-controls", "media_controls", false},
                {"movable-hud", "movable_hud", true}, {"party-play-plus", "party_play_plus", true}, {"pb-leaderboard", "pb_leaderboard", true},
                {"realistic-mod", "realistic_mod", false}, {"trick-packs", "trick_packs", true},
                {"weather", "weather", true}};
            bool ids = all.size() == std::size(expected), keys = ids, defaults = ids;
            for (std::size_t i = 0; ids && i < all.size(); ++i) {
                ids = ids && all[i].id == expected[i].id;
                keys = keys && all[i].config_key == expected[i].key;
                defaults = defaults && all[i].default_on == expected[i].on;
            }
            check(ids, "the game has fifteen built-in mods (Regular Board Catch and the Skater Trail taken out 2026-12-08, HUD Style and Custom "
                       "Challenges in 2026-12-09, PB Leaderboard 2026-12-11, Trick Packs 2026-12-16)");
            check(keys, "each has its on / off key for the launcher's config.ini");
            check(defaults, "every mod starts on but Media Controls and the Realistic Mod");
            check(modding::mod_id("Graphics_Overhaul") == std::optional<std::string>("graphics-overhaul") && !modding::mod_id("nope"),
                  "--mod takes a mod's id or its config key, any case");
        }
        { // ==== christmas ==== the placements file and the hanging wire (skate3/modding/christmas.hpp)
            namespace xm = modding::christmas;
            std::vector<std::string> problems;
            const auto read = xm::parse("format 1\nworld University\ntree 1 2 3 45 1.5\nlights warm\npin 0 5 0\npin 10 5 0 1.02 # a wire\n"
                                        "pin 12 5 0\nlights nonsense\npin 0 0 0\nbogus line\nworld DownTown\ntree 4 5 6\n", &problems);
            check(read && read->worlds.size() == 2 && read->find("University") && read->find("University")->trees.size() == 1 &&
                      read->find("University")->trees[0].yaw == 45.f && read->find("University")->trees[0].scale == 1.5f &&
                      read->find("University")->strings.size() == 2 && read->find("University")->strings[0].colours == xm::Colours::warm &&
                      read->find("University")->strings[0].pins.size() == 3 && read->find("University")->strings[0].pins[1].slack == 1.02f &&
                      read->find("University")->strings[0].pins[2].slack == xm::kDefaultSlack && read->find("DownTown")->trees[0].scale == 1.f,
                  "a placements file gives each world its trees and strings of lights, pin by pin");
            check(problems.size() == 2, "an unknown colour and an unknown line are reported, the rest is read");
            check(!xm::parse("format 2\nworld X\n"), "a file of another format is not read as placements");
            const auto again = xm::parse(xm::write(*read));
            check(again && xm::write(*again) == xm::write(*read), "written placements read back the same");
            const auto wire = xm::catenary({0.f, 5.f, 0.f}, {10.f, 5.f, 0.f}, 1.02f, 400);
            float length = 0.f, lowest = 5.f;
            for (std::size_t i = 1; i < wire.size(); ++i) {
                const float dx = wire[i][0] - wire[i - 1][0], dy = wire[i][1] - wire[i - 1][1];
                length += std::sqrt(dx * dx + dy * dy);
                lowest = std::min(lowest, wire[i][1]);
            }
            check(wire.front()[1] == 5.f && wire.back()[1] == 5.f && std::abs(length - 10.2f) < .01f && std::abs(lowest - 4.128f) < .01f,
                  "a wire 2 % longer than its 10 m span hangs from both pins with its length, 0.87 m deep in the middle");
            const auto uneven = xm::catenary({0.f, 5.f, 0.f}, {10.f, 8.f, 0.f}, 1.02f, 64);
            check(std::abs(uneven.back()[1] - 8.f) < 1e-4f && uneven[32][1] < 6.5f, "a wire between pins of different heights still meets both");
            check(xm::along(wire, .3f).size() == 34, "bulbs hang every 30 cm along the wire");
        }

        std::vector<fs::path> imported_logos;
        std::vector<std::pair<std::string, bool>> choices;
        bool hide_show_prompt = false;
        std::array<float, 6> editor_camera{0.f, 5.f, 0.f, 0.f, 0.f, 1.f};
        std::optional<float> wall_z;
        assets::set_fonts_dir(root / "fonts"); // ==== Custom Font ==== its fonts folder (the playtest's gamedata\fonts)
        modding::ModManager mm(priv);
        mm.set_host({[] { return false; }, [&](const fs::path& p) { imported_logos.push_back(p); return true; },
                     [&] { return std::optional{editor_camera}; },
                     [&](std::array<float,3> from, std::array<float,3> dir, float reach) -> std::optional<std::array<float,6>> {
                         if (!wall_z || std::abs(dir[2]) < 1e-4f) return std::nullopt;
                         const float depth = (*wall_z - from[2]) / dir[2];
                         if (depth < 0.f || depth > reach) return std::nullopt;
                         return std::array<float,6>{from[0] + depth*dir[0], from[1] + depth*dir[1], *wall_z, 0.f, 0.f, 1.f};
                     },
                     [&](bool hidden) { hide_show_prompt = hidden; }, {},
                     [](float x,float y,float) -> std::optional<modding::ModPaintPick> {
                         return modding::ModPaintPick{x < 600.f ? "downtown/neon-sign" : "downtown/wall",
                                                      {x/600.f,y/420.f},false};
                     }});
        mm.on_choice([&](const modding::ModInfo& m) { choices.emplace_back(m.id, m.enabled); });
        // ==== debug camera ==== the game's own Control Settings > Debug Camera (main.cpp set_control_rows), mods or not
        bool game_debug_camera = false;
        {
            assets::HostSettingRow row;
            row.title = "Debug Camera";
            row.text = [&] { return std::string(game_debug_camera ? "On" : "Off"); };
            row.number = [] { return 0; };
            row.change = [&](int) { game_debug_camera = !game_debug_camera; };
            mm.set_control_rows({row});
        }
        mm.load_all();
        for (const auto& line : mm.take_log()) std::cout << "    " << line << '\n';
        const auto info = [&](const std::string& id) -> const modding::ModInfo& {
            for (const auto& m : mm.mods()) if (m.id == id) return m;
            throw std::runtime_error("no mod " + id);
        };
        auto pump = [&] { mm.frame(1. / 60., {}); for (const auto& line : mm.take_log()) std::cout << "    " << line << '\n'; };
        check(info("hud-colours").loaded && info("graphics-overhaul").loaded && info("custom-logos").loaded &&
              info("clean-replays").loaded && hide_show_prompt, "the built-in mods start with nothing saved");
        // ---- a mod that starts off (Media Controls): on is saved as an on line, survives a new start, off leaves nothing
        check(!info("media-controls").enabled && !info("media-controls").loaded && !mm.is_running("media-controls") &&
                  !info("media-controls").default_on,
              "Media Controls is off with nothing saved");
        mm.set_enabled("media-controls", true);
        check(mm.is_running("media-controls") && read(priv / "mods.txt").find("on media-controls") != std::string::npos,
              "switched on, it runs and the choice is saved as an on line");
        {
            modding::ModManager again(priv);
            again.load_all();
            (void)again.take_log();
            check(again.is_running("media-controls"), "a saved on survives a new start");
        }
        mm.set_enabled("media-controls", false);
        check(!mm.is_running("media-controls") && read(priv / "mods.txt").find("media-controls") == std::string::npos,
              "switched off again, it stops and mods.txt no longer names it (off is its default)");
        // ---- Better Party Play's Scoring Boxes row: Off / On, kept in the mod's storage
        {
            const auto boxes = [] {
                const auto& all = assets::host_settings();
                const int at = all.find("core:mods/party-play-plus");
                if (at >= 0) for (const auto& r : all.screens[static_cast<std::size_t>(at)].rows) if (r.title == "Scoring Boxes") return r;
                throw std::runtime_error("no Scoring Boxes row on Better Party Play's page");
            };
            check(boxes().text() == "Off", "Better Party Play: Scoring Boxes is off with nothing saved");
            boxes().change(1);
            check(boxes().text() == "On" && read(priv / "mod-data" / "party-play-plus" / "storage.txt").find("show_boxes\tb:1") != std::string::npos,
                  "switched on, it is saved as the mod's flag");
            boxes().change(1);
            check(boxes().text() == "Off", "and back off");
            const auto row = [](const char* title) {
                const auto& all = assets::host_settings();
                const int at = all.find("core:mods/party-play-plus");
                if (at >= 0) for (const auto& r : all.screens[static_cast<std::size_t>(at)].rows) if (r.title == title) return r;
                throw std::runtime_error(std::string("no ") + title + " row on Better Party Play's page");
            };
            check(row("Bounding Box Walls").text() == "Off", "Better Party Play: Bounding Box Walls is off with nothing saved");
            check(row("Wall Opacity").text() == "30%", "Wall Opacity starts at 30%");
            row("Wall Opacity").change(-1); row("Wall Opacity").change(-1); row("Wall Opacity").change(-1);
            check(row("Wall Opacity").text() == "10%", "Wall Opacity stops at 10%");
            for (int i = 0; i < 10; ++i) row("Wall Opacity").change(1);
            check(row("Wall Opacity").text() == "90%" &&
                      read(priv / "mod-data" / "party-play-plus" / "storage.txt").find("box_wall_opacity\tn:90") != std::string::npos,
                  "and at 90%, saved as the mod's number");
        }
        // ---- Realistic Mod: off by default (the request is stock), on = its saved settings asked of the game, off = stock again
        check(!info("realistic-mod").enabled && !info("realistic-mod").loaded && !modding::realistic_request().on &&
                  !modding::realistic_request().changes_physics(),
              "the Realistic Mod is off with nothing saved (stock physics asked)");
        {
            std::error_code wec;
            fs::create_directories(priv / "mod-data" / "realistic-mod", wec);
            std::ofstream saved(priv / "mod-data" / "realistic-mod" / "storage.txt");
            saved << "gravity\tn:1.25\nmanual_catch\tb:1\nauto_revert\tb:0\ngrind_magnet\tn:9\n";
        }
        const auto revision_before = modding::realistic_request_revision();
        mm.set_enabled("realistic-mod", true);
        {
            const auto& r = modding::realistic_request();
            check(mm.is_running("realistic-mod") && r.on && r.gravity == 1.25f && r.manual_catch && !r.auto_revert && r.grind_magnet == 4.f &&
                      r.pop == modding::realistic_presets()[0].tuning.pop && r.pop != 1.f && r.air_align && r.changes_physics() &&
                      modding::realistic_request_revision() != revision_before,
                  "switched on, it asks for its saved settings (a value past the limit is clamped), the Realistic base for the rest");
            const auto text = r.to_text();
            check(skate3::RealisticTuning::from_text(text) == r && skate3::RealisticTuning::from_text("off") == skate3::RealisticTuning{} &&
                      text.find("gravity=3fa00000") != std::string::npos && text.find("board_weight=") == std::string::npos,
                  "its text (the demo header's) reads back the same; only the changed fields are written");
            std::vector<std::string> unknown;
            const auto newer = skate3::RealisticTuning::from_text("on,gravity=3fa00000,wind=3f800000", &unknown);
            check(newer.on && newer.gravity == 1.25f && unknown.size() == 1 && unknown[0] == "wind", "a newer build's field is reported, the rest read");
            const auto& built_in = modding::realistic_presets();
            check(built_in.size() == 3 && std::string(built_in[0].name) == "Realistic" && built_in[0].tuning.on && built_in[0].tuning.manual_catch &&
                      built_in[0].tuning.changes_physics() && std::string(built_in[1].name) == "Skate 3 Default" && built_in[1].tuning.on &&
                      !built_in[1].tuning.changes_physics(),
                  "the built-in presets: Realistic (the base: Manual Catch) and Skate 3 Default (stock physics)");
            {
                // Krinsher Realistic: his Ctrl+R values, every one inside its slider (the mod's saved settings and preset files clamp)
                const auto& kr = built_in[2].tuning;
                const auto& tinfo = skate3::tune_info();
                std::size_t changed = 0;
                bool in_range = true, sliders_stock = true;
                for (std::size_t i = 0; i < skate3::kTuneCount; ++i) {
                    if (kr.tunes[i] != tinfo[i].stock) ++changed;
                    in_range = in_range && (tinfo[i].toggle ? (kr.tunes[i] == 0.f || kr.tunes[i] == 1.f)
                                                             : (kr.tunes[i] >= tinfo[i].min && kr.tunes[i] <= tinfo[i].max));
                }
                skate3::RealisticTuning sliders = kr;
                sliders.tunes = skate3::stock_tunes();
                sliders_stock = sliders == built_in[1].tuning;
                const auto back = modding::realistic_preset_parse(modding::realistic_preset_text("Krinsher Realistic", kr));
                check(std::string(built_in[2].name) == "Krinsher Realistic" && kr.on && kr.changes_physics() && in_range && sliders_stock &&
                          changed >= 80 && kr.tune(skate3::Tune::gravity) == -12.5f && kr.tune(skate3::Tune::general_pop) == -1.25f &&
                          kr.tune(skate3::Tune::pinch) == 64.f && kr.tune(skate3::Tune::center_5050) == 600.f && kr.tune_on(skate3::Tune::no_forces) &&
                          back && back->tuning == kr,
                      "Krinsher Realistic: his values (" + std::to_string(changed) + " changed), each in its slider's range, the percentage "
                      "sliders the game's own; its preset file reads back the same");
            }
            // the preset file text: percentages and on / off, read back exactly; a hand-written one with = and a newer build's key
            const auto back = modding::realistic_preset_parse(modding::realistic_preset_text("My Setup", built_in[0].tuning));
            check(back && back->name == "My Setup" && back->tuning == built_in[0].tuning &&
                      modding::realistic_preset_text("x", built_in[0].tuning).find("gravity\t110\n") != std::string::npos,
                  "a preset file's text reads back the same (gravity written as 110)");
            std::vector<std::string> unknown_keys;
            const auto hand = modding::realistic_preset_parse("# mine\nformat 1\nname = Hand\ngravity = 150\nmanual_catch = on\nwind 50\n", &unknown_keys);
            check(hand && hand->name == "Hand" && hand->tuning.gravity == 1.5f && hand->tuning.manual_catch && hand->tuning.pop == 1.f &&
                      unknown_keys.size() == 1 && unknown_keys[0] == "wind" && !modding::realistic_preset_parse("gravity 150\n"),
                  "a hand-written preset: = or spaces, left-out values the game's own, an unknown key reported; no format line = not a preset");
            // Krinsher's tunables: the table (keys unique, the stock in range, a step), the demo text and the preset file carry them
            {
                const auto& tinfo = skate3::tune_info();
                bool table_ok = skate3::kTuneCount > 0;
                std::set<std::string> keys;
                for (const auto& t : tinfo)
                    table_ok = table_ok && keys.insert(t.key).second && t.name[0] && t.tab[0] && t.hint[0] &&
                               (t.toggle ? (t.stock == 0.f || t.stock == 1.f) : (t.step > 0.f && t.min < t.max && t.stock >= t.min && t.stock <= t.max));
                check(table_ok, "Krinsher's tunables table: " + std::to_string(skate3::kTuneCount) + " entries, keys unique, each stock in its range");
                std::size_t value_at = 0, toggle_at = skate3::kTuneCount;
                for (std::size_t i = 0; i < tinfo.size(); ++i) {
                    if (!tinfo[i].toggle && value_at == 0 && i > 0 && tinfo[0].toggle) value_at = i;
                    if (tinfo[i].toggle && toggle_at == skate3::kTuneCount) toggle_at = i;
                }
                skate3::RealisticTuning k = built_in[1].tuning;
                k.tunes[value_at] = tinfo[value_at].max;
                if (toggle_at < skate3::kTuneCount) k.tunes[toggle_at] = tinfo[toggle_at].stock != 0.f ? 0.f : 1.f;
                const auto ktext = k.to_text();
                check(skate3::RealisticTuning::from_text(ktext) == k && ktext.find(std::string(",k.") + tinfo[value_at].key + "=") != std::string::npos &&
                          k.tuned(static_cast<skate3::Tune>(value_at)) && !built_in[1].tuning.tuned(static_cast<skate3::Tune>(value_at)) &&
                          k.changes_physics() == (tinfo[value_at].physics || (toggle_at < skate3::kTuneCount && tinfo[toggle_at].physics)),
                      "a changed tunable goes into the demo text as k.<key> and reads back");
                const auto kfile = modding::realistic_preset_text("Tuned", k);
                const auto kback = modding::realistic_preset_parse(kfile);
                check(kback && kback->tuning == k && kfile.find(std::string("k.") + tinfo[value_at].key + "\t") != std::string::npos &&
                          kfile.find("Krinsher") != std::string::npos,
                      "a preset file writes the changed tunables in the game's numbers (his names as comments) and reads them back");
                const auto khand = modding::realistic_preset_parse(std::string("format 1\nk.") + tinfo[value_at].key + " = 1e9\n");
                check(khand && khand->tuning.tunes[value_at] == tinfo[value_at].max, "a hand-written tunable past its range is held to it");
            }
        }
        mm.set_enabled("realistic-mod", false);
        check(!mm.is_running("realistic-mod") && !modding::realistic_request().on, "switched off, the game is asked for stock physics again");
        choices.clear(); // the checks below count their own reports
        // ---- Media Controls: off by default; it only tells the game what to do (main.cpp connects to Windows, never this check)
        check(!info("media-controls").loaded && !modding::media_controls().on && !modding::windows_media::is_open(),
              "Media Controls starts off, and nothing connects to Windows' media session");
        mm.set_enabled("media-controls", true);
        pump();
        check(modding::media_controls() == modding::MediaControlsSettings{true, 0, true} &&
                  read(priv / "mods.txt").find("on media-controls") != std::string::npos && !modding::windows_media::is_open(),
              "switched on, the game is told: the soundtrack Muted, the now-playing popup On (and the mod opens no connection itself)");
        mm.set_enabled("media-controls", false);
        pump();
        check(!modding::media_controls().on && read(priv / "mods.txt").find("media-controls") == std::string::npos,
              "switched off again, the game's music controls are its own again");
        {
            const std::string got = modding::windows_media::utf8(u"Caf\x00E9 \U0001F3B5");
            std::string bytes;
            for (const char c : got) { char b[4]; std::snprintf(b, sizeof b, "%02X ", static_cast<unsigned char>(c)); bytes += b; }
            check(got == "Caf\xC3\xA9 \xF0\x9F\x8E\xB5", "Windows track names reach the rows as UTF-8 (" + bytes + ")");
        }
        choices.clear();
        check(assets::local_cas_graphics_enabled() && assets::host_graphics().mouse_lock, "Custom Logos turns on the picker and the mouse lock");
        check(assets::apt_hud_palette() == assets::AptHudPalette{}, "HUD Colours starts at Retail (nothing saved yet)");
        check(assets::host_graphics().fog == 1 && assets::host_graphics().light_bloom == 1.f && assets::host_graphics().street_lamps == 1 &&
                  assets::host_graphics().live_reflections && assets::host_graphics().subsurface_skin && assets::host_graphics().neon_indicators &&
                  !assets::host_graphics().dynamic_lighting,
              "Graphics Overhaul's defaults reach the engine: Fog Light, Light Bloom, Street Lamps Auto, Live Reflections, Subsurface Skin, "
              "Neon Indicators");

        // ---- street lamp lists: the ones built into the game, the player's own, "auto"
        {
            pump();
            check(!render::host_lamps_overridden(), "no map loaded: no lamp list");
            load_district("University", 3);
            pump();
            const auto lamps = render::host_lamps();
            check(render::host_lamps_overridden() && lamps && lamps->district == "University" && lamps->heads.empty() && lamps->spots.size() == 8,
                  "University's built-in list keeps only its 8 floodlights since 2026-11-30, no lamps (" + std::to_string(lamps ? lamps->heads.size() + lamps->spots.size() : 0) + " lights)");
            write(priv / "mod-data" / "graphics-overhaul" / "lamps" / "Nowhere.txt", "# mine\n10 20 30\n40.5 -2 7 2\n1 1 1 0 -2 0\n\nnot a light\n");
            load_district("Nowhere", 5);
            pump();
            const auto own = render::host_lamps();
            check(render::host_lamps_overridden() && own && own->heads.size() == 2 && own->spots.size() == 1 && own->head_sizes.size() == 2 &&
                      own->head_sizes[1] == 2.f && own->heads[1][0] == 40.5f && own->spots[0][4] == -1.f && own->spots[0][6] == 1.f,
                  "the player's own list wins: two lamps (one Large) and a spotlight with its direction normalized");
            write(priv / "mod-data" / "graphics-overhaul" / "lamps" / "Plain.txt", "auto\n");
            load_district("Plain", 4);
            pump();
            check(!render::host_lamps_overridden() && render::host_lamps() && render::host_lamps()->heads.size() == 4, "a list that says auto keeps the detected lamps");
            load_district("Unlisted", 2);
            pump();
            check(!render::host_lamps_overridden(), "a district without a list keeps the detected lamps");
            load_district("University", 3);
            pump();
            mm.set_enabled("graphics-overhaul", false);
            check(!render::host_lamps_overridden() && !render::host_lamp_cursor() && assets::host_graphics().fog == 0 && !assets::host_graphics().live_reflections &&
                      !assets::host_graphics().subsurface_skin && !assets::host_graphics().neon_indicators,
                  "switching Graphics Overhaul off drops its lamp list and puts the retail renderer settings back");
            check(assets::host_graphics().weather_off && render::host_lighting().weather.off,
                  "switching it off turns the weather off at once (nothing left drying: no frame cost)");
            // ==== weather ==== the Weather mod's entry in the Mods list: greyed out (a label, opening nothing) without the overhaul
            const auto weather_entry = [] {
                const auto& reg = assets::host_settings();
                const int list = reg.find("core:mods/mods");
                if (list < 0) return assets::HostSettingRow{};
                for (const auto& row : reg.screens[static_cast<std::size_t>(list)].rows)
                    if (row.title.rfind("Weather", 0) == 0) return row;
                return assets::HostSettingRow{};
            };
            check(weather_entry().title == "Weather (Needs Graphics Overhaul)" && weather_entry().label && weather_entry().opens.empty(),
                  "without the overhaul the Weather mod's entry is greyed out: Weather (Needs Graphics Overhaul)");
            mm.set_enabled("graphics-overhaul", true);
            pump();
            check(render::host_lamps_overridden() && assets::host_graphics().fog == 1 && !render::host_lighting().weather.off,
                  "switching it on brings them back (the weather too)");
            check(weather_entry().title == "Weather" && !weather_entry().label && weather_entry().opens == "core:mods/weather",
                  "with the overhaul on again the Weather entry opens its page");
            check(choices.size() == 2 && choices[0] == std::pair<std::string, bool>("graphics-overhaul", false) && choices[1].second,
                  "each switch is reported for the launcher's config");
            render::set_host_lamps(nullptr);
            pump();
        }

        // ---- the front end
        viewer::host::PauseMenuOptions o;
        o.crossbar_mode = "FreePlay";
        // the game files from SETUP.cmd's "skate 3 files" (your ISO + TU3): db.big and the crossbar image mapped from default.xex + TU3
        o.game_big_dir = assets::find_cas_game_file("big/db.big").parent_path();
        o.mute_audio = true;
        auto host = viewer::host::PauseMenuHost::load(o);
        check(bool(host), "front end loaded");
        { // ==== location photos ==== the generated photos' names (LP_<name> resources; none in a test exe), Skate 2's own photos
            check(viewer::host::PauseMenuHost::location_photo_name("fe:skate1_Z_ArtGallery") == "skate1_z_artgallery" &&
                  viewer::host::PauseMenuHost::location_photo_name("fe:skate2_dlc_c_1x_41_jam-comm") == "skate2_dlc_c_1x_41_jam_comm", "location photo names");
            if (assets::find_skate2_data()) {
                check(host->map_photo_exists("fe\\skate2\\ss_sh_0_soho"), "Skate 2 photo ss_sh_0_soho not read from fe/locations.big");
                check(host->map_photo_exists("fe\\skate2\\ss_dt_9_theater"), "Skate 2 photo ss_dt_9_theater (only its _sm ships) not found");
                check(!host->map_photo_exists("fe\\skate2\\no_such_photo"), "a missing Skate 2 photo was found");
                std::cout << "ok Skate 2 location photos\n";
            } else std::cout << "Skate 2 location photos not checked (no Skate 2 data)\n";
        }
        auto* options = host->options_screen();
        options->free_play = true;
        auto tick = [&](int n = 45) { for (int i = 0; i < n; ++i) host->update_for_test(1. / 60.); };
        auto press = [&](assets::FeInput in) { host->input(in); tick(20); };
        const auto mod_screen = std::find_if(host->submenus().begin(), host->submenus().end(),
            [](const auto& screen) { return screen->name() == "Mods"; });
        if (mod_screen == host->submenus().end()) throw std::runtime_error("Mods screen unavailable");
        auto* mods = static_cast<assets::OptionsScreen*>(mod_screen->get());
        auto shown = [&] {
            std::vector<std::u16string> t;
            auto* screen = mods->is_open() ? mods : options;
            texts(screen->player()->root(), t);
            return t;
        };
        auto has = [&](std::u16string_view w) { for (const auto& t : shown()) if (t.find(w) != std::u16string::npos) return true; return false; };
        auto print_shown = [&](const char* when) { std::cout << "visible texts " << when << ":"; for (const auto& t : shown()) std::cout << " [" << narrow(t) << ']'; std::cout << '\n'; };
        auto open_entry = [&](int downs) { // Game Settings from the top, `downs` entries down, A
            for (int k = 0; k < 4 && (options->is_open() || mods->is_open()); ++k) press(assets::FeInput::back);
            tick(60);
            host->open_screen("GameSettings");
            tick(120);
            for (int k = 0; k < downs; ++k) press(assets::FeInput::down);
            press(assets::FeInput::select);
            tick(90);
        };

        // A mod's page, from the Mods list by its card's name (==== mods list ==== the host's cards; HUD Colours, HUD Style and Movable
        // HUD are the rows of HUD Options' page).
        auto open_mod = [&](std::string_view name) {
            for (int k = 0; k < 4 && (options->is_open() || mods->is_open()); ++k) press(assets::FeInput::back);
            tick(60);
            host->open_screen("Mods");
            tick(120);
            const bool grouped = name == "HUD Colours" || name == "HUD Style" || name == "Movable HUD";
            const std::string_view card = grouped ? std::string_view("HUD Options") : name;
            const auto view = mods->mod_list();
            int index = -1;
            for (std::size_t i = 0; view && i < view->entries.size(); ++i) if (view->entries[i].name == card) index = static_cast<int>(i);
            if (index < 0) throw std::runtime_error("no " + std::string(card) + " card in the Mods list");
            for (int k = 0; k < index; ++k) press(assets::FeInput::down);
            if (mods->mod_list()->selected != index) throw std::runtime_error("the cursor did not reach " + std::string(card));
            press(assets::FeInput::select);
            tick(90);
            if (grouped) { // HUD Options' page: HUD Colours, HUD Style, Movable HUD
                if (name != "HUD Colours") press(assets::FeInput::down);
                if (name == "Movable HUD") press(assets::FeInput::down);
                press(assets::FeInput::select);
                tick(90);
            }
        };
        auto count = [&](std::u16string_view w) { int n = 0; for (const auto& t : shown()) if (t == w) ++n; return n; };
        constexpr int kOwnRows = 1; // Enabled (Version is the last row)

        host->open_screen("GameSettings");
        tick(120);
        print_shown("in Game Settings");
        check(!has(u"Mods") && !has(u"HUD Settings") && !has(u"Renderer Settings"), "Game Settings has no Mods entry");
        press(assets::FeInput::back);
        tick(120);
        // Free Play's Options is the last tab. Game Settings is first, and Mods is directly below it.
        press(assets::FeInput::left);
        press(assets::FeInput::down);
        press(assets::FeInput::select);
        tick(120);
        check(mods->is_open() && !options->is_open(), "Options opens Mods directly via the pause menu");
        print_shown("in Mods");
        check(has(u"HUD Options") && has(u"Graphics Overhaul") && has(u"Custom Logos") && !has(u"Clean Replays") && !has(u"HUD Colours") &&
                  !has(u"HUD Style"),
              "Mods lists the mods by name (HUD Colours, HUD Style and Movable HUD as HUD Options; Clean Replays runs but is not listed)");

        press(assets::FeInput::back);
        tick(120);
        check(!mods->is_open(), "Back closes the Mods page");
        press(assets::FeInput::select);
        tick(120);
        check(mods->is_open() && has(u"Graphics Overhaul"), "Back returns to the Mods row in Options");
        { // ==== mods list ==== (user, 2026-12-08: "make a ui overhaul for the mods list") drawn by the host: cards / an icon grid (Y)
            bool saved_icons = false;
            int saves = 0;
            mods->set_mod_list_icons(false, [&](bool icons) { saved_icons = icons; ++saves; });
            auto view = mods->mod_list();
            check(view && !view->icons && view->entries.size() >= 6 && view->selected == 0, "the Mods list is the host's (cards, the cursor on the first)");
            const auto at = [&](std::string_view name) {
                for (std::size_t i = 0; i < view->entries.size(); ++i) if (view->entries[i].name == name) return static_cast<int>(i);
                return -1;
            };
            const int overhaul = at("Graphics Overhaul"), media = at("Media Controls");
            check(overhaul >= 0 && view->entries[static_cast<std::size_t>(overhaul)].description.find("HDRI skies") != std::string::npos &&
                      view->entries[static_cast<std::size_t>(overhaul)].game_mod && view->entries[static_cast<std::size_t>(overhaul)].status.empty(),
                  "each card has the mod's name and its short description (Graphics Overhaul: ... HDRI skies ...)");
            check(media >= 0 && view->entries[static_cast<std::size_t>(media)].status == "Off" && view->entries[static_cast<std::size_t>(media)].off &&
                      !view->entries[static_cast<std::size_t>(media)].disabled,
                  "a mod that is off says Off beside its name (its page still opens)");
            check(std::all_of(view->entries.begin(), view->entries.end(), [](const auto& e) { return !e.name.empty() && !e.description.empty(); }),
                  "every card has a name and a description (no Other here: main.cpp gives the game's own rows)");
            press(assets::FeInput::down);
            check(mods->mod_list()->selected == 1, "Down moves the cursor to the next card");
            press(assets::FeInput::legend);
            view = mods->mod_list();
            check(view->icons && saves == 1 && saved_icons, "Y shows the icon grid (and the choice is saved)");
            press(assets::FeInput::right);
            check(mods->mod_list()->selected == 2, "Right in the grid moves to the next icon");
            press(assets::FeInput::down);
            check(mods->mod_list()->selected == 2 + mods->mod_list_columns, "Down in the grid moves a row");
            press(assets::FeInput::up);
            press(assets::FeInput::left);
            press(assets::FeInput::left);
            check(mods->mod_list()->selected == 0, "Up and Left walk back to the first icon");
            press(assets::FeInput::legend);
            check(!mods->mod_list()->icons && saves == 2 && !saved_icons, "Y again: the list");
            // Weather greyed out without the overhaul: the cursor passes it (to Other: one of the game's own rows, as main.cpp gives them)
            assets::HostSettingRow own_row;
            own_row.title = "Test Setting";
            own_row.text = [] { return std::string("On"); };
            mm.set_other_rows({own_row});
            mm.set_enabled("graphics-overhaul", false);
            pump();
            tick(10);
            view = mods->mod_list();
            check(view->entries.back().name == "Other" && !view->entries.back().description.empty(), "with the game's own rows Other is the last card");
            const int weather = at("Weather");
            check(weather > 0 && weather + 1 < static_cast<int>(view->entries.size()) && view->entries[static_cast<std::size_t>(weather)].disabled &&
                      view->entries[static_cast<std::size_t>(weather)].status == "Needs Graphics Overhaul",
                  "without the overhaul the Weather card is greyed out: Needs Graphics Overhaul");
            for (int k = 0; k < weather - 1; ++k) press(assets::FeInput::down);
            check(mods->mod_list()->selected == weather - 1, "Down walks to the card above Weather");
            press(assets::FeInput::down);
            check(mods->mod_list()->selected == weather + 1, "the next Down passes the greyed-out Weather");
            mm.set_other_rows({});
            mm.set_enabled("graphics-overhaul", true);
            pump();
            tick(10);
            for (int k = 0; k < weather + 1; ++k) press(assets::FeInput::up);
            check(mods->mod_list()->selected == 0, "back to the top");
            // A opens the card's page as the retail list did; B comes back to the same card
            press(assets::FeInput::down);
            press(assets::FeInput::select);
            tick(90);
            check(has(u"Enabled") && !mods->mod_list(), "A on a card opens its page");
            press(assets::FeInput::back);
            tick(60);
            check(mods->mod_list() && mods->mod_list()->selected == 1, "B goes back to the list, the cursor on that card");
            press(assets::FeInput::up);
            // the icons: the launcher's tile (the name's initials, orange for the game's own mods) or the mod's own picture
            check(assets::mod_icon_initials("Graphics Overhaul") == "GO" && assets::mod_icon_initials("HUD Colours") == "HC" &&
                      assets::mod_icon_initials("Weather") == "W" && assets::mod_icon_initials("Better Party Play") == "BP" &&
                      assets::mod_icon_initials("") == "?",
                  "the tile's initials are the launcher's (GO, HC, W, BP)");
            assets::ModListEntry tile;
            tile.name = "Graphics Overhaul";
            const auto icon = assets::mod_icon_texture(tile, 64, "test_icon");
            int orange = 0;
            for (std::size_t p = 0; p + 3 < icon.rgba.size(); p += 4)
                if (icon.rgba[p] > 200 && icon.rgba[p + 1] > 80 && icon.rgba[p + 1] < 150 && icon.rgba[p + 2] < 60 && icon.rgba[p + 3] == 255) ++orange;
            check(icon.width == 64 && icon.height == 64 && icon.rgba[3] == 0 && icon.rgba[(32 * 64 + 2) * 4 + 3] == 255 && orange > 200,
                  "the tile: 64 x 64, corners rounded off, orange initials (" + std::to_string(orange) + " orange pixels)");
            assets::SkateTexture thumb;
            thumb.width = thumb.height = 32;
            thumb.rgba.assign(32 * 32 * 4, 0);
            for (std::size_t p = 0; p < thumb.rgba.size(); p += 4) { thumb.rgba[p] = 20; thumb.rgba[p + 1] = 200; thumb.rgba[p + 2] = 90; thumb.rgba[p + 3] = 255; }
            const auto thumb_file = priv / "thumb.png";
            check(assets::write_png_file(thumb_file, thumb), "a test thumb.png");
            tile.icon_file = thumb_file.string();
            const auto picture = assets::mod_icon_texture(tile, 64, "test_icon_picture");
            const auto* mid = &picture.rgba[(32 * 64 + 32) * 4];
            check(std::abs(mid[0] - 20) <= 6 && std::abs(mid[1] - 200) <= 6 && std::abs(mid[2] - 90) <= 6, "a mod with a picture shows its picture (under the grain)");
            tile.icon_file = (priv / "missing.png").string();
            const auto fallback = assets::mod_icon_texture(tile, 64, "test_icon_missing");
            check(fallback.rgba == icon.rgba, "a picture that is not there: the initials tile");
        }
        open_mod("HUD Colours");
        print_shown("in HUD Colours");
        check(has(u"Enabled") && has(u"Version") && has(u"1.0.0") && has(u"HUD Text Colour") && has(u"HUD Glow Strength"),
              "selecting HUD Colours opens its page: Enabled, its settings, Version");
        check(!has(u"Author") && has(u"By Skate 3 Community Edition"), "the author is plain text at the bottom (By ...), not a setting");
        for (int k = 0; k < kOwnRows; ++k) press(assets::FeInput::down);
        press(assets::FeInput::right);
        check(assets::apt_hud_palette().text == 0xFFFFFF, "Right on HUD Text Colour picks White");
        check(read(priv / "mod-data" / "hud-colours" / "storage.txt").find("text\tn:2") != std::string::npos, "the choice is in the mod's saved values");
        tick(30);
        check(has(u"White"), "the row shows White at once");
        // a typed hex colour (user, 2026-12-06: "allow the user to pick the hex code if they click it instead of picking presets")
        const auto type_colour = [&](std::string_view code) {
            press(assets::FeInput::select);
            auto* entry = host->typing();
            check(entry != nullptr, "A on HUD Text Colour opens the hex code entry");
            if (!entry) return std::string();
            tick(90);
            const std::string shown = entry->edit().text();
            entry->key({assets::TextKey::Kind::select_all});
            for (char c : code) entry->type(c);
            press(assets::FeInput::select);
            tick(90);
            pump();
            tick(30);
            return shown;
        };
        check(type_colour("#12ab9f") == "#FFFFFF", "the entry opens with the colour's code (#FFFFFF for White)");
        const auto hud_store = [&] { return read(priv / "mod-data" / "hud-colours" / "storage.txt"); };
        check(assets::apt_hud_palette().text == 0x12AB9F && hud_store().find("text\tn:0") != std::string::npos &&
                  hud_store().find("text_hex\ts:#12AB9F") != std::string::npos,
              "a typed code is the text colour, saved as text 0 + text_hex #12AB9F");
        check(has(u"#12AB9F"), "the row shows the typed code");
        type_colour("nope");
        check(assets::apt_hud_palette().text == 0x12AB9F, "letters that are not hex are not taken (the entry only takes 0-9, A-F and #)");
        press(assets::FeInput::right);
        check(assets::apt_hud_palette().text == 0x2EF2FF && has(u"Cyan") && hud_store().find("text_hex") == std::string::npos,
              "Right from a typed code steps on from its nearest swatch (Teal -> Cyan), and the code is dropped");
        type_colour("fff");
        check(assets::apt_hud_palette().text == 0xFFFFFF && has(u"White") && hud_store().find("text\tn:2") != std::string::npos,
              "#FFF is White's own colour: the White swatch");

        // ==== online name colour boxes ==== (user, 2026-12-07: "open a submenu where it shows the actual screen with a full set of from
        // player 1-8 ... and then allow you to change each one"; "allow a transparent color btw")
        open_mod("HUD Colours");
        check(has(u"Online Name Colour Boxes") && !host->name_box_preview_shown(), "HUD Colours has Online Name Colour Boxes (no preview on its page)");
        for (int k = 0; k < kOwnRows + 3; ++k) press(assets::FeInput::down); // past Text, Glow, Strength
        press(assets::FeInput::select);
        tick(90);
        print_shown("in Online Name Colour Boxes");
        check(has(u"Player 1") && has(u"Player 8") && count(u"Retail") >= 8, "its page: Player 1 to Player 8, each Retail");
        check(host->name_box_preview_shown(), "the page shows the online leaderboard preview with the eight players");
        press(assets::FeInput::right); // Player 1: Transparent
        check(assets::apt_hud_palette().name_boxes[0] == assets::AptHudPalette::box_transparent && has(u"Transparent") &&
                  hud_store().find("box1\tn:2") != std::string::npos,
              "Right on Player 1: Transparent, saved as box1");
        press(assets::FeInput::down); // Player 2
        press(assets::FeInput::right);
        press(assets::FeInput::right); // Transparent, White
        check(assets::apt_hud_palette().name_boxes[1] == 0xFFFFFF && assets::apt_hud_palette().name_boxes[0] == assets::AptHudPalette::box_transparent &&
                  assets::apt_hud_palette().name_boxes[2] == -1,
              "each player has its own box: Player 2 White, Player 1 still Transparent, Player 3 Retail");
        press(assets::FeInput::down); // Player 3: A opens the hex code entry (user: "allow you to click them and it lets you put hex in too")
        type_colour("#123456");
        check(assets::apt_hud_palette().name_boxes[2] == 0x123456 && has(u"#123456") && hud_store().find("box3_hex\ts:#123456") != std::string::npos,
              "A on Player 3 opens the hex entry: #123456 is its box, saved as box3_hex");
        check(host->name_box_preview_shown(), "the preview stays up after the entry closes");
        type_colour("#");
        check(assets::apt_hud_palette().name_boxes[2] == -1 && hud_store().find("box3_hex") == std::string::npos,
              "a bare # puts Player 3 back to Retail");
        press(assets::FeInput::back);
        tick(60);
        check(!host->name_box_preview_shown(), "leaving the page takes the preview away");
        mm.set_enabled("hud-colours", false);
        pump();
        check(assets::apt_hud_palette().name_boxes[0] == -1 && assets::apt_hud_palette().name_boxes[1] == -1, "HUD Colours off: the game's colours");
        mm.set_enabled("hud-colours", true);
        pump();
        check(assets::apt_hud_palette().name_boxes[1] == 0xFFFFFF, "on again: the picks back");
        open_mod("HUD Colours");
        for (int k = 0; k < kOwnRows + 3; ++k) press(assets::FeInput::down);
        press(assets::FeInput::select);
        tick(90);
        press(assets::FeInput::left); // Player 1: Retail
        press(assets::FeInput::down);
        press(assets::FeInput::left);
        press(assets::FeInput::left); // Player 2: Retail
        check(assets::apt_hud_palette().name_boxes == assets::AptHudPalette{}.name_boxes, "and back to Retail for the rest");

        // Media Controls' page (the fifth mod): Enabled, Now Playing, Game Music, Now Playing Popup.
        mm.set_enabled("media-controls", true);
        pump();
        open_mod("Media Controls");
        print_shown("in Media Controls");
        check(has(u"Now Playing") && has(u"Starting") && has(u"Game Music") && has(u"Muted") && has(u"Now Playing Popup") && has(u"Version"),
              "Media Controls' page: what Windows plays (not connected in this check), Game Music Muted, the popup switch");
        for (int k = 0; k < kOwnRows + 1; ++k) press(assets::FeInput::down); // Game Music
        press(assets::FeInput::right);
        check(modding::media_controls().game_music == 1 && has(u"When Paused") &&
                  read(priv / "mod-data" / "media-controls" / "storage.txt").find("game_music\tn:2") != std::string::npos,
              "Right on Game Music picks When Paused, and it is saved");
        press(assets::FeInput::down); // Now Playing Popup
        press(assets::FeInput::left);
        check(!modding::media_controls().popup, "Left on Now Playing Popup turns it off");
        press(assets::FeInput::right);
        mm.set_enabled("media-controls", false);
        pump();
        check(!modding::media_controls().on, "switched off from the check again");

        // ---- the Realistic Mod's page (the seventh mod): Enabled, its six sections; Physics shows percentages; a preset applies
        {   // a preset file put in the mod's presets folder by hand (gravity 150 %)
            std::error_code pec;
            fs::create_directories(priv / "mod-data" / "realistic-mod" / "presets", pec);
            std::ofstream file(priv / "mod-data" / "realistic-mod" / "presets" / "steep.txt");
            file << "format\t1\nname\tSteep\ngravity\t150\n";
        }
        mm.set_enabled("realistic-mod", true); // its saved values from above: gravity 125 %, Manual Catch on
        pump();
        check(modding::realistic_control().running() && modding::realistic_control().saved_presets().size() == 1 &&
                  modding::realistic_control().saved_presets()[0].name == "Steep" && modding::realistic_control().saved_presets()[0].tuning.gravity == 1.5f,
              "running, the mod offers the settings window its settings and the preset files (Steep, gravity 150 %)");
        // the page (user: "a custom UI popup would be better ... rework it"): the window first, the list pages under Pad Settings
        const auto open_pad_section = [&](int section) {
            open_mod("Realistic Mod");
            for (int k = 0; k < kOwnRows + 1; ++k) press(assets::FeInput::down); // Pad Settings
            press(assets::FeInput::select);
            tick(90);
            for (int k = 0; k < section; ++k) press(assets::FeInput::down);
            press(assets::FeInput::select);
            tick(90);
        };
        open_mod("Realistic Mod");
        print_shown("in Realistic Mod");
        check(has(u"Open Settings Window") && has(u"Pad Settings") && has(u"F12"), "the Realistic Mod's page: Open Settings Window, Pad Settings, F12");
        press(assets::FeInput::down); // Open Settings Window
        press(assets::FeInput::select);
        tick(30);
        check(modding::realistic_control().open_requested, "A on Open Settings Window asks the game for the window");
        modding::realistic_control().open_requested = false;
        open_mod("Realistic Mod");
        for (int k = 0; k < kOwnRows + 1; ++k) press(assets::FeInput::down); // Pad Settings
        press(assets::FeInput::select);
        tick(90);
        print_shown("in Realistic Mod > Pad Settings");
        check(has(u"Physics") && has(u"Tricks & Catch") && has(u"Grinds") && has(u"Assists") && has(u"Camera") && has(u"Krinsher's Tunables") &&
                  has(u"Presets"),
              "Pad Settings lists the seven sections (Krinsher's Tunables among them)");
        open_pad_section(0); // Physics
        print_shown("in Realistic Mod > Physics");
        check(has(u"Gravity") && has(u"Pop Height") && has(u"Rolling Friction") && has(u"125 %") && has(u"75 %"),
              "Physics lists the sliders as percentages (the saved gravity 125 %, the Realistic base's pop 75 %)");
        press(assets::FeInput::right); // Gravity, the first row
        check(modding::realistic_request().gravity == 1.3f && has(u"130 %") &&
                  read(priv / "mod-data" / "realistic-mod" / "storage.txt").find("gravity\tn:1.3") != std::string::npos,
              "Right on Gravity: 130 %, asked of the game at once and saved");
        open_pad_section(5); // Krinsher's Tunables: a page a group, credited
        print_shown("in Realistic Mod > Krinsher's Tunables");
        check(has(u"By Krinsher") && has(u"Pop & Plants") && has(u"Grind") && has(u"Ragdoll") && has(u"Hall of Meat"),
              "Krinsher's Tunables lists his groups and credits him");
        // the cursor starts on Pop & Plants (the credit line is not selectable)
        press(assets::FeInput::select);
        tick(90);
        print_shown("in Realistic Mod > Krinsher's Tunables > Pop & Plants");
        check(has(u"Pop height") && has(u"High pop height") && has(u"1.71"), "Pop & Plants shows his names and the game's numbers (High pop height 1.71)");
        open_pad_section(6); // Presets
        print_shown("in Realistic Mod > Presets");
        check(has(u"Realistic") && has(u"Skate 3 Default") && has(u"Krinsher Realistic") && has(u"Save New Preset") && has(u"Saved Preset") &&
                  has(u"Steep") && has(u"Load Preset"),
              "Presets lists Realistic, Skate 3 Default, Krinsher Realistic, Save New Preset and the preset file put in the folder (Steep)");
        press(assets::FeInput::down); // Skate 3 Default
        press(assets::FeInput::down); // Krinsher Realistic
        press(assets::FeInput::select);
        tick(30);
        check(modding::realistic_request() == modding::realistic_presets()[2].tuning &&
                  modding::realistic_request().tune(skate3::Tune::gravity) == -12.5f,
              "A on Krinsher Realistic asks for his values (Gravity -12.5)");
        press(assets::FeInput::up); // Skate 3 Default
        press(assets::FeInput::select);
        tick(30);
        check(modding::realistic_request() == modding::realistic_presets()[1].tuning && !modding::realistic_request().changes_physics(),
              "A on Skate 3 Default asks for the game's own physics (the mod on)");
        for (int k = 0; k < 4; ++k) press(assets::FeInput::down); // Load Preset (Krinsher Realistic, Save New Preset, Saved Preset: Steep, Load Preset)
        press(assets::FeInput::select);
        tick(30);
        check(modding::realistic_request().gravity == 1.5f && modding::realistic_request().pop == 1.f && has(u"Loaded"),
              "Load Preset uses the file: gravity 150 %, the rest the game's own");
        press(assets::FeInput::up);
        press(assets::FeInput::up); // Save New Preset
        press(assets::FeInput::select);
        auto* name_entry = host->typing();
        check(name_entry != nullptr, "Save New Preset opens the name entry popup");
        tick(90);
        if (name_entry) for (char c : std::string("My Setup")) name_entry->type(c);
        press(assets::FeInput::select);
        tick(90);
        pump();
        tick(90);
        const auto saved_preset = read(priv / "mod-data" / "realistic-mod" / "presets" / "my setup.txt");
        check(saved_preset.find("name\tMy Setup") != std::string::npos && saved_preset.find("gravity\t150") != std::string::npos &&
                  saved_preset.find("manual_catch\toff") != std::string::npos,
              "Save New Preset writes presets/my setup.txt with the current settings (gravity 150, Manual Catch off)");
        mm.set_enabled("realistic-mod", false);
        pump();
        check(!modding::realistic_request().on && !modding::realistic_control().running(),
              "the Realistic Mod switched off from the check again: stock asked, the window sees it off");
        enum class GraphicsSection { presets, lighting, rays, lamps, sky, fog, water, dof, enhancements, tools }; // the page's order
        auto open_graphics_section = [&](GraphicsSection section) {
            open_mod("Graphics Overhaul");
            for (int k = 0; k < kOwnRows + static_cast<int>(section); ++k) press(assets::FeInput::down);
            press(assets::FeInput::select);
            tick(90);
        };
        auto graphics_panel_fits = [&] {
            std::vector<render::UiVertex> vertices;
            std::vector<render::UiBatch> batches;
            mods->render(vertices, batches);
            return !vertices.empty() && std::all_of(vertices.begin(), vertices.end(), [](const auto& v) {
                return std::abs(v.position[1]) <= 0.95f;
            });
        };

        open_mod("Graphics Overhaul");
        print_shown("in Graphics Overhaul");
        check(has(u"Enabled") && has(u"Sun & Shadows") && has(u"Light Rays") && has(u"Street Lamps") && has(u"Sky") && has(u"Fog") && has(u"Water") &&
                  has(u"Enhancements") && !has(u"Lighting & Shadows") && !has(u"Sky & Fog") &&
                  has(u"Editing Tools") && has(u"Presets") && has(u"Version") && has(u"By Skate 3 Community Edition") &&
                  !has(u"Dynamic Lighting") && !has(u"Scene Refinements") && !has(u"Lamp Editor"),
              "Graphics Overhaul opens to its groups, Presets and Enabled switch");
        check(graphics_panel_fits(), "Graphics Overhaul's full panel fits within the viewport");
        { // ==== side bar ==== the whole list on the left half, with the picture free beside it
            std::vector<render::UiVertex> vertices;
            std::vector<render::UiBatch> batches;
            mods->render(vertices, batches);
            check(mods->side_bar_open() && std::all_of(vertices.begin(), vertices.end(), [](const auto& v) { return v.position[0] >= -0.975f && v.position[0] <= 0.f; }),
                  "Graphics Overhaul's page is a side bar at the left edge");
        }

        open_graphics_section(GraphicsSection::lighting);
        check(has(u"Dynamic Lighting") && has(u"Dynamic Shadows") && has(u"Sun Temperature") && !has(u"Lamp Brightness") && graphics_panel_fits(),
              "Sun & Shadows groups the sun's lighting controls within the viewport");
        const int on_before = count(u"On");
        press(assets::FeInput::right);
        check(assets::host_graphics().dynamic_lighting && count(u"On") == on_before + 1, "Right on Dynamic Lighting turns it on");
        press(assets::FeInput::left);
        check(!assets::host_graphics().dynamic_lighting && count(u"On") == on_before, "Left turns Dynamic Lighting off again");
        press(assets::FeInput::down); // Dynamic Shadows
        press(assets::FeInput::down); // Sun Temperature
        press(assets::FeInput::right);
        const auto warm_light = render::host_lighting();
        check(has(u"2000 K") && assets::host_graphics().sun_temperature_kelvin == 2000 &&
                  warm_light.sun_temperature[0] > warm_light.sun_temperature[2] && warm_light.lamp_temperature[3] == 0.f,
              "Sun Temperature warms sunlight independently of the lamps");
        open_graphics_section(GraphicsSection::lamps); // the cursor starts on Street Lamps
        check(has(u"Lamp Brightness") && has(u"Lamp Temperature") && has(u"Light Bloom") && graphics_panel_fits(),
              "Street Lamps groups the lamp controls within the viewport");
        check(has(u"Auto") && assets::host_graphics().street_lamps == 1, "Street Lamps starts on Auto");
        press(assets::FeInput::right);
        check(assets::host_graphics().street_lamps == 2 && render::host_lighting().street_lamps == 2,
              "Right on Street Lamps turns them On in the renderer");
        press(assets::FeInput::left);
        check(assets::host_graphics().street_lamps == 1, "Left goes back to Auto");
        press(assets::FeInput::down); // Lamp Brightness
        press(assets::FeInput::down); // Lamp Temperature
        press(assets::FeInput::left);
        const auto split_temperatures = render::host_lighting();
        check(has(u"12000 K") && assets::host_graphics().lamp_temperature_kelvin == 12000 &&
                  split_temperatures.lamp_temperature[2] > split_temperatures.lamp_temperature[0] &&
                  split_temperatures.sun_temperature == warm_light.sun_temperature,
              "Lamp Temperature cools lamps independently of sunlight");
        press(assets::FeInput::select); // a tap: nothing new
        check(!assets::host_graphics().debug_camera && has(u"12000 K"), "a tap of A on Lamp Temperature leaves it on the Kelvin");
        mods->a_held = true; // held: the lamp colour picker (the Lamp Editor's colour page, its camera dismissing the menu)
        host->input(assets::FeInput::select);
        tick(40);
        mods->a_held = false;
        check(assets::host_graphics().debug_camera && assets::take_debug_camera_state() == true,
              "holding A on Lamp Temperature opens the lamp colour picker (the editor's camera)");
        {
            auto g = assets::host_graphics(); // a picked colour reaches the renderer in place of the Kelvin
            g.lamp_hue = 1.f / 3.f; g.lamp_saturation = 1.f; g.lamp_value = 1.f;
            assets::set_host_graphics(g);
            const auto green = render::host_lighting().lamp_temperature;
            check(green[3] == 1.f && green[1] > green[0] && green[1] > green[2] && green[1] > .9f && green[1] < 1.5f,
                  "a picked lamp colour (green) replaces the Kelvin at unit luminance");
        }
        mm.set_enabled("graphics-overhaul", false); // closes the picker; the saved Kelvin comes back
        mm.set_enabled("graphics-overhaul", true);
        check(!assets::host_graphics().debug_camera && assets::host_graphics().lamp_hue < 0.f &&
                  assets::host_graphics().lamp_temperature_kelvin == 12000 && render::host_lighting().lamp_temperature[2] > render::host_lighting().lamp_temperature[0],
              "cancelled, the lamps keep the Kelvin (an old config without a colour loads as the Kelvin)");

        open_graphics_section(GraphicsSection::sky);
        check(has(u"Sky Rotation") && has(u"Sky Brightness") && !has(u"Fog Style") && !has(u"Sun Temperature") && graphics_panel_fits(),
              "Sky groups the sky controls within the viewport");
        for (int k = 0; k < 2; ++k) press(assets::FeInput::down); // Sky Rotation
        press(assets::FeInput::right);
        check(assets::host_graphics().sky_rotation == 15, "Sky Rotation steps 15 degrees");
        press(assets::FeInput::left);
        open_graphics_section(GraphicsSection::fog); // the cursor starts on Fog
        check(has(u"Light") && !has(u"Sky Rotation"), "Fog has the fog rows, Light by default");
        press(assets::FeInput::right);
        check(assets::host_graphics().fog == 2 && has(u"Medium"), "Right on Fog picks Medium");
        press(assets::FeInput::left);
        check(!has(u"Weather") && !has(u"Weather Intensity"), "Fog has no weather rows (the weather is its own mod)");
        // Fog Style / Density / Start / Brightness / Colour (user 2026-12-11: "make more fog settings for like darker fog"): the
        // defaults leave the retail-overhaul fog untouched; Dark darkens and tints it
        check(has(u"Fog Style") && has(u"Default") && has(u"Fog Density") && has(u"Fog Start") && has(u"Fog Brightness") && has(u"Fog Colour") &&
                  !render::host_lighting().fog_look.custom() && graphics_panel_fits(),
              "Fog lists the fog look rows, Default (the fog as before) within the viewport");
        press(assets::FeInput::down); // Fog Style
        press(assets::FeInput::right);
        {
            const auto dark = render::host_lighting().fog_look;
            check(has(u"Dark") && dark.custom() && dark.brightness < 0.5f && dark.density > 1.f && dark.tint == 1 && dark.start < 60.f,
                  "Right on Fog Style picks Dark: denser, darker, grey, nearer");
        }
        press(assets::FeInput::left);
        check(!render::host_lighting().fog_look.custom() && has(u"Default"), "Left goes back to the Default fog");
        // The light shafts have a page of their own, Lighting (user 2026-12-14): both off by default
        check(!has(u"Sun Rays") && !has(u"God Rays"), "Fog has no ray rows");
        check(render::host_lighting().sun_rays == 0.f && render::host_lighting().god_rays == 0.f, "Sun Rays and God Rays start off");
        open_graphics_section(GraphicsSection::rays);
        check(has(u"Sun Rays") && has(u"Ray Strength") && has(u"God Rays") && has(u"God Ray Strength") && graphics_panel_fits(),
              "Lighting lists the Sun Rays and God Rays rows within the viewport");
        press(assets::FeInput::right); // (the cursor starts on Sun Rays)
        check(render::host_lighting().sun_rays == 1.f, "Right on Sun Rays turns them on at the default strength");
        press(assets::FeInput::left);
        check(render::host_lighting().sun_rays == 0.f, "Left turns Sun Rays off again");
        press(assets::FeInput::down); press(assets::FeInput::down);
        press(assets::FeInput::right);
        check(render::host_lighting().god_rays == 1.f, "Right on God Rays turns them on at the default strength");
        press(assets::FeInput::left);
        check(render::host_lighting().god_rays == 0.f, "Left turns God Rays off again");

        // Depth of Field (user 2026-12-11: "could u add dof settings"): off by default; its page turns it on in the renderer
        check(!render::host_lighting().dof.on, "Depth of Field starts off");
        open_graphics_section(GraphicsSection::dof);
        print_shown("in Depth of Field");
        check(has(u"Depth of Field") && has(u"Focus") && has(u"Skater") && has(u"Focus Distance") && has(u"Blur Strength") &&
                  has(u"Sharp Range") && has(u"Blur In Front") && graphics_panel_fits(),
              "Depth of Field lists its focus and blur rows within the viewport");
        // (the cursor starts on Depth of Field)
        press(assets::FeInput::right);
        check(render::host_lighting().dof.on && render::host_lighting().dof.focus == 0 && render::host_lighting().dof.strength > 0.f,
              "Right on Depth of Field turns it on, focused on the skater");
        press(assets::FeInput::left);
        check(!render::host_lighting().dof.on, "Left turns Depth of Field off again");

        // ==== weather ==== (research/modding/WEATHER.md) the Weather mod's page: Weather (Clear by default), Weather Intensity, Random
        // Weather (Off) and Random Every (5 Minutes)
        open_mod("Weather");
        print_shown("in Weather");
        const auto weather_storage = [&] { return read(priv / "mod-data" / "weather" / "storage.txt"); };
        check(has(u"Enabled") && has(u"Weather") && has(u"Clear") && has(u"Weather Intensity") && has(u"Random Weather") &&
                  has(u"Random Every") && has(u"5 Minutes") && render::host_lighting().weather.kind == 0 && !render::host_lighting().weather.off &&
                  has(u"Weather Fade") && render::host_lighting().weather.fade && mods->side_bar_open() && // ==== weather fade ==== ==== side bar ====
                  graphics_panel_fits(),
              "Weather's page: Weather (Clear), Weather Intensity, Random Weather, Random Every (5 Minutes) within the viewport");
        press(assets::FeInput::down); // Weather
        const std::pair<int, std::u16string_view> order[] = {{5, u"Sunny"}, {4, u"Cloudy"}, {6, u"After Rain"}, {2, u"Rain"}, {3, u"Thunderstorm"}, {1, u"Snow"}, {0, u"Clear"}};
        bool in_order = true;
        for (const auto& [kind, name] : order) {
            press(assets::FeInput::right);
            in_order = in_order && render::host_lighting().weather.kind == kind && has(name);
            if (kind == 2) check(weather_storage().find("weather\ts:rain") != std::string::npos, "Rain is saved in the Weather mod's storage");
        }
        check(in_order, "Right on Weather steps Sunny, Cloudy, After Rain, Rain, Thunderstorm, Snow and round to Clear, each published");
        press(assets::FeInput::right); // Sunny
        press(assets::FeInput::right); // Cloudy
        press(assets::FeInput::down); // Weather Intensity
        press(assets::FeInput::right);
        check(std::abs(render::host_lighting().weather.intensity - 0.6f) < 1e-4f && render::host_lighting().weather.kind == 4,
              "Right on Weather Intensity: 6 of 10 (Cloudy)");
        press(assets::FeInput::left);
        // After Rain (2026-12-08): the row reads Wetness, its own value (3 by default), the intensity kept; the row count stays
        check(has(u"Weather Intensity") && !has(u"Wetness"), "Cloudy: the row reads Weather Intensity");
        press(assets::FeInput::up); // Weather
        press(assets::FeInput::right); // After Rain
        print_shown("on After Rain");
        check(render::host_lighting().weather.kind == 6 && has(u"Wetness") && !has(u"Weather Intensity") &&
                  std::abs(render::host_lighting().weather.wetness - 0.3f) < 1e-4f,
              "After Rain: the Weather Intensity row reads Wetness (3 of 10 by default)");
        press(assets::FeInput::down); // Wetness
        press(assets::FeInput::right);
        check(std::abs(render::host_lighting().weather.wetness - 0.4f) < 1e-4f && std::abs(render::host_lighting().weather.intensity - 0.5f) < 1e-4f &&
                  weather_storage().find("wetness\tn:4") != std::string::npos,
              "Right on Wetness: 4 of 10, published and saved, the intensity kept");
        press(assets::FeInput::up); // Weather
        press(assets::FeInput::left); // Cloudy
        check(render::host_lighting().weather.kind == 4 && has(u"Weather Intensity") && !has(u"Wetness") &&
                  std::abs(render::host_lighting().weather.wetness - 0.4f) < 1e-4f,
              "back to Cloudy: Weather Intensity again, the Wetness kept");
        press(assets::FeInput::down); // Weather Intensity
        press(assets::FeInput::down); // Random Weather
        press(assets::FeInput::right); // On: a weather picked now
        pump();
        check(has(u"On") && weather_storage().find("random\tb:1") != std::string::npos, "Random Weather On is saved");
        press(assets::FeInput::down); // Random Every
        press(assets::FeInput::left); // 2 Minutes
        check(has(u"2 Minutes") && weather_storage().find("random_minutes\tn:2") != std::string::npos, "Random Every 2 Minutes is saved");
        press(assets::FeInput::down); // Weather Fade
        press(assets::FeInput::right); // Off
        check(!render::host_lighting().weather.fade && weather_storage().find("fade\tb:0") != std::string::npos,
              "Weather Fade Off reaches the renderer and is saved");
        press(assets::FeInput::right); // On
        check(render::host_lighting().weather.fade, "Weather Fade On again");
        press(assets::FeInput::up); // Random Every
        { // a long run of it: a change every 1.2 to 2.8 minutes, never the same twice running, snow rarely
            std::array<int, 7> picks{};
            int changes = 0, last = render::host_lighting().weather.kind;
            bool repeat = false;
            double longest = 0, since = 0;
            for (int f = 0; f < 120000; ++f) {
                mm.frame(1.0, {});
                since += 1.0;
                for (const auto& line : mm.take_log())
                    if (line.find("random weather:") != std::string::npos) {
                        const int now = render::host_lighting().weather.kind;
                        repeat = repeat || now == last;
                        ++picks[static_cast<std::size_t>(std::clamp(now, 0, 6))];
                        ++changes;
                        longest = std::max(longest, since);
                        since = 0;
                        last = now;
                    }
            }
            std::cout << "    random weather over 120000 s: " << changes << " changes; clear " << picks[0] << ", snow " << picks[1] << ", rain "
                      << picks[2] << ", storm " << picks[3] << ", cloudy " << picks[4] << ", sunny " << picks[5] << ", after rain " << picks[6] << '\n';
            check(changes > 700 && changes < 1700 && longest <= 2.8 * 60 + 1 && !repeat, "Random Weather changes every 1.2 to 2.8 minutes, never to the same");
            check(std::all_of(picks.begin(), picks.end(), [](int n) { return n > 0; }) && picks[1] * 100 < changes * 10 &&
                      picks[1] * 2 < picks[2],
                  "every weather comes up, snow rarely (under a tenth of the changes, under half as often as rain)");
        }
        pump();
        tick(30);
        const int rolled = render::host_lighting().weather.kind;
        static constexpr std::u16string_view kind_names[] = {u"Clear", u"Snow", u"Rain", u"Thunderstorm", u"Cloudy", u"Sunny", u"After Rain"};
        check(has(kind_names[static_cast<std::size_t>(std::clamp(rolled, 0, 6))]) && has(u"2 Minutes"),
              "the open page shows the weather Random Weather changed to");
        press(assets::FeInput::up); // Random Weather
        press(assets::FeInput::left); // Off: the weather now stays
        pump();
        check(render::host_lighting().weather.kind == rolled && weather_storage().find("random\tb:0") != std::string::npos,
              "Random Weather Off keeps the weather it was on");
        for (int f = 0; f < 400; ++f) mm.frame(1.0, {});
        check(render::host_lighting().weather.kind == rolled, "and it changes no more");
        // Weather off: none at once, with the overhaul still on
        for (int k = 0; k < 3; ++k) press(assets::FeInput::up); // Enabled
        press(assets::FeInput::right);
        pump();
        check(render::host_lighting().weather.off && !assets::host_graphics().weather_off && assets::host_graphics().weather_mod_off &&
                  mm.is_running("graphics-overhaul") && read(priv / "mods.txt").find("off weather") != std::string::npos,
              "switching Weather off turns the weather off at once and leaves the overhaul on");
        press(assets::FeInput::right);
        pump();
        check(!render::host_lighting().weather.off && render::host_lighting().weather.kind == rolled, "switched on again: its weather back");
        open_mod("Weather");
        press(assets::FeInput::down); // Weather
        for (int k = 0; k < 7 && render::host_lighting().weather.kind != 0; ++k) press(assets::FeInput::right); // back to Clear for the rest
        check(render::host_lighting().weather.kind == 0, "and back to Clear");
        pump();

        // ==== Movable HUD ==== (research/modding/MOVABLE_HUD.md) its page, the layouts, the vertices it moves and Edit Layout
        {
            using assets::HudElement;
            const auto hud_storage = [&] { return read(priv / "mod-data" / "movable-hud" / "storage.txt"); };
            // a drawn element: a 20 x 20 quad at UI (100, 500) as the trick display, through place_hud_vertices
            const auto drawn_at = [&](HudElement e, float x, float y) {
                std::vector<render::UiVertex> v(6);
                const float corners[6][2]{{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
                for (int i = 0; i < 6; ++i) {
                    v[static_cast<std::size_t>(i)].position[0] = 2.f * (x + 20.f * corners[i][0]) / 1280.f - 1.f;
                    v[static_cast<std::size_t>(i)].position[1] = (y + 20.f * corners[i][1]) / 360.f - 1.f;
                }
                assets::hud_layout_frame();
                assets::place_hud_vertices(e, v, 0);
                return std::array<float, 2>{(v[0].position[0] + 1.f) * 640.f, (v[0].position[1] + 1.f) * 360.f};
            };
            const auto close_to = [](std::array<float, 2> a, float x, float y) { return std::abs(a[0] - x) < .05f && std::abs(a[1] - y) < .05f; };
            check(assets::hud_layout() == assets::HudLayout{} && close_to(drawn_at(HudElement::trick_display, 100.f, 500.f), 100.f, 500.f),
                  "Movable HUD starts on Retail: every element where the game draws it");
            check(assets::hud_element_for_movie("data/fe/source/screens/hud2/trickdisplay2.apt") == HudElement::trick_display &&
                      assets::hud_element_for_movie("source\\screens\\hud2\\LeaderboardHUD.apt") == HudElement::leaderboard &&
                      assets::hud_element_for_movie("source/screens/main/chyron.apt") == HudElement::music_display &&
                      !assets::hud_element_for_movie("challenge/killedit.apt"),
                  "the retail HUD movies are matched by path (any case, either slash), the music display's (main/chyron) too; the crests are not elements");
            { // the music display: a new song's card (main/chyron) is drawn at its retail place and moves with the layout
                std::vector<render::UiVertex> v;
                std::vector<render::UiBatch> b;
                const auto card = [&](int frames) { // the card's frame after `frames` frames: its bounds (UI units, what shows)
                    for (int i = 0; i < frames; ++i) { v.clear(); b.clear(); assets::hud_layout_frame(); host->now_playing_frame_for_test(1. / 60., v, b); }
                    const float w = assets::hud_view_width();
                    std::array<float, 4> r{1e9f, 1e9f, -1e9f, -1e9f};
                    for (const auto& x : v) {
                        if (x.colour[3] <= .02f) continue;
                        const float ux = (x.position[0] + 1.f) * w * .5f, uy = (x.position[1] + 1.f) * 360.f;
                        r = {std::min(r[0], ux), std::min(r[1], uy), std::max(r[2], ux), std::max(r[3], uy)};
                    }
                    return r;
                };
                host->show_now_playing(u"#Song", u"#Artist", u"#Album");
                const auto retail = card(90); // the intro is over: the card rests
                const auto drawn = assets::hud_drawn(HudElement::music_display);
                std::cout << "    music display rests at " << retail[0] << ", " << retail[1] << " .. " << retail[2] << ", " << retail[3] << '\n';
                check(host->now_playing_up() && drawn && drawn->now && retail[2] > retail[0] &&
                          std::abs(drawn->box[0] - retail[0]) < .5f && std::abs(drawn->box[1] - retail[1]) < .5f,
                      "the music display (now playing) is a Movable HUD element: the editor sees the card it drew");
                assets::HudLayout moved;
                moved[HudElement::music_display] = {150.f, -300.f, 1.f};
                assets::set_hud_layout(moved);
                const auto there = card(1);
                assets::set_hud_layout({});
                check(std::abs(there[0] - retail[0] - 150.f) < .5f && std::abs(there[1] - retail[1] + 300.f) < .5f &&
                          std::abs((there[2] - there[0]) - (retail[2] - retail[0])) < .5f,
                      "moved 150 right and 300 up, the card is drawn there at its own size");
                card(400); // its 5 s are up: the outro, then hidden
                check(!host->now_playing_up(), "the card goes away on its own as before");
                // the chyron class's FixUpString / FixUpSmallString (user, 2026-12-08: "make the text not extend out the edge instead do
                // the ..."): long lines are cut with "..." inside the card, so it draws no wider than with short ones
                host->show_now_playing(u"#A Really Really Long Song Title That Keeps Going Forever", u"#The Extremely Long Named Band Of Many Many Words",
                                       u"#An Album Name That Is Far Too Long To Fit On The Card");
                const auto long_card = card(90);
                std::cout << "    long lines: the card covers " << long_card[0] << ", " << long_card[1] << " .. " << long_card[2] << ", " << long_card[3] << '\n';
                check(std::abs(long_card[0] - retail[0]) < .5f && long_card[2] <= retail[2] + .5f,
                      "long song / artist / album lines stay inside the card (cut with ...)");
                card(400);
            }
            open_mod("Movable HUD");
            print_shown("in Movable HUD");
            check(has(u"Enabled") && has(u"Layout") && has(u"Retail") && has(u"Edit Layout") && has(u"Snap to Edges") && has(u"Reset Layout"),
                  "Movable HUD's page: Layout (Retail), Edit Layout, Snap to Edges, Reset Layout");
            press(assets::FeInput::down); // Layout
            press(assets::FeInput::right);
            check(has(u"Minimal") && assets::hud_layout()[HudElement::leaderboard].scale == .8f &&
                      hud_storage().find("layout\tn:1") != std::string::npos,
                  "Right on Layout: Minimal, every element at 80 %, saved");
            {
                const auto p = drawn_at(HudElement::trick_display, 100.f, 500.f); // its retail box 92..292 x 466..654, centre (192, 560)
                check(close_to(p, 192.f + .8f * (100.f - 192.f), 560.f + .8f * (500.f - 560.f)), "a drawn element is scaled about its retail box's centre");
            }
            press(assets::FeInput::right);
            check(has(u"Streamer") && assets::hud_layout()[HudElement::leaderboard].y == -532.f &&
                      assets::hud_layout()[HudElement::score_to_beat].y == -270.f && assets::hud_layout()[HudElement::timer] == assets::HudPlacement{},
                  "Streamer: the leaderboard and the score to beat up in the top right, the rest where it was");
            press(assets::FeInput::right);
            check(has(u"Custom 1") && assets::hud_layout() == assets::HudLayout{}, "Custom 1, never edited: the retail layout");

            // Edit Layout: A opens it over the game (the game closes the pause stack); the first element is picked
            press(assets::FeInput::down); // Edit Layout
            press(assets::FeInput::select);
            pump();
            const auto& view = assets::hud_editor_view();
            check(view.open && view.boxes.size() == assets::kHudElements && view.boxes[0].selected && view.title.find("Trick Display") == 0 &&
                      view.detail.find("Custom 1") == 0,
                  "Edit Layout opens the editor: a box for each of the 15 elements, the trick display picked, editing Custom 1");
            const auto pad_frames = [&](modding::ModPad pad, int frames) { for (int f = 0; f < frames; ++f) mm.frame(1. / 60., pad); };
            const auto tap = [&](std::uint16_t button) { pad_frames({button}, 1); pad_frames({}, 1); };
            tap(0x0200); // RB
            check(view.title.find("Trick Analyser") == 0 && view.boxes[1].selected, "RB picks the next element (the trick analyser)");
            tap(0x4000); // X: snap off, so the moves below are exact
            {
                modding::ModPad right{};
                right.move_x = 1.f;
                pad_frames(right, 30); // half a second at full tilt: 240 units
            }
            const float moved = assets::hud_layout()[HudElement::trick_analyser].x;
            check(moved > 235.f && moved < 245.f && view.detail.find("Snap to Edges Off") != std::string::npos,
                  "the left stick moves it (480 units a second at full tilt)");
            tap(0x0008); // D-pad right: one unit
            check(std::abs(assets::hud_layout()[HudElement::trick_analyser].x - moved - 1.f) < .01f, "a D-pad press nudges it one unit");
            {
                modding::ModPad grow{};
                grow.right_trigger = 255;
                pad_frames(grow, 30); // half a second: x1.58
            }
            const float scale = assets::hud_layout()[HudElement::trick_analyser].scale;
            check(scale > 1.5f && scale < 1.66f, "RT makes it bigger (x2.5 a second)");
            // the mouse: a click on the leaderboard's box picks it, a drag moves it (60 in from its left, near its bottom: the bigger
            // trick analyser now covers its left end and the picked element wins a click; the save icon and controller cam boxes
            // cover its right end)
            {
                const auto lb = view.boxes[static_cast<std::size_t>(HudElement::leaderboard)].box;
                const float x = lb[0] + 60.f, y = lb[1] + lb[3] - 12.f;
                modding::ModPad mouse{};
                mouse.pointer = std::array<float, 2>{x, y};
                pad_frames(mouse, 1);
                mouse.pointer_down = true;
                pad_frames(mouse, 1);
                mouse.pointer = std::array<float, 2>{x - 50.f, y - 100.f};
                pad_frames(mouse, 2);
                mouse.pointer_down = false;
                pad_frames(mouse, 1);
            }
            check(view.title.find("Leaderboard") == 0 && assets::hud_layout()[HudElement::leaderboard].x == -50.f &&
                      assets::hud_layout()[HudElement::leaderboard].y == -100.f,
                  "a click picks the leaderboard and dragging moves it with the mouse");
            tap(0x4000); // snap on again
            {
                modding::ModPad left{};
                left.move_x = -1.f;
                pad_frames(left, 400); // far left: it stops with 24 units on screen ... and snaps to the edge on the way
            }
            const auto lb_box = view.boxes[static_cast<std::size_t>(HudElement::leaderboard)].box;
            check(lb_box[0] + lb_box[2] >= 23.9f, "an element cannot leave the screen (24 units stay on it)");
            {
                modding::ModPad right{};
                right.move_x = .5f; // slowly back right, until its left edge comes to the screen's
                const auto left_edge_snapped = [&] {
                    return view.guide_x && *view.guide_x == 0.f &&
                           std::abs(view.boxes[static_cast<std::size_t>(HudElement::leaderboard)].box[0]) < .01f;
                };
                for (int f = 0; f < 1200 && !left_edge_snapped(); ++f) mm.frame(1. / 60., right);
            }
            check(view.guide_x && *view.guide_x == 0.f && std::abs(view.boxes[static_cast<std::size_t>(HudElement::leaderboard)].box[0]) < .01f,
                  "Snap to Edges: its left edge snaps to the screen's left edge, the guide line shown");
            tap(0x8000); // Y: the leaderboard back to its place
            check(assets::hud_layout()[HudElement::leaderboard] == assets::HudPlacement{}, "Y puts the picked element back");
            tap(0x1000); // A: saved to Custom 1
            pump();
            check(!view.open && assets::hud_layout()[HudElement::trick_analyser].x > 235.f &&
                      hud_storage().find("custom1\ts:trick_analyser=") != std::string::npos && hud_storage().find("layout\tn:3") != std::string::npos,
                  "A saves the layout to Custom 1 and closes the editor");
            // B cancels: the next edit is not kept
            open_mod("Movable HUD");
            for (int k = 0; k < 2; ++k) press(assets::FeInput::down); // Edit Layout
            press(assets::FeInput::select);
            pump();
            {
                modding::ModPad up{};
                up.move_y = 1.f;
                pad_frames(up, 30);
            }
            const auto before_cancel = assets::hud_layout()[HudElement::trick_display];
            tap(0x2000); // B
            pump();
            check(before_cancel.y < -200.f && !view.open && assets::hud_layout()[HudElement::trick_display] == assets::HudPlacement{} &&
                      assets::hud_layout()[HudElement::trick_analyser].x > 235.f,
                  "B cancels: the moves of that edit are dropped, the saved layout stays");
            // the moved trick analyser, as the game draws it
            {
                const auto p = assets::hud_layout()[HudElement::trick_analyser];
                const auto at = drawn_at(HudElement::trick_analyser, 600.f, 540.f); // retail box 586..694 x 520..624, centre (640, 572)
                check(close_to(at, 640.f + p.scale * (600.f - 640.f) + p.x, 572.f + p.scale * (540.f - 572.f) + p.y),
                      "the game draws the trick analyser where Custom 1 put it");
            }
            mm.set_enabled("movable-hud", false);
            pump();
            check(assets::hud_layout() == assets::HudLayout{} && !view.open, "Movable HUD off: the retail layout");
            mm.set_enabled("movable-hud", true);
            pump();
            check(assets::hud_layout()[HudElement::trick_analyser].x > 235.f, "on again: Custom 1 back");
            open_mod("Movable HUD");
            press(assets::FeInput::down); // Layout
            for (int k = 0; k < 3; ++k) press(assets::FeInput::right); // round to Retail
            check(has(u"Retail") && assets::hud_layout() == assets::HudLayout{}, "and back to Retail for the rest");
            // ==== 16:9 HUD Area ==== (user, 2026-12-09: "can we make it so the area for rendering UI elements can be forced to 16:9 in
            // the hud location UI") on to start with: on a screen wider than 16:9 the HUD keeps the menus' edge offset (0), its area is
            // the centred 16:9 frame and the game's own corner drawing keeps to it; off: the widescreen fix's offset and the whole
            // screen. The switch is saved and the host builds the HUD screens again with the new offset.
            {
                const auto fps_at = [&] { // the FPS counter's left edge (18 units in) as the game draws it, through place_hud_vertices
                    const float w = assets::hud_view_width();
                    std::vector<render::UiVertex> v(1);
                    v[0].position[0] = 2.f * 18.f / w - 1.f;
                    assets::hud_layout_frame();
                    assets::place_hud_vertices(HudElement::fps_counter, v, 0);
                    return (v[0].position[0] + 1.f) * w * .5f;
                };
                const auto screen = assets::apt_screen();
                check(has(u"16:9 HUD Area") && assets::apt_hud_16_9(), "Movable HUD's page has 16:9 HUD Area, on to start with");
                assets::set_apt_screen({2560, 1080}); // 21:9: 1706.7 units wide, the widescreen fix's HUD offset -181
                tick(2);
                const auto area = assets::hud_area();
                std::cout << "    21:9, 16:9 HUD Area on: area " << area[0] << " + " << area[1] << ", FPS counter at " << fps_at() << '\n';
                check(assets::apt_hud_edge_offset() == 0.0 && std::abs(area[0] - 213.33f) < .05f && area[1] == 1280.f &&
                          std::abs(fps_at() - (213.33f + 18.f)) < .05f &&
                          std::abs(assets::hud_retail_box(HudElement::controller_cam)[0] - (213.33f + 1018.f)) < .05f,
                      "on, 21:9: the HUD's edge offset is 0, its area the centred 16:9 frame, the FPS counter and controller cam in its corners");
                for (int k = 0; k < 3; ++k) press(assets::FeInput::down); // Edit Layout, Snap to Edges, 16:9 HUD Area
                press(assets::FeInput::right);
                std::cout << "    off: HUD offset " << assets::apt_hud_edge_offset() << ", HUD built at " << host->hud_built_edge_for_test() << '\n';
                check(has(u"Off") && !assets::apt_hud_16_9() && assets::apt_hud_edge_offset() == -181.0 && assets::hud_area()[0] == 0.f &&
                          std::abs(fps_at() - 18.f) < .05f && hud_storage().find("area_16_9\tb:0") != std::string::npos &&
                          host->hud_built_edge_for_test() == -181.0,
                      "Right: off, saved; the widescreen fix's offset (-181) and the whole screen; the HUD screens built again with it");
                press(assets::FeInput::right);
                check(assets::apt_hud_16_9() && hud_storage().find("area_16_9\tb:1") != std::string::npos && host->hud_built_edge_for_test() == 0.0,
                      "Right again: on, saved, the HUD built again at 0");
                assets::set_apt_screen({960, 720});
                check(assets::apt_hud_edge_offset() == 136.0 && assets::hud_area()[0] == 0.f, "below 16:9 it is TU3's own offset (136 at 4:3)");
                assets::set_apt_screen(screen);
                tick(2);
                mm.set_enabled("movable-hud", false);
                pump();
                check(!assets::apt_hud_16_9(), "Movable HUD off: no 16:9 HUD Area");
                mm.set_enabled("movable-hud", true);
                pump();
                check(assets::apt_hud_16_9(), "on again: the saved On");
            }
        }

        // ==== Custom Font ==== (research/modding/CUSTOM_FONT.md) its page, a dropped font, the sizes, the title font, a file that is
        // not a font, off and on. The host draws the request into atlases on its next frame (update_for_test does it too).
        {
            const auto font_storage = [&] { return read(priv / "mod-data" / "custom-font" / "storage.txt"); };
            const auto& request = assets::custom_font_request;
            const auto scale_y = [](const assets::AptFontBinding* b) { return b && b->native_layout ? b->native_layout->scale_y : 0.f; };
            // the trick display at x3 in switch (as hud_colour_dump drives it): the pictures of words it draws as text
            const auto trick_pictures = [&] {
                std::set<std::string> pictures;
                auto* hud = host->trick_display_screen();
                if (!hud) return pictures;
                assets::TrickDisplayInput in;
                in.available = true; in.sequence_score = 37; in.line_score = 1133; in.multiplier = 3.f; in.line_time = 1.f; in.line_capacity = 2.f;
                in.localized_trick_name = "Kickflip";
                in.stance = {true, false, false, false};
                hud->publish(in, {.new_trick = true});
                for (int i = 0; i < 40; ++i) hud->update(1. / 60.);
                for (int i = 0; i < 120; ++i) {
                    in.sequence_timer = 8; in.line_time = 1.f + i / 60.f; in.line_capacity = 6.f; in.clean = true;
                    hud->publish(in);
                    hud->update(1. / 60.);
                }
                assets::set_apt_draw_trace([&](const assets::AptDrawTraceItem& d) { if (d.font.starts_with("Custom Font picture") && !d.glow) pictures.insert(d.font); });
                std::vector<render::UiVertex> v;
                std::vector<render::UiBatch> b;
                hud->render(v, b);
                // and the 3-2-1-GO countdown at 3 and at GO
                if (auto* countdown = host->hud_countdown_screen())
                    for (const int count : {3, 0}) {
                        countdown->show(count);
                        for (int i = 0; i < 20; ++i) countdown->update(1. / 60.);
                        v.clear();
                        b.clear();
                        countdown->render(v, b);
                    }
                assets::set_apt_draw_trace({});
                return pictures;
            };
            check(!request().changes_anything() && !assets::custom_fonts() && fs::is_directory(root / "fonts"),
                  "Custom Font starts with the game's fonts, its fonts folder made");
            check(assets::hud_text_movie("data/fe/source/screens/hud2/trickdisplay2.apt") && assets::hud_text_movie("source\\Screens\\Challenge\\x.apt") &&
                      !assets::hud_text_movie("data/fe/source/screens/pause/pausemenu.apt"),
                  "HUD movies (any case, either slash) take the HUD size, the rest the menu size");
            open_mod("Custom Font");
            print_shown("in Custom Font");
            check(has(u"Body Font") && has(u"Game Font") && has(u"Title Font") && has(u"Same as Body") && has(u"HUD Text Size") &&
                      has(u"Menu Text Size") && count(u"100%") == 2 && has(u"Add a font: drop a .ttf, .otf or .woff file on the game"),
                  "its page: Body Font (Game Font), Title Font (Same as Body), HUD and Menu Text Size (100%), how to add a font");
            const auto windows_fonts = [] {
                char* windir = nullptr;
                std::size_t n = 0;
                fs::path p = (_dupenv_s(&windir, &n, "WINDIR") == 0 && windir) ? fs::path(windir) / "Fonts" : fs::path("C:/Windows/Fonts");
                std::free(windir);
                return p;
            }();
            const auto arial = windows_fonts / "arial.ttf";
            if (!fs::exists(arial)) std::cout << "    (no " << arial.string() << ": the dropped-font checks are skipped)\n";
            else {
                const auto textures = host->texture_count();
                check(mm.file_drop(arial) && fs::exists(root / "fonts" / "arial.ttf") && font_storage().find("body\ts:arial.ttf") != std::string::npos &&
                          request().body == root / "fonts" / "arial.ttf",
                      "a dropped .ttf is copied into the fonts folder and picked as the body font");
                tick();
                const auto* medium = assets::custom_font("Futura Std Medium", false);
                check(medium && medium->metrics.mapped_glyph(u'A') && medium->metrics.glyphs.size() > 150 && medium->atlas.width == 1024 &&
                          host->texture_count() == textures + 2 && assets::custom_font_status().empty(),
                      "the host draws it: Arial's glyphs for Futura Std Medium, two atlases (the letters, their blurred copy)");
                const auto body_slot = medium ? medium->atlas.slot : 0u; // (each frame that changes the fonts makes a new set: no pointers kept)
                const auto* overprint = assets::custom_font("Futura Overprint", false);
                const auto* shadow = assets::custom_font("Futura Shadow", false);
                check(overprint && overprint->atlas.slot == body_slot && shadow && shadow->atlas.slot != body_slot && shadow->metrics.mapped_glyph(u'A') &&
                          shadow->metrics.mapped_glyph(u'A')->width > medium->metrics.mapped_glyph(u'A')->width,
                      "titles (Futura Overprint) in the body font (Same as Body); the shadow style draws the blurred copy");
                {
                    const auto logo = medium ? medium->metrics.character_map.find(0x00AB) : decltype(medium->metrics.character_map)::const_iterator{};
                    const auto quote = medium ? medium->metrics.character_map.find(0x2020) : logo;
                    const auto* shadow_logo = shadow ? shadow->metrics.mapped_glyph(0x00AB) : nullptr;
                    check(medium && logo != medium->metrics.character_map.end() && logo->second == 0x100AB && medium->metrics.mapped_glyph(0x00BB) &&
                              medium->metrics.character_map.at(0x00BB) == 0x100BB && quote != medium->metrics.character_map.end() &&
                              quote->second != 0x100AB && medium->metrics.mapped_glyph(0x00AB)->advance > 3.f * medium->metrics.mapped_glyph(0x2020)->advance &&
                              shadow_logo && shadow->metrics.character_map.at(0x00AB) == 0x100AB,
                          "the game's skate. logo (U+00AB) and bolt (U+00BB) are kept, copied into the atlases; U+2020 is Arial's <<");
                }
                check(has(u"Arial"), "the open page shows Arial as the body font");
                check(std::abs(scale_y(assets::custom_font("Futura Std Medium", true)) - scale_y(medium)) < 1e-6f && assets::custom_label_scale() != 1.f,
                      "HUD and menu text the same size (both 100%); the world labels sized to the font");
                // the trick display's pictures of words (the multiplier's x3, the SWITCH stance word) in the font
                {
                    const auto pictures = trick_pictures();
                    for (const auto& p : pictures) std::cout << "    drawn: " << p << '\n';
                    check(pictures.contains("Custom Font picture 'SWITCH'") && pictures.contains("Custom Font picture 'x3'") &&
                              pictures.contains("Custom Font picture '3'") && pictures.contains("Custom Font picture 'Go!'"),
                          "the HUD's pictures of words in the font: the trick display's x3 and SWITCH, the countdown's 3 and Go!");
                }
                // HUD Text Size: 110%
                for (int k = 0; k < kOwnRows + 2; ++k) press(assets::FeInput::down);
                press(assets::FeInput::right);
                press(assets::FeInput::right);
                tick();
                const auto* hud = assets::custom_font("Futura Std Medium", true);
                medium = assets::custom_font("Futura Std Medium", false);
                check(request().hud_size == 1.1f && has(u"110%") && font_storage().find("hud_size\tn:110") != std::string::npos &&
                          std::abs(scale_y(hud) / scale_y(medium) - 1.1f) < 1e-4f,
                      "Right twice on HUD Text Size: 110%, saved, HUD text 1.1 times the menu's");
                // Title Font: Game Font
                press(assets::FeInput::up);
                press(assets::FeInput::right);
                tick();
                check(request().title_game && font_storage().find("title\ts:game") != std::string::npos && !assets::custom_font("Futura Overprint", false) &&
                          assets::custom_font("Futura Overprint", true) && assets::custom_font("Futura Overprint", true)->atlas.slot != body_slot,
                      "Title Font: Game Font keeps the game's title font (the HUD's at 110%)");
                press(assets::FeInput::left);
                tick();
                check(!request().title_game && request().title.empty() && assets::custom_font("Futura Overprint", false), "Left: Same as Body again");
                // a file that is not a font: taken (it has a font's name), refused when drawn; the status says why
                write(root / "drop" / "notes.otf", "not a font\n");
                check(mm.file_drop(root / "drop" / "notes.otf") && request().body == root / "fonts" / "notes.otf", "a text file called .otf is copied and picked");
                tick();
                check(!assets::custom_font_status().empty() && !assets::custom_font("Futura Std Medium", false) && assets::custom_font("Futura Std Medium", true),
                      "it cannot be drawn: the game's font (the HUD still at 110%), and the status says why: " + assets::custom_font_status());
                // Body Font back to Arial (the list: Game Font, Arial, notes)
                press(assets::FeInput::up);
                press(assets::FeInput::left);
                tick();
                check(request().body == root / "fonts" / "arial.ttf" && assets::custom_font("Futura Std Medium", false) && assets::custom_font_status().empty(),
                      "Left on Body Font: Arial again");
                mm.set_enabled("custom-font", false);
                pump();
                tick();
                check(!request().changes_anything() && !assets::custom_fonts() && assets::custom_label_scale() == 1.f && trick_pictures().empty(),
                      "Custom Font off: the game's fonts (and the trick display's own pictures)");
                mm.set_enabled("custom-font", true);
                pump();
                tick();
                check(request().body == root / "fonts" / "arial.ttf" && request().hud_size == 1.1f && assets::custom_font("Futura Std Medium", false) &&
                          host->texture_count() == textures + 2,
                      "on again: Arial at 110% on the HUD, in the same two atlases");
                // back to the game's font for the rest
                open_mod("Custom Font");
                press(assets::FeInput::down); // Body Font
                for (int k = 0; k < 3 && !request().body.empty(); ++k) press(assets::FeInput::left);
                for (int k = 0; k < 2; ++k) press(assets::FeInput::down); // HUD Text Size
                press(assets::FeInput::left);
                press(assets::FeInput::left);
                tick();
                check(!request().changes_anything() && !assets::custom_fonts(), "and back to the game's font for the rest");
            }
        }

        // ==== HUD Style ==== (research/modding/HUD_STYLE.md) HUD Options > HUD Style: the HUD row (Skate 3 / Skate 2 / Skate 1) builds the
        // HUD screens from that game's own movies (Skate 2's found as "skate 2 data\data" up the tree or SKATE2_DATA, Skate 1's from
        // SKATE1_DATA: without them those checks are skipped); the menus stay Skate 3's.
        {
            const auto style_storage = [&] { return read(priv / "mod-data" / "hud-style" / "storage.txt"); };
            const auto source = [&] { auto* hud = host->trick_display_screen(); return hud ? std::string(hud->source()) : std::string(); };
            const auto draws = [&] { // the trick display with a trick up: something drawn
                auto* hud = host->trick_display_screen();
                if (!hud) return false;
                assets::TrickDisplayInput in;
                in.available = true; in.sequence_score = 37; in.line_score = 120; in.multiplier = 1.5f; in.line_time = 2.f; in.line_capacity = 6.f;
                in.localized_trick_name = "Kickflip";
                hud->publish(in, {.new_trick = true});
                for (int i = 0; i < 40; ++i) hud->update(1. / 60.);
                std::vector<render::UiVertex> v;
                std::vector<render::UiBatch> b;
                hud->render(v, b);
                hud->publish({});
                return !v.empty();
            };
            // the online event log (chat) with a line added: its first line holds the text and is shown (user 2026-12-12: "when person
            // switches there hud to skate 1/2 ui on they cant see chat": Skate 2's movie never kept its lines)
            const auto chat_shows = [&] {
                auto* log = host->hud_eventlog_screen();
                if (!log) return false;
                log->clear();
                log->add("#[Tester]: hello chat");
                for (int i = 0; i < 40; ++i) log->update(1. / 60.);
                const auto state = log->describe();
                log->clear();
                log->update(1. / 60.);
                std::cout << "    event log:" << state << '\n';
                return state.find("line0=shown '[Tester]: hello chat'") != std::string::npos;
            };
            // Skate 2's big-trick popups (user 2026-12-15: "when it has like the tricks in a sequence it just says undefined"): a 5-trick
            // sequence and a pedestrian cleared, as context_tricks_skate2, written by the movie itself
            const auto popups = [&] {
                auto* hud = host->trick_display_screen();
                if (!hud) return std::string();
                assets::TrickDisplayInput in;
                in.available = true; in.localized_trick_name = "Kickflip";
                in.context_tricks_skate2 = {assets::AptValue::of(7.0)};
                for (int i = 0; i < 7; ++i)
                    for (const double v : i == 0 ? std::vector<double>{1, 0, 10, 0, 5, 0, 0, 1, 0} : i == 1 ? std::vector<double>{1, 1, 0, 0, 0, 0, 0, 1, 0}
                                                                                                 : std::vector<double>(9, 0.0))
                        in.context_tricks_skate2.push_back(assets::AptValue::of(v));
                hud->publish(in, {.new_trick = true, .context_changed = true});
                for (int i = 0; i < 40; ++i) hud->update(1. / 60.);
                std::string shown;
                for (const char* path : {"bigTrick_mc0.dmo1_mc.title", "bigTrick_mc1.dmo1_mc.title"}) {
                    const auto* field = hud->player()->root().find(path);
                    shown += (shown.empty() ? "" : " | ") + (field ? assets::fe_utf8(field->text()) : std::string("(none)"));
                }
                hud->publish({});
                std::cout << "    Skate 2 popups: " << shown << '\n';
                return shown;
            };
            using G = assets::HudGame;
            check(host->hud_game() == G::skate3 && source().ends_with("hud2/trickdisplay2.apt") && !source().starts_with("[Skate") && draws() &&
                      chat_shows(),
                  "HUD Style starts on Skate 3's HUD (its chat line shown)");
            open_mod("HUD Style");
            print_shown("in HUD Style");
            check(has(u"HUD") && has(u"Skate 3") && has(u"The pause menu and the other menus stay Skate 3's"),
                  "its page: HUD (Skate 3), the menus staying Skate 3's");
            press(assets::FeInput::down); // HUD
            press(assets::FeInput::right);
            tick();
            check(style_storage().find("game\ts:skate2") != std::string::npos && has(u"Skate 2"), "Right: Skate 2, saved");
            if (assets::hud_game_available(G::skate2)) {
                check(host->hud_game() == G::skate2 && source().starts_with("[Skate 2] ") && source().ends_with("hud2/trickdisplay2.apt") && draws() &&
                          host->hud_central_screen() && host->hud_leaderboard_screen() && host->hud_countdown_screen() && chat_shows(),
                      "Skate 2's HUD: its trickdisplay2 runs and draws, the other HUD screens are there, its chat line is shown");
                check(popups() == "Tricks in Sequence 5 | Over: Pedestrian", "Skate 2's big-trick popups: \"Tricks in Sequence 5\", \"Over: Pedestrian\" (not undefined)");
            } else check(host->hud_game() == G::skate3 && has(u"Needs your Skate 2 game files"), "without Skate 2's files: Skate 3's HUD, the page says so");
            press(assets::FeInput::right);
            tick();
            check(style_storage().find("game\ts:skate1") != std::string::npos && has(u"Skate 1"), "Right: Skate 1, saved");
            if (assets::hud_game_available(G::skate1))
                check(host->hud_game() == G::skate1 && source().starts_with("[Skate 1] ") && source().ends_with("hudComponents/trickdisplay.apt") &&
                          host->trick_display_screen()->skate1() && draws() && host->hud_timer_screen() && host->hud_timer_screen()->skate1() &&
                          chat_shows(),
                      "Skate 1's HUD: its trick display (hudComponents/trickdisplay) runs and draws, its timer is Skate 1's timerhud, chat shown");
            else std::cout << "    (no SKATE1_DATA: the Skate 1 checks are skipped)\n";
            press(assets::FeInput::right);
            tick();
            check(style_storage().find("game\ts:skate3") != std::string::npos && host->hud_game() == G::skate3 && !source().starts_with("[Skate") && draws(),
                  "Right again: back to Skate 3's own HUD");
            if (assets::hud_game_available(G::skate2)) {
                press(assets::FeInput::right); // Skate 2
                tick();
                mm.set_enabled("hud-style", false);
                pump();
                tick();
                check(host->hud_game() == G::skate3 && !source().starts_with("[Skate"), "HUD Style off: Skate 3's HUD");
                mm.set_enabled("hud-style", true);
                pump();
                tick();
                check(host->hud_game() == G::skate2 && source().starts_with("[Skate 2] "), "on again: Skate 2's, as saved");
                open_mod("HUD Style");
                press(assets::FeInput::down);
                press(assets::FeInput::left);
                tick();
                check(host->hud_game() == G::skate3 && style_storage().find("game\ts:skate3") != std::string::npos, "and back to Skate 3's for the rest");
            }
        }

        // ==== the ocean ==== the Water section: quality presets over the sea's parts, each still switchable (research/WATER.md 7c)
        open_graphics_section(GraphicsSection::water);
        print_shown("in Water");
        check(has(u"Water Shader") && has(u"Water Quality") && has(u"High") && has(u"Ocean") && has(u"Reflection Detail") && has(u"Fine Waves") &&
                  has(u"Shore Foam") && has(u"Caustics") && has(u"Sun Glitter") && has(u"Whitecaps") && has(u"Crest Light") && !has(u"Live Reflections") &&
                  graphics_panel_fits(),
              "Water lists Water Shader, its quality presets and the sea's parts within the viewport, High by default");
        check(render::host_lighting().water.shader && render::host_lighting().water.ocean && render::host_lighting().water.reflection_detail == 2,
              "High: the overhaul's water, the ocean, 1280 x 720 reflections");
        // Water Shader off (user, 2026-12-03: "make it so the water shader can be completely turned off and it used retail while in
        // graphics overhaul"): the game's own water with the rest of the overhaul (Live Reflections too) still on
        press(assets::FeInput::right); // Water Shader: Off
        check(!render::host_lighting().water.shader && render::host_lighting().live_reflections && render::host_lighting().water.ocean &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("water_shader\tb:0") != std::string::npos,
              "Water Shader off: the game's own water, Live Reflections and the parts' settings kept, and it is saved");
        press(assets::FeInput::right); // Water Shader: On
        check(render::host_lighting().water.shader && has(u"High"), "Water Shader on again: High as before");
        press(assets::FeInput::down); // Water Quality
        press(assets::FeInput::right); // Ultra
        check(has(u"Ultra") && render::host_lighting().water.reflection_detail == 3, "Right on Water Quality picks Ultra");
        press(assets::FeInput::right); // wraps to Off
        check(!render::host_lighting().water.shader && render::host_lighting().water.reflection_detail == 3,
              "past Ultra Water Quality reads Off: Water Shader off, the parts left as they were");
        press(assets::FeInput::right); // Low
        check(has(u"Low") && render::host_lighting().water.shader && render::host_lighting().water.reflection_detail == 0 && !render::host_lighting().water.fine_waves &&
                  !render::host_lighting().water.caustics && render::host_lighting().water.ocean,
              "Low keeps the ocean with the small reflection and none of its extras");
        for (int k = 0; k < 4; ++k) press(assets::FeInput::down); // Shore Foam
        press(assets::FeInput::right);
        check(render::host_lighting().water.shore_foam && has(u"Custom") &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("water_shore_foam\tb:1") != std::string::npos,
              "Shore Foam switches on alone: the quality reads Custom, and it is saved");
        for (int k = 0; k < 4; ++k) press(assets::FeInput::up); // Water Quality
        press(assets::FeInput::left); // from Custom: Ultra
        press(assets::FeInput::left); // High again
        check(has(u"High") && render::host_lighting().water.reflection_detail == 2 && render::host_lighting().water.caustics,
              "Left steps back to High");

        // ==== performance mode ==== Video Settings > Performance Mode (render/host_sky.hpp): the renderer draws the retail look,
        // the overhaul's own settings stay as they are (they come back when it is off), and its page says it is paused
        render::set_host_performance_mode(true);
        open_mod("Graphics Overhaul");
        print_shown("in Graphics Overhaul, Performance Mode on");
        const auto drawn = render::host_lighting(), kept = render::published_host_lighting();
        check(has(u"Paused") && !drawn.water.ocean && !drawn.live_reflections && !drawn.neon_indicators && drawn.fog == 0 &&
                  drawn.street_lamps == 0 && !drawn.dynamic_shadows && kept.water.ocean && kept.water.caustics && kept.street_lamps == 1,
              "Performance Mode: the game's own lighting without dynamic shadows is drawn, the overhaul's settings are kept, and its page reads Paused");
        render::set_host_performance_mode(false);
        open_mod("Graphics Overhaul");
        check(!has(u"Paused") && render::host_lighting().water.caustics && render::host_lighting().street_lamps == 1,
              "Performance Mode off: the overhaul's look is back");

        open_graphics_section(GraphicsSection::enhancements);
        check(has(u"Scene Refinements") && has(u"Reflections") && has(u"Live") && has(u"Foliage Season") && has(u"Original") &&
                  has(u"Subsurface Skin") && has(u"Neon Indicators") && graphics_panel_fits(),
              "Enhancements groups rendering upgrades and foliage palettes within the viewport");
        press(assets::FeInput::right);
        check(!render::host_lighting().scene_refinements, "Scene Refinements can be switched off");
        press(assets::FeInput::right);
        check(render::host_lighting().scene_refinements, "Scene Refinements can be switched back on");
        press(assets::FeInput::down); // Reflections: Live, Baked Cube Maps, Game Cube Maps
        press(assets::FeInput::right);
        check(has(u"Baked Cube Maps") && !render::host_lighting().live_reflections && render::host_lighting().baked_reflections &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("reflections\ts:baked") != std::string::npos,
              "Reflections: Baked Cube Maps leaves the live cube out and keeps the probes, and it is saved");
        press(assets::FeInput::right);
        check(has(u"Game Cube Maps") && !render::host_lighting().live_reflections && !render::host_lighting().baked_reflections,
              "Reflections: Game Cube Maps is neither");
        press(assets::FeInput::right);
        check(has(u"Live") && render::host_lighting().live_reflections && !render::host_lighting().baked_reflections,
              "Reflections: back to Live");
        press(assets::FeInput::down); // Foliage Season
        for (int step = 0; step < 3; ++step) press(assets::FeInput::right);
        check(has(u"Autumn") && render::host_lighting().foliage_season == 3 &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("foliage_season\ts:autumn") != std::string::npos,
              "Autumn reaches the renderer and persists with the Graphics Overhaul settings");
        press(assets::FeInput::right);
        press(assets::FeInput::right);
        check(has(u"Cherry Blossom") && render::host_lighting().foliage_season == 5 &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("foliage_season\ts:cherry_blossom") != std::string::npos,
              "Cherry Blossom reaches the renderer and persists");
        press(assets::FeInput::right);
        check(render::host_lighting().foliage_season == 0, "The season selector wraps back to Original");
        press(assets::FeInput::down); // Subsurface Skin
        press(assets::FeInput::left);
        check(!assets::host_graphics().subsurface_skin && render::host_lighting().skin_scatter == 0.f,
              "Subsurface Skin turns off in the renderer");
        press(assets::FeInput::right);
        check(render::host_lighting().skin_scatter == 1.f, "Subsurface Skin turns on again");
        press(assets::FeInput::down); // Neon Indicators
        press(assets::FeInput::left);
        check(!assets::host_graphics().neon_indicators && !render::host_lighting().neon_indicators,
              "Neon Indicators turns off in the renderer");
        press(assets::FeInput::right);
        check(render::host_lighting().neon_indicators, "Neon Indicators turns on again");
        press(assets::FeInput::down); // Surface Detail (Skater XL maps' normal / mask / height maps; on by default)
        assets::host_graphics_tick();
        check(has(u"Surface Detail") && assets::host_graphics().surface_detail && render::host_lighting().surface_detail,
              "Surface Detail is on by default, in the renderer too");
        press(assets::FeInput::left);
        assets::host_graphics_tick();
        check(!assets::host_graphics().surface_detail && !render::host_lighting().surface_detail &&
                  read(priv / "mod-data" / "graphics-overhaul" / "storage.txt").find("surface_detail\tb:0") != std::string::npos,
              "Left on Surface Detail turns it off, and it is saved");
        press(assets::FeInput::right);
        assets::host_graphics_tick();
        check(assets::host_graphics().surface_detail, "Right turns Surface Detail on again");
        press(assets::FeInput::down); // Ambient Occlusion (the Skater XL maps' own; on by default)
        assets::host_graphics_tick();
        check(has(u"Ambient Occlusion") && assets::host_graphics().ambient_occlusion && render::host_lighting().ambient_occlusion,
              "Ambient Occlusion is on by default, in the renderer too");
        press(assets::FeInput::left);
        assets::host_graphics_tick();
        check(!assets::host_graphics().ambient_occlusion && !render::host_lighting().ambient_occlusion,
              "Left on Ambient Occlusion turns it off");
        press(assets::FeInput::right);
        assets::host_graphics_tick();
        check(assets::host_graphics().ambient_occlusion, "Right turns Ambient Occlusion on again");
        press(assets::FeInput::back);
        check(has(u"Sun & Shadows") && has(u"Editing Tools") && !has(u"Scene Refinements"),
              "Back from Enhancements returns to the Graphics Overhaul overview");

        open_graphics_section(GraphicsSection::tools);
        check(has(u"Lamp Editor") && has(u"Glow Painter") && graphics_panel_fits(), "Editing Tools puts both editors on one page");
        press(assets::FeInput::right);
        check(assets::take_debug_camera_state() == true, "enabling Lamp Editor requests freecam");
        load_district("EditorTest", 0);
        assets::set_debug_camera_active(true);
        pump();
        const auto frame = [&](modding::ModPad pad) { mm.frame(1. / 60., pad); };
        const auto tap = [&](std::uint16_t button) { frame({button}); pump(); };
        const auto mouse = [&](float x, float y, bool down) {
            modding::ModPad pad;
            pad.pointer = std::array{x,y};
            pad.pointer_down = down;
            frame(pad);
        };
        const auto click = [&](float x, float y) { mouse(x,y,true); mouse(x,y,false); };
        constexpr std::uint16_t a = 0x1000, b = 0x2000, y = 0x8000, lb = 0x0100, rb = 0x0200;
        tap(rb);
        check(assets::lamp_editor_panel().title == "Add light" && assets::lamp_editor_panel().widgets.size() == 7,
              "a short RB opens the five-fixture library");
        click(100.f, 145.f);
        check(assets::lamp_editor_panel().grabbing && render::host_lamps()->heads[0][2] == 6.f,
              "a fixture tracks the crosshair six metres ahead in open air");
        wall_z = 12.f;
        tap(a);
        check(render::host_lamps()->heads[0] == std::array{0.f, 5.f, 11.75f},
              "Place samples the current collision surface and offsets the light out of the wall");
        tap(y);
        check(assets::lamp_editor_panel().title == "Point", "Y inspects the selected fixture");
        click(100.f, 175.f);
        check(assets::lamp_editor_panel().colour_wheel, "the Colour button opens the editor");
        mouse(209.f, 258.f, true);
        mouse(87.1f, 258.f, true);
        mouse(87.1f, 258.f, false);
        const auto cyan = render::host_lamps()->head_styles.front();
        check(cyan.custom_colour && cyan.colour[0] < .001f && cyan.colour[1] > .99f && cyan.colour[2] > .99f,
              "dragging the wheel previews cyan rather than resetting the thumbstick hue");
        click(380.f, 670.f);
        check(!render::host_lamps()->head_styles.front().custom_colour, "clicking Cancel restores the previous colour");
        click(100.f, 175.f);
        click(87.1f, 258.f);
        click(195.f, 490.f);
        check(assets::lamp_editor_panel().value > .43f && assets::lamp_editor_panel().value < .51f,
              "the brightness slider can be clicked directly without changing hue");
        click(76.f, 670.f);
        tap(b);
        const auto lamp_file = priv / "mod-data" / "graphics-overhaul" / "lamps" / "EditorTest.txt";
        auto saved_text = [&] {
            std::ifstream in(lamp_file, std::ios::binary);
            return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>{});
        };
        const std::string original = saved_text();
        const auto source = render::host_lamps()->heads[0];
        frame({lb});
        check(assets::lamp_editor_panel().title == "Paste light" && render::host_lamps()->heads.size() == 1 && saved_text() == original,
              "holding LB copies the source immediately without creating a saved light");
        editor_camera[0] = 2.f;
        frame({lb});
        const auto retargeted = render::host_lamps();
        check(retargeted->heads.size() == 2 && retargeted->heads[0] == source &&
              retargeted->heads[1] == std::array{2.f, 5.f, 11.75f} && saved_text() == original,
              "the paste preview follows the moving camera's crosshair");
        frame({lb | a});
        const auto first_paste = saved_text();
        check(assets::lamp_editor_panel().grabbing && render::host_lamps()->heads.size() == 2 && first_paste != original,
              "LB and A save a paste and leave the copied fixture in hand");
        frame({lb | a});
        check(first_paste == saved_text(), "holding A does not repeat a paste");
        frame({lb});
        editor_camera[0] = 4.f;
        frame({lb | a});
        const std::string after_copy = saved_text();
        const auto placed = render::host_lamps();
        check(assets::lamp_editor_panel().grabbing && placed->heads.size() == 3 &&
              placed->heads[0] == source && placed->heads[1] == std::array{2.f, 5.f, 11.75f} &&
              placed->heads[2] == std::array{4.f, 5.f, 11.75f} &&
              placed->head_styles[0].colour == placed->head_styles[2].colour &&
              placed->head_styles[0].range == placed->head_styles[2].range && after_copy != first_paste,
              "a second A press pastes the same fixture at the new target without refreshing LB");
        editor_camera[0] = 5.f;
        frame({lb});
        check(render::host_lamps()->heads.size() == 4 && after_copy == saved_text(),
              "the preview after two pastes is still transient");
        frame({a});
        check(!assets::lamp_editor_panel().grabbing && render::host_lamps()->heads.size() == 3 && after_copy == saved_text(),
              "releasing LB discards the preview without turning a simultaneous A press into a fresh fixture");
        pump();
        frame({lb});
        frame({lb | b});
        frame({lb});
        frame({lb | a});
        check(!assets::lamp_editor_panel().grabbing && after_copy == saved_text(),
              "B ends a paste session and held LB cannot start a new fixture");
        pump();
        editor_camera[0] = 6.f;
        click(640.f, 670.f);
        check(assets::lamp_editor_panel().title == "Paste light", "clicking Copy enters a mouse paste session");
        mouse(640.f, 360.f, true);
        mouse(700.f, 320.f, true);
        mouse(700.f, 320.f, false);
        check(assets::lamp_editor_panel().grabbing && render::host_lamps()->heads.size() == 4 &&
              render::host_lamps()->heads[3][1] > source[1], "releasing a mouse drag pastes and leaves the copy in hand");
        tap(b);
        editor_camera[0] = 8.f;
        tap(a);
        check(!assets::lamp_editor_panel().grabbing && render::host_lamps()->heads.size() == 5 &&
              render::host_lamps()->heads.back() == std::array{8.f, 5.f, 11.75f},
              "A in freecam places the active fixture immediately outside a paste session");

        const std::array forms{render::HostLampForm::radial, render::HostLampForm::flood,
                               render::HostLampForm::softbox, render::HostLampForm::tube};
        const std::array ranges{28.f, 55.f, 9.f, 12.f};
        for (std::size_t i = 0; i < forms.size(); ++i) {
            editor_camera[0] += 2.f;
            tap(rb);
            click(100.f, 150.f + 62.f * static_cast<float>(i + 1));
            tap(a);
            const auto fixture = render::host_lamps()->spot_styles.back();
            check(fixture.form == forms[i] && fixture.range == ranges[i], "fixture sends its own emission form and reach to the renderer");
            if (i == 0) {
                const auto at_surface = render::host_lamps()->spots.front();
                check(at_surface[5] == -1.f, "a new spotlight faces into the scene when placed on a wall");
                tap(y);
                click(100.f, 410.f);
                check(assets::lamp_editor_panel().title == "Aim light", "the inspector starts aiming a directional fixture in freecam");
                wall_z = 5.f;
                editor_camera[0] += 1.f;
                tap(a);
                const auto aimed = render::host_lamps()->spots.front();
                check(aimed[0] == at_surface[0] && aimed[2] == at_surface[2] && aimed[3] > .1f && aimed[5] < -.5f,
                      "confirming aim points the beam at the camera's target while keeping the light in place");
                wall_z = 12.f;
            }
        }
        // The selected fixture is still a tube. Quick delete finds the nearest
        // point by world distance without depending on selection or aim.
        constexpr std::uint16_t r3 = 0x0080;
        editor_camera = {2.f, 5.f, 11.70f, 0.f, 0.f, -1.f};
        const std::array<float, 3> nearest{2.f, 5.f, 11.75f};
        frame({r3});
        const auto first_delete = saved_text();
        const auto after_delete = render::host_lamps();
        check(after_delete->heads.size() == 4 && after_delete->spots.size() == 4 &&
              std::find(after_delete->heads.begin(), after_delete->heads.end(), nearest) == after_delete->heads.end(),
              "R3 deletes the light closest to the camera even when a different light is selected");
        frame({r3});
        check(saved_text() == first_delete && render::host_lamps()->heads.size() == 4,
              "holding the delete shortcut deletes only one fixture");
        pump();
        editor_camera[0] = 4.f;
        const auto& buttons = assets::lamp_editor_panel().widgets;
        const auto delete_button = std::find_if(buttons.begin(), buttons.end(), [](const auto& item) {
            return item.label == "Delete nearest";
        });
        check(delete_button != buttons.end(), "the world toolbar exposes a mouse action for nearest-light deletion");
        if (delete_button != buttons.end())
            click(delete_button->rect.x + 37.f, delete_button->rect.y + 18.f);
        check(render::host_lamps()->heads.size() == 3 && saved_text() != first_delete,
              "clicking Delete nearest saves the second deletion immediately");

        const auto blocked = lamp_file.parent_path() / "BlockedLamps.txt";
        const auto recovery = lamp_file.parent_path() / "BlockedLamps.txt.recovery";
        std::filesystem::create_directory(blocked); // force atomic replacement to fail
        load_district("BlockedLamps", 0);
        pump();
        editor_camera = {7.001f, 5.f, 0.f, 0.f, 0.f, 1.f};
        tap(rb);
        click(100.f, 145.f);
        tap(a);
        check(std::filesystem::is_regular_file(recovery) && render::host_lamps()->heads.size() == 1,
              "a failed primary write saves the new light in the district recovery file");
        if (std::filesystem::is_regular_file(recovery)) {
            const auto restart_file = lamp_file.parent_path() / "RecoveredLamps.txt.recovery";
            std::filesystem::copy_file(recovery, restart_file);
            load_district("RecoveredLamps", 0); // no in-memory edit for this district
            pump();
            const auto lamps = render::host_lamps();
            check(lamps->heads.size() == 1 && lamps->heads[0] == std::array{7.001f, 5.f, 11.75f},
                  "a district can reload and promote a durable recovery file with exact placement");
            std::filesystem::remove(blocked); // remove only the test's empty obstruction
            mm.frame(1.1, {});
            check(std::filesystem::is_regular_file(blocked) && !std::filesystem::exists(recovery),
                  "the primary save is retried even after leaving the edited district");

            tap(r3);
            load_district("Plain", 0);
            pump();
            load_district("RecoveredLamps", 1);
            pump();
            check(render::host_lamps()->heads.empty() && render::host_lamps()->spots.empty(),
                  "deleting the last light persists an empty list across district reload");
        }
        load_district("EditorTest", 0);
        pump();
        tap(b);
        check(assets::take_debug_camera_state() == false && assets::lamp_editor_panel().title.empty(),
              "exiting leaves the editor-owned camera and clears the toolbar");
        assets::set_debug_camera_active(false);
        load_district("Plain", 0);
        pump();
        load_district("EditorTest", 0);
        pump();
        const auto restored = render::host_lamps();
        check(restored->heads.size() == 3 && restored->spots.size() == 4 && restored->spot_styles[1].form == render::HostLampForm::flood &&
              restored->spot_styles[3].form == render::HostLampForm::tube && restored->head_styles[1].custom_colour,
              "district reload preserves fixture forms, deletions, and the applied colour");
        render::set_host_lamps(nullptr);
        pump();
        check(!assets::host_graphics().debug_camera && assets::host_graphics().street_lamps == 1,
              "leaving Lamp Editor restores Street Lamps Auto");


        // The visual picker uses the rendered face, so thin signs do not need collision.
        {
            render::VisualMapData scene;
            scene.materials.resize(3);
            scene.materials[1].albedo = 1;
            scene.materials[1].flags = render::visual_material_flags::culls_back;
            scene.materials[2].albedo = 2;
            const std::array positions{std::array{-1.f,-1.f},std::array{0.f,1.f},std::array{1.f,-1.f}};
            const std::array texcoords{std::array{0.f,0.f},std::array{.5f,1.f},std::array{1.f,0.f}};
            for (std::uint32_t face = 0; face < 2; ++face) for (std::size_t i = 0; i < 3; ++i) {
                assets::SkateVertex point{};
                point.position[0] = positions[i][0]; point.position[1] = positions[i][1];
                point.position[2] = face ? 4.f : 8.f;
                point.material = face ? 1 : 2;
                point.uv[0] = texcoords[i][0]; point.uv[1] = texcoords[i][1];
                scene.opaque_indices.push_back(static_cast<std::uint32_t>(scene.vertices.size()));
                scene.vertices.push_back(point);
            }
            scene.map_opaque_count = 6;
            std::array<assets::SkateTexture,2> targets{};
            targets[0].name = "bright sign"; targets[1].name = "back wall";
            render::GlowPaintPicker picker;
            picker.reset(scene,targets);
            const auto picked = picker.pick({{0,0,0},{0,0,1}});
            check(picked && picked->texture == "bright sign" && picked->uv == std::array{.5f,.5f},
                  "the visual ray selects the front sign and interpolates the UV coordinates");
            check(!picker.pick({{4,4,0},{0,0,1}}), "rays outside the geometry hit no texture");
            const auto wrap = std::make_unique<render::GlowMask>();
            render::paint_glow(*wrap,{0.f,.5f},8.f,1.f,false,false,0x0000ff00u);
            const std::size_t mid = (render::glow_mask_size/2) * render::glow_mask_size;
            check(((*wrap)[mid] >> 24) > 200 && ((*wrap)[mid+render::glow_mask_size-1] >> 24) > 200,
                  "brush wraps smoothly across a tiled texture boundary");
            render::paint_glow(*wrap,{0.f,.5f},8.f,1.f,false,false,0x000000ffu);
            check(((*wrap)[mid] & 0x00ffffffu) == 0x000000ffu, "a new colour can paint over full-strength glow");
            assets::SkateTexture sign;
            sign.width = 4; sign.height = 2;
            for (int row = 0; row < 2; ++row) {
                for (int col = 0; col < 4; ++col) {
                    const unsigned char red = col < 2 ? 0 : 144;
                    sign.rgba.insert(sign.rgba.end(),{red,0,0,255});
                }
            }
            const auto sign_mask = render::refine_sign_texture(sign,nullptr,.67f);
            check(sign_mask && sign.width == 16 && sign.height == 8, "a small sign is upscaled from its loaded texels");
            const auto panel = (*sign_mask)[mid+500];
            check((*sign_mask)[mid] == 0 && (panel & 0x00ffffffu) == 144u && (panel >> 24) > 0 && (panel >> 24) < 65,
                  "automatic sign glow preserves broad panel colour, caps its bloom and skips the dark backing");
            sign.name = "panel";
            assets::SkateMap sign_map;
            sign_map.textures.push_back(std::move(sign));
            sign_map.materials.emplace_back().textures[0] = 1;
            for (const auto& pos : {std::array{0.f,0.f,0.f},std::array{2.f,0.f,0.f},std::array{0.f,2.f,0.f}}) {
                assets::SkateVertex v{};
                std::copy(pos.begin(),pos.end(),v.position);
                v.uv[0] = .90f; v.uv[1] = .5f;
                v.material = 1;
                sign_map.geometry.vertices.push_back(v);
            }
            sign_map.geometry.indices = {0,1,2};
            const auto lights = render::sign_glow_lights(sign_map,{{"panel",sign_mask}});
            check(lights.size() == 1 && lights.front().normal.z > .99f && lights.front().radiance.x > 0.f &&
                  lights.front().radiance.y == 0.f && lights.front().range > 4.f,
                  "sign light follows the illuminated texture colour and the front of its world geometry");

            // Painted lamp bulbs: one lamp-post texture placed twice (two posts 20 m apart, each a 0.4 m square bulb face of two
            // triangles, uv 0..1), the bulb painted in the texture's upper-right quarter -> one light per post, at the paint.
            render::VisualMapData posts;
            posts.materials.resize(2);
            posts.materials[1].albedo = 1;
            for (const float x0 : {0.f, 20.f}) {
                const std::array<std::array<float,4>,4> corners{{{0.f,0.f,0.f,0.f},{.4f,0.f,1.f,0.f},{.4f,.4f,1.f,1.f},{0.f,.4f,0.f,1.f}}};
                const auto first = static_cast<std::uint32_t>(posts.vertices.size());
                for (const auto& c : corners) {
                    assets::SkateVertex v{};
                    v.position[0] = x0 + c[0]; v.position[1] = 5.f + c[1]; v.position[2] = 3.f;
                    v.uv[0] = c[2]; v.uv[1] = c[3];
                    v.material = 1;
                    posts.vertices.push_back(v);
                }
                for (const std::uint32_t k : {0u,1u,2u,0u,2u,3u}) posts.opaque_indices.push_back(first + k);
            }
            posts.map_opaque_count = static_cast<std::uint32_t>(posts.opaque_indices.size());
            std::array<assets::SkateTexture,1> post_textures{};
            post_textures[0].name = "univ/lamp-post";
            render::GlowPaintPicker post_picker;
            post_picker.reset(posts,post_textures);
            auto bulb = std::make_shared<render::GlowMask>();
            for (int yy = 300; yy < 480; ++yy) for (int xx = 300; xx < 480; ++xx)
                (*bulb)[static_cast<std::size_t>(yy)*render::glow_mask_size+xx] = 0xff000000u | 0x00e0f0ffu;
            const render::GlowPaintLayers bulb_layers{{"univ/lamp-post",bulb}};
            check(post_picker.painted_lamps(bulb_layers,{}).empty(), "paint without Light on makes no lamps");
            const auto bulbs = post_picker.painted_lamps(bulb_layers,{{"univ/lamp-post",2.f}});
            check(bulbs.size() == 2 && std::abs(bulbs[0].position.x - .31f) < .05f && std::abs(bulbs[0].position.y - 5.31f) < .05f &&
                  std::abs(bulbs[1].position.x - 20.31f) < .05f && bulbs[0].size == 2.f && !bulbs[0].coloured &&
                  bulbs[0].area > .01f && bulbs[0].area < .04f,
                  "every placed copy of a painted lamp texture is one light at its painted bulb, with the Light size");
            check(std::abs(bulbs[0].weight - 1.f) < .01f, "a full-Glow bulb is a full light");
            {
                auto faint = std::make_shared<render::GlowMask>(*bulb);
                for (auto& texel : *faint) if (texel) texel = (texel & 0x00ffffffu) | 0x40000000u; // Glow 25 %
                const auto dim = post_picker.painted_lamps({{"univ/lamp-post",faint}},{{"univ/lamp-post",1.f}});
                check(dim.size() == 2 && std::abs(dim[0].weight - .0625f) < .01f, "a faint bulb (Glow 25 %) is a faint light (Glow squared)");
                // the second copy moved to 1.5 m from the first: two bulbs of one lamp -> one light at their middle, twice as strong
                for (std::size_t v = 4; v < 8; ++v) posts.vertices[v].position[0] -= 18.5f;
                render::GlowPaintPicker close;
                close.reset(posts,post_textures);
                const auto joined = close.painted_lamps(bulb_layers,{{"univ/lamp-post",1.f}});
                check(joined.size() == 1 && std::abs(joined[0].weight - 2.f) < .05f && std::abs(joined[0].position.x - 1.055f) < .05f,
                      "one lamp's bulbs are one light (fewer lights: no pop-in), weighted by its bulbs");
                for (std::size_t v = 4; v < 8; ++v) posts.vertices[v].position[0] += 18.5f;
            }
            {
                auto toned = std::make_unique<render::GlowMask>();
                render::paint_glow(*toned,{.5f,.5f},6.f,1.f,false);
                const std::size_t centre_texel = (render::glow_mask_size/2)*render::glow_mask_size + render::glow_mask_size/2;
                const auto before = (*toned)[centre_texel] >> 24;
                render::paint_glow(*toned,{.5f,.5f},6.f,.1f,false);
                check(before > 240 && ((*toned)[centre_texel] >> 24) < 40, "painting with a low Glow tones an earlier bright stroke down");
            }
            for (auto& texel : *bulb) if (texel) texel = 0xff0000ffu; // red ink (R in the low byte)
            const auto red = post_picker.painted_lamps(bulb_layers,{{"univ/lamp-post",1.f}});
            check(red.size() == 2 && red[0].coloured && red[0].colour[0] == 1.f && red[0].colour[1] == 0.f,
                  "a bulb painted in a colour lights in that colour");
        }

        load_district("PaintTest",0);
        pump();
        open_graphics_section(GraphicsSection::tools);
        press(assets::FeInput::down); // Glow Painter
        press(assets::FeInput::right);
        check(assets::take_debug_camera_state() == true, "Glow Painter requests freecam");
        assets::set_debug_camera_active(true);
        pump();
        check(assets::lamp_editor_panel().widgets.front().value == "4 px", "Glow Painter starts with a fine brush");
        click(39.f,511.f);
        check(assets::lamp_editor_panel().widgets.front().value == "1 px", "the size slider reaches a one-texel radius");
        click(150.f,511.f);
        click(100.f,200.f);
        check(assets::lamp_editor_panel().paint_mode && !render::glow_paint_layers(),
              "first click selects a texture without painting");
        click(531.f,513.f);
        check(assets::lamp_editor_panel().modal && assets::lamp_editor_panel().title == "Glow colour",
              "Colour opens the mouse colour picker");
        mouse(150.f,175.f,true);
        mouse(340.f,177.f,true);
        mouse(340.f,177.f,false);
        check(assets::lamp_editor_panel().widgets[1].fraction > .90f && !render::glow_paint_layers(),
              "dragging the Hue slider chooses a custom colour without painting the scene");
        click(184.f,371.f); // Pink preset
        const auto preview = assets::lamp_editor_panel().widgets.front().colour;
        check(preview[0] > .98f && preview[1] < .18f && preview[2] > .5f && !render::glow_paint_layers(),
              "the pink swatch updates the preview without painting through the settings");
        click(97.f,442.f);
        const auto glow_file = priv / "mod-data" / "graphics-overhaul" / "glow-paint" / "PaintTest.s3glow";
        mouse(100.f,200.f,true);
        mouse(145.f,200.f,true);
        const auto painted = render::glow_paint_layers();
        check(painted && painted->contains("downtown/neon-sign") && !fs::exists(glow_file),
              "mouse drag edits the glow preview before saving the stroke");
        mouse(145.f,200.f,false);
        const auto bridge = static_cast<std::size_t>(200.f/420.f*render::glow_mask_size)*render::glow_mask_size +
            static_cast<std::size_t>(122.f/600.f*render::glow_mask_size);
        const auto mask = render::glow_paint_layers()->at("downtown/neon-sign");
        check(((*mask)[bridge] >> 24) > 180 && fs::is_regular_file(glow_file),
              "the brush fills gaps along the stroke and saves on mouse up");
        check(((*mask)[bridge] & 255u) == 255u && (((*mask)[bridge] >> 8) & 255u) < 50u,
              "the saved stroke uses the selected colour");
        click(800.f,200.f);
        check(render::glow_paint_layers()->size() == 1, "the brush cannot paint the neighbouring texture");
        click(196.f,670.f); // Erase
        click(122.f,200.f);
        check((*render::glow_paint_layers()->at("downtown/neon-sign"))[bridge] == 0, "eraser removes the stroke at the pointer");
        click(357.f,670.f); // Undo
        check((*render::glow_paint_layers()->at("downtown/neon-sign"))[bridge] == (*mask)[bridge], "Undo restores the erased glow");
        check(render::glow_lamp_textures() && render::glow_lamp_textures()->at("downtown/neon-sign") == 1.f,
              "a newly painted texture is a Medium lamp (Light on)");
        click(552.f,590.f); // Light: Medium -> Large
        check(render::glow_lamp_textures()->at("downtown/neon-sign") == 2.f &&
              assets::lamp_editor_panel().widgets[8].label == "Light Large", "the Light button sets the painted texture's light size");
        click(552.f,625.f); // Clear (armed)
        check(render::glow_paint_layers()->contains("downtown/neon-sign"), "the first Clear only asks");
        click(552.f,625.f); // Clear
        check(!render::glow_paint_layers() && !render::glow_lamp_textures(), "the second Clear removes the texture's paint and light");
        click(357.f,670.f); // Undo
        check(render::glow_paint_layers()->contains("downtown/neon-sign") && render::glow_lamp_textures()->at("downtown/neon-sign") == 2.f,
              "Undo brings the cleared paint and its light back");
        const auto brush_before = assets::lamp_editor_panel().widgets.front().value;
        tap(rb);
        check(assets::lamp_editor_panel().widgets.front().value != brush_before && assets::lamp_editor_panel().marker &&
              (*assets::lamp_editor_panel().marker)[1] == 360.f, "RB grows the brush and the controller aims at the screen's centre");
        tap(lb);
        check(assets::lamp_editor_panel().widgets.front().value == brush_before, "LB shrinks it back");
        tap(b);
        check(assets::take_debug_camera_state() == false && !assets::lamp_editor_panel().paint_mode &&
              render::glow_paint_layers()->contains("downtown/neon-sign"), "leaving the editor keeps the glow active");
        assets::set_debug_camera_active(false);
        load_district("Plain",0);
        pump();
        check(!render::glow_paint_layers(), "district changes drop the previous district's mask");
        load_district("PaintTest",0);
        pump();
        check(*render::glow_paint_layers()->at("downtown/neon-sign") == *mask, "the saved mask reloads without touching the retail texture");
        check(render::glow_lamp_textures() && render::glow_lamp_textures()->at("downtown/neon-sign") == 2.f,
              "the texture's Light size is saved with its mask (S3GLOW3)");
        std::string legacy{"S3GLOW1\0",8};
        legacy.append({1,4,0});
        legacy += "sign";
        legacy.resize(legacy.size()+mask->size(), '\0');
        legacy.back() = static_cast<char>(190);
        write(glow_file.parent_path() / "OldPaint.s3glow",legacy);
        load_district("OldPaint",0);
        pump();
        const auto old = render::glow_paint_layers();
        check(old && old->at("sign")->back() >> 24 == 190,
              "existing uncoloured masks load with their original intensity");
        render::set_host_lamps(nullptr);
        pump();

        // the .hdr drop: imported into the mod's data folder and shown
        write(root / "drop" / "zz sky.hdr", make_hdr());
        check(mm.file_drop(root / "drop" / "zz sky.hdr"), "Graphics Overhaul takes a dropped .hdr");
        pump();
        check(fs::is_regular_file(priv / "mod-data" / "graphics-overhaul" / "skies" / "zz sky.hdr"), "the sky is copied into the mod's data folder");
        check(assets::host_graphics().sky.ends_with("zz sky.hdr"), "and selected");
        assets::host_graphics_settle();
        check(assets::host_sky_status() == "ready", "the sky decodes (status ready)");
        check(mm.file_drop(root / "drop" / "zz sky.hdr") && !fs::exists(priv / "mod-data" / "graphics-overhaul" / "skies" / "zz sky (2).hdr"),
              "dropping the same file again reuses the copy");
        const auto night_look = assets::host_graphics();
        const auto graphics_data = priv / "mod-data" / "graphics-overhaul";
        const auto lamp_save = read(graphics_data / "lamps" / "Nowhere.txt");
        const auto save_named_preset = [&](std::string_view name) {
            press(assets::FeInput::select);
            auto* entry = host->typing();
            check(entry != nullptr, "Save New Preset opens the name entry popup");
            tick(90);
            for (char c : name) entry->type(c);
            press(assets::FeInput::select);
            tick(90);
            pump();
            tick(90);
        };
        open_graphics_section(GraphicsSection::presets);
        check(has(u"Save New Preset") && has(u"Saved Preset") && has(u"Big Sky") && has(u"Load Preset") && graphics_panel_fits(),
              "A fresh profile shows Save New Preset and the shipped looks (Big Sky first)");
        const auto night_preset = graphics_data / "presets" / "look-campus night.txt";
        press(assets::FeInput::select);
        check(host->typing() != nullptr, "The save row opens text entry");
        tick(90);
        press(assets::FeInput::back);
        tick(90);
        check(!host->typing() && !fs::exists(night_preset), "Cancelling name entry adds nothing");
        save_named_preset("Campus Night");
        check(fs::is_regular_file(night_preset), "Accepting a name saves the preset file");
        check(has(u"Saved Preset") && has(u"Campus Night") && has(u"Load Preset"),
              "A saved name appears in the menu immediately");
        const auto night_file = read(night_preset);

        open_graphics_section(GraphicsSection::sky);
        press(assets::FeInput::left); // Sky: the imported HDRI back to Retail
        open_graphics_section(GraphicsSection::lighting);
        press(assets::FeInput::right); // Dynamic Lighting
        const auto day_look = assets::host_graphics();
        check(day_look.sky.empty() && day_look.dynamic_lighting && night_look != day_look, "The day and night looks differ");
        open_graphics_section(GraphicsSection::presets);
        save_named_preset("CAMPUS NIGHT");
        check(has(u"Name already used") && read(night_preset) == night_file, "A duplicate name preserves the existing preset");
        save_named_preset("Clear Day");
        check(fs::is_regular_file(graphics_data / "presets" / "look-clear day.txt"), "A second named preset is saved independently");
        print_shown("after saving Clear Day");
        check(has(u"Clear Day"), "The just-saved preset is selected");
        press(assets::FeInput::down); // Saved Preset
        press(assets::FeInput::right);
        check(has(u"Driiftys Look"), "The selector cycles through the saved and shipped names (sorted)");
        press(assets::FeInput::left);
        check(has(u"Clear Day"), "The selector returns to the second saved name");

        mm.set_enabled("graphics-overhaul", false);
        mm.set_enabled("graphics-overhaul", true);
        pump();
        open_graphics_section(GraphicsSection::presets);
        check(has(u"Big Sky") && !has(u"Day 1") && !has(u"Night 1"), "After restart the saved and shipped names are listed (Big Sky first)");
        press(assets::FeInput::down); // Saved Preset: Big Sky, Bright Morning, Campus Night
        press(assets::FeInput::right);
        press(assets::FeInput::right);
        press(assets::FeInput::down); // Load Preset
        press(assets::FeInput::select);
        check(has(u"Loaded") && assets::host_graphics() == night_look,
              "Loading Campus Night restores the saved settings after Graphics Overhaul restarts");
        check(read(graphics_data / "lamps" / "Nowhere.txt") == lamp_save, "Presets leave authored lamp saves untouched");
        mm.set_enabled("graphics-overhaul", false);
        mm.set_enabled("graphics-overhaul", true);
        pump();
        check(assets::host_graphics() == night_look, "The loaded look becomes the current settings on restart");
        // a shipped look (modding/data/graphics-overhaul, the post-build copy next to the exe): its sky is copied in and decodes
        open_graphics_section(GraphicsSection::presets);
        press(assets::FeInput::down); // Saved Preset: Big Sky first after the restart
        press(assets::FeInput::down); // Load Preset
        press(assets::FeInput::select);
        assets::host_graphics_settle();
        check(has(u"Loaded") && fs::is_regular_file(graphics_data / "skies" / "Big Sky.exr") && assets::host_graphics().sky.ends_with("Big Sky.exr") &&
                  assets::host_graphics().dynamic_lighting && assets::host_graphics().god_rays > 0.f && assets::host_sky_status() == "ready",
              "Loading the shipped Big Sky copies its sky into skies/, turns on Dynamic Lighting and God Rays, and the EXR decodes");
        press(assets::FeInput::up); // Saved Preset: back to Campus Night for the checks below
        press(assets::FeInput::right);
        press(assets::FeInput::right);
        press(assets::FeInput::down); // Load Preset
        press(assets::FeInput::select);
        check(assets::host_graphics() == night_look, "Campus Night loads again after a shipped look");
        write(root / "drop" / "logo.png", "not really a png");
        check(mm.file_drop(root / "drop" / "logo.png") && imported_logos.empty(), "a PNG outside Edit Skater is taken by Custom Logos but not imported");
        check(!mm.file_drop(root / "drop" / "notes.txt"), "a file no mod wants is left alone");

        // ==== debug camera ==== Control Settings > Debug Camera is the game's own row (user, 2026-12-03: "make it so you don't need the
        // graphics mod on when you want to debug cam"); its D-pad Left + right stick click is main.cpp's (manual_cam_tests)
        open_entry(3);
        print_shown("in Control Settings");
        check(has(u"Debug Camera") && has(u"Mouse Lock"), "Control Settings has the game's Debug Camera and Custom Logos' Mouse Lock rows");
        check(!game_debug_camera && !assets::host_graphics().debug_camera, "Debug Camera starts off");
        for (int k = 0; k < 12 && !game_debug_camera; ++k) { press(assets::FeInput::right); if (!game_debug_camera) { press(assets::FeInput::left); press(assets::FeInput::down); } }
        check(game_debug_camera && !assets::host_graphics().debug_camera, "the Debug Camera row is the game's own setting (the mods' editors flag stays off)");
        assets::take_debug_camera_toggle();
        mm.frame(1. / 60., {0, 0, 0});
        mm.frame(1. / 60., {0x0004 | 0x0080, 0, 0}); // D-pad Left + right stick click
        check(!assets::take_debug_camera_toggle(), "the Graphics Overhaul no longer reads the debug camera's chord (the game does)");
        mm.frame(1. / 60., {0, 0, 0});
        {
            const auto storage = priv / "mod-data" / "graphics-overhaul" / "storage.txt";
            mm.set_enabled("graphics-overhaul", false);
            pump();
            open_entry(3);
            check(has(u"Debug Camera"), "Control Settings keeps Debug Camera with the Graphics Overhaul off");
            // An On the mod saved for its old row (before 2026-12-03) goes over to the game's row once and leaves its storage
            assets::take_carried_debug_camera_setting();
            write(storage, read(storage) + "debug_camera\tb:1\n");
            mm.set_enabled("graphics-overhaul", true);
            pump();
            check(assets::take_carried_debug_camera_setting() && !assets::take_carried_debug_camera_setting() &&
                      read(storage).find("debug_camera") == std::string::npos,
                  "the Graphics Overhaul hands its old Debug Camera On to the game once and forgets it");
        }

        // ==== resolution ==== Video Settings > Resolution / Resolution Scale (main.cpp gives the setters): after Performance Mode,
        // right steps the list / the percent, left steps back
        {
            std::vector<int> picked, scaled;
            options->set_resolution({"Native (2560 x 1440)", "1280 x 720", "1920 x 1080"}, 0, [&](int i) { picked.push_back(i); });
            options->set_resolution_scale(100, 50, 200, 5, [&](int percent) { scaled.push_back(percent); });
            open_entry(2);
            print_shown("in Video Settings (resolution)");
            check(has(u"Resolution Scale") && has(u"Native (2560 x 1440)") && has(u"100%"),
                  "Video Settings lists Resolution (Native) and Resolution Scale (100%)");
            for (int k = 0; k < 24 && picked.empty(); ++k) { press(assets::FeInput::right); if (picked.empty()) { press(assets::FeInput::left); press(assets::FeInput::down); } }
            check(picked.size() == 1 && picked[0] == 1 && options->resolution_index() == 1, "right on Resolution picks 1280 x 720");
            press(assets::FeInput::down);
            press(assets::FeInput::right);
            check(scaled.size() == 1 && scaled[0] == 105 && options->resolution_scale() == 105, "right on Resolution Scale steps it to 105%");
            press(assets::FeInput::left);
            check(scaled.size() == 2 && scaled[1] == 100, "left steps it back to 100%");
        }

        // ==== anti-aliasing ==== Video Settings > Anti-Aliasing (moved from Mods > Other, main.cpp gives the setter): after
        // Resolution Scale; right steps the level, and a level other than the renderer's says "(next map)"
        {
            std::vector<int> picked;
            options->set_resolution({"Native (2560 x 1440)", "1280 x 720"}, 0, [](int) {});
            options->set_resolution_scale(100, 50, 200, 5, [](int) {});
            options->set_anti_aliasing({"Off", "2x", "4x", "8x"}, 2, 2, [&](int i) { picked.push_back(i); });
            open_entry(2);
            print_shown("in Video Settings (anti-aliasing)");
            check(has(u"Anti-Aliasing") && has(u"4x") && !has(u"(next map)"), "Video Settings lists Anti-Aliasing (4x, this map's)");
            for (int k = 0; k < 24 && picked.empty(); ++k) { press(assets::FeInput::right); if (picked.empty()) { press(assets::FeInput::left); press(assets::FeInput::down); } }
            check(picked.size() == 1 && picked[0] == 3 && options->anti_aliasing_index() == 3, "right on Anti-Aliasing picks 8x");
            tick(10);
            print_shown("after picking 8x");
            check(has(u"8x (next map)"), "a level other than the renderer's says (next map)");
        }

        // ---- Enabled: switching a mod off on its page
        choices.clear();
        open_mod("HUD Colours");
        const int on_rows = count(u"On");
        press(assets::FeInput::right); // Enabled is the first row
        tick(10);
        check(count(u"Off") >= 1 && count(u"On") < on_rows + 1, "Right on Enabled shows Off at once");
        pump();
        tick(60);
        print_shown("in HUD Colours, switched off");
        check(assets::apt_hud_palette() == assets::AptHudPalette{}, "switching HUD Colours off puts the retail colours back");
        check(!has(u"HUD Text Colour") && has(u"Enabled"), "its settings leave the page (Enabled stays)");
        check(read(priv / "mods.txt").find("off hud-colours") != std::string::npos, "the choice is saved in local/mods.txt");
        check(choices.size() == 1 && choices[0] == std::pair<std::string, bool>("hud-colours", false), "and reported for the launcher's config");
        press(assets::FeInput::right);
        pump();
        tick(60);
        check(assets::apt_hud_palette().text == 0xFFFFFF && has(u"HUD Text Colour"), "switching it on restores White from its saved values, and its rows come back");
        mm.set_enabled("custom-logos", false);
        check(!assets::local_cas_graphics_enabled() && !assets::host_graphics().mouse_lock, "switching Custom Logos off hides the picker and frees the mouse");
        mm.set_enabled("custom-logos", true);
        mm.set_enabled("clean-replays", false);
        check(!hide_show_prompt, "switching Clean Replays off restores the Show LS prompt policy");
        mm.set_enabled("clean-replays", true);

        // ---- the launcher's word at start
        mm.set_enabled("hud-colours", false);
        {
            modding::ModManager second(priv);
            second.set_launcher_choice("hud-colours", true);
            second.set_launcher_choice("custom-logos", false);
            second.load_all();
            bool hud = false, logos = true, graphics = false;
            for (const auto& m : second.mods()) { if (m.id == "hud-colours") hud = m.loaded; if (m.id == "custom-logos") logos = m.loaded; if (m.id == "graphics-overhaul") graphics = m.loaded; }
            for (const auto& line : second.take_log()) std::cout << "    " << line << '\n';
            check(hud && assets::apt_hud_palette().text == 0xFFFFFF, "the launcher's on wins over a saved off (HUD Colours runs, White again)");
            check(!logos && !assets::local_cas_graphics_enabled(), "the launcher's off wins over a saved on (Custom Logos does not run)");
            check(graphics, "a mod the launcher does not name follows the saved choice");
            check(assets::host_graphics().sun_temperature_kelvin == 2000 &&
                  assets::host_graphics().lamp_temperature_kelvin == 12000,
                  "both Kelvin choices reload from their own saved settings");
        }

        // ---- ==== plugins ==== a mod from an installed pack (a plugin mod, PackMod): on the Mods list only while the game has its pack,
        // its rows on its page, each pick saved in its storage and handed to its code
        {
            const fs::path pdir = root / "pack-mods";
            const auto listed = [](const std::string& title) {
                for (const auto& s : assets::host_settings().screens)
                    if (s.id == "mods")
                        for (const auto& r : s.rows) if (r.title == title) return true;
                return false;
            };
            const auto page_of = [](const std::string& id) -> const assets::HostSettingsScreen* {
                for (const auto& s : assets::host_settings().screens) if (s.id == id) return &s;
                return nullptr;
            };
            std::vector<std::pair<std::string, int>> picks;
            const auto make_pack = [&] {
                modding::PackMod pack;
                pack.info.id = "first-person-bhop";
                pack.info.name = "First Person Bhop";
                pack.info.version = "1.0.0";
                pack.info.author = "Skate 3 Community Edition";
                pack.info.default_on = false;
                pack.settings.push_back({"style", "Movement", {"Half-Life 2 / Portal", "CS:GO"}, 1});
                pack.settings.push_back({"auto_hop", "Auto Hop", {"Off", "On"}, 1});
                pack.changed = [&](const std::string& key, int index) { picks.emplace_back(key, index); };
                return pack;
            };
            {
                modding::ModManager none(pdir);
                none.load_all();
                check(!listed("First Person Bhop") && !listed("First Person Bhop (Off)") && !page_of("first-person-bhop"),
                      "without its pack a plugin mod is not on the Mods list");
            }
            {
                modding::ModManager with(pdir);
                with.add_pack_mod(make_pack());
                with.add_pack_mod(make_pack()); // (a second pack with the same id is ignored)
                with.load_all();
                std::vector<std::string> ids;
                for (const auto& m : with.mods()) ids.push_back(m.id);
                const auto at = std::find(ids.begin(), ids.end(), "first-person-bhop");
                check(std::count(ids.begin(), ids.end(), "first-person-bhop") == 1 && at != ids.begin() && *(at - 1) == "custom-logos" &&
                          *(at + 1) == "graphics-overhaul",
                      "with its pack it is listed once, in id order between Custom Logos and Graphics Overhaul");
                check(listed("First Person Bhop (Off)") && !with.is_running("first-person-bhop") && picks.empty(),
                      "off until switched on: its code is told nothing yet");
                { // ==== mods list ==== an installed mod's card (its pack's thumb.png, else the grey initials tile)
                    const auto& reg = assets::host_settings();
                    const int list = reg.find("core:mods/mods");
                    bool installed = false;
                    if (list >= 0)
                        for (const auto& row : reg.screens[static_cast<std::size_t>(list)].rows)
                            if (row.card.name == "First Person Bhop") installed = !row.card.game_mod;
                    check(installed, "its card on the Mods list is an installed mod's, not one of the game's own");
                }
                with.set_enabled("first-person-bhop", true);
                check(with.is_running("first-person-bhop") && listed("First Person Bhop") &&
                          picks == std::vector<std::pair<std::string, int>>{{"style", 1}, {"auto_hop", 1}},
                      "switched on: each row's pick handed to its code (the defaults: CS:GO, Auto Hop On)");
                const auto* page = page_of("first-person-bhop");
                check(page && page->rows.size() == 5 && page->rows[0].title == "Enabled" && page->rows[1].title == "Movement" &&
                          page->rows[1].text() == "CS:GO" && page->rows[2].title == "Auto Hop" && page->rows[3].title == "Version" &&
                          page->rows[4].title == "By Skate 3 Community Edition",
                      "its page: Enabled, its rows, Version, By");
                page->rows[1].change(1);
                check(picks.back() == std::pair<std::string, int>("style", 0) && page->rows[1].text() == "Half-Life 2 / Portal" &&
                          read(pdir / "mod-data" / "first-person-bhop" / "storage.txt").find("style\tn:0") != std::string::npos,
                      "a pick is saved in its storage and handed to its code");
            }
            picks.clear();
            {
                modding::ModManager again(pdir);
                again.add_pack_mod(make_pack());
                again.load_all();
                check(again.is_running("first-person-bhop") && read(pdir / "mods.txt").find("on first-person-bhop") != std::string::npos &&
                          std::find(picks.begin(), picks.end(), std::pair<std::string, int>("style", 0)) != picks.end(),
                      "the next start: switched on again (local mods.txt) with its saved pick");
            }
        }

        // ---- ==== packs ==== Weather / Christmas without their pack: greyed out on the Mods list and not started, whatever the choice
        {
            modding::ModManager packless(root / "packless");
            modding::ModHost no_packs;
            no_packs.pack_missing = [](const std::string& id) { return id == "christmas" || id == "weather"; };
            packless.set_host(std::move(no_packs));
            packless.set_launcher_choice("christmas", true);
            packless.set_launcher_choice("weather", true);
            packless.load_all();
            const auto row_of = [](const std::string& name) {
                for (const auto& s : assets::host_settings().screens)
                    if (s.id == "mods")
                        for (const auto& r : s.rows) if (r.card.name == name) return r;
                return assets::HostSettingRow{};
            };
            const auto christmas = row_of("Christmas"), weather = row_of("Weather");
            check(!packless.is_running("christmas") && !packless.is_running("weather") && packless.is_running("graphics-overhaul"),
                  "switched on by the launcher, Christmas and Weather still do not start without their packs (the others do)");
            check(christmas.title == "Christmas (Needs Christmas Pack)" && christmas.label && christmas.opens.empty() &&
                      christmas.card.status == "Needs Christmas Pack" && weather.title == "Weather (Needs Weather Pack)" && weather.label &&
                      weather.opens.empty(),
                  "their entries are greyed out: Christmas (Needs Christmas Pack), Weather (Needs Weather Pack)");
            packless.set_enabled("weather", true);
            check(!packless.is_running("weather"), "switching Weather on does not start it either");
        }

        cleanup();
        std::cout << "PASS mods check\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL " << e.what() << '\n';
        cleanup();
        return 1;
    }
}
