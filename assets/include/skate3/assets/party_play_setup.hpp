// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "skate3/assets/challenge_map.hpp" // FeInput
#include "skate3/assets/retail_screen.hpp" // FeScreen
#include "skate3/assets/settings_grid.hpp"

#include <array>
#include <cstddef>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace skate3::assets {

class TextEntryPopup; // pause_submenus.hpp

// ==== Party Play setup ==== (HOST, user 2026-12-04: "i want you to be able to use the online challenge map menu to select the
// challenge and then i want all the settings all in 1 page instead of a bunch of little ones, use the larger ui bg we made for the
// other mods thing")
// TU3's SinglePlayer > Party Play (FE state 31, partyplay/partyplay: a page for the players, one for the skaters, one for the event,
// one for the location; Better Party Play added a difficulty and a 1-Up round page after it) becomes two steps:
//   1. the challenge is picked on the Challenge Map, the Online Challenge Map's screen with Party Play's listings laid out as that
//      map's Versus tab (a row a type, each type's spots under retail's headings; PauseMenuHost::fill_party_map);
//   2. this one page holds every setting, drawn by the host as a grid on the Mods > Other card (render_settings_grid):
//      left:  Challenge (A: back to the map), Players, [Better Party Play: Difficulty, Round (a 1-Up's), Infinite Rounds (a Spot
//             Battle's), Cutscenes, 3-2-1 Countdown, Press A to Start], Start Party Play;
//      right: Player 1..4, each player's skater (left / right; the players past the count dim); with Better Party Play A types that
//             player's name (the mod's Names, kept in its storage as name1..name4).
//   B goes back to the map, in the same type's list on the same row. A on Start starts the party (`start`), as A on TU3's
//   location did.
// The lists are TU3's (load_skaters / load_locations: the host reads them from the game data). The picks (the players, their
// skaters, the challenge, a 1-Up's round) stay for the process: Change Settings at a party's end reopens this page with them.
// Deterministic: nothing here reaches the simulation but the Start it hands over.
class PartyPlaySetupScreen final : public FeScreen {
public:
    // A challenge Party Play can start: its collection, title (a text id, or "#" + the text), world (stream, the Skate 1 world's
    // stem, or "custom:" + a .blend) and start ("x,y,z"); arrival_heading (radians, Skate 1 Spot Battles) unset = the world's own;
    // world_title a custom map's title (its own, as the Locations list names it; empty for the game's worlds). session_spot: a Spot
    // Battle scored cumulatively (CumulativeScoring; a custom box of that kind), listed under Session Spots as retail's Versus does.
    struct Location { std::string challenge, title, world, start; std::optional<float> arrival_heading; std::string world_title; bool session_spot = false; };
    // A marquee skater: recipe ("mike_carroll"; "player" = The Legend, the player's own skater) and its name (a text id or "#...").
    struct Skater { std::string recipe, name_id; };
    std::function<std::vector<Skater>()> load_skaters;
    std::function<std::array<std::vector<Location>, 4>()> load_locations; // by event: Spot Battle, S.K.A.T.E., Hall of Meat, 1-Up
    std::function<std::string(std::string_view id)> text;                 // an id's UTF-8 text ("#..." = the text after '#')
    std::function<void(const std::string& cue)> sound_sink;               // FE sound cues (as RetailScreen::play_sound)
    TextEntryPopup* text_popup = nullptr;                                 // the names' entry (the host draws it over the grid)
    // ==== Better Party Play ==== (the built-in mod): 1 to 4 players (1 to start with), The Legend first in the skaters, and the
    // mod's settings on this page. Its storage (local/mod-data/party-play-plus/storage.txt) is the host's: read on every open,
    // written on each change, with the keys the mod page used ("difficulty", "cutscenes", "name1".."name4").
    bool party_plus = false;
    // countdown: the game's 3-2-1 before a run (off: Better Party Play removes it, as it always did); press_a: the "Press A to
    // begin" ready screen between turns (user 2026-12-05: "have a toggle for turning off the 3 2 1, and also add a toggle thats default
    // on for having the thing of pressing A to start in party play"). Keys "countdown" / "press_a" (b:0|1).
    struct Saved { int difficulty = 0; bool cutscenes = true; std::array<std::string, 4> names; bool countdown = false, press_a = true; };
    std::function<Saved()> load_saved;
    std::function<void(const std::string& key, int value)> save_number;              // "difficulty": 0 Easy, 1 Normal, 2 Hardcore
    std::function<void(const std::string& key, bool value)> save_flag;               // "cutscenes", "countdown", "press_a"
    std::function<void(const std::string& key, const std::string& value)> save_text; // "name1".."name4"; "" clears it
    std::function<int(const std::string& challenge)> round_count;                    // a 1-Up's rounds (0: none to pick)
    static constexpr std::size_t kNameLength = 16;                                   // the mod's Names
    static constexpr std::string_view kNameCharacters =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -_.!";

