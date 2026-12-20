// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== custom challenges ==== (docs/MODDING.md "Custom Challenges", research/modding/CUSTOM_CHALLENGES.md) Challenges a .sce pack brings,
// played in Party Play on the retail game of their kind. User, 2026-12-09: "smokey made a mod where custom session mods were a thing ...
// add them as a optional mod thats packed a sce file, build the logic for custom challenges into the game as i think well make it
// possible for a user to make a custom challenge ingame". A plain .sce mod of type "challenges":
//
//   info.json              "type": "challenges"
//   mod/challenges.json    {"format": 1, "groups": [{"title": ..., "challenges": [{"id", "title", "type", "world", "time_limit",
//                           "start": {"position": [x, y, z], "heading": degrees}, "wait": {...}, "area": ...}]}]}
//
// "type": "1up", "session_spot", "spot_battle" (a plain battle, the comp players' "revert map": a manual ends the line, as Library Exit)
// or "manual_spot" (the "manual map": manuals keep the line going, SetManualAndWalkAsConnector true as Rock Blocks (Manual)).
// "area" (optional) is the spot round the start: [x, y, z] half sizes in metres, or "anywhere" (a line counts wherever it is and
// nothing is out of bounds, as in a 1-Up: Smokey's sessions came from 1-Ups, which have no spot); without it a 16 x 12 x 16 m box.
// "spot" (optional, {"position", "heading"}): the area's centre and facing when it is not round the start (the in-game Challenge Maker).
// "waits" (optional, up to 4 spots): each waiting player's own spot, by seat (the Challenge Editor); "wait" is still written as the first,
// for builds that read only it. Without it every waiting player stands beside "wait".
//
// The launcher copies each enabled pack into gamedata\challenges\<id>; the playtest layout passes that folder as --challenges-dir (a
// checkout's game: `challenges` beside the exe, where the build puts Smokey's Challenges, and local\challenges). The game reads every folder
// there whose info.json says "challenges" (an in-game editor's own challenges can be such a folder too: the format is the one it would
// write). A challenge runs as a custom map's box does (party_play_host.hpp Host::Custom, custom_party_play.hpp): the first placed retail
// game of its type with its start (every round's StartLocationRotation spot) and waiting spot (WaitLocationRotation) over the retail
// ones and its turn time over TimeLimit. Its Party Play row travels to its world (a world record name, a WorldStream or a map stem,
// world_directory.hpp WorldDirectory::find; Skate 2's SanVanelona and DLC streams) at its start.
#include <skate3/assets/skate_it_world.hpp>
#include <skate3/io/long_path.hpp>
#include <skate3/replay/studio/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <optional>
#include <set>
#include <skate3/assets/park.hpp>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer::challenge_packs {
namespace json = skate3::replay::studio::json;

inline constexpr std::string_view kPrefix = "cc_"; // a pack challenge's game id: "cc_" + its id in the file

struct Spot {
    std::array<float, 3> position{};
    float heading = 0.f; // degrees: atan2(forward.x, forward.z), 0 = facing +z
};
struct Challenge {
    std::string id;           // the game's id (kPrefix + the file's id)
    std::string title, world; // title as shown; world: a world record name / WorldStream / map stem (DIST_University, SanVanelona ...)
    std::string group;        // "<pack name>: <group title>": the header the Party Play map lists it under
    int type = 32;            // TU3 eChallengeTypes: 1-Up 32, Spot Battle and Session Spot 53, S.K.A.T.E. 4, Hall of Meat 33
    bool session = false;     // "session_spot": a Session Spot (type 53 with CumulativeScoring: every line of the turn adds up)
    bool manual = false;      // "manual_spot": a Spot Battle whose manuals keep the line going (SetManualAndWalkAsConnector true)
    std::optional<double> time_limit; // seconds a turn (nullopt: the retail record's TimeLimit)
    Spot start, wait;
    std::vector<Spot> waits; // each waiting player's spot by seat ("waits", at most 4); empty: all beside `wait`
    std::array<float, 3> area_half{8.f, 6.f, 8.f}; // the spot round the start ("area"; kAnywhere: anywhere)
    std::optional<Spot> spot; // the area's centre ("spot"), nullopt: the start
};
// "area": "anywhere" as a box: half sizes wider than any world (the worlds' places are within a few km of their origin).
inline constexpr std::array<float, 3> kAnywhere{20000.f, 10000.f, 20000.f};
struct Pack {
    std::filesystem::path folder;
    std::string id, name, version;
    std::vector<Challenge> challenges;
    std::vector<std::string> problems; // entries left out and why (the log says them)
};

