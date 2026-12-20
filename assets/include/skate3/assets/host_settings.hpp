// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// HOST (mod system, docs/MODDING.md): Game Settings screens and rows added at run time. OptionsScreen (pause_submenus.cpp) shows each
// `listed` screen as an entry after Video Settings in the Game Settings list (the mod system lists one: Mods), a row with `opens`
// as a retail `option` row that opens that screen (Mods > a mod's own screen), other rows with the retail `selector` / `slider`
// widgets, and each control row after Control Settings' own rows. Changed on the main thread only, and never from inside a row's
// callbacks (the menu is running one): ModManager rebuilds it between frames.
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace skate3::assets {

struct HostSettingRow {
    std::string title;
    // HOST: a title that follows a setting (the Weather mod's Weather Intensity row reads "Wetness" under After Rain): read in place of
    // `title` each time the menu shows the row's values (the value refresh keeps the cursor where it is; the row count stays the same)
    std::function<std::string()> title_now;
    std::string shown_title() const { return title_now ? title_now() : title; }
    bool slider = false;                   // retail `slider` (shown 0..10 as 0..100 %), else `selector`
    std::string opens;                     // "owner/id" of a screen: the row is an `option` that opens it (no value)
    bool label = false;                    // plain text: drawn greyed out (the menu's disabled-item look), cannot be highlighted
    std::function<std::string()> text;     // selector: the shown value
    std::function<int()> number;           // slider: 0..10
    std::function<void(int direction)> change; // left (-1) / right (+1)
    // HOST (Community Edition): an `option` row that acts on A and shows no value ("Render", ...).
    std::function<void()> activate;
    // HOST: A on a selector row steps it like Right does (an On / Off row: A toggles it)
    bool select_toggles = false;
    // HOST: A held on the row for half a second runs this (Lamp Temperature: the lamp colour picker); a tap does what it did
    std::function<void()> held;
    // HOST: a typed value: an `option` row titled "<title>: <text()>" whose A opens the text entry popup over the screen
    // (OptionsScreen::text_popup, the one text-entry framework) with text() in it; the accepted text goes to `typed`.
    // max_length characters of valid_characters (empty: letters, digits and space).
    std::function<void(const std::string&)> typed;
    std::function<std::string()> typed_initial; // the text the popup opens with (unset: text(), which may be a placeholder)
    std::size_t max_length = 48;
    std::string valid_characters;
    // ==== mods list ==== HOST: an entry of a HostSettingsScreen::mod_list screen (Game Settings > Mods) as its card shows it: the icon
    // (the launcher's: the mod's own picture, else a tile of the name's initials), the name, a short description under it, and a word
    // beside the name while the mod is not running ("Off", "Paused", "Needs Graphics Overhaul"). `title` stays the entry's plain text.
    struct Card {
        std::string name;        // the big line (empty: title)
        std::string description; // under it, up to two lines (cut with "...")
        std::string status;      // "" while on
        std::string icon_file;   // a picture (a pack's thumb.png, UTF-8 path); empty or unreadable: the initials tile
        bool game_mod = true;    // the tile's initials orange (the game's own mods, as the launcher draws them), else grey
    };
    Card card;
};
struct HostSettingsScreen {
    std::string owner, id, title;
    bool listed = true; // an entry in the Game Settings list; false = opened only from an `opens` row
    // ==== Game Settings > Mods > Other ==== 2: the host draws the rows in two columns, side by side, with a faint line between them
    // (OptionsScreen::grid; the retail list has one column): the first half of the rows down the left, the rest down the right. It is
    // still one list to the cursor: up / down walk it (the left column, then the right one), left / right change the highlighted
    // setting as in the game's own lists (its chevrons), A steps to its next value, B goes back.
    int columns = 1;
    // ==== mods list ==== (user, 2026-12-08: "make a ui overhaul for the mods list") the host draws the rows as the Mods list on the
    // Other page's card (OptionsScreen::mod_list, PauseMenuHost::render_mod_list): one wide card per entry (its HostSettingRow::card:
    // icon, name, description), or a grid of the icons (Y switches). A opens an entry, as the retail list's `option` row does.
    bool mod_list = false;
    // ==== side bar ==== (user 2026-12-20: "make it so the graphics overhaul shows up as a side bar and hides the overlays so you can
    // see the game when changing it") the host moves the list to the left edge at a smaller size (OptionsScreen::render_list) and
    // leaves the pause blur out while this screen is open (PauseMenuHost): the picture behind shows each change at once.
    bool side_bar = false;
    std::vector<HostSettingRow> rows;
    std::string key() const { return owner + "/" + id; }
};
struct HostSettingsRegistry {
    std::vector<HostSettingsScreen> screens;
    struct ControlRow { std::string owner; HostSettingRow row; };
    std::vector<ControlRow> control_rows;
    std::uint64_t revision = 0; // bumped on every change: an open menu redraws its rows
    // bumped when a row's shown value changed by itself (the Weather mod's Random Weather): an open menu shows the new values and
    // keeps its cursor where it is (a `revision` bump starts the list again)
    std::uint64_t values_revision = 0;
    void remove_owner(const std::string& owner) {
        std::erase_if(screens, [&](const HostSettingsScreen& s) { return s.owner == owner; });
        std::erase_if(control_rows, [&](const ControlRow& r) { return r.owner == owner; });
        ++revision;
    }
    int find(const std::string& key) const {
        for (std::size_t i = 0; i < screens.size(); ++i) if (screens[i].key() == key) return static_cast<int>(i);
        return -1;
    }
};
inline HostSettingsRegistry& host_settings() { static HostSettingsRegistry r; return r; }

} // namespace skate3::assets
