// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== challenge maker ==== (user, 2026-12-17: "a in game challenge maker that i can make my own session spots 1ups and many and revert
// maps if i want in game") The player's own challenges, made in the game (Game Settings > Mods > Custom Challenges > Challenge Maker,
// modding/src/builtin_mods.cpp CustomChallenges), kept as a challenge pack of their own: <the packs' first folder>/my-challenges, the
// same info.json + mod/challenges.json any pack has (challenge_packs.hpp), so Party Play, the Challenge Map and online read them as they
// read Smokey's Challenges and the file can be shared as a pack. HOST: retail has no challenge maker.
#include "challenge_packs.hpp"
#include "skate3/modding/mod_manager.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace skate3::viewer::challenge_maker {
namespace json = skate3::replay::studio::json;
namespace cp = skate3::viewer::challenge_packs;
using skate3::modding::ModChallenge;

inline constexpr const char* kFolder = "my-challenges";
inline constexpr const char* kName = "My Challenges";

inline std::filesystem::path folder(const std::vector<std::filesystem::path>& roots) {
    return roots.empty() ? std::filesystem::path() : roots.front() / kFolder;
}

namespace detail {
inline std::array<float, 4> spot4(const cp::Spot& s) { return {s.position[0], s.position[1], s.position[2], s.heading}; }
inline json::Value spot_json(const std::array<float, 4>& s) {
    auto v = json::Value::object();
    auto p = json::Value::array();
    for (int k = 0; k < 3; ++k) p.push(s[static_cast<std::size_t>(k)]);
    v.set("position", std::move(p));
    v.set("heading", s[3]);
    return v;
}
} // namespace detail

// The challenges saved in `dir` (none when it has no pack yet), in file order.
inline std::vector<ModChallenge> list(const std::filesystem::path& dir) {
    std::vector<ModChallenge> out;
    std::string problem;
    const auto pack = cp::read(dir, problem);
    if (!pack) return out;
    for (const auto& c : pack->challenges) {
        ModChallenge m;
        m.id = c.id.substr(cp::kPrefix.size());
        m.title = c.title;
        m.world = c.world;
        m.type = c.type == 32 ? "1up" : c.session ? "session_spot" : c.manual ? "manual_spot" : "spot_battle";
        m.start = detail::spot4(c.start);
        m.wait = detail::spot4(c.wait);
        if (c.spot) m.spot = detail::spot4(*c.spot);
        m.anywhere = c.area_half == cp::kAnywhere;
        if (!m.anywhere) m.area_half = c.area_half;
        m.time_limit = c.time_limit.value_or(0.0);
        out.push_back(std::move(m));
    }
    return out;
}

// A new id from a title: "my_" + its letters and digits (the rest '_'), unique among `taken`.
inline std::string id_for(const std::string& title, const std::vector<ModChallenge>& taken) {
    std::string base = "my_";
    for (const unsigned char c : title) {
        if (std::isalnum(c)) base += static_cast<char>(std::tolower(c));
        else if (base.back() != '_') base += '_';
        if (base.size() >= 56) break;
    }
    while (base.size() > 3 && base.back() == '_') base.pop_back();
    if (base.size() == 3) base += "challenge";
    std::string id = base;
    for (int n = 2;; ++n) {
        if (std::none_of(taken.begin(), taken.end(), [&](const ModChallenge& t) { return t.id == id; })) return id;
        id = base + "_" + std::to_string(n);
    }
}

// The pack file of `all` (format 1, one group: the pack's name is its header).
inline std::string file_text(const std::vector<ModChallenge>& all) {
    auto doc = json::Value::object();
    doc.set("format", 1);
    doc.set("about", "Made in the game's Challenge Maker (Game Settings > Mods > Custom Challenges).");
    auto list = json::Value::array();
    for (const auto& m : all) {
        if (!m.start) continue;
        auto c = json::Value::object();
        c.set("id", m.id);
        c.set("title", m.title);
        c.set("type", m.type);
        c.set("world", m.world);
        if (m.time_limit >= 1.0) c.set("time_limit", m.time_limit);
        c.set("start", detail::spot_json(*m.start));
        c.set("wait", detail::spot_json(m.wait.value_or(*m.start)));
        if (m.spot) c.set("spot", detail::spot_json(*m.spot));
        if (m.anywhere) c.set("area", "anywhere");
        else {
            auto a = json::Value::array();
            for (const float h : m.area_half) a.push(h);
            c.set("area", std::move(a));
        }
        list.push(std::move(c));
    }
    auto group = json::Value::object();
    group.set("title", "");
    group.set("challenges", std::move(list));
    auto groups = json::Value::array();
    groups.push(std::move(group));
    doc.set("groups", std::move(groups));
    return json::write(doc);
}

namespace detail {
// Written beside, then renamed over the old file: a failed write never loses the saved challenges.
inline bool write_file(const std::filesystem::path& file, const std::string& text) {
    std::error_code ec;
    skate3::io::create_directories(file.parent_path(), ec);
    const auto temp = std::filesystem::path(file).concat(".new");
    {
        skate3::io::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out || !(out << text) || !out.flush()) return false;
    }
    skate3::io::rename(temp, file, ec);
    return !ec;
}
} // namespace detail

inline bool write(const std::filesystem::path& dir, const std::vector<ModChallenge>& all) {
    if (dir.empty()) return false;
    std::error_code ec;
    if (!skate3::io::is_regular_file(dir / "info.json", ec)) {
        auto info = json::Value::object();
        info.set("id", kFolder);
        info.set("name", kName);
        info.set("version", "1.0.0");
        info.set("type", "challenges");
        info.set("description", "Challenges made in the game's Challenge Maker.");
        if (!detail::write_file(dir / "info.json", json::write(info))) return false;
    }
    return detail::write_file(dir / "mod" / "challenges.json", file_text(all));
}

// Saves `m` (a new one gets an id; an id saved before is replaced in place). Returns its id, empty when it is not saved (no name, no
// start, no world, or the file could not be written: `why` says).
inline std::string save(const std::filesystem::path& dir, ModChallenge m, std::string& why) {
    if (m.title.empty()) { why = "give it a name first"; return {}; }
    if (!m.start || m.world.empty()) { why = "set its start first"; return {}; }
    if (cp::type_of(m.type) < 0) { why = "pick its type"; return {}; }
    auto all = list(dir);
    const auto it = std::find_if(all.begin(), all.end(), [&](const ModChallenge& t) { return !m.id.empty() && t.id == m.id; });
    if (it != all.end()) *it = m;
    else {
        m.id = id_for(m.title, all);
        all.push_back(m);
    }
    if (!write(dir, all)) { why = "could not write " + (dir / "mod" / "challenges.json").string(); return {}; }
    return m.id;
}

inline bool remove(const std::filesystem::path& dir, const std::string& id) {
    auto all = list(dir);
    const auto n = std::erase_if(all, [&](const ModChallenge& t) { return t.id == id; });
    return n > 0 && write(dir, all);
}

} // namespace skate3::viewer::challenge_maker