// The folders a game looks in: the ones it was given (--challenges-dir; the playtest layout passes gamedata\challenges), else
// `challenges` beside the exe (where the build copies Smokey's Challenges) and local\challenges.
inline std::vector<std::filesystem::path> roots(const std::vector<std::filesystem::path>& given, const std::filesystem::path& exe_dir) {
    if (!given.empty()) return given;
    std::vector<std::filesystem::path> r;
    if (!exe_dir.empty()) r.push_back(exe_dir / "challenges");
    r.push_back(std::filesystem::path("local") / "challenges");
    return r;
}

// A challenge's "type" as the game's challenge type; -1 for one Party Play does not run.
inline int type_of(std::string_view type) {
    if (type == "1up" || type == "one_up") return 32;
    if (type == "spot_battle" || type == "own_the_spot" || type == "session_spot" || type == "manual_spot") return 53;
    if (type == "skate") return 4;
    if (type == "hall_of_meat") return 33;
    return -1;
}
// The Party Play setup's list of a type (Spot Battle 0, S.K.A.T.E. 1, Hall of Meat 2, 1-Up 3), -1 for none.
inline int list_of(int type) { return type == 53 ? 0 : type == 4 ? 1 : type == 33 ? 2 : type == 32 ? 3 : -1; }

namespace detail {
inline std::string read_text(const std::filesystem::path& file, std::size_t most) {
    std::error_code ec;
    if (!skate3::io::is_regular_file(file, ec) || skate3::io::file_size(file, ec) > most) return {};
    skate3::io::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}
inline std::optional<Spot> spot(const json::Value* v) {
    if (!v || !v->is_object()) return std::nullopt;
    const auto* p = v->get("position");
    if (!p || !p->is_array() || p->a.size() != 3) return std::nullopt;
    Spot s;
    for (std::size_t k = 0; k < 3; ++k) {
        if (!p->a[k].is_number() || !std::isfinite(p->a[k].n)) return std::nullopt;
        s.position[k] = static_cast<float>(p->a[k].n);
    }
    const double h = v->number("heading", 0.0);
    s.heading = std::isfinite(h) ? static_cast<float>(h) : 0.f;
    return s;
}
// A challenge's "area": "anywhere" -> kAnywhere, [x, y, z] (each 0.5 to 20000 m) -> those half sizes, nullopt for anything else.
inline std::optional<std::array<float, 3>> area(const json::Value* v) {
    if (!v) return std::nullopt;
    if (v->is_string()) return v->s == "anywhere" ? std::optional(kAnywhere) : std::nullopt;
    if (!v->is_array() || v->a.size() != 3) return std::nullopt;
    std::array<float, 3> half{};
    for (std::size_t k = 0; k < 3; ++k) {
        if (!v->a[k].is_number() || !(v->a[k].n >= 0.5 && v->a[k].n <= kAnywhere[0])) return std::nullopt;
        half[k] = static_cast<float>(v->a[k].n);
    }
    return half;
}
inline bool id_ok(std::string_view id) {
    return !id.empty() && id.size() <= 64 &&
           std::all_of(id.begin(), id.end(), [](char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; });
}
} // namespace detail

