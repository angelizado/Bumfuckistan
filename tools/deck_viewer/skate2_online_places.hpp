#pragma once
// ==== skate 2 world ==== The places of Skate 2's own online games in San Vanelona (research/SKATE2_WORLD.md "Online"): every
// online challenge of Skate 2's challenge bank (missions/skate2_challenge.hpp skate2_own_online_games, the Rust port's
// online::catalog::online_challenges rule) whose Location is a location of the world's BAM_Sim.loc, with that location's
// transform. The Online Challenge Map's Skate 2 tab lists them, and an online arrival in San Vanelona is placed by them.
// Built once per process from the user's Skate 2 data (assets/skate2_world.hpp find_skate2_data); empty without it.
#include "skate3/assets/big_archive.hpp"
#include "skate3/assets/park_world_data.hpp"
#include "skate3/assets/skate2_world.hpp"
#include "skate3/missions/skate2_challenge.hpp"

#include <unordered_map>

#include <algorithm>
#include <array>
#include <cctype>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace skate2_places {

struct Place {
    std::string name;           // the challenges collection (freeskate_waterfront, ol_skate_01_ot_plazastairs ...)
    std::uint64_t key = 0;      // the wire key (the collection key = StringHash64(name))
    int net_type = -1;          // 0 Own the Spot, 5 S.K.A.T.E., 6 Death Race, 7 Hall of Meat, 8 free skate ...
    int game_type = -1;         // Skate 2 eChallengeTypes
    std::string title_id;       // its Title (Skate 2's string tables)
    std::string location;       // its BAM_Sim.loc location
    std::string area;           // the district whose global locators hold the location ("Waterfront"), else its Category, else ""
    std::array<float, 16> transform{}; // row-major, translation at 12..14
    // its RequiredChallengeHull groups in Skate 2's missions.big (the set the game loads with the challenge: Can You Spell GIRL's
    // table, rails and funbox), lower case, cut to 30 characters as the hull's group folder is (assets::skate2_hull_location)
    std::vector<std::string> hulls;
    // ==== skate 2 dlc ==== the world the place is in: kSkate2WorldStem (San Vanelona), or a DLC world's stream (DLC_Community_Center
    // ...: its <stream>_Sim.loc or its pack's global locators hold the location); `area` is then the DLC world's title
    std::string world{skate3::assets::kSkate2WorldStem};
    std::string image; // ==== location photos ==== its FELargeImage (Skate2OwnGame::image)
};

// Where player `slot` of an online game at a place starts.
struct Spawn {
    std::array<float, 16> transform{};
    bool from_locator = false; // the global locator's spawn point (else the place's own transform)
};

struct Catalog {
    std::vector<Place> places; // sorted by name
    std::string note;          // why it is empty, or what it read
    // data/big/globallocators.big's locations by lower-case name (their spawn points: cLocationManager's global locations)
    std::unordered_map<std::string, skate3::assets::ParkLocation> global_locators;
    // The Rust port's online_spawn (selected_session_online.rs): the place's Location among the global locators, its spawn
    // point for the slot (LocationManager::online_spawn_location: a slot past the sixth without a point of its own takes the
    // sixth's); a Location the global locators lack starts every player at the place's own BAM_Sim.loc transform (HOST: 1.2 m
    // along its right axis a slot, as before, so the players do not stand in one another).
    Spawn spawn(const Place& p, int slot) const {
        std::string want = p.location;
        for (auto& c : want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (const auto it = global_locators.find(want); it != global_locators.end()) {
            constexpr int sixth = 5;
            const bool own = slot >= 0 && static_cast<std::size_t>(slot) < it->second.spawn_slots.size();
            const auto rows = skate3::assets::spawn_location(it->second, slot > sixth && !own ? sixth : slot);
            Spawn s{{}, true};
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) s.transform[static_cast<std::size_t>(4 * r + c)] = rows[r][c];
            return s;
        }
        Spawn s{p.transform, false};
        for (std::size_t axis = 0; axis < 3; ++axis) s.transform[12 + axis] += s.transform[axis] * 1.2f * static_cast<float>(slot);
        return s;
    }
    const Place* find(std::string_view name) const {
        std::string want(name);
        for (auto& c : want) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const auto& p : places) {
            std::string have = p.name;
            for (auto& c : have) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (have == want) return &p;
        }
        return nullptr;
    }
    const Place* find(int net_type, std::uint64_t key) const {
        for (const auto& p : places) if (p.net_type == net_type && p.key == key) return &p;
        return nullptr;
    }
};

