#pragma once
// ==== playtest ==== config.ini next to the playtest's run.bat (launch.bat passes --config "%ROOT%\config.ini"): the testers'
// settings, read once per launch at the --config argument's place (later command-line flags still override it). A missing
// file is written with the defaults so there is always one to edit.
//
//   max_fps = 60         frame-rate cap, 0 = uncapped (F3 still turns the cap off and on in play). Was 300 until 2026-11-29:
//                        above what an RTX 3070 draws at 1440p, so the cap never held and the GPU sat at 100%.
//   vsync = on           ==== gpu load ==== on: FIFO (frames wait for the display refresh); off: IMMEDIATE / MAILBOX, the old
//                        default. Unset = on; --vsync / --no-vsync override it; --hidden runs are always off.
//   background_fps = 30  ==== gpu load ==== the frame cap while another program's window has the focus; 0 = off.
//   fullscreen = off     ==== fullscreen ==== on: the game's window starts borderless over its whole monitor (windowed borderless,
//                        as Alt+Enter makes it; Alt+Enter still switches). Unset = off. Hidden runs never.
//   gpu_limit = 100      ==== gpu load ==== percent of the GPU's time the game may use (DebugViewer::set_gpu_limit: frame starts
//                        held the last frame's GPU time x 100 / percent apart); 10..100, 100 = no limit.
//   online_speed = on    on: the game's online speed: the game timer at 61.5 Hz while every tick still steps 1/60 s, 2.5% faster,
//                        the Skate 2 port's Online Speed figure (Wispp's: the middle of the 61 - 62 Hz OnlineNetwork::
//                        UpdateInputRate 82746FC0 keeps a connected game at; user 2026-12-05: "just change our 3% to wispp 2.5%";
//                        research/ONLINE_SPEED.md "CE"). Before: TU3's top online rate, 62 Hz (3.33%).
//                        On by default and when a config.ini has no such key (the user, 2026-11-27: "have online speed on by
//                        default"); a run without a config.ini (dev / scripted runs) stays at 60 Hz unless --online-speed.
//   online = ...         (older files) read and ignored: every game can go online, signing in when the player picks
//                        something online (online_play.hpp; the user, 2026-11-27: "make it so the online checkbox is gone")
//   v10_bounce_pop = off on: the 1.0 (unpatched default.xex) KnownAir dismount: getting off the board just before a
//                        landing leaves the board instead of wiping out (TU3 added that wipeout; research/V10_BOUNCE_POP.md).
//                        F5 toggles it in play.
//   clean_landings = retail  ==== score parity ==== retail: the CLEAN / SKETCHY grade the points read is taken on the first
//                        ground ticks after touchdown (the deck velocity has turned toward the board, like the retail recording;
//                        held grabs and flick-outs land clean as in the real game). strict: the touchdown tick itself (the
//                        build before 2026-12-01). research/SCORE_PARITY_CLIPS.md.
//   score_multiplier = on  ==== score parity ==== off: no x1.5 / x2 / x3 multiplier and no line in any mode (every sequence
//                        banks its own points, like the 1-Ups, Spot Battles and Own the Spot in the real game).
//   world_dmos = on      off: the open-world maps without their streamed DMOs (world_dmos::enabled, the same switch as
//                        --no-world-dmos; research/WORLD_DMOS.md). User, 2026-11-09: "in the config file should have a toggle for dmos"
//   msaa = 4             ==== Game Settings > Mods > Other ==== anti-aliasing of the scene: off, 2, 4, 8 (the samples a pixel; the
//                        GPU's own best below a level it lacks). Read when a renderer starts: Other > Anti-Aliasing saves it here and
//                        the next map (or launch) builds its renderer with it. Unset = 4 (--msaa N / --no-aa still win over the file).
//   exposure_ev = 0      HOST picture brightness in EV stops (2^EV on the game's frame exposure; render::FrameParams::user_exposure),
//                        -3..+3, 0 = the retail image. Up / Down arrow in play step it by 0.25 and write it back here
//                        (save_exposure_ev: only that line changes; a file without the key gets it above its first [section]).
//   living_world = off   ==== living world ==== on: pedestrians, traffic and AI skaters in the open-world maps (the same
//                        switch as --living-world; a later --living-world still turns it on). Re-added 2026-12-22.
//   road_camera = off    ==== road camera ==== on: TU3's Low camera graph "Road" states (SkaterIsOnRoad 82DF5EF0: bl_road /
//                        bl_road_turning, which blend into bl_road_fast's low side-on road_fast from 15 m/s and its lean leaves
//                        road_fast_left / road_fast_right, FramingRoll -7 / +7 deg; research/CAMERA.md "Road camera"); off: on a
//                        road the camera takes the Ground states as it does anywhere else (main.cpp camera_tick's on_road). Off by
//                        default and when unset. config.ini only: no Mods > Other / Video Settings row, and the launcher hides it
//                        (game_settings_panel.py HIDDEN_KEYS). User, 2026-12-12: "can we remove road cam like when your going
//                        really fast down a road and it like tilts the camera ... turn it off by default and expose it as a
//                        option only in the config ini".
//   discord_status = on  ==== discord ==== off: no Discord status (discord_presence.hpp: "Playing Skate 3", the icon, and in a
//                        playtest the build number and the playtest Discord button). Unset = on.
//   [mods] (==== mods ==== the Community Edition mods built into the game, skate3/modding/mod_manager.hpp)
//   graphics_overhaul = on   Graphics Overhaul (lighting, skies, street lamps, fog, the debug camera row)
//   hud_colours = on         HUD Colours (the HUD / menu recolour)
//   custom_logos = on        Custom Logos (your own graphics in Edit Skater, the Mouse Lock row)
//                        off: the mod does not run and the game is retail there. A key that is not in the file leaves the
//                        choice saved in the game (local\mods.txt). Game Settings > Mods > <mod> > Enabled switches a mod
//                        while playing and writes its key back here (save_value). User, 2026-11-22: "rework the mods
//                        directly into the codebase and have the[m] still togglable in the launc[h]er".
//   [maps] (==== custom maps ====, research/CUSTOM_MAPS.md)
//   blender =            the path to blender.exe (or its folder) for the maps read from .blend files; empty = the game looks
//                        for it (SKATE3_BLENDER, Program Files\Blender Foundation, PATH, Steam)
//   skaterxl_maps =      ==== Skater XL maps ==== the player's own folders of Skater XL maps (';' between several), the only
//                        Skater XL folders read (user, 2026-11-26: "in the launcher we need a way to link skater xl map
//                        folder"; the launcher's Folder... picker writes it; 2026-11-29: Documents\SkaterXL no longer read by itself)
//   skate_it_data =      ==== skate it world ==== the player's Skate It (Wii): a decrypted disc image or a Dolphin "Extract Entire
//                        Disc" folder (research/SKATE_IT_WORLD.md); its 14 levels join the map list and the Locations tab. Sets
//                        SKATE_IT_DATA for assets::find_skate_it_data. An encrypted image is not read (CE holds no Wii key).
//   [dev] (do not touch: testing settings, they can change between builds)
//   online_speed_percent = 2.5   how much faster online_speed runs: 2.5 = 61.5 Hz (the Skate 2 port's Online Speed), 3.33 = TU3
//                        online's top rate (62 Hz), 3.17 = the comp community's S3Native menu (PS3 period 0x0194FC94 16666 -> 16154
//                        us), 1.56 = their RPCS3 trainer byte (16410 us). A file's 3.33 is the old template's default: read as 2.5.
//   debug_camera = off   on: F2 or D-pad Left + right stick click flies TU3's Manual Cam on the controller (manual_cam.hpp); B / Esc
//                        spawns the skater there (main.cpp). Also Control Settings > Debug Camera in the game (no mod needed).
//   speed_wobble_strength = 1   ==== speed wobble ==== HOST tuning (research/SPEED_WOBBLE.md): x on the board's speed wobble
//                        (SpeedWobble 82C0DBE8's displacement through the mode's amplitude multiplier, and SpeedWobble+36 the
//                        turn conditioner reads), 0 = none, 1 = TU3; 0..5. Above the start speed the steering tilt is still
//                        halved at 0, as SpeedWobble does while active.
//   speed_wobble_start = 0      m/s added to the speed the wobble starts at (the mode's activation term), 0 = TU3; -20..50
//   speed_camera_shake = 1      x on the camera's speed shake (Iris::ShakeEffect 82E05800 AmplitudeMin / Max; the landing
//                        impulse is not scaled), 0 = none, 1 = TU3; 0..5
//   input_delay_ms = 0   ==== input delay ==== HOST test setting: the game reads each controller poll this many ms late
//                        (main.cpp's delay line after the pad manager's poll; every slot, menus included), 0 = none; 0..500.
//                        User, 2026-11-18: "add a dev option it add ms of input delay". Game Settings > Mods > Other > Input
//                        Delay sets it in play and writes this line (user, 2026-12-05; other_settings.hpp input_delays). The
//                        game takes the pad once a tick, so it plays as the nearest whole number of reads (17 ms = 1 tick).
//   pad_poll_hz = 60     ==== pad poll rate ==== how often the game reads the controllers (main.cpp, before the input delay
//                        line): 60 = once per game tick, as TU3 (60 a second; 62 with online_speed, fewer in slow motion) and
//                        60 a second while the game is held (menus, pause, the picker); 0 = every presented frame (before
//                        2026-11-18: up to max_fps); any other value = that many reads a second on a plain clock; 0..1000.
//                        User, 2026-11-18: "add 60hz polling to the controller instead of the unlimited were doing"
//   startup_sequence = off ==== startup sequence ==== the game's boot before play (main.cpp: the ESRB screen, the EA / Black Box
//                        movie ea_intro, Press Start), as TU3's StateBootFlow shows it; off = straight into the game. Off by
//                        default and when unset, in every build (the user, 2026-11-27: "make the default config for the startup
//                        shi to be turned off"; it was on in the playtest exe); --hidden / scripted runs never show it.
//   last_run_window = on ==== QOL: the last run's two seconds ==== a Spot Battle's last run gets the 2 s after its timer that every
//                        other run gets (missions set_last_run_window; research/PARTY_PLAY.md section 29); off = TU3's rule (the
//                        challenge's last run ends at once). On when unset. NOT in the shipped config.ini (default_text): the
//                        user, 2026-12-07: "this is a QOL mod so just rewrite the code and have a dev config.ini thing to turn it
//                        off but dont expose to user".
//   [controls] (==== controllers ====, skate3/input/pad_config.hpp)
//   controller_profile =  a global profile name in _internal\input_configs\global (RPCS3's --input-config); empty = RPCS3's own
//                        pick (per-game config, the active configuration, Default.yml), or automatic when there is no file
//   pad_trace = off      on: a PAD_STATE line in the log whenever a pad's buttons / sticks change (testing a pad)
//   button_prompts = auto  ==== button prompts ==== which pad's buttons the screen shows (skate3/input/button_style.hpp):
//                        auto = the pad used last (a PlayStation pad shows the PS3 game's buttons), xbox, playstation.
//                        User, 2026-11-23: "controller input detector to change the on screen button types ps/xb"
//   ps3_files =          optional: the folder of a PS3 copy of Skate 3 to read the PlayStation button pictures from
//                        (skate3/assets/ps3_buttons.hpp); empty = the PS3 game's pictures built into the game (user,
//                        2026-11-28: no PS3 copy needed). SKATE3_PS3_FILES does the same.
//
// Lines are `key = value`; `#` / `;` start a comment; `[section]` lines are headings only. Unknown keys and bad values are
// reported (CONFIG lines) and ignored.
#include <algorithm>
#include "skate3/io/long_path.hpp"
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace playtest_config {

// Online speed as a percentage: the Skate 2 port's Online Speed, 61.5 Hz over 60 Hz (its ONLINE_SPEED_STEP 2e9 / 123 ns; the
// middle of the 61 - 62 Hz OnlineNetwork::UpdateInputRate keeps a connected game at; research/ONLINE_SPEED.md). Before 2026-12-05
// TU3's top rate, 62 Hz / 60 Hz (3.33), which every config.ini of that time names: legacy_online_speed_percent reads as this.
// The game-time scale is 1 + percent / 100.
inline constexpr double default_online_speed_percent = (61.5 / 60.0 - 1.0) * 100.0;
inline constexpr double legacy_online_speed_percent = 3.33;

// ==== exposure ==== HOST picture brightness (not a TU3 setting): EV stops on the game's frame exposure, its range and key step.
inline constexpr float exposure_ev_min = -3.f, exposure_ev_max = 3.f, exposure_ev_step = 0.25f;

// ==== field of view ==== HOST (Game Settings > Video Settings > Field of View): the gameplay camera's FOV in percent of the game's own
// (TU3's camera rig lens), 100 = retail. Stepped by 5 in the menu.
inline constexpr int fov_percent_min = 70, fov_percent_max = 130, fov_percent_step = 5, default_fov_percent = 100;
inline constexpr const char* fov_percent_description =
    "Field of view (percent of the game's camera, 70 to 130): 100 = the real game's view, higher = wider. Also in Game Settings > Video Settings.";

// ==== resolution ==== HOST (Game Settings > Video Settings > Resolution / Resolution Scale): the size the game draws at, "native"
// (the window's) or WIDTHxHEIGHT, and a scale on it in percent; the picture is scaled to the window and the HUD drawn at the window's
// size. Stepped by 5 in the menu.
inline constexpr int resolution_scale_min = 50, resolution_scale_max = 200, resolution_scale_step = 5, default_resolution_scale = 100;
inline constexpr const char* resolution_description =
    "Resolution the game draws at: native (the window's size) or WIDTHxHEIGHT, e.g. 1920x1080; the picture is scaled to the window. Also in Game Settings > Video Settings.";
inline constexpr const char* resolution_scale_description =
    "Resolution scale (percent, 50 to 200): the drawn size times this; under 100 runs faster and softer, over 100 sharper and slower. The HUD stays at the window's size. Also in Game Settings > Video Settings.";
// "WIDTHxHEIGHT" (or "W X H"), each side 64..16384: the size; anything else (e.g. "native"): none.
inline std::optional<std::pair<int, int>> parse_resolution(std::string_view text) {
    std::string s;
    for (const char c : text) if (c != ' ') s += static_cast<char>(c == 'X' ? 'x' : c);
    const auto x = s.find('x');
    if (x == std::string::npos || x == 0 || x + 1 >= s.size()) return std::nullopt;
    int w = 0, h = 0;
    for (std::size_t i = 0; i < x; ++i) { if (s[i] < '0' || s[i] > '9' || w > 100000) return std::nullopt; w = w * 10 + (s[i] - '0'); }
    for (std::size_t i = x + 1; i < s.size(); ++i) { if (s[i] < '0' || s[i] > '9' || h > 100000) return std::nullopt; h = h * 10 + (s[i] - '0'); }
    if (w < 64 || h < 64 || w > 16384 || h > 16384) return std::nullopt;
    return std::pair{w, h};
}

// ==== anti-aliasing ==== the scene's MSAA samples a pixel when config.ini has no `msaa` key (1 = off), and how a value is written.
inline constexpr int default_msaa = 4;
inline std::string format_msaa(int samples) { return samples <= 1 ? "off" : std::to_string(samples); }

struct Config {
    std::optional<float> max_fps;
    std::optional<bool> vsync;                 // ==== gpu load ==== unset = on (main.cpp: never for --hidden runs)
    std::optional<bool> fullscreen;            // ==== fullscreen ==== unset = off: the window starts borderless over its monitor
    std::optional<float> background_fps;       // ==== gpu load ==== unset = default_background_fps, 0 = off
    std::optional<float> gpu_limit;            // ==== gpu load ==== percent of the GPU's time the game may use; unset / 100 = no limit
    std::optional<bool> fps_counter;
    std::optional<bool> advanced_replay_editor; // ==== replay studio ==== replay_editor = normal | advanced
    std::optional<bool> colour_grade; // ==== colour grade toggle ==== the map's colour cube (Video Settings > Colour Grade)
    std::optional<bool> performance_mode;      // ==== performance mode ==== unset = off
    std::optional<int> fov_percent;            // ==== field of view ==== unset = 100, clamped to fov_percent_min..max
    std::optional<std::string> resolution;     // ==== resolution ==== "native" or "WxH"; unset = native
    std::optional<int> resolution_scale;       // ==== resolution ==== percent, unset = 100, clamped to resolution_scale_min..max
    std::optional<bool> online_speed;
    std::optional<bool> world_dmos;            // unset = on (world_dmos::enabled's default)
    std::optional<float> online_speed_percent; // [dev]
    bool online_speed_percent_legacy = false;  // [dev] the file names the old default 3.33 (read as 2.5): upgrade_legacy_online_speed
    std::optional<bool> debug_camera;          // [dev]
    std::optional<std::string> controller_profile; // [controls]
    std::optional<bool> pad_trace;                 // [controls]
    std::optional<std::string> button_prompts;     // [controls] ==== button prompts ==== "auto" / "xbox" / "playstation" (checked text)
    std::optional<std::string> ps3_files;          // [controls] ==== button prompts ==== the PS3 game's folder; empty = found by the game
    std::optional<bool> v10_bounce_pop;            // ==== v10 bounce pop ====
    std::optional<bool> online_custom_meshes;      // ==== full characters ==== other players' characters / mesh items drawn (Mods > Other)
    std::optional<bool> online_physics;            // ==== online physics ==== TU3's network-game physics in an online game or Party Play (Mods > Other)
    std::optional<bool> mods_view_icons;           // ==== mods list ==== mods_view = list | icons (Game Settings > Mods, Y switches)
    std::optional<bool> clean_landings_retail;     // ==== score parity ==== clean_landings = retail (true) / strict (false)
    std::optional<bool> score_multiplier;          // ==== score parity ==== off: no multiplier / line anywhere
    std::optional<float> exposure_ev;              // ==== exposure ==== HOST, clamped to exposure_ev_min..max
    std::optional<int> msaa;                       // ==== anti-aliasing ==== samples a pixel: 1 (off), 2, 4, 8 or 16
    std::optional<float> speed_wobble_strength;    // [dev] ==== speed wobble ==== 0..5
    std::optional<float> speed_wobble_start;       // [dev] m/s, -20..50
    std::optional<float> speed_camera_shake;       // [dev] 0..5
    std::optional<bool> discord_status;            // ==== discord ==== unset = on
    std::optional<bool> online;                    // ==== online ==== older files' switch: read, not used (every game can go online)
    std::optional<std::string> online_name;        // 1 to 16 letters, digits, spaces, - _ '
    std::optional<std::string> online_server;      // "host:port"; empty = the build's default server
    std::optional<std::string> online_challenge;   // a challenge to play online (1up_univ_02 ...); empty = online free skate
    std::optional<bool> skate_barrier_break;       // ==== barrier break ==== Skate 2's S.K.A.T.E. rule: getting off the board does not fail the attempt
    std::optional<bool> skate_out_of_bounds;       // ==== skate out of bounds ==== out-of-bounds (teleport) and grass (bail) surfaces do nothing
    std::optional<bool> no_invisible_walls;        // ==== no invisible walls ==== the undrawn walls at the map edges do not collide
    std::optional<bool> instant_marker_teleport;   // ==== instant marker teleport ==== Go To Marker with no hold and no static
    std::optional<bool> no_board_magnetism;        // ==== no board magnetism ==== an on-foot jump is not bent onto the board
    std::optional<bool> online_free_roam;          // ==== online free roam ==== no play area in an online free skate
    std::optional<bool> online_replay_editor;      // ==== replay editor online ==== the Replay Editor in online free roam (never during a round)
    std::optional<bool> spectate_notice;           // ==== online ==== the "Watching <name>" line when spectating starts (config only; unset = off)
    std::optional<bool> road_camera;               // ==== road camera ==== TU3's Road camera states on a road; unset = off (config.ini only)
    std::optional<std::string> skate2_data;        // ==== online ==== the user's Skate 2 data folder (holds data/db/db.big); empty = look beside the game's folders
    std::optional<std::string> skate_it_data;      // ==== skate it world ==== the user's Skate It: a decrypted Wii disc image or a Dolphin extract; empty = no Skate It
    std::optional<bool> safe_mode;                 // [maps] ==== last position ==== on: a start resumes only in a Skate 3 map
    std::optional<std::string> skate1_data;        // ==== skate 1 world ==== the user's Skate 1 disc image, or a folder holding content/world/stream/BAM.xst; empty = no Skate 1
    std::optional<std::string> cosmetics_sources;  // ==== foreign cosmetics ==== the Edit Skater filter (Y): "skate3,skate2,skate1,custom", the ones that are on; unset = all
    std::optional<bool> living_world;              // ==== living world ==== on: pedestrians, traffic and AI skaters in the open-world maps; unset = off
    std::optional<float> input_delay_ms;           // [dev] ==== input delay ==== 0..input_delay_ms_max, unset = 0
    std::optional<int> pad_poll_hz;                // [dev] ==== pad poll rate ==== 0..pad_poll_hz_max, unset = default_pad_poll_hz
    std::optional<bool> startup_sequence;          // [dev] ==== startup sequence ==== unset = off (every build)
    std::optional<bool> gpu_limit_on;              // [dev] ==== gpu limit toggle ==== unset = on (gpu_limit applies)
    std::optional<bool> verbose_log;               // ==== verbose log ==== unset = off (render/host_sky.hpp verbose_log); not a [dev] key: the launcher's Settings > Game lists it
    std::optional<bool> last_run_window;           // [dev] ==== QOL: the last run's two seconds ==== unset = on (not in default_text)
    std::vector<std::pair<std::string, bool>> mods; // [mods] ==== mods ==== the keys the file has (mod_keys), in file order
    std::optional<std::string> blender;             // [maps] ==== custom maps ==== blender.exe (or its folder); empty = found by the game
    std::optional<std::string> skaterxl_maps;       // [maps] ==== Skater XL maps ==== linked folders (';' between); empty = no Skater XL maps
};

// ==== mods ==== the [mods] keys: one per mod built into the game (skate3::modding::builtin_mods' config_key).
inline constexpr std::array<std::string_view, 15> mod_keys{"graphics_overhaul", "hud_colours", "custom_logos", "clean_replays",
                                                           "party_play_plus", "media_controls", "realistic_mod", "weather", "christmas",
                                                           "movable_hud", "custom_font", "hud_style", "custom_challenges",
                                                           "pb_leaderboard", "trick_packs"};

// ==== speed wobble ==== the [dev] tuning ranges (HOST; 1 / 0 / 1 = TU3).
inline constexpr float speed_wobble_strength_max = 5.f, speed_wobble_start_min = -20.f, speed_wobble_start_max = 50.f, speed_camera_shake_max = 5.f;
// ==== input delay ==== the [dev] input_delay_ms range (HOST).
inline constexpr float input_delay_ms_max = 500.f;
// ==== pad poll rate ==== the [dev] pad_poll_hz range and default: 60 = one read per game tick (TU3), 0 = every frame (HOST).
inline constexpr int default_pad_poll_hz = 60, pad_poll_hz_max = 1000;
// ==== gpu load ==== the frame cap while another program has the focus (HOST; 0 = none).
inline constexpr float default_background_fps = 30.f;

// ==== foreign cosmetics ==== the comment save_setting writes above cosmetics_sources in a file that lacks it.
inline constexpr const char* cosmetics_sources_description =
    "Edit Skater's items shown (Y on an item list): any of skate3, skate2, skate1, custom, comma separated. Skate 2 and Skate 1 items need skate2_data / skate1_data.";
// ==== living world ==== the one-line comment save_setting writes above living_world in a file that lacks it.
inline constexpr const char* living_world_description =
    "Living world (on / off): pedestrians, traffic and AI skaters in the open-world maps.";
// ==== performance mode ==== the one-line comment save_setting writes above performance_mode in a file that lacks it.
inline constexpr const char* performance_mode_description =
    "Performance Mode (on / off): the most frames a second: simpler shading (no shine or reflections), no shadows, bloom, "
    "anti-aliasing (from the next start) or Graphics Overhaul, the world's detail drawn 300 m around you. Also in Game Settings > "
    "Video Settings.";

// ==== debug camera ==== the comment save_setting writes above debug_camera in a file that lacks it (Control Settings > Debug Camera).
inline constexpr const char* debug_camera_description =
    "Debug camera (on / off): F2 or D-pad Left + right stick click flies a free camera (left stick flies, hold RT to go faster, right "
    "stick looks); B or Esc puts you on your board there. Also in Game Settings > Control Settings.";

// ==== online physics ==== the comment save_setting writes above online_physics in a file that lacks it (the Mods > Other row's).
// ==== no board magnetism ==== (Mods > Other row and config.ini)
inline constexpr const char* instant_marker_teleport_description =
    "Instant marker teleport (on / off): LB + D-pad up takes you back to your marker at once, with no hold and no static.";
inline constexpr const char* no_board_magnetism_description =
    "No board magnetism (on / off): a jump on foot is no longer pulled onto your board; you land on it only if the jump already comes down on the deck. Y still gets you on (the board comes to your hands). Offline only.";
inline constexpr const char* online_physics_description =
    "Online physics (on / off): in an online game or Party Play your skater uses the real game's online physics: fewer solver "
    "passes, your own arms and legs never hit each other, skaters pass through each other, and off your board you pass through a "
    "loose board. Off = the offline physics there too. Also in Game Settings > Mods > Other.";

// ==== fullscreen ==== the comment save_setting writes above fullscreen in a file that lacks it (the launcher lists it then).
inline constexpr const char* fullscreen_description =
    "Fullscreen (on / off): on = the game starts in windowed borderless fullscreen (its window covers the whole monitor, no "
    "border); off = a normal window. Alt+Enter switches between them while playing.";

// ==== vsync switch ==== the comment save_setting writes above vsync in a file that lacks it (and the Mods > Other row's).
// ==== verbose log ==== (user 2026-12-20: "add verbose logging option in the settings") the key's comment, as the game writes it into an older file
inline constexpr const char* verbose_log_description =
    "Verbose logging (on / off): on = more in gamedata\\last_run.log for a bug report: every shader as it compiles, the frame times and the memory. Turn it on, play until the problem shows, then send the log.";
inline constexpr const char* vsync_description =
    "VSync (on / off): on = frames wait for the monitor's refresh, so the game never runs faster than the screen shows (a 240 Hz "
    "monitor caps it at 240); off = no wait, only max_fps caps it. Also in Game Settings > Mods > Other.";

inline const char* default_text =
    "# Skate 3 Native playtest settings. Save this file and restart the game to apply them.\n"
    "\n"
    "# Frame-rate cap (frames per second). 0 = uncapped. F3 turns the cap off and on while playing.\n"
    "# Lower = less load on the graphics card (60 is smooth; a cap above what your card can draw keeps it at 100%).\n"
    "max_fps = 60\n"
    "# VSync (on / off): on = frames wait for the monitor's refresh, so the game never runs faster than the screen shows (a 240 Hz\n"
    "# monitor caps it at 240, whatever max_fps or F3 say); off = no wait, only max_fps caps it. Also in Game Settings > Mods > Other.\n"
    "vsync = on\n"
    "# Frame-rate cap while another program has the focus (alt-tabbed), so the PC stays responsive. 0 = off.\n"
    "background_fps = 30\n"
    "# GPU limit (percent, 10 to 100): the most of the graphics card's time the game uses, the rest stays free for the PC.\n"
    "# Works with any frame cap, uncapped too: the game gets fewer frames instead of all of the card. 100 = no limit.\n"
    "gpu_limit = 100\n"
    "fps_counter = off\n"
    "# Colour grade (on / off): the map's colour correction (its colour cube). Also in Game Settings > Video Settings.\n"
    "colour_grade = on\n"
    "\n"
    "# Performance Mode (on / off): the most frames a second, for slower graphics cards or streaming while you play. The game\n"
    "# keeps its resolution but is drawn with simpler shading (no shine or reflections) and without shadows, bloom,\n"
    "# anti-aliasing (from the next start) or the Graphics Overhaul (it waits until this is off); the world's detail is drawn\n"
    "# only 300 m around you. Off = the normal look. Also in Game Settings > Video Settings.\n"
    "performance_mode = off\n"
    "\n"
    "# DLC challenges (on / off): every career challenge of your DLC packs (Maloof NYC, Art Gallery, After Dark, Danny Way's\n"
    "# Mega Compound: photos, films, contests, demos, Dominations, Own the Lots, Own the Spots) is open from the start of the\n"
    "# career. Off = the real game: each pack opens its challenges one at a time as you complete them. The DLC 1-Ups, Spot\n"
    "# Battles and S.K.A.T.E. are played in Party Play.\n"
    "\n"
    "# Field of view (percent of the game's camera, 70 to 130): 100 = the real game's view, higher = wider. Also in Game\n"
    "# Settings > Video Settings.\n"
    "fov_percent = 100\n"
    "\n"
    "# Road camera (on / off): the real game's road camera. Going fast down a road, the camera drops low and to one side\n"
    "# and tilts as you lean. Off = the same camera on roads as everywhere else.\n"
    "road_camera = off\n"
    "\n"
    "# Fullscreen (on / off): on = the game starts in windowed borderless fullscreen (its window covers the whole monitor, no\n"
    "# border); off = a normal window. Alt+Enter switches between them while playing.\n"
    "fullscreen = off\n"
    "\n"
    "# Verbose logging (on / off): on = more in gamedata\\last_run.log for a bug report: every shader as it compiles, the\n"
    "# frame times and the memory. Turn it on, play until the problem shows, then send the log.\n"
    "verbose_log = off\n"
    "\n"
    "# Resolution the game draws at: native (the window's size) or WIDTHxHEIGHT, e.g. 1920x1080; the picture is scaled to the\n"
    "# window. Also in Game Settings > Video Settings.\n"
    "resolution = native\n"
    "\n"
    "# Resolution scale (percent, 50 to 200): the drawn size times this; under 100 runs faster and softer, over 100 sharper and\n"
    "# slower. The HUD stays at the window's size. Also in Game Settings > Video Settings.\n"
    "resolution_scale = 100\n"
    "\n"
    "# Replay Editor (normal / advanced): normal opens the game's own editor (its menu has the Advanced Editor: keyframes,\n"
    "# mouse and keyboard, FX packs, projects); advanced opens the Advanced Editor first.\n"
    "replay_editor = normal\n"
    "\n"
    "# Online speed (on / off): the game runs 2.5% faster, like an online game (the Skate 2 port's Online Speed).\n"
    "online_speed = on\n"
    "\n"
    "# Online physics (on / off): in an online game or Party Play your skater uses the real game's online physics: fewer\n"
    "# solver passes, your own arms and legs never hit each other, skaters pass through each other, and off your board you\n"
    "# pass through a loose board. Off = the offline physics there too.\n"
    "online_physics = on\n"
    "\n"
    "# 1.0 bounce pop (on / off): getting off your board just before you land works like the game's first release\n"
    "# (version 1.0): you leave the board instead of bailing. The title update (TU3) made that a bail. F5 switches it\n"
    "# on and off while you play.\n"
    "v10_bounce_pop = off\n"
    "\n"
    "# Clean landings (retail / strict): retail grades CLEAN the way the real game does, a moment after the wheels touch,\n"
    "# so held grabs and dark-catch flick-outs land clean like on the real game. strict = the older, harder timing.\n"
    "clean_landings = retail\n"
    "\n"
    "# Score multiplier (on / off): off = no x1.5 / x2 / x3 multiplier and no line score, every combo banks its own points\n"
    "# (how the real game scores 1-Ups, Spot Battles and Own the Spot).\n"
    "score_multiplier = on\n"
    "\n"
    "# World objects (on / off): the bins, benches, newspaper boxes and other movable objects placed around the open-world\n"
    "# maps. off = the maps without them (objects you place yourself still work).\n"
    "world_dmos = on\n"
    "\n"
    "# Living world (on / off): pedestrians, traffic and AI skaters in the open-world maps. How many\n"
    "# of each follows Start > Free Play > X Settings (traffic / pedestrians / AI skaters).\n"
    "living_world = off\n"
    "\n"
    "# Brightness (exposure) in stops, -3 to 3: 0 = the game's own picture, 1 = twice as bright, -1 = half as bright.\n"
    "# The Up and Down arrow keys change it while you play (a quarter stop, 0.25, a press) and save it here.\n"
    "exposure_ev = 0\n"
    "\n"
    "# Anti-aliasing (MSAA): off, 2, 4 or 8 samples a pixel; a GPU that lacks a level uses its best one below it. Game Settings >\n"
    "# Mods > Other > Anti-Aliasing changes it while you play (it takes effect when the next map loads).\n"
    "msaa = 4\n"
    "\n"
    "# Discord status (on / off): while you play, your Discord profile shows Skate 3, this build's number and a button\n"
    "# to join the playtest Discord.\n"
    "discord_status = on\n"
    "\n"
    "# Mods (on / off). The Community Edition mods are part of the game; off = that part of the game is as the\n"
    "# original. You can also switch them while you play (Game Settings > Mods), which saves the choice here.\n"
    "[mods]\n"
    "# Graphics Overhaul: dynamic lighting and shadows, your own HDRI skies, street lamps at night, fog and bloom.\n"
    "graphics_overhaul = on\n"
    "# HUD Colours: recolour the HUD and the menus.\n"
    "hud_colours = on\n"
    "# Custom Logos: your own pictures and videos on shirts, decks and hats in Edit Skater.\n"
    "custom_logos = on\n"
    "# Hide the Show LS prompt while the replay controls are hidden.\n"
    "clean_replays = on\n"
    "# Better Party Play: Party Play for 1 to 4 players with your own skater (The Legend); the setup asks the difficulty,\n"
    "# a 1-Up's round and the cutscenes; solo 1-Up, no 3-2-1, LB + D-pad Up resets the round.\n"
    "party_play_plus = on\n"
    "# Media Controls: the game's music controls play your own music, whatever plays in Windows (Spotify, a browser): LB quick\n"
    "# menu D-pad Left / Right = previous / next track, LB + A = play / pause; the game's soundtrack is muted (off by default).\n"
    "media_controls = off\n"
    "# Realistic Mod: Skater XL-style physics sliders with the Flick-It controls kept (gravity, pop, speed, friction, spin,\n"
    "# trick speed or flick-speed tricks, Manual Catch, grind magnetism, assists, camera; Game Settings > Mods; off by default).\n"
    "realistic_mod = off\n"
    "# Weather: snow, rain and thunderstorms, cloudy and sunny days, or Random Weather (another every few minutes; Game Settings\n"
    "# > Mods > Weather). Needs the Graphics Overhaul on and the Weather pack.\n"
    "weather = on\n"
    "# Christmas: Christmas trees and strings of hanging lights around the world, from the Christmas pack (Christmas.sce).\n"
    "christmas = on\n"
    "# Movable HUD: move and size every part of the gameplay HUD (Game Settings > Mods > Movable HUD > Edit Layout); layouts\n"
    "# Retail (the game's own, where it starts), Minimal, Streamer and three of your own.\n"
    "movable_hud = on\n"
    "# Custom Font: any font for the game's text (a .ttf, .otf or .woff dropped on the game or put in gamedata\\fonts), a title\n"
    "# font, and the HUD and menu text sizes (Game Settings > Mods > Custom Font; the game's own Futura until you pick one).\n"
    "custom_font = on\n"
    "# HUD Style: Skate 3's, Skate 2's or Skate 1's HUD while you skate (Game Settings > Mods > HUD Options > HUD Style; Skate 3's\n"
    "# until you pick another). Skate 2 / Skate 1 need their game files (skate2_data / skate1_data). The menus stay Skate 3's.\n"
    "hud_style = on\n"
    "# Custom Challenges: the challenge packs' games in Party Play (Smokeys Challenges.sce: the comp menu's sessions); install a\n"
    "# challenges .sce in the launcher. Off: Party Play lists only the game's own challenges.\n"
    "custom_challenges = on\n"
    "# PB Leaderboard: every score of each Party Play and online session, the best first, with your runs' demos (Tab while\n"
    "# you skate, or the pause menu's PBs row); your PB skates beside you as a ghost and a new PB\n"
    "# saves its own demo (Game Settings > Mods > PB Leaderboard switches both).\n"
    "pb_leaderboard = on\n"
    "# Trick Packs: new flick tricks from the trick packs you install ; install a tricks .sce in the launcher\n"
    "# and flick a trick's pattern with the right stick. Off: every flick is the game's own.\n"
    "trick_packs = on\n"
    "\n"
    "# Custom maps: every .blend file in the maps folder is a map. The game reads them with Blender (blender.org). Leave\n"
    "# this empty to let the game find Blender, or give the path to blender.exe.\n"
    "[maps]\n"
    "blender =\n"
    "# Skater XL maps folder: link the folder your Skater XL maps are in (Skater XL keeps them in Documents\\SkaterXL\\Maps)\n"
    "# to list them in the game. Several folders: put ; between them.\n"
    "skaterxl_maps =\n"
    "# Your name online: 1 to 16 letters, digits, spaces, - _ or '. Skate with other players on the Skate 2 PC port's\n"
    "# online servers: the game starts offline and signed out, and picking something online signs you in to EA Nation\n"
    "# (pause, the Multiplayer tab, Online Challenge Map; or Options, Sign in to EA Nation, which also signs you out).\n"
    "online_name =\n"
    "# The online server, as host:port. Empty = this build's own server.\n"
    "online_server =\n"
    "# Straight into an online challenge when the game starts, without the menu: the name of a 1-Up, S.K.A.T.E., Spot\n"
    "# Battle or Hall of Meat spot on the map you are on (1up_univ_02, skate_univ_01, ots_univ_01_ol, hom_univ_01_sp ...).\n"
    "# You join a game of it or make one; the game's host starts it with Start Challenge in the pause menu. 1-Up\n"
    "# games are shared with Skate 2 PC port players; S.K.A.T.E., Spot Battle and Hall of Meat are too when your Skate 2\n"
    "# data is found (below), else those three are between players of this game. Empty = start offline (the usual way).\n"
    "online_challenge =\n"
    "# Your Skate 2: its disc image (the Xbox 360 .iso, read in place), or a folder holding data\\db\\db.big. For S.K.A.T.E.,\n"
    "# Spot Battle and Hall of Meat games shared\n"
    "# with Skate 2 PC port players: those run Skate 2's own challenge scripts, read from your copy of Skate 2. Empty = a\n"
    "# folder named \"skate 2 data\" beside the game's folders, if there is one.\n"
    "skate2_data =\n"
    "\n"
    "# Your Skate 1: its disc image (the Xbox 360 .iso, read in place; Skate 1 had no DLC), or a folder holding\n"
    "# data\\content\\world\\stream\\BAM.xst. Adds San Vanelona as it was in Skate 1 to the map list. Empty = no Skate 1.\n"
    "skate1_data =\n"
    "\n"
    "# Your Skate It (Wii): a decrypted copy of its disc image, or the folder Dolphin's \"Extract Entire Disc\" writes. Adds\n"
    "# Skate It's maps to the map list (the Challenge Map's Locations: Skate It). An encrypted disc image cannot be read.\n"
    "# Empty = no Skate It.\n"
    "skate_it_data =\n"
    "# Safe mode (on / off): the game starts where you last skated, in any map (Skate 3's, a custom map, Skate 1's or Skate\n"
    "# 2's San Vanelona, a Skate It level). On = only a Skate 3 map is reloaded: a last spot in a custom, Skate 1, Skate 2 or\n"
    "# Skate It map starts at University instead (use it when a map stops the game from starting). A map no longer installed\n"
    "# always starts at University.\n"
    "safe_mode = off\n"
    "\n"
    "# S.K.A.T.E. barrier break (on / off): Skate 2's rule. Skate 3 fails your attempt the moment you get off your board;\n"
    "# Skate 2 did not, so you could clear out of the S.K.A.T.E. area in the air, hop off your board before landing and\n"
    "# then set your trick anywhere outside the area. On brings that back for your own skater (and for everyone in Party\n"
    "# Play). Games played with Skate 2 PC port players run Skate 2's own rules and always allow it.\n"
    "skate_barrier_break = off\n"
    "\n"
    "# Skate out of bounds (on / off): the out-of-bounds ground that teleports you back and the grass that makes you bail\n"
    "# do nothing, so you can skate and walk on them. Water still makes you bail. Online only with online_free_roam, in free skate.\n"
    "skate_out_of_bounds = off\n"
    "\n"
    "# No invisible walls (on / off): the walls you cannot see at the edges of the map (Downtown) are gone. The ground past\n"
    "# them can still teleport you back: skate_out_of_bounds = on turns that off. Online only with online_free_roam, in free skate.\n"
    "no_invisible_walls = off\n"
    "\n"
    "# No board magnetism (on / off): a jump on foot is no longer pulled onto your board; you land on it only if the jump\n"
    "# already comes down on the deck. Y still gets you on (the board comes to your hands). Offline only.\n"
    "no_board_magnetism = off\n"
    "\n"
    "# Instant marker teleport (on / off): LB + D-pad up takes you back to your marker at once, with no hold and no static.\n"
    "instant_marker_teleport = off\n"
    "\n"
    "# Online free roam (on / off): in an online free skate the play area is gone, so you can skate anywhere in the district\n"
    "# (skate_out_of_bounds and no_invisible_walls work there too). Challenge rounds keep their play area.\n"
    "online_free_roam = off\n"
    "\n"
    "# Online Replay Editor (on / off): the Replay Editor (Back, or Create > Replay Editor) in an online free skate, never in an\n"
    "# online challenge game or during a round. The others keep seeing your skater where it stood.\n"
    "online_replay_editor = on\n"
    "\n"
    "# Spectate notice (on / off): when you start watching another player online (Player List > Spectate, or LB + B), a line\n"
    "# says who you are watching and that B stops. Off: no line; B and LB + B still work. Only here, not in the game's menus.\n"
    "spectate_notice = off\n"
    "\n"
    "# Controllers. Xbox pads work as always. PlayStation pads (DualShock 4, DualSense, DualShock 3 with the DsHidMini\n"
    "# driver) work too, with RPCS3's default layout. To use your RPCS3 controller settings, copy what is inside RPCS3's\n"
    "# config\\input_configs folder into gamedata\\input_configs, or press F8 in the game to set them up (the game picks\n"
    "# up a saved change within two seconds, even while it runs).\n"
    "[controls]\n"
    "# Which profile in gamedata\\input_configs\\global to use. Empty = the one RPCS3 marks active (or Default).\n"
    "controller_profile =\n"
    "# Pad test (on / off): writes every button and stick change to gamedata\\last_run.log.\n"
    "pad_trace = off\n"
    "# Button pictures on screen: auto = the buttons of the pad you used last (PlayStation pads show Cross, Circle,\n"
    "# Square, Triangle, L1, R1 ...), xbox = always the Xbox buttons, playstation = always the PlayStation ones.\n"
    "button_prompts = auto\n"
    "# The PlayStation button pictures are built into the game. To use the ones from a PS3 copy of Skate 3 instead\n"
    "# (modded button art, say), give its folder here (the one with PS3_GAME or USRDIR in it). Empty = the built-in ones.\n"
    "ps3_files =\n"
    "\n"
    "# ------------------------------------------------------------------------------------------------\n"
    "# DEV - DO NOT TOUCH. Testing settings: they can change or go away between builds.\n"
    "# ------------------------------------------------------------------------------------------------\n"
    "[dev]\n"
    "# How much faster online_speed runs the game, in percent. 2.5 = 61.5 Hz (Skate 2's port), 3.33 = the real game online's\n"
    "# top rate (62 Hz), 3.17 = the S3Native comp menu (16154 us frame period), 1.56 = the RPCS3 trainer byte (16410 us).\n"
    "online_speed_percent = 2.5\n"
    "# Debug camera (on / off): F2 or D-pad Left + right stick click flies the real game's hidden Manual Cam with the\n"
    "# controller (left stick flies, hold RT to go faster, right stick looks, D-pad up / down rises and sinks, D-pad left /\n"
    "# right zooms). B or Esc puts you on your board there; F2 again goes back without moving you. Also in the game:\n"
    "# Game Settings > Control Settings > Debug Camera.\n"
    "debug_camera = off\n"
    "# Speed wobble: how hard the board shakes side to side when you go very fast. 1 = the real game, 0 = no wobble,\n"
    "# 0.5 = half, 2 = double (0 to 5).\n"
    "speed_wobble_strength = 1\n"
    "# How much faster (or slower, with a minus) you have to go before the wobble starts, in m/s. 0 = the real game\n"
    "# (on Easy it starts between 22 and 30 m/s, depending on how tight your trucks are and how low you crouch). -20 to 50.\n"
    "speed_wobble_start = 0\n"
    "# Camera shake at speed: 1 = the real game, 0 = none, 0.5 = half (0 to 5). Landing shake stays as it is.\n"
    "speed_camera_shake = 1\n"
    "# Input delay: the game sees your controller this many milliseconds late (0 = none, up to 500), for trying\n"
    "# out how it plays with the lag of a console and TV.\n"
    "input_delay_ms = 0\n"
    "# Controller reads per second: 60 = once per game tick, like the real game (and 60 a second in the menus),\n"
    "# 0 = every frame the game draws (how it was before), other numbers = that many reads a second (0 to 1000).\n"
    "pad_poll_hz = 60\n"
    "# Startup sequence (on / off): the game's boot screens before you play, like the real game (the ESRB screen, the EA and\n"
    "# Black Box logos, Press Start). off = straight into the game.\n"
    "startup_sequence = off\n"
    "# GPU limit (on / off): on = the game uses at most gpu_limit percent of the graphics card (the rest stays free for\n"
    "# the PC); off = no limit, whatever gpu_limit says.\n"
    "gpu_limit_on = on\n";

inline std::string trim(std::string s) {
    const auto not_space = [](unsigned char c) { return !std::isspace(c); };
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), not_space));
    s.erase(std::find_if(s.rbegin(), s.rend(), not_space).base(), s.end());
    return s;
}