// A pack's challenges.json (`name`: the pack's name, the groups' headers start with it). Entries that cannot be played are left out
// with a line in `problems`.
inline std::vector<Challenge> parse(const std::string& text, const std::string& name, std::vector<std::string>& problems) {
    std::vector<Challenge> out;
    json::Value doc;
    try { doc = json::parse(text); }
    catch (const std::exception& e) { problems.push_back("challenges.json: " + std::string(e.what())); return out; }
    if (!doc.is_object() || doc.number("format", 0.0) != 1.0) { problems.push_back("challenges.json: not format 1"); return out; }
    const auto* groups = doc.get("groups");
    if (!groups || !groups->is_array()) { problems.push_back("challenges.json: no groups"); return out; }
    std::set<std::string> ids;
    for (const auto& g : groups->a) {
        const auto group_title = g.string("title");
        const auto* list = g.get("challenges");
        if (!list || !list->is_array()) continue;
        for (const auto& c : list->a) {
            Challenge ch;
            const auto id = c.string("id");
            ch.title = c.string("title", id);
            const auto why = [&](const std::string& reason) { problems.push_back((ch.title.empty() ? id : ch.title) + ": " + reason); };
            if (!detail::id_ok(id)) { why("its id must be lower-case letters, digits, '_' or '-' (at most 64)"); continue; }
            if (!ids.insert(id).second) { why("its id is used twice"); continue; }
            ch.id = std::string(kPrefix) + id;
            ch.type = type_of(c.string("type", "1up"));
            if (ch.type < 0) { why("type " + c.string("type") + " is not a Party Play game"); continue; }
            ch.session = c.string("type") == "session_spot";
            ch.manual = c.string("type") == "manual_spot";
            ch.world = c.string("world");
            if (ch.world.empty()) { why("no world"); continue; }
            const auto start = detail::spot(c.get("start"));
            if (!start) { why("no start position"); continue; }
            ch.start = *start;
            if (const auto* w = c.get("waits"); w && w->is_array())
                for (const auto& s : w->a)
                    if (const auto seat = detail::spot(&s); seat && ch.waits.size() < 4) ch.waits.push_back(*seat);
            ch.wait = detail::spot(c.get("wait")).value_or(ch.waits.empty() ? *start : ch.waits[0]);
            ch.spot = detail::spot(c.get("spot"));
            if (const auto t = c.number("time_limit", 0.0); t >= 1.0) ch.time_limit = std::min(t, 99.0 * 60.0 + 59.0);
            if (const auto* a = c.get("area")) {
                const auto half = detail::area(a);
                if (!half) { why("its area must be \"anywhere\" or three half sizes in metres"); continue; }
                ch.area_half = *half;
            }
            ch.group = group_title.empty() ? name : name + ": " + group_title;
            out.push_back(std::move(ch));
        }
    }
    return out;
}

inline std::optional<Pack> read(const std::filesystem::path& folder, std::string& problem) {
    json::Value info;
    try { info = json::parse(detail::read_text(folder / "info.json", 1u << 20)); }
    catch (const std::exception& e) { problem = "info.json " + std::string(e.what()); return std::nullopt; }
    if (!info.is_object() || info.string("type") != "challenges") return std::nullopt;
    Pack p;
    p.folder = folder;
    p.id = info.string("id", folder.filename().string());
    p.name = info.string("name", p.id);
    p.version = info.string("version");
    const auto text = detail::read_text(folder / "mod" / "challenges.json", 16u << 20);
    if (text.empty()) p.problems.push_back("no mod/challenges.json");
    else p.challenges = parse(text, p.name, p.problems);
    return p;
}

