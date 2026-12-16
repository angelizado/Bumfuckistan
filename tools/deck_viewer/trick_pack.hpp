#pragma once
// ==== trick packs ==== HOST (CE, docs/MODDING.md "Trick packs"): new flick tricks from a `tricks` .sce. The launcher copies an enabled pack into gamedata\tricks
// (the playtest layout passes it as --tricks-dir; a checkout reads `tricks` beside the exe and local\tricks).
//
//   info.json        "type": "tricks"
//   mod/tricks.json  format 1: the bank and, per trick, its tag, flick, route, HUD word and stick pattern (below)
//   mod/<bank>.abin  the twin clips "<TAG>_<stock clip>" (tools/trick_mod)
//
// A trick rides a stock flick's motion graph ("route", e.g. Kickflip) and is selected as the stock flick "flick" is (the mapping
// tables, mirroring and the nose / tail groups included). A stock flick its pattern runs through waits while the pattern goes on
// (GestureInput::PackGestures). Every pack
// folder there is read; a tag or flick already taken is left out (the first pack keeps it).
#include "graph_skater.hpp"
#include <skate3/io/long_path.hpp>
#include <skate3/replay/studio/json.hpp>
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace skate3::viewer::trick_pack {

namespace json = skate3::replay::studio::json;

struct Trick {
    std::string tag, name, word, flick, route;
};
struct Packs {
    std::vector<std::string> names;                     // "My Tricks 1.0.0" per pack read
    std::vector<std::filesystem::path> banks;           // AnimationBanks::set_extra_banks
    graph_skater::GraphSkater::TrickPack setup;         // the skater's flicks (GraphSkater::set_trick_pack)
    std::map<std::string, Trick, std::less<>> by_tag;   // the HUD words
    bool empty() const { return by_tag.empty(); }
};

inline std::vector<std::filesystem::path> roots(const std::vector<std::filesystem::path>& given, const std::filesystem::path& exe_dir) {
    if (!given.empty()) return given;
    std::vector<std::filesystem::path> r;
    if (!exe_dir.empty()) r.push_back(exe_dir / "tricks");
    r.push_back(std::filesystem::path("local") / "tricks");
    return r;
}

namespace detail {
inline std::string read_text(const std::filesystem::path& file, std::size_t most) {
    std::error_code ec;
    if (!skate3::io::is_regular_file(file, ec) || skate3::io::file_size(file, ec) > most) return {};
    skate3::io::ifstream in(file, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// One pack folder into `out`; a problem is logged and leaves the pack out.
inline void read(const std::filesystem::path& folder, Packs& out) {
    const auto log = [&](const std::string& what) { std::cout << "TRICK_PACK " << folder.filename().string() << ": " << what << '\n'; };
    json::Value info, doc;
    try {
        info = json::parse(read_text(folder / "info.json", 1u << 20));
        if (!info.is_object() || info.string("type") != "tricks") return;
        doc = json::parse(read_text(folder / "mod" / "tricks.json", 1u << 20));
    } catch (const std::exception& e) { return log(std::string("cannot read it (") + e.what() + ")"); }
    if (!doc.is_object() || doc.number("format", 0) != 1) return log("mod/tricks.json is not format 1");
    const auto bank = folder / "mod" / doc.string("bank");
    std::error_code ec;
    if (doc.string("bank").empty() || doc.string("bank").find_first_of("/\\") != std::string::npos || !skate3::io::is_regular_file(bank, ec))
        return log("its bank (mod/" + doc.string("bank") + ") is missing");
    auto& setup = out.setup;
    if (const auto* speed = doc.get("speed"); speed && speed->is_object()) // "B_LASERFLIP_A": 0.75 (an animation name prefix)
        for (const auto& [name, rate] : speed->o)
            if (rate.is_number() && rate.n > 0.05 && rate.n < 4.0) setup.play_rates.emplace_back(name, static_cast<float>(rate.n));
    const auto* tricks = doc.get("tricks");
    if (!tricks || !tricks->is_array()) return log("no tricks");
    std::size_t added = 0;
    for (const auto& t : tricks->a) {
        Trick trick{t.string("tag"), t.string("name"), t.string("word"), t.string("flick"), t.string("route")};
        const auto* pattern = t.get("pattern");
        if (trick.tag.empty() || trick.flick.empty() || trick.route.empty() || !pattern || !pattern->is_array() || pattern->a.size() < 2 ||
            pattern->a.size() > 15) {
            log("a trick without tag, flick, route or a 2 to 15 point pattern is left out");
            continue;
        }
        if (out.by_tag.contains(trick.tag) || setup.flicks.contains(trick.flick)) {
            log(trick.tag + " / " + trick.flick + " is taken by an earlier pack: left out");
            continue;
        }
        const float tolerance = static_cast<float>(t.number("tolerance", 0.4));
        // skater.pat as given; skater90.pat (x, y) -> (-y, x) and skaterN90.pat (y, -x), as the stock files turn theirs
        for (int k = 0; k < 3; ++k) {
            anim::input::GesturePattern p;
            p.name = (k == 1 ? "90_" : k == 2 ? "N90_" : "") + trick.tag;
            p.tolerance_squared = tolerance * tolerance;
            for (const auto& c : pattern->a) {
                const float x = c.a.size() == 2 ? static_cast<float>(c.a[0].n) : 0.f, y = c.a.size() == 2 ? static_cast<float>(c.a[1].n) : 0.f;
                p.points.push_back(k == 1 ? std::array<float, 2>{-y, x} : k == 2 ? std::array<float, 2>{y, -x} : std::array<float, 2>{x, y});
            }
            setup.gestures.publish_as[p.name] = (k == 1 ? "90_" : k == 2 ? "N90_" : "") + trick.flick;
            setup.gestures.patterns[k].push_back(std::move(p));
        }
        setup.flicks[trick.flick] = {trick.tag, trick.route};
        out.by_tag[trick.tag] = trick;
        ++added;
    }
    if (!added) return;
    out.banks.push_back(bank);
    out.names.push_back(info.string("name", folder.filename().string()) + " " + info.string("version"));
    log("\"" + info.string("name") + "\" " + info.string("version") + ": " + std::to_string(added) + " tricks");
}
} // namespace detail

// Every pack in the folders (each folder itself, then its sub-folders by name).
inline Packs load(const std::vector<std::filesystem::path>& folders) {
    Packs out;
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
        for (const auto& folder : candidates) detail::read(folder, out);
    }
    if (out.empty()) std::cout << "TRICK_PACK none installed (a tricks .sce in the launcher adds its tricks)\n";
    return out;
}

// The HUD name of a trick of the route's family while a pack trick plays: the stock name with "Kickflip" (the route's word) put as
// the pack's word ("Nollie Double Kickflip" -> "Nollie Double Example Flip"). Only English names hold the word; others stay.
// The HUD name of a pack trick: the route's word in the game's name ("Laser Flip", "Kickflip") becomes the trick's ("Nollie Laser
// Flip" -> "Nollie Example Flip"). Only for the route's own trick collections (`collection`: the scoring collection's name).
inline std::string relabel(const Packs& packs, std::string_view tag, std::string_view collection, std::string label) {
    const auto it = packs.by_tag.find(tag);
    if (it == packs.by_tag.end() || it->second.word.empty()) return label;
    std::string route = it->second.route;
    if (route.starts_with("N_")) route.erase(0, 2);
    std::string lower;
    for (const char c : it->second.route) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (!collection.starts_with(lower)) return label;
    for (const std::string from : {route.substr(0, route.find("flip")) + " Flip", route}) // "Laser Flip", "Laserflip"; "Kickflip"
        if (const auto at = label.find(from); at != std::string::npos) return label.replace(at, from.size(), it->second.word);
    return label;
}

} // namespace skate3::viewer::trick_pack