inline std::optional<bool> parse_bool(std::string v) {
    std::transform(v.begin(), v.end(), v.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (v == "on" || v == "true" || v == "yes" || v == "1") return true;
    if (v == "off" || v == "false" || v == "no" || v == "0") return false;
    return std::nullopt;
}

inline Config load(const std::filesystem::path& path) {
    Config config;
    skate3::io::ifstream in(path);
    if (!in) {
        skate3::io::ofstream out(path);
        if (out) out << default_text;
        std::cout << "CONFIG " << path.string() << (out ? " not found: written with the defaults\n" : " not found (and not writable): defaults\n");
        in.open(path);
        if (!in) return config;
    }
    std::string line;
    for (int number = 1; std::getline(in, line); ++number) {
        if (const auto comment = line.find_first_of("#;"); comment != std::string::npos) line.erase(comment);
        line = trim(line);
        if (line.empty() || line.front() == '[') continue; // [dev]: a heading only
        const auto equals = line.find('=');
        const std::string key = trim(line.substr(0, equals)), value = equals == std::string::npos ? "" : trim(line.substr(equals + 1));
        if (key == "max_fps") {
            try {
                std::size_t used = 0;
                const float fps = std::stof(value, &used);
                if (used != value.size() || fps < 0.f) throw std::invalid_argument(value);
                config.max_fps = fps;
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": max_fps needs a number (0 = uncapped), got \"" << value << "\"\n";
            }
        } else if (key == "replay_editor") { // ==== replay studio ====
            if (value == "normal" || value == "advanced") config.advanced_replay_editor = value == "advanced";
            else std::cout << "CONFIG line " << number << ": replay_editor needs normal or advanced, got \"" << value << "\"\n";
        } else if (key == "fullscreen") { // ==== fullscreen ====
            config.fullscreen = parse_bool(value);
            if (!config.fullscreen) std::cout << "CONFIG line " << number << ": fullscreen needs on or off, got \"" << value << "\"\n";
        } else if (key == "vsync") { // ==== gpu load ====
            config.vsync = parse_bool(value);
            if (!config.vsync) std::cout << "CONFIG line " << number << ": vsync needs on or off, got \"" << value << "\"\n";
        } else if (key == "gpu_limit") { // ==== gpu load ====
            try {
                std::size_t used = 0;
                std::string text = value;
                if (!text.empty() && text.back() == '%') text.pop_back();
                const float percent = std::stof(text, &used);
                if (used != text.size() || percent < 10.f || percent > 100.f) throw std::invalid_argument(value);
                config.gpu_limit = percent;
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": gpu_limit needs a percentage from 10 to 100 (100 = no limit), got \"" << value << "\"\n";
            }
        } else if (key == "background_fps") { // ==== gpu load ====
            try {
                std::size_t used = 0;
                const float fps = std::stof(value, &used);
                if (used != value.size() || fps < 0.f || fps > 1000.f) throw std::invalid_argument(value);
                config.background_fps = fps;
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": background_fps needs a number from 0 to 1000 (0 = off), got \"" << value << "\"\n";
            }
        } else if (key == "colour_grade") { // ==== colour grade toggle ====
            config.colour_grade = parse_bool(value);
            if (!config.colour_grade) std::cout << "CONFIG line " << number << ": colour_grade needs on or off, got \"" << value << "\"\n";
        } else if (key == "fps_counter") {
            config.fps_counter = parse_bool(value);
            if (!config.fps_counter) std::cout << "CONFIG line " << number << ": fps_counter needs on or off, got \"" << value << "\"\n";
        } else if (key == "performance_mode") {
            config.performance_mode = parse_bool(value);
            if (!config.performance_mode) std::cout << "CONFIG line " << number << ": performance_mode needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_speed") {
            config.online_speed = parse_bool(value);
            if (!config.online_speed) std::cout << "CONFIG line " << number << ": online_speed needs on or off, got \"" << value << "\"\n";
        } else if (key == "world_dmos") {
            config.world_dmos = parse_bool(value);
            if (!config.world_dmos) std::cout << "CONFIG line " << number << ": world_dmos needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_speed_percent") {
            try {
                std::size_t used = 0;
                const float percent = std::stof(value, &used);
                if (used != value.size() || percent < 0.f || percent > 100.f) throw std::invalid_argument(value);
                config.online_speed_percent = percent;
                // every config.ini written before 2026-12-05 names the old default (TU3's 62 Hz): it reads as today's (61.5 Hz)
                if (std::abs(percent - static_cast<float>(legacy_online_speed_percent)) < 0.001f) {
                    config.online_speed_percent = static_cast<float>(default_online_speed_percent);
                    config.online_speed_percent_legacy = true;
                    std::cout << "CONFIG line " << number << ": online_speed_percent 3.33 is the old default: "
                              << default_online_speed_percent << " (61.5 Hz, the Skate 2 port's Online Speed)\n";
                }
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": online_speed_percent needs a number from 0 to 100, got \"" << value << "\"\n";
            }
        } else if (key == "verbose_log") { // ==== verbose log ====
            config.verbose_log = parse_bool(value);
            if (!config.verbose_log) std::cout << "CONFIG line " << number << ": verbose_log needs on or off, got \"" << value << "\"\n";
        } else if (key == "gpu_limit_on") { // ==== gpu limit toggle ==== [dev]
            config.gpu_limit_on = parse_bool(value);
            if (!config.gpu_limit_on) std::cout << "CONFIG line " << number << ": gpu_limit_on needs on or off, got \"" << value << "\"\n";
        } else if (key == "last_run_window") { // ==== QOL: the last run's two seconds ==== [dev], not in the shipped file
            config.last_run_window = parse_bool(value);
            if (!config.last_run_window) std::cout << "CONFIG line " << number << ": last_run_window needs on or off, got \"" << value << "\"\n";
        } else if (key == "startup_sequence") { // ==== startup sequence ==== [dev]
            config.startup_sequence = parse_bool(value);
            if (!config.startup_sequence) std::cout << "CONFIG line " << number << ": startup_sequence needs on or off, got \"" << value << "\"\n";
        } else if (key == "debug_camera") {
            config.debug_camera = parse_bool(value);
            if (!config.debug_camera) std::cout << "CONFIG line " << number << ": debug_camera needs on or off, got \"" << value << "\"\n";
        } else if (key == "controller_profile") {
            config.controller_profile = value;
        } else if (key == "pad_trace") {
            config.pad_trace = parse_bool(value);
            if (!config.pad_trace) std::cout << "CONFIG line " << number << ": pad_trace needs on or off, got \"" << value << "\"\n";
        } else if (key == "button_prompts") { // ==== button prompts ==== [controls]
            std::string lower = value;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (lower == "auto" || lower == "xbox" || lower == "playstation") config.button_prompts = lower;
            else std::cout << "CONFIG line " << number << ": button_prompts needs auto, xbox or playstation, got \"" << value << "\"\n";
        } else if (key == "ps3_files") { // ==== button prompts ==== [controls]
            config.ps3_files = value;
        } else if (key == "clean_landings") { // ==== score parity ====
            std::string lower = value;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (lower == "retail") config.clean_landings_retail = true;
            else if (lower == "strict") config.clean_landings_retail = false;
            else std::cout << "CONFIG line " << number << ": clean_landings needs retail or strict, got \"" << value << "\"\n";
        } else if (key == "score_multiplier") { // ==== score parity ====
            config.score_multiplier = parse_bool(value);
            if (!config.score_multiplier) std::cout << "CONFIG line " << number << ": score_multiplier needs on or off, got \"" << value << "\"\n";
        } else if (key == "v10_bounce_pop") {
            config.v10_bounce_pop = parse_bool(value);
            if (!config.v10_bounce_pop) std::cout << "CONFIG line " << number << ": v10_bounce_pop needs on or off, got \"" << value << "\"\n";
        } else if (key == "mods_view") { // ==== mods list ==== the view Game Settings > Mods opens in
            if (value == "icons") config.mods_view_icons = true;
            else if (value == "list") config.mods_view_icons = false;
            else std::cout << "CONFIG line " << number << ": mods_view needs list or icons, got \"" << value << "\"\n";
        } else if (key == "online_physics") { // ==== online physics ====
            config.online_physics = parse_bool(value);
            if (!config.online_physics) std::cout << "CONFIG line " << number << ": online_physics needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_custom_meshes") { // ==== full characters ====
            config.online_custom_meshes = parse_bool(value);
            if (!config.online_custom_meshes) std::cout << "CONFIG line " << number << ": online_custom_meshes needs on or off, got \"" << value << "\"\n";
        } else if (key == "online") { // ==== online ====
            config.online = parse_bool(value);
            if (!config.online) std::cout << "CONFIG line " << number << ": online needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_name") {
            config.online_name = value;
        } else if (key == "online_server") {
            config.online_server = value;
        } else if (key == "online_challenge") {
            config.online_challenge = value;
        } else if (key == "skate2_data") { // ==== online ====
            config.skate2_data = value;
        } else if (key == "safe_mode") { // ==== last position ====
            config.safe_mode = parse_bool(value);
            if (!config.safe_mode) std::cout << "CONFIG line " << number << ": safe_mode needs on or off, got \"" << value << "\"\n";
        } else if (key == "skate1_data") { // ==== skate 1 world ====
            config.skate1_data = value;
        } else if (key == "skate_it_data") { // ==== skate it world ====
            config.skate_it_data = value;
        } else if (key == "cosmetics_sources") { // ==== foreign cosmetics ==== written by Edit Skater's Y filter popup
            config.cosmetics_sources = value;
        } else if (key == "skate_barrier_break") { // ==== barrier break ====
            config.skate_barrier_break = parse_bool(value);
            if (!config.skate_barrier_break) std::cout << "CONFIG line " << number << ": skate_barrier_break needs on or off, got \"" << value << "\"\n";
        } else if (key == "skate_out_of_bounds") { // ==== skate out of bounds ====
            config.skate_out_of_bounds = parse_bool(value);
            if (!config.skate_out_of_bounds) std::cout << "CONFIG line " << number << ": skate_out_of_bounds needs on or off, got \"" << value << "\"\n";
        } else if (key == "no_invisible_walls") { // ==== no invisible walls ====
            config.no_invisible_walls = parse_bool(value);
            if (!config.no_invisible_walls) std::cout << "CONFIG line " << number << ": no_invisible_walls needs on or off, got \"" << value << "\"\n";
        } else if (key == "instant_marker_teleport") { // ==== instant marker teleport ====
            config.instant_marker_teleport = parse_bool(value);
            if (!config.instant_marker_teleport) std::cout << "CONFIG line " << number << ": instant_marker_teleport needs on or off, got \"" << value << "\"\n";
        } else if (key == "no_board_magnetism") { // ==== no board magnetism ====
            config.no_board_magnetism = parse_bool(value);
            if (!config.no_board_magnetism) std::cout << "CONFIG line " << number << ": no_board_magnetism needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_free_roam") { // ==== online free roam ====
            config.online_free_roam = parse_bool(value);
            if (!config.online_free_roam) std::cout << "CONFIG line " << number << ": online_free_roam needs on or off, got \"" << value << "\"\n";
        } else if (key == "spectate_notice") { // ==== online ==== the "Watching <name>" line
            config.spectate_notice = parse_bool(value);
            if (!config.spectate_notice) std::cout << "CONFIG line " << number << ": spectate_notice needs on or off, got \"" << value << "\"\n";
        } else if (key == "online_replay_editor") { // ==== replay editor online ====
            config.online_replay_editor = parse_bool(value);
            if (!config.online_replay_editor) std::cout << "CONFIG line " << number << ": online_replay_editor needs on or off, got \"" << value << "\"\n";
        } else if (key == "road_camera") { // ==== road camera ====
            config.road_camera = parse_bool(value);
            if (!config.road_camera) std::cout << "CONFIG line " << number << ": road_camera needs on or off, got \"" << value << "\"\n";
        } else if (key == "living_world") { // ==== living world ==== re-added 2026-12-22
            config.living_world = parse_bool(value);
            if (!config.living_world) std::cout << "CONFIG line " << number << ": living_world needs on or off, got \"" << value << "\"\n";
        } else if (key == "classic_pedestrians" || key == "classic_traffic" || key == "dlc_challenges_all") { // (older files)
            // read and ignored: the Skate 1 & 2 peds and traffic were removed 2026-12-11, the career story's
            // DLC link (dlc_challenges_all) 2026-12-16 (remove_retired_keys takes them out of the file)
        } else if (key == "discord_status") { // ==== discord ====
            config.discord_status = parse_bool(value);
            if (!config.discord_status) std::cout << "CONFIG line " << number << ": discord_status needs on or off, got \"" << value << "\"\n";
        } else if (key == "fov_percent") { // ==== field of view ====
            try {
                std::size_t used = 0;
                const int percent = std::stoi(value, &used);
                if (used != value.size()) throw std::invalid_argument(value);
                config.fov_percent = std::clamp(percent, fov_percent_min, fov_percent_max);
                if (*config.fov_percent != percent) std::cout << "CONFIG line " << number << ": fov_percent " << percent << " is outside 70..130, using " << *config.fov_percent << '\n';
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": fov_percent needs a whole percent from 70 to 130 (100 = the game's view), got \"" << value << "\"\n";
            }
        } else if (key == "resolution") { // ==== resolution ====
            if (const auto size = parse_resolution(value)) config.resolution = std::to_string(size->first) + "x" + std::to_string(size->second);
            else if (value == "native") config.resolution = "native";
            else std::cout << "CONFIG line " << number << ": resolution needs native or WIDTHxHEIGHT (64 to 16384 each), got \"" << value << "\"\n";
        } else if (key == "resolution_scale") { // ==== resolution ====
            try {
                std::size_t used = 0;
                std::string digits = value;
                if (!digits.empty() && digits.back() == '%') digits.pop_back();
                const int percent = std::stoi(digits, &used);
                if (used != digits.size()) throw std::invalid_argument(value);
                config.resolution_scale = std::clamp(percent, resolution_scale_min, resolution_scale_max);
                if (*config.resolution_scale != percent)
                    std::cout << "CONFIG line " << number << ": resolution_scale " << percent << " is outside 50..200, using " << *config.resolution_scale << '\n';
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": resolution_scale needs a whole percent from 50 to 200, got \"" << value << "\"\n";
            }
        } else if (key == "exposure_ev") { // ==== exposure ====
            try {
                std::size_t used = 0;
                const float ev = std::stof(value, &used);
                if (used != value.size() || !std::isfinite(ev)) throw std::invalid_argument(value);
                config.exposure_ev = std::clamp(ev, exposure_ev_min, exposure_ev_max);
                if (*config.exposure_ev != ev) std::cout << "CONFIG line " << number << ": exposure_ev " << ev << " is outside -3..3, using " << *config.exposure_ev << '\n';
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": exposure_ev needs a number of stops from -3 to 3 (0 = the game's picture), got \"" << value << "\"\n";
            }
        } else if (key == "msaa") { // ==== anti-aliasing ====
            std::string lower = value;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            // "0" too: a tester's hand-edited config.ini said msaa = 0 for off (2026-12-03)
            if (lower == "off" || lower == "none" || lower == "no" || lower == "0") config.msaa = 1;
            else {
                try {
                    std::size_t used = 0;
                    const int samples = std::stoi(lower, &used);
                    if (used != lower.size() || samples < 1 || samples > 16 || (samples & (samples - 1)) != 0) throw std::invalid_argument(value);
                    config.msaa = samples;
                } catch (const std::exception&) {
                    std::cout << "CONFIG line " << number << ": msaa needs off, 2, 4, 8 or 16, got \"" << value << "\"\n";
                }
            }
        } else if (key == "speed_wobble_strength" || key == "speed_wobble_start" || key == "speed_camera_shake") { // ==== speed wobble ==== [dev]
            const bool start = key == "speed_wobble_start";
            const float low = start ? speed_wobble_start_min : 0.f;
            const float high = start ? speed_wobble_start_max : key == "speed_wobble_strength" ? speed_wobble_strength_max : speed_camera_shake_max;
            try {
                std::size_t used = 0;
                const float number_value = std::stof(value, &used);
                if (used != value.size() || !std::isfinite(number_value)) throw std::invalid_argument(value);
                const float clamped = std::clamp(number_value, low, high);
                if (clamped != number_value) std::cout << "CONFIG line " << number << ": " << key << ' ' << number_value << " is outside " << low << ".." << high << ", using " << clamped << '\n';
                (start ? config.speed_wobble_start : key == "speed_wobble_strength" ? config.speed_wobble_strength : config.speed_camera_shake) = clamped;
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": " << key << " needs a number from " << low << " to " << high << ", got \"" << value << "\"\n";
            }
        } else if (key == "input_delay_ms") { // ==== input delay ==== [dev]
            try {
                std::size_t used = 0;
                const float ms = std::stof(value, &used);
                if (used != value.size() || !std::isfinite(ms)) throw std::invalid_argument(value);
                config.input_delay_ms = std::clamp(ms, 0.f, input_delay_ms_max);
                if (*config.input_delay_ms != ms) std::cout << "CONFIG line " << number << ": input_delay_ms " << ms << " is outside 0..500, using " << *config.input_delay_ms << '\n';
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": input_delay_ms needs a number of milliseconds from 0 to 500, got \"" << value << "\"\n";
            }
        } else if (key == "pad_poll_hz") { // ==== pad poll rate ==== [dev]
            try {
                std::size_t used = 0;
                const float hz = std::stof(value, &used);
                if (used != value.size() || !std::isfinite(hz)) throw std::invalid_argument(value);
                config.pad_poll_hz = static_cast<int>(std::lround(std::clamp(hz, 0.f, static_cast<float>(pad_poll_hz_max))));
                if (static_cast<float>(*config.pad_poll_hz) != hz) std::cout << "CONFIG line " << number << ": pad_poll_hz " << hz << " is not a whole number from 0 to 1000, using " << *config.pad_poll_hz << '\n';
            } catch (const std::exception&) {
                std::cout << "CONFIG line " << number << ": pad_poll_hz needs a number of reads a second from 0 to 1000 (60 = once per game tick, 0 = every frame), got \"" << value << "\"\n";
            }
        } else if (key == "blender") { // ==== custom maps ==== [maps]
            config.blender = value;
        } else if (key == "skaterxl_maps") { // ==== Skater XL maps ==== [maps]
            config.skaterxl_maps = value;
        } else if (std::find(mod_keys.begin(), mod_keys.end(), std::string_view(key)) != mod_keys.end()) { // ==== mods ==== [mods]
            if (const auto on = parse_bool(value)) config.mods.emplace_back(key, *on);
            else std::cout << "CONFIG line " << number << ": " << key << " needs on or off, got \"" << value << "\"\n";
        } else {
            std::cout << "CONFIG line " << number << ": unknown setting \"" << key << "\"\n";
        }
    }
    for (const auto& [key, on] : config.mods) std::cout << "CONFIG mod " << key << ' ' << (on ? "on" : "off") << '\n';
    std::cout << "CONFIG " << path.string() << ": max_fps " << (config.max_fps ? std::to_string(static_cast<int>(*config.max_fps)) : "(unset)")
              << ", vsync " << (config.vsync ? (*config.vsync ? "on" : "off") : "(unset: on)")
              << ", background_fps " << (config.background_fps ? std::to_string(static_cast<int>(*config.background_fps)) : "(unset: 30)")
              << ", gpu_limit " << (config.gpu_limit ? std::to_string(static_cast<int>(*config.gpu_limit)) + "%" : "(unset: 100%)")
              << ", online_speed " << (config.online_speed ? (*config.online_speed ? "on" : "off") : "(unset)")
              << ", world_dmos " << (config.world_dmos ? (*config.world_dmos ? "on" : "off") : "(unset: on)")
              << ", online_speed_percent " << (config.online_speed_percent ? std::to_string(*config.online_speed_percent) : "(unset)")
              << ", debug_camera " << (config.debug_camera ? (*config.debug_camera ? "on" : "off") : "(unset)")
              << ", controller_profile " << (config.controller_profile && !config.controller_profile->empty() ? *config.controller_profile : "(unset)")
              << ", pad_trace " << (config.pad_trace ? (*config.pad_trace ? "on" : "off") : "(unset)")
              << ", button_prompts " << (config.button_prompts ? *config.button_prompts : "(unset: auto)")
              << ", ps3_files " << (config.ps3_files && !config.ps3_files->empty() ? *config.ps3_files : "(unset)")
              << ", v10_bounce_pop " << (config.v10_bounce_pop ? (*config.v10_bounce_pop ? "on" : "off") : "(unset)")
              << ", clean_landings " << (config.clean_landings_retail ? (*config.clean_landings_retail ? "retail" : "strict") : "(unset: retail)")
              << ", score_multiplier " << (config.score_multiplier ? (*config.score_multiplier ? "on" : "off") : "(unset: on)")
              << ", exposure_ev " << (config.exposure_ev ? std::to_string(*config.exposure_ev) : "(unset)")
              << ", msaa " << (config.msaa ? format_msaa(*config.msaa) : "(unset: " + format_msaa(default_msaa) + ")")
              << ", speed_wobble_strength " << (config.speed_wobble_strength ? std::to_string(*config.speed_wobble_strength) : "(unset)")
              << ", speed_wobble_start " << (config.speed_wobble_start ? std::to_string(*config.speed_wobble_start) : "(unset)")
              << ", speed_camera_shake " << (config.speed_camera_shake ? std::to_string(*config.speed_camera_shake) : "(unset)")
              << ", living_world " << (config.living_world ? (*config.living_world ? "on" : "off") : "(unset: off)")
              << ", discord_status " << (config.discord_status ? (*config.discord_status ? "on" : "off") : "(unset: on)")
              << ", input_delay_ms " << (config.input_delay_ms ? std::to_string(*config.input_delay_ms) : "(unset: 0)")
              << ", online " << (config.online ? (*config.online ? "on" : "off") : "(unset: off)")
              << ", online_name " << (config.online_name && !config.online_name->empty() ? *config.online_name : "(unset)")
              << ", online_server " << (config.online_server && !config.online_server->empty() ? *config.online_server : "(unset: the build's)")
              << ", online_challenge " << (config.online_challenge && !config.online_challenge->empty() ? *config.online_challenge : "(unset: free skate)")
              << ", pad_poll_hz " << (config.pad_poll_hz ? std::to_string(*config.pad_poll_hz) : "(unset: 60)")
              << ", startup_sequence " << (config.startup_sequence ? (*config.startup_sequence ? "on" : "off") : "(unset)")
              << ", last_run_window " << (config.last_run_window ? (*config.last_run_window ? "on" : "off") : "(unset: on)") << '\n';
    return config;
}

// ==== exposure ==== "+0.25", "0", "-1.5": the shortest of %.2f without trailing zeros, signed when not 0.
inline std::string format_exposure_ev(float ev) {
    if (std::fabs(ev) < 0.005f) return "0";
    char text[32];
    std::snprintf(text, sizeof text, "%+.2f", static_cast<double>(ev));
    std::string s = text;
    while (s.back() == '0') s.pop_back();
    if (s.back() == '.') s.pop_back();
    return s;
}

// Updates a top-level setting, preserving other lines, inline comments and line endings.
// A new key goes before the first section and its comments. The new file replaces the old one after writing.
// False (and a CONFIG line) on failure.
inline bool save_setting(const std::filesystem::path& path, std::string_view key, std::string_view value,
                         std::string_view description) {
    std::vector<std::string> lines;
    {
        skate3::io::ifstream in(path, std::ios::binary);
        if (!in) {
            std::cout << "CONFIG " << path.string() << ": not readable, " << key << " not saved\n";
            return false;
        }
        std::string line;
        while (std::getline(in, line)) lines.push_back(line); // a CRLF file keeps its '\r' on each line
        if (!in.eof()) {
            std::cout << "CONFIG " << path.string() << ": read error, " << key << " not saved\n";
            return false;
        }
    }
    const bool crlf = !lines.empty() && !lines.front().empty() && lines.front().back() == '\r';
    const std::string eol = crlf ? "\r" : "";
    const std::string assignment = std::string(key) + " = " + std::string(value);
    bool found = false;
    std::size_t first_section = lines.size();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string& line = lines[i];
        const auto comment = line.find_first_of("#;");
        const std::string active = trim(line.substr(0, comment));
        if (active.empty()) continue;
        if (active.front() == '[') {
            first_section = std::min(first_section, i);
            continue;
        }
        const auto equals = active.find('=');
        if (trim(active.substr(0, equals)) != key) continue;
        std::string rebuilt = assignment;
        if (comment != std::string::npos) {
            std::string tail = line.substr(comment);
            if (!tail.empty() && tail.back() == '\r') tail.pop_back();
            rebuilt += "  " + tail;
        }
        line = rebuilt + eol;
        found = true;
    }
    if (!found) {
        // Above the comment block that introduces the first section (the playtest's "# Controllers..." over [controls]).
        while (first_section > 0 && first_section < lines.size()) {
            const std::string above = trim(lines[first_section - 1]);
            if (above.empty() || (above.front() != '#' && above.front() != ';')) break;
            --first_section;
        }
        const std::vector<std::string> added{
            "# " + std::string(description) + eol, assignment + eol, eol};
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(first_section), added.begin(), added.end());
    }
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        for (const auto& line : lines) out << line << '\n';
        if (!out) {
            std::cout << "CONFIG " << temp.string() << ": not writable, " << key << " not saved\n";
            return false;
        }
    }
    std::error_code error;
    skate3::io::rename(temp, path, error);
    if (error) {
        skate3::io::remove(temp, error);
        std::cout << "CONFIG " << path.string() << ": could not replace the file, " << key << " not saved\n";
        return false;
    }
    std::cout << "CONFIG " << path.string() << ": " << assignment << " saved\n";
    return true;
}