// `db`: Skate 2's database when the caller already opened it (else opened here from the Skate 2 data).
inline const Catalog& catalog(std::shared_ptr<const skate3::missions::Skate2Database> db = nullptr) {
    static std::mutex mutex;
    static std::unique_ptr<Catalog> built;
    std::lock_guard lock(mutex);
    if (built) return *built;
    built = std::make_unique<Catalog>();
    const auto data = skate3::assets::find_skate2_data();
    if (!data) { built->note = "no Skate 2 data"; return *built; }
    try {
        skate3::assets::WorldArchive world(skate3::assets::skate2_world_location(*data));
        const auto locations = skate3::assets::read_skate2_locations(world);
        if (!db) db = std::make_shared<skate3::missions::Skate2Database>(*data / "db" / "db.big");
        // The district of a location: the global locator file of data/big/globallocators.big that holds its name
        // (data/content/global_locators/DIST_<first 7 letters>_[0x...].rx2, as the research table did). HOST: the readable names.
        std::unordered_map<std::string, std::string> district_of;
        try {
            static const std::pair<std::string_view, std::string_view> names[] = {
                {"dist_bigeven", "Big Event"}, {"dist_downtow", "Downtown"}, {"dist_old_tow", "Old Town"}, {"dist_project", "Projects"},
                {"dist_sanvanm", "San Van Mountains"}, {"dist_soho", "SoHo"}, {"dist_trainin", "Training"}, {"dist_urbanre", "Urban Residential"},
                {"dist_waterfr", "Waterfront"}};
            const skate3::assets::BigArchive globals(*data / "big" / "globallocators.big");
            for (const auto& e : globals.entries()) {
                std::string file = e.path.substr(e.path.find_last_of('/') + 1);
                for (auto& c : file) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                std::string lower = e.path;
                for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!lower.starts_with("data/content/global_locators/") || !lower.ends_with(".rx2")) continue;
                std::string_view area;
                for (const auto& [prefix, name] : names) if (file.starts_with(std::string(prefix) + "_[")) area = name;
                for (auto& l : skate3::assets::parse_arena_locations(globals.read(e))) {
                    if (!area.empty()) district_of.emplace(l.name, area);
                    std::string key = l.name;
                    for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    built->global_locators.try_emplace(std::move(key), std::move(l));
                }
            }
        } catch (const std::exception& e) { std::cout << "SKATE2_WORLD global locators unreadable (areas from Category): " << e.what() << '\n'; }
        // ==== skate 2 dlc ==== the DLC worlds' own locations (<stream>_Sim.loc) and their packs' global locators
        // (data/content/global_locators/<first 12 letters of the world>_[0x...].rx2: DLC_Communit_, DLC_Rob_Fant_, DLC_MaloofMo_)
        struct DlcWorld { const skate3::assets::Skate2DlcWorld* world; std::vector<skate3::assets::Skate2Location> locations; };
        std::vector<DlcWorld> dlc;
        for (const auto& w : skate3::assets::skate2_dlc_worlds()) {
            DlcWorld one{&w, {}};
            try {
                skate3::assets::WorldArchive archive(skate3::assets::WorldStreamLocation{w.pack, w.stream});
                one.locations = skate3::assets::read_skate2_locations(archive);
            } catch (const std::exception&) {} // (DLC_MaloofMoneyCup has no Sim.loc: its global locators only)
            dlc.push_back(std::move(one));
        }
        std::unordered_map<std::string, const skate3::assets::Skate2DlcWorld*> dlc_locator_world; // lower-case locator name
        for (const auto& pack : skate3::assets::skate2_dlc_packs(*data)) {
            try {
                const skate3::assets::BigArchive big(pack);
                for (const auto& e : big.entries()) {
                    std::string lower = e.path;
                    for (auto& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (!lower.starts_with("data/content/global_locators/") || !lower.ends_with(".rx2")) continue;
                    const std::string file = lower.substr(lower.find_last_of('/') + 1), prefix = file.substr(0, file.find("_["));
                    const skate3::assets::Skate2DlcWorld* locator_world = nullptr;
                    for (const auto& w : skate3::assets::skate2_dlc_worlds()) {
                        std::string stream = w.stream;
                        for (auto& c : stream) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (!prefix.empty() && stream.starts_with(prefix)) locator_world = &w;
                    }
                    for (auto& l : skate3::assets::parse_arena_locations(big.read(e))) {
                        std::string key = l.name;
                        for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                        if (locator_world) dlc_locator_world.emplace(key, locator_world);
                        built->global_locators.try_emplace(std::move(key), std::move(l));
                    }
                }
            } catch (const std::exception& e) { std::cout << "SKATE2_DLC " << pack.filename().string() << ": global locators unreadable: " << e.what() << '\n'; }
        }
        std::size_t dlc_places = 0;
        std::vector<std::string> warnings;
        for (auto& g : skate3::missions::skate2_own_online_games(*db, &warnings)) {
            const auto* l = skate3::assets::find_skate2_location(locations, g.location);
            std::string place_world(skate3::assets::kSkate2WorldStem), area = l ? l->category : std::string();
            std::array<float, 16> transform = l ? l->transform : std::array<float, 16>{};
            if (!l) { // ==== skate 2 dlc ==== a DLC world's location
                bool found = false;
                for (const auto& w : dlc)
                    if (const auto* dl = skate3::assets::find_skate2_location(w.locations, g.location)) {
                        place_world = w.world->stream, area = w.world->title, transform = dl->transform, found = true;
                        break;
                    }
                if (!found) {
                    std::string key = g.location;
                    for (auto& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if (const auto it = dlc_locator_world.find(key); it != dlc_locator_world.end()) {
                        const auto& rows = built->global_locators.at(key).rows;
                        for (int r = 0; r < 4; ++r)
                            for (int c = 0; c < 3; ++c) transform[static_cast<std::size_t>(4 * r + c)] = rows[r][c];
                        transform[15] = 1.f;
                        place_world = it->second->stream, area = it->second->title, found = true;
                    }
                }
                if (!found) continue; // a location of another world (the training facility) or none
                ++dlc_places;
            }
            Place p{g.name, g.key, g.net_type, g.game_type, g.title_id, g.location, area, transform, {}, place_world, g.image};
            for (std::string h : g.hulls) {
                h = h.substr(0, 30);
                for (auto& c : h) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                if (!h.empty()) p.hulls.push_back(std::move(h));
            }
            if (p.world != skate3::assets::kSkate2WorldStem) {} // (a DLC world's title)
            else if (const auto d = district_of.find(g.location); d != district_of.end()) p.area = d->second;
            else if (p.area.size() > 5 && (p.area.starts_with("DIST_") || p.area.starts_with("dist_"))) p.area = p.area.substr(5);
            built->places.push_back(std::move(p));
        }
        for (const auto& w : dlc) { // ==== skate 2 dlc ==== what each DLC world has (name and net type a place)
            std::string line;
            for (const auto& p : built->places) if (p.world == w.world->stream) line += " " + p.name + "(" + std::to_string(p.net_type) + ")";
            std::cout << "SKATE2_DLC " << w.world->stream << " (" << w.world->pack.filename().string() << ", " << w.locations.size() << " locations):" << (line.empty() ? " no online places" : line) << '\n';
        }
        built->note = std::to_string(built->places.size()) + " Skate 2 online places from " + data->string() + " (" + std::to_string(locations.size()) +
                      " locations, " + std::to_string(warnings.size()) + " warnings; " + std::to_string(dlc_places) + " in " +
                      std::to_string(dlc.size()) + " DLC worlds, " + std::to_string(db->dlc_vaults()) + " DLC vaults)";
    } catch (const std::exception& e) {
        built->places.clear();
        built->note = std::string("Skate 2 online places unreadable: ") + e.what();
    }
    std::cout << "SKATE2_WORLD " << built->note << '\n';
    return *built;
}

} // namespace skate2_places