    // What A on Start hands over (the host travels to the challenge and runs the party).
    struct Start {
        Location location;
        int event = 0, players = 2;
        std::vector<std::string> recipes;               // each player's skater, in player order
        // Better Party Play: -1 / 0 = none (the game's own). round: a 1-Up's round (1..n), or -1 for a Spot Battle with Infinite
        // Rounds (user 2026-12-04: "add infinite rounds ... in party play": no last round; the pause menu's End Challenge ends it)
        int difficulty = -1, round = 0, cutscenes = -1;
    };
    std::function<void(const Start&)> start;
    // ==== challenge editor ==== the Start A on the Start row would make for `at` with the page's picks (players, their skaters, Better
    // Party Play's difficulty and cutscenes; a 1-Up's All Rounds), the page never opened: its defaults
    Start start_at(const Location& at);

    void prepare();                                                     // reads the lists (once)
    const std::array<std::vector<Location>, 4>& locations() { prepare(); return locations_; }
    // ==== challenge maker ==== a challenge saved or deleted since the lists were read: read them again (no-op before the first read)
    void reload_locations();
    bool choose(int event, int index);                                  // the map's pick: true when it is a location
    std::optional<std::pair<int, int>> chosen() const;                  // (event, index) of the picked challenge
    const Location* location() const;
    // The event's name (its row on the Party Play map's Versus tab, ID_MAP_FILTER_CHALLENGETYPES_*).
    static std::string_view event_id(int event);
    SettingsGrid grid() const;                                          // what the host draws
    int players() const { return players_; }
    std::vector<std::string> recipes() const;                           // the players' skaters
    std::string selected_row() const;                                   // tests / logs: "players", "player2", "start" ...
    std::vector<std::string> events;                                    // diagnostics
    static void forget();                                               // tests: drop the picks kept for the process

    void open() override;
    void close() override;
    bool input(FeInput) override; // true: back to the map (B, or A on the Challenge row)
    void update(double seconds) override;
    void render(std::vector<render::UiVertex>&, std::vector<render::UiBatch>&) const override {} // the host draws the grid
    bool is_open() const override { return open_; }

private:
    enum class Row { challenge, players, difficulty, round, endless, cutscenes, countdown, press_a, start, player };
    struct Line { Row row; int player = 0; int column = 0, line = 0; };
    std::vector<Line> lines() const;  // the page's rows in cursor order
    bool enabled(const Line&) const;  // a player past the count is dim and passed over
    void step(const Line&, int direction);
    void play(const char* cue) { if (sound_sink) sound_sink(cue); }
    std::string say(std::string_view id, std::string_view fallback) const;
    std::string skater_name(int player) const;
    std::string player_title(int player) const;
    int min_players() const { return party_plus ? 1 : 2; }
    int rounds() const; // the picked 1-Up's rounds (0: no Round row)
    void remember() const;
    void restore_skaters();

    bool open_ = false, prepared_ = false, restored_ = false; // restored_: the skaters / players set up by an open
    std::vector<std::string> skater_names_, skater_recipes_;
    std::array<std::vector<Location>, 4> locations_;
    int event_ = -1, index_ = -1;
    int players_ = 2;
    std::array<int, 4> skater_{};
    int selection_ = 1;            // into lines()
    Saved saved_;
    std::map<std::string, int> round_picks_; // a 1-Up's round (0 All Rounds), by challenge
    bool endless_ = false;                   // a Spot Battle's Infinite Rounds (Better Party Play)
    std::optional<std::pair<int, std::string>> typed_; // a name typed in the popup (player, text), taken once the popup is gone
};

} // namespace skate3::assets