// ==== mods list ==== (user, 2026-12-08: "remove reg board catch all together", "remove skater trail no one uses it") the [mods] switches
// of mods the game no longer has, with the comment lines right above each, taken out of a player's config.ini (the launcher lists every
// key it finds, so a switch left there would do nothing). The same for the settings before the first heading the game no longer has:
// the living world and the Skate 1 & 2 peds and traffic (user, 2026-12-11: "people don't want it even as a option", "remove skate 3s
// living world too"). The file is not written when it has none.
inline constexpr std::array<std::string_view, 2> retired_mod_keys{"regular_board_catch", "skater_trail"};
inline constexpr std::array<std::string_view, 3> retired_top_keys{"classic_pedestrians", "classic_traffic", "dlc_challenges_all"};
inline bool remove_retired_keys(const std::filesystem::path& path) {
    std::vector<std::string> lines;
    {
        skate3::io::ifstream in(path, std::ios::binary);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) lines.push_back(line); // a CRLF file keeps its '\r' on each line
        if (!in.eof()) return false;
    }
    const auto lower = [](std::string s) {
        for (auto& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    };
    std::vector<std::string> kept;
    std::string removed;
    bool in_mods = false, in_top = true;
    const auto retired = [](const auto& list, const std::string& key) { return std::find(list.begin(), list.end(), std::string_view(key)) != list.end(); };
    for (const auto& line : lines) {
        const std::string active = trim(line.substr(0, line.find_first_of("#;")));
        if (!active.empty() && active.front() == '[') { in_mods = lower(active) == "[mods]"; in_top = false; }
        else if ((in_mods || in_top) && !active.empty()) {
            const auto equals = active.find('=');
            const std::string key = lower(trim(active.substr(0, equals)));
            if (equals != std::string::npos && (in_mods ? retired(retired_mod_keys, key) : retired(retired_top_keys, key))) {
                while (!kept.empty()) { // its own comment lines, right above it
                    const std::string above = trim(kept.back());
                    if (above.empty() || (above.front() != '#' && above.front() != ';')) break;
                    kept.pop_back();
                }
                removed += (removed.empty() ? "" : ", ") + key;
                continue;
            }
        }
        kept.push_back(line);
    }
    if (removed.empty()) return false;
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        for (const auto& line : kept) out << line << '\n';
        if (!out) {
            std::cout << "CONFIG " << temp.string() << ": not writable, the retired keys stay\n";
            return false;
        }
    }
    std::error_code error;
    skate3::io::rename(temp, path, error);
    if (error) {
        skate3::io::remove(temp, error);
        std::cout << "CONFIG " << path.string() << ": could not replace the file, the retired keys stay\n";
        return false;
    }
    std::cout << "CONFIG " << path.string() << ": removed " << removed << " (settings the game no longer has)\n";
    return true;
}