// ==== skate it world ==== Skate It's score attacks as a pack read from the player's own disc (config.ini skate_it_data; never written to a
// file: it is the game's data), once a process. User, 2026-12-19: "just do the score attacks do them as session spots". Best Trick and
// Best Line are Session Spots, Hall of Meat stays a Hall of Meat (a Session Spot would score tricks, not bails); the turn is the round's
// RoundTime, at its StartLocation, the others waiting at read_skate_it_score_attacks' waiting spot (off the start); unlike the other packs' games a run keeps Skate 3's 2 s after
// the timer (party_play_host.hpp / online_challenge.hpp cut_at_timer: "cc_skateit_" ids). shortcut: scored anywhere ("area" anywhere, as Smokey's sessions),
// not in the round's SpotVolumes; read those trigger volumes from the level's Sim arena to keep a line to its spot.
inline std::optional<Pack> skate_it_pack() {
    static const std::optional<Pack> pack = []() -> std::optional<Pack> {
        const auto data = skate3::assets::find_skate_it_data();
        if (!data) return std::nullopt;
        Pack p;
        p.id = "skate-it";
        p.name = "Skate It";
        try {
            for (const auto& a : skate3::assets::read_skate_it_score_attacks(*data)) {
                if (!a.start) { p.problems.push_back(a.id + ": its start is not a locator of its level"); continue; }
                Challenge c;
                c.id = std::string(kPrefix) + "skateit_" + a.id;
                c.title = a.title.empty() ? a.id : a.title;
                c.world = a.stream;
                c.type = a.kind == "hallofmeat" ? 33 : 53;
                c.session = c.type == 53;
                if (a.round_time && *a.round_time >= 1.f) c.time_limit = *a.round_time;
                const auto spot = [](const skate3::assets::DistrictStart& s) { return Spot{s.position, s.heading * 180.f / 3.14159265f}; };
                c.start = spot(*a.start);
                c.wait = a.wait ? spot(*a.wait) : c.start;
                c.area_half = kAnywhere;
                c.group = p.name + ": " + (a.kind == "besttrick" ? "Best Trick" : a.kind == "bestline" ? "Best Line" : "Hall of Meat");
                p.challenges.push_back(std::move(c));
            }
        } catch (const std::exception& e) {
            p.problems.push_back(std::string("the score attacks did not read: ") + e.what());
        }
        return p;
    }();
    return pack;
}

// Every challenge pack in `folders` (each folder itself, or its subfolders by name), then Skate It's (skate_it_pack). A challenge whose id
// an earlier pack already has is left out. `log`: print what was found (once a process is enough).
inline std::vector<Pack> load(const std::vector<std::filesystem::path>& folders, bool log) {
    std::vector<Pack> out;
    std::set<std::string> taken;
    for (const auto& root : folders) {
        std::error_code ec;
        if (root.empty() || !skate3::io::is_directory(root, ec)) continue;
        std::vector<std::filesystem::path> candidates;
        if (skate3::io::is_regular_file(root / "info.json", ec)) candidates.push_back(root);
        std::vector<std::filesystem::path> sub;
        for (skate3::io::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code fe;
            if (skate3::io::is_directory(it->path(), fe)) sub.push_back(it->path());
        }
        std::sort(sub.begin(), sub.end());
        candidates.insert(candidates.end(), sub.begin(), sub.end());
        for (const auto& folder : candidates) {
            std::string problem;
            auto pack = read(folder, problem);
            if (!problem.empty() && log) std::cout << "CHALLENGES pack " << folder.filename().string() << ": " << problem << '\n';
            if (!pack) continue;
            std::erase_if(pack->challenges, [&](const Challenge& c) {
                if (taken.insert(c.id).second) return false;
                pack->problems.push_back(c.title + ": another pack has its id " + c.id.substr(kPrefix.size()));
                return true;
            });
            if (log) {
                std::cout << "CHALLENGES pack \"" << pack->name << "\" " << pack->version << ": " << pack->challenges.size() << " challenges from "
                          << folder.string() << '\n';
                for (const auto& p : pack->problems) std::cout << "CHALLENGES   left out: " << p << '\n';
            }
            out.push_back(std::move(*pack));
        }
    }
    if (auto skate_it = skate_it_pack(); skate_it && !skate_it->challenges.empty()) {
        std::erase_if(skate_it->challenges, [&](const Challenge& c) { return !taken.insert(c.id).second; });
        if (log) {
            std::cout << "CHALLENGES pack \"Skate It\": " << skate_it->challenges.size() << " score attacks from the Skate It disc\n";
            for (const auto& p : skate_it->problems) std::cout << "CHALLENGES   left out: " << p << '\n';
        }
        out.push_back(std::move(*skate_it));
    }
    if (log && out.empty()) std::cout << "CHALLENGES no challenge packs (install one, e.g. Smokeys Challenges.sce, in the launcher)\n";
    return out;
}

// A spot as a locator's rows (right, up, forward, position): level, facing its heading.
inline skate3::assets::ParkRows rows_of(const Spot& s) {
    const float h = s.heading * 3.14159265f / 180.f, sx = std::sin(h), cz = std::cos(h);
    return {{{cz, 0.f, -sx}, {0.f, 1.f, 0.f}, {sx, 0.f, cz}, s.position}};
}
} // namespace skate3::viewer::challenge_packs
