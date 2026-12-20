// SPDX-License-Identifier: GPL-3.0-only
// ==== Party Play setup ==== the one settings page after the Challenge Map pick (party_play_setup.hpp).
#include "skate3/assets/party_play_setup.hpp"

#include "skate3/assets/pause_submenus.hpp" // TextEntryPopup

#include <algorithm>

namespace skate3::assets {

namespace {
// The picks kept for the process: Change Settings at a party's end loads the scene again and reopens this page with them.
struct Remembered {
    bool set = false, picks = false; // picks: the players / skaters / row were set on an open page
    int event = -1, players = 0, selection = 1;
    std::string challenge;
    std::array<std::string, 4> recipes;
    std::map<std::string, int> rounds;
    bool endless = false; // ==== Better Party Play ==== a Spot Battle's Infinite Rounds
};
Remembered& remembered() { static Remembered r; return r; }
// The FE cues the game's lists play (OptionsScreen's grid: next / previous value; the crossbar: A / B; menu_picker: up / down).
constexpr const char* kNext = "FE sound 0x1C45EA28";
constexpr const char* kPrevious = "FE sound 0xB4997B49";
constexpr const char* kUp = "FE_SOUND_CORE_NAV_UP";
constexpr const char* kDown = "FE_SOUND_CORE_NAV_DOWN";
constexpr const char* kA = "FE_SOUND_CORE_A_BUTTON";
constexpr const char* kB = "FE_SOUND_CORE_B_BUTTON";
int wrap(int value, int count) { return count > 0 ? (value % count + count) % count : 0; }
std::string trimmed(std::string s) {
    while (!s.empty() && s.front() == ' ') s.erase(s.begin());
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}
} // namespace

void PartyPlaySetupScreen::forget() { remembered() = {}; }

std::string_view PartyPlaySetupScreen::event_id(int event) {
    static constexpr std::array<std::string_view, 4> ids{"ID_MAP_FILTER_CHALLENGETYPES_SPOTBATTLE", "ID_MAP_FILTER_CHALLENGETYPES_SKATE",
                                                         "ID_MAP_FILTER_CHALLENGETYPES_HOMBATTLE", "ID_MAP_FILTER_CHALLENGETYPES_1UP"};
    return event >= 0 && event < 4 ? ids[static_cast<std::size_t>(event)] : std::string_view();
}

std::string PartyPlaySetupScreen::say(std::string_view id, std::string_view fallback) const {
    if (id.empty()) return std::string(fallback);
    if (id.front() == '#') return std::string(id.substr(1));
    std::string out = text ? text(id) : std::string();
    if (out.empty() || out == id) return std::string(fallback.empty() ? id : fallback);
    return out;
}

void PartyPlaySetupScreen::prepare() {
    if (prepared_) return;
    prepared_ = true;
    if (load_skaters) for (auto& s : load_skaters()) { skater_recipes_.push_back(std::move(s.recipe)); skater_names_.push_back(std::move(s.name_id)); }
    if (load_locations) locations_ = load_locations();
    std::size_t count = 0;
    for (const auto& l : locations_) count += l.size();
    events.push_back("PartyPlaySetup: " + std::to_string(skater_recipes_.size()) + " skaters, " + std::to_string(count) + " challenges");
    // the picks of an earlier page this process (the scene was loaded again)
    const auto& r = remembered();
    if (r.set) {
        if (r.picks) { players_ = r.players; selection_ = r.selection; }
        round_picks_ = r.rounds;
        endless_ = r.endless;
        if (r.event >= 0 && r.event < 4) {
            const auto& list = locations_[static_cast<std::size_t>(r.event)];
            const auto it = std::find_if(list.begin(), list.end(), [&](const Location& l) { return l.challenge == r.challenge; });
            if (it != list.end()) { event_ = r.event; index_ = static_cast<int>(it - list.begin()); }
        }
    }
}

PartyPlaySetupScreen::Start PartyPlaySetupScreen::start_at(const Location& at) {
    prepare();
    if (load_saved) saved_ = load_saved();
    saved_.difficulty = std::clamp(saved_.difficulty, 0, 2);
    restore_skaters(); // (as open: the players and their skaters picked this process)
    Start s;
    s.location = at;
    for (std::size_t e = 0; e < locations_.size(); ++e)
        for (const auto& l : locations_[e]) if (l.challenge == at.challenge) s.event = static_cast<int>(e);
    s.players = players_;
    s.recipes = recipes();
    if (party_plus) {
        s.difficulty = saved_.difficulty;
        s.cutscenes = saved_.cutscenes ? 1 : 0;
    }
    events.push_back("PartyPlaySetup start_at " + at.challenge + " with " + std::to_string(players_) + " players");
    return s;
}

void PartyPlaySetupScreen::reload_locations() {
    if (!prepared_ || !load_locations) return;
    locations_ = load_locations();
    if (event_ >= 0 && event_ < 4 && index_ >= static_cast<int>(locations_[static_cast<std::size_t>(event_)].size())) index_ = -1; // its row went
}

void PartyPlaySetupScreen::restore_skaters() {
    // ==== Better Party Play ==== The Legend (the player's own skater, Free Play's label for it) leads the list while the mod is on
    const bool own_listed = !skater_recipes_.empty() && skater_recipes_.front() == "player";
    if (party_plus && !own_listed) {
        skater_names_.insert(skater_names_.begin(), "#The Legend");
        skater_recipes_.insert(skater_recipes_.begin(), "player");
    } else if (!party_plus && own_listed) {
        skater_names_.erase(skater_names_.begin());
        skater_recipes_.erase(skater_recipes_.begin());
    }
    // each player's skater by recipe (the list may have changed with the mod): unknown ones go back to the first (TU3's OnEnter: 0)
    const auto& r = remembered();
    for (std::size_t p = 0; p < skater_.size(); ++p) {
        skater_[p] = 0;
        if (!r.picks) continue;
        const auto it = std::find(skater_recipes_.begin(), skater_recipes_.end(), r.recipes[p]);
        if (it != skater_recipes_.end()) skater_[p] = static_cast<int>(it - skater_recipes_.begin());
    }
    if (!r.picks) players_ = min_players(); // TU3's OnEnter: 2 players (Better Party Play: 1)
    players_ = std::clamp(players_, min_players(), 4);
}

bool PartyPlaySetupScreen::choose(int event, int index) {
    prepare();
    if (event < 0 || event >= 4 || index < 0 || index >= static_cast<int>(locations_[static_cast<std::size_t>(event)].size())) return false;
    if (event_ != event || index_ != index) events.push_back("PartyPlaySetup: challenge " + locations_[static_cast<std::size_t>(event)][static_cast<std::size_t>(index)].challenge);
    event_ = event;
    index_ = index;
    remember();
    return true;
}
std::optional<std::pair<int, int>> PartyPlaySetupScreen::chosen() const {
    if (!location()) return std::nullopt;
    return std::make_pair(event_, index_);
}
const PartyPlaySetupScreen::Location* PartyPlaySetupScreen::location() const {
    if (event_ < 0 || event_ >= 4) return nullptr;
    const auto& list = locations_[static_cast<std::size_t>(event_)];
    return index_ >= 0 && index_ < static_cast<int>(list.size()) ? &list[static_cast<std::size_t>(index_)] : nullptr;
}
int PartyPlaySetupScreen::rounds() const {
    const auto* at = location();
    return party_plus && at && event_ == 3 && round_count ? std::max(0, round_count(at->challenge)) : 0;
}

void PartyPlaySetupScreen::remember() const {
    auto& r = remembered();
    r.set = true;
    r.event = event_;
    r.challenge = location() ? location()->challenge : std::string();
    r.rounds = round_picks_;
    r.endless = endless_;
    if (!restored_) return; // the page has not been open yet: its picks are not the player's
    r.picks = true;
    r.players = players_;
    r.selection = selection_;
    for (std::size_t p = 0; p < skater_.size(); ++p)
        r.recipes[p] = skater_recipes_.empty() ? std::string() : skater_recipes_[static_cast<std::size_t>(std::clamp(skater_[p], 0, static_cast<int>(skater_recipes_.size()) - 1))];
}

std::vector<PartyPlaySetupScreen::Line> PartyPlaySetupScreen::lines() const {
    std::vector<Line> out;
    int line = 0;
    out.push_back({Row::challenge, 0, 0, line++});
    out.push_back({Row::players, 0, 0, line++});
    if (party_plus) {
        out.push_back({Row::difficulty, 0, 0, line++});
        if (rounds() >= 1) out.push_back({Row::round, 0, 0, line++});
        if (event_ == 0) out.push_back({Row::endless, 0, 0, line++}); // a Spot Battle: Infinite Rounds
        out.push_back({Row::cutscenes, 0, 0, line++});
        out.push_back({Row::countdown, 0, 0, line++});
        out.push_back({Row::press_a, 0, 0, line++});
    }
    out.push_back({Row::start, 0, 0, line++});
    for (int p = 0; p < 4; ++p) out.push_back({Row::player, p, 1, p});
    return out;
}
bool PartyPlaySetupScreen::enabled(const Line& l) const { return l.row != Row::player || l.player < players_; }

std::string PartyPlaySetupScreen::skater_name(int player) const {
    if (skater_names_.empty()) return "-";
    const auto& id = skater_names_[static_cast<std::size_t>(std::clamp(skater_[static_cast<std::size_t>(player)], 0, static_cast<int>(skater_names_.size()) - 1))];
    return say(id, id);
}
std::string PartyPlaySetupScreen::player_title(int player) const {
    if (party_plus && !saved_.names[static_cast<std::size_t>(player)].empty()) return saved_.names[static_cast<std::size_t>(player)];
    // ID_PARTY_PLAYER_PLAYER "Player {0:d}" (PlayersBackEnd::UpdatePlayerName 0x824FF158)
    std::string pattern = text ? text("ID_PARTY_PLAYER_PLAYER") : std::string();
    const std::string number = std::to_string(player + 1);
    if (const auto at = pattern.find("{0"); at != std::string::npos && !pattern.starts_with("ID_")) {
        const auto end = pattern.find('}', at);
        return pattern.replace(at, end == std::string::npos ? pattern.size() - at : end - at + 1, number);
    }
    return "Player " + number;
}

std::vector<std::string> PartyPlaySetupScreen::recipes() const {
    std::vector<std::string> out;
    for (int p = 0; p < players_; ++p)
        out.push_back(skater_recipes_.empty() ? std::string() : skater_recipes_[static_cast<std::size_t>(std::clamp(skater_[static_cast<std::size_t>(p)], 0, static_cast<int>(skater_recipes_.size()) - 1))]);
    return out;
}

std::string PartyPlaySetupScreen::selected_row() const {
    const auto all = lines();
    if (selection_ < 0 || selection_ >= static_cast<int>(all.size())) return {};
    const auto& l = all[static_cast<std::size_t>(selection_)];
    switch (l.row) {
    case Row::challenge: return "challenge";
    case Row::players: return "players";
    case Row::difficulty: return "difficulty";
    case Row::round: return "round";
    case Row::endless: return "endless";
    case Row::cutscenes: return "cutscenes";
    case Row::countdown: return "countdown";
    case Row::press_a: return "press_a";
    case Row::start: return "start";
    case Row::player: return "player" + std::to_string(l.player + 1);
    }
    return {};
}

SettingsGrid PartyPlaySetupScreen::grid() const {
    SettingsGrid out;
    out.title = say("ID_PARTY_PLAY", "Party Play");
    if (out.title.starts_with("ID_")) out.title = "Party Play";
    out.columns = 2;
    const auto all = lines();
    const int selected = std::clamp(selection_, 0, static_cast<int>(all.size()) - 1);
    const auto* at = location();
    for (std::size_t i = 0; i < all.size(); ++i) {
        const auto& l = all[i];
        SettingsGridCell cell;
        cell.column = l.column;
        cell.line = l.line;
        cell.selected = static_cast<int>(i) == selected;
        cell.disabled = !enabled(l);
        switch (l.row) {
        case Row::challenge:
            cell.title = "Challenge";
            cell.value = at ? say(event_id(event_), "") + ": " + say(at->title, at->challenge) : std::string("None");
            break;
        case Row::players: cell.title = "Players"; cell.value = std::to_string(players_); cell.arrows = true; break;
        case Row::difficulty: {
            static constexpr std::array<std::pair<std::string_view, std::string_view>, 3> names{
                {{"ID_GAMESETTINGS_DIFFICULTY_EASY", "Easy"}, {"ID_GAMESETTINGS_DIFFICULTY_NORMAL", "Normal"}, {"ID_GAMESETTINGS_DIFFICULTY_HARDCORE", "Hardcore"}}};
            const auto& [id, fallback] = names[static_cast<std::size_t>(std::clamp(saved_.difficulty, 0, 2))];
            cell.title = "Difficulty"; cell.value = say(id, fallback); cell.arrows = true;
            break;
        }
        case Row::round: {
            const auto it = at ? round_picks_.find(at->challenge) : round_picks_.end();
            const int pick = it == round_picks_.end() ? 0 : std::clamp(it->second, 0, rounds());
            cell.title = "Round";
            if (pick == 0) cell.value = "All Rounds";
            else {
                std::string t = text ? text("ID_PARTY_PLAY_ROUND") : std::string();
                if (const auto brace = t.find("{0"); brace != std::string::npos && !t.starts_with("ID_")) {
                    const auto end = t.find('}', brace);
                    cell.value = t.replace(brace, end == std::string::npos ? t.size() - brace : end - brace + 1, std::to_string(pick));
                } else cell.value = "Round " + std::to_string(pick);
            }
            cell.arrows = true;
            break;
        }
        case Row::endless: cell.title = "Infinite Rounds"; cell.value = endless_ ? "On" : "Off"; cell.arrows = true; break;
        case Row::cutscenes: cell.title = "Cutscenes"; cell.value = saved_.cutscenes ? "On" : "Off"; cell.arrows = true; break;
        case Row::countdown: cell.title = "3-2-1 Countdown"; cell.value = saved_.countdown ? "On" : "Off"; cell.arrows = true; break;
        case Row::press_a: cell.title = "Press A to Start"; cell.value = saved_.press_a ? "On" : "Off"; cell.arrows = true; break;
        case Row::start: cell.title = "Start Party Play"; cell.plain = true; break;
        case Row::player:
            cell.title = player_title(l.player);
            cell.value = cell.disabled ? std::string("Not playing") : skater_name(l.player);
            cell.arrows = !cell.disabled;
            break;
        }
        out.cells.push_back(std::move(cell));
    }
    // the buttons: what A does on the highlighted row, and B back to the map
    const auto& l = all[static_cast<std::size_t>(selected)];
    const char* a = "Change";
    if (l.row == Row::start) a = "Start";
    else if (l.row == Row::player && party_plus) a = "Rename";
    out.hints = {{"A", a}, {"B", "Back"}};
    return out;
}

void PartyPlaySetupScreen::open() {
    prepare();
    if (load_saved) saved_ = load_saved();
    saved_.difficulty = std::clamp(saved_.difficulty, 0, 2);
    restore_skaters();
    restored_ = true;
    const auto all = lines();
    selection_ = std::clamp(selection_, 0, static_cast<int>(all.size()) - 1);
    if (!enabled(all[static_cast<std::size_t>(selection_)])) selection_ = 1; // Players
    typed_.reset();
    open_ = true;
    events.push_back("PartyPlaySetup open" + (location() ? " at " + location()->challenge : std::string()));
}
void PartyPlaySetupScreen::close() {
    if (text_popup && text_popup->is_open()) { text_popup->cancel(); text_popup->close(); }
    if (open_) remember();
    open_ = false;
}

void PartyPlaySetupScreen::step(const Line& l, int direction) {
    switch (l.row) {
    case Row::players: {
        const int next = std::clamp(players_ + direction, min_players(), 4); // no wrap, as TU3's page 0
        if (next == players_) return;
        players_ = next;
        break;
    }
    case Row::difficulty:
        saved_.difficulty = wrap(saved_.difficulty + direction, 3);
        if (save_number) save_number("difficulty", saved_.difficulty);
        break;
    case Row::round: {
        const auto* at = location();
        if (!at) return;
        auto& pick = round_picks_[at->challenge];
        pick = wrap(pick + direction, rounds() + 1); // All Rounds, Round 1 .. n
        break;
    }
    case Row::endless: endless_ = !endless_; break;
    case Row::cutscenes:
        saved_.cutscenes = !saved_.cutscenes;
        if (save_flag) save_flag("cutscenes", saved_.cutscenes);
        break;
    case Row::countdown:
        saved_.countdown = !saved_.countdown;
        if (save_flag) save_flag("countdown", saved_.countdown);
        break;
    case Row::press_a:
        saved_.press_a = !saved_.press_a;
        if (save_flag) save_flag("press_a", saved_.press_a);
        break;
    case Row::player: {
        if (!enabled(l) || skater_recipes_.empty()) return;
        auto& skater = skater_[static_cast<std::size_t>(l.player)];
        skater = wrap(skater + direction, static_cast<int>(skater_recipes_.size()));
        break;
    }
    default: return;
    }
    play(direction > 0 ? kNext : kPrevious);
    remember();
}

bool PartyPlaySetupScreen::input(FeInput in) {
    if (!open_) return false;
    if (text_popup && text_popup->is_open()) { if (text_popup->input(in)) text_popup->close(); return false; } // A accepts, B cancels
    const auto all = lines();
    selection_ = std::clamp(selection_, 0, static_cast<int>(all.size()) - 1);
    const auto& l = all[static_cast<std::size_t>(selection_)];
    const auto move = [&](int direction) { // one list to the cursor: down the left column, then the right; dim rows passed over
        for (int next = selection_ + direction; next >= 0 && next < static_cast<int>(all.size()); next += direction) {
            if (!enabled(all[static_cast<std::size_t>(next)])) continue;
            selection_ = next;
            play(direction < 0 ? kUp : kDown);
            remember();
            return;
        }
    };
    switch (in) {
    case FeInput::up: move(-1); return false;
    case FeInput::down: move(1); return false;
    case FeInput::left: step(l, -1); return false;
    case FeInput::right: step(l, 1); return false;
    case FeInput::option: step(l, -1); return false; // X: the previous value (as the Mods > Other grid)
    case FeInput::back: play(kB); remember(); events.push_back("PartyPlaySetup back to the map"); return true;
    case FeInput::select:
        switch (l.row) {
        case Row::challenge: play(kA); remember(); events.push_back("PartyPlaySetup change the challenge"); return true;
        case Row::start: {
            const auto* at = location();
            if (!at || !start) return false;
            play(kA);
            Start s;
            s.location = *at;
            s.event = event_;
            s.players = players_;
            s.recipes = recipes();
            if (party_plus) {
                s.difficulty = saved_.difficulty;
                const auto it = round_picks_.find(at->challenge);
                s.round = rounds() >= 1 && it != round_picks_.end() ? std::clamp(it->second, 0, rounds()) : 0;
                if (event_ == 0 && endless_) s.round = -1; // a Spot Battle's Infinite Rounds (the round choice's channel: -1)
                s.cutscenes = saved_.cutscenes ? 1 : 0;
            }
            remember();
            events.push_back("PartyPlaySetup start " + at->challenge + " with " + std::to_string(players_) + " players");
            start(s);
            return false;
        }
        case Row::player:
            if (party_plus) { // ==== Better Party Play ==== the player's name (the one text entry framework)
                if (!text_popup) { events.push_back("PartyPlaySetup: no popup/sk8popup movie, the name cannot be typed"); return false; }
                play(kA);
                const int player = l.player;
                text_popup->title_id = "#Player " + std::to_string(player + 1) + " Name";
                text_popup->initial_text = [this, player] { return saved_.names[static_cast<std::size_t>(player)]; };
                text_popup->max_length = kNameLength;
                text_popup->valid_characters = std::string(kNameCharacters);
                text_popup->accepted = [this, player](const std::string& typed) { typed_ = std::make_pair(player, typed); };
                text_popup->open();
                return false;
            }
            step(l, 1);
            return false;
        default: step(l, 1); return false; // A: the next value
        }
    default: return false;
    }
}

void PartyPlaySetupScreen::update(double seconds) {
    if (text_popup && text_popup->is_open()) text_popup->update(seconds);
    if (typed_ && !(text_popup && text_popup->is_open())) { // the popup is gone: the name takes the text (an empty one clears it)
        const auto [player, typed] = *std::exchange(typed_, std::nullopt);
        const std::string name = trimmed(typed).substr(0, kNameLength);
        saved_.names[static_cast<std::size_t>(player)] = name;
        if (save_text) save_text("name" + std::to_string(player + 1), name);
        events.push_back("PartyPlaySetup name" + std::to_string(player + 1) + (name.empty() ? std::string(" cleared") : " = " + name));
    }
}

} // namespace skate3::assets