// ==== online speed ==== the template's own lines for a key: its assignment ("online_speed_percent = 2.5") and the comment lines
// right above it (no line ends), as default_text has them.
struct TemplateKey { std::string assignment; std::vector<std::string> comment; };
inline TemplateKey template_key(std::string_view key) {
    std::vector<std::string> lines;
    for (std::size_t at = 0; at < std::string_view(default_text).size();) {
        const std::string_view text(default_text);
        const auto end = text.find('\n', at);
        lines.emplace_back(text.substr(at, end == std::string_view::npos ? std::string_view::npos : end - at));
        at = end == std::string_view::npos ? text.size() : end + 1;
    }
    TemplateKey found;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const auto equals = lines[i].find('=');
        if (lines[i].empty() || lines[i].front() == '#' || equals == std::string::npos || trim(lines[i].substr(0, equals)) != key) continue;
        found.assignment = lines[i];
        std::size_t first = i;
        while (first > 0 && !lines[first - 1].empty() && lines[first - 1].front() == '#') --first;
        found.comment.assign(lines.begin() + static_cast<std::ptrdiff_t>(first), lines.begin() + static_cast<std::ptrdiff_t>(i));
        break;
    }
    return found;
}

// ==== online speed ==== (user, 2026-12-05: "does this add the new 2.5% online speed to the config cause ovs alot of people are just
// gonna switch the exe", then "Yes, do it") Every config.ini written before 2026-12-05 has online_speed_percent = 3.33, the old
// default, under a comment calling it the real game online, and "the game runs 3.3% faster" over online_speed. load() reads the
// 3.33 as 2.5 already; this rewrites the file as today's template has those lines, so the launcher (which shows the file and its
// comments) says what the game plays: the value becomes the template's 2.5 (an inline comment stays), and the comment over each of
// the two keys becomes the template's when it is the old template's own (one the player wrote is kept). Only a file whose
// online_speed_percent is 3.33 is touched; every other line is kept, CRLF or LF as the file has it. True when the file changed.
inline bool upgrade_legacy_online_speed(const std::filesystem::path& path) {
    std::vector<std::string> lines;
    {
        skate3::io::ifstream in(path, std::ios::binary);
        if (!in) return false;
        std::string line;
        while (std::getline(in, line)) lines.push_back(line);
        if (!in.eof()) return false;
    }
    const bool crlf = !lines.empty() && !lines.front().empty() && lines.front().back() == '\r';
    const std::string eol = crlf ? "\r" : "";
    const auto key_of = [](const std::string& line) {
        const std::string active = trim(line.substr(0, line.find_first_of("#;")));
        const auto equals = active.find('=');
        return equals == std::string::npos ? std::string() : trim(active.substr(0, equals));
    };
    // the comment lines right above line i (a run of '#' lines)
    const auto comment_above = [&](std::size_t i) {
        std::size_t first = i;
        while (first > 0) {
            const std::string above = trim(lines[first - 1]);
            if (above.empty() || above.front() != '#') break;
            --first;
        }
        return first;
    };
    const auto comment_text = [&](std::size_t first, std::size_t end) {
        std::string text;
        for (std::size_t j = first; j < end; ++j) text += lines[j] + '\n';
        return text;
    };
    struct Edit { std::size_t first, end; std::vector<std::string> with; };
    std::vector<Edit> edits;
    bool legacy = false;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const std::string key = key_of(lines[i]);
        if (key == "online_speed_percent") {
            const std::string active = trim(lines[i].substr(0, lines[i].find_first_of("#;")));
            const std::string value = trim(active.substr(active.find('=') + 1));
            try {
                std::size_t used = 0;
                const float percent = std::stof(value, &used);
                if (used != value.size() || std::abs(percent - static_cast<float>(legacy_online_speed_percent)) >= 0.001f) continue;
            } catch (const std::exception&) { continue; }
            legacy = true;
            const auto t = template_key(key);
            std::string rebuilt = t.assignment;
            if (const auto comment = lines[i].find_first_of("#;"); comment != std::string::npos) {
                std::string tail = lines[i].substr(comment);
                if (!tail.empty() && tail.back() == '\r') tail.pop_back();
                rebuilt += "  " + tail;
            }
            const std::size_t first = comment_above(i);
            const bool old_comment = comment_text(first, i).find("3.33 = the real game online (its timer runs at 62 Hz") != std::string::npos;
            std::vector<std::string> with = old_comment ? t.comment : std::vector<std::string>(lines.begin() + static_cast<std::ptrdiff_t>(first), lines.begin() + static_cast<std::ptrdiff_t>(i));
            if (old_comment) for (auto& l : with) l += eol;
            with.push_back(rebuilt + eol);
            edits.push_back({first, i + 1, std::move(with)});
        } else if (key == "online_speed") {
            const std::size_t first = comment_above(i);
            if (comment_text(first, i).find("the game runs 3.3% faster") == std::string::npos) continue;
            std::vector<std::string> with = template_key(key).comment;
            for (auto& l : with) l += eol;
            edits.push_back({first, i, std::move(with)});
        }
    }
    if (!legacy) return false;
    std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b) { return a.first > b.first; });
    for (const auto& e : edits) {
        lines.erase(lines.begin() + static_cast<std::ptrdiff_t>(e.first), lines.begin() + static_cast<std::ptrdiff_t>(e.end));
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(e.first), e.with.begin(), e.with.end());
    }
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        for (const auto& line : lines) out << line << '\n';
        if (!out) {
            std::cout << "CONFIG " << temp.string() << ": not writable, online_speed_percent not upgraded\n";
            return false;
        }
    }
    std::error_code error;
    skate3::io::rename(temp, path, error);
    if (error) {
        skate3::io::remove(temp, error);
        std::cout << "CONFIG " << path.string() << ": could not replace the file, online_speed_percent not upgraded\n";
        return false;
    }
    std::cout << "CONFIG " << path.string() << ": online_speed_percent 3.33 (the old default) rewritten as "
              << trim(template_key("online_speed_percent").assignment.substr(template_key("online_speed_percent").assignment.find('=') + 1))
              << ", with today's online speed comments\n";
    return true;
}

