// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// The Community Edition mods (docs/MODDING.md; research/modding/MOD_SYSTEM.md the design). They are part of the game's code
// (modding/src/builtin_mods.cpp): HUD Colours, Graphics Overhaul and Custom Logos. ModManager runs the ones that are switched on,
// keeps each one's saved settings (local/mod-data/<id>/storage.txt) and adds Game Settings > Mods (Enabled per mod, then the mod's
// own rows). A mod is switched on or off
//  - by the launcher: config.ini `[mods]` (graphics_overhaul / hud_colours / custom_logos = on / off) or `--mod <id>=on|off`,
//  - in the game: Game Settings > Mods > <mod> > Enabled (saved in local/mods.txt, and written back to the launcher's config.ini).
// Everything runs on the main thread: construct it once the front end exists, call frame() once a frame and file_drop() for each
// file dropped on the window.
#include "skate3/assets/host_settings.hpp"
#include "skate3/modding/christmas.hpp"
#include <array>
#include <bitset>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace skate3::modding {

struct ModInfo {
    std::string id, name, version, author, description;
    // ==== mods list ==== the short line under the name in Game Settings > Mods (its config.ini [mods] comment, as the launcher's card)
    std::string summary;
    // ==== mods list ==== a mod from an installed pack (a plugin mod): its card is an installed mod's (the launcher's grey initials tile),
    // with the pack's own picture when icon_file (UTF-8 path, its thumb.png) names one
    bool from_pack = false;
    std::string icon_file;
    std::string config_key; // its on / off key in the launcher's config.ini ("graphics_overhaul")
    bool enabled = true;    // the player's choice
    bool default_on = true; // on until switched off; false: off until switched on (Media Controls, the Realistic Mod)
    bool loaded = false;    // running now
};
// The mods this build has, in menu order (not running: for the launcher's settings and --mod).
std::vector<ModInfo> builtin_mods();
// The id of the mod called `name` ("graphics-overhaul", "graphics_overhaul", any case), if there is one.
std::optional<std::string> mod_id(const std::string& name);

// What the game itself provides to the mods (main.cpp fills it; a missing function means "not available").
struct ModPaintPick {
    std::string texture;
    std::array<float,2> uv;
    bool clamp_uv{};
};

// ==== challenge maker ==== one challenge of the in-game Challenge Maker (Custom Challenges mod; the game's side:
// tools/deck_viewer/challenge_maker.hpp), as its pack file says it (docs/MODDING.md "Challenge packs").
struct ModChallenge {
    std::string id;              // the file's id ("my_rail_spot"); empty: a new one (the save gives it one)
    std::string title, world;    // world: the district / world stream the start is in
    std::string type = "1up";    // "1up", "session_spot", "manual_spot", "spot_battle" (a revert map), "skate" or "hall_of_meat"
    std::optional<std::array<float, 4>> start, spot; // x, y, z, heading in degrees (spot nullopt: the start)
    std::array<std::optional<std::array<float, 4>>, 4> waits; // each waiting player's spot by seat (none placed: the start)
    std::array<float, 3> area_half{8.f, 6.f, 8.f};         // the spot's half sizes in metres
    bool anywhere = false;       // the spot is everywhere (as Smokey's sessions)
    double time_limit = 0.0;     // seconds a turn, 0: the retail game's own
};

struct ModHost {
    std::function<bool()> cas_open;                                    // Edit Skater is open
    std::function<bool(const std::filesystem::path&)> cas_import_logo; // adds a graphic to Custom Logos
    // The rendered camera's position and forward direction (x, y, z, fx, fy, fz); nullopt without a world.
    std::function<std::optional<std::array<float, 6>>()> camera_view;
    // The first collision hit along a ray (origin, normalized direction, max distance): point and normal.
    std::function<std::optional<std::array<float, 6>>(std::array<float, 3>, std::array<float, 3>, float)> raycast;
    std::function<void(bool)> hide_replay_show_prompt;
    // Screen right, screen up, and tan(vertical FOV / 2), for editor picking and dragging.
    std::function<std::optional<std::array<float, 7>>()> camera_lens;
    std::function<std::optional<ModPaintPick>(float x, float y, float logical_width)> paint_pick;
    // ==== christmas ==== (docs/MODDING.md "Christmas")
    std::function<std::string()> pack_placements;   // the Christmas pack's mod/placements.txt (empty without one)
    // The decorations of the world the player is in, drawn until the next call (nullptr: none). Cheap to call again with the same
    // pointer: the game rebuilds its geometry only for a new one.
    std::function<void(std::shared_ptr<const christmas::World>)> show_decorations;
    // ==== packs ==== true: the mod `id` needs a pack the game has not got (Weather: the Weather pack, Christmas: the Christmas pack); it is
    // greyed out on Game Settings > Mods and not started until the pack is there (user 2026-12-18: "dont let you use them until youve
    // downloaded the relevant packs")
    std::function<bool(const std::string& id)> pack_missing;
    // ==== custom challenges ==== (docs/MODDING.md "Custom Challenges") the installed challenge packs, one line each ("Smokey's Challenges
    // 1.1.0: 97 challenges"), and the folder they are read from
    std::function<std::vector<std::string>()> challenge_packs;
    // ==== trick packs ==== the trick packs read at launch ("My Tricks 1.0.0"), and how their flicks are done
    std::function<std::vector<std::string>()> trick_packs;
    std::function<std::string()> trick_packs_how;
    std::function<std::string()> challenge_packs_folder;
    // ==== challenge maker ==== the player's own challenges (saved as the "My Challenges" pack in the packs' folder); save returns
    // the saved one's id (empty: not saved); here = the skater's position and heading now; world = the world the skater is in;
    // play = start a Party Play game of a saved one with the Party Play page's picks (players, skaters, Better Party Play's choices; it
    // closes the pause menu and reloads the world); party_running = a Party Play game runs now; leave_test = end it at once, back to free
    // skate at that spot (x, y, z, heading); pack = the saved ones with those ids as "<name>.sce" (its path; empty and why when not);
    // pick_pack = Select Random's Custom Selection card over the menu on the saved ones (id, title): its Pack gives the pack's typed
    // name and the ids chosen
    std::function<std::vector<ModChallenge>()> maker_list;
    std::function<std::string(const ModChallenge&)> maker_save;
    std::function<bool(const std::string&)> maker_delete;
    std::function<std::optional<std::array<float, 4>>()> maker_here;
    std::function<std::string()> maker_world;
    std::function<bool(const std::string&)> maker_play;
    std::function<bool()> party_running;
    std::function<void(std::array<float, 4>)> maker_leave_test;
    std::function<std::string(const std::string& name, const std::vector<std::string>& ids, std::string& why)> maker_pack;
    std::function<void(std::vector<std::pair<std::string, std::string>>, std::function<void(const std::string& name, const std::vector<std::string>& ids)>)> maker_pick_pack;
    std::function<void(const std::string& page)> maker_menu; // opens the pause menu on the mod's page ("maker")
};

