// ==== exposure ==== Units for playtest_config.hpp's exposure_ev key: reading it (clamp, bad values), format_exposure_ev and
// save_exposure_ev (the Up / Down write-back: only that line changes, comments / other keys / CRLF stay, a missing key is added
// before the first [section]), and a saved value read back by load as the next launch does.
#include "playtest_config.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace pc = playtest_config;
namespace {
unsigned checks{};
void require(bool b, const std::string& message) { ++checks; if (!b) throw std::runtime_error(message); }
std::string read_bytes(const std::filesystem::path& p) { std::ifstream in(p, std::ios::binary); std::ostringstream s; s << in.rdbuf(); return s.str(); }
void write_bytes(const std::filesystem::path& p, const std::string& text) { std::ofstream out(p, std::ios::binary | std::ios::trunc); out << text; }
// load() writes the default file in text mode (CRLF on Windows); compare that one without the '\r's.
std::string lf(std::string s) { s.erase(std::remove(s.begin(), s.end(), '\r'), s.end()); return s; }
}

int main() {
    const auto dir = std::filesystem::temp_directory_path() / ("skate3_playtest_config_tests_" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    try {
        std::filesystem::create_directories(dir);
        // format: signed, at most two decimals, no trailing zeros, plain 0.
        require(pc::format_exposure_ev(0.f) == "0", "format 0");
        require(pc::format_exposure_ev(0.25f) == "+0.25", "format +0.25");
        require(pc::format_exposure_ev(-1.f) == "-1", "format -1");
        require(pc::format_exposure_ev(-1.5f) == "-1.5", "format -1.5");
        require(pc::format_exposure_ev(3.f) == "+3", "format +3");

        // A missing file is written with the defaults, which carry exposure_ev = 0.
        const auto fresh = dir / "fresh.ini";
        auto config = pc::load(fresh);
        require(config.exposure_ev && *config.exposure_ev == 0.f, "default file has exposure_ev = 0");
        require(lf(read_bytes(fresh)).find("\nexposure_ev = 0\n") != std::string::npos, "default text has the key");
        require(config.discord_status && *config.discord_status, "default file has discord_status = on"); // ==== discord ====
        // ==== online ==== no online switch any more (every game can go online) and no name; online speed on (user, 2026-11-27)
        require(!config.online && (!config.online_name || config.online_name->empty()), "default file has no online key and no name");
        require(lf(read_bytes(fresh)).find("\nonline =") == std::string::npos, "default text has no online switch");
        require(config.online_speed && *config.online_speed, "default file has online_speed = on");
        require(config.online_physics && *config.online_physics, "default file has online_physics = on"); // ==== online physics ====
        require(lf(read_bytes(fresh)).find("living_world") == std::string::npos, "default text has no living_world (removed 2026-12-11)");
        // ==== no board magnetism ==== off in the default file; on reads
        require(config.no_board_magnetism && !*config.no_board_magnetism, "default file has no_board_magnetism = off");
        require(config.instant_marker_teleport && !*config.instant_marker_teleport, "default file has instant_marker_teleport = off");
        {
            const auto on = dir / "magnet.ini";
            write_bytes(on, "no_board_magnetism = on\n");
            const auto r = pc::load(on);
            require(r.no_board_magnetism && *r.no_board_magnetism, "no_board_magnetism = on reads");
        }
        // ==== online free roam ==== off in the default file; on reads
        require(config.online_free_roam && !*config.online_free_roam, "default file has online_free_roam = off");
        {
            const auto on = dir / "roam.ini";
            write_bytes(on, "online_free_roam = on\n");
            const auto r = pc::load(on);
            require(r.online_free_roam && *r.online_free_roam, "online_free_roam = on reads");
        }
        // ==== replay editor online ==== on in the default file; off reads
        require(config.online_replay_editor && *config.online_replay_editor, "default file has online_replay_editor = on");
        {
            const auto off = dir / "replay.ini";
            write_bytes(off, "online_replay_editor = off\n");
            const auto r = pc::load(off);
            require(r.online_replay_editor && !*r.online_replay_editor, "online_replay_editor = off reads");
        }
        // ==== online ==== spectate_notice: off in the default file; on reads
        require(config.spectate_notice && !*config.spectate_notice, "default file has spectate_notice = off");
        {
            const auto on = dir / "spectate.ini";
            write_bytes(on, "spectate_notice = on\n");
            const auto r = pc::load(on);
            require(r.spectate_notice && *r.spectate_notice, "spectate_notice = on reads");
        }
        // ==== road camera ==== off in the default file; on reads; a bad value is ignored; an older file without the key leaves it
        // unset (main.cpp: off)
        require(config.road_camera && !*config.road_camera, "default file has road_camera = off");
        require(lf(read_bytes(fresh)).find("\nroad_camera = off\n") != std::string::npos, "default text has road_camera = off");
        {
            const auto file = dir / "road.ini";
            write_bytes(file, "road_camera = on\n");
            require(pc::load(file).road_camera.value_or(false), "road_camera = on reads");
            write_bytes(file, "road_camera = tilt\n");
            require(!pc::load(file).road_camera, "a bad road_camera is ignored");
            write_bytes(file, "max_fps = 60\nfov_percent = 100\n[mods]\ngraphics_overhaul = on\n");
            require(!pc::load(file).road_camera, "an older file without road_camera leaves it unset (off)");
        }
        // ==== performance mode ==== off in the default file; on read; a bad value ignored; a file without it gets it from
        // save_setting (main.cpp adds it once, so the launcher lists it), above the first section.
        require(config.performance_mode && !*config.performance_mode, "default file has performance_mode = off");
        {
            const auto on = dir / "performance.ini";
            write_bytes(on, "performance_mode = on\n");
            require(pc::load(on).performance_mode.value_or(false), "performance_mode = on reads");
            write_bytes(on, "performance_mode = fast\n");
            require(!pc::load(on).performance_mode, "a bad performance_mode is ignored");
            write_bytes(on, "max_fps = 300\n[mods]\ngraphics_overhaul = on\n");
            require(pc::save_setting(on, "performance_mode", "off", pc::performance_mode_description), "performance_mode added");
            const std::string added = read_bytes(on);
            require(added.find("performance_mode = off") < added.find("[mods]") && !pc::load(on).performance_mode.value_or(true),
                    "a file without performance_mode gets it above its first section");
        }
        // ==== vsync switch ==== on in the default file; off reads; a file without it gets vsync = on from save_setting (main.cpp
        // adds it once, so the launcher lists it), above the first section.
        require(config.vsync && *config.vsync, "default file has vsync = on");
        {
            const auto file = dir / "vsync.ini";
            write_bytes(file, "vsync = off\n");
            require(!pc::load(file).vsync.value_or(true), "vsync = off reads");
            write_bytes(file, "max_fps = 0\n[mods]\ngraphics_overhaul = on\n");
            require(pc::save_setting(file, "vsync", "on", pc::vsync_description), "vsync added");
            const std::string added = read_bytes(file);
            require(added.find("vsync = on") < added.find("[mods]") && pc::load(file).vsync.value_or(false),
                    "a file without vsync gets it above its first section");
        }
        // ==== field of view ==== 100 in the default file; read, clamped to 70..130, a bad value ignored; saved like the other rows;
        // 100 % leaves the rig's FOV as it is, 130 % widens the view height 1.3x.
        require(config.fov_percent && *config.fov_percent == 100, "default file has fov_percent = 100");
        require(config.resolution.value_or("") == "native" && config.resolution_scale.value_or(0) == 100, "default file: native at 100 %");
        {
            const auto f = dir / "fov.ini";
            write_bytes(f, "fov_percent = 115\n");
            require(pc::load(f).fov_percent.value_or(0) == 115, "fov_percent = 115 reads");
            write_bytes(f, "fov_percent = 400\n");
            require(pc::load(f).fov_percent.value_or(0) == pc::fov_percent_max, "fov_percent is clamped to 130");
            write_bytes(f, "fov_percent = wide\n");
            require(!pc::load(f).fov_percent, "a bad fov_percent is ignored");
            // ==== resolution ==== native or WxH (normalised), a scale 50..200 (a % sign allowed), bad values ignored
            write_bytes(f, "resolution = 1920 X 1080\nresolution_scale = 75%\n");
            require(pc::load(f).resolution.value_or("") == "1920x1080" && pc::load(f).resolution_scale.value_or(0) == 75, "resolution and scale read");
            write_bytes(f, "resolution = native\nresolution_scale = 400\n");
            require(pc::load(f).resolution.value_or("") == "native" && pc::load(f).resolution_scale.value_or(0) == pc::resolution_scale_max,
                    "native reads, the scale is clamped to 200");
            write_bytes(f, "resolution = huge\nresolution_scale = big\n");
            require(!pc::load(f).resolution && !pc::load(f).resolution_scale, "bad resolution values are ignored");
            require(!pc::parse_resolution("32x32") && pc::parse_resolution("2560x1440")->second == 1440, "sizes 64..16384");
            write_bytes(f, "max_fps = 60\n[mods]\n");
            require(pc::save_fov_percent(f, 85) && pc::load(f).fov_percent.value_or(0) == 85, "fov_percent saves and reads back");
            require(pc::save_fov_percent(f, 90) && read_bytes(f).find("fov_percent = 85") == std::string::npos, "a second save replaces the line");
            const float retail = 0.8f;
            require(pc::scaled_fov(retail, 100) == retail, "100% is the game's FOV");
            require(std::fabs(std::tan(pc::scaled_fov(retail, 130) * 0.5f) - 1.3f * std::tan(retail * 0.5f)) < 1e-5f, "130% is a 1.3x view");
            require(pc::scaled_fov(retail, 70) < retail, "70% is narrower");
        }

        // Saving into the default file changes that one line only (and keeps its line endings).
        const std::string before = read_bytes(fresh);
        require(pc::save_exposure_ev(fresh, 0.75f), "save into the default file");
        const std::string after = read_bytes(fresh);
        require(std::count(after.begin(), after.end(), '\r') == std::count(before.begin(), before.end(), '\r'), "line endings kept");
        std::string expected = lf(before);
        expected.replace(expected.find("exposure_ev = 0\n"), std::string("exposure_ev = 0\n").size(), "exposure_ev = +0.75\n");
        require(lf(after) == expected, "only the exposure_ev line changed");
        config = pc::load(fresh);
        require(config.exposure_ev && *config.exposure_ev == 0.75f, "the saved value reads back");
        require(config.max_fps && *config.max_fps == 60.f, "other keys still read"); // the default file's max_fps (60 since 2026-11-29)

        // An existing line with an inline comment and odd spacing keeps its comment; other lines stay byte for byte.
        const auto edited = dir / "edited.ini";
        write_bytes(edited, "# mine\nmax_fps = 144   # my cap\n  exposure_ev=1.3 ; brighter please\n[dev]\ndebug_camera = on\n");
        require(pc::save_exposure_ev(edited, -0.5f), "save over an edited line");
        require(read_bytes(edited) == "# mine\nmax_fps = 144   # my cap\nexposure_ev = -0.5  ; brighter please\n[dev]\ndebug_camera = on\n", "inline comment kept");
        config = pc::load(edited);
        require(config.exposure_ev && *config.exposure_ev == -0.5f && config.max_fps && *config.max_fps == 144.f && config.debug_camera && *config.debug_camera,
                "edited file reads back");

        // An older config.ini without the key: the key goes in before the first [section], with CRLF kept.
        const auto old = dir / "old.ini";
        write_bytes(old, "# old\r\nmax_fps = 300\r\n\r\n[controls]\r\npad_trace = off\r\n");
        require(pc::save_exposure_ev(old, 2.f), "save into a file without the key");
        const std::string old_after = read_bytes(old);
        require(old_after.starts_with("# old\r\nmax_fps = 300\r\n\r\n# Brightness"), "inserted before the section");
        require(old_after.find("\r\nexposure_ev = +2\r\n\r\n[controls]\r\npad_trace = off\r\n") != std::string::npos, "CRLF and the section kept");
        for (std::size_t i = 0; i < old_after.size(); ++i) if (old_after[i] == '\n') require(i > 0 && old_after[i - 1] == '\r', "every line ends CRLF");
        config = pc::load(old);
        require(config.exposure_ev && *config.exposure_ev == 2.f, "inserted key reads back");

        // The playtest's layout: a comment block introduces [controls]; the key goes above that block, not between it and the section.
        const auto playtest = dir / "playtest.ini";
        write_bytes(playtest, "max_fps = 300\r\n\r\n# Controllers. Xbox pads work.\r\n# More about pads.\r\n[controls]\r\npad_trace = off\r\n");
        require(pc::save_exposure_ev(playtest, -0.25f), "save into the playtest layout");
        require(lf(read_bytes(playtest)).starts_with("max_fps = 300\n\n# Brightness"), "inserted after the blank line");
        require(lf(read_bytes(playtest)).find("exposure_ev = -0.25\n\n# Controllers. Xbox pads work.\n# More about pads.\n[controls]\n") != std::string::npos,
                "the section keeps its comment block");

        // A file without any section gets the key at the end; saving twice keeps a single key line.
        const auto plain = dir / "plain.ini";
        write_bytes(plain, "max_fps = 60");
        require(pc::save_exposure_ev(plain, 1.f) && pc::save_exposure_ev(plain, 1.25f), "save twice");
        const std::string plain_after = read_bytes(plain);
        require(plain_after.starts_with("max_fps = 60\n# Brightness"), "appended after the last line");
        require(plain_after.find("exposure_ev = +1.25\n") != std::string::npos && plain_after.find("exposure_ev = +1\n") == std::string::npos, "one key line");
        require(!std::filesystem::exists(dir / "plain.ini.tmp"), "temp file renamed away");

        // Reading: out of range clamps to -3..3, a bad value is ignored (no value), a missing file cannot be saved into.
        const auto range = dir / "range.ini";
        write_bytes(range, "exposure_ev = 9\n");
        config = pc::load(range);
        require(config.exposure_ev && *config.exposure_ev == pc::exposure_ev_max, "clamped to +3");
        write_bytes(range, "exposure_ev = -12.5\n");
        config = pc::load(range);
        require(config.exposure_ev && *config.exposure_ev == pc::exposure_ev_min, "clamped to -3");
        write_bytes(range, "exposure_ev = bright\n");
        config = pc::load(range);
        require(!config.exposure_ev, "a bad value is ignored");
        require(!pc::save_exposure_ev(dir / "missing" / "config.ini", 1.f), "no file, no save");

        // ==== speed wobble ==== [dev] tuning: the default file carries the TU3 values (1 / 0 / 1); values read, clamp to their
        // ranges and a bad value is ignored; a file without the keys leaves them unset (TU3).
        config = pc::load(fresh);
        require(config.speed_wobble_strength && *config.speed_wobble_strength == 1.f && config.speed_wobble_start && *config.speed_wobble_start == 0.f &&
                    config.speed_camera_shake && *config.speed_camera_shake == 1.f, "default file has the TU3 speed wobble values");
        const auto wobble = dir / "wobble.ini";
        write_bytes(wobble, "[dev]\nspeed_wobble_strength = 0.5\nspeed_wobble_start = -3.5  # earlier\nspeed_camera_shake = 0\n");
        config = pc::load(wobble);
        require(config.speed_wobble_strength && *config.speed_wobble_strength == 0.5f && config.speed_wobble_start && *config.speed_wobble_start == -3.5f &&
                    config.speed_camera_shake && *config.speed_camera_shake == 0.f, "speed wobble values read");
        write_bytes(wobble, "speed_wobble_strength = 9\nspeed_wobble_start = -40\nspeed_camera_shake = -1\n");
        config = pc::load(wobble);
        require(config.speed_wobble_strength && *config.speed_wobble_strength == pc::speed_wobble_strength_max && config.speed_wobble_start &&
                    *config.speed_wobble_start == pc::speed_wobble_start_min && config.speed_camera_shake && *config.speed_camera_shake == 0.f,
                "speed wobble values clamp");
        write_bytes(wobble, "speed_wobble_strength = lots\nspeed_camera_shake = 1x\n");
        config = pc::load(wobble);
        require(!config.speed_wobble_strength && !config.speed_camera_shake && !config.speed_wobble_start, "bad / missing speed wobble values stay unset");

        // ==== input delay ==== [dev] input_delay_ms: the default file has 0; a value reads, clamps to 0..500, a bad one is ignored.
        config = pc::load(fresh);
        require(config.input_delay_ms && *config.input_delay_ms == 0.f, "default file has no input delay");
        const auto delay = dir / "delay.ini";
        write_bytes(delay, "[dev]\ninput_delay_ms = 33.5  # a TV\n");
        config = pc::load(delay);
        require(config.input_delay_ms && *config.input_delay_ms == 33.5f, "input delay read");
        write_bytes(delay, "input_delay_ms = 9000\n");
        config = pc::load(delay);
        require(config.input_delay_ms && *config.input_delay_ms == pc::input_delay_ms_max, "input delay clamps to 500");
        write_bytes(delay, "input_delay_ms = -5\n");
        config = pc::load(delay);
        require(config.input_delay_ms && *config.input_delay_ms == 0.f, "input delay clamps to 0");
        write_bytes(delay, "input_delay_ms = slow\n");
        config = pc::load(delay);
        require(!config.input_delay_ms, "a bad input delay is ignored");

        // ==== startup sequence ==== [dev] startup_sequence: off in the default file (2026-11-27), on read, a bad value ignored (unset).
        config = pc::load(fresh);
        require(config.startup_sequence && !*config.startup_sequence, "default file skips the startup sequence");
        const auto boot = dir / "boot.ini";
        write_bytes(boot, "[dev]\nstartup_sequence = on\n");
        config = pc::load(boot);
        require(config.startup_sequence && *config.startup_sequence, "startup_sequence on read");
        write_bytes(boot, "startup_sequence = maybe\n");
        config = pc::load(boot);
        require(!config.startup_sequence, "a bad startup_sequence is ignored");

        // ==== pad poll rate ==== [dev] pad_poll_hz: the default file has 60 (one read per game tick); 0 = every frame reads;
        // a value reads, rounds to a whole number, clamps to 0..1000; a bad one is ignored (unset = 60 in main.cpp).
        config = pc::load(fresh);
        require(config.pad_poll_hz && *config.pad_poll_hz == 60 && pc::default_pad_poll_hz == 60, "default file reads the pad 60 times a second");
        const auto poll = dir / "poll.ini";
        write_bytes(poll, "[dev]\npad_poll_hz = 0  # every frame\n");
        config = pc::load(poll);
        require(config.pad_poll_hz && *config.pad_poll_hz == 0, "pad poll every frame read");
        write_bytes(poll, "pad_poll_hz = 120\n");
        config = pc::load(poll);
        require(config.pad_poll_hz && *config.pad_poll_hz == 120, "pad poll rate read");
        write_bytes(poll, "pad_poll_hz = 59.6\n");
        config = pc::load(poll);
        require(config.pad_poll_hz && *config.pad_poll_hz == 60, "pad poll rate rounds");
        write_bytes(poll, "pad_poll_hz = 5000\n");
        config = pc::load(poll);
        require(config.pad_poll_hz && *config.pad_poll_hz == pc::pad_poll_hz_max, "pad poll rate clamps to 1000");
        write_bytes(poll, "pad_poll_hz = -3\n");
        config = pc::load(poll);
        require(config.pad_poll_hz && *config.pad_poll_hz == 0, "pad poll rate clamps to 0");
        write_bytes(poll, "pad_poll_hz = fast\n");
        config = pc::load(poll);
        require(!config.pad_poll_hz, "a bad pad poll rate is ignored");

        // ==== button prompts ==== [controls] button_prompts / ps3_files: the default file follows the pad in use and leaves the
        // PS3 game's folder to be found; a style reads in any case; a bad one is ignored (unset = auto in main.cpp).
        config = pc::load(fresh);
        require(config.button_prompts && *config.button_prompts == "auto", "default file follows the pad in use");
        require(config.ps3_files && config.ps3_files->empty(), "default file leaves ps3_files empty (the built-in pictures)");
        const auto prompts = dir / "prompts.ini";
        write_bytes(prompts, "[controls]\nbutton_prompts = PlayStation\nps3_files = D:\\Games\\Skate 3 PS3\n");
        config = pc::load(prompts);
        require(config.button_prompts && *config.button_prompts == "playstation", "button_prompts playstation read");
        require(config.ps3_files && *config.ps3_files == "D:\\Games\\Skate 3 PS3", "ps3_files read with its spaces");
        write_bytes(prompts, "button_prompts = xbox\n");
        config = pc::load(prompts);
        require(config.button_prompts && *config.button_prompts == "xbox" && !config.ps3_files, "button_prompts xbox read");
        write_bytes(prompts, "button_prompts = nintendo\n");
        config = pc::load(prompts);
        require(!config.button_prompts, "a bad button_prompts is ignored");

        // ==== mods ==== [mods] (pc::mod_keys: graphics_overhaul / hud_colours / custom_logos / clean_replays): the default file
        // has every one on; a file names only the ones it wants to set; save_mod changes one line, adds a missing key under
        // [mods], or adds the block.
        config = pc::load(fresh);
        require(config.mods.size() == pc::mod_keys.size(), "default file names every built-in mod");
        for (const auto& [key, on] : config.mods)
            require(on == (key != "media_controls" && key != "realistic_mod"),
                    "default file has every mod on but Media Controls and the Realistic Mod (off by default)");
        { // ==== mods list ==== the retired mods' switches (and their comments) leave a player's file; the rest stays as it was
            const auto old_file = dir / "retired.ini";
            write_bytes(old_file, "max_fps = 60\r\n[mods]\r\n# HUD Colours: recolour.\r\nhud_colours = on\r\n# Regular Board Catch: in regular\r\n"
                                  "# stance ...\r\nregular_board_catch = off\r\n# Skater Trail: a trail.\r\nskater_trail = on\r\nweather = on\r\n"
                                  "[dev]\r\ndebug_camera = off\r\n");
            require(pc::remove_retired_keys(old_file), "the retired [mods] keys are removed");
            std::ifstream in(old_file, std::ios::binary);
            const std::string after((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            require(after == "max_fps = 60\r\n[mods]\r\n# HUD Colours: recolour.\r\nhud_colours = on\r\nweather = on\r\n[dev]\r\ndebug_camera = off\r\n",
                    "only their lines and their comments go (CRLF kept)");
            in.close();
            require(!pc::remove_retired_keys(old_file), "a file without them is left alone");
            require(!pc::remove_retired_keys(fresh), "the default file has none of them");
            // the living world's keys (removed 2026-12-11) before the first heading, with their comments; the same names under a
            // heading are not this game's settings and stay
            const auto peds_file = dir / "retired_peds.ini";
            write_bytes(peds_file, "max_fps = 60\r\n# Living world: people.\r\nliving_world = on\r\n# Skate 1 & 2 pedestrians / traffic (on / off): the\r\n"
                                   "# people.\r\nclassic_pedestrians = on\r\nclassic_traffic = off\r\nvsync = on\r\n[dev]\r\nclassic_traffic = on\r\n");
            require(pc::remove_retired_keys(peds_file), "the retired top keys are removed");
            require(read_bytes(peds_file) == "max_fps = 60\r\nvsync = on\r\n[dev]\r\nclassic_traffic = on\r\n",
                    "living_world / classic_pedestrians / classic_traffic and their comments go, the rest stays");
            const auto peds_after = pc::load(peds_file);
            require(peds_after.max_fps && *peds_after.max_fps == 60.f && peds_after.vsync && *peds_after.vsync, "the file still reads");
        }
        const auto mods = dir / "mods.ini";
        write_bytes(mods, "max_fps = 120\n[mods]\nhud_colours = off  # no recolour\n[dev]\ndebug_camera = on\n");
        config = pc::load(mods);
        require(config.mods.size() == 1 && config.mods[0].first == "hud_colours" && !config.mods[0].second, "a mod switched off reads; the others are unset");
        require(pc::save_mod(mods, "hud_colours", true), "save an existing mod key");
        require(read_bytes(mods) == "max_fps = 120\n[mods]\nhud_colours = on  # no recolour\n[dev]\ndebug_camera = on\n", "only that line changed, its comment kept");
        require(pc::save_mod(mods, "graphics_overhaul", false), "save a missing mod key");
        require(read_bytes(mods) == "max_fps = 120\n[mods]\ngraphics_overhaul = off\nhud_colours = on  # no recolour\n[dev]\ndebug_camera = on\n", "a missing key goes under [mods]");
        config = pc::load(mods);
        require(config.mods.size() == 2 && !config.mods[0].second && config.mods[1].second && config.debug_camera && *config.debug_camera, "both read back, other keys kept");
        const auto bare = dir / "bare.ini";
        write_bytes(bare, "max_fps = 60\r\n");
        require(pc::save_mod(bare, "custom_logos", false), "save into a file with no [mods]");
        config = pc::load(bare);
        require(config.mods.size() == 1 && config.mods[0].first == "custom_logos" && !config.mods[0].second && config.max_fps && *config.max_fps == 60.f, "the block is added and reads");
        require(read_bytes(bare).find("[mods]\r\ncustom_logos = off\r\n") != std::string::npos, "with the file's line endings");
        write_bytes(mods, "graphics_overhaul = maybe\n");
        config = pc::load(mods);
        require(config.mods.empty(), "a bad mod value is ignored");

        // ==== online speed ==== a config.ini of before 2026-12-05 (the old template's lines, CRLF as the launcher writes them):
        // load reads 3.33 as 2.5 and flags it; upgrade_legacy_online_speed rewrites the value and both old comments as today's
        // template, keeps every other line, and is a no-op afterwards and on any other value.
        {
            const std::string old_text =
                "max_fps = 300\r\n"
                "\r\n"
                "# Online speed (on / off): the game runs 3.3% faster, like the real game online (and the comp community's mod).\r\n"
                "online_speed = on\r\n"
                "\r\n"
                "[dev]\r\n"
                "# How much faster online_speed runs the game, in percent. 3.33 = the real game online (its timer runs at 62 Hz\r\n"
                "# instead of 60), 3.17 = the S3Native comp menu (16154 us frame period), 1.56 = the RPCS3 trainer byte (16410 us).\r\n"
                "online_speed_percent = 3.33\r\n"
                "debug_camera = off\r\n";
            const auto old_file = dir / "old_online_speed.ini";
            write_bytes(old_file, old_text);
            auto old_config = pc::load(old_file);
            require(old_config.online_speed_percent_legacy && old_config.online_speed_percent &&
                    std::fabs(*old_config.online_speed_percent - 2.5f) < 1e-4f, "3.33 reads as 2.5 and is flagged");
            require(pc::upgrade_legacy_online_speed(old_file), "the old file is upgraded");
            const std::string upgraded = read_bytes(old_file);
            const auto t_speed = pc::template_key("online_speed"), t_percent = pc::template_key("online_speed_percent");
            require(t_speed.comment.size() == 1 && t_percent.comment.size() == 2 && t_percent.assignment == "online_speed_percent = 2.5",
                    "the template's lines are found");
            const std::string expected = "max_fps = 300\r\n\r\n" + t_speed.comment[0] + "\r\nonline_speed = on\r\n\r\n[dev]\r\n" +
                                         t_percent.comment[0] + "\r\n" + t_percent.comment[1] + "\r\nonline_speed_percent = 2.5\r\ndebug_camera = off\r\n";
            require(upgraded == expected, "the value and both comments are today's, every other line and CRLF kept");
            require(upgraded.find("3.3% faster") == std::string::npos && upgraded.find("2.5% faster") != std::string::npos, "the launcher shows 2.5%");
            old_config = pc::load(old_file);
            require(!old_config.online_speed_percent_legacy && old_config.online_speed_percent && *old_config.online_speed_percent == 2.5f &&
                    old_config.max_fps && *old_config.max_fps == 300.f && old_config.debug_camera && !*old_config.debug_camera, "read back as 2.5");
            require(!pc::upgrade_legacy_online_speed(old_file) && read_bytes(old_file) == expected, "a second run changes nothing");
            // a player's own comment and an inline comment stay; another value is the player's and is never touched
            write_bytes(old_file, "# my comp setting\nonline_speed_percent = 3.33  # keep\n");
            require(pc::upgrade_legacy_online_speed(old_file) && read_bytes(old_file) == "# my comp setting\nonline_speed_percent = 2.5  # keep\n",
                    "own comments stay, LF kept");
            write_bytes(old_file, old_text);
            const std::string custom = std::string(old_text).replace(old_text.find("= 3.33"), 6, "= 3.17");
            write_bytes(old_file, custom);
            require(!pc::load(old_file).online_speed_percent_legacy && !pc::upgrade_legacy_online_speed(old_file) && read_bytes(old_file) == custom,
                    "3.17 is the player's: untouched");
        }

        std::filesystem::remove_all(dir);
        std::cout << "playtest_config_tests: " << checks << " checks passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "playtest_config_tests FAILED: " << e.what() << " (files in " << dir.string() << ")\n";
        return 1;
    }
}
