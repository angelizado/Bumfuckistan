// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// HOST (Community Edition): a settings page the host draws as a grid on the user's own card art (assets/art/other_panel, the
// widened Mods card: PauseMenuHost::render_settings_grid). Game Settings > Mods > Other (OptionsScreen::grid) and the Party Play
// setup (party_play_setup.hpp) hand it what to draw; the screens run their own cursors.
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace skate3::assets {

// plain: an entry or label with no value; arrows: a setting that steps through values with left / right (the game's chevrons
// round the highlighted value); disabled: drawn dim, the cursor passes it. column / line: the cell's place (-1: the cells run down
// the first column, then down the next, as many to a column as the longest needs).
struct SettingsGridCell {
    std::string title, value;
    bool selected = false, plain = false, arrows = false, disabled = false;
    bool marked = false; // the game's chevrons round the title, whatever its look (Select Random's Custom Selection: its cursor, as its lit cells are the ones on)
    int column = -1, line = -1;
};
struct SettingsGrid {
    std::string title;
    int columns = 2;
    std::vector<SettingsGridCell> cells;
    // The buttons at the bottom right (the game's own button pictures): letter ("A", "B", "X", "Y") and label. Empty: A Change, B Back.
    std::vector<std::pair<std::string, std::string>> hints;
    // A search bar across the top of the body, showing these words (empty: the placeholder "Search"); unset: none.
    std::optional<std::string> search;
    float line_height = 0.f; // a line's height in UI units (0: the card's own, a title with a value under it)
};

// ==== mods list ==== Game Settings > Mods as the host draws it (OptionsScreen::mod_list, PauseMenuHost::render_mod_list): the entries
// as wide cards (icon, name, description) or as a grid of icons. disabled: drawn dim, the cursor passes it (Weather without the
// Graphics Overhaul); off: the icon dimmed (the launcher dims a mod that is off).
struct ModListEntry {
    std::string name, description, status, icon_file;
    bool game_mod = true, disabled = false, off = false;
    std::string icon_key() const { return icon_file.empty() ? std::string(game_mod ? "tile:" : "tile-installed:") + name : "file:" + icon_file; }
};
struct ModListView {
    std::string title;
    bool icons = false; // the icon grid, else the list
    int selected = 0;
    std::vector<ModListEntry> entries;
};

} // namespace skate3::assets