inline bool save_exposure_ev(const std::filesystem::path& path, float ev) {
    return save_setting(path, "exposure_ev", format_exposure_ev(ev),
        "Brightness (exposure) in stops, -3 to 3: 0 = the game's own picture. The Up and Down arrow keys change it in play.");
}

// ==== field of view ==== the vertical FOV (radians) the gameplay camera shows for the rig's own and a percent: the lens's view height
// (tan of half the angle) scaled, so 130 % is a 1.3x as tall view at any lens, kept under 170 degrees.
inline float scaled_fov(float fov_radians, int percent) {
    if (percent == 100) return fov_radians;
    const float s = static_cast<float>(std::clamp(percent, fov_percent_min, fov_percent_max)) / 100.f;
    return std::min(2.f * std::atan(std::tan(fov_radians * 0.5f) * s), 2.96f);
}
inline bool save_fov_percent(const std::filesystem::path& path, int percent) {
    return save_setting(path, "fov_percent", std::to_string(std::clamp(percent, fov_percent_min, fov_percent_max)), fov_percent_description);
}

// ==== mods ==== Writes `<key> = on|off` for one of the [mods] keys into the config file, as save_exposure_ev does for its key:
// every active line of the key gets the new value (an inline comment stays) and every other line is kept. A file without the key
// gets it under its `[mods]` heading, or, with no such heading, a new `[mods]` block at the end. Written to <file>.tmp, then
// renamed over the file. False (and a CONFIG line) on failure.
inline bool save_mod(const std::filesystem::path& path, std::string_view key, bool on) {
    std::vector<std::string> lines;
    {
        skate3::io::ifstream in(path, std::ios::binary);
        if (!in) {
            std::cout << "CONFIG " << path.string() << ": not readable, " << key << " not saved\n";
            return false;
        }
        std::string line;
        while (std::getline(in, line)) lines.push_back(line); // a CRLF file keeps its '\r' on each line
        if (!in.eof()) {
            std::cout << "CONFIG " << path.string() << ": read error, " << key << " not saved\n";
            return false;
        }
    }
    const bool crlf = !lines.empty() && !lines.front().empty() && lines.front().back() == '\r';
    const std::string eol = crlf ? "\r" : "";
    const std::string text = std::string(key) + " = " + (on ? "on" : "off");
    bool found = false;
    std::size_t heading = lines.size();
    for (std::size_t i = 0; i < lines.size(); ++i) {
        std::string& line = lines[i];
        const auto comment = line.find_first_of("#;");
        const std::string active = trim(line.substr(0, comment));
        if (active.empty()) continue;
        if (active.front() == '[') {
            std::string name = active;
            std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (name == "[mods]") heading = i;
            continue;
        }
        if (trim(active.substr(0, active.find('='))) != key) continue;
        std::string rebuilt = text;
        if (comment != std::string::npos) {
            std::string tail = line.substr(comment);
            if (!tail.empty() && tail.back() == '\r') tail.pop_back();
            rebuilt += "  " + tail;
        }
        line = rebuilt + eol;
        found = true;
    }
    if (!found) {
        if (heading < lines.size()) lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(heading) + 1, text + eol);
        else {
            if (!lines.empty() && !trim(lines.back()).empty()) lines.push_back(eol);
            lines.push_back("# Mods (on / off): the Community Edition mods built into the game. Game Settings > Mods switches them in play." + eol);
            lines.push_back("[mods]" + eol);
            lines.push_back(text + eol);
        }
    }
    std::filesystem::path temp = path;
    temp += ".tmp";
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        for (const auto& line : lines) out << line << '\n';
        if (!out) {
            std::cout << "CONFIG " << temp.string() << ": not writable, " << key << " not saved\n";
            return false;
        }
    }
    std::error_code error;
    skate3::io::rename(temp, path, error);
    if (error) {
        skate3::io::remove(temp, error);
        std::cout << "CONFIG " << path.string() << ": could not replace the file, " << key << " not saved\n";
        return false;
    }
    std::cout << "CONFIG " << path.string() << ": " << text << " saved\n";
    return true;
}

} // namespace playtest_config