// One frame of controller input (XInput layout: wButtons bits, triggers 0..255).
struct ModPad {
    std::uint16_t buttons = 0;
    std::uint8_t left_trigger = 0, right_trigger = 0;
    float look_x = 0.f, look_y = 0.f; // right stick in [-1, 1]
    float move_x = 0.f, move_y = 0.f;
    std::optional<std::array<float, 2>> pointer; // UI coordinates at a logical height of 720
    bool pointer_down = false;
    float view_width = 1280.f;
    // ==== challenge editor ==== the keyboard and mouse while an editor panel is up (not in hidden runs): Windows virtual-key codes held,
    // the mouse buttons as VK_LBUTTON 1, VK_RBUTTON 2, VK_MBUTTON 4; the cursor's move this frame in window pixels; wheel notches
    // (+ = rolled away); the text typed (printable ASCII)
    std::bitset<256> keys;
    float mouse_dx = 0.f, mouse_dy = 0.f, wheel = 0.f;
    std::string typed;
};

// ==== plugins ==== A mod that comes from an installed pack (a plugin mod: docs/MODDING.md "Plugin mods", tools/deck_viewer/plugin_host.hpp),
// not from the game: listed on Game Settings > Mods with the built-in mods (by id) only while the game has it. Its page: Enabled, the
// rows below (each a choice between named values, the pick kept in the mod's storage under its key as a 0-based index), Version, By.
struct PackModSetting {
    std::string key, title;
    std::vector<std::string> values;
    int default_index = 0;
};
struct PackMod {
    ModInfo info; // config_key empty: the launcher's config.ini has no key for it (the pack's own enable is the launcher's switch)
    std::vector<PackModSetting> settings;
    std::function<void(const std::string& key, int index)> changed; // each setting's pick: when the mod starts and on every change
};

class ModManager {
public:
    // data_dir: the player's mod files (mods.txt, mod-data/<id>/), local/ as the profile and caches.
    explicit ModManager(std::filesystem::path data_dir = "local");
    ~ModManager();
    ModManager(const ModManager&) = delete;
    ModManager& operator=(const ModManager&) = delete;

    void set_host(ModHost);
    // The launcher's word for a mod: it replaces the saved choice at load_all. Call before load_all.
    void set_launcher_choice(const std::string& id, bool enabled);
    // Called after the player switches a mod (set_enabled / Game Settings > Mods): main.cpp writes it back to the launcher's config.
    void on_choice(std::function<void(const ModInfo&)>);
    // ==== Game Settings > Mods > Other ==== the game's own settings (frame-rate cap, online speed, anti-aliasing ...): the rows of the
    // page "Other" after the last mod in Game Settings > Mods. The game builds them (main.cpp), over its own variables. Call before
    // load_all; no rows = no page.
    void set_other_rows(std::vector<assets::HostSettingRow> rows);
    // The game's own Control Settings rows (Debug Camera, main.cpp): listed before the running mods' rows, with every mod off too.
    // Call before load_all.
    void set_control_rows(std::vector<assets::HostSettingRow> rows);
    // ==== plugins ==== a mod from an installed pack (above). Call before load_all; a second one with the same id is ignored.
    void add_pack_mod(PackMod);
    // Starts every mod that is switched on and registers Game Settings > Mods.
    void load_all();
    const std::vector<ModInfo>& mods() const;
    // Whether the mod `id` runs now (the game asks this of the mods whose effect it applies itself).
    bool is_running(const std::string& id) const;
    // Switches a mod on (starts it now) or off (stops it now: what it changed goes back to retail) and saves the choice.
    void set_enabled(const std::string& id, bool enabled);
    // Once a frame: the mods' own frame work with this frame's pad.
    void frame(double dt, const ModPad& pad);
    // A file dropped on the window, offered to the running mods (Custom Logos: PNG / JPEG / MP4 in Edit Skater; Graphics Overhaul:
    // .hdr / .exr). False when nothing took it.
    bool file_drop(const std::filesystem::path&);
    // Lines for the game log since the last call (mod output, starts and stops).
    std::vector<std::string> take_log();

    struct Impl;

private:
    std::unique_ptr<Impl> impl_;
};

} // namespace skate3::modding
