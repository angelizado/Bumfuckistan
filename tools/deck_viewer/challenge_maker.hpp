// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// ==== challenge maker ==== (user, 2026-12-17: "a in game challenge maker that i can make my own session spots 1ups and many and revert
// maps if i want in game") The player's own challenges, made in the game (Game Settings > Mods > Custom Challenges > Challenge Maker,
// modding/src/builtin_mods.cpp CustomChallenges), kept as a challenge pack of their own: <the packs' first folder>/my-challenges, the
// same info.json + mod/challenges.json any pack has (challenge_packs.hpp), so Party Play, the Challenge Map and online read them as they
// read Smokey's Challenges and the file can be shared as a pack. HOST: retail has no challenge maker.
#include "challenge_packs.hpp"
#include "skate3/modding/mod_manager.hpp"
#include "skate3/render/png_writer.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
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
        m.type = c.type == 32 ? "1up" : c.type == 4 ? "skate" : c.type == 33 ? "hall_of_meat" : c.session ? "session_spot" : c.manual ? "manual_spot" : "spot_battle";
        m.start = detail::spot4(c.start);
        if (c.waits.empty()) m.waits[0] = detail::spot4(c.wait);
        for (std::size_t k = 0; k < c.waits.size() && k < m.waits.size(); ++k) m.waits[k] = detail::spot4(c.waits[k]);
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
        std::vector<std::array<float, 4>> waits; // the placed seats, in order
        for (const auto& w : m.waits) if (w) waits.push_back(*w);
        c.set("wait", detail::spot_json(waits.empty() ? *m.start : waits[0]));
        if (waits.size() > 1) {
            auto a = json::Value::array();
            for (const auto& w : waits) a.push(detail::spot_json(w));
            c.set("waits", std::move(a));
        }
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

// ==== pack as .sce ==== (user, 2026-12-20: "allow you to pack your challenges into a SCE for distribution to other clients") the saved
// challenges as a .sce the launcher's Import SCE takes (launcher/backend/mod_validator.py: a plain ZIP of info.json, thumb.png and mod/),
// written beside the packs' folder as "<name>.sce". Its id and its challenges' ids come from `name` ("Rail Spots": pack rail_spots,
// my_gap -> rail_spots_gap), so they never clash with the receiver's own My Challenges. `ids`: the saved ones packed (empty: all; the
// Pack as .sce card's choice, 2026-12-20). Returns the file, empty (and `why`) when not.
inline std::filesystem::path pack_sce(const std::filesystem::path& dir, const std::string& name, std::string& why, const std::vector<std::string>& ids = {}) {
    auto all = list(dir);
    if (all.empty()) { why = "save a challenge first"; return {}; }
    if (!ids.empty()) std::erase_if(all, [&](const ModChallenge& c) { return std::find(ids.begin(), ids.end(), c.id) == ids.end(); });
    if (all.empty()) { why = "choose a challenge first"; return {}; }
    std::string slug, file_name;
    for (const unsigned char c : name) {
        if (std::isalnum(c)) slug += static_cast<char>(std::tolower(c));
        else if (!slug.empty() && slug.back() != '_') slug += '_';
        if (c >= 0x20 && c < 0x7f && !std::strchr("\\/:*?\"<>|", c)) file_name += static_cast<char>(c);
    }
    while (!slug.empty() && slug.back() == '_') slug.pop_back();
    slug = slug.substr(0, 40);
    if (slug.size() < 2) slug = "shared_challenges";
    if (file_name.find_first_not_of(" .") == std::string::npos) file_name = slug;
    for (auto& m : all) m.id = (slug + "_" + m.id.substr(m.id.starts_with("my_") ? 3 : 0)).substr(0, 64);
    auto info = json::Value::object();
    info.set("id", slug);
    info.set("name", name.empty() ? std::string(kName) : name);
    info.set("version", "1.0.0");
    info.set("type", "challenges");
    info.set("description", std::to_string(all.size()) + " challenges made in the game's Challenge Maker.");
    std::vector<std::uint8_t> rgba(64 * 64 * 4); // the launcher wants a thumb.png: a plain tile
    for (std::size_t i = 0; i < rgba.size(); i += 4) { rgba[i] = 40; rgba[i + 1] = 110; rgba[i + 2] = 130; rgba[i + 3] = 255; }
    const auto thumb = skate3::render::encode_png_rgba(rgba, 64, 64);
    const std::string info_text = json::write(info), challenges_text = file_text(all);
    const std::vector<std::pair<std::string, std::string_view>> entries{
        {"info.json", info_text}, {"thumb.png", {reinterpret_cast<const char*>(thumb.data()), thumb.size()}}, {"mod/challenges.json", challenges_text}};
    // a stored (uncompressed) ZIP: each entry's local header and bytes, then the central directory and its end record
    std::string zip, central;
    const auto put = [](std::string& out, std::uint32_t v, int bytes) { for (int b = 0; b < bytes; ++b) out += static_cast<char>((v >> (8 * b)) & 0xffu); };
    for (const auto& entry : entries) {
        const std::string& path = entry.first;
        const std::string_view bytes = entry.second;
        const auto crc = skate3::render::crc32({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()});
        const auto size = static_cast<std::uint32_t>(bytes.size()), offset = static_cast<std::uint32_t>(zip.size());
        const auto header = [&](std::string& out, bool central_entry) {
            put(out, central_entry ? 0x02014b50u : 0x04034b50u, 4);
            if (central_entry) put(out, 20, 2); // made by
            put(out, 20, 2); put(out, 0, 2); put(out, 0, 2); // version needed, flags, stored
            put(out, 0, 2); put(out, 0x21, 2);               // 1980-01-01 00:00
            put(out, crc, 4); put(out, size, 4); put(out, size, 4);
            put(out, static_cast<std::uint32_t>(path.size()), 2); put(out, 0, 2);
            if (central_entry) { put(out, 0, 2); put(out, 0, 2); put(out, 0, 2); put(out, 0, 4); put(out, offset, 4); }
            out += path;
        };
        header(zip, false);
        zip.append(bytes);
        header(central, true);
    }
    const auto central_at = static_cast<std::uint32_t>(zip.size());
    zip += central;
    put(zip, 0x06054b50u, 4); put(zip, 0, 2); put(zip, 0, 2);
    put(zip, static_cast<std::uint32_t>(entries.size()), 2); put(zip, static_cast<std::uint32_t>(entries.size()), 2);
    put(zip, static_cast<std::uint32_t>(central.size()), 4); put(zip, central_at, 4); put(zip, 0, 2);
    std::error_code ec;
    const auto file = std::filesystem::absolute(dir.parent_path().parent_path() / (file_name + ".sce"), ec);
    if (!detail::write_file(file, zip)) { why = "could not write " + file.string(); return {}; }
    return file;
}

} // namespace skate3::viewer::challenge_maker
